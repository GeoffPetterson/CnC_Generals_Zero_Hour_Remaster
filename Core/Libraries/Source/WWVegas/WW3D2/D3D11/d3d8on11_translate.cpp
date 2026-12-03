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

// Remaster @feature Modern renderer. Translates Direct3D 8 shader bytecode (vs_1_1 and
// ps_1_1 to ps_1_3) into HLSL. The translated vertex shader writes the same VSOut as the
// fixed function vertex shader, so translated and fixed function stages mix freely. The
// translated pixel shader still applies D3D8's fixed function fog and alpha test.

#include "d3d8on11_internal.h"
#include "d3d8on11_shaders.h"

#include <stdio.h>
#include <string>

namespace d3d8on11
{

namespace
{

enum RegisterType
{
	REG_TEMP = 0,
	REG_INPUT = 1,
	REG_CONST = 2,
	REG_ADDR_OR_TEXTURE = 3,
	REG_RASTOUT = 4,
	REG_ATTROUT = 5,
	REG_TEXCRDOUT = 6,
};

enum Opcode
{
	OP_NOP = 0, OP_MOV, OP_ADD, OP_SUB, OP_MAD, OP_MUL, OP_RCP, OP_RSQ, OP_DP3, OP_DP4, OP_MIN, OP_MAX,
	OP_SLT, OP_SGE, OP_EXP, OP_LOG, OP_LIT, OP_DST, OP_LRP, OP_FRC, OP_M4x4, OP_M4x3, OP_M3x4, OP_M3x3, OP_M3x2,
	OP_TEXCOORD = 64, OP_TEXKILL, OP_TEX, OP_TEXBEM, OP_TEXBEML, OP_TEXREG2AR, OP_TEXREG2GB,
	OP_EXPP = 78, OP_LOGP, OP_CND, OP_DEF,
	OP_CMP = 88,
	OP_PHASE = 0xFFFD, OP_COMMENT = 0xFFFE, OP_END = 0xFFFF,
};

std::string Format(const char * format, ...)
{
	char buffer[512];
	va_list args;
	va_start(args, format);
	vsnprintf(buffer, sizeof(buffer), format, args);
	va_end(args);
	return buffer;
}

class Translator
{
public:
	Translator(bool pixel) : m_pixel(pixel), m_ok(true)
	{
		memset(m_defined, 0, sizeof(m_defined));
		memset(m_defs, 0, sizeof(m_defs));
	}

	bool Run(const DWORD * function);
	const std::string & Code() const { return m_code; }
	const std::string & Error() const { return m_error; }
	bool Defined(int i) const { return m_defined[i]; }
	const float * Def(int i) const { return m_defs[i]; }

private:
	std::string Register(DWORD token, int offset = 0);
	std::string Source(DWORD token, int offset = 0);
	std::string Scalar(DWORD token) { return "(" + Source(token) + ").w"; }
	void Emit(DWORD dest, const std::string & expression);
	void Emit_Raw(const std::string & line) { m_code += "\t" + line + "\n"; }
	void Fail(const std::string & error)
	{
		if (m_ok)
			m_error = error;
		m_ok = false;
	}

	bool m_pixel;
	bool m_ok;
	std::string m_code;
	std::string m_error;
	bool m_defined[8];
	float m_defs[8][4];
};

std::string Translator::Register(DWORD token, int offset)
{
	int type = (token >> 28) & 7;
	int index = (int)(token & 0x7ff) + offset;
	switch (type)
	{
	case REG_TEMP:
		return Format("r%d", index);
	case REG_INPUT:
		return Format("v%d", index);
	case REG_CONST:
		if (m_pixel)
		{
			if (index < 8 && m_defined[index])
				return Format("k%d", index);
			return Format("pc[%d]", index & 7);
		}
		if (token & 0x2000)
			return Format("c[a0 + %d]", index);
		return Format("c[%d]", index);
	case REG_ADDR_OR_TEXTURE:
		return m_pixel ? Format("t%d", index) : std::string("a0");
	case REG_RASTOUT:
		return index == 0 ? "oPos" : (index == 1 ? "oFog" : "oPts");
	case REG_ATTROUT:
		return Format("oD%d", index);
	case REG_TEXCRDOUT:
		return Format("oT%d", index);
	}
	Fail(Format("register type %d", type));
	return "r0";
}

std::string Translator::Source(DWORD token, int offset)
{
	static const char components[4] = { 'x', 'y', 'z', 'w' };
	std::string reg = Register(token, offset);
	DWORD swizzle = (token >> 16) & 0xff;
	std::string value = reg + ".";
	for (int i = 0; i < 4; ++i)
		value += components[(swizzle >> (i * 2)) & 3];

	switch ((token >> 24) & 0xf)
	{
	case 0: return value;
	case 1: return "(-" + value + ")";
	case 2: return "(" + value + " - 0.5)";
	case 3: return "(0.5 - " + value + ")";
	case 4: return "(2.0 * (" + value + " - 0.5))";
	case 5: return "(-2.0 * (" + value + " - 0.5))";
	case 6: return "(1.0 - " + value + ")";
	case 7: return "(2.0 * " + value + ")";
	case 8: return "(-2.0 * " + value + ")";
	}
	Fail(Format("source modifier %u", (unsigned)((token >> 24) & 0xf)));
	return value;
}

void Translator::Emit(DWORD dest, const std::string & expression)
{
	int type = (dest >> 28) & 7;
	DWORD mask = (dest >> 16) & 0xf;
	std::string mask_text;
	if (mask & 1) mask_text += 'x';
	if (mask & 2) mask_text += 'y';
	if (mask & 4) mask_text += 'z';
	if (mask & 8) mask_text += 'w';
	if (mask_text.empty())
		return;

	if (!m_pixel && type == REG_ADDR_OR_TEXTURE)
	{
		// mov a0.x: the address register takes the floor of the value.
		Emit_Raw("a0 = (int)floor((" + expression + ").x + 0.0001);");
		return;
	}

	std::string value = "(" + expression + ")";
	if (m_pixel)
	{
		switch ((dest >> 24) & 0xf)
		{
		case 0: break;
		case 1: value = "(" + value + " * 2.0)"; break;
		case 2: value = "(" + value + " * 4.0)"; break;
		case 3: value = "(" + value + " * 8.0)"; break;
		case 0xF: value = "(" + value + " * 0.5)"; break;
		case 0xE: value = "(" + value + " * 0.25)"; break;
		case 0xD: value = "(" + value + " * 0.125)"; break;
		default: Fail("instruction shift"); break;
		}
	}
	if ((dest >> 20) & 1)
		value = "saturate(" + value + ")";
	else if (m_pixel)
		value = "clamp(" + value + ", -1.0, 1.0)";	// ps_1_x registers hold [-1, 1]

	Emit_Raw(Register(dest) + "." + mask_text + " = (" + value + ")." + mask_text + ";");
}

bool Translator::Run(const DWORD * function)
{
	const DWORD * token = function + 1;
	for (int guard = 0; guard < 4096 && m_ok; ++guard)
	{
		DWORD instruction = *token;
		DWORD op = instruction & 0xffff;
		if (op == OP_END)
			return true;
		if (op == OP_COMMENT)
		{
			token += 1 + ((instruction >> 16) & 0x7fff);
			continue;
		}
		++token;

		const DWORD * p = token;
		switch (op)
		{
		case OP_NOP:
			break;
		case OP_MOV: Emit(p[0], Source(p[1])); token += 2; break;
		case OP_ADD: Emit(p[0], Source(p[1]) + " + " + Source(p[2])); token += 3; break;
		case OP_SUB: Emit(p[0], Source(p[1]) + " - " + Source(p[2])); token += 3; break;
		case OP_MAD: Emit(p[0], Source(p[1]) + " * " + Source(p[2]) + " + " + Source(p[3])); token += 4; break;
		case OP_MUL: Emit(p[0], Source(p[1]) + " * " + Source(p[2])); token += 3; break;
		case OP_RCP: Emit(p[0], "(1.0 / " + Scalar(p[1]) + ").xxxx"); token += 2; break;
		case OP_RSQ: Emit(p[0], "rsqrt(abs(" + Scalar(p[1]) + ")).xxxx"); token += 2; break;
		case OP_DP3: Emit(p[0], "dot((" + Source(p[1]) + ").xyz, (" + Source(p[2]) + ").xyz).xxxx"); token += 3; break;
		case OP_DP4: Emit(p[0], "dot(" + Source(p[1]) + ", " + Source(p[2]) + ").xxxx"); token += 3; break;
		case OP_MIN: Emit(p[0], "min(" + Source(p[1]) + ", " + Source(p[2]) + ")"); token += 3; break;
		case OP_MAX: Emit(p[0], "max(" + Source(p[1]) + ", " + Source(p[2]) + ")"); token += 3; break;
		case OP_SLT: Emit(p[0], "float4(" + Source(p[1]) + " < " + Source(p[2]) + ")"); token += 3; break;
		case OP_SGE: Emit(p[0], "float4(" + Source(p[1]) + " >= " + Source(p[2]) + ")"); token += 3; break;
		case OP_EXP: Emit(p[0], "exp2(" + Scalar(p[1]) + ").xxxx"); token += 2; break;
		case OP_LOG: Emit(p[0], "log2(abs(" + Scalar(p[1]) + ")).xxxx"); token += 2; break;
		case OP_EXPP:
		{
			std::string s = Scalar(p[1]);
			Emit(p[0], "float4(exp2(floor(" + s + ")), frac(" + s + "), exp2(" + s + "), 1.0)");
			token += 2;
			break;
		}
		case OP_LOGP:
		{
			std::string s = "abs(" + Scalar(p[1]) + ")";
			Emit(p[0], "float4(floor(log2(" + s + ")), " + s + " / exp2(floor(log2(" + s + "))), log2(" + s + "), 1.0)");
			token += 2;
			break;
		}
		case OP_LIT:
		{
			std::string s = Source(p[1]);
			Emit(p[0], "float4(1.0, max(" + s + ".x, 0.0), (" + s + ".x > 0.0) ? pow(max(" + s + ".y, 0.0), clamp(" + s
				+ ".w, -128.0, 128.0)) : 0.0, 1.0)");
			token += 2;
			break;
		}
		case OP_DST:
		{
			std::string a = Source(p[1]), b = Source(p[2]);
			Emit(p[0], "float4(1.0, " + a + ".y * " + b + ".y, " + a + ".z, " + b + ".w)");
			token += 3;
			break;
		}
		case OP_LRP: Emit(p[0], "lerp(" + Source(p[3]) + ", " + Source(p[2]) + ", " + Source(p[1]) + ")"); token += 4; break;
		case OP_FRC: Emit(p[0], "frac(" + Source(p[1]) + ")"); token += 2; break;
		case OP_CND: Emit(p[0], "((" + Source(p[1]) + ") > 0.5 ? (" + Source(p[2]) + ") : (" + Source(p[3]) + "))"); token += 4; break;
		case OP_CMP: Emit(p[0], "((" + Source(p[1]) + ") >= 0.0 ? (" + Source(p[2]) + ") : (" + Source(p[3]) + "))"); token += 4; break;
		case OP_M4x4:
		case OP_M4x3:
		case OP_M3x4:
		case OP_M3x3:
		case OP_M3x2:
		{
			int rows = (op == OP_M4x4 || op == OP_M3x4) ? 4 : (op == OP_M3x2 ? 2 : 3);
			bool three = op != OP_M4x4 && op != OP_M4x3;
			std::string a = Source(p[1]);
			std::string value = "float4(";
			for (int i = 0; i < 4; ++i)
			{
				if (i)
					value += ", ";
				if (i >= rows)
					value += "0.0";
				else if (three)
					value += "dot((" + a + ").xyz, (" + Source(p[2], i) + ").xyz)";
				else
					value += "dot(" + a + ", " + Source(p[2], i) + ")";
			}
			Emit(p[0], value + ")");
			token += 3;
			break;
		}
		case OP_DEF:
		{
			int index = (int)(p[0] & 0x7ff);
			if (index < 8)
			{
				m_defined[index] = true;
				memcpy(m_defs[index], &p[1], 16);
			}
			token += 5;
			break;
		}
		case OP_TEX:
		{
			int n = (int)(p[0] & 0x7ff);
			Emit_Raw(Format("t%d = Tex%d(Proj(%d, input.tex%d));", n, n, n, n));
			token += 1;
			break;
		}
		case OP_TEXCOORD:
		{
			int n = (int)(p[0] & 0x7ff);
			Emit_Raw(Format("t%d = float4(saturate(input.tex%d.xyz), 1.0);", n, n));
			token += 1;
			break;
		}
		case OP_TEXKILL:
		{
			int n = (int)(p[0] & 0x7ff);
			Emit_Raw(Format("clip(input.tex%d.xyz);", n));
			token += 1;
			break;
		}
		case OP_TEXBEM:
		case OP_TEXBEML:
		{
			int n = (int)(p[0] & 0x7ff);
			int m = (int)(p[1] & 0x7ff);
			Emit_Raw(Format("t%d = Tex%d(float4(input.tex%d.xy + float2(g_bump[%d].x * t%d.x + g_bump[%d].z * t%d.y, "
				"g_bump[%d].y * t%d.x + g_bump[%d].w * t%d.y), 0.0, 1.0));", n, n, n, n, m, n, m, n, m, n, m));
			if (op == OP_TEXBEML)
				Emit_Raw(Format("t%d.rgb *= saturate(t%d.z * g_bump_l[%d].x + g_bump_l[%d].y);", n, m, n, n));
			token += 2;
			break;
		}
		case OP_TEXREG2AR:
		case OP_TEXREG2GB:
		{
			int n = (int)(p[0] & 0x7ff);
			int m = (int)(p[1] & 0x7ff);
			Emit_Raw(Format(op == OP_TEXREG2AR ? "t%d = Tex%d(float4(t%d.w, t%d.x, 0.0, 1.0));" : "t%d = Tex%d(float4(t%d.y, t%d.z, 0.0, 1.0));",
				n, n, m, m));
			token += 2;
			break;
		}
		default:
			Fail(Format("opcode %u", (unsigned)op));
			break;
		}
	}
	if (m_ok)
		Fail("no end token");
	return false;
}

const char g_translated_vs_prelude[] = R"HLSL(
cbuffer VSShaderConstants : register(b2)
{
	float4 c[96];
};
)HLSL";

const char g_translated_ps_prelude[] = R"HLSL(
cbuffer PSShaderConstants : register(b3)
{
	float4 pc[8];
};
Texture2D g_tex0 : register(t0);
Texture2D g_tex1 : register(t1);
Texture2D g_tex2 : register(t2);
Texture2D g_tex3 : register(t3);
TextureCube g_cube0 : register(t8);
TextureCube g_cube1 : register(t9);
TextureCube g_cube2 : register(t10);
TextureCube g_cube3 : register(t11);
SamplerState g_samp0 : register(s0);
SamplerState g_samp1 : register(s1);
SamplerState g_samp2 : register(s2);
SamplerState g_samp3 : register(s3);

float4 Swz(int s, float4 t)
{
	int m = g_stage[s].y;
	if (m == 1) t.a = 1;
	else if (m == 2) t = float4(t.rrr, 1);
	else if (m == 3) t = float4(t.rrr, t.g);
	return t;
}

float4 Proj(int s, float4 c)
{
	int p = g_stage[s].z;
	if (p == 0)
		return c;
	float q = p == 1 ? c.x : (p == 2 ? c.y : (p == 3 ? c.z : c.w));
	return float4(c.xyz / q, 1);
}

float4 Tex0(float4 c) { return Swz(0, g_stage[0].w == 2 ? g_cube0.Sample(g_samp0, c.xyz) : g_tex0.Sample(g_samp0, c.xy)); }
float4 Tex1(float4 c) { return Swz(1, g_stage[1].w == 2 ? g_cube1.Sample(g_samp1, c.xyz) : g_tex1.Sample(g_samp1, c.xy)); }
float4 Tex2(float4 c) { return Swz(2, g_stage[2].w == 2 ? g_cube2.Sample(g_samp2, c.xyz) : g_tex2.Sample(g_samp2, c.xy)); }
float4 Tex3(float4 c) { return Swz(3, g_stage[3].w == 2 ? g_cube3.Sample(g_samp3, c.xyz) : g_tex3.Sample(g_samp3, c.xy)); }

float4 Finish(float4 cur, float fog)
{
	if (g_ps_flags.x != 0)
		cur.rgb = lerp(g_fog_color.rgb, cur.rgb, saturate(fog));
	int func = g_ps_flags.y;
	if (func != 0 && func != 8)
	{
		float a = floor(saturate(cur.a) * 255 + 0.5);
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

struct DeclType
{
	DXGI_FORMAT format;
	UINT size;
	const char * hlsl_type;
};

bool Decl_Type(DWORD type, DeclType & out)
{
	switch (type)
	{
	case 0: out.format = DXGI_FORMAT_R32_FLOAT; out.size = 4; out.hlsl_type = "float4"; return true;
	case 1: out.format = DXGI_FORMAT_R32G32_FLOAT; out.size = 8; out.hlsl_type = "float4"; return true;
	case 2: out.format = DXGI_FORMAT_R32G32B32_FLOAT; out.size = 12; out.hlsl_type = "float4"; return true;
	case 3: out.format = DXGI_FORMAT_R32G32B32A32_FLOAT; out.size = 16; out.hlsl_type = "float4"; return true;
	case 4: out.format = DXGI_FORMAT_B8G8R8A8_UNORM; out.size = 4; out.hlsl_type = "float4"; return true;
	case 5: out.format = DXGI_FORMAT_R8G8B8A8_UINT; out.size = 4; out.hlsl_type = "uint4"; return true;
	case 6: out.format = DXGI_FORMAT_R16G16_SINT; out.size = 4; out.hlsl_type = "int2"; return true;
	case 7: out.format = DXGI_FORMAT_R16G16B16A16_SINT; out.size = 8; out.hlsl_type = "int4"; return true;
	}
	return false;
}

} // namespace

bool Translate_Vertex_Shader(const DWORD * declaration, const DWORD * function, TranslatedVertexShader & out)
{
	out.hlsl.clear();
	out.element_count = 0;
	out.constants.clear();
	if (!declaration || !function || (function[0] & 0xffff0000) != 0xfffe0000 || function[0] > 0xfffe0101)
	{
		Log("Vertex shader version 0x%08x not supported", function ? (unsigned)function[0] : 0u);
		return false;
	}

	// Input registers from the declaration. Only stream 0 is used by the game.
	std::string inputs = "struct TranslatedVSIn\n{\n";
	std::string loads;
	UINT offset = 0;
	UINT stream = 0;
	const DWORD * t = declaration;
	for (int guard = 0; guard < 256 && *t != 0xFFFFFFFF; ++guard)
	{
		DWORD value = *t;
		DWORD kind = (value >> 29) & 7;
		if (kind == 0)
		{
			++t;
		}
		else if (kind == 1)
		{
			if (value & 0x10000000)
			{
				Log("Vertex shader declaration uses the tessellator");
				return false;
			}
			stream = value & 0xf;
			offset = 0;
			++t;
		}
		else if (kind == 2)
		{
			if (value & 0x10000000)
			{
				offset += ((value >> 16) & 0xf) * 4;
			}
			else
			{
				DWORD reg = value & 0x1f;
				DeclType type;
				if (stream != 0 || reg >= 16 || !Decl_Type((value >> 16) & 0xf, type) || out.element_count >= 16)
				{
					Log("Vertex shader declaration token 0x%08x not supported", (unsigned)value);
					return false;
				}
				D3D11_INPUT_ELEMENT_DESC & e = out.elements[out.element_count++];
				e.SemanticName = "V";
				e.SemanticIndex = reg;
				e.Format = type.format;
				e.InputSlot = 0;
				e.AlignedByteOffset = offset;
				e.InputSlotClass = D3D11_INPUT_PER_VERTEX_DATA;
				e.InstanceDataStepRate = 0;
				offset += type.size;
				inputs += Format("\t%s in%u : V%u;\n", type.hlsl_type, (unsigned)reg, (unsigned)reg);
				if (type.hlsl_type[0] == 'u' && type.hlsl_type[4] == '4')
					loads += Format("\tv%u = float4(input.in%u);\n", (unsigned)reg, (unsigned)reg);
				else if (type.hlsl_type[3] == '2')
					loads += Format("\tv%u = float4(input.in%u, 0.0, 1.0);\n", (unsigned)reg, (unsigned)reg);
				else
					loads += Format("\tv%u = float4(input.in%u);\n", (unsigned)reg, (unsigned)reg);
			}
			++t;
		}
		else if (kind == 4)
		{
			DWORD count = (value >> 25) & 0xf;
			DWORD address = value & 0x7f;
			for (DWORD i = 0; i < count; ++i)
			{
				TranslatedVertexShader::Constant constant;
				constant.index = address + i;
				memcpy(constant.value, t + 1 + i * 4, 16);
				out.constants.push_back(constant);
			}
			t += 1 + count * 4;
		}
		else if (kind == 5)
		{
			t += 1 + ((value >> 24) & 0x1f);
		}
		else
		{
			Log("Vertex shader declaration token 0x%08x not supported", (unsigned)value);
			return false;
		}
	}
	inputs += "};\n";

	Translator translator(false);
	if (!translator.Run(function))
	{
		Log("Vertex shader translation failed: %s", translator.Error().c_str());
		return false;
	}

	out.hlsl = g_translated_vs_prelude;
	out.hlsl += inputs;
	out.hlsl += "VSOut main(TranslatedVSIn input)\n{\n";
	out.hlsl += "\tfloat4 v0 = 0, v1 = 0, v2 = 0, v3 = 0, v4 = 0, v5 = 0, v6 = 0, v7 = 0;\n";
	out.hlsl += "\tfloat4 v8 = 0, v9 = 0, v10 = 0, v11 = 0, v12 = 0, v13 = 0, v14 = 0, v15 = 0;\n";
	out.hlsl += "\tfloat4 r0 = 0, r1 = 0, r2 = 0, r3 = 0, r4 = 0, r5 = 0, r6 = 0, r7 = 0, r8 = 0, r9 = 0, r10 = 0, r11 = 0;\n";
	out.hlsl += "\tint a0 = 0;\n";
	out.hlsl += "\tfloat4 oPos = float4(0, 0, 0, 1), oFog = 1, oPts = 0, oD0 = 1, oD1 = 0;\n";
	out.hlsl += "\tfloat4 oT0 = 0, oT1 = 0, oT2 = 0, oT3 = 0, oT4 = 0, oT5 = 0, oT6 = 0, oT7 = 0;\n";
	out.hlsl += loads;
	out.hlsl += translator.Code();
	out.hlsl +=
		"\tVSOut o;\n"
		"\to.pos = oPos;\n"
		"\to.pos.xy += g_pixel_offset.xy * o.pos.w;\n"
		"\to.diffuse = saturate(oD0);\n"
		"\to.specular = saturate(oD1);\n"
		"\to.tex0 = oT0; o.tex1 = oT1; o.tex2 = oT2; o.tex3 = oT3;\n"
		"\to.tex4 = oT4; o.tex5 = oT5; o.tex6 = oT6; o.tex7 = oT7;\n"
		"\to.fog = saturate(oFog.x);\n"
		"\treturn o;\n"
		"}\n";
	return true;
}

bool Translate_Pixel_Shader(const DWORD * function, std::string & hlsl)
{
	hlsl.clear();
	if (!function || (function[0] & 0xffff0000) != 0xffff0000 || function[0] < 0xffff0101 || function[0] > 0xffff0103)
	{
		Log("Pixel shader version 0x%08x not supported", function ? (unsigned)function[0] : 0u);
		return false;
	}

	Translator translator(true);
	if (!translator.Run(function))
	{
		Log("Pixel shader translation failed: %s", translator.Error().c_str());
		return false;
	}

	hlsl = g_translated_ps_prelude;
	hlsl += "float4 main(VSOut input) : SV_Target\n{\n";
	hlsl += "\tfloat4 v0 = saturate(input.diffuse);\n";
	hlsl += "\tfloat4 v1 = saturate(input.specular);\n";
	hlsl += "\tfloat4 t0 = 0, t1 = 0, t2 = 0, t3 = 0, r0 = 0, r1 = 0;\n";
	for (int i = 0; i < 8; ++i)
	{
		if (!translator.Defined(i))
			continue;
		const float * d = translator.Def(i);
		hlsl += Format("\tconst float4 k%d = float4(%.9g, %.9g, %.9g, %.9g);\n", i, d[0], d[1], d[2], d[3]);
	}
	hlsl += translator.Code();
	hlsl += "\treturn Finish(r0, input.fog);\n}\n";
	return true;
}

} // namespace d3d8on11
