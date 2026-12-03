#include "r_vertexstream2.h"
#include <qcommon/common.h>
#include <qcommon/threads.h>

#include <cstring>
#include "r_buffers.h"
#include "r_dvars.h"
#include "r_init.h"

extern const dvar_t *bo1_defer_stream2; // issue #11: create on the render thread instead of the loading thread

IDirect3DVertexBuffer9 *stream2VertexBuffer;
unsigned int stream2AllocatedSize;

// Issue #11: the loading thread used to create this buffer while the render thread was inside a D3D9 call.
// On the NVIDIA user-mode driver the two calls can wait on the same semaphore forever. When the deferral is
// on, a caller that is not the render thread only parks the size; the render thread creates and zero-fills it
// in R_VertexStream2_ProcessPending (called at the top of RB_Resource_Update_Internal).
static volatile unsigned int s_pendingStream2ByteSize;

static bool R_VertexStream2_DeferCreate()
{
    return dx.device
        && bo1_defer_stream2
        && bo1_defer_stream2->current.enabled
        && !Sys_IsRenderThread();
}

static void R_VertexStream2_InitNow(unsigned int stream2ByteSize)
{
    float *vbPtr; // [esp+0h] [ebp-8h]

    Com_Printf(8, "vertex stream 2: --------------------------\n");
    Com_Printf(8, "vertex stream 2: needs %u bytes\n", stream2ByteSize);
    if ( stream2AllocatedSize == stream2ByteSize )
    {
        Com_Printf(8, "vertex stream 2: already allocated %u bytes\n", stream2AllocatedSize);
    }
    else if ( stream2ByteSize )
    {
        if ( stream2AllocatedSize )
            R_VertexStream2_Shutdown();
        if ( AllocateVertexStream2Buffer(stream2ByteSize) )
        {
            Com_Printf(8, "vertex stream 2: vertex buffer allocate ok\n");
            vbPtr = (float *)R_LockVertexBuffer(stream2VertexBuffer, 0, 0, 0);
            if ( vbPtr )
            {
                memset((unsigned __int8 *)vbPtr, 0, stream2ByteSize);
                R_UnlockVertexBuffer(stream2VertexBuffer);
            }
            stream2AllocatedSize = stream2ByteSize;
        }
        else
        {
            Com_Printf(8, "vertex stream 2: vertex buffer allocate failed\n");
        }
    }
    Com_Printf(8, "vertex stream 2: --------------------------\n");
}

void __cdecl R_VertexStream2_Init(unsigned int stream2ByteSize)
{
    if ( R_VertexStream2_DeferCreate() )
    {
        if ( stream2ByteSize && stream2ByteSize != stream2AllocatedSize )
        {
            s_pendingStream2ByteSize = stream2ByteSize;
            Com_Printf(8, "bo1_stream2: defer create size=%u (allocated=%u, the render thread creates it)\n",
                stream2ByteSize, stream2AllocatedSize);
        }
        else
        {
            Com_Printf(8, "bo1_stream2: defer create skipped size=%u (allocated=%u)\n",
                stream2ByteSize, stream2AllocatedSize);
        }
        return;
    }
    R_VertexStream2_InitNow(stream2ByteSize);
}

void __cdecl R_VertexStream2_ProcessPending()
{
    if ( !s_pendingStream2ByteSize || !Sys_IsRenderThread() )
        return;
    unsigned int stream2ByteSize = s_pendingStream2ByteSize;
    s_pendingStream2ByteSize = 0;
    Com_Printf(8, "bo1_stream2: deferred create size=%u on the render thread\n", stream2ByteSize);
    R_VertexStream2_InitNow(stream2ByteSize);
}

bool __cdecl AllocateVertexStream2Buffer(unsigned int stream2ByteSize)
{
    R_AllocDynamicVertexBuffer(&stream2VertexBuffer, stream2ByteSize);
    return stream2VertexBuffer != 0;
}

void __cdecl R_VertexStream2_Shutdown()
{
    s_pendingStream2ByteSize = 0;
    if ( stream2AllocatedSize )
        FreeVertexStream2Buffer();
    stream2AllocatedSize = 0;
}

void FreeVertexStream2Buffer()
{
    R_FreeStaticVertexBuffer(stream2VertexBuffer);
}

unsigned __int8 *__cdecl R_VertexStream2_Lock(unsigned int *stream2LockedSize)
{
    unsigned __int8 *result; // eax

    if ( stream2AllocatedSize )
    {
        result = (unsigned __int8 *)R_LockVertexBuffer(stream2VertexBuffer, 0, 0, 0);
        *stream2LockedSize = stream2AllocatedSize;
    }
    else
    {
        *stream2LockedSize = 0;
        return 0;
    }
    return result;
}

void __cdecl R_VertexStream2_Unlock()
{
    if ( stream2AllocatedSize )
        R_UnlockVertexBuffer(stream2VertexBuffer);
}

void __cdecl R_VertexStream2_Clear()
{
    unsigned __int8 *stream2Ptr; // [esp+0h] [ebp-8h]
    unsigned int stream2Size; // [esp+4h] [ebp-4h] BYREF

    stream2Ptr = R_VertexStream2_Lock(&stream2Size);
    if ( stream2Ptr )
        memset(stream2Ptr, 0, stream2Size);
    R_VertexStream2_Unlock();
}

IDirect3DVertexBuffer9 **__cdecl R_VertexStream2_GetVB()
{
    return &stream2VertexBuffer;
}

