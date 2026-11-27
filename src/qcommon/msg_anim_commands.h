#pragma once

struct msg_t;

// zombies: SP animation command record (SP 0x004E7D80), also carried by snapshots.
struct AnimCommand
{
    int index;
    int type;
    int startTime;
    int sequence;
    int entnum;
    unsigned int anim;
    unsigned int root;
    float weight;
    float rate;
    float time;
    unsigned int flags;
};
static_assert(sizeof(AnimCommand) == 44);

struct AnimCommandMsgState
{
    int entity = -1;
    int time = -1;
};

// zombies: FNV-1a 32-bit over the animation name. The record on the wire carries this instead of
// the tree index: a network client builds its `generic_human` animtree from the cgame script set,
// which is smaller than the server's game script set, so the same index names a different
// animation there (a shifted walk / a player pose). Names are the layout-independent identity.
inline unsigned int AnimCommandNameHash(const char *name)
{
    unsigned int hash = 2166136261u;
    if (name)
        for (const unsigned char *p = (const unsigned char *)name; *p; ++p)
        {
            hash ^= *p;
            hash *= 16777619u;
        }
    return hash;
}

// animNameHash is AnimCommandNameHash(command->anim's name in the sender's tree). A non-leaf node has
// no name (XAnimGetAnimName returns ""): the writer then sends command->anim's 11-bit index instead
// (internal-node indices are the same in the server and client trees), which MSG_ReadAnimCommand stores
// in command->anim for the receiver to apply directly. 0 = index follows.
void MSG_WriteAnimCommand(msg_t *msg, int snapshotTime, AnimCommandMsgState *state, const AnimCommand *command,
    unsigned int animNameHash);
// False at the list terminator or on overflow. Invalid tags set overflowed. For a leaf, command->anim is
// left 0: the receiver resolves animNameHash against its own tree. For a non-leaf, command->anim carries
// the sender's index and animNameHash is 0.
bool MSG_ReadAnimCommand(msg_t *msg, int snapshotTime, AnimCommandMsgState *state, AnimCommand *command,
    unsigned int *animNameHash);
