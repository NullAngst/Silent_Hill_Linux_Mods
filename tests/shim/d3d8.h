// Just enough of <d3d8.h> to build common/minimap.cpp on Linux for
// tests/minimap_test.cpp. The device is never called there.
#pragma once

#include "windows.h"

using D3DCOLOR = DWORD;
#define D3DCOLOR_ARGB(a, r, g, b) ((D3DCOLOR)((((a) & 0xff) << 24) | (((r) & 0xff) << 16) | (((g) & 0xff) << 8) | ((b) & 0xff)))
#define D3DFVF_XYZRHW 0x004
#define D3DFVF_DIFFUSE 0x040

enum D3DSTATEBLOCKTYPE { D3DSBT_ALL = 1 };
enum D3DPRIMITIVETYPE { D3DPT_TRIANGLELIST = 4 };
enum D3DRENDERSTATETYPE
{
    D3DRS_ZENABLE, D3DRS_ZWRITEENABLE, D3DRS_LIGHTING, D3DRS_FOGENABLE, D3DRS_STENCILENABLE, D3DRS_CULLMODE, D3DRS_FILLMODE,
    D3DRS_SHADEMODE, D3DRS_COLORWRITEENABLE, D3DRS_ALPHATESTENABLE, D3DRS_ALPHABLENDENABLE, D3DRS_SRCBLEND, D3DRS_DESTBLEND, D3DRS_BLENDOP
};
enum D3DTEXTURESTAGESTATETYPE { D3DTSS_COLOROP, D3DTSS_COLORARG1, D3DTSS_ALPHAOP, D3DTSS_ALPHAARG1, D3DTSS_TEXTURETRANSFORMFLAGS };
enum { D3DTOP_DISABLE = 1, D3DTOP_SELECTARG1 = 2, D3DTA_DIFFUSE = 0, D3DTTFF_DISABLE = 0 };
enum { D3DBLEND_SRCALPHA = 5, D3DBLEND_INVSRCALPHA = 6, D3DBLENDOP_ADD = 1, D3DCULL_NONE = 1, D3DFILL_SOLID = 3, D3DSHADE_GOURAUD = 2 };

struct IDirect3DVertexBuffer8 { virtual unsigned long Release() = 0; };
struct IDirect3DIndexBuffer8 { virtual unsigned long Release() = 0; };
struct IDirect3DBaseTexture8;

struct IDirect3DDevice8
{
    virtual HRESULT CreateStateBlock(D3DSTATEBLOCKTYPE, DWORD*) = 0;
    virtual HRESULT ApplyStateBlock(DWORD) = 0;
    virtual HRESULT DeleteStateBlock(DWORD) = 0;
    virtual HRESULT GetStreamSource(UINT, IDirect3DVertexBuffer8**, UINT*) = 0;
    virtual HRESULT SetStreamSource(UINT, IDirect3DVertexBuffer8*, UINT) = 0;
    virtual HRESULT GetIndices(IDirect3DIndexBuffer8**, UINT*) = 0;
    virtual HRESULT SetIndices(IDirect3DIndexBuffer8*, UINT) = 0;
    virtual HRESULT SetVertexShader(DWORD) = 0;
    virtual HRESULT SetPixelShader(DWORD) = 0;
    virtual HRESULT SetTexture(DWORD, IDirect3DBaseTexture8*) = 0;
    virtual HRESULT SetRenderState(D3DRENDERSTATETYPE, DWORD) = 0;
    virtual HRESULT SetTextureStageState(DWORD, D3DTEXTURESTAGESTATETYPE, DWORD) = 0;
    virtual HRESULT DrawPrimitiveUP(D3DPRIMITIVETYPE, UINT, const void*, UINT) = 0;
};
