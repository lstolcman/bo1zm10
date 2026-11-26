// Task 11c: small server-side glue for functions that lived in client-only
// translation units but are used by the zombie server/game code.
#include <windows.h>

#include <qcommon/common.h>
#include <qcommon/cm_trace.h>
#include <DynEntity/DynEntity_gamestate.h>
#include <DynEntity/DynEntity_coll.h>
#include <DynEntity/DynEntity_client.h>
#include <physics/phys_local.h>
#include <xanim/dobj.h>
#include <universal/com_math.h>

// DynEntity_client.cpp is not compiled (it is a render-side file), but the
// server loads dynamic-entity definitions through these two accessors.
const DynEntityDef *__cdecl DynEnt_GetEntityDef(unsigned __int16 dynEntId, DynEntityDrawType drawType)
{
    return &cm.dynEntDefList[drawType][dynEntId];
}

DynEntityColl *__cdecl DynEnt_GetEntityColl(DynEntityCollType collType, unsigned __int16 dynEntId)
{
    return &cm.dynEntCollList[collType][dynEntId];
}

phys_vec3 *__cdecl phys_cross(phys_vec3 *result, const phys_vec3 *a, const phys_vec3 *b)
{
    float v4 = (float)(a->z * b->x) - (float)(a->x * b->z);
    float v5 = (float)(a->x * b->y) - (float)(a->y * b->x);
    result->x = (float)(a->y * b->z) - (float)(a->z * b->y);
    result->y = v4;
    result->z = v5;
    return result;
}

// cg_drawtools.cpp is client-only; the turret/actor code needs the same
// quaternion-to-matrix conversion.
void __cdecl ConvertQuatToMat(const DObjAnimMat *mat, float (*axis)[3])
{
    const float *q = mat->quat;
    float xx = q[0] * q[0];
    float yy = q[1] * q[1];
    float zz = q[2] * q[2];
    float xy = q[0] * q[1];
    float xz = q[0] * q[2];
    float yz = q[1] * q[2];
    float xw = q[0] * q[3];
    float yw = q[1] * q[3];
    float zw = q[2] * q[3];

    (*axis)[0] = 1.0f - 2.0f * (yy + zz);
    (*axis)[1] = 2.0f * (xy - zw);
    (*axis)[2] = 2.0f * (xz + yw);
    (*axis)[3] = 2.0f * (xy + zw);
    (*axis)[4] = 1.0f - 2.0f * (xx + zz);
    (*axis)[5] = 2.0f * (yz - xw);
    (*axis)[6] = 2.0f * (xz - yw);
    (*axis)[7] = 2.0f * (yz + xw);
    (*axis)[8] = 1.0f - 2.0f * (xx + yy);
}

bool __cdecl Com_IsRagdollTrajectory(const trajectory_t *trajectory)
{
    return trajectory && trajectory->trType >= 0xCu && trajectory->trType <= 0xEu;
}

void __cdecl SV_Flame_Apply_Damage(gentity_s *)
{
    // Fire damage is a client/SP effect; the dedicated zombie server has no
    // flame simulation.
}
