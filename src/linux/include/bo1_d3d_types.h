#pragma once
// Task 70: the D3D pointer/enum *types* that shared, non-renderer headers mention.
//
// The Linux dedicated target compiles no renderer translation unit and provides no
// D3D function or interface implementation. Shared headers such as
// database/db_registry.h, xanim/xanim.h, physics/phys_traverse.h and
// flame/flame_system.h include gfx_d3d/r_material.h or <d3d9.h>, whose structs
// contain IDirect3D* pointers and a few D3D enums. C++ cannot parse those
// declarations without the names, so this header supplies only:
//   * forward declarations of the opaque interfaces (always used as pointers),
//   * the integer enum typedefs,
//   * the two PODs used by value inside r_init.h (display mode, present params).
// It declares no method and no D3D entry point; those stay out of the link.
//
// This is deliberately not named d3d9.h: the include is selected only by the
// Linux build (see the BO1_LINUX branches in the gfx headers), and no renderer
// implementation can be compiled against it by accident.

#include <windows.h>

// Opaque COM-style interfaces. Pointers to these are 4 bytes on i386, which is
// the only property the shared struct layouts rely on.
struct IDirect3D9;
struct IDirect3DDevice9;
struct IDirect3DBaseTexture9;
struct IDirect3DTexture9;
struct IDirect3DCubeTexture9;
struct IDirect3DVolumeTexture9;
struct IDirect3DSurface9;
struct IDirect3DVertexBuffer9;
struct IDirect3DIndexBuffer9;
struct IDirect3DVertexShader9;
struct IDirect3DPixelShader9;
struct IDirect3DVertexDeclaration9;
struct IDirect3DQuery9;
struct IDirect3DSwapChain9;
struct IDirect3DResource9;

// Used by shared renderer headers that a server TU includes; only as a pointer
// and as a small POD in function prototypes, never executed here.
struct IUnknown;
typedef struct _D3DVERTEXELEMENT9
{
    WORD Stream;
    WORD Offset;
    BYTE Type;
    BYTE Method;
    BYTE Usage;
    BYTE UsageIndex;
} _D3DVERTEXELEMENT9;

// Pointer aliases used by binktextures.h/r_cinematic.h and rb_resource.h.
typedef IDirect3D9 *LPDIRECT3D9;
typedef IDirect3DDevice9 *LPDIRECT3DDEVICE9;
typedef IDirect3DBaseTexture9 *LPDIRECT3DBASETEXTURE9;
typedef IDirect3DTexture9 *LPDIRECT3DTEXTURE9;
typedef IDirect3DCubeTexture9 *LPDIRECT3DCUBETEXTURE9;
typedef IDirect3DVolumeTexture9 *LPDIRECT3DVOLUMETEXTURE9;
typedef IDirect3DSurface9 *LPDIRECT3DSURFACE9;
typedef IDirect3DVertexBuffer9 *LPDIRECT3DVERTEXBUFFER9;
typedef IDirect3DIndexBuffer9 *LPDIRECT3DINDEXBUFFER9;
typedef IDirect3DVertexShader9 *LPDIRECT3DVERTEXSHADER9;
typedef IDirect3DPixelShader9 *LPDIRECT3DPIXELSHADER9;
typedef IDirect3DVertexDeclaration9 *LPDIRECT3DVERTEXDECLARATION9;
typedef IDirect3DQuery9 *LPDIRECT3DQUERY9;
typedef IDirect3DSwapChain9 *LPDIRECT3DSWAPCHAIN9;

typedef int _D3DFORMAT;
typedef int _D3DMULTISAMPLE_TYPE;
typedef int _D3DTEXTUREFILTERTYPE;

struct _D3DDISPLAYMODE
{
    unsigned int Width;
    unsigned int Height;
    unsigned int RefreshRate;
    _D3DFORMAT Format;
};

struct _D3DPRESENT_PARAMETERS_
{
    unsigned int BackBufferWidth;
    unsigned int BackBufferHeight;
    _D3DFORMAT BackBufferFormat;
    unsigned int BackBufferCount;
    _D3DMULTISAMPLE_TYPE MultiSampleType;
    unsigned int MultiSampleQuality;
    int SwapEffect;
    HWND hDeviceWindow;
    int Windowed;
    int EnableAutoDepthStencil;
    _D3DFORMAT AutoDepthStencilFormat;
    unsigned int Flags;
    unsigned int FullScreen_RefreshRateInHz;
    unsigned int PresentationInterval;
};

struct _D3DCAPS9;
