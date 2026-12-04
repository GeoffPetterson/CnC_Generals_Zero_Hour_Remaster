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

// TileData.cpp
// Class to handle tile data.
// Author: John Ahlquist, April 2001

#include "W3DDevice/GameClient/TileData.h"
#include "W3DDevice/GameClient/WorldHeightMap.h"



//
Int TileData::s_pixelExtent = ORIGINAL_TILE_PIXEL_EXTENT;

void TileData::setPixelExtent(Int extent)
{
	s_pixelExtent = (extent == MAX_TILE_PIXEL_EXTENT) ? MAX_TILE_PIXEL_EXTENT : ORIGINAL_TILE_PIXEL_EXTENT;
}

//
// TileData - create a new texture tile, with the full size data and its mips in one block.
//
TileData::TileData()
{
	m_extent = s_pixelExtent;
	m_levelCount = 0;
	Int total = 0;
	for (Int width = m_extent; width >= 1; width /= 2)
	{
		total += width * width * TILE_BYTES_PER_PIXEL;
		++m_levelCount;
	}
	UnsignedByte *data = NEW UnsignedByte[total];
	memset(data, 0, total);
	Int offset = 0;
	Int width = m_extent;
	for (Int i = 0; i < TILE_MIP_LEVELS; ++i)
	{
		if (i < m_levelCount)
		{
			m_levels[i] = data + offset;
			offset += width * width * TILE_BYTES_PER_PIXEL;
			width /= 2;
		}
		else
		{
			m_levels[i] = nullptr;
		}
	}
}

TileData::~TileData()
{
	delete [] m_levels[0];
}

Bool TileData::hasRGBDataForWidth(Int width)
{
	for (Int i = 0; i < m_levelCount; ++i)
	{
		if (width == (m_extent >> i))
			return(true);
	}
	return(false);
}

UnsignedByte * TileData::getRGBDataForWidth(Int width)
{
	for (Int i = 1; i < m_levelCount; ++i)
	{
		if (width == (m_extent >> i))
			return(m_levels[i]);
	}
	// default
	return(m_levels[0]);
}

void TileData::updateMips()
{
	for (Int i = 1; i < m_levelCount; ++i)
		doMip(m_levels[i - 1], m_extent >> (i - 1), m_levels[i]);
}

void TileData::doMip(UnsignedByte *pHiRes, Int hiRow, UnsignedByte *pLoRes)
{
	Int i, j;
	for (i=0; i<hiRow; i+=2) {
		for (j=0; j<hiRow; j+=2) {
			Int pxl;
			Int ndx = (j*hiRow+i)*TILE_BYTES_PER_PIXEL;
			Int loNdx = (j/2)*(hiRow/2) + (i/2);
			loNdx *= TILE_BYTES_PER_PIXEL;
			Int p;
			for (p=0; p<TILE_BYTES_PER_PIXEL; p++,ndx++,loNdx++) {
				pxl = pHiRes[ndx] + pHiRes[ndx+TILE_BYTES_PER_PIXEL] + pHiRes[ndx+TILE_BYTES_PER_PIXEL*hiRow] + pHiRes[ndx+TILE_BYTES_PER_PIXEL*hiRow+TILE_BYTES_PER_PIXEL] +2;
				pxl /= 4;
				pLoRes[loNdx] = pxl;
			}
		}
	}

}

