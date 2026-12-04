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

// Remaster @feature Modern renderer. IDirect3DDevice8 on a D3D11 device and DXGI swap chain.

#include "d3d8on11_internal.h"
#include "d3d8on11_shaders.h"

#include <d3dcompiler.h>
#include <math.h>

namespace d3d8on11
{

BaseTexture * Get_Base_Texture(IDirect3DBaseTexture8 * texture);

static const DWORD SHADER_HANDLE_BASE = 0xF0000000;
static const UINT DYNAMIC_VB_SIZE = 8 * 1024 * 1024;
static const UINT DYNAMIC_IB_SIZE = 2 * 1024 * 1024;

static inline float Dword_To_Float(DWORD value)
{
	float f;
	memcpy(&f, &value, 4);
	return f;
}

static inline void Color_To_Float4(D3DCOLOR color, float * out)
{
	out[0] = ((color >> 16) & 0xff) / 255.0f;
	out[1] = ((color >> 8) & 0xff) / 255.0f;
	out[2] = (color & 0xff) / 255.0f;
	out[3] = ((color >> 24) & 0xff) / 255.0f;
}

static inline void Copy_Color(const D3DCOLORVALUE & c, float * out)
{
	out[0] = c.r; out[1] = c.g; out[2] = c.b; out[3] = c.a;
}

static void Matrix_Multiply(const D3DMATRIX & a, const D3DMATRIX & b, D3DMATRIX & out)
{
	D3DMATRIX r;
	for (int i = 0; i < 4; ++i)
		for (int j = 0; j < 4; ++j)
			r.m[i][j] = a.m[i][0] * b.m[0][j] + a.m[i][1] * b.m[1][j] + a.m[i][2] * b.m[2][j] + a.m[i][3] * b.m[3][j];
	out = r;
}

static void Matrix_Identity(D3DMATRIX & m)
{
	memset(&m, 0, sizeof(m));
	m._11 = m._22 = m._33 = m._44 = 1.0f;
}

// Inverse transpose of the upper 3x3, for transforming normals with row vectors.
static void Normal_Matrix(const D3DMATRIX & m, float * out)
{
	float a = m._11, b = m._12, c = m._13;
	float d = m._21, e = m._22, f = m._23;
	float g = m._31, h = m._32, i = m._33;
	float det = a * (e * i - f * h) - b * (d * i - f * g) + c * (d * h - e * g);
	float inv = fabsf(det) > 1e-12f ? 1.0f / det : 1.0f;
	// inverse(M) transposed = cofactor(M) / det
	float r[16] = {
		(e * i - f * h) * inv, -(d * i - f * g) * inv, (d * h - e * g) * inv, 0,
		-(b * i - c * h) * inv, (a * i - c * g) * inv, -(a * h - b * g) * inv, 0,
		(b * f - c * e) * inv, -(a * f - c * d) * inv, (a * e - b * d) * inv, 0,
		0, 0, 0, 1 };
	memcpy(out, r, sizeof(r));
}

// ---------------------------------------------------------------------------
// Construction
// ---------------------------------------------------------------------------

Device::Device(Direct3D * d3d, HWND window, DWORD behavior, const D3DPRESENT_PARAMETERS & params)
	: m_refs(1)
	, m_d3d(d3d)
	, m_window(window)
	, m_behavior(behavior)
	, m_params(params)
	, m_device(nullptr)
	, m_context(nullptr)
	, m_context1(nullptr)
	, m_swap_chain(nullptr)
	, m_allow_tearing(false)
	, m_feature_level(D3D_FEATURE_LEVEL_10_0)
	, m_back_buffer(nullptr)
	, m_auto_depth(nullptr)
	, m_samples(1)
	, m_swap_buffer(nullptr)
	, m_fallback_depth(nullptr)
	, m_fallback_dsv(nullptr)
	, m_fallback_width(0)
	, m_fallback_height(0)
	, m_gamma_active(false)
	, m_gamma_dirty(true)
	, m_gamma_failed(false)
	, m_gamma_vs(nullptr)
	, m_gamma_ps(nullptr)
	, m_gamma_ramp(nullptr)
	, m_gamma_ramp_srv(nullptr)
	, m_gamma_scene(nullptr)
	, m_gamma_scene_srv(nullptr)
	, m_swap_rtv(nullptr)
	, m_render_target(nullptr)
	, m_depth_stencil(nullptr)
	, m_ff_pixel_shader(nullptr)
	, m_vs_constants(nullptr)
	, m_ps_constants(nullptr)
	, m_dynamic_vb(nullptr)
	, m_dynamic_vb_size(DYNAMIC_VB_SIZE)
	, m_dynamic_vb_pos(DYNAMIC_VB_SIZE)
	, m_dynamic_ib(nullptr)
	, m_dynamic_ib_size(DYNAMIC_IB_SIZE)
	, m_dynamic_ib_pos(DYNAMIC_IB_SIZE)
	, m_stream(nullptr)
	, m_stream_stride(0)
	, m_indices(nullptr)
	, m_base_vertex(0)
	, m_vertex_shader(0)
	, m_pixel_shader(0)
	, m_in_scene(false)
	, m_vs_shader_constants_dirty(true)
	, m_ps_shader_constants_dirty(true)
	, m_vs_shader_cb(nullptr)
	, m_ps_shader_cb(nullptr)
	, m_next_shader_handle(1)
	, m_cursor(nullptr)
	, m_frame(0)
{
	m_d3d->AddRef();
	memset(&m_vsc, 0, sizeof(m_vsc));
	memset(&m_psc, 0, sizeof(m_psc));
	memset(m_vs_shader_constants, 0, sizeof(m_vs_shader_constants));
	memset(m_ps_shader_constants, 0, sizeof(m_ps_shader_constants));
	memset(m_textures, 0, sizeof(m_textures));
	memset(m_render_states, 0, sizeof(m_render_states));
	memset(m_stage_states, 0, sizeof(m_stage_states));
	memset(&m_material, 0, sizeof(m_material));
	memset(&m_viewport, 0, sizeof(m_viewport));
	Matrix_Identity(m_world);
	Matrix_Identity(m_view);
	Matrix_Identity(m_projection);
	for (int i = 0; i < MAX_STAGES; ++i)
		Matrix_Identity(m_tex_transform[i]);
	for (int i = 0; i < 256; ++i)
	{
		m_gamma.red[i] = m_gamma.green[i] = m_gamma.blue[i] = (WORD)(i * 257);
	}

	// Direct3D 8 default render states.
	DWORD * rs = m_render_states;
	rs[D3DRS_ZENABLE] = params.EnableAutoDepthStencil ? D3DZB_TRUE : D3DZB_FALSE;
	rs[D3DRS_FILLMODE] = D3DFILL_SOLID;
	rs[D3DRS_SHADEMODE] = D3DSHADE_GOURAUD;
	rs[D3DRS_ZWRITEENABLE] = TRUE;
	rs[D3DRS_ALPHATESTENABLE] = FALSE;
	rs[D3DRS_LASTPIXEL] = TRUE;
	rs[D3DRS_SRCBLEND] = D3DBLEND_ONE;
	rs[D3DRS_DESTBLEND] = D3DBLEND_ZERO;
	rs[D3DRS_CULLMODE] = D3DCULL_CCW;
	rs[D3DRS_ZFUNC] = D3DCMP_LESSEQUAL;
	rs[D3DRS_ALPHAREF] = 0;
	rs[D3DRS_ALPHAFUNC] = D3DCMP_ALWAYS;
	rs[D3DRS_FOGSTART] = 0;
	float one = 1.0f;
	memcpy(&rs[D3DRS_FOGEND], &one, 4);
	memcpy(&rs[D3DRS_FOGDENSITY], &one, 4);
	rs[D3DRS_STENCILFAIL] = D3DSTENCILOP_KEEP;
	rs[D3DRS_STENCILZFAIL] = D3DSTENCILOP_KEEP;
	rs[D3DRS_STENCILPASS] = D3DSTENCILOP_KEEP;
	rs[D3DRS_STENCILFUNC] = D3DCMP_ALWAYS;
	rs[D3DRS_STENCILMASK] = 0xffffffff;
	rs[D3DRS_STENCILWRITEMASK] = 0xffffffff;
	rs[D3DRS_TEXTUREFACTOR] = 0xffffffff;
	rs[D3DRS_CLIPPING] = TRUE;
	rs[D3DRS_LIGHTING] = TRUE;
	rs[D3DRS_COLORVERTEX] = TRUE;
	rs[D3DRS_LOCALVIEWER] = TRUE;
	rs[D3DRS_DIFFUSEMATERIALSOURCE] = D3DMCS_COLOR1;
	rs[D3DRS_SPECULARMATERIALSOURCE] = D3DMCS_COLOR2;
	rs[D3DRS_AMBIENTMATERIALSOURCE] = D3DMCS_MATERIAL;
	rs[D3DRS_EMISSIVEMATERIALSOURCE] = D3DMCS_MATERIAL;
	rs[D3DRS_COLORWRITEENABLE] = 0xf;
	rs[D3DRS_BLENDOP] = D3DBLENDOP_ADD;

	for (int s = 0; s < MAX_STAGES; ++s)
	{
		DWORD * ts = m_stage_states[s];
		ts[D3DTSS_COLOROP] = s == 0 ? D3DTOP_MODULATE : D3DTOP_DISABLE;
		ts[D3DTSS_COLORARG1] = D3DTA_TEXTURE;
		ts[D3DTSS_COLORARG2] = D3DTA_CURRENT;
		ts[D3DTSS_ALPHAOP] = s == 0 ? D3DTOP_SELECTARG1 : D3DTOP_DISABLE;
		ts[D3DTSS_ALPHAARG1] = D3DTA_TEXTURE;
		ts[D3DTSS_ALPHAARG2] = D3DTA_CURRENT;
		ts[D3DTSS_TEXCOORDINDEX] = s;
		ts[D3DTSS_ADDRESSU] = D3DTADDRESS_WRAP;
		ts[D3DTSS_ADDRESSV] = D3DTADDRESS_WRAP;
		ts[D3DTSS_ADDRESSW] = D3DTADDRESS_WRAP;
		ts[D3DTSS_MAGFILTER] = D3DTEXF_POINT;
		ts[D3DTSS_MINFILTER] = D3DTEXF_POINT;
		ts[D3DTSS_MIPFILTER] = D3DTEXF_NONE;
		ts[D3DTSS_MAXANISOTROPY] = 1;
		ts[D3DTSS_TEXTURETRANSFORMFLAGS] = D3DTTFF_DISABLE;
		ts[D3DTSS_COLORARG0] = D3DTA_CURRENT;
		ts[D3DTSS_ALPHAARG0] = D3DTA_CURRENT;
		ts[D3DTSS_RESULTARG] = D3DTA_CURRENT;
	}
}

Device::~Device()
{
	for (int i = 0; i < MAX_STAGES; ++i)
		Safe_Release(m_textures[i]);
	Safe_Release(m_stream);
	Safe_Release(m_indices);
	if (m_render_target && m_render_target != m_back_buffer)
		m_render_target->Release();
	if (m_depth_stencil && m_depth_stencil != m_auto_depth)
		m_depth_stencil->Release();
	m_render_target = nullptr;
	m_depth_stencil = nullptr;
	if (m_back_buffer)
		m_back_buffer->Release();
	if (m_auto_depth)
		m_auto_depth->Release();
	Release_Gamma_Targets();
	Safe_Release(m_gamma_vs);
	Safe_Release(m_gamma_ps);
	Safe_Release(m_gamma_ramp_srv);
	Safe_Release(m_gamma_ramp);
	Safe_Release(m_swap_buffer);
	Safe_Release(m_fallback_dsv);
	Safe_Release(m_fallback_depth);

	for (std::unordered_map<DWORD, VertexLayout>::iterator it = m_layouts.begin(); it != m_layouts.end(); ++it)
	{
		Safe_Release(it->second.layout);
		Safe_Release(it->second.shader);
	}
	for (std::unordered_map<unsigned long long, ID3D11BlendState *>::iterator it = m_blend_states.begin(); it != m_blend_states.end(); ++it)
		it->second->Release();
	for (std::unordered_map<unsigned long long, ID3D11DepthStencilState *>::iterator it = m_depth_states.begin(); it != m_depth_states.end(); ++it)
		it->second->Release();
	for (std::unordered_map<unsigned long long, ID3D11RasterizerState *>::iterator it = m_raster_states.begin(); it != m_raster_states.end(); ++it)
		it->second->Release();
	for (std::unordered_map<unsigned long long, ID3D11SamplerState *>::iterator it = m_sampler_states.begin(); it != m_sampler_states.end(); ++it)
		it->second->Release();

	for (std::unordered_map<DWORD, VertexShaderEntry>::iterator it = m_vertex_shaders.begin(); it != m_vertex_shaders.end(); ++it)
	{
		Safe_Release(it->second.shader);
		Safe_Release(it->second.layout);
	}
	for (std::unordered_map<DWORD, ID3D11PixelShader *>::iterator it = m_pixel_shaders.begin(); it != m_pixel_shaders.end(); ++it)
		Safe_Release(it->second);
	Safe_Release(m_vs_shader_cb);
	Safe_Release(m_ps_shader_cb);
	Safe_Release(m_ff_pixel_shader);
	Safe_Release(m_vs_constants);
	Safe_Release(m_ps_constants);
	Safe_Release(m_dynamic_vb);
	Safe_Release(m_dynamic_ib);
	if (m_context)
		m_context->ClearState();
	Safe_Release(m_swap_chain);
	Safe_Release(m_context1);
	Safe_Release(m_context);
	Safe_Release(m_device);
	if (m_cursor)
		DestroyIcon(m_cursor);
	m_d3d->Release();
}

HRESULT Device::Init()
{
	if (!m_window)
		return D3DERR_INVALIDCALL;

	UINT flags = D3D11_CREATE_DEVICE_BGRA_SUPPORT;
	char env[8];
	if (GetEnvironmentVariableA("GENERALSZH_D3D11_DEBUG", env, sizeof(env)) > 0)
		flags |= D3D11_CREATE_DEVICE_DEBUG;

	static const D3D_FEATURE_LEVEL levels[] = { D3D_FEATURE_LEVEL_11_1, D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_1, D3D_FEATURE_LEVEL_10_0 };
	HRESULT hr = D3D11CreateDevice(m_d3d->Get_Adapter(), D3D_DRIVER_TYPE_UNKNOWN, nullptr, flags, levels, 4, D3D11_SDK_VERSION,
		&m_device, &m_feature_level, &m_context);
	if (hr == E_INVALIDARG)
		hr = D3D11CreateDevice(m_d3d->Get_Adapter(), D3D_DRIVER_TYPE_UNKNOWN, nullptr, flags, levels + 1, 3, D3D11_SDK_VERSION,
			&m_device, &m_feature_level, &m_context);
	if (FAILED(hr) && (flags & D3D11_CREATE_DEVICE_DEBUG))
	{
		flags &= ~D3D11_CREATE_DEVICE_DEBUG;
		hr = D3D11CreateDevice(m_d3d->Get_Adapter(), D3D_DRIVER_TYPE_UNKNOWN, nullptr, flags, levels + 1, 3, D3D11_SDK_VERSION,
			&m_device, &m_feature_level, &m_context);
	}
	if (FAILED(hr))
	{
		Log("D3D11CreateDevice failed 0x%08x", (unsigned)hr);
		return hr;
	}
	m_context->QueryInterface(__uuidof(ID3D11DeviceContext1), (void **)&m_context1);
	Log("D3D11 device created, feature level %x", (unsigned)m_feature_level);

	if (m_params.BackBufferWidth == 0 || m_params.BackBufferHeight == 0)
	{
		RECT rect;
		GetClientRect(m_window, &rect);
		m_params.BackBufferWidth = rect.right > 0 ? rect.right : 800;
		m_params.BackBufferHeight = rect.bottom > 0 ? rect.bottom : 600;
	}
	if (m_params.BackBufferFormat == D3DFMT_UNKNOWN)
		m_params.BackBufferFormat = D3DFMT_X8R8G8B8;

	Apply_Window_Mode();
	hr = Create_Swap_Chain();
	if (FAILED(hr))
		return hr;
	hr = Create_Back_Buffer_Views();
	if (FAILED(hr))
		return hr;
	hr = Create_Shaders();
	if (FAILED(hr))
		return hr;

	D3D11_BUFFER_DESC desc;
	memset(&desc, 0, sizeof(desc));
	desc.Usage = D3D11_USAGE_DYNAMIC;
	desc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
	desc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
	desc.ByteWidth = (sizeof(VSConstants) + 15) & ~15u;
	if (FAILED(m_device->CreateBuffer(&desc, nullptr, &m_vs_constants)))
		return E_FAIL;
	desc.ByteWidth = (sizeof(PSConstants) + 15) & ~15u;
	if (FAILED(m_device->CreateBuffer(&desc, nullptr, &m_ps_constants)))
		return E_FAIL;
	desc.ByteWidth = sizeof(m_vs_shader_constants);
	if (FAILED(m_device->CreateBuffer(&desc, nullptr, &m_vs_shader_cb)))
		return E_FAIL;
	desc.ByteWidth = sizeof(m_ps_shader_constants);
	if (FAILED(m_device->CreateBuffer(&desc, nullptr, &m_ps_shader_cb)))
		return E_FAIL;
	desc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
	desc.ByteWidth = m_dynamic_vb_size;
	if (FAILED(m_device->CreateBuffer(&desc, nullptr, &m_dynamic_vb)))
		return E_FAIL;
	desc.BindFlags = D3D11_BIND_INDEX_BUFFER;
	desc.ByteWidth = m_dynamic_ib_size;
	if (FAILED(m_device->CreateBuffer(&desc, nullptr, &m_dynamic_ib)))
		return E_FAIL;

	m_viewport.X = 0;
	m_viewport.Y = 0;
	m_viewport.Width = m_params.BackBufferWidth;
	m_viewport.Height = m_params.BackBufferHeight;
	m_viewport.MinZ = 0.0f;
	m_viewport.MaxZ = 1.0f;
	return D3D_OK;
}

void Device::Apply_Window_Mode()
{
	if (m_params.Windowed)
		return;
	// Fullscreen runs as a borderless window over the whole monitor. The back buffer keeps
	// the game's resolution and DXGI scales it to the monitor.
	HMONITOR monitor = MonitorFromWindow(m_window, MONITOR_DEFAULTTOPRIMARY);
	MONITORINFO info;
	info.cbSize = sizeof(info);
	if (!GetMonitorInfo(monitor, &info))
		return;
	SetWindowLong(m_window, GWL_STYLE, WS_POPUP | WS_VISIBLE);
	SetWindowLong(m_window, GWL_EXSTYLE, 0);
	SetWindowPos(m_window, HWND_TOP, info.rcMonitor.left, info.rcMonitor.top,
		info.rcMonitor.right - info.rcMonitor.left, info.rcMonitor.bottom - info.rcMonitor.top, SWP_FRAMECHANGED | SWP_SHOWWINDOW);
}

HRESULT Device::Create_Swap_Chain()
{
	IDXGIFactory2 * factory = m_d3d->Get_Factory();
	IDXGIFactory5 * factory5 = nullptr;
	if (SUCCEEDED(factory->QueryInterface(__uuidof(IDXGIFactory5), (void **)&factory5)))
	{
		BOOL tearing = FALSE;
		if (SUCCEEDED(factory5->CheckFeatureSupport(DXGI_FEATURE_PRESENT_ALLOW_TEARING, &tearing, sizeof(tearing))))
			m_allow_tearing = tearing != FALSE;
		factory5->Release();
	}

	DXGI_SWAP_CHAIN_DESC1 desc;
	memset(&desc, 0, sizeof(desc));
	desc.Width = m_params.BackBufferWidth;
	desc.Height = m_params.BackBufferHeight;
	desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
	desc.SampleDesc.Count = 1;
	desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
	desc.BufferCount = 2;
	desc.Scaling = DXGI_SCALING_STRETCH;
	desc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
	desc.AlphaMode = DXGI_ALPHA_MODE_IGNORE;
	desc.Flags = m_allow_tearing ? DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING : 0;

	HRESULT hr = factory->CreateSwapChainForHwnd(m_device, m_window, &desc, nullptr, nullptr, &m_swap_chain);
	if (FAILED(hr))
	{
		Log("Flip model swap chain failed 0x%08x, trying blt model", (unsigned)hr);
		m_allow_tearing = false;
		desc.Flags = 0;
		desc.BufferCount = 1;
		desc.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;
		hr = factory->CreateSwapChainForHwnd(m_device, m_window, &desc, nullptr, nullptr, &m_swap_chain);
	}
	if (FAILED(hr))
	{
		Log("CreateSwapChainForHwnd failed 0x%08x", (unsigned)hr);
		return hr;
	}
	factory->MakeWindowAssociation(m_window, DXGI_MWA_NO_ALT_ENTER | DXGI_MWA_NO_WINDOW_CHANGES);
	Log("Swap chain %ux%u, tearing %d", desc.Width, desc.Height, m_allow_tearing ? 1 : 0);
	return D3D_OK;
}

HRESULT Device::Create_Back_Buffer_Views()
{
	ID3D11Texture2D * buffer = nullptr;
	HRESULT hr = m_swap_chain->GetBuffer(0, __uuidof(ID3D11Texture2D), (void **)&buffer);
	if (FAILED(hr))
		return hr;

	// Multisampling renders into a separate multisampled back buffer, resolved at Present.
	m_samples = 1;
	UINT samples = (UINT)m_params.MultiSampleType;
	if (samples >= 2 && samples <= 16)
	{
		UINT color_levels = 0, depth_levels = 0;
		m_device->CheckMultisampleQualityLevels(DXGI_FORMAT_B8G8R8A8_UNORM, samples, &color_levels);
		m_device->CheckMultisampleQualityLevels(DXGI_FORMAT_D24_UNORM_S8_UINT, samples, &depth_levels);
		if (color_levels > 0 && depth_levels > 0)
		{
			D3D11_TEXTURE2D_DESC desc;
			buffer->GetDesc(&desc);
			desc.SampleDesc.Count = samples;
			desc.SampleDesc.Quality = 0;
			desc.Usage = D3D11_USAGE_DEFAULT;
			desc.BindFlags = D3D11_BIND_RENDER_TARGET;
			desc.CPUAccessFlags = 0;
			desc.MiscFlags = 0;
			ID3D11Texture2D * msaa = nullptr;
			if (SUCCEEDED(m_device->CreateTexture2D(&desc, nullptr, &msaa)))
			{
				m_swap_buffer = buffer;
				buffer = msaa;
				m_samples = samples;
			}
		}
		Log("Multisampling %u samples requested, using %u", samples, m_samples);
	}

	ID3D11RenderTargetView * rtv = nullptr;
	hr = m_device->CreateRenderTargetView(buffer, nullptr, &rtv);
	if (FAILED(hr))
	{
		buffer->Release();
		return hr;
	}
	if (!m_back_buffer)
		m_back_buffer = new Surface(this, Surface::KIND_RENDER_TARGET, m_params.BackBufferWidth, m_params.BackBufferHeight, D3DFMT_X8R8G8B8, false);
	m_back_buffer->Set_Views(buffer, rtv, nullptr);

	if (m_params.EnableAutoDepthStencil)
	{
		D3D11_TEXTURE2D_DESC desc;
		memset(&desc, 0, sizeof(desc));
		desc.Width = m_params.BackBufferWidth;
		desc.Height = m_params.BackBufferHeight;
		desc.MipLevels = 1;
		desc.ArraySize = 1;
		desc.Format = DXGI_FORMAT_D24_UNORM_S8_UINT;
		desc.SampleDesc.Count = m_samples;
		desc.Usage = D3D11_USAGE_DEFAULT;
		desc.BindFlags = D3D11_BIND_DEPTH_STENCIL;
		ID3D11Texture2D * depth = nullptr;
		hr = m_device->CreateTexture2D(&desc, nullptr, &depth);
		if (FAILED(hr))
			return hr;
		ID3D11DepthStencilView * dsv = nullptr;
		hr = m_device->CreateDepthStencilView(depth, nullptr, &dsv);
		if (FAILED(hr))
		{
			depth->Release();
			return hr;
		}
		if (!m_auto_depth)
			m_auto_depth = new Surface(this, Surface::KIND_DEPTH_STENCIL, m_params.BackBufferWidth, m_params.BackBufferHeight, m_params.AutoDepthStencilFormat, false);
		m_auto_depth->Set_Views(depth, nullptr, dsv);
	}

	if (!m_render_target)
		m_render_target = m_back_buffer;
	if (!m_depth_stencil)
		m_depth_stencil = m_auto_depth;
	return D3D_OK;
}

void Device::Release_Back_Buffer_Views()
{
	m_context->OMSetRenderTargets(0, nullptr, nullptr);
	if (m_back_buffer)
		m_back_buffer->Release_Views();
	if (m_auto_depth)
		m_auto_depth->Release_Views();
	Release_Gamma_Targets();
	Safe_Release(m_swap_buffer);
	Safe_Release(m_fallback_dsv);
	Safe_Release(m_fallback_depth);
	m_fallback_width = m_fallback_height = 0;
}

// The depth view to bind with the current render target. D3D11 needs both to have the same sample
// count and the depth buffer to be at least as large, so a single sample render texture paired
// with the multisampled auto depth buffer gets a single sample depth buffer of its own.
ID3D11DepthStencilView * Device::Current_DSV()
{
	if (!m_depth_stencil)
		return nullptr;
	ID3D11DepthStencilView * dsv = m_depth_stencil->Get_DSV();
	if (!dsv || !m_render_target)
		return dsv;
	UINT rt_samples = m_render_target == m_back_buffer ? m_samples : 1;
	UINT depth_samples = m_depth_stencil == m_auto_depth ? m_samples : 1;
	UINT width = m_render_target->Get_Width();
	UINT height = m_render_target->Get_Height();
	if (rt_samples == depth_samples)
		return (m_depth_stencil->Get_Width() < width || m_depth_stencil->Get_Height() < height) ? nullptr : dsv;
	if (rt_samples != 1 || m_depth_stencil != m_auto_depth)
		return nullptr;

	if (!m_fallback_dsv || m_fallback_width < width || m_fallback_height < height)
	{
		Safe_Release(m_fallback_dsv);
		Safe_Release(m_fallback_depth);
		UINT w = width > m_params.BackBufferWidth ? width : m_params.BackBufferWidth;
		UINT h = height > m_params.BackBufferHeight ? height : m_params.BackBufferHeight;
		D3D11_TEXTURE2D_DESC desc;
		memset(&desc, 0, sizeof(desc));
		desc.Width = w;
		desc.Height = h;
		desc.MipLevels = 1;
		desc.ArraySize = 1;
		desc.Format = DXGI_FORMAT_D24_UNORM_S8_UINT;
		desc.SampleDesc.Count = 1;
		desc.Usage = D3D11_USAGE_DEFAULT;
		desc.BindFlags = D3D11_BIND_DEPTH_STENCIL;
		if (FAILED(m_device->CreateTexture2D(&desc, nullptr, &m_fallback_depth))
			|| FAILED(m_device->CreateDepthStencilView(m_fallback_depth, nullptr, &m_fallback_dsv)))
		{
			Safe_Release(m_fallback_dsv);
			Safe_Release(m_fallback_depth);
			return nullptr;
		}
		m_fallback_width = w;
		m_fallback_height = h;
	}
	return m_fallback_dsv;
}

HRESULT Device::Create_Shaders()
{
	HRESULT hr = Compile_Fixed_Function_Pixel_Shader(m_device, &m_ff_pixel_shader);
	if (FAILED(hr))
		Log("Fixed function pixel shader failed 0x%08x", (unsigned)hr);
	return hr;
}

bool Device::Supports_Format(DXGI_FORMAT format, UINT support) const
{
	UINT value = 0;
	if (FAILED(m_device->CheckFormatSupport(format, &value)))
		return false;
	return (value & support) == support;
}

void Device::On_Texture_Released(BaseTexture * texture)
{
	if (texture->Is_Tracked())
	{
		for (size_t i = 0; i < m_cpu_textures.size(); ++i)
		{
			if (m_cpu_textures[i] == texture)
			{
				m_cpu_textures[i] = m_cpu_textures.back();
				m_cpu_textures.pop_back();
				break;
			}
		}
	}
}

void Device::On_Surface_Released(Surface * surface)
{
	if (m_render_target == surface)
		m_render_target = m_back_buffer;
	if (m_depth_stencil == surface)
		m_depth_stencil = m_auto_depth;
}

void Device::Track_Cpu_Texture(BaseTexture * texture)
{
	texture->Set_Tracked(true);
	m_cpu_textures.push_back(texture);
}

// ---------------------------------------------------------------------------
// IUnknown
// ---------------------------------------------------------------------------

STDMETHODIMP Device::QueryInterface(REFIID riid, void ** ppvObj)
{
	if (riid == IID_IUnknown || riid == IID_IDirect3DDevice8)
	{
		AddRef();
		*ppvObj = this;
		return S_OK;
	}
	*ppvObj = nullptr;
	return E_NOINTERFACE;
}

STDMETHODIMP_(ULONG) Device::AddRef()
{
	return InterlockedIncrement(&m_refs);
}

STDMETHODIMP_(ULONG) Device::Release()
{
	ULONG refs = InterlockedDecrement(&m_refs);
	if (refs == 0)
		delete this;
	return refs;
}

// ---------------------------------------------------------------------------
// Device queries
// ---------------------------------------------------------------------------

STDMETHODIMP Device::TestCooperativeLevel()
{
	// A D3D11 device is never lost the way a D3D8 device is on Alt-Tab.
	return D3D_OK;
}

STDMETHODIMP_(UINT) Device::GetAvailableTextureMem()
{
	return 1536u * 1024u * 1024u;
}

STDMETHODIMP Device::ResourceManagerDiscardBytes(DWORD)
{
	return D3D_OK;
}

STDMETHODIMP Device::GetDirect3D(IDirect3D8 ** ppD3D8)
{
	if (!ppD3D8)
		return D3DERR_INVALIDCALL;
	m_d3d->AddRef();
	*ppD3D8 = m_d3d;
	return D3D_OK;
}

STDMETHODIMP Device::GetDeviceCaps(D3DCAPS8 * pCaps)
{
	if (!pCaps)
		return D3DERR_INVALIDCALL;
	Direct3D::Fill_Caps(*pCaps);
	return D3D_OK;
}

STDMETHODIMP Device::GetDisplayMode(D3DDISPLAYMODE * pMode)
{
	if (!pMode)
		return D3DERR_INVALIDCALL;
	pMode->Width = m_params.BackBufferWidth;
	pMode->Height = m_params.BackBufferHeight;
	pMode->RefreshRate = m_params.FullScreen_RefreshRateInHz;
	pMode->Format = D3DFMT_X8R8G8B8;
	return D3D_OK;
}

STDMETHODIMP Device::GetCreationParameters(D3DDEVICE_CREATION_PARAMETERS * pParameters)
{
	if (!pParameters)
		return D3DERR_INVALIDCALL;
	pParameters->AdapterOrdinal = 0;
	pParameters->DeviceType = D3DDEVTYPE_HAL;
	pParameters->hFocusWindow = m_window;
	pParameters->BehaviorFlags = m_behavior;
	return D3D_OK;
}

// ---------------------------------------------------------------------------
// Cursor
// ---------------------------------------------------------------------------

STDMETHODIMP Device::SetCursorProperties(UINT XHotSpot, UINT YHotSpot, IDirect3DSurface8 * pCursorBitmap)
{
	if (!pCursorBitmap)
		return D3DERR_INVALIDCALL;
	D3DSURFACE_DESC desc;
	pCursorBitmap->GetDesc(&desc);
	if (desc.Format != D3DFMT_A8R8G8B8 && desc.Format != D3DFMT_X8R8G8B8)
		return D3DERR_INVALIDCALL;
	D3DLOCKED_RECT locked;
	if (FAILED(pCursorBitmap->LockRect(&locked, nullptr, D3DLOCK_READONLY)))
		return D3DERR_INVALIDCALL;

	BITMAPV5HEADER header;
	memset(&header, 0, sizeof(header));
	header.bV5Size = sizeof(header);
	header.bV5Width = desc.Width;
	header.bV5Height = -(LONG)desc.Height;
	header.bV5Planes = 1;
	header.bV5BitCount = 32;
	header.bV5Compression = BI_BITFIELDS;
	header.bV5RedMask = 0x00ff0000;
	header.bV5GreenMask = 0x0000ff00;
	header.bV5BlueMask = 0x000000ff;
	header.bV5AlphaMask = 0xff000000;
	void * bits = nullptr;
	HDC dc = GetDC(nullptr);
	HBITMAP color = CreateDIBSection(dc, (BITMAPINFO *)&header, DIB_RGB_COLORS, &bits, nullptr, 0);
	ReleaseDC(nullptr, dc);
	if (color && bits)
	{
		for (UINT y = 0; y < desc.Height; ++y)
		{
			const DWORD * src = (const DWORD *)((const BYTE *)locked.pBits + y * locked.Pitch);
			DWORD * dst = (DWORD *)bits + y * desc.Width;
			for (UINT x = 0; x < desc.Width; ++x)
				dst[x] = desc.Format == D3DFMT_X8R8G8B8 ? (src[x] | 0xff000000) : src[x];
		}
	}
	pCursorBitmap->UnlockRect();
	HBITMAP mask = CreateBitmap(desc.Width, desc.Height, 1, 1, nullptr);
	ICONINFO icon;
	icon.fIcon = FALSE;
	icon.xHotspot = XHotSpot;
	icon.yHotspot = YHotSpot;
	icon.hbmMask = mask;
	icon.hbmColor = color;
	HCURSOR cursor = CreateIconIndirect(&icon);
	if (color)
		DeleteObject(color);
	if (mask)
		DeleteObject(mask);
	if (!cursor)
		return D3DERR_INVALIDCALL;
	if (m_cursor)
		DestroyIcon(m_cursor);
	m_cursor = cursor;
	SetCursor(m_cursor);
	return D3D_OK;
}

STDMETHODIMP_(void) Device::SetCursorPosition(UINT, UINT, DWORD)
{
}

STDMETHODIMP_(BOOL) Device::ShowCursor(BOOL bShow)
{
	static BOOL visible = FALSE;
	BOOL previous = visible;
	visible = bShow;
	SetCursor(bShow ? m_cursor : nullptr);
	return previous;
}

// ---------------------------------------------------------------------------
// Swap chain
// ---------------------------------------------------------------------------

STDMETHODIMP Device::CreateAdditionalSwapChain(D3DPRESENT_PARAMETERS *, IDirect3DSwapChain8 **)
{
	return D3DERR_NOTAVAILABLE;
}

STDMETHODIMP Device::Reset(D3DPRESENT_PARAMETERS * pPresentationParameters)
{
	if (!pPresentationParameters)
		return D3DERR_INVALIDCALL;
	m_params = *pPresentationParameters;
	if (m_params.BackBufferWidth == 0 || m_params.BackBufferHeight == 0)
	{
		RECT rect;
		GetClientRect(m_window, &rect);
		m_params.BackBufferWidth = rect.right > 0 ? rect.right : 800;
		m_params.BackBufferHeight = rect.bottom > 0 ? rect.bottom : 600;
	}

	if (m_render_target && m_render_target != m_back_buffer)
		m_render_target->Release();
	if (m_depth_stencil && m_depth_stencil != m_auto_depth)
		m_depth_stencil->Release();
	m_render_target = nullptr;
	m_depth_stencil = nullptr;

	Release_Back_Buffer_Views();
	m_context->ClearState();
	m_context->Flush();
	Apply_Window_Mode();

	HRESULT hr = m_swap_chain->ResizeBuffers(0, m_params.BackBufferWidth, m_params.BackBufferHeight, DXGI_FORMAT_UNKNOWN,
		m_allow_tearing ? DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING : 0);
	if (FAILED(hr))
	{
		Log("ResizeBuffers failed 0x%08x", (unsigned)hr);
		return D3DERR_INVALIDCALL;
	}
	// The back buffer surface object keeps its identity; only its size and views change.
	if (m_back_buffer)
	{
		m_back_buffer->Release();
		m_back_buffer = nullptr;
	}
	if (m_auto_depth)
	{
		m_auto_depth->Release();
		m_auto_depth = nullptr;
	}
	hr = Create_Back_Buffer_Views();
	if (FAILED(hr))
		return D3DERR_INVALIDCALL;

	m_viewport.X = 0;
	m_viewport.Y = 0;
	m_viewport.Width = m_params.BackBufferWidth;
	m_viewport.Height = m_params.BackBufferHeight;
	m_viewport.MinZ = 0.0f;
	m_viewport.MaxZ = 1.0f;
	Log("Reset to %ux%u windowed %d", m_params.BackBufferWidth, m_params.BackBufferHeight, m_params.Windowed ? 1 : 0);
	return D3D_OK;
}

STDMETHODIMP Device::Present(CONST RECT *, CONST RECT *, HWND, CONST RGNDATA *)
{
	UINT sync = m_params.FullScreen_PresentationInterval == D3DPRESENT_INTERVAL_IMMEDIATE ? 0 : 1;
	bool presented_gamma = m_gamma_active && Apply_Gamma();
	if (!presented_gamma && m_swap_buffer && m_back_buffer && m_back_buffer->Get_Resource())
		m_context->ResolveSubresource(m_swap_buffer, 0, m_back_buffer->Get_Resource(), 0, DXGI_FORMAT_B8G8R8A8_UNORM);
	UINT flags = (sync == 0 && m_allow_tearing) ? DXGI_PRESENT_ALLOW_TEARING : 0;
	HRESULT hr = m_swap_chain->Present(sync, flags);
	if (FAILED(hr))
		Log("Present failed 0x%08x", (unsigned)hr);

	++m_frame;
	// Free CPU copies of textures the game stopped locking, to keep the 32 bit address space free.
	if ((m_frame & 63) == 0)
	{
		for (size_t i = 0; i < m_cpu_textures.size();)
		{
			BaseTexture * texture = m_cpu_textures[i];
			if (texture->Get_Last_Lock_Frame() + 120 < m_frame && !texture->Trim_Cpu())
			{
				texture->Set_Tracked(false);
				m_cpu_textures[i] = m_cpu_textures.back();
				m_cpu_textures.pop_back();
				continue;
			}
			++i;
		}
	}
	return D3D_OK;
}

STDMETHODIMP Device::GetBackBuffer(UINT, D3DBACKBUFFER_TYPE, IDirect3DSurface8 ** ppBackBuffer)
{
	if (!ppBackBuffer)
		return D3DERR_INVALIDCALL;
	m_back_buffer->AddRef();
	*ppBackBuffer = m_back_buffer;
	return D3D_OK;
}

STDMETHODIMP Device::GetRasterStatus(D3DRASTER_STATUS * pRasterStatus)
{
	if (!pRasterStatus)
		return D3DERR_INVALIDCALL;
	pRasterStatus->InVBlank = FALSE;
	pRasterStatus->ScanLine = 0;
	return D3D_OK;
}

STDMETHODIMP_(void) Device::SetGammaRamp(DWORD, CONST D3DGAMMARAMP * pRamp)
{
	if (!pRamp)
		return;
	m_gamma = *pRamp;
	m_gamma_dirty = true;
	m_gamma_active = false;
	for (int i = 0; i < 256 && !m_gamma_active; ++i)
	{
		int identity = i * 257;
		if (abs((int)m_gamma.red[i] - identity) > 256 || abs((int)m_gamma.green[i] - identity) > 256 || abs((int)m_gamma.blue[i] - identity) > 256)
			m_gamma_active = true;
	}
}

void Device::Release_Gamma_Targets()
{
	Safe_Release(m_gamma_scene_srv);
	Safe_Release(m_gamma_scene);
	Safe_Release(m_swap_rtv);
}

// Draws the finished frame into the swap chain buffer through the gamma ramp.
bool Device::Apply_Gamma()
{
	if (m_gamma_failed || !m_back_buffer || !m_back_buffer->Get_Resource())
		return false;
	if (!m_gamma_vs || !m_gamma_ps)
	{
		if (FAILED(Compile_Gamma_Shaders(m_device, &m_gamma_vs, &m_gamma_ps)))
		{
			m_gamma_failed = true;
			return false;
		}
	}
	if (!m_gamma_ramp)
	{
		D3D11_TEXTURE2D_DESC desc;
		memset(&desc, 0, sizeof(desc));
		desc.Width = 256;
		desc.Height = 1;
		desc.MipLevels = 1;
		desc.ArraySize = 1;
		desc.Format = DXGI_FORMAT_R16G16B16A16_UNORM;
		desc.SampleDesc.Count = 1;
		desc.Usage = D3D11_USAGE_DEFAULT;
		desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
		if (FAILED(m_device->CreateTexture2D(&desc, nullptr, &m_gamma_ramp))
			|| FAILED(m_device->CreateShaderResourceView(m_gamma_ramp, nullptr, &m_gamma_ramp_srv)))
		{
			m_gamma_failed = true;
			return false;
		}
		m_gamma_dirty = true;
	}
	if (m_gamma_dirty)
	{
		WORD texels[256 * 4];
		for (int i = 0; i < 256; ++i)
		{
			texels[i * 4 + 0] = m_gamma.red[i];
			texels[i * 4 + 1] = m_gamma.green[i];
			texels[i * 4 + 2] = m_gamma.blue[i];
			texels[i * 4 + 3] = 0xffff;
		}
		m_context->UpdateSubresource(m_gamma_ramp, 0, nullptr, texels, sizeof(texels), 0);
		m_gamma_dirty = false;
	}

	ID3D11Texture2D * back = m_back_buffer->Get_Resource();
	D3D11_TEXTURE2D_DESC back_desc;
	back->GetDesc(&back_desc);
	if (m_gamma_scene)
	{
		D3D11_TEXTURE2D_DESC scene_desc;
		m_gamma_scene->GetDesc(&scene_desc);
		if (scene_desc.Width != back_desc.Width || scene_desc.Height != back_desc.Height)
			Release_Gamma_Targets();
	}
	if (!m_gamma_scene)
	{
		D3D11_TEXTURE2D_DESC desc = back_desc;
		desc.SampleDesc.Count = 1;
		desc.SampleDesc.Quality = 0;
		desc.Usage = D3D11_USAGE_DEFAULT;
		desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
		desc.CPUAccessFlags = 0;
		desc.MiscFlags = 0;
		if (FAILED(m_device->CreateTexture2D(&desc, nullptr, &m_gamma_scene))
			|| FAILED(m_device->CreateShaderResourceView(m_gamma_scene, nullptr, &m_gamma_scene_srv)))
		{
			Release_Gamma_Targets();
			m_gamma_failed = true;
			return false;
		}
	}

	ID3D11RenderTargetView * target = nullptr;
	if (m_swap_buffer)
	{
		if (!m_swap_rtv && FAILED(m_device->CreateRenderTargetView(m_swap_buffer, nullptr, &m_swap_rtv)))
			return false;
		target = m_swap_rtv;
		m_context->ResolveSubresource(m_gamma_scene, 0, back, 0, back_desc.Format);
	}
	else
	{
		target = m_back_buffer->Get_RTV();
		m_context->CopyResource(m_gamma_scene, back);
	}
	if (!target)
		return false;

	// Every draw binds its own state again, so this pass leaves nothing to restore.
	m_context->OMSetRenderTargets(1, &target, nullptr);
	D3D11_VIEWPORT vp = { 0.0f, 0.0f, (float)back_desc.Width, (float)back_desc.Height, 0.0f, 1.0f };
	m_context->RSSetViewports(1, &vp);
	m_context->RSSetState(nullptr);
	m_context->OMSetBlendState(nullptr, nullptr, 0xffffffff);
	m_context->OMSetDepthStencilState(nullptr, 0);
	m_context->IASetInputLayout(nullptr);
	m_context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
	m_context->VSSetShader(m_gamma_vs, nullptr, 0);
	m_context->PSSetShader(m_gamma_ps, nullptr, 0);
	ID3D11ShaderResourceView * views[2] = { m_gamma_scene_srv, m_gamma_ramp_srv };
	m_context->PSSetShaderResources(0, 2, views);
	m_context->Draw(3, 0);
	ID3D11ShaderResourceView * no_views[2] = { nullptr, nullptr };
	m_context->PSSetShaderResources(0, 2, no_views);
	return true;
}

STDMETHODIMP_(void) Device::GetGammaRamp(D3DGAMMARAMP * pRamp)
{
	if (pRamp)
		*pRamp = m_gamma;
}

// ---------------------------------------------------------------------------
// Resource creation
// ---------------------------------------------------------------------------

STDMETHODIMP Device::CreateTexture(UINT Width, UINT Height, UINT Levels, DWORD Usage, D3DFORMAT Format, D3DPOOL Pool, IDirect3DTexture8 ** ppTexture)
{
	if (!ppTexture)
		return D3DERR_INVALIDCALL;
	*ppTexture = nullptr;
	BaseTexture * texture = new BaseTexture(this, Width, Height, Levels, Usage, Format, Pool, false);
	HRESULT hr = texture->Create();
	if (FAILED(hr))
	{
		texture->Release();
		return hr;
	}
	*ppTexture = texture;
	return D3D_OK;
}

STDMETHODIMP Device::CreateVolumeTexture(UINT, UINT, UINT, UINT, DWORD, D3DFORMAT, D3DPOOL, IDirect3DVolumeTexture8 ** ppVolumeTexture)
{
	if (ppVolumeTexture)
		*ppVolumeTexture = nullptr;
	return D3DERR_NOTAVAILABLE;
}

STDMETHODIMP Device::CreateCubeTexture(UINT EdgeLength, UINT Levels, DWORD Usage, D3DFORMAT Format, D3DPOOL Pool, IDirect3DCubeTexture8 ** ppCubeTexture)
{
	if (!ppCubeTexture)
		return D3DERR_INVALIDCALL;
	*ppCubeTexture = nullptr;
	BaseTexture * texture = new BaseTexture(this, EdgeLength, EdgeLength, Levels, Usage, Format, Pool, true);
	HRESULT hr = texture->Create();
	if (FAILED(hr))
	{
		texture->Release();
		return hr;
	}
	*ppCubeTexture = texture->Get_Cube_Interface();
	return D3D_OK;
}

STDMETHODIMP Device::CreateVertexBuffer(UINT Length, DWORD Usage, DWORD FVF, D3DPOOL Pool, IDirect3DVertexBuffer8 ** ppVertexBuffer)
{
	if (!ppVertexBuffer || Length == 0)
		return D3DERR_INVALIDCALL;
	*ppVertexBuffer = nullptr;
	VertexBuffer * buffer = new VertexBuffer(this, Length, Usage, FVF, Pool);
	HRESULT hr = buffer->Create();
	if (FAILED(hr))
	{
		buffer->Release();
		return hr;
	}
	*ppVertexBuffer = buffer;
	return D3D_OK;
}

STDMETHODIMP Device::CreateIndexBuffer(UINT Length, DWORD Usage, D3DFORMAT Format, D3DPOOL Pool, IDirect3DIndexBuffer8 ** ppIndexBuffer)
{
	if (!ppIndexBuffer || Length == 0)
		return D3DERR_INVALIDCALL;
	*ppIndexBuffer = nullptr;
	IndexBuffer * buffer = new IndexBuffer(this, Length, Usage, Format, Pool);
	HRESULT hr = buffer->Create();
	if (FAILED(hr))
	{
		buffer->Release();
		return hr;
	}
	*ppIndexBuffer = buffer;
	return D3D_OK;
}

STDMETHODIMP Device::CreateRenderTarget(UINT Width, UINT Height, D3DFORMAT Format, D3DMULTISAMPLE_TYPE, BOOL, IDirect3DSurface8 ** ppSurface)
{
	if (!ppSurface)
		return D3DERR_INVALIDCALL;
	*ppSurface = nullptr;
	D3D11_TEXTURE2D_DESC desc;
	memset(&desc, 0, sizeof(desc));
	desc.Width = Width;
	desc.Height = Height;
	desc.MipLevels = 1;
	desc.ArraySize = 1;
	desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
	desc.SampleDesc.Count = 1;
	desc.Usage = D3D11_USAGE_DEFAULT;
	desc.BindFlags = D3D11_BIND_RENDER_TARGET;
	ID3D11Texture2D * texture = nullptr;
	if (FAILED(m_device->CreateTexture2D(&desc, nullptr, &texture)))
		return D3DERR_OUTOFVIDEOMEMORY;
	ID3D11RenderTargetView * rtv = nullptr;
	if (FAILED(m_device->CreateRenderTargetView(texture, nullptr, &rtv)))
	{
		texture->Release();
		return D3DERR_OUTOFVIDEOMEMORY;
	}
	Surface * surface = new Surface(this, Surface::KIND_RENDER_TARGET, Width, Height, Format);
	surface->Set_Views(texture, rtv, nullptr);
	*ppSurface = surface;
	return D3D_OK;
}

STDMETHODIMP Device::CreateDepthStencilSurface(UINT Width, UINT Height, D3DFORMAT Format, D3DMULTISAMPLE_TYPE, IDirect3DSurface8 ** ppSurface)
{
	if (!ppSurface)
		return D3DERR_INVALIDCALL;
	*ppSurface = nullptr;
	D3D11_TEXTURE2D_DESC desc;
	memset(&desc, 0, sizeof(desc));
	desc.Width = Width;
	desc.Height = Height;
	desc.MipLevels = 1;
	desc.ArraySize = 1;
	desc.Format = DXGI_FORMAT_D24_UNORM_S8_UINT;
	desc.SampleDesc.Count = 1;
	desc.Usage = D3D11_USAGE_DEFAULT;
	desc.BindFlags = D3D11_BIND_DEPTH_STENCIL;
	ID3D11Texture2D * texture = nullptr;
	if (FAILED(m_device->CreateTexture2D(&desc, nullptr, &texture)))
		return D3DERR_OUTOFVIDEOMEMORY;
	ID3D11DepthStencilView * dsv = nullptr;
	if (FAILED(m_device->CreateDepthStencilView(texture, nullptr, &dsv)))
	{
		texture->Release();
		return D3DERR_OUTOFVIDEOMEMORY;
	}
	Surface * surface = new Surface(this, Surface::KIND_DEPTH_STENCIL, Width, Height, Format);
	surface->Set_Views(texture, nullptr, dsv);
	*ppSurface = surface;
	return D3D_OK;
}

STDMETHODIMP Device::CreateImageSurface(UINT Width, UINT Height, D3DFORMAT Format, IDirect3DSurface8 ** ppSurface)
{
	if (!ppSurface)
		return D3DERR_INVALIDCALL;
	FormatInfo info;
	if (!Get_Format_Info(Format, info))
		return D3DERR_INVALIDCALL;
	*ppSurface = new Surface(this, Surface::KIND_SYSTEM_MEMORY, Width, Height, Format);
	return D3D_OK;
}

STDMETHODIMP Device::CopyRects(IDirect3DSurface8 * pSourceSurface, CONST RECT * pSourceRectsArray, UINT cRects, IDirect3DSurface8 * pDestinationSurface, CONST POINT * pDestPointsArray)
{
	if (!pSourceSurface || !pDestinationSurface)
		return D3DERR_INVALIDCALL;
	D3DSURFACE_DESC src_desc, dst_desc;
	pSourceSurface->GetDesc(&src_desc);
	pDestinationSurface->GetDesc(&dst_desc);
	if (src_desc.Format != dst_desc.Format)
		return D3DERR_INVALIDCALL;

	D3DLOCKED_RECT src_lock, dst_lock;
	if (FAILED(pSourceSurface->LockRect(&src_lock, nullptr, D3DLOCK_READONLY)))
		return D3DERR_INVALIDCALL;
	if (FAILED(pDestinationSurface->LockRect(&dst_lock, nullptr, 0)))
	{
		pSourceSurface->UnlockRect();
		return D3DERR_INVALIDCALL;
	}

	FormatInfo info;
	Get_Format_Info(src_desc.Format, info);
	RECT full = { 0, 0, (LONG)src_desc.Width, (LONG)src_desc.Height };
	UINT count = cRects ? cRects : 1;
	for (UINT r = 0; r < count; ++r)
	{
		RECT rect = pSourceRectsArray ? pSourceRectsArray[r] : full;
		POINT point = { rect.left, rect.top };
		if (pDestPointsArray)
			point = pDestPointsArray[r];
		if (info.block_bytes)
		{
			UINT rows = (rect.bottom - rect.top + 3) / 4;
			UINT bytes = ((rect.right - rect.left + 3) / 4) * info.block_bytes;
			for (UINT y = 0; y < rows; ++y)
				memcpy((BYTE *)dst_lock.pBits + (point.y / 4 + y) * dst_lock.Pitch + (point.x / 4) * info.block_bytes,
					(const BYTE *)src_lock.pBits + (rect.top / 4 + y) * src_lock.Pitch + (rect.left / 4) * info.block_bytes, bytes);
		}
		else
		{
			UINT bpp = info.bytes_per_pixel;
			UINT bytes = (rect.right - rect.left) * bpp;
			for (LONG y = 0; y < rect.bottom - rect.top; ++y)
				memcpy((BYTE *)dst_lock.pBits + (point.y + y) * dst_lock.Pitch + point.x * bpp,
					(const BYTE *)src_lock.pBits + (rect.top + y) * src_lock.Pitch + rect.left * bpp, bytes);
		}
	}
	pDestinationSurface->UnlockRect();
	pSourceSurface->UnlockRect();
	return D3D_OK;
}

STDMETHODIMP Device::UpdateTexture(IDirect3DBaseTexture8 * pSourceTexture, IDirect3DBaseTexture8 * pDestinationTexture)
{
	BaseTexture * src = Get_Base_Texture(pSourceTexture);
	BaseTexture * dst = Get_Base_Texture(pDestinationTexture);
	if (!src || !dst || src->Get_Format() != dst->Get_Format())
		return D3DERR_INVALIDCALL;
	UINT levels = src->GetLevelCount() < dst->GetLevelCount() ? src->GetLevelCount() : dst->GetLevelCount();
	UINT faces = dst->Is_Cube() ? 6 : 1;
	for (UINT f = 0; f < faces; ++f)
	{
		for (UINT l = 0; l < levels; ++l)
		{
			UINT src_sub = f * src->GetLevelCount() + l;
			UINT dst_sub = f * dst->GetLevelCount() + l;
			D3DLOCKED_RECT src_lock, dst_lock;
			if (FAILED(src->Lock_Subresource(src_sub, &src_lock, nullptr, D3DLOCK_READONLY)))
				continue;
			if (SUCCEEDED(dst->Lock_Subresource(dst_sub, &dst_lock, nullptr, D3DLOCK_DISCARD)))
			{
				UINT rows = Get_Row_Count(dst->Get_Format(), dst->Level_Height(l));
				UINT pitch = Get_Row_Pitch(dst->Get_Format(), dst->Level_Width(l));
				for (UINT y = 0; y < rows; ++y)
					memcpy((BYTE *)dst_lock.pBits + y * dst_lock.Pitch, (const BYTE *)src_lock.pBits + y * src_lock.Pitch, pitch);
				dst->Unlock_Subresource(dst_sub);
			}
			src->Unlock_Subresource(src_sub);
		}
	}
	return D3D_OK;
}

STDMETHODIMP Device::GetFrontBuffer(IDirect3DSurface8 * pDestSurface)
{
	if (!pDestSurface || !m_back_buffer->Read_Back_Render_Target())
		return D3DERR_INVALIDCALL;
	D3DSURFACE_DESC desc;
	pDestSurface->GetDesc(&desc);
	D3DLOCKED_RECT lock;
	if (FAILED(pDestSurface->LockRect(&lock, nullptr, 0)))
		return D3DERR_INVALIDCALL;
	UINT width = desc.Width < m_back_buffer->Get_Width() ? desc.Width : m_back_buffer->Get_Width();
	UINT height = desc.Height < m_back_buffer->Get_Height() ? desc.Height : m_back_buffer->Get_Height();
	std::vector<BYTE> & src = m_back_buffer->Cpu_Data();
	for (UINT y = 0; y < height; ++y)
	{
		DWORD * d = (DWORD *)((BYTE *)lock.pBits + y * lock.Pitch);
		const DWORD * s = (const DWORD *)&src[y * m_back_buffer->Get_Width() * 4];
		for (UINT x = 0; x < width; ++x)
			d[x] = s[x] | 0xff000000;
	}
	pDestSurface->UnlockRect();
	return D3D_OK;
}

// ---------------------------------------------------------------------------
// Render targets and scenes
// ---------------------------------------------------------------------------

STDMETHODIMP Device::SetRenderTarget(IDirect3DSurface8 * pRenderTarget, IDirect3DSurface8 * pNewZStencil)
{
	if (pRenderTarget)
	{
		Surface * rt = static_cast<Surface *>(pRenderTarget);
		if (rt != m_render_target)
		{
			if (rt != m_back_buffer)
				rt->AddRef();
			if (m_render_target && m_render_target != m_back_buffer)
				m_render_target->Release();
			m_render_target = rt;
		}
		m_viewport.X = 0;
		m_viewport.Y = 0;
		m_viewport.Width = rt->Get_Width();
		m_viewport.Height = rt->Get_Height();
		m_viewport.MinZ = 0.0f;
		m_viewport.MaxZ = 1.0f;
	}
	Surface * ds = static_cast<Surface *>(pNewZStencil);
	if (ds != m_depth_stencil)
	{
		if (ds && ds != m_auto_depth)
			ds->AddRef();
		if (m_depth_stencil && m_depth_stencil != m_auto_depth)
			m_depth_stencil->Release();
		m_depth_stencil = ds;
	}
	return D3D_OK;
}

STDMETHODIMP Device::GetRenderTarget(IDirect3DSurface8 ** ppRenderTarget)
{
	if (!ppRenderTarget)
		return D3DERR_INVALIDCALL;
	m_render_target->AddRef();
	*ppRenderTarget = m_render_target;
	return D3D_OK;
}

STDMETHODIMP Device::GetDepthStencilSurface(IDirect3DSurface8 ** ppZStencilSurface)
{
	if (!ppZStencilSurface)
		return D3DERR_INVALIDCALL;
	*ppZStencilSurface = m_depth_stencil;
	if (!m_depth_stencil)
		return D3DERR_NOTFOUND;
	m_depth_stencil->AddRef();
	return D3D_OK;
}

STDMETHODIMP Device::BeginScene()
{
	m_in_scene = true;
	return D3D_OK;
}

STDMETHODIMP Device::EndScene()
{
	m_in_scene = false;
	return D3D_OK;
}

void Device::Bind_Targets()
{
	ID3D11RenderTargetView * rtv = m_render_target ? m_render_target->Get_RTV() : nullptr;
	ID3D11DepthStencilView * dsv = Current_DSV();
	m_context->OMSetRenderTargets(1, &rtv, dsv);

	D3D11_VIEWPORT vp;
	vp.TopLeftX = (float)m_viewport.X;
	vp.TopLeftY = (float)m_viewport.Y;
	vp.Width = (float)m_viewport.Width;
	vp.Height = (float)m_viewport.Height;
	vp.MinDepth = m_viewport.MinZ;
	vp.MaxDepth = m_viewport.MaxZ;
	m_context->RSSetViewports(1, &vp);
}

STDMETHODIMP Device::Clear(DWORD Count, CONST D3DRECT * pRects, DWORD Flags, D3DCOLOR Color, float Z, DWORD Stencil)
{
	Bind_Targets();
	if ((Flags & D3DCLEAR_TARGET) && m_render_target && m_render_target->Get_RTV())
	{
		float color[4];
		Color_To_Float4(Color, color);
		bool full = Count == 0 && m_viewport.X == 0 && m_viewport.Y == 0
			&& m_viewport.Width >= m_render_target->Get_Width() && m_viewport.Height >= m_render_target->Get_Height();
		if (full || !m_context1)
		{
			m_context->ClearRenderTargetView(m_render_target->Get_RTV(), color);
		}
		else
		{
			D3D11_RECT viewport_rect = { (LONG)m_viewport.X, (LONG)m_viewport.Y, (LONG)(m_viewport.X + m_viewport.Width), (LONG)(m_viewport.Y + m_viewport.Height) };
			if (Count == 0 || !pRects)
			{
				m_context1->ClearView(m_render_target->Get_RTV(), color, &viewport_rect, 1);
			}
			else
			{
				std::vector<D3D11_RECT> rects(Count);
				for (DWORD i = 0; i < Count; ++i)
				{
					rects[i].left = pRects[i].x1 > viewport_rect.left ? pRects[i].x1 : viewport_rect.left;
					rects[i].top = pRects[i].y1 > viewport_rect.top ? pRects[i].y1 : viewport_rect.top;
					rects[i].right = pRects[i].x2 < viewport_rect.right ? pRects[i].x2 : viewport_rect.right;
					rects[i].bottom = pRects[i].y2 < viewport_rect.bottom ? pRects[i].y2 : viewport_rect.bottom;
				}
				m_context1->ClearView(m_render_target->Get_RTV(), color, &rects[0], Count);
			}
		}
	}
	ID3D11DepthStencilView * dsv = Current_DSV();
	if ((Flags & (D3DCLEAR_ZBUFFER | D3DCLEAR_STENCIL)) && dsv)
	{
		UINT clear = 0;
		if (Flags & D3DCLEAR_ZBUFFER)
			clear |= D3D11_CLEAR_DEPTH;
		if (Flags & D3DCLEAR_STENCIL)
			clear |= D3D11_CLEAR_STENCIL;
		m_context->ClearDepthStencilView(dsv, clear, Z, (UINT8)Stencil);
	}
	return D3D_OK;
}

// ---------------------------------------------------------------------------
// Fixed function state
// ---------------------------------------------------------------------------

STDMETHODIMP Device::SetTransform(D3DTRANSFORMSTATETYPE State, CONST D3DMATRIX * pMatrix)
{
	if (!pMatrix)
		return D3DERR_INVALIDCALL;
	if (State == D3DTS_WORLD)
		m_world = *pMatrix;
	else if (State == D3DTS_VIEW)
		m_view = *pMatrix;
	else if (State == D3DTS_PROJECTION)
		m_projection = *pMatrix;
	else if (State >= D3DTS_TEXTURE0 && State <= D3DTS_TEXTURE7)
		m_tex_transform[State - D3DTS_TEXTURE0] = *pMatrix;
	return D3D_OK;
}

STDMETHODIMP Device::GetTransform(D3DTRANSFORMSTATETYPE State, D3DMATRIX * pMatrix)
{
	if (!pMatrix)
		return D3DERR_INVALIDCALL;
	if (State == D3DTS_WORLD)
		*pMatrix = m_world;
	else if (State == D3DTS_VIEW)
		*pMatrix = m_view;
	else if (State == D3DTS_PROJECTION)
		*pMatrix = m_projection;
	else if (State >= D3DTS_TEXTURE0 && State <= D3DTS_TEXTURE7)
		*pMatrix = m_tex_transform[State - D3DTS_TEXTURE0];
	else
		Matrix_Identity(*pMatrix);
	return D3D_OK;
}

STDMETHODIMP Device::MultiplyTransform(D3DTRANSFORMSTATETYPE State, CONST D3DMATRIX * pMatrix)
{
	if (!pMatrix)
		return D3DERR_INVALIDCALL;
	D3DMATRIX current;
	GetTransform(State, &current);
	Matrix_Multiply(*pMatrix, current, current);
	return SetTransform(State, &current);
}

STDMETHODIMP Device::SetViewport(CONST D3DVIEWPORT8 * pViewport)
{
	if (!pViewport)
		return D3DERR_INVALIDCALL;
	m_viewport = *pViewport;
	return D3D_OK;
}

STDMETHODIMP Device::GetViewport(D3DVIEWPORT8 * pViewport)
{
	if (!pViewport)
		return D3DERR_INVALIDCALL;
	*pViewport = m_viewport;
	return D3D_OK;
}

STDMETHODIMP Device::SetMaterial(CONST D3DMATERIAL8 * pMaterial)
{
	if (!pMaterial)
		return D3DERR_INVALIDCALL;
	m_material = *pMaterial;
	return D3D_OK;
}

STDMETHODIMP Device::GetMaterial(D3DMATERIAL8 * pMaterial)
{
	if (!pMaterial)
		return D3DERR_INVALIDCALL;
	*pMaterial = m_material;
	return D3D_OK;
}

STDMETHODIMP Device::SetLight(DWORD Index, CONST D3DLIGHT8 * pLight)
{
	if (!pLight)
		return D3DERR_INVALIDCALL;
	if (Index >= m_lights.size())
	{
		D3DLIGHT8 empty;
		memset(&empty, 0, sizeof(empty));
		empty.Type = D3DLIGHT_DIRECTIONAL;
		empty.Diffuse.r = empty.Diffuse.g = empty.Diffuse.b = 1.0f;
		empty.Direction.z = 1.0f;
		m_lights.resize(Index + 1, empty);
		m_light_enabled.resize(Index + 1, FALSE);
	}
	m_lights[Index] = *pLight;
	return D3D_OK;
}

STDMETHODIMP Device::GetLight(DWORD Index, D3DLIGHT8 * pLight)
{
	if (!pLight || Index >= m_lights.size())
		return D3DERR_INVALIDCALL;
	*pLight = m_lights[Index];
	return D3D_OK;
}

STDMETHODIMP Device::LightEnable(DWORD Index, BOOL Enable)
{
	if (Index >= m_lights.size())
	{
		D3DLIGHT8 light;
		memset(&light, 0, sizeof(light));
		light.Type = D3DLIGHT_DIRECTIONAL;
		light.Diffuse.r = light.Diffuse.g = light.Diffuse.b = 1.0f;
		light.Direction.z = 1.0f;
		SetLight(Index, &light);
	}
	m_light_enabled[Index] = Enable;
	return D3D_OK;
}

STDMETHODIMP Device::GetLightEnable(DWORD Index, BOOL * pEnable)
{
	if (!pEnable || Index >= m_lights.size())
		return D3DERR_INVALIDCALL;
	*pEnable = m_light_enabled[Index];
	return D3D_OK;
}

STDMETHODIMP Device::SetClipPlane(DWORD, CONST float *)
{
	return D3D_OK;
}

STDMETHODIMP Device::GetClipPlane(DWORD, float * pPlane)
{
	if (pPlane)
		pPlane[0] = pPlane[1] = pPlane[2] = pPlane[3] = 0.0f;
	return D3D_OK;
}

STDMETHODIMP Device::SetRenderState(D3DRENDERSTATETYPE State, DWORD Value)
{
	if ((UINT)State >= 256)
		return D3DERR_INVALIDCALL;
	m_render_states[State] = Value;
	return D3D_OK;
}

STDMETHODIMP Device::GetRenderState(D3DRENDERSTATETYPE State, DWORD * pValue)
{
	if ((UINT)State >= 256 || !pValue)
		return D3DERR_INVALIDCALL;
	*pValue = m_render_states[State];
	return D3D_OK;
}

STDMETHODIMP Device::BeginStateBlock() { return D3D_OK; }
STDMETHODIMP Device::EndStateBlock(DWORD * pToken) { if (pToken) *pToken = 1; return D3D_OK; }
STDMETHODIMP Device::ApplyStateBlock(DWORD) { return D3D_OK; }
STDMETHODIMP Device::CaptureStateBlock(DWORD) { return D3D_OK; }
STDMETHODIMP Device::DeleteStateBlock(DWORD) { return D3D_OK; }
STDMETHODIMP Device::CreateStateBlock(D3DSTATEBLOCKTYPE, DWORD * pToken) { if (pToken) *pToken = 1; return D3D_OK; }
STDMETHODIMP Device::SetClipStatus(CONST D3DCLIPSTATUS8 *) { return D3D_OK; }
STDMETHODIMP Device::GetClipStatus(D3DCLIPSTATUS8 * pClipStatus) { if (pClipStatus) memset(pClipStatus, 0, sizeof(*pClipStatus)); return D3D_OK; }

STDMETHODIMP Device::GetTexture(DWORD Stage, IDirect3DBaseTexture8 ** ppTexture)
{
	if (!ppTexture || Stage >= MAX_STAGES)
		return D3DERR_INVALIDCALL;
	BaseTexture * texture = m_textures[Stage];
	if (!texture)
	{
		*ppTexture = nullptr;
		return D3D_OK;
	}
	texture->AddRef();
	*ppTexture = texture->Is_Cube() ? (IDirect3DBaseTexture8 *)texture->Get_Cube_Interface() : (IDirect3DBaseTexture8 *)texture;
	return D3D_OK;
}

STDMETHODIMP Device::SetTexture(DWORD Stage, IDirect3DBaseTexture8 * pTexture)
{
	if (Stage >= MAX_STAGES)
		return D3D_OK;
	BaseTexture * texture = Get_Base_Texture(pTexture);
	if (texture == m_textures[Stage])
		return D3D_OK;
	if (texture)
		texture->AddRef();
	Safe_Release(m_textures[Stage]);
	m_textures[Stage] = texture;
	return D3D_OK;
}

STDMETHODIMP Device::GetTextureStageState(DWORD Stage, D3DTEXTURESTAGESTATETYPE Type, DWORD * pValue)
{
	if (Stage >= MAX_STAGES || (UINT)Type >= 32 || !pValue)
		return D3DERR_INVALIDCALL;
	*pValue = m_stage_states[Stage][Type];
	return D3D_OK;
}

STDMETHODIMP Device::SetTextureStageState(DWORD Stage, D3DTEXTURESTAGESTATETYPE Type, DWORD Value)
{
	if (Stage >= MAX_STAGES || (UINT)Type >= 32)
		return D3D_OK;
	m_stage_states[Stage][Type] = Value;
	return D3D_OK;
}

STDMETHODIMP Device::ValidateDevice(DWORD * pNumPasses)
{
	if (pNumPasses)
		*pNumPasses = 1;
	return D3D_OK;
}

STDMETHODIMP Device::GetInfo(DWORD, void *, DWORD)
{
	return S_FALSE;
}

STDMETHODIMP Device::SetPaletteEntries(UINT, CONST PALETTEENTRY *) { return D3D_OK; }
STDMETHODIMP Device::GetPaletteEntries(UINT, PALETTEENTRY *) { return D3DERR_INVALIDCALL; }
STDMETHODIMP Device::SetCurrentTexturePalette(UINT) { return D3D_OK; }
STDMETHODIMP Device::GetCurrentTexturePalette(UINT * PaletteNumber) { if (PaletteNumber) *PaletteNumber = 0; return D3D_OK; }

// ---------------------------------------------------------------------------
// Draw preparation
// ---------------------------------------------------------------------------

const VertexLayout * Device::Get_Vertex_Layout(DWORD fvf)
{
	std::unordered_map<DWORD, VertexLayout>::iterator it = m_layouts.find(fvf);
	if (it != m_layouts.end())
		return it->second.shader ? &it->second : nullptr;

	VertexLayout entry;
	entry.layout = nullptr;
	entry.shader = nullptr;
	entry.stride = 0;

	VertexFormat format;
	if (!Decode_FVF(fvf, format))
	{
		Log("Unsupported FVF 0x%08x", (unsigned)fvf);
		m_layouts[fvf] = entry;
		return nullptr;
	}
	entry.stride = format.stride;

	ID3DBlob * bytecode = nullptr;
	if (FAILED(Compile_Fixed_Function_Vertex_Shader(m_device, format, &entry.shader, &bytecode)))
	{
		m_layouts[fvf] = entry;
		return nullptr;
	}

	D3D11_INPUT_ELEMENT_DESC elements[12];
	UINT count = 0;
	elements[count++] = { "POSITION", 0, format.rhw ? DXGI_FORMAT_R32G32B32A32_FLOAT : DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0 };
	if (format.normal)
		elements[count++] = { "NORMAL", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, format.normal_offset, D3D11_INPUT_PER_VERTEX_DATA, 0 };
	if (format.diffuse)
		elements[count++] = { "COLOR", 0, DXGI_FORMAT_B8G8R8A8_UNORM, 0, format.diffuse_offset, D3D11_INPUT_PER_VERTEX_DATA, 0 };
	if (format.specular)
		elements[count++] = { "COLOR", 1, DXGI_FORMAT_B8G8R8A8_UNORM, 0, format.specular_offset, D3D11_INPUT_PER_VERTEX_DATA, 0 };
	static const DXGI_FORMAT tex_formats[5] = { DXGI_FORMAT_UNKNOWN, DXGI_FORMAT_R32_FLOAT, DXGI_FORMAT_R32G32_FLOAT, DXGI_FORMAT_R32G32B32_FLOAT, DXGI_FORMAT_R32G32B32A32_FLOAT };
	for (UINT i = 0; i < format.tex_count; ++i)
		elements[count++] = { "TEXCOORD", i, tex_formats[format.tex_size[i]], 0, format.tex_offset[i], D3D11_INPUT_PER_VERTEX_DATA, 0 };

	HRESULT hr = m_device->CreateInputLayout(elements, count, bytecode->GetBufferPointer(), bytecode->GetBufferSize(), &entry.layout);
	bytecode->Release();
	if (FAILED(hr))
	{
		Log("CreateInputLayout for FVF 0x%08x failed 0x%08x", (unsigned)fvf, (unsigned)hr);
		Safe_Release(entry.shader);
		m_layouts[fvf] = entry;
		return nullptr;
	}
	Log("Compiled vertex shader for FVF 0x%08x (stride %u)", (unsigned)fvf, entry.stride);
	m_layouts[fvf] = entry;
	return &m_layouts[fvf];
}

static D3D11_BLEND Blend_Factor(DWORD blend, bool alpha)
{
	switch (blend)
	{
	case D3DBLEND_ZERO: return D3D11_BLEND_ZERO;
	case D3DBLEND_ONE: return D3D11_BLEND_ONE;
	case D3DBLEND_SRCCOLOR: return alpha ? D3D11_BLEND_SRC_ALPHA : D3D11_BLEND_SRC_COLOR;
	case D3DBLEND_INVSRCCOLOR: return alpha ? D3D11_BLEND_INV_SRC_ALPHA : D3D11_BLEND_INV_SRC_COLOR;
	case D3DBLEND_SRCALPHA: return D3D11_BLEND_SRC_ALPHA;
	case D3DBLEND_INVSRCALPHA: return D3D11_BLEND_INV_SRC_ALPHA;
	case D3DBLEND_DESTALPHA: return D3D11_BLEND_DEST_ALPHA;
	case D3DBLEND_INVDESTALPHA: return D3D11_BLEND_INV_DEST_ALPHA;
	case D3DBLEND_DESTCOLOR: return alpha ? D3D11_BLEND_DEST_ALPHA : D3D11_BLEND_DEST_COLOR;
	case D3DBLEND_INVDESTCOLOR: return alpha ? D3D11_BLEND_INV_DEST_ALPHA : D3D11_BLEND_INV_DEST_COLOR;
	case D3DBLEND_SRCALPHASAT: return alpha ? D3D11_BLEND_ONE : D3D11_BLEND_SRC_ALPHA_SAT;
	default: return D3D11_BLEND_ONE;
	}
}

void Device::Apply_Blend_State()
{
	const DWORD * rs = m_render_states;
	DWORD src = rs[D3DRS_SRCBLEND];
	DWORD dst = rs[D3DRS_DESTBLEND];
	if (src == D3DBLEND_BOTHSRCALPHA)
	{
		src = D3DBLEND_SRCALPHA;
		dst = D3DBLEND_INVSRCALPHA;
	}
	else if (src == D3DBLEND_BOTHINVSRCALPHA)
	{
		src = D3DBLEND_INVSRCALPHA;
		dst = D3DBLEND_SRCALPHA;
	}
	bool enable = rs[D3DRS_ALPHABLENDENABLE] != 0;
	DWORD op = rs[D3DRS_BLENDOP];
	if (op < D3DBLENDOP_ADD || op > D3DBLENDOP_MAX)
		op = D3DBLENDOP_ADD;
	DWORD mask = rs[D3DRS_COLORWRITEENABLE] & 0xf;
	unsigned long long key = (enable ? 1ull : 0ull) | ((unsigned long long)(src & 15) << 1) | ((unsigned long long)(dst & 15) << 5)
		| ((unsigned long long)op << 9) | ((unsigned long long)mask << 12);

	ID3D11BlendState *& state = m_blend_states[key];
	if (!state)
	{
		D3D11_BLEND_DESC desc;
		memset(&desc, 0, sizeof(desc));
		D3D11_RENDER_TARGET_BLEND_DESC & rt = desc.RenderTarget[0];
		rt.BlendEnable = enable;
		rt.SrcBlend = Blend_Factor(src, false);
		rt.DestBlend = Blend_Factor(dst, false);
		rt.BlendOp = (D3D11_BLEND_OP)op;
		rt.SrcBlendAlpha = Blend_Factor(src, true);
		rt.DestBlendAlpha = Blend_Factor(dst, true);
		rt.BlendOpAlpha = (D3D11_BLEND_OP)op;
		// D3D8 COLORWRITEENABLE bits are red 1, green 2, blue 4, alpha 8, the same as D3D11.
		rt.RenderTargetWriteMask = (UINT8)mask;
		m_device->CreateBlendState(&desc, &state);
	}
	m_context->OMSetBlendState(state, nullptr, 0xffffffff);
}

void Device::Apply_Depth_State()
{
	const DWORD * rs = m_render_states;
	bool depth = rs[D3DRS_ZENABLE] != D3DZB_FALSE;
	bool write = rs[D3DRS_ZWRITEENABLE] != 0;
	DWORD func = rs[D3DRS_ZFUNC];
	if (func < D3DCMP_NEVER || func > D3DCMP_ALWAYS)
		func = D3DCMP_LESSEQUAL;
	bool stencil = rs[D3DRS_STENCILENABLE] != 0;
	DWORD sfail = rs[D3DRS_STENCILFAIL], szfail = rs[D3DRS_STENCILZFAIL], spass = rs[D3DRS_STENCILPASS], sfunc = rs[D3DRS_STENCILFUNC];
	if (sfail < 1 || sfail > 8) sfail = 1;
	if (szfail < 1 || szfail > 8) szfail = 1;
	if (spass < 1 || spass > 8) spass = 1;
	if (sfunc < 1 || sfunc > 8) sfunc = 8;
	DWORD rmask = rs[D3DRS_STENCILMASK] & 0xff, wmask = rs[D3DRS_STENCILWRITEMASK] & 0xff;

	unsigned long long key = (depth ? 1ull : 0ull) | (write ? 2ull : 0ull) | ((unsigned long long)func << 2)
		| (stencil ? (1ull << 6) : 0ull) | ((unsigned long long)sfail << 7) | ((unsigned long long)szfail << 11)
		| ((unsigned long long)spass << 15) | ((unsigned long long)sfunc << 19) | ((unsigned long long)rmask << 23) | ((unsigned long long)wmask << 31);

	ID3D11DepthStencilState *& state = m_depth_states[key];
	if (!state)
	{
		D3D11_DEPTH_STENCIL_DESC desc;
		memset(&desc, 0, sizeof(desc));
		desc.DepthEnable = depth;
		desc.DepthWriteMask = write ? D3D11_DEPTH_WRITE_MASK_ALL : D3D11_DEPTH_WRITE_MASK_ZERO;
		desc.DepthFunc = (D3D11_COMPARISON_FUNC)func;
		desc.StencilEnable = stencil;
		desc.StencilReadMask = (UINT8)rmask;
		desc.StencilWriteMask = (UINT8)wmask;
		desc.FrontFace.StencilFailOp = (D3D11_STENCIL_OP)sfail;
		desc.FrontFace.StencilDepthFailOp = (D3D11_STENCIL_OP)szfail;
		desc.FrontFace.StencilPassOp = (D3D11_STENCIL_OP)spass;
		desc.FrontFace.StencilFunc = (D3D11_COMPARISON_FUNC)sfunc;
		desc.BackFace = desc.FrontFace;
		m_device->CreateDepthStencilState(&desc, &state);
	}
	m_context->OMSetDepthStencilState(state, rs[D3DRS_STENCILREF] & 0xff);
}

void Device::Apply_Raster_State()
{
	const DWORD * rs = m_render_states;
	DWORD fill = rs[D3DRS_FILLMODE] == D3DFILL_WIREFRAME ? 1 : 0;
	DWORD cull = rs[D3DRS_CULLMODE];
	if (cull < D3DCULL_NONE || cull > D3DCULL_CCW)
		cull = D3DCULL_CCW;
	DWORD bias = rs[D3DRS_ZBIAS] & 31;
	unsigned long long key = fill | ((unsigned long long)cull << 1) | ((unsigned long long)bias << 3);

	ID3D11RasterizerState *& state = m_raster_states[key];
	if (!state)
	{
		D3D11_RASTERIZER_DESC desc;
		memset(&desc, 0, sizeof(desc));
		desc.FillMode = fill ? D3D11_FILL_WIREFRAME : D3D11_FILL_SOLID;
		// D3D8 treats clockwise triangles as front facing and CULL_CCW (the default) culls the others.
		desc.CullMode = cull == D3DCULL_NONE ? D3D11_CULL_NONE : (cull == D3DCULL_CCW ? D3D11_CULL_BACK : D3D11_CULL_FRONT);
		desc.FrontCounterClockwise = FALSE;
		desc.DepthBias = -(INT)bias * 512;
		desc.SlopeScaledDepthBias = -(float)bias * 0.25f;
		desc.DepthClipEnable = TRUE;
		m_device->CreateRasterizerState(&desc, &state);
	}
	m_context->RSSetState(state);
}

void Device::Apply_Samplers()
{
	ID3D11SamplerState * samplers[MAX_STAGES];
	ID3D11ShaderResourceView * views[MAX_STAGES * 2];
	memset(views, 0, sizeof(views));

	ID3D11Texture2D * target_texture = (m_render_target && m_render_target->Get_Kind() == Surface::KIND_TEXTURE_LEVEL)
		? m_render_target->Get_Texture()->Get_Texture() : nullptr;

	for (int s = 0; s < MAX_STAGES; ++s)
	{
		const DWORD * ts = m_stage_states[s];
		BaseTexture * texture = m_textures[s];
		if (texture && texture->Get_SRV() && texture->Get_Texture() != target_texture)
			views[texture->Is_Cube() ? MAX_STAGES + s : s] = texture->Get_SRV();

		DWORD au = ts[D3DTSS_ADDRESSU], av = ts[D3DTSS_ADDRESSV], aw = ts[D3DTSS_ADDRESSW];
		if (au < 1 || au > 5) au = 1;
		if (av < 1 || av > 5) av = 1;
		if (aw < 1 || aw > 5) aw = 1;
		DWORD minf = ts[D3DTSS_MINFILTER] & 7, magf = ts[D3DTSS_MAGFILTER] & 7, mipf = ts[D3DTSS_MIPFILTER] & 3;
		DWORD aniso = ts[D3DTSS_MAXANISOTROPY];
		if (aniso < 1) aniso = 1;
		if (aniso > 16) aniso = 16;
		DWORD maxmip = ts[D3DTSS_MAXMIPLEVEL] & 0xff;
		DWORD lodbias = ts[D3DTSS_MIPMAPLODBIAS];
		unsigned long long key = au | (av << 3) | (aw << 6) | (minf << 9) | (magf << 12) | (mipf << 15) | (aniso << 17) | (maxmip << 22)
			| ((unsigned long long)lodbias << 30);
		if (au == D3DTADDRESS_BORDER || av == D3DTADDRESS_BORDER || aw == D3DTADDRESS_BORDER)
			key ^= (unsigned long long)ts[D3DTSS_BORDERCOLOR] * 0x9E3779B97F4A7C15ull;

		ID3D11SamplerState *& state = m_sampler_states[key];
		if (!state)
		{
			D3D11_SAMPLER_DESC desc;
			memset(&desc, 0, sizeof(desc));
			if (minf == D3DTEXF_ANISOTROPIC || magf == D3DTEXF_ANISOTROPIC)
			{
				desc.Filter = D3D11_FILTER_ANISOTROPIC;
			}
			else
			{
				bool min_linear = minf >= D3DTEXF_LINEAR;
				bool mag_linear = magf >= D3DTEXF_LINEAR;
				bool mip_linear = mipf == D3DTEXF_LINEAR;
				int f = (mip_linear ? 0x1 : 0) | (mag_linear ? 0x4 : 0) | (min_linear ? 0x10 : 0);
				desc.Filter = (D3D11_FILTER)f;
			}
			desc.MaxAnisotropy = aniso;
			desc.AddressU = (D3D11_TEXTURE_ADDRESS_MODE)au;
			desc.AddressV = (D3D11_TEXTURE_ADDRESS_MODE)av;
			desc.AddressW = (D3D11_TEXTURE_ADDRESS_MODE)aw;
			desc.MipLODBias = Dword_To_Float(lodbias);
			Color_To_Float4(ts[D3DTSS_BORDERCOLOR], desc.BorderColor);
			desc.ComparisonFunc = D3D11_COMPARISON_NEVER;
			desc.MinLOD = (float)maxmip;
			desc.MaxLOD = mipf == D3DTEXF_NONE ? (float)maxmip : D3D11_FLOAT32_MAX;
			m_device->CreateSamplerState(&desc, &state);
		}
		samplers[s] = state;
	}
	m_context->PSSetSamplers(0, MAX_STAGES, samplers);
	m_context->PSSetShaderResources(0, MAX_STAGES * 2, views);
}

void Device::Update_Constants()
{
	const DWORD * rs = m_render_states;
	VSConstants & v = m_vsc;

	D3DMATRIX world_view;
	Matrix_Multiply(m_world, m_view, world_view);
	memcpy(v.world_view, &world_view, 64);
	Normal_Matrix(world_view, v.world_view_it);
	memcpy(v.projection, &m_projection, 64);

	for (int s = 0; s < MAX_STAGES; ++s)
	{
		DWORD index = m_stage_states[s][D3DTSS_TEXCOORDINDEX];
		DWORD flags = m_stage_states[s][D3DTSS_TEXTURETRANSFORMFLAGS];
		v.tex_gen[s][0] = index & 0xffff;
		v.tex_gen[s][1] = (index >> 16) & 0xf;
		v.tex_gen[s][2] = flags & 0xff;
		v.tex_gen[s][3] = 0;
		memcpy(v.tex_matrix[s], &m_tex_transform[s], 64);
	}

	int light_count = 0;
	if (rs[D3DRS_LIGHTING])
	{
		for (size_t i = 0; i < m_lights.size() && light_count < MAX_LIGHTS; ++i)
		{
			if (!m_light_enabled[i])
				continue;
			const D3DLIGHT8 & l = m_lights[i];
			int n = light_count++;
			Copy_Color(l.Diffuse, v.light_diffuse[n]);
			Copy_Color(l.Specular, v.light_specular[n]);
			Copy_Color(l.Ambient, v.light_ambient[n]);
			const D3DMATRIX & m = m_view;
			float px = l.Position.x, py = l.Position.y, pz = l.Position.z;
			v.light_position[n][0] = px * m._11 + py * m._21 + pz * m._31 + m._41;
			v.light_position[n][1] = px * m._12 + py * m._22 + pz * m._32 + m._42;
			v.light_position[n][2] = px * m._13 + py * m._23 + pz * m._33 + m._43;
			v.light_position[n][3] = (float)l.Type;
			float dx = l.Direction.x, dy = l.Direction.y, dz = l.Direction.z;
			float tx = dx * m._11 + dy * m._21 + dz * m._31;
			float ty = dx * m._12 + dy * m._22 + dz * m._32;
			float tz = dx * m._13 + dy * m._23 + dz * m._33;
			float len = sqrtf(tx * tx + ty * ty + tz * tz);
			if (len > 1e-6f)
			{
				tx /= len; ty /= len; tz /= len;
			}
			v.light_direction[n][0] = tx;
			v.light_direction[n][1] = ty;
			v.light_direction[n][2] = tz;
			v.light_direction[n][3] = l.Range > 0 ? l.Range : 1e30f;
			v.light_atten[n][0] = l.Attenuation0;
			v.light_atten[n][1] = l.Attenuation1;
			v.light_atten[n][2] = l.Attenuation2;
			v.light_atten[n][3] = l.Falloff;
			v.light_spot[n][0] = cosf(l.Theta * 0.5f);
			v.light_spot[n][1] = cosf(l.Phi * 0.5f);
			v.light_spot[n][2] = 0;
			v.light_spot[n][3] = 0;
		}
	}

	Copy_Color(m_material.Diffuse, v.material_diffuse);
	Copy_Color(m_material.Ambient, v.material_ambient);
	Copy_Color(m_material.Specular, v.material_specular);
	v.material_specular[3] = m_material.Power;
	Copy_Color(m_material.Emissive, v.material_emissive);
	Color_To_Float4(rs[D3DRS_AMBIENT], v.global_ambient);

	float vw = m_viewport.Width ? (float)m_viewport.Width : 1.0f;
	float vh = m_viewport.Height ? (float)m_viewport.Height : 1.0f;
	v.viewport[0] = (float)m_viewport.X;
	v.viewport[1] = (float)m_viewport.Y;
	v.viewport[2] = 2.0f / vw;
	v.viewport[3] = -2.0f / vh;
	v.pixel_offset[0] = -1.0f / vw;
	v.pixel_offset[1] = 1.0f / vh;
	v.pixel_offset[2] = 0;
	v.pixel_offset[3] = 0;

	float fog_start = Dword_To_Float(rs[D3DRS_FOGSTART]);
	float fog_end = Dword_To_Float(rs[D3DRS_FOGEND]);
	v.fog_params[0] = fog_start;
	v.fog_params[1] = fog_end;
	v.fog_params[2] = Dword_To_Float(rs[D3DRS_FOGDENSITY]);
	v.fog_params[3] = fog_end != fog_start ? 1.0f / (fog_end - fog_start) : 0.0f;

	v.flags0[0] = rs[D3DRS_LIGHTING] ? 1 : 0;
	v.flags0[1] = light_count;
	v.flags0[2] = rs[D3DRS_NORMALIZENORMALS] ? 1 : 0;
	v.flags0[3] = rs[D3DRS_LOCALVIEWER] ? 1 : 0;
	v.flags1[0] = rs[D3DRS_DIFFUSEMATERIALSOURCE];
	v.flags1[1] = rs[D3DRS_AMBIENTMATERIALSOURCE];
	v.flags1[2] = rs[D3DRS_SPECULARMATERIALSOURCE];
	v.flags1[3] = rs[D3DRS_EMISSIVEMATERIALSOURCE];
	DWORD fog_mode = rs[D3DRS_FOGTABLEMODE] != D3DFOG_NONE ? rs[D3DRS_FOGTABLEMODE] : rs[D3DRS_FOGVERTEXMODE];
	v.flags2[0] = rs[D3DRS_SPECULARENABLE] ? 1 : 0;
	v.flags2[1] = rs[D3DRS_FOGENABLE] ? (int)fog_mode : 0;
	v.flags2[2] = rs[D3DRS_RANGEFOGENABLE] ? 1 : 0;
	v.flags2[3] = rs[D3DRS_COLORVERTEX] ? 1 : 0;

	PSConstants & p = m_psc;
	int stage_count = MAX_STAGES;
	for (int s = 0; s < MAX_STAGES; ++s)
	{
		const DWORD * ts = m_stage_states[s];
		if (ts[D3DTSS_COLOROP] == D3DTOP_DISABLE)
		{
			stage_count = s;
			break;
		}
		p.color_op[s][0] = ts[D3DTSS_COLOROP];
		p.color_op[s][1] = ts[D3DTSS_COLORARG1];
		p.color_op[s][2] = ts[D3DTSS_COLORARG2];
		p.color_op[s][3] = ts[D3DTSS_COLORARG0];
		p.alpha_op[s][0] = ts[D3DTSS_ALPHAOP];
		p.alpha_op[s][1] = ts[D3DTSS_ALPHAARG1];
		p.alpha_op[s][2] = ts[D3DTSS_ALPHAARG2];
		p.alpha_op[s][3] = ts[D3DTSS_ALPHAARG0];
	}
	// Texture and bump state for every stage: a translated pixel shader samples stages
	// whose color op is disabled.
	for (int s = 0; s < MAX_STAGES; ++s)
	{
		const DWORD * ts = m_stage_states[s];
		BaseTexture * texture = m_textures[s];
		DWORD tflags = ts[D3DTSS_TEXTURETRANSFORMFLAGS];
		p.stage_misc[s][0] = (ts[D3DTSS_RESULTARG] & 15) == D3DTA_TEMP ? 5 : 1;
		p.stage_misc[s][1] = texture ? texture->Get_Swizzle() : 0;
		p.stage_misc[s][2] = (tflags & D3DTTFF_PROJECTED) ? (int)(tflags & 0xff) : 0;
		p.stage_misc[s][3] = (texture && texture->Get_SRV()) ? (texture->Is_Cube() ? 2 : 1) : 0;
		p.bump[s][0] = Dword_To_Float(ts[D3DTSS_BUMPENVMAT00]);
		p.bump[s][1] = Dword_To_Float(ts[D3DTSS_BUMPENVMAT01]);
		p.bump[s][2] = Dword_To_Float(ts[D3DTSS_BUMPENVMAT10]);
		p.bump[s][3] = Dword_To_Float(ts[D3DTSS_BUMPENVMAT11]);
		p.bump_l[s][0] = Dword_To_Float(ts[D3DTSS_BUMPENVLSCALE]);
		p.bump_l[s][1] = Dword_To_Float(ts[D3DTSS_BUMPENVLOFFSET]);
		p.bump_l[s][2] = 0;
		p.bump_l[s][3] = 0;
	}
	Color_To_Float4(rs[D3DRS_TEXTUREFACTOR], p.texture_factor);
	Color_To_Float4(rs[D3DRS_FOGCOLOR], p.fog_color);
	p.alpha_ref[0] = (float)(rs[D3DRS_ALPHAREF] & 0xff);
	p.flags[0] = rs[D3DRS_FOGENABLE] ? 1 : 0;
	p.flags[1] = rs[D3DRS_ALPHATESTENABLE] ? (int)rs[D3DRS_ALPHAFUNC] : 0;
	p.flags[2] = rs[D3DRS_SPECULARENABLE] ? 1 : 0;
	p.flags[3] = stage_count;

	D3D11_MAPPED_SUBRESOURCE mapped;
	if (SUCCEEDED(m_context->Map(m_vs_constants, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped)))
	{
		memcpy(mapped.pData, &m_vsc, sizeof(m_vsc));
		m_context->Unmap(m_vs_constants, 0);
	}
	if (SUCCEEDED(m_context->Map(m_ps_constants, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped)))
	{
		memcpy(mapped.pData, &m_psc, sizeof(m_psc));
		m_context->Unmap(m_ps_constants, 0);
	}
}

bool Device::Prepare_Draw(DWORD fvf)
{
	ID3D11InputLayout * input_layout = nullptr;
	ID3D11VertexShader * vertex_shader = nullptr;
	if (fvf >= SHADER_HANDLE_BASE)
	{
		std::unordered_map<DWORD, VertexShaderEntry>::iterator it = m_vertex_shaders.find(fvf);
		if (it == m_vertex_shaders.end())
			return false;
		input_layout = it->second.layout;
		vertex_shader = it->second.shader;
	}
	else
	{
		const VertexLayout * layout = Get_Vertex_Layout(fvf);
		if (!layout)
			return false;
		input_layout = layout->layout;
		vertex_shader = layout->shader;
	}

	ID3D11PixelShader * pixel_shader = m_ff_pixel_shader;
	if (m_pixel_shader != 0)
	{
		std::unordered_map<DWORD, ID3D11PixelShader *>::iterator it = m_pixel_shaders.find(m_pixel_shader);
		if (it == m_pixel_shaders.end())
			return false;
		pixel_shader = it->second;
	}
	if (!pixel_shader)
		return false;

	D3D11_MAPPED_SUBRESOURCE mapped;
	if (m_vs_shader_constants_dirty && fvf >= SHADER_HANDLE_BASE
		&& SUCCEEDED(m_context->Map(m_vs_shader_cb, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped)))
	{
		memcpy(mapped.pData, m_vs_shader_constants, sizeof(m_vs_shader_constants));
		m_context->Unmap(m_vs_shader_cb, 0);
		m_vs_shader_constants_dirty = false;
	}
	if (m_ps_shader_constants_dirty && m_pixel_shader != 0
		&& SUCCEEDED(m_context->Map(m_ps_shader_cb, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped)))
	{
		memcpy(mapped.pData, m_ps_shader_constants, sizeof(m_ps_shader_constants));
		m_context->Unmap(m_ps_shader_cb, 0);
		m_ps_shader_constants_dirty = false;
	}

	Bind_Targets();
	Apply_Blend_State();
	Apply_Depth_State();
	Apply_Raster_State();
	Apply_Samplers();
	Update_Constants();

	m_context->IASetInputLayout(input_layout);
	m_context->VSSetShader(vertex_shader, nullptr, 0);
	m_context->PSSetShader(pixel_shader, nullptr, 0);
	ID3D11Buffer * vs_buffers[3] = { m_vs_constants, m_ps_constants, m_vs_shader_cb };
	m_context->VSSetConstantBuffers(0, 3, vs_buffers);
	ID3D11Buffer * ps_buffers[4] = { m_vs_constants, m_ps_constants, m_vs_shader_cb, m_ps_shader_cb };
	m_context->PSSetConstantBuffers(0, 4, ps_buffers);
	return true;
}

UINT Device::Upload_Dynamic_Vertices(const void * data, UINT bytes)
{
	if (bytes > m_dynamic_vb_size)
		return 0xffffffff;
	D3D11_MAP type = D3D11_MAP_WRITE_NO_OVERWRITE;
	UINT offset = (m_dynamic_vb_pos + 15) & ~15u;
	if (offset + bytes > m_dynamic_vb_size)
	{
		type = D3D11_MAP_WRITE_DISCARD;
		offset = 0;
	}
	D3D11_MAPPED_SUBRESOURCE mapped;
	if (FAILED(m_context->Map(m_dynamic_vb, 0, type, 0, &mapped)))
		return 0xffffffff;
	memcpy((BYTE *)mapped.pData + offset, data, bytes);
	m_context->Unmap(m_dynamic_vb, 0);
	m_dynamic_vb_pos = offset + bytes;
	return offset;
}

UINT Device::Upload_Dynamic_Indices(const void * data, UINT bytes)
{
	if (bytes > m_dynamic_ib_size)
		return 0xffffffff;
	D3D11_MAP type = D3D11_MAP_WRITE_NO_OVERWRITE;
	UINT offset = (m_dynamic_ib_pos + 15) & ~15u;
	if (offset + bytes > m_dynamic_ib_size)
	{
		type = D3D11_MAP_WRITE_DISCARD;
		offset = 0;
	}
	D3D11_MAPPED_SUBRESOURCE mapped;
	if (FAILED(m_context->Map(m_dynamic_ib, 0, type, 0, &mapped)))
		return 0xffffffff;
	memcpy((BYTE *)mapped.pData + offset, data, bytes);
	m_context->Unmap(m_dynamic_ib, 0);
	m_dynamic_ib_pos = offset + bytes;
	return offset;
}

UINT Device::Vertex_Count(D3DPRIMITIVETYPE type, UINT prim_count)
{
	switch (type)
	{
	case D3DPT_POINTLIST: return prim_count;
	case D3DPT_LINELIST: return prim_count * 2;
	case D3DPT_LINESTRIP: return prim_count + 1;
	case D3DPT_TRIANGLELIST: return prim_count * 3;
	case D3DPT_TRIANGLESTRIP: return prim_count + 2;
	case D3DPT_TRIANGLEFAN: return prim_count + 2;
	default: return 0;
	}
}

D3D11_PRIMITIVE_TOPOLOGY Device::Topology(D3DPRIMITIVETYPE type)
{
	switch (type)
	{
	case D3DPT_POINTLIST: return D3D11_PRIMITIVE_TOPOLOGY_POINTLIST;
	case D3DPT_LINELIST: return D3D11_PRIMITIVE_TOPOLOGY_LINELIST;
	case D3DPT_LINESTRIP: return D3D11_PRIMITIVE_TOPOLOGY_LINESTRIP;
	case D3DPT_TRIANGLESTRIP: return D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP;
	default: return D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST;
	}
}

// Issues the draw. Triangle fans have no D3D11 topology, so they become indexed lists.
// For an indexed fan, cpu_indices points at the fan's first index.
void Device::Draw_Converted(D3DPRIMITIVETYPE type, UINT prim_count, UINT base_vertex, UINT start_index, bool indexed, const BYTE * cpu_indices, bool index32)
{
	if (prim_count == 0)
		return;
	if (type != D3DPT_TRIANGLEFAN)
	{
		m_context->IASetPrimitiveTopology(Topology(type));
		UINT count = Vertex_Count(type, prim_count);
		if (indexed)
			m_context->DrawIndexed(count, start_index, (INT)base_vertex);
		else
			m_context->Draw(count, base_vertex);
		return;
	}

	std::vector<UINT> list(prim_count * 3);
	for (UINT i = 0; i < prim_count; ++i)
	{
		UINT a, b, c;
		if (indexed && cpu_indices)
		{
			if (index32)
			{
				const UINT * idx = (const UINT *)cpu_indices;
				a = idx[0]; b = idx[i + 1]; c = idx[i + 2];
			}
			else
			{
				const WORD * idx = (const WORD *)cpu_indices;
				a = idx[0]; b = idx[i + 1]; c = idx[i + 2];
			}
		}
		else
		{
			a = 0; b = i + 1; c = i + 2;
		}
		list[i * 3 + 0] = a;
		list[i * 3 + 1] = b;
		list[i * 3 + 2] = c;
	}
	UINT offset = Upload_Dynamic_Indices(&list[0], (UINT)list.size() * 4);
	if (offset == 0xffffffff)
		return;
	m_context->IASetIndexBuffer(m_dynamic_ib, DXGI_FORMAT_R32_UINT, 0);
	m_context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
	m_context->DrawIndexed((UINT)list.size(), offset / 4, (INT)base_vertex);
}

STDMETHODIMP Device::DrawPrimitive(D3DPRIMITIVETYPE PrimitiveType, UINT StartVertex, UINT PrimitiveCount)
{
	if (!m_stream || !Prepare_Draw(m_vertex_shader))
		return D3D_OK;
	ID3D11Buffer * buffer = m_stream->Get_Buffer();
	UINT offset = 0;
	UINT start = StartVertex;
	if (!buffer)
	{
		UINT count = Vertex_Count(PrimitiveType, PrimitiveCount);
		offset = Upload_Dynamic_Vertices(m_stream->Get_Cpu_Data() + StartVertex * m_stream_stride, count * m_stream_stride);
		if (offset == 0xffffffff)
			return D3D_OK;
		buffer = m_dynamic_vb;
		start = 0;
	}
	m_context->IASetVertexBuffers(0, 1, &buffer, &m_stream_stride, &offset);
	Draw_Converted(PrimitiveType, PrimitiveCount, start, 0, false, nullptr, false);
	return D3D_OK;
}

STDMETHODIMP Device::DrawIndexedPrimitive(D3DPRIMITIVETYPE PrimitiveType, UINT, UINT NumVertices, UINT startIndex, UINT primCount)
{
	if (!m_stream || !m_indices || !Prepare_Draw(m_vertex_shader))
		return D3D_OK;
	(void)NumVertices;
	ID3D11Buffer * vb = m_stream->Get_Buffer();
	UINT vb_offset = 0;
	UINT base = m_base_vertex;
	if (!vb)
	{
		vb_offset = Upload_Dynamic_Vertices(m_stream->Get_Cpu_Data(), m_stream->Get_Length());
		if (vb_offset == 0xffffffff)
			return D3D_OK;
		vb = m_dynamic_vb;
	}
	m_context->IASetVertexBuffers(0, 1, &vb, &m_stream_stride, &vb_offset);

	bool index32 = m_indices->Get_Format() == D3DFMT_INDEX32;
	UINT index_size = index32 ? 4 : 2;
	const BYTE * cpu = m_indices->Get_Cpu_Data();
	if (PrimitiveType == D3DPT_TRIANGLEFAN)
	{
		Draw_Converted(PrimitiveType, primCount, base, 0, true, cpu ? cpu + startIndex * index_size : nullptr, index32);
		return D3D_OK;
	}

	ID3D11Buffer * ib = m_indices->Get_Buffer();
	UINT start = startIndex;
	if (!ib)
	{
		UINT count = Vertex_Count(PrimitiveType, primCount);
		UINT offset = Upload_Dynamic_Indices(cpu + startIndex * index_size, count * index_size);
		if (offset == 0xffffffff)
			return D3D_OK;
		ib = m_dynamic_ib;
		start = offset / index_size;
	}
	m_context->IASetIndexBuffer(ib, index32 ? DXGI_FORMAT_R32_UINT : DXGI_FORMAT_R16_UINT, 0);
	Draw_Converted(PrimitiveType, primCount, base, start, true, nullptr, index32);
	return D3D_OK;
}

STDMETHODIMP Device::DrawPrimitiveUP(D3DPRIMITIVETYPE PrimitiveType, UINT PrimitiveCount, CONST void * pVertexStreamZeroData, UINT VertexStreamZeroStride)
{
	if (!pVertexStreamZeroData || !Prepare_Draw(m_vertex_shader))
		return D3D_OK;
	UINT count = Vertex_Count(PrimitiveType, PrimitiveCount);
	UINT offset = Upload_Dynamic_Vertices(pVertexStreamZeroData, count * VertexStreamZeroStride);
	if (offset == 0xffffffff)
		return D3D_OK;
	m_context->IASetVertexBuffers(0, 1, &m_dynamic_vb, &VertexStreamZeroStride, &offset);
	Draw_Converted(PrimitiveType, PrimitiveCount, 0, 0, false, nullptr, false);
	// D3D8 unbinds stream 0 after a UP draw.
	Safe_Release(m_stream);
	m_stream_stride = 0;
	return D3D_OK;
}

STDMETHODIMP Device::DrawIndexedPrimitiveUP(D3DPRIMITIVETYPE PrimitiveType, UINT MinVertexIndex, UINT NumVertexIndices, UINT PrimitiveCount,
	CONST void * pIndexData, D3DFORMAT IndexDataFormat, CONST void * pVertexStreamZeroData, UINT VertexStreamZeroStride)
{
	if (!pIndexData || !pVertexStreamZeroData || !Prepare_Draw(m_vertex_shader))
		return D3D_OK;
	UINT vertex_bytes = (MinVertexIndex + NumVertexIndices) * VertexStreamZeroStride;
	UINT offset = Upload_Dynamic_Vertices(pVertexStreamZeroData, vertex_bytes);
	if (offset == 0xffffffff)
		return D3D_OK;
	m_context->IASetVertexBuffers(0, 1, &m_dynamic_vb, &VertexStreamZeroStride, &offset);
	bool index32 = IndexDataFormat == D3DFMT_INDEX32;
	if (PrimitiveType == D3DPT_TRIANGLEFAN)
	{
		Draw_Converted(PrimitiveType, PrimitiveCount, 0, 0, true, (const BYTE *)pIndexData, index32);
	}
	else
	{
		UINT index_size = index32 ? 4 : 2;
		UINT ib_offset = Upload_Dynamic_Indices(pIndexData, Vertex_Count(PrimitiveType, PrimitiveCount) * index_size);
		if (ib_offset == 0xffffffff)
			return D3D_OK;
		m_context->IASetIndexBuffer(m_dynamic_ib, index32 ? DXGI_FORMAT_R32_UINT : DXGI_FORMAT_R16_UINT, 0);
		Draw_Converted(PrimitiveType, PrimitiveCount, 0, ib_offset / index_size, true, nullptr, index32);
	}
	Safe_Release(m_stream);
	Safe_Release(m_indices);
	m_stream_stride = 0;
	return D3D_OK;
}

STDMETHODIMP Device::ProcessVertices(UINT, UINT, UINT, IDirect3DVertexBuffer8 *, DWORD)
{
	return D3DERR_INVALIDCALL;
}

// ---------------------------------------------------------------------------
// Programmable shaders, translated from D3D8 bytecode to HLSL (d3d8on11_translate.cpp).
// ---------------------------------------------------------------------------

STDMETHODIMP Device::CreateVertexShader(CONST DWORD * pDeclaration, CONST DWORD * pFunction, DWORD * pHandle, DWORD)
{
	if (!pHandle || !pDeclaration)
		return D3DERR_INVALIDCALL;
	if (!pFunction)
		return D3DERR_INVALIDCALL;	// fixed function with a declaration is not used by the game

	TranslatedVertexShader translated;
	if (!Translate_Vertex_Shader(pDeclaration, pFunction, translated))
		return D3DERR_INVALIDCALL;

	VertexShaderEntry entry;
	entry.shader = nullptr;
	entry.layout = nullptr;
	entry.constants = translated.constants;
	ID3DBlob * bytecode = nullptr;
	if (FAILED(Compile_Translated_Vertex_Shader(m_device, translated.hlsl, &entry.shader, &bytecode)))
		return D3DERR_INVALIDCALL;
	HRESULT hr = m_device->CreateInputLayout(translated.elements, translated.element_count, bytecode->GetBufferPointer(),
		bytecode->GetBufferSize(), &entry.layout);
	bytecode->Release();
	if (FAILED(hr))
	{
		Log("CreateInputLayout for a translated vertex shader failed 0x%08x", (unsigned)hr);
		Safe_Release(entry.shader);
		return D3DERR_INVALIDCALL;
	}

	DWORD handle = SHADER_HANDLE_BASE + (m_next_shader_handle++ * 2 + 1);
	m_vertex_shaders[handle] = entry;
	*pHandle = handle;
	Log("Translated vertex shader 0x%08x", (unsigned)handle);
	return D3D_OK;
}

STDMETHODIMP Device::SetVertexShader(DWORD Handle)
{
	m_vertex_shader = Handle;
	if (Handle >= SHADER_HANDLE_BASE)
	{
		std::unordered_map<DWORD, VertexShaderEntry>::iterator it = m_vertex_shaders.find(Handle);
		if (it != m_vertex_shaders.end())
		{
			for (size_t i = 0; i < it->second.constants.size(); ++i)
			{
				const TranslatedVertexShader::Constant & c = it->second.constants[i];
				if (c.index < 96)
					memcpy(m_vs_shader_constants[c.index], c.value, 16);
			}
			if (!it->second.constants.empty())
				m_vs_shader_constants_dirty = true;
		}
	}
	return D3D_OK;
}

STDMETHODIMP Device::GetVertexShader(DWORD * pHandle)
{
	if (!pHandle)
		return D3DERR_INVALIDCALL;
	*pHandle = m_vertex_shader;
	return D3D_OK;
}

STDMETHODIMP Device::DeleteVertexShader(DWORD Handle)
{
	std::unordered_map<DWORD, VertexShaderEntry>::iterator it = m_vertex_shaders.find(Handle);
	if (it == m_vertex_shaders.end())
		return D3DERR_INVALIDCALL;
	Safe_Release(it->second.shader);
	Safe_Release(it->second.layout);
	m_vertex_shaders.erase(it);
	return D3D_OK;
}

STDMETHODIMP Device::SetVertexShaderConstant(DWORD Register, CONST void * pConstantData, DWORD ConstantCount)
{
	if (!pConstantData || Register >= 96)
		return D3DERR_INVALIDCALL;
	if (Register + ConstantCount > 96)
		ConstantCount = 96 - Register;
	memcpy(m_vs_shader_constants[Register], pConstantData, ConstantCount * 16);
	m_vs_shader_constants_dirty = true;
	return D3D_OK;
}

STDMETHODIMP Device::GetVertexShaderConstant(DWORD Register, void * pConstantData, DWORD ConstantCount)
{
	if (!pConstantData || Register + ConstantCount > 96)
		return D3DERR_INVALIDCALL;
	memcpy(pConstantData, m_vs_shader_constants[Register], ConstantCount * 16);
	return D3D_OK;
}
STDMETHODIMP Device::GetVertexShaderDeclaration(DWORD, void *, DWORD *) { return D3DERR_INVALIDCALL; }
STDMETHODIMP Device::GetVertexShaderFunction(DWORD, void *, DWORD *) { return D3DERR_INVALIDCALL; }

STDMETHODIMP Device::SetStreamSource(UINT StreamNumber, IDirect3DVertexBuffer8 * pStreamData, UINT Stride)
{
	if (StreamNumber != 0)
		return D3D_OK;
	VertexBuffer * buffer = static_cast<VertexBuffer *>(pStreamData);
	if (buffer)
		buffer->AddRef();
	Safe_Release(m_stream);
	m_stream = buffer;
	m_stream_stride = Stride;
	return D3D_OK;
}

STDMETHODIMP Device::GetStreamSource(UINT StreamNumber, IDirect3DVertexBuffer8 ** ppStreamData, UINT * pStride)
{
	if (!ppStreamData || !pStride || StreamNumber != 0)
		return D3DERR_INVALIDCALL;
	*ppStreamData = m_stream;
	*pStride = m_stream_stride;
	if (m_stream)
		m_stream->AddRef();
	return D3D_OK;
}

STDMETHODIMP Device::SetIndices(IDirect3DIndexBuffer8 * pIndexData, UINT BaseVertexIndex)
{
	IndexBuffer * buffer = static_cast<IndexBuffer *>(pIndexData);
	if (buffer)
		buffer->AddRef();
	Safe_Release(m_indices);
	m_indices = buffer;
	m_base_vertex = BaseVertexIndex;
	return D3D_OK;
}

STDMETHODIMP Device::GetIndices(IDirect3DIndexBuffer8 ** ppIndexData, UINT * pBaseVertexIndex)
{
	if (!ppIndexData || !pBaseVertexIndex)
		return D3DERR_INVALIDCALL;
	*ppIndexData = m_indices;
	*pBaseVertexIndex = m_base_vertex;
	if (m_indices)
		m_indices->AddRef();
	return D3D_OK;
}

STDMETHODIMP Device::CreatePixelShader(CONST DWORD * pFunction, DWORD * pHandle)
{
	if (!pHandle || !pFunction)
		return D3DERR_INVALIDCALL;
	std::string hlsl;
	if (!Translate_Pixel_Shader(pFunction, hlsl))
		return D3DERR_INVALIDCALL;
	ID3D11PixelShader * shader = nullptr;
	if (FAILED(Compile_Translated_Pixel_Shader(m_device, hlsl, &shader)))
		return D3DERR_INVALIDCALL;
	DWORD handle = m_next_shader_handle++;
	m_pixel_shaders[handle] = shader;
	*pHandle = handle;
	Log("Translated pixel shader %u", (unsigned)handle);
	return D3D_OK;
}

STDMETHODIMP Device::SetPixelShader(DWORD Handle)
{
	m_pixel_shader = Handle;
	return D3D_OK;
}

STDMETHODIMP Device::GetPixelShader(DWORD * pHandle)
{
	if (!pHandle)
		return D3DERR_INVALIDCALL;
	*pHandle = m_pixel_shader;
	return D3D_OK;
}

STDMETHODIMP Device::DeletePixelShader(DWORD Handle)
{
	std::unordered_map<DWORD, ID3D11PixelShader *>::iterator it = m_pixel_shaders.find(Handle);
	if (it == m_pixel_shaders.end())
		return D3DERR_INVALIDCALL;
	Safe_Release(it->second);
	m_pixel_shaders.erase(it);
	if (m_pixel_shader == Handle)
		m_pixel_shader = 0;
	return D3D_OK;
}

STDMETHODIMP Device::SetPixelShaderConstant(DWORD Register, CONST void * pConstantData, DWORD ConstantCount)
{
	if (!pConstantData || Register >= 8)
		return D3DERR_INVALIDCALL;
	if (Register + ConstantCount > 8)
		ConstantCount = 8 - Register;
	memcpy(m_ps_shader_constants[Register], pConstantData, ConstantCount * 16);
	m_ps_shader_constants_dirty = true;
	return D3D_OK;
}

STDMETHODIMP Device::GetPixelShaderConstant(DWORD Register, void * pConstantData, DWORD ConstantCount)
{
	if (!pConstantData || Register + ConstantCount > 8)
		return D3DERR_INVALIDCALL;
	memcpy(pConstantData, m_ps_shader_constants[Register], ConstantCount * 16);
	return D3D_OK;
}
STDMETHODIMP Device::GetPixelShaderFunction(DWORD, void *, DWORD *) { return D3DERR_INVALIDCALL; }
STDMETHODIMP Device::DrawRectPatch(UINT, CONST float *, CONST D3DRECTPATCH_INFO *) { return D3DERR_INVALIDCALL; }
STDMETHODIMP Device::DrawTriPatch(UINT, CONST float *, CONST D3DTRIPATCH_INFO *) { return D3DERR_INVALIDCALL; }
STDMETHODIMP Device::DeletePatch(UINT) { return D3D_OK; }

} // namespace d3d8on11
