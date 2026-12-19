#include "cg_anim_commands.h"
#include "cg_local_mp.h"
#include "cg_ents_mp.h"
#include <qcommon/msg_anim_commands.h>
#include <qcommon/msg.h>
#include <qcommon/dobj_management.h>
#include <xanim/xanim.h>
#include <xanim/xanim_clientnotify.h>
#include <ragdoll/ragdoll.h>
#include <algorithm>
#include <cstdint>
#include <game_sp/g_sp_measure.h>
#include <game_mp/g_main_mp.h>
#include <game_mp/actor_mp.h>
#include <game/actor_scripted.h>
#include <game_sp/actor_sp_ext.h>
#include <universal/com_math.h>

namespace
{
    // Keep MP structure layouts intact. These are the SP additions to clSnapshot_t,
    // clientActive_t and snapshot_s (SP 0x008851F0, 0x005D7A30), indexed alongside KB's snapshots.
    struct ParsedCommands
    {
        int messageNum;
        unsigned int first;
        int count;
    };
    // Task 47: why a command was not applied (bo1_animcmd_debug counters and lines).
    enum AnimCmdDropReason
    {
        ANIMCMD_DROP_OUT_OF_ORDER,  // command older than this entity's replay watermark
        ANIMCMD_DROP_NO_DOBJ,       // no client DObj for the entity (yet)
        ANIMCMD_DROP_NO_TREE,       // DObj without an anim tree
        ANIMCMD_DROP_UNRESOLVED,    // name hash not in this tree
        ANIMCMD_DROP_ROOT,          // type 5 KnobAll naming its own root
        ANIMCMD_DROP_INDEX_NONLEAF, // index-encoded command landing on a leaf
        ANIMCMD_DROP_INDEX_RANGE,   // anim index outside the tree
        ANIMCMD_DROP_COUNT
    };
    // Task 79: ResolveAnimHash used to return 0 both for "not found" and for the tree's root
    // node (index 0). The server's ClearAnim(%root) command is the only root clear the actor
    // scripts issue, so every one of those was counted unresolved and skipped on the client
    // (the only named unresolved hash on the Phase 2 cells is FNV-1a("root")). Keep a distinct
    // sentinel so index 0 can be applied.
    constexpr unsigned int kAnimHashNotFound = 0xFFFFFFFFu;
    // issue #54: a pending command that cannot attach yet (no DObj/tree or a transient bad index)
    // gets a short grace period; older deferred history must not retry forever or crowd out new
    // commands. Count/log its drop once on the first retry, then expire it after this wait.
    constexpr int kAnimCmdPendingRetryMs = 2000;
    struct SnapshotCommands
    {
        const snapshot_s *snapshot;
        int count;
        AnimCommand commands[2048];
        unsigned int hashes[2048];
        bool done[2048];
        int retrySince[2048];
    };
    struct ClientCommands
    {
        unsigned int next;
        AnimCommand ring[4096];
        unsigned int ringHashes[4096];
        ParsedCommands parsed[32];
        SnapshotCommands snapshots[2];
        // Task 79: every command parsed since the last frame's replay. The two snapshot batches
        // above serve the actor entity-reset rebuild; the frame replay drains this list so an
        // intermediate snapshot's commands (parsed but whose batch slot was overwritten) are not
        // lost before they are applied.
        SnapshotCommands pending;
        int lastTime;
        // Task 47: the replay watermark per entity (networked entity number). The old global
        // watermark dropped a command this client had not applied for that entity whenever another
        // entity had already replayed a later one, leaving the pose stuck on both host and client.
        int entityTime[MAX_CL_ENTNUM];
        // bo1: entities that applied at least one command in this frame's replay. The one-tick
        // advance of entityTime happens once per frame for these (after both snapshot passes),
        // not per batch: a script that starts several anims at the same server time (the front
        // end seated guy: enter + body + loop at one t) had every command after the first
        // dropped as out_of_order, because the first one had already moved the watermark to t+1.
        bool passApplied[MAX_CL_ENTNUM];
        int readCount;
        int replayCount;
        int lastLogTime;
        int lastDropLogTime;
        // Task 79: the parse-ring index one past the last command copied into a snapshot batch.
        // CL_SP_GetAnimCommands used to copy only the commands parsed from the snapshot being read;
        // commands parsed from intermediate snapshots (the client runs at 12 fps and the server
        // sends more snapshots per frame) were never copied into any batch and never applied, even
        // though the server had already stopped re-sending them after the ack. That lost a newer
        // sprint/walk group while an older attack had been applied (Moon/Temple).
        unsigned int ringRead;
        // Task 47: an actor command dropped as out_of_order, waiting for any later applied command.
        struct Loss { int ent; int cmdTime; int dropTime; } losses[32];
        // Task 47: why commands were not applied (see AnimCmdDropReason) and how many lines of each
        // were logged. Counted always (trivial), printed with bo1_animcmd_debug.
        int drops[ANIMCMD_DROP_COUNT];
        int dropLogs[ANIMCMD_DROP_COUNT];
        // issue #54: bounded log count for pending commands that aged out after their retry grace.
        int expireLogs;
        // Task 79: the last applied positive-weight pose command per entity (type 3/4/5). A
        // finished one-shot leaf is only a legitimate held end pose while this command's own
        // node is the visible leaf; a newer walk/sprint command that did not take over the
        // weighted tree must not suppress the stall report (Moon/Temple stale attack pose).
        unsigned int lastPoseAnim[MAX_CL_ENTNUM];
        int lastPoseTime[MAX_CL_ENTNUM];
        bool lastPoseValid[MAX_CL_ENTNUM];
    };
    ClientCommands clients[MAX_LOCAL_CLIENTS];
    const dvar_s *cg_defensive_anim_delay;

    // Task 47 (permanent, off by default): '+set bo1_animcmd_debug 1'. Every command the client does
    // not apply is counted by reason; the first 40 of each reason are logged. A stalled-pose detector
    // reports a living actor whose weighted leaf anim times stop advancing.
    const dvar_s *s_animCmdDebug;
    int s_nextAnimStallSample;

    bool AnimCmdDebugOn()
    {
        if (!s_animCmdDebug)
        {
            const dvar_s *dvar = Dvar_FindVar("bo1_animcmd_debug");
            if (dvar && dvar->type == DVAR_TYPE_BOOL)
                s_animCmdDebug = dvar;
        }
        return s_animCmdDebug && s_animCmdDebug->current.enabled;
    }

    const char *const s_animCmdDropNames[ANIMCMD_DROP_COUNT] =
    {
        "out_of_order", "no_dobj", "no_tree", "unresolved", "root_equals_anim", "index_nonleaf", "index_range",
    };

    unsigned int ResolveAnimHash(const XAnim_s *anims, unsigned int hash);

    void ProbeAnimCommandDrop(int localClientNum, AnimCmdDropReason reason, const AnimCommand &command,
        unsigned int anim, const char *name)
    {
        ClientCommands &client = clients[localClientNum];
        ++client.drops[reason];
        // Task 47: an actor command that was never applied and is now dropped is only a problem if
        // nothing else repairs that entity's pose. Watch it for 2 s (ProbeAnimStalls reports it).
        // Only an entity that has never had any command applied can lose its first pose this way; a
        // command older than an entity that is already animating is a re-sent window duplicate.
        if (reason == ANIMCMD_DROP_OUT_OF_ORDER && client.entityTime[command.entnum] == 0)
        {
            const centity_s *cent = CG_GetEntity(localClientNum, command.entnum);
            if (cent && cent->nextState.eType == ET_ACTOR)
            {
                bool known = false;
                ClientCommands::Loss *free = nullptr;
                for (ClientCommands::Loss &loss : client.losses)
                {
                    known = known || (loss.ent == command.entnum && loss.cmdTime == command.startTime);
                    if (!loss.ent && !free)
                        free = &loss;
                }
                if (!known && free)
                {
                    free->ent = command.entnum;
                    free->cmdTime = command.startTime;
                    free->dropTime = CG_GetLocalClientGlobals(localClientNum)->time;
                }
            }
        }
        if (!AnimCmdDebugOn() || client.dropLogs[reason] >= 40)
            return;
        ++client.dropLogs[reason];
        const cg_s *cg = CG_GetLocalClientGlobals(localClientNum);
        Com_Printf(15, "bo1_animcmd_drop: t=%d ent=%d reason=%s type=%d anim=%u name=%s cmdtime=%d watermark=%d\n",
            cg->time, command.entnum, s_animCmdDropNames[reason], command.type, anim, name ? name : "?",
            command.startTime, client.lastTime);
    }

    // Task 79: coarse animation family of a pose command's node name. The stall guard only
    // compares families, so an older attack variant left by a rebuild is not reported as a
    // move/attack stalemate, while a newer walk/sprint that never replaced the attack is.
    int AnimPoseCategory(const char *name)
    {
        if (!name || !name[0])
            return 0;
        if (strstr(name, "attack"))
            return 1;
        if (strstr(name, "sprint") || strstr(name, "walk") || strstr(name, "run")
            || strstr(name, "traverse") || !strcmp(name, "combatrun"))
            return 2;
        if (strstr(name, "idle"))
            return 3;
        if (strstr(name, "death"))
            return 4;
        return 5;
    }

    // Task 47: sum of weight * time over the tree's weighted leaves; a playing animation changes it
    // every frame, a frozen pose repeats it bit-exactly. finished = every weighted leaf is at the
    // end of its clip (a one-shot holding its last frame, e.g. a door pound, is not a stall).
    // Task 79: the weight is the leaf's share of the final pose (G_SP_MeasureEffectiveWeight), not
    // its own XAnimGetWeight. The generic_human tree keeps inactive branches (exposed_modern) at
    // goal weight 0 whose idle leaves still read their own weight 1 and time 0; those leaves are
    // not on screen, never advance, and used to defeat `finished` for a finished attack hold.
    float AnimStallSignature(const XAnimTree_s *tree, bool *weighted, bool *finished)
    {
        const XAnim_s *anims = XAnimGetAnims(tree);
        const unsigned int count = XAnimGetAnimTreeSize(anims);
        float sum = 0.0f;
        *weighted = false;
        *finished = true;
        for (unsigned int anim = 1; anim < count; ++anim)
        {
            if (XAnimGetNumChildren(anims, anim))
                continue;
            if (!XAnimGetInfoIndex(tree, anim))
                continue;
            const float weight = G_SP_MeasureEffectiveWeight(tree, anim);
            if (weight <= 0.001f)
                continue;
            *weighted = true;
            const float time = (float)XAnimGetTime(tree, anim);
            if (time < 0.999f)
                *finished = false;
            sum += time * weight;
        }
        return sum;
    }

    // Task 79: the leaves actually on screen, with their effective weight, so a stall line and its
    // stalltree can be read without being misled by zero-weight inactive branches.
    void FormatEffectiveLeaves(const XAnimTree_s *tree, char *out, int size)
    {
        int used = 0;
        out[0] = 0;
        const XAnim_s *anims = XAnimGetAnims(tree);
        const unsigned int count = anims ? XAnimGetAnimTreeSize(anims) : 0;
        for (unsigned int anim = 1; anim < count && used < size - 1; ++anim)
        {
            if (XAnimGetNumChildren(anims, anim) || !XAnimGetInfoIndex(tree, anim))
                continue;
            const float weight = G_SP_MeasureEffectiveWeight(tree, anim);
            if (weight <= 0.001f)
                continue;
            const int n = _snprintf_s(out + used, size - used, _TRUNCATE, "%s%s:%.2f:%.3f", used ? "," : "",
                XAnimGetAnimNodeName(anims, anim), weight, (float)XAnimGetTime(tree, anim));
            if (n < 0)
                break;
            used += n;
        }
        if (!used)
            strcpy_s(out, size, "-");
    }

    // Task 47b (bug 2026-11-29): the info chain of a stalled weighted leaf, leaf to tree root. A node
    // whose weight or rate is 0 above a weighted leaf stops XAnimUpdateTimeAndNotetrack before the
    // leaf is advanced (its own weight can still read 1.0), which is what the frozen pose looks like.
    void LogAnimNodeChain(const XAnimTree_s *tree, int ent, int time, const char *label, unsigned int anim)
    {
        const XAnim_s *anims = XAnimGetAnims(tree);
        int depth = 0;
        for (unsigned int infoIndex = XAnimGetInfoIndex(tree, anim); infoIndex; )
        {
            if (++depth > 64)
                break;
            const XAnimInfo *info = GetAnimInfo((int)infoIndex);
            const XAnimState *state = &info->state;
            const char *name = info->animIndex < anims->size
                ? XAnimGetAnimNodeName(anims, info->animIndex) : "?";
            Com_Printf(15, "bo1_animcmd_chain: t=%d ent=%d %s info=%u anim=%u name=%s leaf=%d"
                " weight=%.3f goal=%.3f goalTime=%.3f rate=%.3f time=%.3f oldTime=%.3f cycle=%d"
                " parent=%u flags=0x%x\n", time, ent, label, infoIndex, info->animIndex, name ? name : "?",
                info->animToModel ? 1 : 0, state->weight, state->goalWeight, state->goalTime, state->rate,
                state->currentAnimTime, state->oldTime, (int)state->cycleCount, info->parent,
                info->animToModel ? 0 : info->animParent.flags);
            infoIndex = info->parent;
        }
    }

    // Task 47b (bug 2026-11-29): every weighted leaf of a stalled tree with its own state, so a node
    // frozen at time 0/1 can be told from a sync group that stopped advancing.
    // Task 79: "weighted" is the effective (on-screen) share; the leaf's own weight is printed too.
    void LogStallTree(const XAnimTree_s *tree, int ent, int time, const char *label)
    {
        const XAnim_s *anims = XAnimGetAnims(tree);
        const unsigned int count = XAnimGetAnimTreeSize(anims);
        Com_Printf(15, "bo1_animcmd_stalltree: t=%d ent=%d %s animsize=%u\n", time, ent, label, count);
        for (unsigned int anim = 1; anim < count; ++anim)
        {
            if (XAnimGetNumChildren(anims, anim))
                continue;
            if (!XAnimGetInfoIndex(tree, anim))
                continue;
            const float eff = G_SP_MeasureEffectiveWeight(tree, anim);
            if (eff <= 0.001f)
                continue;
            const char *name = XAnimGetAnimNodeName(anims, anim);
            Com_Printf(15, "bo1_animcmd_stallleaf: t=%d ent=%d %s anim=%u name=%s weight=%.3f eff=%.3f"
                " time=%.3f\n", time, ent, label, anim, name ? name : "?", (float)XAnimGetWeight(tree, anim),
                eff, (float)XAnimGetTime(tree, anim));
            LogAnimNodeChain(tree, ent, time, label, anim);
        }
    }

    struct AnimStallSample
    {
        float signature;
        float origin[3];
        float freezeOrigin[3];
        int frozenSince;
        int lastLog;
        int serverTime;
    };
    AnimStallSample s_animStall[MAX_GENTITIES];
    int s_stallActors, s_stallWeighted;
    int s_nextStallHeartbeat, s_lastStallHeartbeat;

    // Task 47: a living actor whose client tree stops advancing for >= 1 s. Calls the "last commands"
    // from the parse ring so a lost command can be told from a server that stopped storing them.
    void ProbeAnimStalls(int localClientNum)
    {
        if (!AnimCmdDebugOn())
            return;
        cg_s *cg = CG_GetLocalClientGlobals(localClientNum);
        if (!cg->nextSnap || (cg->time < s_nextAnimStallSample && cg->time >= s_nextAnimStallSample - 1000))
            return;
        s_nextAnimStallSample = cg->time + 250;
        ClientCommands &client = clients[localClientNum];
        s_stallActors = s_stallWeighted = 0;
        for (int num = 0; num < cg->nextSnap->numEntities; ++num)
        {
            const entityState_s *es = &cg->nextSnap->entities[num];
            const int ent = es->number;
            if (es->eType != ET_ACTOR || ent < 0 || ent >= MAX_GENTITIES)
                continue;
            DObj *obj = Com_GetClientDObj(ent, localClientNum);
            const XAnimTree_s *tree = obj ? DObjGetTree(obj) : nullptr;
            if (!tree || !tree->anims)
                continue;
            ++s_stallActors;
            bool weighted, finished;
            const float signature = AnimStallSignature(tree, &weighted, &finished);
            if (!weighted)
                continue;
            ++s_stallWeighted;
            AnimStallSample &sample = s_animStall[ent];
            const centity_s *cent = CG_GetEntity(localClientNum, ent);
            const float *origin = cent->pose.origin;
            const bool same = sample.signature == signature;
            const bool moved = sample.freezeOrigin[0] != origin[0] || sample.freezeOrigin[1] != origin[1]
                || sample.freezeOrigin[2] != origin[2];
            // Task 79: a finished one-shot is only an intended held end pose (the door pound waits
            // at the barrier) when the newest positive-weight pose command is that same visible
            // leaf. A newer walk/sprint command that did not take over the tree leaves the old
            // finished attack on screen; do not let `finished` hide it. Compare against the newest
            // *parsed* pose command too: if the client applied an older attack after it (the
            // entity-reset replay regression), lastPose alone would look like a legitimate hold.
            bool newestParsed = false;
            unsigned int newestParsedAnim = 0;
            int newestParsedTime = -1;
            for (int back = 1; back < client.next && back <= 4096; ++back)
            {
                const AnimCommand &command = client.ring[(client.next - back) & 4095];
                if (command.entnum != ent || command.type < 3 || command.type > 5 || command.weight <= 0.001f)
                    continue;
                if (cg_defensive_anim_delay->current.enabled && command.startTime > cg->time)
                    continue;
                const unsigned int hash = client.ringHashes[(client.next - back) & 4095];
                const unsigned int anim = hash ? ResolveAnimHash(tree->anims, hash) : command.anim;
                if (anim == kAnimHashNotFound || anim >= tree->anims->size)
                    continue;
                if (command.startTime > newestParsedTime)
                {
                    newestParsedTime = command.startTime;
                    newestParsedAnim = anim;
                    newestParsed = true;
                }
            }
            const char *newestName = newestParsed && newestParsedAnim < tree->anims->size
                ? XAnimGetAnimNodeName(tree->anims, newestParsedAnim) : nullptr;
            const char *poseName = client.lastPoseValid[ent] && client.lastPoseAnim[ent] < tree->anims->size
                ? XAnimGetAnimNodeName(tree->anims, client.lastPoseAnim[ent]) : nullptr;
            const int newestCategory = AnimPoseCategory(newestName);
            const int poseCategory = AnimPoseCategory(poseName);
            const bool newerPose = client.lastPoseValid[ent] && newestParsed && newestParsedTime > client.lastPoseTime[ent];
            const bool newestUnapplied = newerPose && newestParsedTime + 500 <= cg->time
                && newestCategory && poseCategory && newestCategory != poseCategory;
            bool poseHeld = false;
            if (client.lastPoseValid[ent] && G_SP_MeasureEffectiveWeight(tree, client.lastPoseAnim[ent]) > 0.001f
                && (float)XAnimGetTime(tree, client.lastPoseAnim[ent]) >= 0.999f)
                poseHeld = true;
            if (same && finished && poseHeld && !newestUnapplied)
            {
                sample.frozenSince = 0;
                continue;
            }
            if (!same)
            {
                sample.frozenSince = 0;
                sample.freezeOrigin[0] = origin[0];
                sample.freezeOrigin[1] = origin[1];
                sample.freezeOrigin[2] = origin[2];
            }
            else if (!sample.frozenSince)
            {
                sample.frozenSince = cg->time;
            }
            sample.signature = signature;
            sample.serverTime = cg->time;
            if (!sample.frozenSince || cg->time - sample.frozenSince < 1000 || cg->time - sample.lastLog < 2000)
                continue;
            sample.lastLog = cg->time;
            char anims[512];
            G_SP_FormatWeightedAnims(tree, anims, sizeof(anims));
            char effAnims[512];
            FormatEffectiveLeaves(tree, effAnims, sizeof(effAnims));
            char pose[128] = "-";
            if (client.lastPoseValid[ent] && client.lastPoseAnim[ent] < tree->anims->size)
                _snprintf_s(pose, sizeof(pose), _TRUNCATE, "%s:t%.3f:time%d",
                    XAnimGetAnimNodeName(tree->anims, client.lastPoseAnim[ent]),
                    (float)XAnimGetTime(tree, client.lastPoseAnim[ent]), client.lastPoseTime[ent]);
            // Task 47b (bug 2026-11-29): the ring entries for this entity with the command fields the
            // pose depended on (a type-5 root or a 0 rate is invisible in the old startTime:type list).
            char ring[1024];
            int used = ring[0] = 0;
            for (int back = 1; back < client.next && back <= 4096 && used < (int)sizeof(ring) - 64; ++back)
            {
                const AnimCommand &command = client.ring[(client.next - back) & 4095];
                if (command.entnum != ent)
                    continue;
                const unsigned int hash = client.ringHashes[(client.next - back) & 4095];
                const unsigned int resolved = hash ? ResolveAnimHash(tree->anims, hash) : command.anim;
                const char *name = resolved != kAnimHashNotFound && resolved < tree->anims->size
                    ? XAnimGetAnimNodeName(tree->anims, resolved) : "?";
                const char *rootName = command.root && command.root < tree->anims->size
                    ? XAnimGetAnimNodeName(tree->anims, command.root) : "-";
                const int written = _snprintf_s(ring + used, sizeof(ring) - used, _TRUNCATE,
                    "%s%d:T%d:%s:root%s:w%.2f:r%.2f:f%d", used ? "," : "", command.startTime,
                    command.type, name ? name : "?", rootName ? rootName : "?", command.weight,
                    command.rate, command.flags);
                if (written < 0)
                    break;
                used += written;
            }
            Com_Printf(15, "bo1_animcmd_stall: t=%d ent=%d eType=%d frozen=%dms moved=%d origin %.1f %.1f %.1f"
                " anims %s effanims %s pose %s unapplied=%d lastcmds %s\n", cg->time, ent, (int)es->eType,
                cg->time - sample.frozenSince, moved ? 1 : 0, origin[0], origin[1], origin[2], anims, effAnims,
                pose, newestUnapplied ? 1 : 0, used ? ring : "-");
            LogStallTree(tree, ent, cg->time, "client");
            // Task 47b (bug 2026-11-29): on a listen host, the same actor's server tree, to tell a
            // client-only replay defect from a pose the server itself is holding still.
            if (com_sv_running && com_sv_running->current.enabled && ent >= 0 && ent < MAX_GENTITIES_SV
                && g_entities[ent].r.inuse && g_entities[ent].s.eType == ET_ACTOR && g_entities[ent].actor)
            {
                const XAnimTree_s *serverTree = G_GetActorAnimTree(g_entities[ent].actor);
                if (serverTree && serverTree->anims)
                {
                    char serverAnims[512];
                    G_SP_FormatWeightedAnims(serverTree, serverAnims, sizeof(serverAnims));
                    Com_Printf(15, "bo1_animcmd_stallserver: t=%d ent=%d anims %s\n",
                        cg->time, ent, serverAnims);
                    LogStallTree(serverTree, ent, cg->time, "server");
                }
            }
        }
        // Task 47: a command dropped as out_of_order that nothing repaired within 2 s: the entity kept
        // its old pose while the server moved it. This is the "zombie anim is STILL" condition.
        for (ClientCommands::Loss &loss : client.losses)
        {
            if (!loss.ent || cg->time - loss.dropTime < 2000)
                continue;
            DObj *obj = Com_GetClientDObj(loss.ent, localClientNum);
            const XAnimTree_s *tree = obj ? DObjGetTree(obj) : nullptr;
            char anims[512] = "-";
            if (tree && tree->anims)
                G_SP_FormatWeightedAnims(tree, anims, sizeof(anims));
            const centity_s *cent = CG_GetEntity(localClientNum, loss.ent);
            Com_Printf(15, "bo1_animcmd_lost: t=%d ent=%d cmdtime=%d dropped=%dms origin %.1f %.1f %.1f anims %s\n",
                cg->time, loss.ent, loss.cmdTime, cg->time - loss.dropTime, cent->pose.origin[0],
                cent->pose.origin[1], cent->pose.origin[2], anims);
            loss = {};
        }
        // Heartbeat: proves the detector sampled this many actor trees (it logs nothing while healthy).
        if (!s_nextStallHeartbeat || cg->time >= s_nextStallHeartbeat
            || cg->time < s_lastStallHeartbeat)
        {
            s_nextStallHeartbeat = cg->time + 30000;
            s_lastStallHeartbeat = cg->time;
            Com_Printf(15, "bo1_animcmd_watch: t=%d actors=%d weighted=%d drops ooo=%d unresolved=%d\n",
                cg->time, s_stallActors, s_stallWeighted, client.drops[ANIMCMD_DROP_OUT_OF_ORDER],
                client.drops[ANIMCMD_DROP_UNRESOLVED]);
        }
    }

    // zombies: the wire carries AnimCommandNameHash(name), not the index: a network client builds
    // its animtree from the cgame script set, which is smaller than the server's game script set,
    // so the server index names a different animation here. Resolve the name against this tree.
    unsigned int ResolveAnimHash(const XAnim_s *anims, unsigned int hash)
    {
        struct Entry
        {
            const XAnim_s *anims;
            unsigned int hash;
            unsigned int anim;
        };
        static Entry cache[256];
        Entry &slot = cache[(hash ^ (unsigned int)(uintptr_t)anims) & 255];
        if (slot.anims == anims && slot.hash == hash)
            return slot.anim;
        unsigned int found = 0;
        bool resolved = false;
        const unsigned int count = XAnimGetAnimTreeSize(anims);
        for (unsigned int anim = 0; anim < count; ++anim)
        {
            if (AnimCommandNameHash(XAnimGetAnimNodeName(anims, anim)) == hash)
            {
                found = anim;
                resolved = true;
                break;
            }
        }
        slot.anims = anims;
        slot.hash = hash;
        slot.anim = resolved ? found : kAnimHashNotFound;
        if (!resolved)
        {
            static unsigned int missing[8];
            static int missingCount;
            bool known = false;
            for (int i = 0; i < missingCount; ++i)
                known = known || missing[i] == hash;
            if (!known && missingCount < ARRAY_COUNT(missing))
            {
                missing[missingCount++] = hash;
                Com_Printf(14, "bo1_animcmd: anim name hash %u not in this tree (size %u), command skipped\n",
                    hash, count);
            }
        }
        return slot.anim;
    }

    SnapshotCommands *FindCommands(int localClientNum, const snapshot_s *snapshot)
    {
        if (!snapshot)
            return nullptr;
        for (SnapshotCommands &commands : clients[localClientNum].snapshots)
            if (commands.snapshot == snapshot)
                return &commands;
        return nullptr;
    }

    // zombies: advance a newly commanded anim (SP 0x00584000). Only a node at time zero
    // is advanced. The exe clamps at .999 even for looping animations and delivers notetracks.
    void CG_AdvanceAnimCommand(DObj *obj, unsigned int anim, int elapsed)
    {
        XAnimTree_s *tree = DObjGetTree(obj);
        if (!tree->children)
            return;
        unsigned int index = XAnimGetInfoIndex(tree, anim);
        if (!index)
            return;
        XAnimInfo *info = GetAnimInfo(index);
        if (info->state.currentAnimTime != 0.0f)
            return;
        float time = (float)(elapsed * 0.001f * XAnimGetAverageRateFrequency(tree, index) * info->state.rate);
        time = (std::max)(0.0f, (std::min)(time, 0.999f));
        info->state.currentAnimTime = time;
        if (time > 0.0f && info->state.goalWeight != 0.0f)
            XAnimProcessClientNotify(info, elapsed * 0.001f);
        info->state.oldTime = time;
    }

    // zombies: command dispatch (SP 0x00525AB0). Types 7/8 have wire encodings but
    // this exe's dispatch handles ONLY 1..6; keep that distinction.
    // Task 79: false when the command was intentionally not applied (server-driven anims or a
    // running ragdoll), so the stall detector does not record a pose request the tree never saw.
    bool CG_ApplyAnimCommand(int localClientNum, DObj *obj, XAnimTree_s *tree, const AnimCommand &command)
    {
        if (ai_useServerAnims->current.enabled || ai_useServerAnimsEntity->current.integer == command.entnum)
            return false;
        cg_s *cg = CG_GetLocalClientGlobals(localClientNum);
        int elapsed = (std::max)(0, cg->time - command.startTime);
        centity_s *cent = CG_GetEntity(localClientNum, command.entnum);
        // KB stores a RagdollBody pointer in the handle; SP 0x004A98D0 resolves an index.
        if (cent->pose.isRagdoll && cent->pose.ragdollHandle > 0
            && ((RagdollBody *)cent->pose.ragdollHandle)->state >= BS_RUNNING)
            return false;
        XAnimClientNotifyList notifies;
        DObjSetClientNotifies(&notifies);
        // Task 47: a goal-weight command whose wire rate decoded to 0 freezes the node at its current
        // time (DObjUpdateClientInfo advances by frametime * rate) while the snapshot keeps moving the
        // entity: the reported "animation is STILL". Log the ones that matter.
        if (AnimCmdDebugOn() && command.type >= 3 && command.type <= 5 && command.weight > 0.001f
            && command.rate <= 0.0f)
        {
            static int s_rateZeroLogged;
            if (s_rateZeroLogged < 60)
            {
                ++s_rateZeroLogged;
                Com_Printf(15, "bo1_animcmd_rate0: t=%d ent=%d type=%d anim=%u name=%s weight=%.3f rate=%.3f"
                    " cmdtime=%d\n", cg->time, command.entnum, command.type, command.anim,
                    XAnimGetAnimNodeName(XAnimGetAnims(tree), command.anim), command.weight, command.rate,
                    command.startTime);
            }
        }
        unsigned int notifyType = command.weight > 0.001f ? 2 : 0;
        int restart = (command.flags >> 1) & 1;
        // zombies: jump table SP 0x00525E20. Type 1: flag 1 -> XAnimClearTree 0x0041F500 (the node and its
        // subtree, KB XAnimClearTreeGoalWeights), else 0x0050B0C0 (the node only, KB XAnimClearGoalWeight).
        // Type 2 (entry 0x00525BB4) -> 0x00665890, the root's children (KB XAnimClearTreeGoalWeightsStrict),
        // as the server's animscripted clear (actor_scripted.cpp). KB had types 1-else and 2 swapped.
        switch (command.type)
        {
        case 1:
            if (command.flags & 1)
                XAnimClearTreeGoalWeights(tree, command.anim, command.time, -1);
            else
                XAnimClearGoalWeight(tree, command.anim, command.time, (unsigned short)-1);
            break;
        case 2:
            XAnimClearTreeGoalWeightsStrict(tree, command.anim, command.time, -1);
            break;
        case 3:
            if (command.flags & 1)
                XAnimSetCompleteGoalWeight(obj, command.anim, command.weight, command.time, command.rate, 0, notifyType, restart, -1);
            else
                XAnimSetGoalWeight(obj, command.anim, command.weight, command.time, command.rate, 0, notifyType, restart, -1);
            CG_AdvanceAnimCommand(obj, command.anim, elapsed);
            break;
        case 4:
            if (command.flags & 1)
                XAnimSetCompleteGoalWeightKnob(obj, command.anim, command.weight, command.time, command.rate, 0, notifyType, restart, -1);
            else
                XAnimSetGoalWeightKnob(obj, command.anim, command.weight, command.time, command.rate, 0, notifyType, restart, -1);
            CG_AdvanceAnimCommand(obj, command.anim, elapsed);
            break;
        case 5:
            if (command.flags & 1)
                XAnimSetCompleteGoalWeightKnobAll(obj, command.anim, command.root, command.weight, command.time, command.rate, 0, notifyType, restart, -1);
            else
                XAnimSetGoalWeightKnobAll(obj, command.anim, command.root, command.weight, command.time, command.rate, 0, notifyType, restart, -1);
            CG_AdvanceAnimCommand(obj, command.anim, elapsed);
            break;
        case 6:
            XAnimSetTime(tree, command.anim, command.time, (unsigned short)-1);
            break;
        }
        // SP suppresses these during client save restoration (cg+0x18, set at
        // 0x0054C5B4). KB's live MP snapshot path has no SP client-save restoration.
        CG_ProcessFakeEntClientNoteTracks(localClientNum, command.entnum);
        DObjClearClientNotifies();
        ++clients[localClientNum].replayCount;
        return true;
    }

    enum AnimCmdApplyResult
    {
        ANIMCMD_APPLY_APPLIED, // applied to the client tree
        ANIMCMD_APPLY_RETRY,   // no DObj/tree (yet) or a transient index: try again on a later pass
        ANIMCMD_APPLY_DROPPED  // terminal drop (unresolved name, wrong node kind, root==anim)
    };

    // Task 79: one parsed command's resolve-and-apply, shared by the ordered snapshot replay and
    // the actor entity-reset replay (CG_ResetActorEntity).
    // issue #54: countRetry is true only for the first failed attempt of a pending entry so a
    // command retried each frame is not counted/logged millions of times.
    AnimCmdApplyResult ApplyReplayCommand(int localClientNum, const AnimCommand &command, unsigned int hash,
        bool countRetry = true)
    {
        ClientCommands &client = clients[localClientNum];
        cg_s *cg = CG_GetLocalClientGlobals(localClientNum);
        DObj *obj = Com_GetClientDObj(command.entnum, localClientNum);
        if (!obj)
        {
            if (countRetry)
                ProbeAnimCommandDrop(localClientNum, ANIMCMD_DROP_NO_DOBJ, command, command.anim, nullptr);
            return ANIMCMD_APPLY_RETRY;
        }
        XAnimTree_s *tree = DObjGetTree(obj);
        if (!tree || !tree->anims)
        {
            if (countRetry)
                ProbeAnimCommandDrop(localClientNum, ANIMCMD_DROP_NO_TREE, command, command.anim, nullptr);
            return ANIMCMD_APPLY_RETRY;
        }
        unsigned int anim = command.anim;
        if (hash)
        {
            anim = ResolveAnimHash(tree->anims, hash);
            if (anim == kAnimHashNotFound)
            {
                ProbeAnimCommandDrop(localClientNum, ANIMCMD_DROP_UNRESOLVED, command, command.anim, nullptr);
                return ANIMCMD_APPLY_DROPPED;
            }
        }
        else if (!anim || XAnimGetNumChildren(tree->anims, anim) == 0)
        {
            // An index-encoded command names a non-leaf node (e.g. the animscripted %body clear).
            // If this tree has a leaf at that index, the internal layouts differ: do not clear a
            // leaf's subtree from a server index.
            ProbeAnimCommandDrop(localClientNum, ANIMCMD_DROP_INDEX_NONLEAF, command, anim,
                anim < tree->anims->size ? XAnimGetAnimNodeName(tree->anims, anim) : nullptr);
            return ANIMCMD_APPLY_DROPPED;
        }
        if (anim >= tree->anims->size)
        {
            if (countRetry)
                ProbeAnimCommandDrop(localClientNum, ANIMCMD_DROP_INDEX_RANGE, command, anim, nullptr);
            return ANIMCMD_APPLY_RETRY;
        }
        // Task 23: a KnobAll command that names its own root cannot be applied (XAnimSetGoalCompleteGoalWeight-
        // KnobAll asserts animIndex != rootIndex and the result is meaningless). The server's tree has the same
        // node layout as this client's now, so a hash-named leaf that resolves to the raw root index is an
        // invalid command, not a layout difference; log it and drop it instead of asserting.
        if (command.type == 5 && anim == command.root)
        {
            const char *rootName = XAnimGetAnimNodeName(tree->anims, anim);
            ProbeAnimCommandDrop(localClientNum, ANIMCMD_DROP_ROOT, command, anim, rootName);
            const dvar_s *measure = Dvar_FindVar("bo1_measure");
            if (measure && measure->current.enabled)
                Com_Printf(14, "bo1_animcmd_root: t=%d ent=%d type=%d anim=%u root=%u name=%s\n",
                    cg->time, command.entnum, command.type, anim, command.root, rootName);
            return ANIMCMD_APPLY_DROPPED;
        }
        if (!hash)
        {
            // L15 (TEST, bo1_measure): an index-encoded (non-leaf) command, e.g. the animscripted
            // %body clear that makes the board-tear animation replace the walk pose.
            const dvar_s *measure = Dvar_FindVar("bo1_measure");
            if (measure && measure->current.enabled)
                Com_Printf(14, "bo1_animcmd_index: t=%d ent=%d type=%d anim=%u\n",
                    cg->time, command.entnum, command.type, anim);
        }
        else
        {
            // L15 (TEST, bo1_measure): the window reach-through / board-tear leaves, with the
            // entity's drawn pose, so a host and a client trace can be compared directly.
            const dvar_s *measure = Dvar_FindVar("bo1_measure");
            if (measure && measure->current.enabled)
            {
                const char *animName = XAnimGetAnimNodeName(tree->anims, anim);
                if (animName && (strstr(animName, "window_attack") || strstr(animName, "boardtear")
                    || !strcmp(animName, "combatrun") || !strcmp(animName, "walk_and_run_loops")
                    // Task 23: the AI-only anims a pure client used to skip.
                    || strstr(animName, "ai_zombie_idle") || strstr(animName, "traverse")
                    || strstr(animName, "spets_") || strstr(animName, "bog_melee")
                    || strstr(animName, "quad_idle") || strstr(animName, "exposed_")))
                {
                    const centity_s *cent = CG_GetEntity(localClientNum, command.entnum);
                    Com_Printf(14, "bo1_animcmd_hit: t=%d ent=%d type=%d anim=%u name=%s flags=%d"
                        " org %.1f %.1f %.1f yaw %.1f\n", cg->time, command.entnum, command.type, anim,
                        animName, command.flags, cent->pose.origin[0], cent->pose.origin[1],
                        cent->pose.origin[2], cent->pose.angles[1]);
                }
            }
        }
        AnimCommand resolved = command;
        resolved.anim = anim;
        // Task 79 window/vault: prove whether the client actually applies a
        // traverse leaf. The server can hold ai_zombie_traverse_v* at its last
        // frame while the client dropped the command as out_of_order, so log the
        // apply with the command time next to the drop line.
        if (AnimCmdDebugOn())
        {
            const char *traverseName = XAnimGetAnimNodeName(tree->anims, anim);
            if (traverseName && strstr(traverseName, "traverse"))
                Com_Printf(15, "bo1_traverseapply: t=%d ent=%d type=%d name=%s cmdtime=%d\n",
                    cg->time, command.entnum, command.type, traverseName, command.startTime);
        }
        const bool applied = CG_ApplyAnimCommand(localClientNum, obj, tree, resolved);
        if (applied && command.type >= 3 && command.type <= 5 && command.weight > 0.001f
            && command.entnum >= 0 && command.entnum < MAX_CL_ENTNUM)
        {
            client.lastPoseAnim[command.entnum] = anim;
            client.lastPoseTime[command.entnum] = command.startTime;
            client.lastPoseValid[command.entnum] = true;
        }
        for (ClientCommands::Loss &loss : client.losses)
            if (loss.ent == command.entnum)
                loss = {};
        return ANIMCMD_APPLY_APPLIED;
    }

    // zombies: ordered replay (SP 0x00897660); entity reset replay is SP 0x00648830.
    // Task 79: allowFuture applies commands at read time even when cg->time has not reached their
    // startTime yet; the batch slot can be overwritten before the frame-end replay retries them.
    int ReplayBatch(int localClientNum, SnapshotCommands *batch, int entnum, bool allowFuture = false)
    {
        if (!batch)
            return 0;
        ClientCommands &client = clients[localClientNum];
        cg_s *cg = CG_GetLocalClientGlobals(localClientNum);
        int applied = 0;
        for (int i = 0; i < batch->count; ++i)
        {
            const AnimCommand &command = batch->commands[i];
            if (entnum >= 0 ? command.entnum != entnum : batch->done[i])
                continue;
            if (!allowFuture && cg_defensive_anim_delay->current.enabled && command.startTime > cg->time)
                continue;
            // Task 47: the replay watermark is per entity (see entityTime). A single global
            // watermark dropped a command this client had never applied for that entity merely
            // because another entity had already replayed a later command (one tick is enough:
            // the +1 after each pass), which left the entity's pose never started/held on both a
            // listen host and a joined client while the server kept moving it.
            if (entnum < 0 && command.entnum >= 0 && command.entnum < MAX_CL_ENTNUM
                && command.startTime < client.entityTime[command.entnum])
            {
                // A command older than this entity's own replayed state: normal for the re-sent
                // send window, and applying it now would regress the pose.
                if (AnimCmdDebugOn())
                {
                    DObj *dropObj = Com_GetClientDObj(command.entnum, localClientNum);
                    const XAnimTree_s *dropTree = dropObj ? DObjGetTree(dropObj) : nullptr;
                    const unsigned int dropAnim = batch->hashes[i] && dropTree && dropTree->anims
                        ? ResolveAnimHash(dropTree->anims, batch->hashes[i]) : command.anim;
                    ProbeAnimCommandDrop(localClientNum, ANIMCMD_DROP_OUT_OF_ORDER, command, dropAnim,
                        dropTree && dropTree->anims && dropAnim != kAnimHashNotFound
                            ? XAnimGetAnimNodeName(dropTree->anims, dropAnim) : nullptr);
                }
                else
                {
                    ProbeAnimCommandDrop(localClientNum, ANIMCMD_DROP_OUT_OF_ORDER, command, command.anim, nullptr);
                }
                batch->done[i] = true;
                continue;
            }
            const int now = cg->time > 0 ? cg->time : 1;
            const bool firstRetry = !batch->retrySince[i];
            const AnimCmdApplyResult result = ApplyReplayCommand(localClientNum, command, batch->hashes[i], firstRetry);
            if (result == ANIMCMD_APPLY_RETRY)
            {
                // issue #54: age pending retries from their first failed attempt. A command that
                // never gets its DObj/tree (old deferred history from before a client session)
                // expires after a short grace instead of being retried forever.
                if (firstRetry || now < batch->retrySince[i])
                    batch->retrySince[i] = now;
                else if (now - batch->retrySince[i] >= kAnimCmdPendingRetryMs)
                {
                    batch->done[i] = true;
                    if (AnimCmdDebugOn() && client.expireLogs < 40)
                    {
                        ++client.expireLogs;
                        Com_Printf(15, "bo1_animcmd_expire: t=%d ent=%d type=%d cmdtime=%d waited=%d\n",
                            cg->time, command.entnum, command.type, command.startTime,
                            now - batch->retrySince[i]);
                    }
                }
                continue;
            }
            batch->done[i] = true;
            if (result != ANIMCMD_APPLY_APPLIED)
                continue;
            if (entnum < 0)
            {
                if (command.startTime > client.lastTime)
                    client.lastTime = command.startTime;
                if (command.entnum >= 0 && command.entnum < MAX_CL_ENTNUM)
                {
                    if (command.startTime > client.entityTime[command.entnum])
                        client.entityTime[command.entnum] = command.startTime;
                    client.passApplied[command.entnum] = true;
                }
            }
            ++applied;
        }
        return applied;
    }

    // Task 79: the actor entity-reset replay (CG_ResetActorEntity runs on every actor snapshot
    // after XAnimClearTreeGoalWeights(root)). Replaying cg->snap and then cg->nextSnap is not the
    // server's order: a command the server deferred can be delivered in the newer snapshot with an
    // older startTime than a command the older snapshot already carried, and the reset path
    // deliberately bypasses the per-entity watermark. That applied the older attack after the
    // newer body/combatrun/sprint clear and left the finished attack leaf at weight 1 while the
    // server tree played sprint/walk (Moon/Temple). Merge both buffered lists, keep the stable
    // per-list order for equal times, and apply in startTime order.
    void ReplayEntityMerged(int localClientNum, int entnum)
    {
        struct Entry
        {
            AnimCommand command;
            unsigned int hash;
        };
        static Entry list[2048];
        cg_s *cg = CG_GetLocalClientGlobals(localClientNum);
        SnapshotCommands *batches[2] = { FindCommands(localClientNum, cg->snap),
            FindCommands(localClientNum, cg->nextSnap) };
        int count = 0;
        for (SnapshotCommands *batch : batches)
        {
            if (!batch)
                continue;
            for (int i = 0; i < batch->count && count < (int)ARRAY_COUNT(list); ++i)
            {
                if (batch->commands[i].entnum != entnum)
                    continue;
                list[count].command = batch->commands[i];
                list[count].hash = batch->hashes[i];
                ++count;
            }
        }
        std::stable_sort(list, list + count, [](const Entry &a, const Entry &b)
        {
            return a.command.startTime < b.command.startTime;
        });
        for (int i = 0; i < count; ++i)
        {
            if (cg_defensive_anim_delay->current.enabled && list[i].command.startTime > cg->time)
                continue;
            ApplyReplayCommand(localClientNum, list[i].command, list[i].hash);
        }
    }
}

void CL_SP_ResetAnimCommands(int localClientNum)
{
    memset(&clients[localClientNum], 0, sizeof(clients[localClientNum]));
    // zombies: SP 0x004A4E5D, default true, flags 0.
    cg_defensive_anim_delay = _Dvar_RegisterBool("cg_defensive_anim_delay", true, 0, "");
    // L15 (TEST): client-side scripted anim trace, CG_SP_MeasureAnimScripted.
    _Dvar_RegisterBool("bo1_measure_animscripted_cl", false, 0, "L15 TEST: per-frame client scripted anim weights and placement");
}

// zombies: read snapshot command list into the 4096-command parse ring (SP 0x008851F0).
void CL_SP_ParseAnimCommands(int localClientNum, msg_t *msg, int messageNum, int serverTime)
{
    // bo1: was zombiemode-only; the SP front end runs with zombiemode 0 and needs the
    // SP scripted-anim pipeline too (Com_IsSPLevel = zombie map or the SP front end).
    if (!Com_IsSPLevel())
        return;
    ClientCommands &client = clients[localClientNum];
    ParsedCommands &parsed = client.parsed[messageNum & 31];
    parsed = {messageNum, client.next, 0};
    AnimCommandMsgState state;
    AnimCommand command;
    unsigned int hash;
    while (MSG_ReadAnimCommand(msg, serverTime, &state, &command, &hash))
    {
        if (parsed.count == 1024)
        {
            msg->overflowed = 1;
            return;
        }
        client.ring[client.next & 4095] = command;
        client.ringHashes[client.next & 4095] = hash;
        ++client.next;
        ++parsed.count;
        ++client.readCount;
    }
}

// zombies: copy the parsed commands and clear applied flags (SP 0x005D7A30).
bool CL_SP_GetAnimCommands(int localClientNum, int messageNum, snapshot_s *snapshot)
{
    // bo1: was zombiemode-only; the SP front end runs with zombiemode 0 and needs the
    // SP scripted-anim pipeline too (Com_IsSPLevel = zombie map or the SP front end).
    if (!Com_IsSPLevel())
        return true;
    ClientCommands &client = clients[localClientNum];
    const ParsedCommands &parsed = client.parsed[messageNum & 31];
    if (parsed.messageNum != messageNum || client.next - parsed.first > 4096)
        return false;
    SnapshotCommands *batch = FindCommands(localClientNum, snapshot);
    if (!batch)
        for (SnapshotCommands &slot : client.snapshots)
            if (!slot.snapshot)
            {
                batch = &slot;
                break;
            }
    iassert(batch);
    // Task 79: the snapshot batch keeps only this snapshot's own commands; it serves the actor
    // entity-reset rebuild.
    batch->snapshot = snapshot;
    batch->count = parsed.count;
    for (int i = 0; i < parsed.count; ++i)
    {
        batch->commands[i] = client.ring[(parsed.first + i) & 4095];
        batch->hashes[i] = client.ringHashes[(parsed.first + i) & 4095];
        batch->done[i] = false;
        batch->retrySince[i] = 0;
    }
    // Task 79: append every command parsed since the previous read to the frame replay list,
    // including commands from intermediate snapshots (the client runs at 12 fps and the server
    // sends more than one snapshot per frame; a batch slot can be overwritten before the
    // frame-end replay). Fall back to this snapshot's own range when the cursor is ahead
    // (out-of-order read) or the ring wrapped.
    unsigned int first = client.ringRead;
    const unsigned int end = parsed.first + (unsigned int)parsed.count;
    if (end < first || client.next - first > 4096)
        first = parsed.first;
    if (end < first)
        first = end;
    unsigned int count = end - first;
    const unsigned int capacity = ARRAY_COUNT(client.pending.commands);
    if (count > capacity)
    {
        // pathological burst: keep the newest commands, not the oldest
        first += count - capacity;
        count = capacity;
    }
    // issue #54: stale pending entries must not crowd out newly parsed commands. Drop the oldest
    // pending entries when full so the newest commands always fit in the bounded pending list.
    if (client.pending.count + (int)count > (int)capacity)
    {
        const int drop = client.pending.count + (int)count - (int)capacity;
        if (drop >= client.pending.count)
        {
            client.pending.count = 0;
        }
        else
        {
            const int remaining = client.pending.count - drop;
            memmove(client.pending.commands, client.pending.commands + drop,
                remaining * sizeof(client.pending.commands[0]));
            memmove(client.pending.hashes, client.pending.hashes + drop,
                remaining * sizeof(client.pending.hashes[0]));
            memmove(client.pending.done, client.pending.done + drop,
                remaining * sizeof(client.pending.done[0]));
            memmove(client.pending.retrySince, client.pending.retrySince + drop,
                remaining * sizeof(client.pending.retrySince[0]));
            client.pending.count = remaining;
        }
    }
    for (unsigned int i = 0; i < count; ++i)
    {
        client.pending.commands[client.pending.count + i] = client.ring[(first + i) & 4095];
        client.pending.hashes[client.pending.count + i] = client.ringHashes[(first + i) & 4095];
        client.pending.done[client.pending.count + i] = false;
        client.pending.retrySince[client.pending.count + i] = 0;
    }
    client.pending.count += count;
    client.ringRead = first + count;
    return true;
}

// zombies: replay current then next snapshot; advance watermark only after each list
// (SP 0x004DEB90). This prevents equal-time commands being replayed in later snapshots.
void CG_SP_ReplayAnimCommands(int localClientNum)
{
    // bo1: was zombiemode-only; the SP front end runs with zombiemode 0 and needs the
    // SP scripted-anim pipeline too (Com_IsSPLevel = zombie map or the SP front end).
    if (!Com_IsSPLevel())
        return;
    cg_s *cg = CG_GetLocalClientGlobals(localClientNum);
    ClientCommands &client = clients[localClientNum];
    // Task 47: each Replay holds its own entities ahead (client.entityTime), so the old global
    // ++lastTime (which dropped commands another entity had not replayed yet) is gone.
    // Task 79: the frame replay drains every command parsed since the last frame. The two
    // snapshot batches are kept only for the actor entity-reset rebuild (CG_ResetActorEntity);
    // replaying them here as well would apply the same commands twice after an intermediate read.
    ReplayBatch(localClientNum, &client.pending, -1);
    // Keep commands that could not be applied yet (no DObj/tree, or a transient bad index) so
    // a newly visible actor's first pose is not lost; applied and terminally dropped entries go.
    int keep = 0;
    for (int i = 0; i < client.pending.count; ++i)
    {
        if (client.pending.done[i])
            continue;
        if (keep != i)
        {
            client.pending.commands[keep] = client.pending.commands[i];
            client.pending.hashes[keep] = client.pending.hashes[i];
            client.pending.retrySince[keep] = client.pending.retrySince[i];
        }
        client.pending.done[keep] = false;
        ++keep;
    }
    if (keep >= (int)ARRAY_COUNT(client.pending.commands) - 64)
        keep = 0; // pathological: retries filled the list, do not stall the ring cursor forever
    client.pending.count = keep;
    // bo1: one-tick watermark advance per entity per frame (Task 47's dedupe of the re-sent send
    // window), applied after both passes so same-time sibling commands are not dropped.
    for (int ent = 0; ent < MAX_CL_ENTNUM; ++ent)
    {
        if (!client.passApplied[ent])
            continue;
        client.passApplied[ent] = false;
        ++client.entityTime[ent];
    }
    // L12 (TEST, bo1_measure_animents): the client DObj of every snapshot entity whose server twin has an anim
    // tree (listen server only) and is not a player / actor: does the client animate it, and which anims.
    static int s_nextAnimEntLog;
    if ( G_SP_MeasureAnimEntsOn() && cg->nextSnap && (cg->time >= s_nextAnimEntLog || cg->time < s_nextAnimEntLog - 1000) )
    {
        s_nextAnimEntLog = cg->time + 250;
        for (int num = 0; num < cg->nextSnap->numEntities; ++num)
        {
            const entityState_s *es = &cg->nextSnap->entities[num];
            if (es->eType == ET_PLAYER || es->eType == ET_ACTOR || es->number >= MAX_GENTITIES
                || !g_entities[es->number].r.inuse || !g_entities[es->number].pAnimTree)
                continue;
            DObj *obj = Com_GetClientDObj(es->number, localClientNum);
            const XAnimTree_s *tree = obj ? DObjGetTree(obj) : nullptr;
            char anims[512] = "-";
            if (tree)
                G_SP_FormatWeightedAnims(tree, anims, sizeof(anims));
            centity_s *cent = CG_GetEntity(localClientNum, es->number);
            Com_Printf(14, "bo1_animent_cl: time %d ent %d eType %d dobj %d tree %d centtree %d origin %.0f %.0f %.0f anims %s\n",
                cg->time, es->number, (int)es->eType, obj ? 1 : 0, tree ? 1 : 0, cent->tree ? 1 : 0,
                cent->pose.origin[0], cent->pose.origin[1], cent->pose.origin[2], anims);
        }
    }
    const dvar_s *measure = Dvar_FindVar("bo1_measure");
    if (measure && measure->current.enabled && cg->time - client.lastLogTime >= 10000)
    {
        client.lastLogTime = cg->time;
        Com_Printf(14, "bo1_anim_snapshot: time=%d read=%d replay=%d watermark=%d ai_useServerAnims=%d entity=%d\n",
            cg->time, client.readCount, client.replayCount, client.lastTime,
            ai_useServerAnims->current.enabled, ai_useServerAnimsEntity->current.integer);
    }
    // Task 47: drops by reason every 10 s and the stalled-pose detector, with bo1_animcmd_debug.
    if (AnimCmdDebugOn() && cg->time - client.lastDropLogTime >= 10000)
    {
        client.lastDropLogTime = cg->time;
        Com_Printf(15, "bo1_animcmd_drops: time=%d read=%d replay=%d watermark=%d out_of_order=%d no_dobj=%d"
            " no_tree=%d unresolved=%d root=%d nonleaf=%d range=%d\n", cg->time, client.readCount,
            client.replayCount, client.lastTime, client.drops[ANIMCMD_DROP_OUT_OF_ORDER],
            client.drops[ANIMCMD_DROP_NO_DOBJ], client.drops[ANIMCMD_DROP_NO_TREE],
            client.drops[ANIMCMD_DROP_UNRESOLVED], client.drops[ANIMCMD_DROP_ROOT],
            client.drops[ANIMCMD_DROP_INDEX_NONLEAF], client.drops[ANIMCMD_DROP_INDEX_RANGE]);
    }
    ProbeAnimStalls(localClientNum);
}

namespace
{
    // L15 (TEST): the client leaves with an effective weight >= 0.05, "name:weight,...".
    void MeasureEffectiveLeaves(const XAnimTree_s *tree, char *out, int size)
    {
        int used = 0;
        out[0] = 0;
        const XAnim_s *anims = XAnimGetAnims(tree);
        const unsigned int count = XAnimGetAnimTreeSize(anims);
        for (unsigned int anim = 1; anim < count && used < size - 1; ++anim)
        {
            if (XAnimGetNumChildren(anims, anim) || !XAnimGetInfoIndex(tree, anim))
                continue;
            const float weight = G_SP_MeasureEffectiveWeight(tree, anim);
            if (weight < 0.05f)
                continue;
            const int n = _snprintf_s(out + used, size - used, _TRUNCATE, "%s%s:%.2f", used ? "," : "",
                XAnimGetAnimName(anims, anim), weight);
            if (n < 0)
                break;
            used += n;
        }
        if (!used)
            strcpy_s(out, size, "-");
    }
}

// L15 (TEST, bo1_measure_animscripted_cl; listen server): every client frame, for each entity the server thread
// last saw in a scripted anim (its copy of the record, G_SP_MeasureScriptedPlacement; no server pointers are read
// here): the scripted anim's effective weight in the server tree (at its last think) and in the client tree, the
// client's weighted leaves, and the drawn origin / yaw against an SP-style placement (SP 0x00574990 places the entity
// from its client anim: the scripted anim's delta through the scripted axis, SP 0x007d4fb0) plus the server's last
// offset from its own anim placement. Called after the entity's per-type processing (CG_ProcessEntity).
void CG_SP_MeasureAnimScripted(int localClientNum, const centity_s *cent)
{
    static const dvar_s *enabled;
    if (!enabled)
        enabled = Dvar_FindVar("bo1_measure_animscripted_cl");
    if (!enabled || !enabled->current.enabled || !zombiemode || !zombiemode->current.enabled)
        return;
    const int number = cent->nextState.number;
    DObj *clientObj = Com_GetClientDObj(number, localClientNum);
    const XAnimTree_s *clientTree = clientObj ? DObjGetTree(clientObj) : nullptr;
    if (!clientTree)
        return;
    const cg_s *cgameGlob = CG_GetLocalClientGlobals(localClientNum);
    float ideal[3], idealYaw = 0.0f, serverWeight;
    unsigned int anim;
    int startTime;
    bool placed;
    if (!G_SP_MeasureScriptedPlacement(number, cgameGlob->time, clientObj, ideal, &idealYaw, &anim, &startTime,
            &serverWeight, &placed))
        return;
    char leaves[256];
    MeasureEffectiveLeaves(clientTree, leaves, sizeof(leaves));
    const float dpos = placed ? Vec3Distance(ideal, cent->pose.origin) : -1.0f;
    const float dyaw = placed ? (float)AngleDelta(cent->pose.angles[1], idealYaw) : 0.0f;
    Com_Printf(14, "bo1_asc: t %d ent %d eType %d anim %s since %d svw %.3f clw %.3f cltime %.3f dpos %.2f dyaw %.2f org %.1f %.1f %.1f leaves %s\n",
        cgameGlob->time, number, (int)cent->nextState.eType, XAnimGetAnimName(XAnimGetAnims(clientTree), anim),
        cgameGlob->time - startTime, serverWeight, G_SP_MeasureEffectiveWeight(clientTree, anim),
        (float)XAnimGetTime(clientTree, anim), dpos, dyaw,
        cent->pose.origin[0], cent->pose.origin[1], cent->pose.origin[2], leaves);
}

// zombies: rebuild an actor tree from both buffered snapshots (SP 0x004B8D80,
// called by CG_ResetActorEntity 0x0050E3D0 after updating its DObj).
void CG_SP_ReplayEntityAnimCommands(int localClientNum, int entnum)
{
    // bo1: was zombiemode-only; the SP front end runs with zombiemode 0 and needs the
    // SP scripted-anim pipeline too (Com_IsSPLevel = zombie map or the SP front end).
    if (!Com_IsSPLevel())
        return;
    // Task 79: merged startTime order instead of snap-then-nextSnap; see ReplayEntityMerged.
    ReplayEntityMerged(localClientNum, entnum);
}
