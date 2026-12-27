#include "PlaceSupport.h"

#include <stdio.h>  /* For sprintf */
#include <string.h> /* For strlen */

#include <Lionhead/LH3DLib/development/LH3DIsland.h>
#include <Lionhead/LH3DLib/development/LH3DLine.h> /* For LH3DLine::AddLine */
#include <Lionhead/LH3DLib/development/LH3DTech.h> /* For LH3DTech::ProjectPoint */
#include <Lionhead/LH3DLib/development/LH3DText.h> /* For struct GatheringText */
#include <Lionhead/LH3DLib/development/LHPoint.h>  /* For struct LHPoint */
#include <Lionhead/LH3DLib/development/LHRegion.h> /* For struct LHRegion */
#include <Lionhead/LHLib/ver5.0/LHSystem.h>        /* For LHSys */

#include "GameTimeConstants.h"
#include "ColourConstants.h"
#include <Lionhead/LH3DLib/development/RPHolder.h>
#include "EditorIconBase.h" /* For EditorIconBase::DrawBox */
#include "Game.h"           /* For GGame::g_game */
#include "Interface.h"
#include "InterfaceStatus.h"
#include "Landscape.h"
#include "MapCoords.h" /* For struct MapCoords */

// BW1W120 00d47844 BW1M119 01b42cec
static LH3DColor Maroon(0x7c, 0x2b, 0x40);

#ifndef VERSION_BW1W100
bool PlaceRegion::Process(const MapCoords& pos, bool32_t select, bool32_t cancel)
{
	if (cancel)
	{
		Selecting = false;
		return false;
	}
	if (Selecting)
	{
		End = pos.GetLHPoint();
		if (select)
		{
			Selecting = false;
			return true;
		}
	}
	else if (select)
	{
		Start = pos.GetLHPoint();
		Selecting = true;
	}
	return false;
}

void PlaceRegion::Draw()
{
	if (Selecting)
	{
		DrawRegion(GetMin(), GetWidth(), GetDepth(), &Color);
	}
}

void PlaceRegion::ForEachPoint(bool32_t (*callback)(const MapCoords&), float step)
{
	LHPoint lower = GetMin();
	LHPoint upper = GetMax();
	LHPoint point = lower;
	point.y = 0.0f;
	for (; point.x < upper.x; point.x += step)
	{
		for (point.z = lower.z; point.z < upper.z; point.z += step)
		{
			MapCoords pos(point);
			if (!callback(pos))
			{
				return;
			}
		}
	}
}

LHPoint PlaceRegion::GetMin()
{
	LHPoint point;
	point.x = min(Start.x, End.x);
	point.z = min(Start.z, End.z);
	LH3DIsland::GetAltitude(point);
	point.y = 0.0f;
	return point;
}

LHPoint PlaceRegion::GetMax()
{
	LHPoint point;
	point.x = max(Start.x, End.x);
	point.z = max(Start.z, End.z);
	LH3DIsland::GetAltitude(point);
	point.y = 0.0f;
	return point;
}

MapCoords PlaceRegion::GetMinCoords()
{
	MapCoords coords;
	GLandscape::ConvertLandscapePointToMapCoord(GetMin(), coords);
	return coords;
}

MapCoords PlaceRegion::GetMaxCoords()
{
	MapCoords coords;
	GLandscape::ConvertLandscapePointToMapCoord(GetMax(), coords);
	return coords;
}

float PlaceRegion::GetWidth()
{
	return GetMax().x - GetMin().x;
}

float PlaceRegion::GetDepth()
{
	return GetMax().z - GetMin().z;
}

bool PlaceRegion::Contains(const MapCoords& pos)
{
	LHPoint lower = GetMin();
	LHPoint upper = GetMax();
	LHPoint point = pos.GetLHPoint();
	if (point.x >= lower.x && point.x < upper.x && point.z >= lower.z && point.z < upper.z)
	{
		return true;
	}
	return false;
}

void PlaceRegion::DrawRegion(const LHPoint& start, float width, float depth, LH3DColor* color)
{
	float   stepX = width > 0.0f ? MAP_COORDS_METRES_PER_CELL : -MAP_COORDS_METRES_PER_CELL;
	float   stepZ = depth > 0.0f ? MAP_COORDS_METRES_PER_CELL : -MAP_COORDS_METRES_PER_CELL;
	LHPoint from = start;
	from.y += LH3DIsland::GetAltitude(from);
	LHPoint to = from;
	to.y += PLACE_REGION_MARKER_HEIGHT;
	LH3DLine::AddLine(from, to, color, NULL);
	from.Set(from.x + width, from.y, from.z + depth);
	to = from;
	to.y += PLACE_REGION_MARKER_HEIGHT;
	LH3DLine::AddLine(from, to, color, NULL);

	if (width != 0.0f || depth != 0.0f)
	{
		from = start;
		to = start;
		to.x = from.x + width;
		to.z = from.z + depth;
		for (float height = 0.0f; height < PLACE_REGION_EDGE_HEIGHT; height += PLACE_REGION_EDGE_SPACING)
		{
			from.y = height;
			to.y = height;
			DrawEdge(from, from.x + width, from.z, stepX, 0.0f, height, color);
			DrawEdge(from, from.x, from.z + depth, 0.0f, stepZ, height, color);
			DrawEdge(to, to.x - width, to.z, -stepX, 0.0f, height, color);
			DrawEdge(to, to.x, to.z - depth, 0.0f, -stepZ, height, color);
		}
	}
}

void PlaceRegion::DrawEdge(const LHPoint& start, float end_x, float end_z, float step_x, float step_z, float height,
                           LH3DColor* color)
{
	LHPoint from = start;
	from.y = LH3DIsland::GetAltitude(from) + height;
	float x = from.x;
	float z = from.z;
	while ((x != end_x || step_x == 0.0f) && (z != end_z || step_z == 0.0f))
	{
		x = step_x < 0.0 ? max(x + step_x, end_x) : min(x + step_x, end_x);
		z = step_z < 0.0 ? max(z + step_z, end_z) : min(z + step_z, end_z);
		LHPoint to(x, height, z);
		to.y = LH3DIsland::GetAltitude(to) + height;
		LH3DLine::AddLine(from, to, color, NULL);
		from = to;
	}
}
#endif

GatheringText* ShowLine::Font;

ShowLine::ShowLineItem ShowLine::Items[SHOW_LINE_LAST] = {
	ShowLineItem(LH3DColor(0xff, 0xff, 0xff), "SHOW START POS:", true, false),                //
	ShowLineItem(LH3DColor(0x80, 0x00, 0x80), "SHOW TOWN:", true, false),                     //
	ShowLineItem(LH3DColor(0xff, 0x00, 0xff), "SHOW SELECTED TOWN:", true, false),            //
	ShowLineItem(LH3DColor(0xff, 0x00, 0x00), "SHOW PAINT LINE:", true, false),               //
	ShowLineItem(LH3DColor(0xff, 0x00, 0x00), "SHOW CLIMATE:", true, false),                  //
	ShowLineItem(LH3DColor(0x00, 0x80, 0x00), "SHOW FOREST:", false, false),                  //
	ShowLineItem(LH3DColor(0x00, 0x80, 0x00), "SHOW TREE:", true, false),                     //
	ShowLineItem(LH3DColor(0x00, 0x00, 0x80), "SHOW INFLULENCE:", true, false),               //
	ShowLineItem(LH3DColor(0x00, 0x00, 0x00), "SHOW ARENA:", true, false),                    //
	ShowLineItem(LH3DColor(0xff, 0xff, 0xff), "SHOW PLANNED:", true, false),                  //
	ShowLineItem(LH3DColor(0x42, 0x37, 0xff), "SHOW ARTIFACT:", true, false),                 //
	ShowLineItem(LH3DColor(0xff, 0xff, 0x37), "SHOW DEBUG:", false, false),                   //
	ShowLineItem(LH3DColor(0xff, 0x00, 0xff), "SHOW FOOTPATHS:", false, false),               //
	ShowLineItem(LH3DColor(0x00, 0xff, 0x00), "SHOW SELECTED FOREST:", true, false),          //
	ShowLineItem(LH3DColor(0x00, 0x00, 0x00), "SHOW FOOTBALL DEBUG:", true, false),           //
	ShowLineItem(LH3DColor(0x19, 0x19, 0x19), "SHOW VILLAGER VISION:", false, false),         //
	ShowLineItem(LH3DColor(0x7d, 0x19, 0x7d), "SHOW SPELL DISPENSER:", true, false),          //
	ShowLineItem(LH3DColor(0xff, 0xff, 0xff), "SHOW WORSHIP SITE POINTS:", false, false),     //
	ShowLineItem(LH3DColor(0x37, 0x37, 0x37), "Town Percent At Worship Site:", false, false), //
};

#ifndef VERSION_BW1W100
void ShowLine::Setup()
{
	Font = GatheringText::gamefont[GAME_FONT_DEFAULT];
}

void ShowLine::Line(SHOW_LINE line, const MapCoords& pos, float height)
{
	if (GetItems()[line].Show)
	{
		LHPoint from;
		LHPoint to;
		to = from = pos.GetLHPoint();
		from.y += height;
		LH3DLine::AddLine(from, to, &GetColor(line), NULL);
	}
}

void ShowLine::Circle(SHOW_LINE line, const MapCoords& pos, float radius)
{
	if (GetItems()[line].Show)
	{
		pos.DrawCircle(radius, radius * 2.0f, &GetColor(line), SHOW_LINE_HEIGHT);
	}
}

void ShowLine::MapCell(SHOW_LINE line, const MapCoords& pos)
{
	if (GetItems()[line].Show)
	{
		pos.ShowMapCell(&GetColor(line));
	}
}

void ShowLine::LineFromHand(SHOW_LINE line, const MapCoords& pos)
{
	if (GetItems()[line].Show)
	{
		LHPoint from = GGame::g_game->MyInterface()->GetStatus()->GetHandPos();
		LHPoint to = pos.GetLHPoint();
		from.y += SHOW_LINE_HEIGHT;
		LH3DLine::AddLine(from, to, &GetColor(line), NULL);
	}
}
#endif

LH3DColor ShowLine::GetColor(SHOW_LINE line)
{
	if (GetItems()[line].Flash && GGame::g_game->data.RealGameTurn % 10 > 4)
	{
		LH3DColor color;
		color.Set(0xff, 0xff - GetItems()[line].Color.GetR(), 0xff - GetItems()[line].Color.GetG(),
		          0xff - GetItems()[line].Color.GetB());
		return color;
	}
	return GetItems()[line].Color;
}

void ShowLine::TextLine(SHOW_LINE line, const MapCoords& pos, char* text, float height, LH3DColor* color)
{
	if (GetItems()[line].Show && Font != NULL)
	{
		LHPoint point = pos.GetLHPoint();
		point.y += height;
		int   x;
		int   y;
		float depth;
		if (LH3DTech::ProjectPoint(&point, &x, &y, &depth) == LH3D_PROJECT_ON_SCREEN)
		{
			LHPoint from((float)x, (float)y, depth);
			LHPoint to = from;
			to.y -= height;
			LH3DColor lineColor = color != NULL ? *color : GetColor(line);
			LH3DLine::AddLine(from, to, &lineColor, NULL);
			float    size = LHSys.screen.Height() * 0.02f;
			float    width = Font->GetStringWidth(text, strlen(text), size);
			LHRegion region;
			region.Set(x, y, width, size);
			LH3DColor boxColor(LH3D_COLOR_CHANNEL_MAX - lineColor.GetR(), LH3D_COLOR_CHANNEL_MAX - lineColor.GetG(),
			                   LH3D_COLOR_CHANNEL_MAX - lineColor.GetB(), LH3D_COLOR_OPAQUE);
			EditorIconBase::DrawBox(&region, &boxColor, LH3D_COLOR_OPAQUE, false);
			float          textY = y;
			float          textX = x;
			int            length = strlen(text);
			GatheringText* font = Font;
			font->DrawTextRaw(CHAR2WCHAR(text), length, textX, textY, depth, size, &lineColor, false, NULL, 0.0f,
			                  SHOW_LINE_TEXT_CLIP_BOTTOM);
		}
	}
}

void ShowLine::Line(SHOW_LINE line, const MapCoords& from, const MapCoords& to, float height)
{
	if (GetItems()[line].Show)
	{
		LHPoint start = from.GetLHPoint();
		LHPoint end = to.GetLHPoint();
		start.y += height;
		end.y += height;
		LH3DLine::AddLine(start, end, &GetColor(line), NULL);
	}
}

void ShowLine::Line(SHOW_LINE line, const MapCoords& from, const MapCoords& to, float value, float height)
{
	if (GetItems()[line].Show)
	{
		Line(line, from, to, height);
		char text[100];
		sprintf(text, "%.2f", value);
		TextLine(line, to, text, 10.0f, NULL);
	}
}
