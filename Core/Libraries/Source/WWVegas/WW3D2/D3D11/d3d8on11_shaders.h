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

// Remaster @feature Modern renderer. Fixed function shader generation and FVF decoding.

#pragma once

struct ID3D10Blob;
typedef ID3D10Blob ID3DBlob;

namespace d3d8on11
{

struct VertexFormat
{
	bool rhw;
	bool normal;
	bool diffuse;
	bool specular;
	UINT normal_offset;
	UINT diffuse_offset;
	UINT specular_offset;
	UINT tex_count;
	UINT tex_size[8];
	UINT tex_offset[8];
	UINT stride;
};

bool Decode_FVF(DWORD fvf, VertexFormat & format);
HRESULT Compile_Fixed_Function_Pixel_Shader(ID3D11Device * device, ID3D11PixelShader ** shader);
HRESULT Compile_Fixed_Function_Vertex_Shader(ID3D11Device * device, const VertexFormat & format, ID3D11VertexShader ** shader, ID3DBlob ** bytecode);
HRESULT Compile_Gamma_Shaders(ID3D11Device * device, ID3D11VertexShader ** vs, ID3D11PixelShader ** ps);

// D3D8 shader bytecode translation (d3d8on11_translate.cpp).
struct TranslatedVertexShader
{
	struct Constant
	{
		UINT index;
		float value[4];
	};
	std::string hlsl;
	D3D11_INPUT_ELEMENT_DESC elements[16];
	UINT element_count;
	std::vector<Constant> constants;	// constants loaded by the declaration
};

bool Translate_Vertex_Shader(const DWORD * declaration, const DWORD * function, TranslatedVertexShader & out);
bool Translate_Pixel_Shader(const DWORD * function, std::string & hlsl);
HRESULT Compile_Translated_Vertex_Shader(ID3D11Device * device, const std::string & body, ID3D11VertexShader ** shader, ID3DBlob ** bytecode);
HRESULT Compile_Translated_Pixel_Shader(ID3D11Device * device, const std::string & body, ID3D11PixelShader ** shader);

} // namespace d3d8on11
