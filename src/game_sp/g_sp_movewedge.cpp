// Task 79: human-zombie movement wedge (Moon).
//
// Symptom: a live human zombie stays in pAnimScriptFunc == move (anim
// ai_zombie_sprint_v1/v2 or ai_zombie_fast_sprint_01 keeps advancing), its
// Physics.vVelocity is 0 and r.currentOrigin does not change for 4..45 s. The
// anim-stall sampler cannot see it because the anim time advances; the path
// failure counter stays 0 because the actor has a valid path.
//
// This file adds two things, both gated:
//   bo1_movewedge_ms N  (0 = off) print one bo1_movewedge line per stuck actor
//                       per second with the path, goal, close/pile handles and
//                       the nearest pathnode.
//   bo1_moveunstick 0/1 (default 1) after a real 2.2 s of move-script with
//                       near-zero speed and no origin progress, ground-trace a
//                       nearby floor point and move the actor there (the dog
//                       fix's pattern), then clear the close/pile/wait state
//                       and the path so the next think re-paths from the new
//                       origin. No spawn placement or targeting is changed.
#include <game_sp/g_sp_movewedge.h>
#include <game_sp/g_sp_levelstart.h>
#include <game_sp/g_sp_playtrace.h>
#include <game/actor.h>
#include <game/actor_animapi.h>
#include <game/actor_navigation.h>
#include <game/g_bsp.h>
#include <game/sentient.h>
#include <game_mp/actor_mp.h>
#include <game_mp/g_main_mp.h>
#include <game_mp/g_utils_mp.h>
#include <server/sv_world.h>
#include <qcommon/common.h>
#include <universal/com_math.h>
#include <universal/dvar.h>
#include <xanim/xanim.h>
#include <xanim/xmodel_utils.h>
#include <cmath>
#include <cstring>

namespace
{
const dvar_s *s_diagMs;
const dvar_s *s_unstick;

// A move-script zombie with a horizontal speed under this and no origin change
// over the hold time is wedged. A walking zombie covers hundreds of units in
// 2.2 s, so this cannot catch a normal approach or a turn in place.
const float kSpeedEpsilon = 8.0f;
const float kProgressDistSq = 16.0f; // 4 units of 3D travel resets the timer
const int kHoldMs = 2200;

struct MoveWedgeState
{
    int ent;
    int noProgressSince;
    int nextTry;
    int lastLogAt;
    float anchor[3];
    float lastGoal[3];
    bool started;
};

MoveWedgeState s_state[MAX_ACTORS_CAP];

void ResetActor(MoveWedgeState &s, int ent, const float *origin, int now)
{
    s.ent = ent;
    s.noProgressSince = 0;
    s.nextTry = 0;
    s.lastLogAt = now - 10000;
    s.anchor[0] = origin[0];
    s.anchor[1] = origin[1];
    s.anchor[2] = origin[2];
    s.lastGoal[0] = 0.0f;
    s.lastGoal[1] = 0.0f;
    s.lastGoal[2] = 0.0f;
    s.started = true;
}

bool IsLiveHumanZombie(const actor_s *actor)
{
    if (!actor || !actor->inuse || !actor->ent || !actor->sentient)
        return false;
    if (actor->species != AI_SPECIES_ZOMBIE)
        return false;
    if (actor->ent->health <= 0 || actor->eState[actor->stateLevel] == AIS_DEATH)
        return false;
    if (!actor->ent->model)
        return false;
    return true;
}

bool IsMoveScript(const actor_s *actor)
{
    AnimScriptList *list = actor->species < MAX_AI_SPECIES ? g_animScriptTable[actor->species] : nullptr;
    return list && actor->pAnimScriptFunc == &list->move;
}

void DominantAnim(const actor_s *actor, char *out, int outSize, double *outTime)
{
    out[0] = 0;
    *outTime = -1.0;
    XAnimTree_s *tree = G_GetEntAnimTree(actor->ent);
    if (!tree || !tree->anims || !tree->anims->size)
        return;
    const XAnim_s *anims = tree->anims;
    float best = 0.0f;
    for (unsigned int i = 0; i < anims->size; ++i)
    {
        const char *name = XAnimGetAnimName(anims, i);
        if (!name || !name[0] || XAnimGetNumChildren(anims, i) > 0)
            continue;
        const float weight = (float)XAnimGetWeight(tree, i);
        if (weight <= 0.01f || weight <= best)
            continue;
        best = weight;
        strncpy(out, name, outSize - 1);
        out[outSize - 1] = 0;
        *outTime = (double)XAnimGetTime(tree, i);
    }
}

// Ground a teleport destination with the actor hull: probe down from above a
// reference Z, accept only a floor around that level, and require the standing
// hull to be free. This is the dog helper's rule with the 48-high human actor
// hull; it never lands in space or inside a wall. refZ is the current origin for
// a local sidestep and the enemy origin for a clear attack spot.
bool GroundActorSpot(const actor_s *self, float x, float y, float refZ, int passEnt, float *outZ)
{
    static const float probeMins[3] = { -6.0f, -6.0f, 0.0f };
    static const float probeMaxs[3] = { 6.0f, 6.0f, 8.0f };
    const float topZ = refZ + 40.0f;
    float start[3] = { x, y, topZ };
    float end[3] = { x, y, topZ - 96.0f };
    trace_t trace;
    col_context_t context;
    G_TraceCapsule(&trace, start, probeMins, probeMaxs, end, passEnt,
        self->Physics.iTraceMask, &context);
    if (trace.startsolid || trace.allsolid || trace.fraction >= 1.0f)
        return false;
    const float floorZ = topZ - 96.0f * trace.fraction + 1.0f;
    // One step down (18) plus a little; a roof or a big drop is not the level.
    if (floorZ > refZ + 16.0f || floorZ < refZ - 28.0f)
        return false;
    float p[3] = { x, y, floorZ };
    G_TraceCapsule(&trace, p, actorMins, actorMaxs, p, passEnt,
        self->Physics.iTraceMask, &context);
    if (trace.startsolid || trace.allsolid)
        return false;
    *outZ = floorZ;
    return true;
}

// A clear attack spot around this actor's own target, the dog fix's rule for a
// human body block: 24/30/36 units (the 24-unit dog melee ring and just outside
// it, well inside the zombie melee range), 30-degree steps, with a floor at the
// target's level, a free actor hull and a line to the target that no wall/other
// body blocks. Per-zombie targeting is unchanged: target and group stay as-is.
bool FindEnemyAttackSpot(actor_s *self, sentient_s *enemy, float *out, const char **outReason)
{
    if (!enemy || !enemy->ent)
        return false;
    const float *o = self->ent->r.currentOrigin;
    const float *e = enemy->ent->r.currentOrigin;
    const float ex = e[0];
    const float ey = e[1];
    const float ez = e[2];
    float dx = o[0] - ex;
    float dy = o[1] - ey;
    float len = sqrtf(dx * dx + dy * dy);
    if (len < 1.0f)
    {
        dx = 1.0f;
        dy = 0.0f;
        len = 1.0f;
    }
    const float base = atan2f(dy, dx);
    static const int kSteps[12] = { 0, 1, -1, 2, -2, 3, -3, 4, -4, 5, -5, 6 };
    static const float kRadii[3] = { 24.0f, 30.0f, 36.0f };
    static const float kDegToRad = 0.017453292519943295f;
    trace_t trace;
    col_context_t context;
    for (int r = 0; r < 3; ++r)
    {
        for (int i = 0; i < 12; ++i)
        {
            const float angle = base + kSteps[i] * 30.0f * kDegToRad;
            const float x = ex + cosf(angle) * kRadii[r];
            const float y = ey + sinf(angle) * kRadii[r];
            const float ox = x - o[0];
            const float oy = y - o[1];
            const float moveDistSq = ox * ox + oy * oy;
            if (moveDistSq < 400.0f || moveDistSq > 96.0f * 96.0f)
                continue;
            float z;
            if (!GroundActorSpot(self, x, y, ez, enemy->ent->s.number, &z))
                continue;
            if (fabsf(z - ez) > 24.0f)
                continue;
            float p[3] = { x, y, z + 24.0f };
            float ep[3] = { ex, ey, ez + 24.0f };
            G_TraceCapsule(&trace, p, vec3_origin, vec3_origin, ep, self->ent->s.number,
                self->Physics.iTraceMask, &context);
            const bool clear = (trace.hitType == TRACE_HITTYPE_ENTITY
                    && trace.hitId == enemy->ent->s.number)
                || (trace.fraction == 1.0f && !trace.startsolid && !trace.allsolid);
            if (!clear)
                continue;
            out[0] = x;
            out[1] = y;
            out[2] = z;
            *outReason = "enemyspot";
            return true;
        }
    }
    return false;
}

// Try one destination on the ring: ground it and keep it 30 units from a close
// handle when one is defined. Returns the floor Z and writes the point.
bool TryWedgeCandidate(actor_s *self, const float *o, float dx, float dy, float radius, float *out)
{
    const float x = o[0] + dx * radius;
    const float y = o[1] + dy * radius;
    const float px = x - o[0];
    const float py = y - o[1];
    if (px * px + py * py < 400.0f) // < 20 units: not a real move
        return false;
    if (self->pCloseEnt.isDefined() && self->pCloseEnt.ent())
    {
        const float cx = x - self->pCloseEnt.ent()->r.currentOrigin[0];
        const float cy = y - self->pCloseEnt.ent()->r.currentOrigin[1];
        if (cx * cx + cy * cy < 900.0f) // keep 30 units from the close entity
            return false;
    }
    float z;
    if (!GroundActorSpot(self, x, y, o[2], self->ent->s.number, &z))
        return false;
    out[0] = x;
    out[1] = y;
    out[2] = z;
    return true;
}

// A ring around the current origin. Prefer the next path step's direction: it
// is stable while the actor is wedged (the lookahead can flip to the wrong way
// after a failed repath). If a live player/actor body is the movement hit,
// step sideways away from it first; then try the path direction, then the full
// 30-degree ring. 24/36/48 units so the destination is outside the 30-unit
// close-handle clear radius and inside one path segment.
bool FindWedgeSpot(actor_s *self, float *out, const char **outReason)
{
    const float *o = self->ent->r.currentOrigin;
    float base[2] = { 0.0f, 0.0f };
    const char *baseReason = "lookahead";
    if (self->Path.lookaheadNextNode >= 0 && self->Path.lookaheadNextNode < self->Path.wPathLen)
    {
        const pathpoint_t *next = &self->Path.pts[self->Path.lookaheadNextNode];
        base[0] = next->vOrigPoint[0] - o[0];
        base[1] = next->vOrigPoint[1] - o[1];
        baseReason = "nextpoint";
    }
    if (base[0] * base[0] + base[1] * base[1] < 16.0f)
    {
        base[0] = self->Path.lookaheadDir[0];
        base[1] = self->Path.lookaheadDir[1];
        baseReason = "lookahead";
    }
    if (base[0] * base[0] + base[1] * base[1] < 0.01f)
    {
        float fwd[3], right[3];
        YawVectors(self->ent->r.currentAngles[1], fwd, right);
        base[0] = fwd[0];
        base[1] = fwd[1];
        baseReason = "heading";
    }
    const float baseLen = sqrtf(base[0] * base[0] + base[1] * base[1]);
    if (baseLen < 0.01f)
    {
        base[0] = 1.0f;
        base[1] = 0.0f;
    }
    else
    {
        base[0] /= baseLen;
        base[1] /= baseLen;
    }

    // A live player/actor body at the movement hit: step to the side away from
    // it. The 30x30 body boxes overlap on a corner even when the centres are
    // 30 units apart, so the body can hold a corridor without any velocity.
    int blocker = -1;
    float blockerX = 0.0f;
    float blockerY = 0.0f;
    if (self->Physics.iHitEntnum >= 0 && self->Physics.iHitEntnum < MAX_GENTITIES_SV
        && self->Physics.iHitEntnum != ENTITYNUM_NONE)
    {
        gentity_s *b = &g_entities[self->Physics.iHitEntnum];
        if (b->r.inuse && (b->client || b->actor))
        {
            const float bx = b->r.currentOrigin[0] - o[0];
            const float by = b->r.currentOrigin[1] - o[1];
            if (bx * bx + by * by < 64.0f * 64.0f)
            {
                blocker = self->Physics.iHitEntnum;
                blockerX = bx;
                blockerY = by;
            }
        }
    }

    static const float kRadii[3] = { 24.0f, 36.0f, 48.0f };
    if (blocker >= 0)
    {
        // left = (-baseY, baseX); positive lateral means the body is left.
        const float lateral = blockerX * -base[1] + blockerY * base[0];
        const float sideX = lateral > 0.0f ? base[1] : -base[1];
        const float sideY = lateral > 0.0f ? -base[0] : base[0];
        for (int r = 0; r < 3; ++r)
        {
            if (TryWedgeCandidate(self, o, sideX, sideY, kRadii[r], out))
            {
                *outReason = "sidestep";
                return true;
            }
        }
    }
    for (int r = 0; r < 3; ++r)
    {
        if (TryWedgeCandidate(self, o, base[0], base[1], kRadii[r], out))
        {
            *outReason = baseReason;
            return true;
        }
    }

    // Direction preference: 0 deg, +-30, +-60, +-90, +-120, +-150, 180.
    static const int kSteps[12] = { 0, 1, -1, 2, -2, 3, -3, 4, -4, 5, -5, 6 };
    static const float kDegToRad = 0.017453292519943295f;
    for (int r = 0; r < 3; ++r)
    {
        for (int i = 1; i < 12; ++i)
        {
            const float angle = kSteps[i] * 30.0f * kDegToRad;
            const float cs = cosf(angle);
            const float sn = sinf(angle);
            const float dx = base[0] * cs - base[1] * sn;
            const float dy = base[0] * sn + base[1] * cs;
            if (TryWedgeCandidate(self, o, dx, dy, kRadii[r], out))
            {
                *outReason = "ring";
                return true;
            }
        }
    }
    return false;
}

// A one-second terrain probe for a wedged actor: can a full actor hull move 64
// units along the path direction, and where is the floor at 12/24/36/48 units?
// This tells a wall/ledge (no floor, or a floor above/below the step height)
// from a player/actor body block (floor present, hull trace hits an entity).
void LogMoveProbe(actor_s *self)
{
    const float *o = self->ent->r.currentOrigin;
    float dir[2] = { self->Path.lookaheadDir[0], self->Path.lookaheadDir[1] };
    float len = sqrtf(dir[0] * dir[0] + dir[1] * dir[1]);
    if (len < 0.01f)
    {
        float fwd[3], right[3];
        YawVectors(self->ent->r.currentAngles[1], fwd, right);
        dir[0] = fwd[0];
        dir[1] = fwd[1];
        len = sqrtf(dir[0] * dir[0] + dir[1] * dir[1]);
    }
    if (len < 0.01f)
    {
        dir[0] = 1.0f;
        dir[1] = 0.0f;
        len = 1.0f;
    }
    dir[0] /= len;
    dir[1] /= len;
    trace_t trace;
    col_context_t context;
    float start[3] = { o[0], o[1], o[2] + 1.0f };
    float end[3] = { o[0] + dir[0] * 64.0f, o[1] + dir[1] * 64.0f, o[2] + 1.0f };
    G_TraceCapsule(&trace, start, actorMins, actorMaxs, end, self->ent->s.number,
        self->Physics.iTraceMask, &context);
    const int moveHitType = (int)trace.hitType;
    const int moveHitId = trace.hitId;
    const float moveFrac = trace.fraction;

    float floors[4];
    for (int i = 0; i < 4; ++i)
    {
        const float d = 12.0f * (float)(i + 1);
        const float x = o[0] + dir[0] * d;
        const float y = o[1] + dir[1] * d;
        float top[3] = { x, y, o[2] + 40.0f };
        float bottom[3] = { x, y, o[2] - 48.0f };
        G_TraceCapsule(&trace, top, actorMins, actorMaxs, bottom, self->ent->s.number,
            self->Physics.iTraceMask, &context);
        floors[i] = (trace.startsolid || trace.allsolid || trace.fraction >= 1.0f)
            ? -9999.0f : top[2] - 88.0f * trace.fraction + 1.0f;
    }

    pathnode_t *nextNode = nullptr;
    if (Actor_HasPath(self) && self->Path.lookaheadNextNode >= 0
        && self->Path.lookaheadNextNode < self->Path.wPathLen)
    {
        const int nodeNum = self->Path.pts[self->Path.lookaheadNextNode].iNodeNum;
        if (nodeNum >= 0 && nodeNum < (int)gameWorldCurrent->path.nodeCount)
            nextNode = &gameWorldCurrent->path.nodes[nodeNum];
    }
    int lineEnt = -1;
    float lineFrac = -1.0f;
    if (nextNode)
    {
        float from[3] = { o[0], o[1], o[2] + 24.0f };
        float to[3] = { nextNode->constant.vOrigin[0], nextNode->constant.vOrigin[1],
            nextNode->constant.vOrigin[2] + 24.0f };
        G_TraceCapsule(&trace, from, vec3_origin, vec3_origin, to, self->ent->s.number,
            self->Physics.iTraceMask, &context);
        lineEnt = trace.hitType == TRACE_HITTYPE_ENTITY ? trace.hitId : -1;
        lineFrac = trace.fraction;
    }
    Com_Printf(15,
        "bo1_moveprobe: e=%d dir=%.2f,%.2f movehit=%d/%d frac=%.2f start=%d floors=%.1f,%.1f,%.1f,%.1f "
        "next=%d npos=%.1f,%.1f,%.1f lineent=%d linefrac=%.2f t=%d\n",
        self->ent->s.number, dir[0], dir[1], moveHitType, moveHitId, moveFrac, (int)trace.startsolid,
        floors[0], floors[1], floors[2], floors[3],
        nextNode ? (int)(nextNode - gameWorldCurrent->path.nodes) : -1,
        nextNode ? nextNode->constant.vOrigin[0] : 0.0f,
        nextNode ? nextNode->constant.vOrigin[1] : 0.0f,
        nextNode ? nextNode->constant.vOrigin[2] : 0.0f,
        lineEnt, lineFrac, level.time);
}

void LogMoveWedge(actor_s *self, int held, const char *reason)
{
    const int now = level.time;
    char anim[64];
    double animTime;
    DominantAnim(self, anim, sizeof(anim), &animTime);
    const float *o = self->ent->r.currentOrigin;
    const float *g = self->codeGoal.pos;
    const float *f = self->Path.vFinalGoal;
    const pathpoint_t *p0 = self->Path.wPathLen > 0 ? &self->Path.pts[0] : nullptr;
    const pathpoint_t *p1 = self->Path.wPathLen > 1 ? &self->Path.pts[1] : nullptr;
    const int lookNext = self->Path.lookaheadNextNode;
    const int negStart = self->Path.wNegotiationStartNode;
    const float speed = sqrtf(self->Physics.vVelocity[0] * self->Physics.vVelocity[0]
        + self->Physics.vVelocity[1] * self->Physics.vVelocity[1]);
    const char *script = G_SP_PlayTraceScriptName(self);
    const XModel *xmodel = G_GetModel(self->ent->model);
    const char *modelName = xmodel ? XModelGetName(xmodel) : "?";
    sentient_s *enemy = Actor_GetTargetSentient(self);

    int closeEnt = -1;
    float closeDist = -1.0f;
    if (self->pCloseEnt.isDefined() && self->pCloseEnt.ent())
    {
        closeEnt = self->pCloseEnt.ent()->s.number;
        const float dx = o[0] - self->pCloseEnt.ent()->r.currentOrigin[0];
        const float dy = o[1] - self->pCloseEnt.ent()->r.currentOrigin[1];
        const float dz = o[2] - self->pCloseEnt.ent()->r.currentOrigin[2];
        closeDist = sqrtf(dx * dx + dy * dy + dz * dz);
    }
    int enemyEnt = -1;
    float enemyDist = -1.0f;
    if (enemy && enemy->ent)
    {
        enemyEnt = enemy->ent->s.number;
        const float dx = o[0] - enemy->ent->r.currentOrigin[0];
        const float dy = o[1] - enemy->ent->r.currentOrigin[1];
        const float dz = o[2] - enemy->ent->r.currentOrigin[2];
        enemyDist = sqrtf(dx * dx + dy * dy + dz * dz);
    }
    pathnode_t *nearNode = nullptr;
    int nearIndex = -1;
    float nearDist = -1.0f;
    {
        pathsort_t nodes[8];
        const int n = Path_NodesInCylinder(o, 96.0f, 64.0f, nodes, 8, -1);
        if (n > 0)
        {
            nearNode = nodes[0].node;
            nearIndex = (int)(nearNode - gameWorldCurrent->path.nodes);
            const float dx = o[0] - nearNode->constant.vOrigin[0];
            const float dy = o[1] - nearNode->constant.vOrigin[1];
            const float dz = o[2] - nearNode->constant.vOrigin[2];
            nearDist = sqrtf(dx * dx + dy * dy + dz * dz);
        }
    }

    Com_Printf(15,
        "bo1_movewedge: e=%d model=%s script=%s anim=%s t=%.2f vel=%.1f origin=%.1f,%.1f,%.1f yaw=%.1f "
        "held=%d reason=%s state=%d sub=%d am=%d mm=%d path=%d len=%d end=%d "
        "final=%.1f,%.1f,%.1f goal=%.1f,%.1f,%.1f gr=%.1f gs=%d "
        "look=%.2f,%.2f,%.2f fa=%.1f fnext=%.1f "
        "p0=%d:%.1f,%.1f,%.1f p1=%d:%.1f,%.1f,%.1f lnext=%d nstart=%d "
        "close=%d cdist=%.1f pile=%d pileent=%d enemy=%d edist=%.1f "
        "wait=%d pwait=%d box=%.1f,%.1f,%.1f nd=%d npos=%.1f,%.1f,%.1f ndist=%.1f ntype=%d nflags=0x%x "
        "hit=%d stuck=%d gnd=%d t=%d\n",
        self->ent->s.number, modelName, script, anim, (float)animTime, speed,
        o[0], o[1], o[2], self->ent->r.currentAngles[1], held, reason,
        (int)self->eState[self->stateLevel], (int)self->eSubState[self->stateLevel],
        (int)self->eAnimMode, (int)self->moveMode, (int)Actor_HasPath(self),
        (int)self->Path.wPathLen, self->Path.iPathEndTime,
        f[0], f[1], f[2], g[0], g[1], g[2], self->codeGoal.radius, (int)self->codeGoalSrc,
        self->Path.lookaheadDir[0], self->Path.lookaheadDir[1], self->Path.lookaheadDir[2],
        self->Path.fLookaheadAmount, self->Path.fLookaheadDistToNextNode,
        p0 ? p0->iNodeNum : -1,
        p0 ? p0->vOrigPoint[0] : 0.0f, p0 ? p0->vOrigPoint[1] : 0.0f, p0 ? p0->vOrigPoint[2] : 0.0f,
        p1 ? p1->iNodeNum : -1,
        p1 ? p1->vOrigPoint[0] : 0.0f, p1 ? p1->vOrigPoint[1] : 0.0f, p1 ? p1->vOrigPoint[2] : 0.0f,
        lookNext, negStart,
        closeEnt, closeDist, self->pPileUpActor ? 1 : 0,
        self->pPileUpEnt ? self->pPileUpEnt->s.number : -1, enemyEnt, enemyDist,
        self->iTeamMoveWaitTime, self->pathWaitTime,
        self->Physics.vWishDelta[0], self->Physics.vWishDelta[1], self->Physics.vWishDelta[2],
        nearIndex,
        nearNode ? nearNode->constant.vOrigin[0] : 0.0f,
        nearNode ? nearNode->constant.vOrigin[1] : 0.0f,
        nearNode ? nearNode->constant.vOrigin[2] : 0.0f,
        nearDist, nearNode ? (int)nearNode->constant.type : -1,
        nearNode ? (unsigned int)nearNode->constant.spawnflags : 0u,
        (int)self->Physics.iHitEntnum, (int)self->Physics.bStuck,
        (int)self->Physics.bHasGroundPlane, now);
}

void Unstick(actor_s *self, int held, const char *reason)
{
    float dest[3];
    const char *spotReason = reason;
    bool found = false;
    sentient_s *enemy = Actor_GetTargetSentient(self);
    if (enemy && enemy->ent && enemy->ent->health > 0)
    {
        const float *o = self->ent->r.currentOrigin;
        const float dx = o[0] - enemy->ent->r.currentOrigin[0];
        const float dy = o[1] - enemy->ent->r.currentOrigin[1];
        const float dz = o[2] - enemy->ent->r.currentOrigin[2];
        // Only a nearby target: this is a local recovery, not a cross-map move.
        if (dx * dx + dy * dy + dz * dz < 120.0f * 120.0f)
            found = FindEnemyAttackSpot(self, enemy, dest, &spotReason);
    }
    if (!found)
        found = FindWedgeSpot(self, dest, &spotReason);
    if (!found)
    {
        s_state[self - level.actors].nextTry = level.time + 3000;
        LogMoveWedge(self, held, "noclear");
        LogMoveProbe(self);
        return;
    }
    const float *o = self->ent->r.currentOrigin;
    const float dx = dest[0] - o[0];
    const float dy = dest[1] - o[1];
    const float dz = dest[2] - o[2];
    if (dx * dx + dy * dy + dz * dz < 400.0f) // < 20 units: never a no-op move
    {
        s_state[self - level.actors].nextTry = level.time + 3000;
        LogMoveWedge(self, held, "samepos");
        LogMoveProbe(self);
        return;
    }
    Com_Printf(15,
        "bo1_moveunstick: e=%d enemy=%d from=%.1f,%.1f,%.1f to=%.1f,%.1f,%.1f "
        "held=%d reason=%s close=%d goal=%.1f,%.1f,%.1f t=%d\n",
        self->ent->s.number,
        (Actor_GetTargetSentient(self) && Actor_GetTargetSentient(self)->ent)
            ? Actor_GetTargetSentient(self)->ent->s.number : -1,
        o[0], o[1], o[2], dest[0], dest[1], dest[2], held, spotReason,
        self->pCloseEnt.isDefined() && self->pCloseEnt.ent() ? self->pCloseEnt.ent()->s.number : -1,
        self->codeGoal.pos[0], self->codeGoal.pos[1], self->codeGoal.pos[2], level.time);
    // Break the close/pile lock on both sides before moving; otherwise the next
    // think sees the same defined handle and zeroes the movement again.
    if (self->pCloseEnt.isDefined())
    {
        gentity_s *closeEnt = self->pCloseEnt.ent();
        if (closeEnt && closeEnt->actor && closeEnt->actor->pCloseEnt.isDefined()
            && closeEnt->actor->pCloseEnt.ent() == self->ent)
            closeEnt->actor->pCloseEnt.setEnt(0);
        self->pCloseEnt.setEnt(0);
    }
    self->pPileUpActor = nullptr;
    self->pPileUpEnt = nullptr;
    self->iTeamMoveWaitTime = 0;
    self->pathWaitTime = 0;
    self->Path.wDodgeEntity = ENTITYNUM_NONE;
    G_SetOrigin(self->ent, dest);
    SV_LinkEntity(self->ent);
    Vec3Copy(dest, self->Physics.vOrigin);
    self->Physics.vVelocity[0] = 0.0f;
    self->Physics.vVelocity[1] = 0.0f;
    self->Physics.vVelocity[2] = 0.0f;
    self->Physics.vWishDelta[0] = 0.0f;
    self->Physics.vWishDelta[1] = 0.0f;
    self->Physics.vWishDelta[2] = 0.0f;
    if (self->sentient)
        Sentient_InvalidateNearestNode(self->sentient);
    Actor_ClearPath(self);
    MoveWedgeState &st = s_state[self - level.actors];
    st.anchor[0] = dest[0];
    st.anchor[1] = dest[1];
    st.anchor[2] = dest[2];
    st.noProgressSince = 0;
    st.nextTry = level.time + 3000;
}
}

void G_SP_MoveWedgeRegister()
{
    s_diagMs = _Dvar_RegisterInt("bo1_movewedge_ms", 0, 0, 60000, 0,
        "TEST SWITCH (task 79): log human-zombie script=move wedges every N ms; 0 = off");
    s_unstick = _Dvar_RegisterBool("bo1_moveunstick", true, 0,
        "Task 79: unstick a human zombie that holds script=move with no progress for 2.2 s");
}

void G_SP_MoveWedgeServerFrame()
{
    if (!G_SP_IsZombieMode() || !level.actors)
        return;
    const int now = level.time;
    const bool doUnstick = !s_unstick || s_unstick->current.enabled;
    const bool diag = s_diagMs && s_diagMs->current.integer > 0;
    static int lastLevelTime = -1;
    if (now < lastLevelTime)
    {
        for (int i = 0; i < MAX_ACTORS_CAP; ++i)
            s_state[i].started = false;
    }
    lastLevelTime = now;

    for (int i = 0; i < MAX_ACTORS; ++i)
    {
        actor_s *actor = &level.actors[i];
        if (!IsLiveHumanZombie(actor))
        {
            s_state[i].started = false;
            continue;
        }
        if (!IsMoveScript(actor) || actor->ent->tagInfo
            || actor->eState[actor->stateLevel] == AIS_SCRIPTEDANIM
            || actor->eState[actor->stateLevel] == AIS_CUSTOMANIM)
        {
            s_state[i].started = false;
            continue;
        }
        const float *o = actor->ent->r.currentOrigin;
        MoveWedgeState &st = s_state[i];
        if (!st.started || st.ent != actor->ent->s.number)
        {
            ResetActor(st, actor->ent->s.number, o, now);
            continue;
        }
        const float dx = o[0] - st.anchor[0];
        const float dy = o[1] - st.anchor[1];
        const float dz = o[2] - st.anchor[2];
        const float speed = sqrtf(actor->Physics.vVelocity[0] * actor->Physics.vVelocity[0]
            + actor->Physics.vVelocity[1] * actor->Physics.vVelocity[1]);
        const float *goal = actor->codeGoal.pos;
        const float gdx = goal[0] - st.lastGoal[0];
        const float gdy = goal[1] - st.lastGoal[1];
        const float gdz = goal[2] - st.lastGoal[2];
        if (dx * dx + dy * dy + dz * dz > kProgressDistSq || speed > kSpeedEpsilon
            || gdx * gdx + gdy * gdy + gdz * gdz > 1024.0f) // a new goal gets a fresh window
        {
            st.anchor[0] = o[0];
            st.anchor[1] = o[1];
            st.anchor[2] = o[2];
            st.lastGoal[0] = goal[0];
            st.lastGoal[1] = goal[1];
            st.lastGoal[2] = goal[2];
            st.noProgressSince = 0;
            continue;
        }
        if (!st.noProgressSince)
            st.noProgressSince = now;
        const int held = now - st.noProgressSince;
        if (diag && held >= 2000 && now - st.lastLogAt >= 1000)
        {
            LogMoveWedge(actor, held, "stuck");
            LogMoveProbe(actor);
            st.lastLogAt = now;
        }
        if (!doUnstick || held < kHoldMs || now < st.nextTry)
            continue;
        if (!Actor_HasPath(actor) && !actor->pCloseEnt.isDefined())
        {
            st.nextTry = now + 2000;
            continue;
        }
        Unstick(actor, held, "move");
        st.lastLogAt = now;
    }
}
