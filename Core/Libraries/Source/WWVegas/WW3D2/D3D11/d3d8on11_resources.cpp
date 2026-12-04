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

// Remaster @feature Modern renderer. D3D8 textures, surfaces and buffers on D3D11 resources.

#include "d3d8on11_internal.h"

namespace d3d8on11
{

// Private interface id that returns the BaseTexture behind a texture or cube texture.
// {6A0F3B2E-6E1D-4F55-9C3A-2B1C77D3E811}
static const GUID IID_D3D8On11_BaseTexture = { 0x6a0f3b2e, 0x6e1d, 0x4f55, { 0x9c, 0x3a, 0x2b, 0x1c, 0x77, 0xd3, 0xe8, 0x11 } };

BaseTexture * Get_Base_Texture(IDirect3DBaseTexture8 * texture)
{
	if (!texture)
		return nullptr;
	BaseTexture * base = nullptr;
	if (SUCCEEDED(texture->QueryInterface(IID_D3D8On11_BaseTexture, (void **)&base)))
		return base;	// not AddRef'd
	return nullptr;
}

// ---------------------------------------------------------------------------
// 16 bit and luminance conversions, for GPUs without the matching DXGI format
// ---------------------------------------------------------------------------

static inline BYTE Expand(unsigned value, unsigned bits)
{
	return (BYTE)((value * 255 + ((1u << bits) - 1) / 2) / ((1u << bits) - 1));
}

static void Convert_Row(D3DFORMAT format, const BYTE * s, BYTE * d, UINT width)
{
	for (UINT x = 0; x < width; ++x)
	{
		BYTE * p = d + x * 4;
		switch (format)
		{
		case D3DFMT_R8G8B8:
			p[0] = s[x * 3 + 0]; p[1] = s[x * 3 + 1]; p[2] = s[x * 3 + 2]; p[3] = 255;
			break;
		case D3DFMT_X8R8G8B8:
			p[0] = s[x * 4 + 0]; p[1] = s[x * 4 + 1]; p[2] = s[x * 4 + 2]; p[3] = 255;
			break;
		case D3DFMT_R5G6B5:
		{
			unsigned v = ((const WORD *)s)[x];
			p[0] = Expand(v & 31, 5); p[1] = Expand((v >> 5) & 63, 6); p[2] = Expand((v >> 11) & 31, 5); p[3] = 255;
			break;
		}
		case D3DFMT_A1R5G5B5:
		case D3DFMT_X1R5G5B5:
		{
			unsigned v = ((const WORD *)s)[x];
			p[0] = Expand(v & 31, 5); p[1] = Expand((v >> 5) & 31, 5); p[2] = Expand((v >> 10) & 31, 5);
			p[3] = (format == D3DFMT_X1R5G5B5 || (v & 0x8000)) ? 255 : 0;
			break;
		}
		case D3DFMT_A4R4G4B4:
		case D3DFMT_X4R4G4B4:
		{
			unsigned v = ((const WORD *)s)[x];
			p[0] = Expand(v & 15, 4); p[1] = Expand((v >> 4) & 15, 4); p[2] = Expand((v >> 8) & 15, 4);
			p[3] = format == D3DFMT_X4R4G4B4 ? 255 : Expand((v >> 12) & 15, 4);
			break;
		}
		case D3DFMT_L8:
			p[0] = p[1] = p[2] = s[x]; p[3] = 255;
			break;
		case D3DFMT_A8L8:
			p[0] = p[1] = p[2] = s[x * 2]; p[3] = s[x * 2 + 1];
			break;
		case D3DFMT_A8:
			p[0] = p[1] = p[2] = 0; p[3] = s[x];
			break;
		default:
			memcpy(p, s + x * 4, 4);
			break;
		}
	}
}

// ---------------------------------------------------------------------------
// Cube texture facade: IDirect3DCubeTexture8 over a BaseTexture with six faces
// ---------------------------------------------------------------------------

class CubeTextureFacade : public IDirect3DCubeTexture8
{
public:
	CubeTextureFacade(BaseTexture * texture) : m_texture(texture) {}

	STDMETHOD(QueryInterface)(REFIID riid, void ** ppvObj)
	{
		if (riid == IID_D3D8On11_BaseTexture)
		{
			*ppvObj = m_texture;
			return S_OK;
		}
		if (riid == IID_IUnknown || riid == IID_IDirect3DResource8 || riid == IID_IDirect3DBaseTexture8 || riid == IID_IDirect3DCubeTexture8)
		{
			AddRef();
			*ppvObj = this;
			return S_OK;
		}
		*ppvObj = nullptr;
		return E_NOINTERFACE;
	}
	STDMETHOD_(ULONG, AddRef)() { return m_texture->AddRef(); }
	STDMETHOD_(ULONG, Release)() { return m_texture->Release(); }
	STDMETHOD(GetDevice)(IDirect3DDevice8 ** ppDevice) { return m_texture->GetDevice(ppDevice); }
	STDMETHOD(SetPrivateData)(REFGUID, CONST void *, DWORD, DWORD) { return D3D_OK; }
	STDMETHOD(GetPrivateData)(REFGUID, void *, DWORD *) { return D3DERR_NOTFOUND; }
	STDMETHOD(FreePrivateData)(REFGUID) { return D3D_OK; }
	STDMETHOD_(DWORD, SetPriority)(DWORD p) { return m_texture->SetPriority(p); }
	STDMETHOD_(DWORD, GetPriority)() { return m_texture->GetPriority(); }
	STDMETHOD_(void, PreLoad)() {}
	STDMETHOD_(D3DRESOURCETYPE, GetType)() { return D3DRTYPE_CUBETEXTURE; }
	STDMETHOD_(DWORD, SetLOD)(DWORD lod) { return m_texture->SetLOD(lod); }
	STDMETHOD_(DWORD, GetLOD)() { return m_texture->GetLOD(); }
	STDMETHOD_(DWORD, GetLevelCount)() { return m_texture->GetLevelCount(); }
	STDMETHOD(GetLevelDesc)(UINT Level, D3DSURFACE_DESC * pDesc) { return m_texture->GetLevelDesc(Level, pDesc); }
	STDMETHOD(GetCubeMapSurface)(D3DCUBEMAP_FACES FaceType, UINT Level, IDirect3DSurface8 ** ppCubeMapSurface)
	{
		return m_texture->Get_Cube_Surface((UINT)FaceType, Level, ppCubeMapSurface);
	}
	STDMETHOD(LockRect)(D3DCUBEMAP_FACES FaceType, UINT Level, D3DLOCKED_RECT * pLockedRect, CONST RECT * pRect, DWORD Flags)
	{
		return m_texture->Lock_Subresource((UINT)FaceType * m_texture->GetLevelCount() + Level, pLockedRect, pRect, Flags);
	}
	STDMETHOD(UnlockRect)(D3DCUBEMAP_FACES FaceType, UINT Level)
	{
		return m_texture->Unlock_Subresource((UINT)FaceType * m_texture->GetLevelCount() + Level);
	}
	STDMETHOD(AddDirtyRect)(D3DCUBEMAP_FACES, CONST RECT *) { return D3D_OK; }

private:
	BaseTexture * m_texture;
};

// ---------------------------------------------------------------------------
// BaseTexture
// ---------------------------------------------------------------------------

BaseTexture::BaseTexture(Device * device, UINT width, UINT height, UINT levels, DWORD usage, D3DFORMAT format, D3DPOOL pool, bool cube)
	: m_refs(1)
	, m_device(device)
	, m_priority(0)
	, m_lod(0)
	, m_width(width ? width : 1)
	, m_height(height ? height : 1)
	, m_levels(levels)
	, m_usage(usage)
	, m_format(format)
	, m_pool(pool)
	, m_cube(cube)
	, m_texture(nullptr)
	, m_srv(nullptr)
	, m_cube_facade(nullptr)
	, m_last_lock_frame(0)
	, m_tracked(false)
{
	if (m_levels == 0)
	{
		UINT size = m_width > m_height ? m_width : m_height;
		m_levels = 1;
		while (size > 1)
		{
			size >>= 1;
			++m_levels;
		}
	}
	m_device->AddRef();
}

BaseTexture::~BaseTexture()
{
	m_device->On_Texture_Released(this);
	for (size_t i = 0; i < m_sub.size(); ++i)
	{
		Safe_Release(m_sub[i].rtv);
		delete m_sub[i].surface;
	}
	delete m_cube_facade;
	Safe_Release(m_srv);
	Safe_Release(m_texture);
	m_device->Release();
}

HRESULT BaseTexture::Create()
{
	if (!Get_Format_Info(m_format, m_info))
	{
		Log("CreateTexture: unsupported format %d", (int)m_format);
		return D3DERR_INVALIDCALL;
	}

	// Fall back to a CPU conversion when the GPU lacks a 16 bit or luminance format.
	if (!m_info.convert_to_bgra8 && !m_info.block_bytes && m_info.gpu_format != DXGI_FORMAT_B8G8R8A8_UNORM
		&& !m_device->Supports_Format(m_info.gpu_format, D3D11_FORMAT_SUPPORT_TEXTURE2D | D3D11_FORMAT_SUPPORT_SHADER_SAMPLE))
	{
		m_info.gpu_format = DXGI_FORMAT_B8G8R8A8_UNORM;
		m_info.convert_to_bgra8 = true;
		m_info.swizzle = SWIZZLE_RGBA;
	}
	if (m_info.convert_to_bgra8)
		m_info.swizzle = SWIZZLE_RGBA;

	UINT count = m_levels * (m_cube ? 6 : 1);
	m_sub.resize(count);
	for (UINT i = 0; i < count; ++i)
	{
		m_sub[i].locked = false;
		m_sub[i].gpu_valid = false;
		m_sub[i].rtv = nullptr;
		m_sub[i].surface = nullptr;
	}

	if (m_pool == D3DPOOL_SYSTEMMEM || m_pool == D3DPOOL_SCRATCH)
	{
		for (UINT i = 0; i < count; ++i)
			Ensure_Cpu(i, false);
		return D3D_OK;
	}

	D3D11_TEXTURE2D_DESC desc;
	memset(&desc, 0, sizeof(desc));
	desc.Width = m_width;
	desc.Height = m_height;
	desc.MipLevels = m_levels;
	desc.ArraySize = m_cube ? 6 : 1;
	desc.Format = m_info.gpu_format;
	desc.SampleDesc.Count = 1;
	desc.Usage = D3D11_USAGE_DEFAULT;
	desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
	if (m_usage & D3DUSAGE_RENDERTARGET)
		desc.BindFlags |= D3D11_BIND_RENDER_TARGET;
	desc.MiscFlags = m_cube ? D3D11_RESOURCE_MISC_TEXTURECUBE : 0;

	HRESULT hr = m_device->Get_D3D11()->CreateTexture2D(&desc, nullptr, &m_texture);
	if (FAILED(hr))
	{
		Log("CreateTexture2D %ux%u levels %u format %d failed 0x%08x", m_width, m_height, m_levels, (int)m_format, (unsigned)hr);
		return D3DERR_OUTOFVIDEOMEMORY;
	}
	hr = m_device->Get_D3D11()->CreateShaderResourceView(m_texture, nullptr, &m_srv);
	if (FAILED(hr))
		return D3DERR_OUTOFVIDEOMEMORY;

	// Converted formats keep their D3D8 copy, because they cannot be read back from the GPU.
	if (m_info.convert_to_bgra8)
	{
		for (UINT i = 0; i < count; ++i)
			Ensure_Cpu(i, false);
	}
	return D3D_OK;
}

void BaseTexture::Ensure_Cpu(UINT subresource, bool read_existing)
{
	Subresource & sub = m_sub[subresource];
	if (!sub.cpu.empty())
		return;
	UINT level = Subresource_Level(subresource);
	UINT size = Get_Row_Pitch(m_format, Level_Width(level)) * Get_Row_Count(m_format, Level_Height(level));
	sub.cpu.resize(size);
	if (read_existing && sub.gpu_valid && m_texture)
		Read_Back(subresource);
}

bool BaseTexture::Read_Back(UINT subresource)
{
	UINT level = Subresource_Level(subresource);
	D3D11_TEXTURE2D_DESC desc;
	memset(&desc, 0, sizeof(desc));
	desc.Width = Level_Width(level);
	desc.Height = Level_Height(level);
	desc.MipLevels = 1;
	desc.ArraySize = 1;
	desc.Format = m_info.gpu_format;
	desc.SampleDesc.Count = 1;
	desc.Usage = D3D11_USAGE_STAGING;
	desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;

	ID3D11Texture2D * staging = nullptr;
	if (FAILED(m_device->Get_D3D11()->CreateTexture2D(&desc, nullptr, &staging)))
		return false;
	ID3D11DeviceContext * context = m_device->Get_Context();
	context->CopySubresourceRegion(staging, 0, 0, 0, 0, m_texture, subresource, nullptr);
	D3D11_MAPPED_SUBRESOURCE mapped;
	if (SUCCEEDED(context->Map(staging, 0, D3D11_MAP_READ, 0, &mapped)))
	{
		UINT pitch = Get_Row_Pitch(m_format, desc.Width);
		UINT rows = Get_Row_Count(m_format, desc.Height);
		std::vector<BYTE> & cpu = m_sub[subresource].cpu;
		for (UINT y = 0; y < rows; ++y)
			memcpy(&cpu[y * pitch], (const BYTE *)mapped.pData + y * mapped.RowPitch, pitch);
		context->Unmap(staging, 0);
	}
	staging->Release();
	return true;
}

void BaseTexture::Upload(UINT subresource)
{
	if (!m_texture)
		return;
	Subresource & sub = m_sub[subresource];
	if (sub.cpu.empty())
		return;
	UINT level = Subresource_Level(subresource);
	UINT width = Level_Width(level);
	UINT height = Level_Height(level);
	UINT pitch = Get_Row_Pitch(m_format, width);
	ID3D11DeviceContext * context = m_device->Get_Context();

	if (m_info.convert_to_bgra8)
	{
		std::vector<BYTE> converted(width * height * 4);
		for (UINT y = 0; y < height; ++y)
			Convert_Row(m_format, &sub.cpu[y * pitch], &converted[y * width * 4], width);
		context->UpdateSubresource(m_texture, subresource, nullptr, &converted[0], width * 4, 0);
	}
	else
	{
		context->UpdateSubresource(m_texture, subresource, nullptr, &sub.cpu[0], pitch, 0);
	}
	sub.gpu_valid = true;
}

STDMETHODIMP BaseTexture::QueryInterface(REFIID riid, void ** ppvObj)
{
	if (riid == IID_D3D8On11_BaseTexture)
	{
		*ppvObj = this;
		return S_OK;
	}
	if (m_cube && (riid == IID_IDirect3DCubeTexture8))
	{
		*ppvObj = Get_Cube_Interface();
		AddRef();
		return S_OK;
	}
	if (riid == IID_IUnknown || riid == IID_IDirect3DResource8 || riid == IID_IDirect3DBaseTexture8 || (!m_cube && riid == IID_IDirect3DTexture8))
	{
		AddRef();
		*ppvObj = this;
		return S_OK;
	}
	*ppvObj = nullptr;
	return E_NOINTERFACE;
}

STDMETHODIMP_(ULONG) BaseTexture::AddRef()
{
	return InterlockedIncrement(&m_refs);
}

STDMETHODIMP_(ULONG) BaseTexture::Release()
{
	ULONG refs = InterlockedDecrement(&m_refs);
	if (refs == 0)
		delete this;
	return refs;
}

STDMETHODIMP BaseTexture::GetDevice(IDirect3DDevice8 ** ppDevice)
{
	m_device->AddRef();
	*ppDevice = m_device;
	return D3D_OK;
}

IDirect3DCubeTexture8 * BaseTexture::Get_Cube_Interface()
{
	if (!m_cube_facade)
		m_cube_facade = new CubeTextureFacade(this);
	return m_cube_facade;
}

STDMETHODIMP BaseTexture::GetLevelDesc(UINT Level, D3DSURFACE_DESC * pDesc)
{
	if (Level >= m_levels || !pDesc)
		return D3DERR_INVALIDCALL;
	pDesc->Format = m_format;
	pDesc->Type = D3DRTYPE_SURFACE;
	pDesc->Usage = m_usage;
	pDesc->Pool = m_pool;
	pDesc->Size = Get_Row_Pitch(m_format, Level_Width(Level)) * Get_Row_Count(m_format, Level_Height(Level));
	pDesc->MultiSampleType = D3DMULTISAMPLE_NONE;
	pDesc->Width = Level_Width(Level);
	pDesc->Height = Level_Height(Level);
	return D3D_OK;
}

STDMETHODIMP BaseTexture::GetSurfaceLevel(UINT Level, IDirect3DSurface8 ** ppSurfaceLevel)
{
	if (Level >= m_levels || !ppSurfaceLevel)
		return D3DERR_INVALIDCALL;
	return Get_Cube_Surface(0, Level, ppSurfaceLevel);
}

HRESULT BaseTexture::Get_Cube_Surface(UINT face, UINT level, IDirect3DSurface8 ** surface)
{
	UINT subresource = face * m_levels + level;
	if (subresource >= m_sub.size() || !surface)
		return D3DERR_INVALIDCALL;
	if (!m_sub[subresource].surface)
		m_sub[subresource].surface = new Surface(this, subresource);
	*surface = m_sub[subresource].surface;
	AddRef();
	return D3D_OK;
}

ID3D11RenderTargetView * BaseTexture::Get_RTV(UINT subresource)
{
	if (!m_texture || !(m_usage & D3DUSAGE_RENDERTARGET) || subresource >= m_sub.size())
		return nullptr;
	Subresource & sub = m_sub[subresource];
	if (!sub.rtv)
	{
		D3D11_RENDER_TARGET_VIEW_DESC desc;
		memset(&desc, 0, sizeof(desc));
		desc.Format = m_info.gpu_format;
		if (m_cube)
		{
			desc.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2DARRAY;
			desc.Texture2DArray.MipSlice = Subresource_Level(subresource);
			desc.Texture2DArray.FirstArraySlice = subresource / m_levels;
			desc.Texture2DArray.ArraySize = 1;
		}
		else
		{
			desc.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2D;
			desc.Texture2D.MipSlice = subresource;
		}
		m_device->Get_D3D11()->CreateRenderTargetView(m_texture, &desc, &sub.rtv);
		sub.gpu_valid = true;
	}
	return sub.rtv;
}

STDMETHODIMP BaseTexture::LockRect(UINT Level, D3DLOCKED_RECT * pLockedRect, CONST RECT * pRect, DWORD Flags)
{
	if (Level >= m_levels)
		return D3DERR_INVALIDCALL;
	return Lock_Subresource(Level, pLockedRect, pRect, Flags);
}

STDMETHODIMP BaseTexture::UnlockRect(UINT Level)
{
	if (Level >= m_levels)
		return D3DERR_INVALIDCALL;
	return Unlock_Subresource(Level);
}

HRESULT BaseTexture::Lock_Subresource(UINT subresource, D3DLOCKED_RECT * locked, CONST RECT * rect, DWORD flags)
{
	if (subresource >= m_sub.size() || !locked)
		return D3DERR_INVALIDCALL;
	Subresource & sub = m_sub[subresource];
	Ensure_Cpu(subresource, (flags & D3DLOCK_DISCARD) == 0);

	UINT level = Subresource_Level(subresource);
	UINT pitch = Get_Row_Pitch(m_format, Level_Width(level));
	BYTE * bits = &sub.cpu[0];
	if (rect)
	{
		if (m_info.block_bytes)
			bits += (rect->top / 4) * pitch + (rect->left / 4) * m_info.block_bytes;
		else
			bits += rect->top * pitch + rect->left * m_info.bytes_per_pixel;
	}
	locked->pBits = bits;
	locked->Pitch = (INT)pitch;
	sub.locked = !(flags & D3DLOCK_READONLY);
	m_last_lock_frame = m_device->Get_Frame();
	if (!m_tracked && m_texture && !m_info.convert_to_bgra8)
		m_device->Track_Cpu_Texture(this);
	return D3D_OK;
}

HRESULT BaseTexture::Unlock_Subresource(UINT subresource)
{
	if (subresource >= m_sub.size())
		return D3DERR_INVALIDCALL;
	Subresource & sub = m_sub[subresource];
	if (sub.locked)
	{
		Upload(subresource);
		sub.locked = false;
	}
	// Keep the CPU copy: D3DX filters mip chains by locking each level several times, and
	// textures updated every frame would otherwise read back from the GPU on each lock.
	// Large static textures free it when the game stops touching them (see Device::Present).
	return D3D_OK;
}

// ---------------------------------------------------------------------------
// Surface
// ---------------------------------------------------------------------------

Surface::Surface(Device * device, Kind kind, UINT width, UINT height, D3DFORMAT format, bool hold_device)
	: m_refs(1)
	, m_device(device)
	, m_kind(kind)
	, m_width(width)
	, m_height(height)
	, m_format(format)
	, m_texture(nullptr)
	, m_subresource(0)
	, m_hold_device(hold_device)
	, m_resource(nullptr)
	, m_rtv(nullptr)
	, m_dsv(nullptr)
{
	if (kind == KIND_SYSTEM_MEMORY)
		m_cpu.resize(Get_Row_Pitch(format, width) * Get_Row_Count(format, height));
	if (m_hold_device)
		m_device->AddRef();
}

Surface::Surface(BaseTexture * texture, UINT subresource)
	: m_refs(0)
	, m_device(nullptr)
	, m_kind(KIND_TEXTURE_LEVEL)
	, m_width(texture->Level_Width(texture->Subresource_Level(subresource)))
	, m_height(texture->Level_Height(texture->Subresource_Level(subresource)))
	, m_format(texture->Get_Format())
	, m_texture(texture)
	, m_subresource(subresource)
	, m_hold_device(false)
	, m_resource(nullptr)
	, m_rtv(nullptr)
	, m_dsv(nullptr)
{
}

Surface::~Surface()
{
	if (m_kind != KIND_TEXTURE_LEVEL)
	{
		m_device->On_Surface_Released(this);
		Release_Views();
		if (m_hold_device)
			m_device->Release();
	}
}

void Surface::Set_Views(ID3D11Texture2D * resource, ID3D11RenderTargetView * rtv, ID3D11DepthStencilView * dsv)
{
	Release_Views();
	m_resource = resource;
	m_rtv = rtv;
	m_dsv = dsv;
}

void Surface::Release_Views()
{
	Safe_Release(m_rtv);
	Safe_Release(m_dsv);
	Safe_Release(m_resource);
}

ID3D11RenderTargetView * Surface::Get_RTV()
{
	if (m_kind == KIND_TEXTURE_LEVEL)
		return m_texture->Get_RTV(m_subresource);
	return m_rtv;
}

STDMETHODIMP Surface::QueryInterface(REFIID riid, void ** ppvObj)
{
	if (riid == IID_IUnknown || riid == IID_IDirect3DSurface8)
	{
		AddRef();
		*ppvObj = this;
		return S_OK;
	}
	*ppvObj = nullptr;
	return E_NOINTERFACE;
}

STDMETHODIMP_(ULONG) Surface::AddRef()
{
	if (m_kind == KIND_TEXTURE_LEVEL)
		return m_texture->AddRef();
	return InterlockedIncrement(&m_refs);
}

STDMETHODIMP_(ULONG) Surface::Release()
{
	if (m_kind == KIND_TEXTURE_LEVEL)
		return m_texture->Release();
	ULONG refs = InterlockedDecrement(&m_refs);
	if (refs == 0)
		delete this;
	return refs;
}

STDMETHODIMP Surface::GetDevice(IDirect3DDevice8 ** ppDevice)
{
	if (m_kind == KIND_TEXTURE_LEVEL)
		return m_texture->GetDevice(ppDevice);
	m_device->AddRef();
	*ppDevice = m_device;
	return D3D_OK;
}

STDMETHODIMP Surface::GetContainer(REFIID riid, void ** ppContainer)
{
	if (m_kind == KIND_TEXTURE_LEVEL)
		return m_texture->QueryInterface(riid, ppContainer);
	if (riid == IID_IDirect3DDevice8)
		return GetDevice((IDirect3DDevice8 **)ppContainer);
	return E_NOINTERFACE;
}

STDMETHODIMP Surface::GetDesc(D3DSURFACE_DESC * pDesc)
{
	if (!pDesc)
		return D3DERR_INVALIDCALL;
	if (m_kind == KIND_TEXTURE_LEVEL)
		return m_texture->GetLevelDesc(m_texture->Subresource_Level(m_subresource), pDesc);
	pDesc->Format = m_format;
	pDesc->Type = D3DRTYPE_SURFACE;
	pDesc->Usage = m_kind == KIND_RENDER_TARGET ? D3DUSAGE_RENDERTARGET : (m_kind == KIND_DEPTH_STENCIL ? D3DUSAGE_DEPTHSTENCIL : 0);
	pDesc->Pool = m_kind == KIND_SYSTEM_MEMORY ? D3DPOOL_SYSTEMMEM : D3DPOOL_DEFAULT;
	pDesc->Size = Get_Row_Pitch(m_format, m_width) * Get_Row_Count(m_format, m_height);
	pDesc->MultiSampleType = D3DMULTISAMPLE_NONE;
	pDesc->Width = m_width;
	pDesc->Height = m_height;
	return D3D_OK;
}

bool Surface::Read_Back_Render_Target()
{
	if (!m_resource)
		return false;
	D3D11_TEXTURE2D_DESC desc;
	m_resource->GetDesc(&desc);
	ID3D11DeviceContext * context = m_device->Get_Context();
	// A multisampled back buffer is resolved before it is read.
	ID3D11Texture2D * source = m_resource;
	ID3D11Texture2D * resolved = nullptr;
	if (desc.SampleDesc.Count > 1)
	{
		D3D11_TEXTURE2D_DESC resolve_desc = desc;
		resolve_desc.SampleDesc.Count = 1;
		resolve_desc.SampleDesc.Quality = 0;
		if (FAILED(m_device->Get_D3D11()->CreateTexture2D(&resolve_desc, nullptr, &resolved)))
			return false;
		context->ResolveSubresource(resolved, 0, m_resource, 0, desc.Format);
		source = resolved;
		desc.SampleDesc.Count = 1;
		desc.SampleDesc.Quality = 0;
	}
	desc.BindFlags = 0;
	desc.MiscFlags = 0;
	desc.Usage = D3D11_USAGE_STAGING;
	desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
	ID3D11Texture2D * staging = nullptr;
	if (FAILED(m_device->Get_D3D11()->CreateTexture2D(&desc, nullptr, &staging)))
	{
		if (resolved)
			resolved->Release();
		return false;
	}
	context->CopyResource(staging, source);
	if (resolved)
		resolved->Release();
	D3D11_MAPPED_SUBRESOURCE mapped;
	bool ok = false;
	if (SUCCEEDED(context->Map(staging, 0, D3D11_MAP_READ, 0, &mapped)))
	{
		m_cpu.resize(m_width * m_height * 4);
		for (UINT y = 0; y < m_height; ++y)
			memcpy(&m_cpu[y * m_width * 4], (const BYTE *)mapped.pData + y * mapped.RowPitch, m_width * 4);
		context->Unmap(staging, 0);
		ok = true;
	}
	staging->Release();
	return ok;
}

STDMETHODIMP Surface::LockRect(D3DLOCKED_RECT * pLockedRect, CONST RECT * pRect, DWORD Flags)
{
	if (!pLockedRect)
		return D3DERR_INVALIDCALL;
	switch (m_kind)
	{
	case KIND_TEXTURE_LEVEL:
		return m_texture->Lock_Subresource(m_subresource, pLockedRect, pRect, Flags);
	case KIND_RENDER_TARGET:
		if (!Read_Back_Render_Target())
			return D3DERR_INVALIDCALL;
		break;
	case KIND_SYSTEM_MEMORY:
		break;
	default:
		return D3DERR_INVALIDCALL;
	}

	UINT pitch = Get_Row_Pitch(m_format, m_width);
	BYTE * bits = &m_cpu[0];
	if (pRect)
	{
		FormatInfo info;
		Get_Format_Info(m_format, info);
		if (info.block_bytes)
			bits += (pRect->top / 4) * pitch + (pRect->left / 4) * info.block_bytes;
		else
			bits += pRect->top * pitch + pRect->left * info.bytes_per_pixel;
	}
	pLockedRect->pBits = bits;
	pLockedRect->Pitch = (INT)pitch;
	return D3D_OK;
}

STDMETHODIMP Surface::UnlockRect()
{
	if (m_kind == KIND_TEXTURE_LEVEL)
		return m_texture->Unlock_Subresource(m_subresource);
	return D3D_OK;
}

// ---------------------------------------------------------------------------
// Vertex and index buffers
// ---------------------------------------------------------------------------

static HRESULT Create_Buffer(Device * device, UINT length, bool dynamic, UINT bind, ID3D11Buffer ** buffer)
{
	D3D11_BUFFER_DESC desc;
	memset(&desc, 0, sizeof(desc));
	desc.ByteWidth = (length + 15) & ~15u;
	desc.Usage = dynamic ? D3D11_USAGE_DYNAMIC : D3D11_USAGE_DEFAULT;
	desc.BindFlags = bind;
	desc.CPUAccessFlags = dynamic ? D3D11_CPU_ACCESS_WRITE : 0;
	HRESULT hr = device->Get_D3D11()->CreateBuffer(&desc, nullptr, buffer);
	if (FAILED(hr))
		Log("CreateBuffer %u bytes failed 0x%08x", length, (unsigned)hr);
	return hr;
}

VertexBuffer::VertexBuffer(Device * device, UINT length, DWORD usage, DWORD fvf, D3DPOOL pool)
	: m_refs(1), m_device(device), m_priority(0), m_length(length), m_usage(usage), m_fvf(fvf), m_pool(pool)
	, m_dynamic((usage & D3DUSAGE_DYNAMIC) && pool == D3DPOOL_DEFAULT), m_buffer(nullptr)
	, m_lock_offset(0), m_lock_size(0), m_mapped(false)
{
	m_device->AddRef();
}

VertexBuffer::~VertexBuffer()
{
	Safe_Release(m_buffer);
	m_device->Release();
}

HRESULT VertexBuffer::Create()
{
	if (!m_dynamic)
		m_shadow.resize(m_length);
	if (m_pool == D3DPOOL_SYSTEMMEM)
		return D3D_OK;
	return FAILED(Create_Buffer(m_device, m_length, m_dynamic, D3D11_BIND_VERTEX_BUFFER, &m_buffer)) ? D3DERR_OUTOFVIDEOMEMORY : D3D_OK;
}

STDMETHODIMP VertexBuffer::QueryInterface(REFIID riid, void ** ppvObj)
{
	if (riid == IID_IUnknown || riid == IID_IDirect3DResource8 || riid == IID_IDirect3DVertexBuffer8)
	{
		AddRef();
		*ppvObj = this;
		return S_OK;
	}
	*ppvObj = nullptr;
	return E_NOINTERFACE;
}

STDMETHODIMP_(ULONG) VertexBuffer::AddRef() { return InterlockedIncrement(&m_refs); }
STDMETHODIMP_(ULONG) VertexBuffer::Release()
{
	ULONG refs = InterlockedDecrement(&m_refs);
	if (refs == 0)
		delete this;
	return refs;
}

STDMETHODIMP VertexBuffer::GetDevice(IDirect3DDevice8 ** ppDevice)
{
	m_device->AddRef();
	*ppDevice = m_device;
	return D3D_OK;
}

STDMETHODIMP VertexBuffer::Lock(UINT OffsetToLock, UINT SizeToLock, BYTE ** ppbData, DWORD Flags)
{
	if (!ppbData || OffsetToLock > m_length)
		return D3DERR_INVALIDCALL;
	if (SizeToLock == 0 || OffsetToLock + SizeToLock > m_length)
		SizeToLock = m_length - OffsetToLock;
	m_lock_offset = OffsetToLock;
	m_lock_size = SizeToLock;

	if (m_dynamic)
	{
		D3D11_MAPPED_SUBRESOURCE mapped;
		D3D11_MAP type = (Flags & D3DLOCK_NOOVERWRITE) ? D3D11_MAP_WRITE_NO_OVERWRITE : D3D11_MAP_WRITE_DISCARD;
		HRESULT hr = m_device->Get_Context()->Map(m_buffer, 0, type, 0, &mapped);
		if (FAILED(hr))
		{
			Log("VB Map failed 0x%08x", (unsigned)hr);
			return D3DERR_INVALIDCALL;
		}
		m_mapped = true;
		*ppbData = (BYTE *)mapped.pData + OffsetToLock;
		return D3D_OK;
	}
	*ppbData = &m_shadow[OffsetToLock];
	return D3D_OK;
}

STDMETHODIMP VertexBuffer::Unlock()
{
	if (m_dynamic)
	{
		if (m_mapped)
			m_device->Get_Context()->Unmap(m_buffer, 0);
		m_mapped = false;
		return D3D_OK;
	}
	if (m_buffer && m_lock_size)
	{
		D3D11_BOX box = { m_lock_offset, 0, 0, m_lock_offset + m_lock_size, 1, 1 };
		m_device->Get_Context()->UpdateSubresource(m_buffer, 0, &box, &m_shadow[m_lock_offset], 0, 0);
	}
	m_lock_size = 0;
	return D3D_OK;
}

STDMETHODIMP VertexBuffer::GetDesc(D3DVERTEXBUFFER_DESC * pDesc)
{
	if (!pDesc)
		return D3DERR_INVALIDCALL;
	pDesc->Format = D3DFMT_VERTEXDATA;
	pDesc->Type = D3DRTYPE_VERTEXBUFFER;
	pDesc->Usage = m_usage;
	pDesc->Pool = m_pool;
	pDesc->Size = m_length;
	pDesc->FVF = m_fvf;
	return D3D_OK;
}

IndexBuffer::IndexBuffer(Device * device, UINT length, DWORD usage, D3DFORMAT format, D3DPOOL pool)
	: m_refs(1), m_device(device), m_priority(0), m_length(length), m_usage(usage), m_format(format), m_pool(pool)
	, m_dynamic((usage & D3DUSAGE_DYNAMIC) && pool == D3DPOOL_DEFAULT), m_buffer(nullptr)
	, m_lock_offset(0), m_lock_size(0), m_mapped(false)
{
	m_device->AddRef();
}

IndexBuffer::~IndexBuffer()
{
	Safe_Release(m_buffer);
	m_device->Release();
}

HRESULT IndexBuffer::Create()
{
	// Index buffers always keep a CPU copy, so triangle fans can be rebuilt as lists.
	m_shadow.resize(m_length);
	if (m_pool == D3DPOOL_SYSTEMMEM)
		return D3D_OK;
	return FAILED(Create_Buffer(m_device, m_length, m_dynamic, D3D11_BIND_INDEX_BUFFER, &m_buffer)) ? D3DERR_OUTOFVIDEOMEMORY : D3D_OK;
}

STDMETHODIMP IndexBuffer::QueryInterface(REFIID riid, void ** ppvObj)
{
	if (riid == IID_IUnknown || riid == IID_IDirect3DResource8 || riid == IID_IDirect3DIndexBuffer8)
	{
		AddRef();
		*ppvObj = this;
		return S_OK;
	}
	*ppvObj = nullptr;
	return E_NOINTERFACE;
}

STDMETHODIMP_(ULONG) IndexBuffer::AddRef() { return InterlockedIncrement(&m_refs); }
STDMETHODIMP_(ULONG) IndexBuffer::Release()
{
	ULONG refs = InterlockedDecrement(&m_refs);
	if (refs == 0)
		delete this;
	return refs;
}

STDMETHODIMP IndexBuffer::GetDevice(IDirect3DDevice8 ** ppDevice)
{
	m_device->AddRef();
	*ppDevice = m_device;
	return D3D_OK;
}

STDMETHODIMP IndexBuffer::Lock(UINT OffsetToLock, UINT SizeToLock, BYTE ** ppbData, DWORD Flags)
{
	if (!ppbData || OffsetToLock > m_length)
		return D3DERR_INVALIDCALL;
	if (SizeToLock == 0 || OffsetToLock + SizeToLock > m_length)
		SizeToLock = m_length - OffsetToLock;
	m_lock_offset = OffsetToLock;
	m_lock_size = SizeToLock;
	(void)Flags;
	*ppbData = &m_shadow[OffsetToLock];
	return D3D_OK;
}

STDMETHODIMP IndexBuffer::Unlock()
{
	if (m_buffer && m_lock_size)
	{
		if (m_dynamic)
		{
			// Dynamic index buffers are small; copy the whole shadow so earlier ranges survive the discard.
			D3D11_MAPPED_SUBRESOURCE mapped;
			if (SUCCEEDED(m_device->Get_Context()->Map(m_buffer, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped)))
			{
				memcpy(mapped.pData, &m_shadow[0], m_length);
				m_device->Get_Context()->Unmap(m_buffer, 0);
			}
		}
		else
		{
			D3D11_BOX box = { m_lock_offset, 0, 0, m_lock_offset + m_lock_size, 1, 1 };
			m_device->Get_Context()->UpdateSubresource(m_buffer, 0, &box, &m_shadow[m_lock_offset], 0, 0);
		}
	}
	m_lock_size = 0;
	return D3D_OK;
}

STDMETHODIMP IndexBuffer::GetDesc(D3DINDEXBUFFER_DESC * pDesc)
{
	if (!pDesc)
		return D3DERR_INVALIDCALL;
	pDesc->Format = m_format;
	pDesc->Type = D3DRTYPE_INDEXBUFFER;
	pDesc->Usage = m_usage;
	pDesc->Pool = m_pool;
	pDesc->Size = m_length;
	return D3D_OK;
}

} // namespace d3d8on11

namespace d3d8on11
{

bool BaseTexture::Trim_Cpu()
{
	if (!m_texture || m_info.convert_to_bgra8)
		return !m_info.convert_to_bgra8 ? false : true;
	bool any = false;
	for (size_t i = 0; i < m_sub.size(); ++i)
	{
		if (m_sub[i].locked)
		{
			any = true;
			continue;
		}
		if (!m_sub[i].gpu_valid && !m_sub[i].cpu.empty())
			Upload((UINT)i);
		std::vector<BYTE>().swap(m_sub[i].cpu);
	}
	return any;
}

} // namespace d3d8on11
