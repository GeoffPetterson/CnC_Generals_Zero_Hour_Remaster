/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2026 TheSuperHackers
**
**	This program is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 3 of the License, or
**	(at your option) any later version.
**
**	This program is distributed in the hope that it will be useful,
**	but WITHOUT ANY WARRANTY; without even the implied warranty of
**	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
**	GNU General Public License for more details.
**
**	You should have received a copy of the GNU General Public License
**	along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

// Remaster @feature Modern renderer. Internal classes of the D3D8-on-D3D11 layer.

#pragma once

#include <windows.h>
#include <d3d8.h>
#include <d3d11_1.h>
#include <dxgi1_6.h>

#include <vector>
#include <unordered_map>
#include <string>
#include "d3d8on11_shaders.h"

namespace d3d8on11
{

template <class T> inline void Safe_Release(T *& p)
{
	if (p)
	{
		p->Release();
		p = nullptr;
	}
}

void Log(const char * format, ...);

class Device;
class BaseTexture;
class Texture;
class Surface;

// ---------------------------------------------------------------------------
// Formats
// ---------------------------------------------------------------------------

enum TextureSwizzle
{
	SWIZZLE_RGBA = 0,		// sample as is
	SWIZZLE_RGB1 = 1,		// force alpha to 1 (X8R8G8B8 stored as BGRA, X1R5G5B5)
	SWIZZLE_LUMINANCE = 2,	// R8 holds luminance: rrr1
	SWIZZLE_LUMINANCE_ALPHA = 3,	// R8G8 holds luminance + alpha: rrrg
};

struct FormatInfo
{
	DXGI_FORMAT gpu_format;	// format of the D3D11 texture
	UINT bytes_per_pixel;	// of the D3D8 layout, 0 for block compressed formats
	UINT block_bytes;		// bytes per 4x4 block, 0 when not block compressed
	int swizzle;			// TextureSwizzle applied in the pixel shader
	bool convert_to_bgra8;	// D3D8 data is converted to B8G8R8A8 on upload
};

bool Get_Format_Info(D3DFORMAT format, FormatInfo & info);
UINT Get_Row_Pitch(D3DFORMAT format, UINT width);
UINT Get_Row_Count(D3DFORMAT format, UINT height);
void Convert_Rows_To_BGRA8(D3DFORMAT format, const BYTE * src, UINT src_pitch, BYTE * dst, UINT dst_pitch, UINT width, UINT rows);

// ---------------------------------------------------------------------------
// Direct3D8 object
// ---------------------------------------------------------------------------

class Direct3D : public IDirect3D8
{
public:
	Direct3D();
	bool Init();

	// IUnknown
	STDMETHOD(QueryInterface)(REFIID riid, void ** ppvObj);
	STDMETHOD_(ULONG, AddRef)();
	STDMETHOD_(ULONG, Release)();

	// IDirect3D8
	STDMETHOD(RegisterSoftwareDevice)(void * pInitializeFunction);
	STDMETHOD_(UINT, GetAdapterCount)();
	STDMETHOD(GetAdapterIdentifier)(UINT Adapter, DWORD Flags, D3DADAPTER_IDENTIFIER8 * pIdentifier);
	STDMETHOD_(UINT, GetAdapterModeCount)(UINT Adapter);
	STDMETHOD(EnumAdapterModes)(UINT Adapter, UINT Mode, D3DDISPLAYMODE * pMode);
	STDMETHOD(GetAdapterDisplayMode)(UINT Adapter, D3DDISPLAYMODE * pMode);
	STDMETHOD(CheckDeviceType)(UINT Adapter, D3DDEVTYPE CheckType, D3DFORMAT DisplayFormat, D3DFORMAT BackBufferFormat, BOOL Windowed);
	STDMETHOD(CheckDeviceFormat)(UINT Adapter, D3DDEVTYPE DeviceType, D3DFORMAT AdapterFormat, DWORD Usage, D3DRESOURCETYPE RType, D3DFORMAT CheckFormat);
	STDMETHOD(CheckDeviceMultiSampleType)(UINT Adapter, D3DDEVTYPE DeviceType, D3DFORMAT SurfaceFormat, BOOL Windowed, D3DMULTISAMPLE_TYPE MultiSampleType);
	STDMETHOD(CheckDepthStencilMatch)(UINT Adapter, D3DDEVTYPE DeviceType, D3DFORMAT AdapterFormat, D3DFORMAT RenderTargetFormat, D3DFORMAT DepthStencilFormat);
	STDMETHOD(GetDeviceCaps)(UINT Adapter, D3DDEVTYPE DeviceType, D3DCAPS8 * pCaps);
	STDMETHOD_(HMONITOR, GetAdapterMonitor)(UINT Adapter);
	STDMETHOD(CreateDevice)(UINT Adapter, D3DDEVTYPE DeviceType, HWND hFocusWindow, DWORD BehaviorFlags, D3DPRESENT_PARAMETERS * pPresentationParameters, IDirect3DDevice8 ** ppReturnedDeviceInterface);

	IDXGIAdapter1 * Get_Adapter() const { return m_adapter; }
	IDXGIFactory2 * Get_Factory() const { return m_factory; }
	const char * Get_Adapter_Name() const { return m_adapter_name; }
	static void Fill_Caps(D3DCAPS8 & caps);

private:
	~Direct3D();

	LONG m_refs;
	IDXGIFactory2 * m_factory;
	IDXGIAdapter1 * m_adapter;
	DXGI_ADAPTER_DESC1 m_adapter_desc;
	char m_adapter_name[128];
	std::vector<D3DDISPLAYMODE> m_modes;
	UINT m_msaa_mask;				// bit n set when n samples work for the back buffer and depth
};

// ---------------------------------------------------------------------------
// Resources
// ---------------------------------------------------------------------------

// Methods shared by every IDirect3DResource8 implementation.
#define D3D8ON11_RESOURCE_METHODS \
	STDMETHOD(GetDevice)(IDirect3DDevice8 ** ppDevice); \
	STDMETHOD(SetPrivateData)(REFGUID, CONST void *, DWORD, DWORD) { return D3D_OK; } \
	STDMETHOD(GetPrivateData)(REFGUID, void *, DWORD *) { return D3DERR_NOTFOUND; } \
	STDMETHOD(FreePrivateData)(REFGUID) { return D3D_OK; } \
	STDMETHOD_(DWORD, SetPriority)(DWORD p) { DWORD old = m_priority; m_priority = p; return old; } \
	STDMETHOD_(DWORD, GetPriority)() { return m_priority; } \
	STDMETHOD_(void, PreLoad)() {}

class BaseTexture : public IDirect3DTexture8
{
public:
	// The cube texture shares this class. Cube faces are subresources face * levels + level.
	BaseTexture(Device * device, UINT width, UINT height, UINT levels, DWORD usage, D3DFORMAT format, D3DPOOL pool, bool cube);
	HRESULT Create();

	// IUnknown
	STDMETHOD(QueryInterface)(REFIID riid, void ** ppvObj);
	STDMETHOD_(ULONG, AddRef)();
	STDMETHOD_(ULONG, Release)();

	D3D8ON11_RESOURCE_METHODS
	STDMETHOD_(D3DRESOURCETYPE, GetType)() { return m_cube ? D3DRTYPE_CUBETEXTURE : D3DRTYPE_TEXTURE; }
	STDMETHOD_(DWORD, SetLOD)(DWORD lod) { DWORD old = m_lod; m_lod = lod; return old; }
	STDMETHOD_(DWORD, GetLOD)() { return m_lod; }
	STDMETHOD_(DWORD, GetLevelCount)() { return m_levels; }

	// IDirect3DTexture8
	STDMETHOD(GetLevelDesc)(UINT Level, D3DSURFACE_DESC * pDesc);
	STDMETHOD(GetSurfaceLevel)(UINT Level, IDirect3DSurface8 ** ppSurfaceLevel);
	STDMETHOD(LockRect)(UINT Level, D3DLOCKED_RECT * pLockedRect, CONST RECT * pRect, DWORD Flags);
	STDMETHOD(UnlockRect)(UINT Level);
	STDMETHOD(AddDirtyRect)(CONST RECT *) { return D3D_OK; }

	// Cube texture entry points, called through CubeTextureFacade.
	HRESULT Get_Cube_Surface(UINT face, UINT level, IDirect3DSurface8 ** surface);
	HRESULT Lock_Subresource(UINT subresource, D3DLOCKED_RECT * locked, CONST RECT * rect, DWORD flags);
	HRESULT Unlock_Subresource(UINT subresource);

	UINT Level_Width(UINT level) const { UINT w = m_width >> level; return w ? w : 1; }
	UINT Level_Height(UINT level) const { UINT h = m_height >> level; return h ? h : 1; }
	UINT Subresource_Count() const { return m_levels * (m_cube ? 6 : 1); }
	UINT Subresource_Level(UINT subresource) const { return subresource % m_levels; }

	ID3D11ShaderResourceView * Get_SRV() const { return m_srv; }
	ID3D11Texture2D * Get_Texture() const { return m_texture; }
	ID3D11RenderTargetView * Get_RTV(UINT subresource);
	D3DFORMAT Get_Format() const { return m_format; }
	D3DPOOL Get_Pool() const { return m_pool; }
	bool Is_Cube() const { return m_cube; }
	int Get_Swizzle() const { return m_info.swizzle; }

	// CPU copy of a subresource in D3D8 layout. Empty when not locked and not system memory.
	std::vector<BYTE> & Cpu_Data(UINT subresource) { return m_sub[subresource].cpu; }
	void Upload(UINT subresource);
	bool Read_Back(UINT subresource);

	IDirect3DCubeTexture8 * Get_Cube_Interface();

	// Frees CPU copies of subresources that are not locked. Returns true when the texture still holds CPU data.
	bool Trim_Cpu();
	UINT Get_Last_Lock_Frame() const { return m_last_lock_frame; }
	bool Is_Tracked() const { return m_tracked; }
	void Set_Tracked(bool tracked) { m_tracked = tracked; }

private:
	~BaseTexture();

	struct Subresource
	{
		std::vector<BYTE> cpu;
		bool locked;
		bool gpu_valid;		// the GPU texture holds data for this subresource
		ID3D11RenderTargetView * rtv;
		Surface * surface;	// cached surface object, refcount forwarded to the texture
	};

	LONG m_refs;
	Device * m_device;
	DWORD m_priority;
	DWORD m_lod;
	UINT m_width;
	UINT m_height;
	UINT m_levels;
	DWORD m_usage;
	D3DFORMAT m_format;
	D3DPOOL m_pool;
	bool m_cube;
	FormatInfo m_info;
	ID3D11Texture2D * m_texture;
	ID3D11ShaderResourceView * m_srv;
	std::vector<Subresource> m_sub;
	class CubeTextureFacade * m_cube_facade;
	UINT m_last_lock_frame;
	bool m_tracked;

	void Ensure_Cpu(UINT subresource, bool read_existing);
};

class Surface : public IDirect3DSurface8
{
public:
	enum Kind
	{
		KIND_TEXTURE_LEVEL,		// a level of a texture, refcount forwarded to it
		KIND_SYSTEM_MEMORY,		// CreateImageSurface
		KIND_RENDER_TARGET,		// swap chain back buffer
		KIND_DEPTH_STENCIL,		// depth stencil buffer
	};

	Surface(Device * device, Kind kind, UINT width, UINT height, D3DFORMAT format, bool hold_device = true);
	Surface(BaseTexture * texture, UINT subresource);

	// IUnknown
	STDMETHOD(QueryInterface)(REFIID riid, void ** ppvObj);
	STDMETHOD_(ULONG, AddRef)();
	STDMETHOD_(ULONG, Release)();

	// IDirect3DSurface8
	STDMETHOD(GetDevice)(IDirect3DDevice8 ** ppDevice);
	STDMETHOD(SetPrivateData)(REFGUID, CONST void *, DWORD, DWORD) { return D3D_OK; }
	STDMETHOD(GetPrivateData)(REFGUID, void *, DWORD *) { return D3DERR_NOTFOUND; }
	STDMETHOD(FreePrivateData)(REFGUID) { return D3D_OK; }
	STDMETHOD(GetContainer)(REFIID riid, void ** ppContainer);
	STDMETHOD(GetDesc)(D3DSURFACE_DESC * pDesc);
	STDMETHOD(LockRect)(D3DLOCKED_RECT * pLockedRect, CONST RECT * pRect, DWORD Flags);
	STDMETHOD(UnlockRect)();

	Kind Get_Kind() const { return m_kind; }
	UINT Get_Width() const { return m_width; }
	UINT Get_Height() const { return m_height; }
	D3DFORMAT Get_Format() const { return m_format; }
	BaseTexture * Get_Texture() const { return m_texture; }
	UINT Get_Subresource() const { return m_subresource; }
	std::vector<BYTE> & Cpu_Data() { return m_cpu; }

	// Views for render targets and depth buffers.
	ID3D11RenderTargetView * Get_RTV();
	ID3D11DepthStencilView * Get_DSV() const { return m_dsv; }
	ID3D11Texture2D * Get_Resource() const { return m_resource; }
	void Set_Views(ID3D11Texture2D * resource, ID3D11RenderTargetView * rtv, ID3D11DepthStencilView * dsv);
	void Release_Views();
	bool Read_Back_Render_Target();

private:
	friend class BaseTexture;
	~Surface();

	LONG m_refs;
	Device * m_device;
	Kind m_kind;
	UINT m_width;
	UINT m_height;
	D3DFORMAT m_format;
	BaseTexture * m_texture;
	UINT m_subresource;
	bool m_hold_device;
	std::vector<BYTE> m_cpu;
	ID3D11Texture2D * m_resource;
	ID3D11RenderTargetView * m_rtv;
	ID3D11DepthStencilView * m_dsv;
};

class VertexBuffer : public IDirect3DVertexBuffer8
{
public:
	VertexBuffer(Device * device, UINT length, DWORD usage, DWORD fvf, D3DPOOL pool);
	HRESULT Create();

	// IUnknown
	STDMETHOD(QueryInterface)(REFIID riid, void ** ppvObj);
	STDMETHOD_(ULONG, AddRef)();
	STDMETHOD_(ULONG, Release)();

	D3D8ON11_RESOURCE_METHODS
	STDMETHOD_(D3DRESOURCETYPE, GetType)() { return D3DRTYPE_VERTEXBUFFER; }

	STDMETHOD(Lock)(UINT OffsetToLock, UINT SizeToLock, BYTE ** ppbData, DWORD Flags);
	STDMETHOD(Unlock)();
	STDMETHOD(GetDesc)(D3DVERTEXBUFFER_DESC * pDesc);

	ID3D11Buffer * Get_Buffer() const { return m_buffer; }
	const BYTE * Get_Cpu_Data() const { return m_shadow.empty() ? nullptr : &m_shadow[0]; }
	UINT Get_Length() const { return m_length; }

private:
	~VertexBuffer();

	LONG m_refs;
	Device * m_device;
	DWORD m_priority;
	UINT m_length;
	DWORD m_usage;
	DWORD m_fvf;
	D3DPOOL m_pool;
	bool m_dynamic;
	ID3D11Buffer * m_buffer;
	std::vector<BYTE> m_shadow;
	UINT m_lock_offset;
	UINT m_lock_size;
	bool m_mapped;
};

class IndexBuffer : public IDirect3DIndexBuffer8
{
public:
	IndexBuffer(Device * device, UINT length, DWORD usage, D3DFORMAT format, D3DPOOL pool);
	HRESULT Create();

	// IUnknown
	STDMETHOD(QueryInterface)(REFIID riid, void ** ppvObj);
	STDMETHOD_(ULONG, AddRef)();
	STDMETHOD_(ULONG, Release)();

	D3D8ON11_RESOURCE_METHODS
	STDMETHOD_(D3DRESOURCETYPE, GetType)() { return D3DRTYPE_INDEXBUFFER; }

	STDMETHOD(Lock)(UINT OffsetToLock, UINT SizeToLock, BYTE ** ppbData, DWORD Flags);
	STDMETHOD(Unlock)();
	STDMETHOD(GetDesc)(D3DINDEXBUFFER_DESC * pDesc);

	ID3D11Buffer * Get_Buffer() const { return m_buffer; }
	D3DFORMAT Get_Format() const { return m_format; }
	const BYTE * Get_Cpu_Data() const { return m_shadow.empty() ? nullptr : &m_shadow[0]; }
	UINT Get_Length() const { return m_length; }

private:
	~IndexBuffer();

	LONG m_refs;
	Device * m_device;
	DWORD m_priority;
	UINT m_length;
	DWORD m_usage;
	D3DFORMAT m_format;
	D3DPOOL m_pool;
	bool m_dynamic;
	ID3D11Buffer * m_buffer;
	std::vector<BYTE> m_shadow;
	UINT m_lock_offset;
	UINT m_lock_size;
	bool m_mapped;
};

// ---------------------------------------------------------------------------
// Fixed function pipeline
// ---------------------------------------------------------------------------

enum { MAX_STAGES = 8, MAX_LIGHTS = 8 };

struct VSConstants
{
	float world_view[16];
	float world_view_it[16];	// inverse transpose of world_view, for normals
	float projection[16];
	float tex_matrix[MAX_STAGES][16];
	int tex_gen[MAX_STAGES][4];		// x = coordinate index, y = generation mode, z = transform count, w = unused
	float light_diffuse[MAX_LIGHTS][4];
	float light_specular[MAX_LIGHTS][4];
	float light_ambient[MAX_LIGHTS][4];
	float light_position[MAX_LIGHTS][4];	// view space, w = type
	float light_direction[MAX_LIGHTS][4];	// view space, w = range
	float light_atten[MAX_LIGHTS][4];		// att0, att1, att2, falloff
	float light_spot[MAX_LIGHTS][4];		// cos(theta / 2), cos(phi / 2)
	float material_diffuse[4];
	float material_ambient[4];
	float material_specular[4];
	float material_emissive[4];
	float global_ambient[4];
	float viewport[4];				// x, y, 2 / width, -2 / height
	float pixel_offset[4];			// half pixel correction in clip space
	float fog_params[4];			// start, end, density, 1 / (end - start)
	int flags0[4];					// lighting, light count, normalize, local viewer
	int flags1[4];					// diffuse source, ambient source, specular source, emissive source
	int flags2[4];					// specular enable, fog mode (0 none 1 exp 2 exp2 3 linear), range fog, color vertex
};

struct PSConstants
{
	int color_op[MAX_STAGES][4];	// op, arg1, arg2, arg0
	int alpha_op[MAX_STAGES][4];	// op, arg1, arg2, arg0
	int stage_misc[MAX_STAGES][4];	// result arg, swizzle, projected, texture kind (0 none 1 2d 2 cube)
	float texture_factor[4];
	float fog_color[4];
	float alpha_ref[4];				// ref / 255
	int flags[4];					// fog enable, alpha test func, specular enable, stage count
	float bump[MAX_STAGES][4];		// bump env matrix 00, 01, 10, 11
	float bump_l[MAX_STAGES][4];	// bump luminance scale, offset
};

struct VertexLayout
{
	ID3D11InputLayout * layout;
	ID3D11VertexShader * shader;
	UINT stride;
};

// ---------------------------------------------------------------------------
// Device
// ---------------------------------------------------------------------------

class Device : public IDirect3DDevice8
{
public:
	Device(Direct3D * d3d, HWND window, DWORD behavior, const D3DPRESENT_PARAMETERS & params);
	HRESULT Init();

	ID3D11Device * Get_D3D11() const { return m_device; }
	ID3D11DeviceContext * Get_Context() const { return m_context; }
	bool Supports_Format(DXGI_FORMAT format, UINT support) const;
	void On_Texture_Released(BaseTexture * texture);
	void On_Surface_Released(Surface * surface);
	void Track_Cpu_Texture(BaseTexture * texture);
	UINT Get_Frame() const { return m_frame; }

	// IUnknown
	STDMETHOD(QueryInterface)(REFIID riid, void ** ppvObj);
	STDMETHOD_(ULONG, AddRef)();
	STDMETHOD_(ULONG, Release)();

	// IDirect3DDevice8
	STDMETHOD(TestCooperativeLevel)();
	STDMETHOD_(UINT, GetAvailableTextureMem)();
	STDMETHOD(ResourceManagerDiscardBytes)(DWORD Bytes);
	STDMETHOD(GetDirect3D)(IDirect3D8 ** ppD3D8);
	STDMETHOD(GetDeviceCaps)(D3DCAPS8 * pCaps);
	STDMETHOD(GetDisplayMode)(D3DDISPLAYMODE * pMode);
	STDMETHOD(GetCreationParameters)(D3DDEVICE_CREATION_PARAMETERS * pParameters);
	STDMETHOD(SetCursorProperties)(UINT XHotSpot, UINT YHotSpot, IDirect3DSurface8 * pCursorBitmap);
	STDMETHOD_(void, SetCursorPosition)(UINT XScreenSpace, UINT YScreenSpace, DWORD Flags);
	STDMETHOD_(BOOL, ShowCursor)(BOOL bShow);
	STDMETHOD(CreateAdditionalSwapChain)(D3DPRESENT_PARAMETERS * pPresentationParameters, IDirect3DSwapChain8 ** pSwapChain);
	STDMETHOD(Reset)(D3DPRESENT_PARAMETERS * pPresentationParameters);
	STDMETHOD(Present)(CONST RECT * pSourceRect, CONST RECT * pDestRect, HWND hDestWindowOverride, CONST RGNDATA * pDirtyRegion);
	STDMETHOD(GetBackBuffer)(UINT BackBuffer, D3DBACKBUFFER_TYPE Type, IDirect3DSurface8 ** ppBackBuffer);
	STDMETHOD(GetRasterStatus)(D3DRASTER_STATUS * pRasterStatus);
	STDMETHOD_(void, SetGammaRamp)(DWORD Flags, CONST D3DGAMMARAMP * pRamp);
	STDMETHOD_(void, GetGammaRamp)(D3DGAMMARAMP * pRamp);
	STDMETHOD(CreateTexture)(UINT Width, UINT Height, UINT Levels, DWORD Usage, D3DFORMAT Format, D3DPOOL Pool, IDirect3DTexture8 ** ppTexture);
	STDMETHOD(CreateVolumeTexture)(UINT Width, UINT Height, UINT Depth, UINT Levels, DWORD Usage, D3DFORMAT Format, D3DPOOL Pool, IDirect3DVolumeTexture8 ** ppVolumeTexture);
	STDMETHOD(CreateCubeTexture)(UINT EdgeLength, UINT Levels, DWORD Usage, D3DFORMAT Format, D3DPOOL Pool, IDirect3DCubeTexture8 ** ppCubeTexture);
	STDMETHOD(CreateVertexBuffer)(UINT Length, DWORD Usage, DWORD FVF, D3DPOOL Pool, IDirect3DVertexBuffer8 ** ppVertexBuffer);
	STDMETHOD(CreateIndexBuffer)(UINT Length, DWORD Usage, D3DFORMAT Format, D3DPOOL Pool, IDirect3DIndexBuffer8 ** ppIndexBuffer);
	STDMETHOD(CreateRenderTarget)(UINT Width, UINT Height, D3DFORMAT Format, D3DMULTISAMPLE_TYPE MultiSample, BOOL Lockable, IDirect3DSurface8 ** ppSurface);
	STDMETHOD(CreateDepthStencilSurface)(UINT Width, UINT Height, D3DFORMAT Format, D3DMULTISAMPLE_TYPE MultiSample, IDirect3DSurface8 ** ppSurface);
	STDMETHOD(CreateImageSurface)(UINT Width, UINT Height, D3DFORMAT Format, IDirect3DSurface8 ** ppSurface);
	STDMETHOD(CopyRects)(IDirect3DSurface8 * pSourceSurface, CONST RECT * pSourceRectsArray, UINT cRects, IDirect3DSurface8 * pDestinationSurface, CONST POINT * pDestPointsArray);
	STDMETHOD(UpdateTexture)(IDirect3DBaseTexture8 * pSourceTexture, IDirect3DBaseTexture8 * pDestinationTexture);
	STDMETHOD(GetFrontBuffer)(IDirect3DSurface8 * pDestSurface);
	STDMETHOD(SetRenderTarget)(IDirect3DSurface8 * pRenderTarget, IDirect3DSurface8 * pNewZStencil);
	STDMETHOD(GetRenderTarget)(IDirect3DSurface8 ** ppRenderTarget);
	STDMETHOD(GetDepthStencilSurface)(IDirect3DSurface8 ** ppZStencilSurface);
	STDMETHOD(BeginScene)();
	STDMETHOD(EndScene)();
	STDMETHOD(Clear)(DWORD Count, CONST D3DRECT * pRects, DWORD Flags, D3DCOLOR Color, float Z, DWORD Stencil);
	STDMETHOD(SetTransform)(D3DTRANSFORMSTATETYPE State, CONST D3DMATRIX * pMatrix);
	STDMETHOD(GetTransform)(D3DTRANSFORMSTATETYPE State, D3DMATRIX * pMatrix);
	STDMETHOD(MultiplyTransform)(D3DTRANSFORMSTATETYPE, CONST D3DMATRIX *);
	STDMETHOD(SetViewport)(CONST D3DVIEWPORT8 * pViewport);
	STDMETHOD(GetViewport)(D3DVIEWPORT8 * pViewport);
	STDMETHOD(SetMaterial)(CONST D3DMATERIAL8 * pMaterial);
	STDMETHOD(GetMaterial)(D3DMATERIAL8 * pMaterial);
	STDMETHOD(SetLight)(DWORD Index, CONST D3DLIGHT8 *);
	STDMETHOD(GetLight)(DWORD Index, D3DLIGHT8 *);
	STDMETHOD(LightEnable)(DWORD Index, BOOL Enable);
	STDMETHOD(GetLightEnable)(DWORD Index, BOOL * pEnable);
	STDMETHOD(SetClipPlane)(DWORD Index, CONST float * pPlane);
	STDMETHOD(GetClipPlane)(DWORD Index, float * pPlane);
	STDMETHOD(SetRenderState)(D3DRENDERSTATETYPE State, DWORD Value);
	STDMETHOD(GetRenderState)(D3DRENDERSTATETYPE State, DWORD * pValue);
	STDMETHOD(BeginStateBlock)();
	STDMETHOD(EndStateBlock)(DWORD * pToken);
	STDMETHOD(ApplyStateBlock)(DWORD Token);
	STDMETHOD(CaptureStateBlock)(DWORD Token);
	STDMETHOD(DeleteStateBlock)(DWORD Token);
	STDMETHOD(CreateStateBlock)(D3DSTATEBLOCKTYPE Type, DWORD * pToken);
	STDMETHOD(SetClipStatus)(CONST D3DCLIPSTATUS8 * pClipStatus);
	STDMETHOD(GetClipStatus)(D3DCLIPSTATUS8 * pClipStatus);
	STDMETHOD(GetTexture)(DWORD Stage, IDirect3DBaseTexture8 ** ppTexture);
	STDMETHOD(SetTexture)(DWORD Stage, IDirect3DBaseTexture8 * pTexture);
	STDMETHOD(GetTextureStageState)(DWORD Stage, D3DTEXTURESTAGESTATETYPE Type, DWORD * pValue);
	STDMETHOD(SetTextureStageState)(DWORD Stage, D3DTEXTURESTAGESTATETYPE Type, DWORD Value);
	STDMETHOD(ValidateDevice)(DWORD * pNumPasses);
	STDMETHOD(GetInfo)(DWORD DevInfoID, void * pDevInfoStruct, DWORD DevInfoStructSize);
	STDMETHOD(SetPaletteEntries)(UINT PaletteNumber, CONST PALETTEENTRY * pEntries);
	STDMETHOD(GetPaletteEntries)(UINT PaletteNumber, PALETTEENTRY * pEntries);
	STDMETHOD(SetCurrentTexturePalette)(UINT PaletteNumber);
	STDMETHOD(GetCurrentTexturePalette)(UINT * PaletteNumber);
	STDMETHOD(DrawPrimitive)(D3DPRIMITIVETYPE PrimitiveType, UINT StartVertex, UINT PrimitiveCount);
	STDMETHOD(DrawIndexedPrimitive)(D3DPRIMITIVETYPE, UINT minIndex, UINT NumVertices, UINT startIndex, UINT primCount);
	STDMETHOD(DrawPrimitiveUP)(D3DPRIMITIVETYPE PrimitiveType, UINT PrimitiveCount, CONST void * pVertexStreamZeroData, UINT VertexStreamZeroStride);
	STDMETHOD(DrawIndexedPrimitiveUP)(D3DPRIMITIVETYPE PrimitiveType, UINT MinVertexIndex, UINT NumVertexIndices, UINT PrimitiveCount, CONST void * pIndexData, D3DFORMAT IndexDataFormat, CONST void * pVertexStreamZeroData, UINT VertexStreamZeroStride);
	STDMETHOD(ProcessVertices)(UINT SrcStartIndex, UINT DestIndex, UINT VertexCount, IDirect3DVertexBuffer8 * pDestBuffer, DWORD Flags);
	STDMETHOD(CreateVertexShader)(CONST DWORD * pDeclaration, CONST DWORD * pFunction, DWORD * pHandle, DWORD Usage);
	STDMETHOD(SetVertexShader)(DWORD Handle);
	STDMETHOD(GetVertexShader)(DWORD * pHandle);
	STDMETHOD(DeleteVertexShader)(DWORD Handle);
	STDMETHOD(SetVertexShaderConstant)(DWORD Register, CONST void * pConstantData, DWORD ConstantCount);
	STDMETHOD(GetVertexShaderConstant)(DWORD Register, void * pConstantData, DWORD ConstantCount);
	STDMETHOD(GetVertexShaderDeclaration)(DWORD Handle, void * pData, DWORD * pSizeOfData);
	STDMETHOD(GetVertexShaderFunction)(DWORD Handle, void * pData, DWORD * pSizeOfData);
	STDMETHOD(SetStreamSource)(UINT StreamNumber, IDirect3DVertexBuffer8 * pStreamData, UINT Stride);
	STDMETHOD(GetStreamSource)(UINT StreamNumber, IDirect3DVertexBuffer8 ** ppStreamData, UINT * pStride);
	STDMETHOD(SetIndices)(IDirect3DIndexBuffer8 * pIndexData, UINT BaseVertexIndex);
	STDMETHOD(GetIndices)(IDirect3DIndexBuffer8 ** ppIndexData, UINT * pBaseVertexIndex);
	STDMETHOD(CreatePixelShader)(CONST DWORD * pFunction, DWORD * pHandle);
	STDMETHOD(SetPixelShader)(DWORD Handle);
	STDMETHOD(GetPixelShader)(DWORD * pHandle);
	STDMETHOD(DeletePixelShader)(DWORD Handle);
	STDMETHOD(SetPixelShaderConstant)(DWORD Register, CONST void * pConstantData, DWORD ConstantCount);
	STDMETHOD(GetPixelShaderConstant)(DWORD Register, void * pConstantData, DWORD ConstantCount);
	STDMETHOD(GetPixelShaderFunction)(DWORD Handle, void * pData, DWORD * pSizeOfData);
	STDMETHOD(DrawRectPatch)(UINT Handle, CONST float * pNumSegs, CONST D3DRECTPATCH_INFO * pRectPatchInfo);
	STDMETHOD(DrawTriPatch)(UINT Handle, CONST float * pNumSegs, CONST D3DTRIPATCH_INFO * pTriPatchInfo);
	STDMETHOD(DeletePatch)(UINT Handle);

private:
	~Device();

	HRESULT Create_Swap_Chain();
	HRESULT Create_Back_Buffer_Views();
	void Release_Back_Buffer_Views();
	void Apply_Window_Mode();
	HRESULT Create_Shaders();

	// Draw helpers
	bool Prepare_Draw(DWORD fvf);
	const VertexLayout * Get_Vertex_Layout(DWORD fvf);
	void Apply_Blend_State();
	void Apply_Depth_State();
	void Apply_Raster_State();
	void Apply_Samplers();
	void Update_Constants();
	void Bind_Targets();
	ID3D11DepthStencilView * Current_DSV();
	UINT Upload_Dynamic_Vertices(const void * data, UINT bytes);
	UINT Upload_Dynamic_Indices(const void * data, UINT bytes);
	void Draw_Converted(D3DPRIMITIVETYPE type, UINT prim_count, UINT base_vertex, UINT start_index, bool indexed, const BYTE * cpu_indices, bool index32);
	static UINT Vertex_Count(D3DPRIMITIVETYPE type, UINT prim_count);
	static D3D11_PRIMITIVE_TOPOLOGY Topology(D3DPRIMITIVETYPE type);

	LONG m_refs;
	Direct3D * m_d3d;
	HWND m_window;
	DWORD m_behavior;
	D3DPRESENT_PARAMETERS m_params;

	ID3D11Device * m_device;
	ID3D11DeviceContext * m_context;
	ID3D11DeviceContext1 * m_context1;
	IDXGISwapChain1 * m_swap_chain;
	bool m_allow_tearing;
	D3D_FEATURE_LEVEL m_feature_level;

	Surface * m_back_buffer;
	Surface * m_auto_depth;
	// Multisampling: the back buffer and auto depth are multisampled and resolved into the swap chain
	// buffer at Present. Render textures pair with a single sample depth buffer made on demand.
	UINT m_samples;
	ID3D11Texture2D * m_swap_buffer;
	ID3D11Texture2D * m_fallback_depth;
	ID3D11DepthStencilView * m_fallback_dsv;
	UINT m_fallback_width;
	UINT m_fallback_height;
	Surface * m_render_target;
	Surface * m_depth_stencil;

	// Fixed function shaders
	ID3D11PixelShader * m_ff_pixel_shader;
	std::string m_vs_source;
	std::unordered_map<DWORD, VertexLayout> m_layouts;
	ID3D11Buffer * m_vs_constants;
	ID3D11Buffer * m_ps_constants;
	VSConstants m_vsc;
	PSConstants m_psc;

	// Dynamic upload rings
	ID3D11Buffer * m_dynamic_vb;
	UINT m_dynamic_vb_size;
	UINT m_dynamic_vb_pos;
	ID3D11Buffer * m_dynamic_ib;
	UINT m_dynamic_ib_size;
	UINT m_dynamic_ib_pos;

	// State caches
	std::unordered_map<unsigned long long, ID3D11BlendState *> m_blend_states;
	std::unordered_map<unsigned long long, ID3D11DepthStencilState *> m_depth_states;
	std::unordered_map<unsigned long long, ID3D11RasterizerState *> m_raster_states;
	std::unordered_map<unsigned long long, ID3D11SamplerState *> m_sampler_states;

	// D3D8 state
	DWORD m_render_states[256];
	DWORD m_stage_states[MAX_STAGES][32];
	BaseTexture * m_textures[MAX_STAGES];
	D3DMATRIX m_world;
	D3DMATRIX m_view;
	D3DMATRIX m_projection;
	D3DMATRIX m_tex_transform[MAX_STAGES];
	D3DMATERIAL8 m_material;
	std::vector<D3DLIGHT8> m_lights;
	std::vector<BOOL> m_light_enabled;
	D3DVIEWPORT8 m_viewport;
	VertexBuffer * m_stream;
	UINT m_stream_stride;
	IndexBuffer * m_indices;
	UINT m_base_vertex;
	DWORD m_vertex_shader;
	DWORD m_pixel_shader;
	D3DGAMMARAMP m_gamma;
	// Brightness pass at Present, used while the gamma ramp is not the identity.
	bool Apply_Gamma();
	void Release_Gamma_Targets();
	bool m_gamma_active;
	bool m_gamma_dirty;
	bool m_gamma_failed;
	ID3D11VertexShader * m_gamma_vs;
	ID3D11PixelShader * m_gamma_ps;
	ID3D11Texture2D * m_gamma_ramp;
	ID3D11ShaderResourceView * m_gamma_ramp_srv;
	ID3D11Texture2D * m_gamma_scene;
	ID3D11ShaderResourceView * m_gamma_scene_srv;
	ID3D11RenderTargetView * m_swap_rtv;
	bool m_in_scene;

	// Translated programmable shaders
	struct VertexShaderEntry
	{
		ID3D11VertexShader * shader;
		ID3D11InputLayout * layout;
		std::vector<TranslatedVertexShader::Constant> constants;
	};
	std::unordered_map<DWORD, VertexShaderEntry> m_vertex_shaders;
	std::unordered_map<DWORD, ID3D11PixelShader *> m_pixel_shaders;
	float m_vs_shader_constants[96][4];
	float m_ps_shader_constants[8][4];
	bool m_vs_shader_constants_dirty;
	bool m_ps_shader_constants_dirty;
	ID3D11Buffer * m_vs_shader_cb;
	ID3D11Buffer * m_ps_shader_cb;
	DWORD m_next_shader_handle;
	HCURSOR m_cursor;
	UINT m_frame;
	std::vector<BaseTexture *> m_cpu_textures;
};

} // namespace d3d8on11
