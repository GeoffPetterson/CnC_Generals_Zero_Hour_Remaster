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

// Remaster @feature Modern renderer. HLSL that reproduces the Direct3D 8 fixed function
// pipeline: transform, lighting, texture coordinate generation, fog, the texture stage
// cascade and alpha test. The vertex shader is compiled once per vertex format, the pixel
// shader once; both read the D3D8 state from constant buffers.

#include "d3d8on11_internal.h"
#include "d3d8on11_shaders.h"

#include <d3dcompiler.h>

namespace d3d8on11
{

static const char g_common_source[] = R"HLSL(
cbuffer VSConstants : register(b0)
{
	row_major float4x4 g_world_view;
	row_major float4x4 g_world_view_it;
	row_major float4x4 g_projection;
	row_major float4x4 g_tex_matrix[8];
	int4 g_tex_gen[8];
	float4 g_light_diffuse[8];
	float4 g_light_specular[8];
	float4 g_light_ambient[8];
	float4 g_light_position[8];
	float4 g_light_direction[8];
	float4 g_light_atten[8];
	float4 g_light_spot[8];
	float4 g_mat_diffuse;
	float4 g_mat_ambient;
	float4 g_mat_specular;
	float4 g_mat_emissive;
	float4 g_global_ambient;
	float4 g_viewport;
	float4 g_pixel_offset;
	float4 g_fog;
	int4 g_flags0;
	int4 g_flags1;
	int4 g_flags2;
};

cbuffer PSConstants : register(b1)
{
	int4 g_color_op[8];
	int4 g_alpha_op[8];
	int4 g_stage[8];
	float4 g_tfactor;
	float4 g_fog_color;
	float4 g_alpha_ref;
	int4 g_ps_flags;
	float4 g_bump[8];
	float4 g_bump_l[8];
};

struct VSOut
{
	float4 pos : SV_Position;
	float4 diffuse : COLOR0;
	float4 specular : COLOR1;
	float4 tex0 : TEXCOORD0;
	float4 tex1 : TEXCOORD1;
	float4 tex2 : TEXCOORD2;
	float4 tex3 : TEXCOORD3;
	float4 tex4 : TEXCOORD4;
	float4 tex5 : TEXCOORD5;
	float4 tex6 : TEXCOORD6;
	float4 tex7 : TEXCOORD7;
	float fog : TEXCOORD8;
};
)HLSL";

static const char g_vs_source[] = R"HLSL(
struct VSIn
{
#if HAS_RHW
	float4 pos : POSITION;
#else
	float3 pos : POSITION;
#endif
#if HAS_NORMAL
	float3 normal : NORMAL;
#endif
#if HAS_DIFFUSE
	float4 diffuse : COLOR0;
#endif
#if HAS_SPECULAR
	float4 specular : COLOR1;
#endif
#if TC_COUNT > 0
	float4 tc0 : TEXCOORD0;
#endif
#if TC_COUNT > 1
	float4 tc1 : TEXCOORD1;
#endif
#if TC_COUNT > 2
	float4 tc2 : TEXCOORD2;
#endif
#if TC_COUNT > 3
	float4 tc3 : TEXCOORD3;
#endif
#if TC_COUNT > 4
	float4 tc4 : TEXCOORD4;
#endif
#if TC_COUNT > 5
	float4 tc5 : TEXCOORD5;
#endif
#if TC_COUNT > 6
	float4 tc6 : TEXCOORD6;
#endif
#if TC_COUNT > 7
	float4 tc7 : TEXCOORD7;
#endif
};

// D3D8 feeds a texture transform (u, v, 1, 0) for 2D coordinates.
float4 Expand(float4 c, int size)
{
	if (size == 1) return float4(c.x, 1, 0, 0);
	if (size == 2) return float4(c.xy, 1, 0);
	if (size == 3) return float4(c.xyz, 1);
	return c;
}

float4 Select_Material(int source, float4 material, float4 vdiffuse, float4 vspecular)
{
	if (g_flags2.w != 0)
	{
#if HAS_DIFFUSE
		if (source == 1) return vdiffuse;
#endif
#if HAS_SPECULAR
		if (source == 2) return vspecular;
#endif
	}
	return material;
}

VSOut main(VSIn input)
{
	VSOut o;
	float4 tc[8];
	tc[0] = 0; tc[1] = 0; tc[2] = 0; tc[3] = 0; tc[4] = 0; tc[5] = 0; tc[6] = 0; tc[7] = 0;
#if TC_COUNT > 0
	tc[0] = Expand(input.tc0, TC0_SIZE);
#endif
#if TC_COUNT > 1
	tc[1] = Expand(input.tc1, TC1_SIZE);
#endif
#if TC_COUNT > 2
	tc[2] = Expand(input.tc2, TC2_SIZE);
#endif
#if TC_COUNT > 3
	tc[3] = Expand(input.tc3, TC3_SIZE);
#endif
#if TC_COUNT > 4
	tc[4] = Expand(input.tc4, TC4_SIZE);
#endif
#if TC_COUNT > 5
	tc[5] = Expand(input.tc5, TC5_SIZE);
#endif
#if TC_COUNT > 6
	tc[6] = Expand(input.tc6, TC6_SIZE);
#endif
#if TC_COUNT > 7
	tc[7] = Expand(input.tc7, TC7_SIZE);
#endif

	float4 vdiffuse = float4(1, 1, 1, 1);
	float4 vspecular = float4(0, 0, 0, 0);
#if HAS_DIFFUSE
	vdiffuse = input.diffuse;
#endif
#if HAS_SPECULAR
	vspecular = input.specular;
#endif

	float3 posv = float3(0, 0, 0);
	float3 nrm = float3(0, 0, 0);	// D3D8 lights a vertex without a normal with ambient and emissive only

#if HAS_RHW
	// Pretransformed vertices: screen pixels to clip space, with the D3D8 pixel center.
	float w = input.pos.w != 0 ? 1.0 / input.pos.w : 1.0;
	float x = (input.pos.x - 0.5 - g_viewport.x) * g_viewport.z - 1.0;
	float y = (input.pos.y - 0.5 - g_viewport.y) * g_viewport.w + 1.0;
	o.pos = float4(x * w, y * w, input.pos.z * w, w);
	o.diffuse = vdiffuse;
	o.specular = vspecular;
	o.fog = vspecular.a;
#else
	float4 pv = mul(float4(input.pos, 1), g_world_view);
	posv = pv.xyz;
	o.pos = mul(pv, g_projection);
	o.pos.xy += g_pixel_offset.xy * o.pos.w;
#if HAS_NORMAL
	nrm = mul(input.normal, (float3x3)g_world_view_it);
	if (g_flags0.z != 0)
		nrm = normalize(nrm);
#endif

	if (g_flags0.x != 0)
	{
		float4 md = Select_Material(g_flags1.x, g_mat_diffuse, vdiffuse, vspecular);
		float4 ma = Select_Material(g_flags1.y, g_mat_ambient, vdiffuse, vspecular);
		float4 ms = Select_Material(g_flags1.z, float4(g_mat_specular.rgb, 1), vdiffuse, vspecular);
		float4 me = Select_Material(g_flags1.w, g_mat_emissive, vdiffuse, vspecular);
		float power = g_mat_specular.w;

		float3 amb = 0;
		float3 dif = 0;
		float3 spc = 0;
		float3 view_dir = g_flags0.w != 0 ? normalize(-posv) : float3(0, 0, -1);

		for (int i = 0; i < g_flags0.y; ++i)
		{
			int type = (int)g_light_position[i].w;
			float3 l;
			float att = 1;
			if (type == 3)
			{
				l = -g_light_direction[i].xyz;
			}
			else
			{
				float3 d = g_light_position[i].xyz - posv;
				float dist = length(d);
				l = d / max(dist, 1e-6);
				if (dist > g_light_direction[i].w)
					continue;
				float4 a = g_light_atten[i];
				att = 1.0 / max(a.x + a.y * dist + a.z * dist * dist, 1e-6);
				if (type == 2)
				{
					float rho = dot(-l, g_light_direction[i].xyz);
					float cos_theta = g_light_spot[i].x;
					float cos_phi = g_light_spot[i].y;
					if (rho <= cos_phi)
						att = 0;
					else if (rho < cos_theta)
						att *= pow(saturate((rho - cos_phi) / max(cos_theta - cos_phi, 1e-6)), a.w);
				}
			}
			amb += g_light_ambient[i].rgb * att;
			float ndotl = dot(nrm, l);
			if (ndotl > 0)
			{
				dif += g_light_diffuse[i].rgb * ndotl * att;
				if (g_flags2.x != 0 && power > 0)
				{
					float3 h = normalize(view_dir + l);
					spc += g_light_specular[i].rgb * pow(saturate(dot(nrm, h)), power) * att;
				}
			}
		}
		o.diffuse.rgb = saturate(me.rgb + ma.rgb * (g_global_ambient.rgb + amb) + md.rgb * dif);
		o.diffuse.a = md.a;
		o.specular = float4(saturate(ms.rgb * spc), vspecular.a);
	}
	else
	{
		o.diffuse = vdiffuse;
		o.specular = vspecular;
	}

	// Fog factor, 1 = no fog.
	float fog_dist = g_flags2.z != 0 ? length(posv) : abs(posv.z);
	int fog_mode = g_flags2.y;
	if (fog_mode == 3)
		o.fog = saturate((g_fog.y - fog_dist) * g_fog.w);
	else if (fog_mode == 1)
		o.fog = saturate(exp(-g_fog.z * fog_dist));
	else if (fog_mode == 2)
		o.fog = saturate(exp(-(g_fog.z * fog_dist) * (g_fog.z * fog_dist)));
	else
		o.fog = 1;
#endif

	float4 outc[8];
	[unroll] for (int s = 0; s < 8; ++s)
	{
		int4 gen = g_tex_gen[s];
		float4 c;
		if (gen.y == 1)
			c = float4(nrm, 1);
		else if (gen.y == 2)
			c = float4(posv, 1);
		else if (gen.y == 3)
			c = float4(reflect(normalize(posv), nrm), 1);
		else
			c = tc[gen.x & 7];
		if (gen.z != 0)
			c = mul(c, g_tex_matrix[s]);
		outc[s] = c;
	}
	o.tex0 = outc[0]; o.tex1 = outc[1]; o.tex2 = outc[2]; o.tex3 = outc[3];
	o.tex4 = outc[4]; o.tex5 = outc[5]; o.tex6 = outc[6]; o.tex7 = outc[7];
	return o;
}
)HLSL";

static const char g_ps_source[] = R"HLSL(
Texture2D g_tex0 : register(t0);
Texture2D g_tex1 : register(t1);
Texture2D g_tex2 : register(t2);
Texture2D g_tex3 : register(t3);
Texture2D g_tex4 : register(t4);
Texture2D g_tex5 : register(t5);
Texture2D g_tex6 : register(t6);
Texture2D g_tex7 : register(t7);
TextureCube g_cube0 : register(t8);
TextureCube g_cube1 : register(t9);
TextureCube g_cube2 : register(t10);
TextureCube g_cube3 : register(t11);
TextureCube g_cube4 : register(t12);
TextureCube g_cube5 : register(t13);
TextureCube g_cube6 : register(t14);
TextureCube g_cube7 : register(t15);
SamplerState g_samp0 : register(s0);
SamplerState g_samp1 : register(s1);
SamplerState g_samp2 : register(s2);
SamplerState g_samp3 : register(s3);
SamplerState g_samp4 : register(s4);
SamplerState g_samp5 : register(s5);
SamplerState g_samp6 : register(s6);
SamplerState g_samp7 : register(s7);

float4 Arg(int a, float4 cur, float4 diff, float4 spec, float4 tex, float4 temp)
{
	int sel = a & 15;
	float4 r;
	if (sel == 0) r = diff;
	else if (sel == 1) r = cur;
	else if (sel == 2) r = tex;
	else if (sel == 3) r = g_tfactor;
	else if (sel == 4) r = spec;
	else r = temp;
	if (a & 0x10) r = 1 - r;
	if (a & 0x20) r = r.aaaa;
	return r;
}

float4 Op(int op, float4 a1, float4 a2, float4 a0, float4 cur, float4 diff, float4 tex)
{
	switch (op)
	{
	case 2: return a1;
	case 3: return a2;
	case 4: return a1 * a2;
	case 5: return a1 * a2 * 2;
	case 6: return a1 * a2 * 4;
	case 7: return a1 + a2;
	case 8: return a1 + a2 - 0.5;
	case 9: return (a1 + a2 - 0.5) * 2;
	case 10: return a1 - a2;
	case 11: return a1 + a2 - a1 * a2;
	case 12: return lerp(a2, a1, diff.a);
	case 13: return lerp(a2, a1, tex.a);
	case 14: return lerp(a2, a1, g_tfactor.a);
	case 15: return a1 + a2 * (1 - tex.a);
	case 16: return lerp(a2, a1, cur.a);
	case 17: return a1 * a2;
	case 18: return float4(a1.rgb + a1.a * a2.rgb, a1.a);
	case 19: return float4(a1.rgb * a2.rgb + a1.a, a1.a);
	case 20: return float4((1 - a1.a) * a2.rgb + a1.rgb, a1.a);
	case 21: return float4((1 - a1.rgb) * a2.rgb + a1.a, a1.a);
	case 24: return saturate(4 * dot(a1.rgb - 0.5, a2.rgb - 0.5)).xxxx;
	case 25: return a0 + a1 * a2;
	case 26: return lerp(a2, a1, a0);
	default: return a1;
	}
}

float4 Fetch(int s, float4 c, float4 dx, float4 dy)
{
	int4 misc = g_stage[s];
	if (misc.w == 0)
		return float4(1, 1, 1, 1);
	float4 t;
	if (misc.w == 2)
	{
		if (s == 0) t = g_cube0.SampleGrad(g_samp0, c.xyz, dx.xyz, dy.xyz);
		else if (s == 1) t = g_cube1.SampleGrad(g_samp1, c.xyz, dx.xyz, dy.xyz);
		else if (s == 2) t = g_cube2.SampleGrad(g_samp2, c.xyz, dx.xyz, dy.xyz);
		else if (s == 3) t = g_cube3.SampleGrad(g_samp3, c.xyz, dx.xyz, dy.xyz);
		else if (s == 4) t = g_cube4.SampleGrad(g_samp4, c.xyz, dx.xyz, dy.xyz);
		else if (s == 5) t = g_cube5.SampleGrad(g_samp5, c.xyz, dx.xyz, dy.xyz);
		else if (s == 6) t = g_cube6.SampleGrad(g_samp6, c.xyz, dx.xyz, dy.xyz);
		else t = g_cube7.SampleGrad(g_samp7, c.xyz, dx.xyz, dy.xyz);
	}
	else
	{
		if (s == 0) t = g_tex0.SampleGrad(g_samp0, c.xy, dx.xy, dy.xy);
		else if (s == 1) t = g_tex1.SampleGrad(g_samp1, c.xy, dx.xy, dy.xy);
		else if (s == 2) t = g_tex2.SampleGrad(g_samp2, c.xy, dx.xy, dy.xy);
		else if (s == 3) t = g_tex3.SampleGrad(g_samp3, c.xy, dx.xy, dy.xy);
		else if (s == 4) t = g_tex4.SampleGrad(g_samp4, c.xy, dx.xy, dy.xy);
		else if (s == 5) t = g_tex5.SampleGrad(g_samp5, c.xy, dx.xy, dy.xy);
		else if (s == 6) t = g_tex6.SampleGrad(g_samp6, c.xy, dx.xy, dy.xy);
		else t = g_tex7.SampleGrad(g_samp7, c.xy, dx.xy, dy.xy);
	}
	if (misc.y == 1) t.a = 1;
	else if (misc.y == 2) t = float4(t.rrr, 1);
	else if (misc.y == 3) t = float4(t.rrr, t.g);
	return t;
}

float4 Project(int s, float4 c)
{
	int p = g_stage[s].z;
	if (p == 0)
		return c;
	float q = p == 1 ? c.x : (p == 2 ? c.y : (p == 3 ? c.z : c.w));
	return float4(c.xyz / q, 1);
}

float4 main(VSOut input) : SV_Target
{
	float4 coords[8];
	coords[0] = Project(0, input.tex0);
	coords[1] = Project(1, input.tex1);
	coords[2] = Project(2, input.tex2);
	coords[3] = Project(3, input.tex3);
	coords[4] = Project(4, input.tex4);
	coords[5] = Project(5, input.tex5);
	coords[6] = Project(6, input.tex6);
	coords[7] = Project(7, input.tex7);

	float4 dx[8];
	float4 dy[8];
	[unroll] for (int g = 0; g < 8; ++g)
	{
		dx[g] = ddx(coords[g]);
		dy[g] = ddy(coords[g]);
	}

	float4 diff = input.diffuse;
	float4 spec = input.specular;
	float4 cur = diff;
	float4 temp = 0;

	[unroll] for (int s = 0; s < 8; ++s)
	{
		if (s >= g_ps_flags.w)
			break;
		int4 cop = g_color_op[s];
		int4 aop = g_alpha_op[s];
		float4 tex = Fetch(s, coords[s], dx[s], dy[s]);

		float4 c1 = Arg(cop.y, cur, diff, spec, tex, temp);
		float4 c2 = Arg(cop.z, cur, diff, spec, tex, temp);
		float4 c0 = Arg(cop.w, cur, diff, spec, tex, temp);
		float4 color = Op(cop.x, c1, c2, c0, cur, diff, tex);

		float alpha;
		if (cop.x == 24)
			alpha = color.r;
		else if (aop.x == 1)
			alpha = cur.a;
		else
		{
			float4 x1 = Arg(aop.y, cur, diff, spec, tex, temp);
			float4 x2 = Arg(aop.z, cur, diff, spec, tex, temp);
			float4 x0 = Arg(aop.w, cur, diff, spec, tex, temp);
			alpha = Op(aop.x, x1, x2, x0, cur, diff, tex).a;
		}

		float4 result = saturate(float4(color.rgb, alpha));
		if (g_stage[s].x == 5)
			temp = result;
		else
			cur = result;
	}

	if (g_ps_flags.z != 0)
		cur.rgb = saturate(cur.rgb + spec.rgb);
	if (g_ps_flags.x != 0)
		cur.rgb = lerp(g_fog_color.rgb, cur.rgb, saturate(input.fog));

	int func = g_ps_flags.y;
	if (func != 0 && func != 8)
	{
		float a = floor(cur.a * 255 + 0.5);
		float r = g_alpha_ref.x;
		bool ok;
		if (func == 1) ok = false;
		else if (func == 2) ok = a < r;
		else if (func == 3) ok = a == r;
		else if (func == 4) ok = a <= r;
		else if (func == 5) ok = a > r;
		else if (func == 6) ok = a != r;
		else ok = a >= r;
		if (!ok)
			discard;
	}
	return cur;
}
)HLSL";

static HRESULT Compile(const std::string & source, const char * entry, const char * target, const D3D_SHADER_MACRO * defines, ID3DBlob ** blob)
{
	ID3DBlob * errors = nullptr;
	HRESULT hr = D3DCompile(source.c_str(), source.size(), "d3d8on11", defines, nullptr, entry, target,
		D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, blob, &errors);
	if (FAILED(hr))
	{
		Log("Shader compile failed (%s): %s", target, errors ? (const char *)errors->GetBufferPointer() : "no message");
	}
	Safe_Release(errors);
	return hr;
}

// Brightness: the game's gamma ramp applied to the finished frame, so it also works in a window.
static const char g_gamma_source[] = R"HLSL(
Texture2D<float4> g_scene : register(t0);
Texture2D<float4> g_ramp : register(t1);
struct PostOut
{
	float4 pos : SV_Position;
};
PostOut vs_main(uint id : SV_VertexID)
{
	PostOut o;
	float2 uv = float2((id << 1) & 2, id & 2);
	o.pos = float4(uv * float2(2, -2) + float2(-1, 1), 0, 1);
	return o;
}
float4 ps_main(PostOut i) : SV_Target
{
	float3 c = saturate(g_scene.Load(int3(i.pos.xy, 0)).rgb);
	int3 idx = int3(c * 255.0 + 0.5);
	float r = g_ramp.Load(int3(idx.r, 0, 0)).r;
	float g = g_ramp.Load(int3(idx.g, 0, 0)).g;
	float b = g_ramp.Load(int3(idx.b, 0, 0)).b;
	return float4(r, g, b, 1);
}
)HLSL";

HRESULT Compile_Gamma_Shaders(ID3D11Device * device, ID3D11VertexShader ** vs, ID3D11PixelShader ** ps)
{
	std::string source = g_gamma_source;
	ID3DBlob * blob = nullptr;
	HRESULT hr = Compile(source, "vs_main", "vs_4_0", nullptr, &blob);
	if (FAILED(hr))
		return hr;
	hr = device->CreateVertexShader(blob->GetBufferPointer(), blob->GetBufferSize(), nullptr, vs);
	blob->Release();
	if (FAILED(hr))
		return hr;
	hr = Compile(source, "ps_main", "ps_4_0", nullptr, &blob);
	if (FAILED(hr))
		return hr;
	hr = device->CreatePixelShader(blob->GetBufferPointer(), blob->GetBufferSize(), nullptr, ps);
	blob->Release();
	return hr;
}

HRESULT Compile_Fixed_Function_Pixel_Shader(ID3D11Device * device, ID3D11PixelShader ** shader)
{
	std::string source = std::string(g_common_source) + g_ps_source;
	ID3DBlob * blob = nullptr;
	HRESULT hr = Compile(source, "main", "ps_4_0", nullptr, &blob);
	if (FAILED(hr))
		return hr;
	hr = device->CreatePixelShader(blob->GetBufferPointer(), blob->GetBufferSize(), nullptr, shader);
	blob->Release();
	return hr;
}

HRESULT Compile_Fixed_Function_Vertex_Shader(ID3D11Device * device, const VertexFormat & format, ID3D11VertexShader ** shader, ID3DBlob ** bytecode)
{
	char values[16][8];
	D3D_SHADER_MACRO defines[16];
	int count = 0;
	const char * names[12] = { "HAS_RHW", "HAS_NORMAL", "HAS_DIFFUSE", "HAS_SPECULAR", "TC_COUNT" };
	int numbers[5] = { format.rhw ? 1 : 0, format.normal ? 1 : 0, format.diffuse ? 1 : 0, format.specular ? 1 : 0, (int)format.tex_count };
	for (int i = 0; i < 5; ++i)
	{
		sprintf(values[count], "%d", numbers[i]);
		defines[count].Name = names[i];
		defines[count].Definition = values[count];
		++count;
	}
	static const char * tc_names[8] = { "TC0_SIZE", "TC1_SIZE", "TC2_SIZE", "TC3_SIZE", "TC4_SIZE", "TC5_SIZE", "TC6_SIZE", "TC7_SIZE" };
	for (int i = 0; i < 8; ++i)
	{
		sprintf(values[count], "%u", i < (int)format.tex_count ? format.tex_size[i] : 2u);
		defines[count].Name = tc_names[i];
		defines[count].Definition = values[count];
		++count;
	}
	defines[count].Name = nullptr;
	defines[count].Definition = nullptr;

	std::string source = std::string(g_common_source) + g_vs_source;
	HRESULT hr = Compile(source, "main", "vs_4_0", defines, bytecode);
	if (FAILED(hr))
		return hr;
	return device->CreateVertexShader((*bytecode)->GetBufferPointer(), (*bytecode)->GetBufferSize(), nullptr, shader);
}

HRESULT Compile_Translated_Vertex_Shader(ID3D11Device * device, const std::string & body, ID3D11VertexShader ** shader, ID3DBlob ** bytecode)
{
	std::string source = std::string(g_common_source) + body;
	HRESULT hr = Compile(source, "main", "vs_4_0", nullptr, bytecode);
	if (FAILED(hr))
	{
		Log("Translated vertex shader source:\n%s", body.c_str());
		return hr;
	}
	return device->CreateVertexShader((*bytecode)->GetBufferPointer(), (*bytecode)->GetBufferSize(), nullptr, shader);
}

HRESULT Compile_Translated_Pixel_Shader(ID3D11Device * device, const std::string & body, ID3D11PixelShader ** shader)
{
	std::string source = std::string(g_common_source) + body;
	ID3DBlob * blob = nullptr;
	HRESULT hr = Compile(source, "main", "ps_4_0", nullptr, &blob);
	if (FAILED(hr))
	{
		Log("Translated pixel shader source:\n%s", body.c_str());
		return hr;
	}
	hr = device->CreatePixelShader(blob->GetBufferPointer(), blob->GetBufferSize(), nullptr, shader);
	blob->Release();
	return hr;
}

// ---------------------------------------------------------------------------
// FVF decoding
// ---------------------------------------------------------------------------

bool Decode_FVF(DWORD fvf, VertexFormat & format)
{
	memset(&format, 0, sizeof(format));
	UINT offset = 0;
	DWORD position = fvf & D3DFVF_POSITION_MASK;
	switch (position)
	{
	case D3DFVF_XYZ: offset = 12; break;
	case D3DFVF_XYZRHW: offset = 16; format.rhw = true; break;
	case D3DFVF_XYZB1: offset = 16; break;
	case D3DFVF_XYZB2: offset = 20; break;
	case D3DFVF_XYZB3: offset = 24; break;
	case D3DFVF_XYZB4: offset = 28; break;
	case D3DFVF_XYZB5: offset = 32; break;
	default: return false;
	}
	if (fvf & D3DFVF_NORMAL)
	{
		format.normal = true;
		format.normal_offset = offset;
		offset += 12;
	}
	if (fvf & D3DFVF_PSIZE)
		offset += 4;
	if (fvf & D3DFVF_DIFFUSE)
	{
		format.diffuse = true;
		format.diffuse_offset = offset;
		offset += 4;
	}
	if (fvf & D3DFVF_SPECULAR)
	{
		format.specular = true;
		format.specular_offset = offset;
		offset += 4;
	}
	format.tex_count = (fvf & D3DFVF_TEXCOUNT_MASK) >> D3DFVF_TEXCOUNT_SHIFT;
	if (format.tex_count > 8)
		format.tex_count = 8;
	for (UINT i = 0; i < format.tex_count; ++i)
	{
		static const UINT sizes[4] = { 2, 3, 4, 1 };
		UINT size = sizes[(fvf >> (16 + i * 2)) & 3];
		format.tex_size[i] = size;
		format.tex_offset[i] = offset;
		offset += size * 4;
	}
	format.stride = offset;
	return true;
}

} // namespace d3d8on11
