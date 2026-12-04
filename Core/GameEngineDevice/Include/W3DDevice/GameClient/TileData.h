/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2025 Electronic Arts Inc.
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

////////////////////////////////////////////////////////////////////////////////
//																																						//
//  (c) 2001-2003 Electronic Arts Inc.																				//
//																																						//
////////////////////////////////////////////////////////////////////////////////

// TileData.h
// Class to hold 1 tile's data.
// Author: John Ahlquist, April 2001

#pragma once

#include "Lib/BaseType.h"
#include "WWLib/refcount.h"
#include "Common/AsciiString.h"

typedef struct {
	Int blendNdx;
	UnsignedByte horiz;
	UnsignedByte vert;
	UnsignedByte rightDiagonal;
	UnsignedByte leftDiagonal;
	UnsignedByte inverted;
	UnsignedByte longDiagonal;
	Int customBlendEdgeClass; // Class of texture for a blend edge.  -1 means use alpha.
} TBlendTileInfo;

#define INVERTED_MASK	0x1		//AND this with TBlendTileInfo.inverted to get actual inverted state
#define FLIPPED_MASK	0x2		//AND this with TBlendTileInfo.inverted to get forced flip state (for horizontal/vertical flips).
// Remaster @feature HD terrain. The tile size is picked once at startup: 64 pixels for the original
// terrain textures, 128 for the HD ones. It never changes while a map is loaded.
#define ORIGINAL_TILE_PIXEL_EXTENT 64
#define MAX_TILE_PIXEL_EXTENT 128
#define TILE_PIXEL_EXTENT (TileData::pixelExtent())
#define TILE_BYTES_PER_PIXEL 4
#define DATA_LEN_BYTES (TILE_PIXEL_EXTENT*TILE_PIXEL_EXTENT*TILE_BYTES_PER_PIXEL)
#define DATA_LEN_PIXELS (TILE_PIXEL_EXTENT*TILE_PIXEL_EXTENT)
#define MAX_DATA_LEN_BYTES (MAX_TILE_PIXEL_EXTENT*MAX_TILE_PIXEL_EXTENT*TILE_BYTES_PER_PIXEL)
#define TILE_PIXEL_EXTENT_MIP1 (TILE_PIXEL_EXTENT/2)
#define TEXTURE_WIDTH (TileData::textureWidth()) // 2048 for 64 pixel tiles (was 1024 jba)
#define TILE_MIP_LEVELS 8

/** This class holds the bitmap data from the .tga texture files.  It is used to
create the D3D texture in the game and 3d windows, and to create DIB data for the
2d window. */
class TileData : public RefCountClass
{
protected:

	// data is bgrabgrabgra to be compatible with windows blt. jba.
	// Also, first byte is lower left pixel, not upper left pixel.
	// so 0,0 is lower left, not upper left.
	// m_levels[0] is the full size tile, each next level is a mipped down copy half the width.
	UnsignedByte *m_levels[TILE_MIP_LEVELS];
	Int m_levelCount;
	Int m_extent;

	static Int s_pixelExtent;

public:
	ICoord2D	m_tileLocationInTexture;


protected:
	/** doMip - generates the next mip level mipping pHiRes down to pLoRes.
				pLoRes is 1/2 the width of pHiRes, and both are square. */
	static void doMip(UnsignedByte *pHiRes, Int hiRow, UnsignedByte *pLoRes);

	virtual ~TileData();

public:
	TileData();

public:
	static Int pixelExtent() { return s_pixelExtent; }
	static Int textureWidth() { return s_pixelExtent * 32; }
	/// Set once at startup, before any terrain loads: 64, or 128 for HD terrain.
	static void setPixelExtent(Int extent);

	UnsignedByte *getDataPtr() {return(m_levels[0]);};
	static Int dataLen() {return(DATA_LEN_BYTES);};

	void updateMips();

	Bool hasRGBDataForWidth(Int width);
	UnsignedByte *getRGBDataForWidth(Int width);
};
