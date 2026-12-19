#include "g_anim_commands_sp.h"
#include <game_mp/g_main_mp.h>
#include <game/enthandle.h>
#include <bgame/bg_local.h>
#include <bgame/bg_animation.h>
#include <qcommon/common.h>
#include <xanim/xanim.h>
#include <qcommon/msg_anim_commands.h>
#include <qcommon/msg.h>
#include <server_mp/sv_main_mp.h>
#include <algorithm>
#include <climits>
#include <universal/memfile.h>
#include <universal/dvar.h>
#include <game_sp/g_sp_measure.h>
#include <game_mp/actor_mp.h>

namespace
{
    // SP has 1024 records (0x01be6390..0x01bf1390, stride 44). Reserve index 0:
    // KB's existing SetAnim passes literal 0, which must never refer to a lane command.
    struct AnimCommandRefs
    {
        unsigned short current;
        unsigned short dependent;
        unsigned short previous;
        int blendEndTime;
    };
    struct EntityCommands
    {
        EntHandle owner;
        int sequence;
    };
    AnimCommand commands[1025];
    // zombies: the network name hash of each record's anim (see AnimCommandNameHash). Kept out of
    // AnimCommand so the SP save layout (44-byte records) does not change.
    unsigned int commandAnimHashes[1025];
    int references[1025];
    bool deferred[32][1025];
    AnimCommandRefs nodeRefs[XANIM_INFO_MAX]; // mod: entries >= g_xAnimInfoCount unused (retail 4096)
    struct NodeRefsRange { AnimCommandRefs *b, *e; AnimCommandRefs *begin() const { return b; } AnimCommandRefs *end() const { return e; } };
    NodeRefsRange NodeRefsInUse() { return { nodeRefs, nodeRefs + g_xAnimInfoCount }; }
    EntityCommands entities[MAX_GENTITIES_SV];
    unsigned int nextCommand = 1;
    // zombies: collection watermark, SP global 0x028890E0 (SP 0x006048E6).
    // Independent of level_bgs.latestSnapshotTime, which G_RunFrame advances.
    int latestAnimCommandSnapshotTime;

    float ClampCommandValue(float value, float maximum)
    {
        float result = maximum;
        if (value - maximum < 0.0f)
            result = value;
        if (0.0f <= -value)
            result = 0.0f;
        return result;
    }

    void Release(unsigned short &index)
    {
        if (index)
            --references[index];
        index = 0;
    }

    int AcknowledgedTime(const client_t *client)
    {
        if (client->header.deltaMessage <= 0
            || client->header.netchan.outgoingSequence - client->header.deltaMessage >= 32)
            return -1;
        return client->frames[client->header.deltaMessage & 31].serverTime;
    }

    // zombies: G_AnimCmdRefCount (SP 0x00473510). The brief said the server half
    // was ported; the exe also retains the previous command until blend/ack permits replacement.
    void __cdecl G_AnimCmdRefCount(short cmdIndex, short infoIndex, int blendEndTime)
    {
        iassert(infoIndex > 0 && infoIndex < ARRAY_COUNT(nodeRefs));
        AnimCommandRefs &refs = nodeRefs[infoIndex];
        unsigned short index = cmdIndex > 0 ? cmdIndex : 0;
        if (cmdIndex == -1)
        {
            Release(refs.current);
            Release(refs.previous);
            // KB frees both references through this callback; SP has a separate dependent callback.
            Release(refs.dependent);
            refs.blendEndTime = -1;
            return;
        }
        if (!index || refs.current == index || refs.previous == index)
            return;
        int acknowledged = INT_MAX;
        for (int i = 0; i < com_maxclients->current.integer; ++i)
        {
            const client_t *client = &svs.clients[i];
            // KB dedicated test clients have no receiving client or acknowledgements.
            if (client->header.state >= CS_CONNECTED && !client->bIsTestClient)
                acknowledged = (std::min)(acknowledged, AcknowledgedTime(client));
        }
        if (refs.previous)
        {
            Release(refs.current);
            refs.current = refs.previous;
            refs.previous = 0;
            refs.blendEndTime = -1;
        }
        if (blendEndTime >= svs.time && (!refs.current
            || commands[refs.current].startTime == blendEndTime
            || commands[refs.current].startTime <= acknowledged))
        {
            Release(refs.current);
            refs.current = index;
            refs.blendEndTime = -1;
        }
        else
        {
            refs.previous = index;
            refs.blendEndTime = blendEndTime;
        }
        ++references[index];
    }

    // zombies: G_AnimCmdAddDependent (SP 0x00491850).
    void __cdecl G_AnimCmdAddDependent(short cmdIndex, short infoIndex)
    {
        iassert(infoIndex > 0 && infoIndex < ARRAY_COUNT(nodeRefs));
        unsigned short index = cmdIndex > 0 ? cmdIndex : 0;
        unsigned short &dependent = nodeRefs[infoIndex].dependent;
        if (dependent == index)
            return;
        Release(dependent);
        dependent = index;
        if (index)
            ++references[index];
    }

    // zombies: drop every XAnim node reference to a command being freed (SP 0x007d4df0, command in ESI;
    // node records 0x01BDA388..0x01BE638C, stride 12: current +0, dependent +2, previous +4, blend end +8).
    // A current reference is replaced by the node's previous command when it has one. Only current and
    // previous references count down the command's reference count; the walk stops when that is used up.
    void ReleaseCommandReferences(unsigned short index)
    {
        int count = references[index];
        for (AnimCommandRefs &refs : NodeRefsInUse())
        {
            if (count <= 0)
                return;
            if (refs.current == index)
            {
                if (refs.previous)
                {
                    refs.current = refs.previous;
                    refs.previous = 0;
                    refs.blendEndTime = -1;
                }
                else
                {
                    refs.current = 0;
                }
                --count;
            }
            else if (refs.previous == index)
            {
                refs.previous = 0;
                --count;
            }
            else if (refs.dependent == index)
            {
                refs.dependent = 0;
            }
        }
    }

    // Task 47 (permanent, off by default): anim-command pool headroom, store failures and late
    // (deferred) sends. '+set bo1_animcmd_debug 1' turns the lines on; no game behaviour changes.
    const dvar_s *s_animCmdDebug;
    int s_animCmdLateLogged;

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

    struct AnimCommandPoolUsage
    {
        int used;
        int protectedSlots;
        int deferredSlots;
    };

    AnimCommandPoolUsage QueryAnimCommandPool()
    {
        AnimCommandPoolUsage usage = {};
        for (int i = 1; i < ARRAY_COUNT(commands); ++i)
        {
            if (references[i])
                ++usage.used;
            else if ((commands[i].type == 1 || commands[i].type == 2 || commands[i].type == 4
                || commands[i].type == 5) && commands[i].startTime > latestAnimCommandSnapshotTime)
                ++usage.protectedSlots;
        }
        for (int client = 0; client < ARRAY_COUNT(deferred); ++client)
            for (int i = 1; i < ARRAY_COUNT(commands); ++i)
                usage.deferredSlots += deferred[client][i] ? 1 : 0;
        return usage;
    }

    void ClearEntityCommands(int entnum)
    {
        for (AnimCommandRefs &refs : NodeRefsInUse())
        {
            if (refs.current && commands[refs.current].entnum == entnum)
                Release(refs.current);
            if (refs.dependent && commands[refs.dependent].entnum == entnum)
                Release(refs.dependent);
            if (refs.previous && commands[refs.previous].entnum == entnum)
                Release(refs.previous);
        }
        for (AnimCommand &command : commands)
        {
            if (command.type && command.entnum == entnum)
                command = {};
        }
        entities[entnum].sequence = 0;
    }
}

// zombies: entity-save sequence (SP 0x007EA67B, table 0x01C0317C).
int G_SP_GetAnimCommandSequence(int entnum)
{
    iassert(entnum >= 0 && entnum < MAX_GENTITIES_SV);
    return entities[entnum].sequence;
}

// zombies: G_StoreAnimCommand (SP 0x004e7d80), unoptimized allocation
// path (SP 0x007d4c80). Keep SP's stored-value clamps, timestamp and per-entity order.
// The caller must still pass the ORIGINAL floats to XAnim, as the exe does.
int G_StoreAnimCommand(gentity_s *ent, XAnimTree_s *tree, int type, unsigned int anim,
    unsigned int root, float weight, float time, float rate, unsigned char flags)
{
    // bo1: was zombiemode-only; the SP front end runs with zombiemode 0 and needs the
    // SP scripted-anim pipeline too (Com_IsSPLevel = zombie map or the SP front end).
    if (!Com_IsSPLevel())
        return -1;

    iassert(tree);
    iassert(bgs == &level_bgs);
    level_bgs.AnimCmdRefCount = G_AnimCmdRefCount;
    level_bgs.AnimCmdAddDependent = G_AnimCmdAddDependent;

    // EntHandleDissociate clears these handles when KB frees an entity, including
    // level shutdown. Retire its history before a recycled entity number can use it.
    // No pointers into freed trees or script strings are retained in the history.
    // (L15: entities with their own tree are freed eagerly as SP, G_SP_FreeEntityAnimCommands from
    // G_FreeEntity / G_SetAnimTree. KB-only: actors, whose tree KB's Actor_Free releases but SP keeps in
    // its actor bank, still retire here.)
    for (int i = 0; i < MAX_GENTITIES_SV; ++i)
    {
        if (entities[i].sequence && !entities[i].owner.isDefined())
            ClearEntityCommands(i);
    }
    EntityCommands &owner = entities[ent->s.number];
    if (!owner.owner.isDefined())
        owner.owner.setEnt(ent);

    for (unsigned int count = 0; count < ARRAY_COUNT(commands) - 1; ++count)
    {
        unsigned int index = nextCommand++;
        if (nextCommand == ARRAY_COUNT(commands))
            nextCommand = 1;
        AnimCommand &command = commands[index];
        // zombies: SP 0x007D4D98 only protects clear/knob commands past collection;
        // unreferenced set-weight/set-time commands can be reused immediately.
        if (references[index] || ((command.type == 1 || command.type == 2
            || command.type == 4 || command.type == 5) && command.startTime > latestAnimCommandSnapshotTime))
            continue;

        command.index = index;
        command.type = type;
        // zombies: defer commands recorded after collection (SP 0x004E7D80).
        command.startTime = level.time == latestAnimCommandSnapshotTime ? level.time + 50 : level.time;
        if (!level.time)
            command.startTime = 50;
        command.sequence = owner.sequence++;
        command.entnum = ent->s.number;
        command.anim = anim;
        // zombies: the wire identifies a command's node by name. Use the animtree/xanim name for
        // every node, including the non-leaf groups (`XAnimGetAnimName` returns "" for those, but
        // their .atr name is in debugAnimNames, now always built).
        commandAnimHashes[index] = AnimCommandNameHash(XAnimGetAnimNodeName(XAnimGetAnims(tree), anim));
        command.root = root;
        command.weight = ClampCommandValue(weight, 1.0f);
        command.time = ClampCommandValue(time, 1.5f);
        command.rate = ClampCommandValue(rate, 3.0f);
        // Task 47: a goal-weight rate the wire codec (1/42.33 quantum) turns into exactly 0 freezes the
        // node on the client. Log the sender's value for comparison with bo1_animcmd_rate0.
        if (AnimCmdDebugOn() && type >= 3 && type <= 5 && weight > 0.001f && command.rate < 0.0236f)
        {
            static int s_lowRateLogged;
            if (s_lowRateLogged < 60)
            {
                ++s_lowRateLogged;
                Com_Printf(15, "bo1_animcmd_lowrate: time %d ent %d eType %d type %d name %s weight %.3f rate %.4f\n",
                    level.time, ent->s.number, (int)ent->s.eType, type,
                    XAnimGetAnimNodeName(XAnimGetAnims(tree), anim), weight, command.rate);
            }
        }
        command.flags = flags;
        // Task 47b (bug 2026-11-29): every stored actor command, with the values the client will
        // decode, so a frozen walk loop can be matched to the command that set up its group.
        if (AnimCmdDebugOn() && ent->s.eType == ET_ACTOR)
        {
            const XAnim_s *anims = XAnimGetAnims(tree);
            const char *name = anim < anims->size ? XAnimGetAnimNodeName(anims, anim) : "?";
            const char *rootName = type == 5 && root < anims->size
                ? XAnimGetAnimNodeName(anims, root) : "-";
            Com_Printf(15, "bo1_animcmd_store: time %d ent %d type %d anim %u name %s root %u rootname %s"
                " stored w %.3f t %.3f r %.3f (from w %.3f t %.3f r %.3f) flags %u start %d seq %d\n",
                level.time, ent->s.number, type, anim, name ? name : "?", root, rootName ? rootName : "?",
                command.weight, command.time, command.rate, weight, time, rate, flags,
                command.startTime, command.sequence);
        }
        return index;
    }
    if (AnimCmdDebugOn())
    {
        const AnimCommandPoolUsage usage = QueryAnimCommandPool();
        Com_Printf(15, "bo1_animcmd_fail: time %d ent %d eType %d type %d anim %u name %s"
            " used %d protected %d deferred %d\n", level.time, ent->s.number, (int)ent->s.eType, type, anim,
            XAnimGetAnimNodeName(XAnimGetAnims(tree), anim), usage.used, usage.protectedSlots, usage.deferredSlots);
    }
    Com_Printf(19, "G_StoreAnimCommand:  T-Pose potential. No available animation slots\n");
    return -1;
}

// zombies: free an entity's stored animation commands (SP 0x004fdf30), from G_SetAnimTree (SP 0x00502895)
// and G_FreeEntity (SP 0x00438b89). Each command of the entity in the used list gets start time 0 (so no
// snapshot sends it again), loses its node references (0x007d4df0), reference count 0, and goes back to the
// free list (0x00558180); KB's free slot is type 0. SP's g_oldAnimCmdNetwork (dvar 0x01BDA36C, default 0,
// registered 0x007E283F) instead only zeroes the start times of all 1024 records; KB does not register it.
// The per-entity sequence (SP 0x01C0317C) is not touched here.
void G_SP_FreeEntityAnimCommands(const gentity_s *ent)
{
    // bo1: was zombiemode-only; the SP front end runs with zombiemode 0 and needs the
    // SP scripted-anim pipeline too (Com_IsSPLevel = zombie map or the SP front end).
    if (!Com_IsSPLevel())
        return;
    const int entnum = ent->s.number;
    int freed = 0, pending = 0, referenced = 0; // L15 TEST counts (bo1_measure)
    for (unsigned short i = 1; i < ARRAY_COUNT(commands); ++i)
    {
        AnimCommand &command = commands[i];
        if (!command.type || command.entnum != entnum)
            continue;
        ++freed;
        pending += command.startTime > latestAnimCommandSnapshotTime;
        referenced += references[i] != 0;
        command.startTime = 0;
        ReleaseCommandReferences(i);
        references[i] = 0;
        command = {};
    }
    // L15 (TEST): commands freed per call; "pending" ones were not yet collected for a snapshot.
    if (freed && G_SP_MeasureEnabled())
        Com_Printf(15, "bo1_animcmd_free: time %d ent %d eType %d inuse %d freed %d pending %d referenced %d\n",
            level.time, entnum, (int)ent->s.eType, (int)ent->r.inuse, freed, pending, referenced);
}

// Task 47b (bug 2026-11-29): the server half of the stalled-pose detector. The client and the listen
// server replay the same commands into separate trees, so a server tree that holds still explains a
// client that sees no new command while the actor keeps moving. Diagnostic only.
namespace
{
    struct ServerAnimStallSample
    {
        float signature;
        float origin[3];
        int frozenSince;
        int lastLog;
    };
    ServerAnimStallSample s_serverStall[MAX_GENTITIES_SV];
    int s_nextServerStallSample;

    float ServerAnimStallSignature(const XAnimTree_s *tree, bool *weighted, bool *finished)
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
            const float weight = (float)XAnimGetWeight(tree, anim);
            if (weight <= 0.0f)
                continue;
            *weighted = true;
            const float time = (float)XAnimGetTime(tree, anim);
            if (time < 0.999f)
                *finished = false;
            sum += time * weight;
        }
        return sum;
    }

    void LogServerAnimChain(const XAnimTree_s *tree, int ent, int time, const char *label, unsigned int anim)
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

    void LogServerStallTree(const XAnimTree_s *tree, int ent, int time)
    {
        const XAnim_s *anims = XAnimGetAnims(tree);
        const unsigned int count = XAnimGetAnimTreeSize(anims);
        for (unsigned int anim = 1; anim < count; ++anim)
        {
            if (XAnimGetNumChildren(anims, anim))
                continue;
            const float weight = (float)XAnimGetWeight(tree, anim);
            if (weight <= 0.0f)
                continue;
            const char *name = XAnimGetAnimNodeName(anims, anim);
            Com_Printf(15, "bo1_animcmd_stallleaf: t=%d ent=%d server anim=%u name=%s weight=%.3f time=%.3f\n",
                time, ent, anim, name ? name : "?", weight, (float)XAnimGetTime(tree, anim));
            LogServerAnimChain(tree, ent, time, "server", anim);
        }
    }
}

void G_SP_ProbeServerAnimStalls()
{
    if (!AnimCmdDebugOn())
        return;
    if (s_nextServerStallSample && level.time < s_nextServerStallSample
        && level.time >= s_nextServerStallSample - 1000)
        return;
    s_nextServerStallSample = level.time + 250;
    for (int num = 0; num < MAX_GENTITIES_SV; ++num)
    {
        gentity_s *ent = &g_entities[num];
        if (!ent->r.inuse || ent->s.eType != ET_ACTOR || !ent->actor)
            continue;
        XAnimTree_s *tree = G_GetActorAnimTree(ent->actor);
        if (!tree || !tree->anims)
            continue;
        bool weighted, finished;
        const float signature = ServerAnimStallSignature(tree, &weighted, &finished);
        if (!weighted)
            continue;
        ServerAnimStallSample &sample = s_serverStall[num];
        const float *origin = ent->r.currentOrigin;
        const bool same = sample.signature == signature;
        const bool moved = sample.origin[0] != origin[0] || sample.origin[1] != origin[1]
            || sample.origin[2] != origin[2];
        if (same && finished && !moved)
        {
            sample.frozenSince = 0;
            continue;
        }
        if (!same)
        {
            sample.frozenSince = 0;
            sample.origin[0] = origin[0];
            sample.origin[1] = origin[1];
            sample.origin[2] = origin[2];
        }
        else if (!sample.frozenSince)
            sample.frozenSince = level.time;
        sample.signature = signature;
        if (!sample.frozenSince || level.time - sample.frozenSince < 1000
            || level.time - sample.lastLog < 2000)
            continue;
        sample.lastLog = level.time;
        char anims[512];
        G_SP_FormatWeightedAnims(tree, anims, sizeof(anims));
        Com_Printf(15, "bo1_animcmd_svstall: t=%d ent=%d frozen=%dms moved=%d origin %.1f %.1f %.1f"
            " anims %s\n", level.time, num, level.time - sample.frozenSince, moved ? 1 : 0,
            origin[0], origin[1], origin[2], anims);
        LogServerStallTree(tree, num, level.time);
    }
}

void G_SP_ResetAnimCommands()
{
    memset(commands, 0, sizeof(commands));
    memset(references, 0, sizeof(references));
    memset(nodeRefs, 0, sizeof(nodeRefs));
    memset(entities, 0, sizeof(entities));
    memset(deferred, 0, sizeof(deferred));
    memset(s_serverStall, 0, sizeof(s_serverStall));
    s_nextServerStallSample = 0;
    nextCommand = 1;
    latestAnimCommandSnapshotTime = 0;
}

void G_SP_GetAnimCommandUsage(int *referenced, int *protectedCommands, int *snapshotTime)
{
    *referenced = *protectedCommands = 0;
    *snapshotTime = latestAnimCommandSnapshotTime;
    for (int i = 1; i < ARRAY_COUNT(commands); ++i)
    {
        if (references[i])
            ++*referenced;
        else if ((commands[i].type == 1 || commands[i].type == 2
            || commands[i].type == 4 || commands[i].type == 5)
            && commands[i].startTime > latestAnimCommandSnapshotTime)
            ++*protectedCommands;
    }
}

// zombies: clear a client slot's deferral table. The flags describe commands withheld from that
// slot's snapshots; a freed, reused or not-yet-active slot must not retain another session's
// deferred history and bypass the acknowledgement window later.
void G_SP_ResetClientAnimCommands(int clientNum)
{
    if (clientNum >= 0 && clientNum < (int)ARRAY_COUNT(deferred))
        memset(deferred[clientNum], 0, sizeof(deferred[clientNum]));
}

// zombies: G_SaveState's animation command sections. SP keeps the commands in a 1024-entry
// pool with free/used lists of 6-byte nodes {self, prev, next} (SP 0x01C01908, heads 0x01A55FDC..E8)
// and a uint16 reference count per command (SP 0x01BD9B58); the per-node references live in the
// XAnim info. KB's history (above) has no lists, so each SP section carries KB's counterpart
// (DERIVED): the records section the allocator cursor, the list section every command slot in use
// in index order, the heads section the per-info references. Not saved: the per-client deferral
// flags (network acknowledgement state, cleared by the reader) and the per-entity owner handles
// (the entity records carry the sequence, SP 0x007EA67B).
void G_SP_WriteAnimCommandRecords(MemoryFile *memFile)
{
    // SP 0x007EDD8A..0x007EDDD8 writes the 1024 list nodes.
    int cursor = nextCommand;
    MemFile_WriteData(memFile, 4, (unsigned char *)&cursor);
}

void G_SP_ReadAnimCommandRecords(MemoryFile *memFile)
{
    // SP 0x007ED056..0x007ED075 reads the 1024 list nodes.
    int cursor;
    MemFile_ReadData(memFile, 4, (unsigned char *)&cursor);
    if (cursor < 1 || cursor >= ARRAY_COUNT(commands))
        Com_Error(ERR_DROP, "\x15G_LoadGame: animcmd num out of range (%i, MAX = %i)", cursor, ARRAY_COUNT(commands));
    nextCommand = cursor;
    memset(deferred, 0, sizeof(deferred));
}

void G_SP_WriteAnimCommandList(MemoryFile *memFile)
{
    // SP 0x007EDDDA..0x007EDF1E: for each used command, its index (int), the 0x2C-byte command
    // and its uint16 reference count; -1 ends the list.
    for (int i = 1; i < ARRAY_COUNT(commands); ++i)
    {
        if (!commands[i].type)
            continue;
        iassert(references[i] >= 0 && references[i] <= 0xFFFF);
        unsigned short count = (unsigned short)references[i];
        MemFile_WriteData(memFile, 4, (unsigned char *)&i);
        MemFile_WriteData(memFile, sizeof(AnimCommand), (unsigned char *)&commands[i]);
        MemFile_WriteData(memFile, 2, (unsigned char *)&count);
    }
    int end = -1;
    MemFile_WriteData(memFile, 4, (unsigned char *)&end);
}

void G_SP_ReadAnimCommandList(MemoryFile *memFile)
{
    // SP 0x007ED077..0x007ED0F1. The pool is empty here (SP 0x005579D0 ran before the VM load).
    memset(commands, 0, sizeof(commands));
    memset(references, 0, sizeof(references));
    int index;
    MemFile_ReadData(memFile, 4, (unsigned char *)&index);
    while (index >= 0)
    {
        if (index < 1 || index >= ARRAY_COUNT(commands))
            Com_Error(ERR_DROP, "\x15G_LoadGame: animcmd num out of range (%i, MAX = %i)", index, ARRAY_COUNT(commands));
        unsigned short count;
        MemFile_ReadData(memFile, sizeof(AnimCommand), (unsigned char *)&commands[index]);
        MemFile_ReadData(memFile, 2, (unsigned char *)&count);
        references[index] = count;
        MemFile_ReadData(memFile, 4, (unsigned char *)&index);
    }
}

void G_SP_WriteAnimCommandHeads(MemoryFile *memFile)
{
    // SP 0x007EA760 writes the free and used list heads/tails as int16 node indices.
    for (int i = 1; i < g_xAnimInfoCount; ++i)
    {
        const AnimCommandRefs &refs = nodeRefs[i];
        if (!refs.current && !refs.dependent && !refs.previous)
            continue;
        short info = (short)i;
        MemFile_WriteData(memFile, 2, (unsigned char *)&info);
        MemFile_WriteData(memFile, sizeof(refs), (unsigned char *)&refs);
    }
    short end = -1;
    MemFile_WriteData(memFile, 2, (unsigned char *)&end);
}

void G_SP_ReadAnimCommandHeads(MemoryFile *memFile)
{
    // SP 0x007EA890.
    memset(nodeRefs, 0, sizeof(nodeRefs));
    short info;
    MemFile_ReadData(memFile, 2, (unsigned char *)&info);
    while (info >= 0)
    {
        if (info < 1 || info >= g_xAnimInfoCount)
            Com_Error(ERR_DROP, "\x15G_LoadGame: animcmd info out of range (%i, MAX = %i)", info, g_xAnimInfoCount);
        MemFile_ReadData(memFile, sizeof(AnimCommandRefs), (unsigned char *)&nodeRefs[info]);
        MemFile_ReadData(memFile, 2, (unsigned char *)&info);
    }
}

void G_SP_BackupAnimCommands(bool save)
{
    static AnimCommand savedCommands[ARRAY_COUNT(commands)];
    static int savedReferences[ARRAY_COUNT(references)];
    static bool savedDeferred[32][1025];
    static AnimCommandRefs savedRefs[ARRAY_COUNT(nodeRefs)];
    static unsigned int savedNext;
    if (save)
    {
        memcpy(savedCommands, commands, sizeof(commands));
        memcpy(savedReferences, references, sizeof(references));
        memcpy(savedDeferred, deferred, sizeof(deferred));
        memcpy(savedRefs, nodeRefs, sizeof(nodeRefs));
        savedNext = nextCommand;
        return;
    }
    memcpy(commands, savedCommands, sizeof(commands));
    memcpy(references, savedReferences, sizeof(references));
    memcpy(deferred, savedDeferred, sizeof(deferred));
    memcpy(nodeRefs, savedRefs, sizeof(nodeRefs));
    nextCommand = savedNext;
}

void SV_SP_CollectAnimCommands()
{
    // bo1: was zombiemode-only; the SP front end runs with zombiemode 0 and needs the
    // SP scripted-anim pipeline too (Com_IsSPLevel = zombie map or the SP front end).
    if (!Com_IsSPLevel())
        return;
    // zombies: snapshot collection advances the reuse watermark (SP 0x006048e6).
    // KB omits bot snapshots entirely. Collect once per send pass even with no
    // receiving client, or unreferenced clear/knob commands remain protected forever.
    latestAnimCommandSnapshotTime = level.time;
    // Task 47: pool headroom every 5 s of level time while bo1_animcmd_debug is on.
    static int s_nextAnimCommandPoolLog, s_lastAnimCommandPoolTime;
    if (AnimCmdDebugOn() && (!s_nextAnimCommandPoolLog || level.time >= s_nextAnimCommandPoolLog
        || level.time < s_lastAnimCommandPoolTime))
    {
        s_nextAnimCommandPoolLog = level.time + 5000;
        s_lastAnimCommandPoolTime = level.time;
        const AnimCommandPoolUsage usage = QueryAnimCommandPool();
        const int records = ARRAY_COUNT(commands) - 1;
        Com_Printf(15, "bo1_animcmd_pool: time %d records %d used %d protected %d free %d deferred %d cursor %u\n",
            level.time, records, usage.used, usage.protectedSlots,
            records - usage.used - usage.protectedSlots, usage.deferredSlots, nextCommand);
    }
}

// zombies: collect/sort commands (SP 0x00604894, comparator 0x00650100), then write
// the list (SP 0x0087F000). KB uses the serialized path for loopback too; no server pointers
// cross the message boundary. Collection and writing are adjacent in KB's snapshot send.
void SV_SP_WriteAnimCommands(client_t *client, msg_t *msg)
{
    // bo1: was zombiemode-only; the SP front end runs with zombiemode 0 and needs the
    // SP scripted-anim pipeline too (Com_IsSPLevel = zombie map or the SP front end).
    if (!Com_IsSPLevel())
        return;
    const int clientNum = client - svs.clients;
    // issue #54: only an active client receives normal snapshots and may defer commands for
    // entities outside its snapshot. Clear and leave the deferral table untouched for any
    // other state (loading or dropped) so a freed/reused slot cannot replay stale history.
    const bool active = client->header.state == CS_ACTIVE;
    if (!active)
        memset(deferred[clientNum], 0, sizeof(deferred[clientNum]));
    const clientSnapshot_t *frame = &client->frames[client->header.netchan.outgoingSequence & 31];
    bool sent[MAX_GENTITIES_SV] = {};
    for (int i = 0; i < frame->num_entities; ++i)
        sent[svsHeader.snapshotEntities[(frame->first_entity + i) % svsHeader.numSnapshotEntities].number] = true;
    const int acknowledged = AcknowledgedTime(client);
    // zombies: SP Com_ServerLoop runs G_RunFrame, then SV_SendClientMessages
    // (0x0087E2A0), which calls SV_BuildClientSnapshot at 0x004659C7. Its
    // command collection advances this separate watermark (0x006048E0).
    // KB collects here immediately before serialization, after G_RunFrame.
    // SV_SendClientMessages also collects when KB has only snapshot-less bots.
    SV_SP_CollectAnimCommands();
    // Task 47b (bug 2026-11-29): the anim name hash belongs to its command record. The old code
    // kept a parallel listHashes[] array and sorted only the command array, so every command was
    // then written with another command's name hash. A walk command could carry a traverse/attack
    // hash on the wire, the client drove the wrong leaf, and the real walk chain stayed at weight 0
    // (the "zombie anim is STILL" freeze). Sort the pair together.
    struct WireCommand
    {
        AnimCommand command;
        unsigned int hash;
    };
    WireCommand list[1024];
    int count = 0;
    for (int i = 1; i < ARRAY_COUNT(commands); ++i)
    {
        const AnimCommand &command = commands[i];
        if (!command.startTime)
            continue;
        if (command.startTime <= acknowledged && !deferred[clientNum][i])
            continue;
        // KB sends every visible entity each snapshot, without SP's distance anim throttling.
        if (sent[command.entnum])
        {
            // Task 47: a command that was deferred while the entity was outside this client's
            // snapshot is sent now with its original start time, i.e. older than the client's
            // replay watermark. Logged so a frozen pose can be matched against a late delivery.
            if (deferred[clientNum][i] && AnimCmdDebugOn() && s_animCmdLateLogged < 120)
            {
                ++s_animCmdLateLogged;
                const XAnimTree_s *tree = g_entities[command.entnum].pAnimTree;
                Com_Printf(15, "bo1_animcmd_late: client %d ent %d type %d name %s cmdtime %d now %d lag %d\n",
                    clientNum, command.entnum, command.type,
                    tree ? XAnimGetAnimNodeName(XAnimGetAnims(tree), command.anim) : "?",
                    command.startTime, svsHeader.time, svsHeader.time - command.startTime);
            }
            if (active)
                deferred[clientNum][i] = false;
            // Restored save records (and any record stored before the name hash existed) have no hash;
            // resolve it from the entity's tree now so the client can map the name onto its own tree.
            if (!commandAnimHashes[i])
            {
                const XAnimTree_s *tree = g_entities[command.entnum].pAnimTree;
                commandAnimHashes[i] = AnimCommandNameHash(
                    tree ? XAnimGetAnimNodeName(XAnimGetAnims(tree), command.anim) : "");
            }
            list[count].command = command;
            list[count].hash = commandAnimHashes[i];
            ++count;
        }
        else if (active)
            deferred[clientNum][i] = true;
    }
    std::sort(list, list + count, [](const WireCommand &a, const WireCommand &b)
    {
        if (a.command.startTime != b.command.startTime)
            return a.command.startTime < b.command.startTime;
        if (a.command.entnum != b.command.entnum)
            return a.command.entnum < b.command.entnum;
        return a.command.sequence < b.command.sequence;
    });
    AnimCommandMsgState state;
    for (int i = 0; i < count; ++i)
        MSG_WriteAnimCommand(msg, svsHeader.time, &state, &list[i].command, list[i].hash);
    MSG_WriteBits(msg, 11, 4);
}
