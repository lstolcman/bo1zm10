// Task 79: unattended animation-stall detector (server side, TEST dvar, off by default).
//
// A headed 10-player soak has nobody watching the screen, so a stalled actor animation
// cannot be found by eye. This sampler runs every bo1_animstall_ms (0 = off), reads
// every weighted leaf of each live actor's server anim tree (the tree whose anim
// commands are replicated to the clients), and prints
//
//   bo1_animstall: e=<num> model=<xmodel> script=<move|combat|stop> anim=<dominant>
//                  t=<time> held=<ms> alive=1 ... leaves=<n>
//
// when NO weighted leaf's time, weight or name has changed for bo1_animstall_hold_ms
// (default 2000 ms). Tracking every leaf matters: a zombie's `ai_zombie_idle_base` is a
// static blend base at t=1.00 while the walk/aim leaves advance, so the dominant leaf
// alone would report a false stall. The hash covers all weighted leaves. Scripted holds
// (AIS_SCRIPTEDANIM) are skipped: those are intentional. The line carries
// state/species/velocity/origin so the report can tell an idle, a walk and an attack
// apart.
//
// Dead actors are sampled the same way. A death set whose weighted leaves do not change
// for the hold time prints the same line with alive=0, len=, dead_for= and z=. A death
// anim that has not advanced to its length and a body that has not dropped are flagged
// by the same fields. bo1_deadactor (the existing test-client probe) is not emitted in
// a pure soak, so this is the unattended replacement; it logs the same anim name/time
// evidence.
//
// Cost when off: one dvar pointer check per server frame. When on, one tree walk per
// actor per sample interval (500 ms in the task-79 matrix), no allocations.
#include "g_sp_animstall.h"
#include <cmath>
#include <cstring>
#include <game_mp/g_main_mp.h>
#include <game/actor.h>
#include <game_mp/actor_mp.h>
#include <game_mp/g_utils_mp.h>
#include <game_sp/g_sp_levelstart.h>
#include <game_sp/g_sp_playtrace.h>
#include <qcommon/common.h>
#include <universal/dvar.h>
#include <xanim/xanim.h>
#include <xanim/xmodel_utils.h>

namespace
{
const dvar_s *s_ms;
const dvar_s *s_holdMs;
const dvar_s *s_deadDvar;
const dvar_s *s_snapMs;
int s_lastSample = -1;
int s_lastSnap = -1;
int s_lastLevelTime = -1;

const int kMaxLeaves = 8;
struct Leaf
{
    const char *name;
    double time;
    float weight;
};

struct ActorStallSample
{
    int ent;
    unsigned int hash;
    int changedAt;
    int lastLogAt;
    char dominant[64];
    double time;
    int leaves;
};

struct DeadStallSample
{
    int ent;
    unsigned int hash;
    int changedAt;
    int lastLogAt;
    int since;
    float startZ;
    bool started;
    char dominant[64];
    double time;
    double length;
    int leaves;
};

ActorStallSample s_live[MAX_ACTORS_CAP];
DeadStallSample s_dead[MAX_ACTORS_CAP];

void ResetLive(ActorStallSample &s, int ent, int now)
{
    s.ent = ent;
    s.hash = 0;
    s.changedAt = now;
    s.lastLogAt = now - 10000;
    s.dominant[0] = 0;
    s.time = -1.0;
    s.leaves = 0;
}

void ResetDead(DeadStallSample &s, int ent, int now, float z)
{
    s.ent = ent;
    s.hash = 0;
    s.changedAt = now;
    s.lastLogAt = now - 10000;
    s.since = now;
    s.startZ = z;
    s.started = true;
    s.dominant[0] = 0;
    s.time = -1.0;
    s.length = 0.0;
    s.leaves = 0;
}

// FNV-1a over a weighted leaf set. The time and weight are quantized so a value that
// jitters below the animation sample precision does not look like progress.
unsigned int Signature(const Leaf *leaves, int count)
{
    unsigned int h = 2166136261u;
    for (int i = 0; i < count; ++i)
    {
        const char *p = leaves[i].name;
        while (p && *p)
        {
            h ^= (unsigned char)*p++;
            h *= 16777619u;
        }
        const long long t = (long long)llround(leaves[i].time * 100.0);
        const long long w = (long long)llround(leaves[i].weight * 100.0);
        h ^= (unsigned int)t;
        h *= 16777619u;
        h ^= (unsigned int)(t >> 32);
        h *= 16777619u;
        h ^= (unsigned int)w;
        h *= 16777619u;
    }
    return h;
}

// Collect every weighted leaf (max kMaxLeaves, highest weight first is not required:
// the dominant is selected separately). Returns the count and fills dominant/length.
int CollectLeaves(XAnimTree_s *tree, Leaf *leaves, char *dominant, int dominantSize,
    double *dominantTime, double *dominantLength)
{
    dominant[0] = 0;
    *dominantTime = -1.0;
    *dominantLength = 0.0;
    if (!tree || !tree->anims || !tree->anims->size)
        return 0;
    const XAnim_s *anims = tree->anims;
    int count = 0;
    float bestWeight = 0.0f;
    for (unsigned int i = 0; i < anims->size && count < kMaxLeaves; ++i)
    {
        const char *name = XAnimGetAnimName(anims, i);
        if (!name || !name[0])
            continue;
        if (XAnimGetNumChildren(anims, i) > 0) // leaves only: the playing anims
            continue;
        const float weight = (float)XAnimGetWeight(tree, i);
        if (weight <= 0.01f)
            continue;
        leaves[count].name = name;
        leaves[count].time = (double)XAnimGetTime(tree, i);
        leaves[count].weight = weight;
        ++count;
        if (weight > bestWeight)
        {
            bestWeight = weight;
            strncpy(dominant, name, dominantSize - 1);
            dominant[dominantSize - 1] = 0;
            *dominantTime = leaves[count - 1].time;
            *dominantLength = (double)XAnimGetLength(anims, i);
        }
    }
    return count;
}
}

void G_SP_AnimStallRegister()
{
    s_ms = _Dvar_RegisterInt("bo1_animstall_ms", 0, 0, 60000, 0,
        "TEST SWITCH (task 79): sample live/dead actor anim leaves every N ms; 0 = off");
    s_holdMs = _Dvar_RegisterInt("bo1_animstall_hold_ms", 2000, 100, 60000, 0,
        "TEST SWITCH (task 79): log a stall when no weighted leaf changes this long");
    s_deadDvar = _Dvar_RegisterBool("bo1_animstall_dead", true, 0,
        "TEST SWITCH (task 79): also sample dead actors (death set not advancing / body not falling)");
    // Task 79 pathfinding work: a periodic snapshot of every live actor, including the
    // state/substate the sampler normally only prints on a stall. A zombie held in a
    // scripted state (AIS_SCRIPTEDANIM is skipped by the stall detector) is visible here.
    s_snapMs = _Dvar_RegisterInt("bo1_actorsnap_ms", 0, 0, 60000, 0,
        "TEST SWITCH (task 79): log every live actor (model/script/state/anim/velocity/origin) every N ms; 0 = off");
}

void G_SP_AnimStallServerFrame()
{
    if (!G_SP_IsZombieMode() || !level.actors)
        return;
    const int now = level.time;
    if (now < s_lastLevelTime) // map restart
    {
        s_lastSample = -1;
        s_lastSnap = -1;
        for (int i = 0; i < MAX_ACTORS_CAP; ++i)
        {
            s_live[i].ent = -1;
            s_dead[i].started = false;
        }
    }
    s_lastLevelTime = now;
    // Task 79: full live-actor snapshot (pathfinding debug). Independent of the stall
    // sampler so a scripted/held state, which the sampler skips, can be seen.
    if (s_snapMs && s_snapMs->current.integer > 0
        && (s_lastSnap < 0 || now - s_lastSnap >= s_snapMs->current.integer))
    {
        s_lastSnap = now;
        Leaf snapLeaves[kMaxLeaves];
        char snapDominant[64];
        double snapTime = -1.0;
        double snapLength = 0.0;
        for (int i = 0; i < MAX_ACTORS; ++i)
        {
            const actor_s *actor = &level.actors[i];
            if (!actor->inuse || !actor->ent)
                continue;
            gentity_s *ent = actor->ent;
            const XModel *xmodel = G_GetModel(ent->model);
            const char *modelName = xmodel ? XModelGetName(xmodel) : "?";
            const char *script = G_SP_PlayTraceScriptName(actor);
            XAnimTree_s *tree = G_GetEntAnimTree(ent);
            const int count = CollectLeaves(tree, snapLeaves, snapDominant, sizeof(snapDominant), &snapTime, &snapLength);
            const float speed = sqrtf(actor->Physics.vVelocity[0] * actor->Physics.vVelocity[0]
                + actor->Physics.vVelocity[1] * actor->Physics.vVelocity[1]);
            Com_Printf(16,
                "bo1_actorsnap: e=%d model=%s script=%s state=%d sub=%d species=%d dead=%d ad=%d ap=%d anim=%s t=%.2f leaves=%d vel=%.1f origin=%.1f,%.1f,%.1f yaw=%.1f\n",
                ent->s.number, modelName, script, (int)actor->eState[actor->stateLevel],
                (int)actor->eSubState[actor->stateLevel], (int)actor->species,
                (int)(ent->health <= 0 || (int)actor->eState[actor->stateLevel] == AIS_DEATH),
                (int)actor->allowDeath, (int)actor->allowPain,
                snapDominant, (float)snapTime, count, speed,
                ent->r.currentOrigin[0], ent->r.currentOrigin[1], ent->r.currentOrigin[2],
                ent->r.currentAngles[1]);
        }
    }
    if (!s_ms || s_ms->current.integer <= 0)
        return;
    if (s_lastSample >= 0 && now - s_lastSample < s_ms->current.integer)
        return;
    s_lastSample = now;

    const int hold = s_holdMs ? s_holdMs->current.integer : 2000;
    const bool sampleDead = !s_deadDvar || s_deadDvar->current.enabled;
    Leaf leaves[kMaxLeaves];
    char dominant[64];
    double domTime = -1.0;
    double domLength = 0.0;
    for (int i = 0; i < MAX_ACTORS; ++i)
    {
        const actor_s *actor = &level.actors[i];
        if (!actor->inuse || !actor->ent)
        {
            s_live[i].ent = -1;
            s_dead[i].started = false;
            continue;
        }
        gentity_s *ent = actor->ent;
        const int state = (int)actor->eState[actor->stateLevel];
        const int sub = (int)actor->eSubState[actor->stateLevel];
        const char *script = G_SP_PlayTraceScriptName(actor);
        const XModel *xmodel = G_GetModel(ent->model);
        const char *modelName = xmodel ? XModelGetName(xmodel) : script;
        XAnimTree_s *tree = G_GetEntAnimTree(ent);
        const int count = CollectLeaves(tree, leaves, dominant, sizeof(dominant), &domTime, &domLength);
        if (count == 0)
            continue;
        const unsigned int hash = Signature(leaves, count);

        const bool dead = ent->health <= 0 || state == AIS_DEATH;
        if (!dead)
        {
            s_dead[i].started = false;
            ActorStallSample &s = s_live[i];
            if (s.ent != ent->s.number)
                ResetLive(s, ent->s.number, now);
            if (hash != s.hash)
            {
                s.hash = hash;
                s.changedAt = now;
                strncpy(s.dominant, dominant, sizeof(s.dominant) - 1);
                s.dominant[sizeof(s.dominant) - 1] = 0;
                s.time = domTime;
                s.leaves = count;
            }
            const int held = now - s.changedAt;
            // Task 79 window/vault: AIS_SCRIPTEDANIM was skipped completely, so a
            // traverse leaf held at its last frame (the window vault never completing)
            // was invisible to the stall sampler. Log a scripted traverse that stays
            // at t>=0.99 for the hold time; other scripted anims stay excluded.
            const bool scriptedTraverse = state == AIS_SCRIPTEDANIM
                && s.time >= 0.99
                && (strstr(s.dominant, "traverse") != nullptr || strstr(s.dominant, "window") != nullptr);
            if (held >= hold && (state != AIS_SCRIPTEDANIM || scriptedTraverse) && now - s.lastLogAt >= 1000)
            {
                const float speed = sqrtf(actor->Physics.vVelocity[0] * actor->Physics.vVelocity[0]
                    + actor->Physics.vVelocity[1] * actor->Physics.vVelocity[1]);
                Com_Printf(16,
                    "%s: e=%d model=%s script=%s anim=%s t=%.2f held=%d alive=1 state=%d sub=%d species=%d vel=%.1f leaves=%d origin=%.1f,%.1f,%.1f\n",
                    scriptedTraverse ? "bo1_traversestall" : "bo1_animstall",
                    ent->s.number, modelName, script, s.dominant, (float)s.time, held, state, sub,
                    (int)actor->species, speed, count,
                    ent->r.currentOrigin[0], ent->r.currentOrigin[1], ent->r.currentOrigin[2]);
                s.lastLogAt = now;
            }
            continue;
        }

        if (!sampleDead)
            continue;
        DeadStallSample &d = s_dead[i];
        if (!d.started || d.ent != ent->s.number)
            ResetDead(d, ent->s.number, now, ent->r.currentOrigin[2]);
        if (hash != d.hash)
        {
            d.hash = hash;
            d.changedAt = now;
            strncpy(d.dominant, dominant, sizeof(d.dominant) - 1);
            d.dominant[sizeof(d.dominant) - 1] = 0;
            d.time = domTime;
            d.length = domLength;
            d.leaves = count;
        }
        const int held = now - d.changedAt;
        const bool atEnd = d.length > 0.0 && d.time >= d.length - 0.05;
        const float fell = d.startZ - ent->r.currentOrigin[2];
        if (held >= hold && !atEnd && now - d.lastLogAt >= 1000)
        {
            Com_Printf(16,
                "bo1_animstall: e=%d model=%s script=%s anim=%s t=%.2f len=%.2f held=%d alive=0 dead_for=%d state=%d g=%.0f fell=%.1f tr=%d leaves=%d origin=%.1f,%.1f,%.1f\n",
                ent->s.number, modelName, script, d.dominant, (float)d.time, d.length, held,
                now - d.since, state, actor->Physics.fGravity, fell, (int)ent->s.lerp.pos.trType,
                count, ent->r.currentOrigin[0], ent->r.currentOrigin[1], ent->r.currentOrigin[2]);
            d.lastLogAt = now;
        }
    }
}
