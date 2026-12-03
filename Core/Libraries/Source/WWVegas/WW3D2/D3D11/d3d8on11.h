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

// Remaster @feature Modern renderer. A Direct3D 8 implementation built on Direct3D 11.
// DX8Wrapper calls D3D8On11_Create instead of d3d8.dll's Direct3DCreate8 when the
// player picks Renderer = DX11. The rest of the engine keeps talking D3D8.

#pragma once

struct IDirect3D8;

// Returns nullptr when Direct3D 11 is not available. The caller then uses d3d8.dll.
IDirect3D8 * D3D8On11_Create(unsigned sdk_version);

// Name of the GPU the D3D11 device runs on, for logs and the options screen.
const char * D3D8On11_Get_Adapter_Name();
