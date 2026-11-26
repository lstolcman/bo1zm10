#pragma once
// Minimal D3D9 type surface for the Linux dedicated build. The renderer is not
// compiled; these types only have to let the shared headers parse and keep
// pointer-sized fields (interfaces are pointers, enums are 4 bytes).
#include <windows.h>

typedef unsigned int D3DCOLOR;
typedef int D3DFORMAT;
typedef int D3DRESOURCETYPE;
typedef int D3DPOOL;
typedef int D3DPRIMITIVETYPE;
typedef int D3DDEVTYPE;
typedef int D3DSWAPEFFECT;
typedef int D3DMULTISAMPLE_TYPE;
typedef int D3DFILLMODE;
typedef int D3DBLEND;
typedef int D3DBLENDOP;
typedef int D3DCULL;
typedef int D3DCMPFUNC;
typedef int D3DSTENCILOP;
typedef int D3DTEXTUREFILTERTYPE;
typedef int D3DTEXTUREADDRESS;
typedef int D3DTEXTUREOP;
typedef int D3DSAMPLERSTATETYPE;
typedef int D3DRENDERSTATETYPE;
typedef int D3DTEXTURESTAGESTATETYPE;
typedef int D3DQUERYTYPE;
typedef int D3DGETDATA_FLAGS;
typedef int D3DISSUE_FLAGS;
typedef int D3DLOCK_FLAGS;
typedef int D3DDECLTYPE;
typedef int D3DDECLUSAGE;
typedef int D3DDECLMETHOD;
typedef int D3DDECLUSAGE;
typedef int D3DSTATEBLOCKTYPE;
typedef int D3DTRANSFORMSTATETYPE;
typedef int D3DBACKBUFFER_TYPE;
typedef int D3DCUBEMAP_FACES;

// The decompiled headers use the MSVC tag names in a few places.
typedef int _D3DFORMAT;
typedef int _D3DRESOURCETYPE;
typedef int _D3DPOOL;
typedef int _D3DPRIMITIVETYPE;
typedef int _D3DDEVTYPE;
typedef int _D3DSWAPEFFECT;
typedef int _D3DMULTISAMPLE_TYPE;
typedef int _D3DFILLMODE;
typedef int _D3DBLEND;
typedef int _D3DBLENDOP;
typedef int _D3DCULL;
typedef int _D3DCMPFUNC;
typedef int _D3DSTENCILOP;
typedef int _D3DTEXTUREFILTERTYPE;
typedef int _D3DTEXTUREADDRESS;
typedef int _D3DTEXTUREOP;
typedef int _D3DSAMPLERSTATETYPE;
typedef int _D3DRENDERSTATETYPE;
typedef int _D3DTEXTURESTAGESTATETYPE;
typedef int _D3DQUERYTYPE;
typedef int _D3DDECLTYPE;
typedef int _D3DDECLUSAGE;
typedef int _D3DDECLMETHOD;

struct IUnknown
{
    virtual long QueryInterface(const void *riid, void **ppvObject) = 0;
    virtual unsigned long AddRef() = 0;
    virtual unsigned long Release() = 0;
protected:
    virtual ~IUnknown() {}
};
struct IDirect3D9;
struct IDirect3D9Ex;
struct IDirect3DDevice9;
struct IDirect3DDevice9Ex;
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
typedef IDirect3D9 *LPDIRECT3D9;
typedef IDirect3DDevice9 *LPDIRECT3DDEVICE9;
typedef IDirect3DTexture9 *LPDIRECT3DTEXTURE9;
typedef IDirect3DCubeTexture9 *LPDIRECT3DCUBETEXTURE9;
typedef IDirect3DVolumeTexture9 *LPDIRECT3DVOLUMETEXTURE9;
typedef IDirect3DSurface9 *LPDIRECT3DSURFACE9;
typedef IDirect3DVertexBuffer9 *LPDIRECT3DVERTEXBUFFER9;
typedef IDirect3DIndexBuffer9 *LPDIRECT3DINDEXBUFFER9;
typedef IDirect3DVertexShader9 *LPDIRECT3DVERTEXSHADER9;
typedef IDirect3DPixelShader9 *LPDIRECT3DPIXELSHADER9;
typedef IDirect3DVertexDeclaration9 *LPDIRECT3DVERTEXDECLARATION9;
struct IDirect3D9 : IUnknown {};
struct IDirect3D9Ex : IUnknown {};
struct IDirect3DDevice9 : IUnknown {};
struct IDirect3DDevice9Ex : IUnknown {};
struct IDirect3DBaseTexture9 : IUnknown {};
struct IDirect3DTexture9 : IUnknown {};
struct IDirect3DCubeTexture9 : IUnknown {};
struct IDirect3DVolumeTexture9 : IUnknown {};
struct IDirect3DSurface9 : IUnknown {};
struct IDirect3DVertexBuffer9 : IUnknown {};
struct IDirect3DIndexBuffer9 : IUnknown {};
struct IDirect3DVertexShader9 : IUnknown {};
struct IDirect3DPixelShader9 : IUnknown {};
struct IDirect3DVertexDeclaration9 : IUnknown {};
struct IDirect3DQuery9 : IUnknown {};
struct IDirect3DSwapChain9 : IUnknown {};
struct IDirect3DResource9 : IUnknown {};

typedef struct D3DVERTEXELEMENT9 { WORD Stream; WORD Offset; BYTE Type; BYTE Method; BYTE Usage; BYTE UsageIndex; } D3DVERTEXELEMENT9;
typedef D3DVERTEXELEMENT9 _D3DVERTEXELEMENT9;
typedef struct D3DVIEWPORT9 { DWORD X, Y, Width, Height; float MinZ, MaxZ; } D3DVIEWPORT9;
typedef struct D3DLOCKED_RECT { int Pitch; void *pBits; } D3DLOCKED_RECT;
typedef struct D3DSURFACE_DESC { D3DFORMAT Format; D3DRESOURCETYPE Type; DWORD Usage; D3DPOOL Pool; UINT Width; UINT Height; } D3DSURFACE_DESC;
typedef struct D3DPRESENT_PARAMETERS { UINT BackBufferWidth, BackBufferHeight; D3DFORMAT BackBufferFormat; UINT BackBufferCount; D3DMULTISAMPLE_TYPE MultiSampleType; DWORD MultiSampleQuality; D3DSWAPEFFECT SwapEffect; HWND hDeviceWindow; BOOL Windowed; BOOL EnableAutoDepthStencil; D3DFORMAT AutoDepthStencilFormat; DWORD Flags; UINT FullScreen_RefreshRateInHz; UINT PresentationInterval; } D3DPRESENT_PARAMETERS;
typedef struct D3DCAPS9 { DWORD Caps; } D3DCAPS9;
typedef struct D3DDISPLAYMODE { UINT Width, Height, RefreshRate; D3DFORMAT Format; } D3DDISPLAYMODE;
typedef D3DCAPS9 _D3DCAPS9;
typedef D3DDISPLAYMODE _D3DDISPLAYMODE;
typedef D3DPRESENT_PARAMETERS _D3DPRESENT_PARAMETERS_;

#define D3D_SDK_VERSION 32
#define D3DADAPTER_DEFAULT 0
#define D3DDEVTYPE_HAL 1
#define D3DDEVTYPE_REF 2
#define D3DDEVTYPE_SW 3
#define D3DCREATE_HARDWARE_VERTEXPROCESSING 0x40
#define D3DCREATE_SOFTWARE_VERTEXPROCESSING 0x20
#define D3DCREATE_MULTITHREADED 4
#define D3DPOOL_DEFAULT 0
#define D3DPOOL_MANAGED 1
#define D3DPOOL_SYSTEMMEM 2
#define D3DPOOL_SCRATCH 3
#define D3DFMT_UNKNOWN 0
#define D3DFMT_R8G8B8 20
#define D3DFMT_A8R8G8B8 21
#define D3DFMT_X8R8G8B8 22
#define D3DFMT_R5G6B5 23
#define D3DFMT_X1R5G5B5 24
#define D3DFMT_A1R5G5B5 25
#define D3DFMT_A4R4G4B4 26
#define D3DFMT_A8 28
#define D3DFMT_A8L8 51
#define D3DFMT_A8B8G8R8 32
#define D3DFMT_L8 50
#define D3DFMT_DXT1 0x31545844
#define D3DFMT_DXT3 0x33545844
#define D3DFMT_DXT5 0x35545844
#define D3DFMT_D16 80
#define D3DFMT_D15S1 73
#define D3DFMT_D24X8 77
#define D3DFMT_D24S8 75
#define D3DFMT_D24FS8 82
#define D3DFMT_D16_LOCKABLE 70
#define D3DFMT_INDEX16 101
#define D3DFMT_R32F 114
#define D3DFMT_G16R16 34
#define D3DFMT_G16R16F 113
#define D3DFMT_A16B16G16R16 36
#define D3DFMT_A16B16G16R16F 113
#define D3D_OK 0
#define D3DERR_INVALIDCALL 0x8876086C
#define D3DERR_NOTAVAILABLE 0x8876086A
#define D3DERR_DEVICELOST 0x88760868
#define D3DERR_DEVICENOTRESET 0x88760869
#define D3DDDIERR_DEVICEREMOVED 0x88760870
#define D3DCOLOR_XRGB(r,g,b) ((D3DCOLOR)(0xFF000000|((r)<<16)|((g)<<8)|(b)))
#define D3DDECL_END() {0xFF,0,D3DDECLTYPE_UNUSED,0,0,0}
#define D3DDECLTYPE_UNUSED 0
#define D3DDECLTYPE_FLOAT2 2
#define D3DDECLTYPE_FLOAT4 5
#define D3DDECLUSAGE_POSITIONT 9
#define D3DDECLUSAGE_TEXCOORD 5
#define D3DDECLMETHOD_DEFAULT 0
#define D3DSWAPEFFECT_DISCARD 1
#define D3DSWAPEFFECT_COPY 3
#define D3DMULTISAMPLE_NONE 0
#define D3DMULTISAMPLE_NONMASKABLE 1
#define D3DPT_POINTLIST 1
#define D3DPT_LINELIST 2
#define D3DPT_TRIANGLELIST 4
#define D3DPT_TRIANGLESTRIP 5
#define D3DPT_TRIANGLEFAN 6
