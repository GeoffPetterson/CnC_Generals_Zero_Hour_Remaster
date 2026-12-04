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

// Remaster @feature Modern renderer. IDirect3D8 on DXGI, plus format helpers and logging.

#include "d3d8on11_internal.h"
#include "d3d8on11.h"
#include "d3d8on11_shaders.h"

#include <d3dcompiler.h>

#include <stdio.h>
#include <stdarg.h>
#include <algorithm>

namespace d3d8on11
{

// ---------------------------------------------------------------------------
// Logging. Writes to %TEMP%\generalszh_d3d11.log so problems can be read after a run.
// ---------------------------------------------------------------------------

void Log(const char * format, ...)
{
	static FILE * file = nullptr;
	static bool opened = false;
	if (!opened)
	{
		opened = true;
		char path[MAX_PATH];
		DWORD len = GetTempPathA(MAX_PATH, path);
		if (len > 0 && len < MAX_PATH - 32)
		{
			strcat(path, "generalszh_d3d11.log");
			file = fopen(path, "w");
		}
	}
	if (!file)
		return;

	va_list args;
	va_start(args, format);
	vfprintf(file, format, args);
	va_end(args);
	fputc('\n', file);
	fflush(file);
}

// ---------------------------------------------------------------------------
// Formats
// ---------------------------------------------------------------------------

bool Get_Format_Info(D3DFORMAT format, FormatInfo & info)
{
	info.block_bytes = 0;
	info.swizzle = SWIZZLE_RGBA;
	info.convert_to_bgra8 = false;

	switch (format)
	{
	case D3DFMT_A8R8G8B8:
		info.gpu_format = DXGI_FORMAT_B8G8R8A8_UNORM; info.bytes_per_pixel = 4; return true;
	case D3DFMT_X8R8G8B8:
		info.gpu_format = DXGI_FORMAT_B8G8R8A8_UNORM; info.bytes_per_pixel = 4; info.swizzle = SWIZZLE_RGB1; return true;
	case D3DFMT_R8G8B8:
		info.gpu_format = DXGI_FORMAT_B8G8R8A8_UNORM; info.bytes_per_pixel = 3; info.convert_to_bgra8 = true; return true;
	case D3DFMT_R5G6B5:
		info.gpu_format = DXGI_FORMAT_B5G6R5_UNORM; info.bytes_per_pixel = 2; return true;
	case D3DFMT_A1R5G5B5:
		info.gpu_format = DXGI_FORMAT_B5G5R5A1_UNORM; info.bytes_per_pixel = 2; return true;
	case D3DFMT_X1R5G5B5:
		info.gpu_format = DXGI_FORMAT_B5G5R5A1_UNORM; info.bytes_per_pixel = 2; info.swizzle = SWIZZLE_RGB1; return true;
	case D3DFMT_A4R4G4B4:
		info.gpu_format = DXGI_FORMAT_B4G4R4A4_UNORM; info.bytes_per_pixel = 2; return true;
	case D3DFMT_X4R4G4B4:
		info.gpu_format = DXGI_FORMAT_B4G4R4A4_UNORM; info.bytes_per_pixel = 2; info.swizzle = SWIZZLE_RGB1; return true;
	case D3DFMT_A8:
		info.gpu_format = DXGI_FORMAT_A8_UNORM; info.bytes_per_pixel = 1; return true;
	case D3DFMT_L8:
		info.gpu_format = DXGI_FORMAT_R8_UNORM; info.bytes_per_pixel = 1; info.swizzle = SWIZZLE_LUMINANCE; return true;
	case D3DFMT_A8L8:
		info.gpu_format = DXGI_FORMAT_R8G8_UNORM; info.bytes_per_pixel = 2; info.swizzle = SWIZZLE_LUMINANCE_ALPHA; return true;
	case D3DFMT_V8U8:
		info.gpu_format = DXGI_FORMAT_R8G8_SNORM; info.bytes_per_pixel = 2; return true;
	case D3DFMT_DXT1:
		info.gpu_format = DXGI_FORMAT_BC1_UNORM; info.bytes_per_pixel = 0; info.block_bytes = 8; return true;
	case D3DFMT_DXT2:
	case D3DFMT_DXT3:
		info.gpu_format = DXGI_FORMAT_BC2_UNORM; info.bytes_per_pixel = 0; info.block_bytes = 16; return true;
	case D3DFMT_DXT4:
	case D3DFMT_DXT5:
		info.gpu_format = DXGI_FORMAT_BC3_UNORM; info.bytes_per_pixel = 0; info.block_bytes = 16; return true;
	case D3DFMT_D24S8:
	case D3DFMT_D24X8:
	case D3DFMT_D24X4S4:
	case D3DFMT_D16:
	case D3DFMT_D32:
	case D3DFMT_D15S1:
	case D3DFMT_D16_LOCKABLE:
		info.gpu_format = DXGI_FORMAT_D24_UNORM_S8_UINT; info.bytes_per_pixel = 4; return true;
	default:
		info.gpu_format = DXGI_FORMAT_UNKNOWN; info.bytes_per_pixel = 0;
		return false;
	}
}

UINT Get_Row_Pitch(D3DFORMAT format, UINT width)
{
	FormatInfo info;
	if (!Get_Format_Info(format, info))
		return width * 4;
	if (info.block_bytes)
		return ((width + 3) / 4) * info.block_bytes;
	return width * info.bytes_per_pixel;
}

UINT Get_Row_Count(D3DFORMAT format, UINT height)
{
	FormatInfo info;
	if (Get_Format_Info(format, info) && info.block_bytes)
		return (height + 3) / 4;
	return height;
}

void Convert_Rows_To_BGRA8(D3DFORMAT format, const BYTE * src, UINT src_pitch, BYTE * dst, UINT dst_pitch, UINT width, UINT rows)
{
	for (UINT y = 0; y < rows; ++y)
	{
		const BYTE * s = src + y * src_pitch;
		BYTE * d = dst + y * dst_pitch;
		switch (format)
		{
		case D3DFMT_R8G8B8:
			for (UINT x = 0; x < width; ++x)
			{
				d[x * 4 + 0] = s[x * 3 + 0];
				d[x * 4 + 1] = s[x * 3 + 1];
				d[x * 4 + 2] = s[x * 3 + 2];
				d[x * 4 + 3] = 255;
			}
			break;
		default:
			memcpy(d, s, width * 4);
			break;
		}
	}
}

// ---------------------------------------------------------------------------
// Direct3D
// ---------------------------------------------------------------------------

Direct3D::Direct3D()
	: m_refs(1)
	, m_factory(nullptr)
	, m_adapter(nullptr)
	, m_msaa_mask(0)
{
	memset(&m_adapter_desc, 0, sizeof(m_adapter_desc));
	m_adapter_name[0] = 0;
}

Direct3D::~Direct3D()
{
	Safe_Release(m_adapter);
	Safe_Release(m_factory);
}

bool Direct3D::Init()
{
	HRESULT hr = CreateDXGIFactory1(__uuidof(IDXGIFactory2), (void **)&m_factory);
	if (FAILED(hr))
	{
		Log("CreateDXGIFactory1 failed 0x%08x", (unsigned)hr);
		return false;
	}

	// Prefer the high performance GPU. On hybrid laptops this is the discrete GPU even
	// though the display is wired to the integrated one.
	IDXGIFactory6 * factory6 = nullptr;
	if (SUCCEEDED(m_factory->QueryInterface(__uuidof(IDXGIFactory6), (void **)&factory6)))
	{
		factory6->EnumAdapterByGpuPreference(0, DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE, __uuidof(IDXGIAdapter1), (void **)&m_adapter);
		factory6->Release();
	}
	if (!m_adapter)
	{
		IDXGIFactory1 * factory1 = nullptr;
		if (SUCCEEDED(m_factory->QueryInterface(__uuidof(IDXGIFactory1), (void **)&factory1)))
		{
			factory1->EnumAdapters1(0, &m_adapter);
			factory1->Release();
		}
	}
	if (!m_adapter)
	{
		Log("No DXGI adapter found");
		return false;
	}

	m_adapter->GetDesc1(&m_adapter_desc);
	WideCharToMultiByte(CP_ACP, 0, m_adapter_desc.Description, -1, m_adapter_name, sizeof(m_adapter_name), nullptr, nullptr);
	Log("Adapter: %s (vendor %04x device %04x, %u MB dedicated)", m_adapter_name, m_adapter_desc.VendorId, m_adapter_desc.DeviceId,
		(unsigned)(m_adapter_desc.DedicatedVideoMemory / (1024 * 1024)));

	// Try a device and the fixed function shaders now, so a failure falls back to d3d8.dll
	// instead of failing later in CreateDevice.
	{
		static const D3D_FEATURE_LEVEL levels[] = { D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_1, D3D_FEATURE_LEVEL_10_0 };
		ID3D11Device * device = nullptr;
		HRESULT hr = D3D11CreateDevice(m_adapter, D3D_DRIVER_TYPE_UNKNOWN, nullptr, D3D11_CREATE_DEVICE_BGRA_SUPPORT, levels, 3,
			D3D11_SDK_VERSION, &device, nullptr, nullptr);
		if (FAILED(hr))
		{
			Log("Trial D3D11CreateDevice failed 0x%08x", (unsigned)hr);
			return false;
		}
		ID3D11PixelShader * ps = nullptr;
		ID3D11VertexShader * vs = nullptr;
		ID3DBlob * blob = nullptr;
		VertexFormat format;
		Decode_FVF(D3DFVF_XYZ | D3DFVF_NORMAL | D3DFVF_DIFFUSE | D3DFVF_TEX2, format);
		bool ok = SUCCEEDED(Compile_Fixed_Function_Pixel_Shader(device, &ps))
			&& SUCCEEDED(Compile_Fixed_Function_Vertex_Shader(device, format, &vs, &blob));
		Safe_Release(blob);
		Safe_Release(vs);
		Safe_Release(ps);
		for (UINT samples = 2; samples <= 16; samples *= 2)
		{
			UINT color_levels = 0, depth_levels = 0;
			device->CheckMultisampleQualityLevels(DXGI_FORMAT_B8G8R8A8_UNORM, samples, &color_levels);
			device->CheckMultisampleQualityLevels(DXGI_FORMAT_D24_UNORM_S8_UINT, samples, &depth_levels);
			if (color_levels > 0 && depth_levels > 0)
				m_msaa_mask |= 1u << samples;
		}
		device->Release();
		if (!ok)
		{
			Log("Fixed function shaders failed to compile");
			return false;
		}
	}

	// Display modes of the primary display, 32 bit only.
	DEVMODEA dm;
	memset(&dm, 0, sizeof(dm));
	dm.dmSize = sizeof(dm);
	for (DWORD i = 0; EnumDisplaySettingsA(nullptr, i, &dm); ++i)
	{
		if (dm.dmBitsPerPel != 32)
			continue;
		D3DDISPLAYMODE mode;
		mode.Width = dm.dmPelsWidth;
		mode.Height = dm.dmPelsHeight;
		mode.RefreshRate = dm.dmDisplayFrequency;
		mode.Format = D3DFMT_X8R8G8B8;
		bool found = false;
		for (size_t m = 0; m < m_modes.size(); ++m)
		{
			if (m_modes[m].Width == mode.Width && m_modes[m].Height == mode.Height && m_modes[m].RefreshRate == mode.RefreshRate)
			{
				found = true;
				break;
			}
		}
		if (!found)
			m_modes.push_back(mode);
	}
	if (m_modes.empty())
	{
		D3DDISPLAYMODE mode;
		GetAdapterDisplayMode(0, &mode);
		m_modes.push_back(mode);
	}
	return true;
}

STDMETHODIMP Direct3D::QueryInterface(REFIID riid, void ** ppvObj)
{
	if (riid == IID_IUnknown || riid == IID_IDirect3D8)
	{
		AddRef();
		*ppvObj = this;
		return S_OK;
	}
	*ppvObj = nullptr;
	return E_NOINTERFACE;
}

STDMETHODIMP_(ULONG) Direct3D::AddRef()
{
	return InterlockedIncrement(&m_refs);
}

STDMETHODIMP_(ULONG) Direct3D::Release()
{
	ULONG refs = InterlockedDecrement(&m_refs);
	if (refs == 0)
		delete this;
	return refs;
}

STDMETHODIMP Direct3D::RegisterSoftwareDevice(void *)
{
	return D3DERR_NOTAVAILABLE;
}

STDMETHODIMP_(UINT) Direct3D::GetAdapterCount()
{
	return 1;
}

STDMETHODIMP Direct3D::GetAdapterIdentifier(UINT Adapter, DWORD, D3DADAPTER_IDENTIFIER8 * pIdentifier)
{
	if (Adapter != 0 || !pIdentifier)
		return D3DERR_INVALIDCALL;
	memset(pIdentifier, 0, sizeof(*pIdentifier));
	strcpy(pIdentifier->Driver, "d3d11.dll");
	_snprintf(pIdentifier->Description, sizeof(pIdentifier->Description) - 1, "%s (Direct3D 11)", m_adapter_name);
	pIdentifier->DriverVersion.QuadPart = 0x0006000E00000000LL;
	pIdentifier->VendorId = m_adapter_desc.VendorId;
	pIdentifier->DeviceId = m_adapter_desc.DeviceId;
	pIdentifier->SubSysId = m_adapter_desc.SubSysId;
	pIdentifier->Revision = m_adapter_desc.Revision;
	pIdentifier->WHQLLevel = 1;
	return D3D_OK;
}

STDMETHODIMP_(UINT) Direct3D::GetAdapterModeCount(UINT Adapter)
{
	return Adapter == 0 ? (UINT)m_modes.size() : 0;
}

STDMETHODIMP Direct3D::EnumAdapterModes(UINT Adapter, UINT Mode, D3DDISPLAYMODE * pMode)
{
	if (Adapter != 0 || Mode >= m_modes.size() || !pMode)
		return D3DERR_INVALIDCALL;
	*pMode = m_modes[Mode];
	return D3D_OK;
}

STDMETHODIMP Direct3D::GetAdapterDisplayMode(UINT, D3DDISPLAYMODE * pMode)
{
	if (!pMode)
		return D3DERR_INVALIDCALL;
	DEVMODEA dm;
	memset(&dm, 0, sizeof(dm));
	dm.dmSize = sizeof(dm);
	EnumDisplaySettingsA(nullptr, ENUM_CURRENT_SETTINGS, &dm);
	pMode->Width = dm.dmPelsWidth;
	pMode->Height = dm.dmPelsHeight;
	pMode->RefreshRate = dm.dmDisplayFrequency;
	pMode->Format = D3DFMT_X8R8G8B8;
	return D3D_OK;
}

static bool Is_Back_Buffer_Format(D3DFORMAT format)
{
	return format == D3DFMT_X8R8G8B8 || format == D3DFMT_A8R8G8B8 || format == D3DFMT_R5G6B5
		|| format == D3DFMT_X1R5G5B5 || format == D3DFMT_A1R5G5B5;
}

static bool Is_Depth_Format(D3DFORMAT format)
{
	return format == D3DFMT_D24S8 || format == D3DFMT_D24X8 || format == D3DFMT_D16 || format == D3DFMT_D32
		|| format == D3DFMT_D24X4S4 || format == D3DFMT_D15S1 || format == D3DFMT_D16_LOCKABLE;
}

STDMETHODIMP Direct3D::CheckDeviceType(UINT Adapter, D3DDEVTYPE CheckType, D3DFORMAT DisplayFormat, D3DFORMAT BackBufferFormat, BOOL)
{
	if (Adapter != 0 || CheckType != D3DDEVTYPE_HAL)
		return D3DERR_NOTAVAILABLE;
	if (!Is_Back_Buffer_Format(DisplayFormat) || !Is_Back_Buffer_Format(BackBufferFormat))
		return D3DERR_NOTAVAILABLE;
	return D3D_OK;
}

STDMETHODIMP Direct3D::CheckDeviceFormat(UINT Adapter, D3DDEVTYPE DeviceType, D3DFORMAT, DWORD Usage, D3DRESOURCETYPE RType, D3DFORMAT CheckFormat)
{
	if (Adapter != 0 || DeviceType != D3DDEVTYPE_HAL)
		return D3DERR_NOTAVAILABLE;

	if (Usage & D3DUSAGE_DEPTHSTENCIL)
		return Is_Depth_Format(CheckFormat) ? D3D_OK : D3DERR_NOTAVAILABLE;

	if (RType == D3DRTYPE_VOLUMETEXTURE || RType == D3DRTYPE_VOLUME)
		return D3DERR_NOTAVAILABLE;

	if (Usage & D3DUSAGE_RENDERTARGET)
		return (CheckFormat == D3DFMT_A8R8G8B8 || CheckFormat == D3DFMT_X8R8G8B8 || CheckFormat == D3DFMT_R5G6B5) ? D3D_OK : D3DERR_NOTAVAILABLE;

	if (Is_Depth_Format(CheckFormat))
		return D3DERR_NOTAVAILABLE;

	FormatInfo info;
	return Get_Format_Info(CheckFormat, info) ? D3D_OK : D3DERR_NOTAVAILABLE;
}

STDMETHODIMP Direct3D::CheckDeviceMultiSampleType(UINT Adapter, D3DDEVTYPE, D3DFORMAT, BOOL, D3DMULTISAMPLE_TYPE MultiSampleType)
{
	if (Adapter != 0)
		return D3DERR_NOTAVAILABLE;
	if (MultiSampleType == D3DMULTISAMPLE_NONE)
		return D3D_OK;
	UINT samples = (UINT)MultiSampleType;
	return samples <= 16 && (m_msaa_mask & (1u << samples)) ? D3D_OK : D3DERR_NOTAVAILABLE;
}

STDMETHODIMP Direct3D::CheckDepthStencilMatch(UINT Adapter, D3DDEVTYPE, D3DFORMAT, D3DFORMAT, D3DFORMAT DepthStencilFormat)
{
	if (Adapter != 0)
		return D3DERR_NOTAVAILABLE;
	return Is_Depth_Format(DepthStencilFormat) ? D3D_OK : D3DERR_NOTAVAILABLE;
}

void Direct3D::Fill_Caps(D3DCAPS8 & caps)
{
	memset(&caps, 0, sizeof(caps));
	caps.DeviceType = D3DDEVTYPE_HAL;
	caps.AdapterOrdinal = 0;
	caps.Caps = 0;
	caps.Caps2 = D3DCAPS2_FULLSCREENGAMMA | D3DCAPS2_CANRENDERWINDOWED;
	caps.Caps3 = D3DCAPS3_ALPHA_FULLSCREEN_FLIP_OR_DISCARD;
	caps.PresentationIntervals = D3DPRESENT_INTERVAL_IMMEDIATE | D3DPRESENT_INTERVAL_ONE;
	caps.CursorCaps = D3DCURSORCAPS_COLOR;
	caps.DevCaps = D3DDEVCAPS_EXECUTESYSTEMMEMORY | D3DDEVCAPS_EXECUTEVIDEOMEMORY | D3DDEVCAPS_TLVERTEXSYSTEMMEMORY
		| D3DDEVCAPS_TLVERTEXVIDEOMEMORY | D3DDEVCAPS_TEXTURESYSTEMMEMORY | D3DDEVCAPS_TEXTUREVIDEOMEMORY
		| D3DDEVCAPS_DRAWPRIMTLVERTEX | D3DDEVCAPS_CANRENDERAFTERFLIP | D3DDEVCAPS_TEXTURENONLOCALVIDMEM
		| D3DDEVCAPS_DRAWPRIMITIVES2 | D3DDEVCAPS_DRAWPRIMITIVES2EX | D3DDEVCAPS_HWTRANSFORMANDLIGHT
		| D3DDEVCAPS_CANBLTSYSTONONLOCAL | D3DDEVCAPS_HWRASTERIZATION;
	caps.PrimitiveMiscCaps = D3DPMISCCAPS_MASKZ | D3DPMISCCAPS_CULLNONE | D3DPMISCCAPS_CULLCW | D3DPMISCCAPS_CULLCCW
		| D3DPMISCCAPS_COLORWRITEENABLE | D3DPMISCCAPS_CLIPTLVERTS | D3DPMISCCAPS_TSSARGTEMP | D3DPMISCCAPS_BLENDOP;
	caps.RasterCaps = D3DPRASTERCAPS_DITHER | D3DPRASTERCAPS_ZTEST | D3DPRASTERCAPS_FOGVERTEX | D3DPRASTERCAPS_FOGTABLE
		| D3DPRASTERCAPS_MIPMAPLODBIAS | D3DPRASTERCAPS_ZBIAS | D3DPRASTERCAPS_ANISOTROPY | D3DPRASTERCAPS_WFOG
		| D3DPRASTERCAPS_ZFOG | D3DPRASTERCAPS_FOGRANGE;
	caps.ZCmpCaps = 0xff;
	caps.AlphaCmpCaps = 0xff;
	caps.SrcBlendCaps = 0x1fff;
	caps.DestBlendCaps = 0x1fff;
	caps.ShadeCaps = D3DPSHADECAPS_COLORGOURAUDRGB | D3DPSHADECAPS_SPECULARGOURAUDRGB | D3DPSHADECAPS_ALPHAGOURAUDBLEND
		| D3DPSHADECAPS_FOGGOURAUD;
	caps.TextureCaps = D3DPTEXTURECAPS_PERSPECTIVE | D3DPTEXTURECAPS_ALPHA | D3DPTEXTURECAPS_PROJECTED
		| D3DPTEXTURECAPS_CUBEMAP | D3DPTEXTURECAPS_MIPMAP | D3DPTEXTURECAPS_MIPCUBEMAP;
	caps.TextureFilterCaps = D3DPTFILTERCAPS_MINFPOINT | D3DPTFILTERCAPS_MINFLINEAR | D3DPTFILTERCAPS_MINFANISOTROPIC
		| D3DPTFILTERCAPS_MIPFPOINT | D3DPTFILTERCAPS_MIPFLINEAR | D3DPTFILTERCAPS_MAGFPOINT | D3DPTFILTERCAPS_MAGFLINEAR
		| D3DPTFILTERCAPS_MAGFANISOTROPIC;
	caps.CubeTextureFilterCaps = caps.TextureFilterCaps;
	caps.VolumeTextureFilterCaps = 0;
	caps.TextureAddressCaps = D3DPTADDRESSCAPS_WRAP | D3DPTADDRESSCAPS_MIRROR | D3DPTADDRESSCAPS_CLAMP
		| D3DPTADDRESSCAPS_BORDER | D3DPTADDRESSCAPS_INDEPENDENTUV | D3DPTADDRESSCAPS_MIRRORONCE;
	caps.VolumeTextureAddressCaps = 0;
	caps.LineCaps = D3DLINECAPS_TEXTURE | D3DLINECAPS_ZTEST | D3DLINECAPS_BLEND | D3DLINECAPS_ALPHACMP | D3DLINECAPS_FOG;
	caps.MaxTextureWidth = 8192;
	caps.MaxTextureHeight = 8192;
	caps.MaxVolumeExtent = 0;
	caps.MaxTextureRepeat = 8192;
	caps.MaxTextureAspectRatio = 8192;
	caps.MaxAnisotropy = 16;
	caps.MaxVertexW = 1e10f;
	caps.GuardBandLeft = -1e8f;
	caps.GuardBandTop = -1e8f;
	caps.GuardBandRight = 1e8f;
	caps.GuardBandBottom = 1e8f;
	caps.ExtentsAdjust = 0;
	caps.StencilCaps = 0xff;
	caps.FVFCaps = 8;
	caps.TextureOpCaps = 0xffffffff & ~(D3DTEXOPCAPS_BUMPENVMAP | D3DTEXOPCAPS_BUMPENVMAPLUMINANCE);
	caps.MaxTextureBlendStages = MAX_STAGES;
	caps.MaxSimultaneousTextures = MAX_STAGES;
	caps.VertexProcessingCaps = D3DVTXPCAPS_TEXGEN | D3DVTXPCAPS_MATERIALSOURCE7 | D3DVTXPCAPS_DIRECTIONALLIGHTS
		| D3DVTXPCAPS_POSITIONALLIGHTS | D3DVTXPCAPS_LOCALVIEWER;
	caps.MaxActiveLights = MAX_LIGHTS;
	caps.MaxUserClipPlanes = 0;
	caps.MaxVertexBlendMatrices = 0;
	caps.MaxVertexBlendMatrixIndex = 0;
	caps.MaxPointSize = 1.0f;
	caps.MaxPrimitiveCount = 0x3fffff;
	caps.MaxVertexIndex = 0xffffff;
	caps.MaxStreams = 1;
	caps.MaxStreamStride = 255;
	// vs_1_1 and ps_1_1 are translated to HLSL (d3d8on11_translate.cpp).
	caps.VertexShaderVersion = D3DVS_VERSION(1, 1);
	caps.MaxVertexShaderConst = 96;
	caps.PixelShaderVersion = D3DPS_VERSION(1, 1);
	caps.MaxPixelShaderValue = 1.0f;
}

STDMETHODIMP Direct3D::GetDeviceCaps(UINT Adapter, D3DDEVTYPE DeviceType, D3DCAPS8 * pCaps)
{
	if (Adapter != 0 || !pCaps)
		return D3DERR_INVALIDCALL;
	if (DeviceType != D3DDEVTYPE_HAL)
		return D3DERR_NOTAVAILABLE;
	Fill_Caps(*pCaps);
	return D3D_OK;
}

STDMETHODIMP_(HMONITOR) Direct3D::GetAdapterMonitor(UINT)
{
	POINT origin = { 0, 0 };
	return MonitorFromPoint(origin, MONITOR_DEFAULTTOPRIMARY);
}

STDMETHODIMP Direct3D::CreateDevice(UINT Adapter, D3DDEVTYPE DeviceType, HWND hFocusWindow, DWORD BehaviorFlags,
	D3DPRESENT_PARAMETERS * pPresentationParameters, IDirect3DDevice8 ** ppReturnedDeviceInterface)
{
	if (!ppReturnedDeviceInterface || !pPresentationParameters)
		return D3DERR_INVALIDCALL;
	*ppReturnedDeviceInterface = nullptr;
	if (Adapter != 0 || DeviceType != D3DDEVTYPE_HAL)
		return D3DERR_NOTAVAILABLE;

	HWND window = pPresentationParameters->hDeviceWindow ? pPresentationParameters->hDeviceWindow : hFocusWindow;
	Device * device = new Device(this, window, BehaviorFlags, *pPresentationParameters);
	HRESULT hr = device->Init();
	if (FAILED(hr))
	{
		Log("Device init failed 0x%08x", (unsigned)hr);
		device->Release();
		return D3DERR_NOTAVAILABLE;
	}
	if (pPresentationParameters->BackBufferWidth == 0 || pPresentationParameters->BackBufferHeight == 0)
	{
		D3DDISPLAYMODE mode;
		GetAdapterDisplayMode(0, &mode);
		pPresentationParameters->BackBufferWidth = mode.Width;
		pPresentationParameters->BackBufferHeight = mode.Height;
	}
	*ppReturnedDeviceInterface = device;
	return D3D_OK;
}

} // namespace d3d8on11

static char g_adapter_name[128] = "";

IDirect3D8 * D3D8On11_Create(unsigned)
{
	d3d8on11::Direct3D * d3d = new d3d8on11::Direct3D();
	if (!d3d->Init())
	{
		d3d->Release();
		return nullptr;
	}
	strncpy(g_adapter_name, d3d->Get_Adapter_Name(), sizeof(g_adapter_name) - 1);
	return d3d;
}

const char * D3D8On11_Get_Adapter_Name()
{
	return g_adapter_name;
}
