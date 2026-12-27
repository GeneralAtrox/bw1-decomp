#ifndef BW1_DECOMP_PLACE_SUPPORT_INCLUDED_H
#define BW1_DECOMP_PLACE_SUPPORT_INCLUDED_H

#include <assert.h> /* For static_assert */
#include <stdint.h>

#include <re_common.h>                              /* For bool32_t */
#include <Lionhead/LH3DLib/development/LH3DColor.h> /* For struct LH3DColor */
#include <Lionhead/LH3DLib/development/LHPoint.h>

#define PLACE_REGION_MARKER_HEIGHT 25.0f
#define PLACE_REGION_EDGE_HEIGHT   2.0f
#define PLACE_REGION_EDGE_SPACING  0.5f
#define SHOW_LINE_HEIGHT           2.0f
#define SHOW_LINE_TEXT_CLIP_BOTTOM 4096.0f

// Forward Declares

struct GatheringText;
struct MapCoords;

#ifndef VERSION_BW1W100
class PlaceRegion
{
	LHPoint   Start;
	LHPoint   End;
	LH3DColor Color;
	uint8_t   field_0x1c[4];
	bool      Selecting;

public:
	// BW1W120 006475a0 BW1M119 null
	bool Process(const MapCoords& pos, bool32_t select, bool32_t cancel);
	// BW1W120 00647630 BW1M119 null
	void Draw();
	// BW1W120 00647670 BW1M119 null
	void ForEachPoint(bool32_t (*callback)(const MapCoords&), float step);
	// BW1W120 00647720 BW1M119 null
	LHPoint GetMin();
	// BW1W120 006477c0 BW1M119 null
	LHPoint GetMax();
	// BW1W120 00647860 BW1M119 null
	MapCoords GetMinCoords();
	// BW1W120 006478c0 BW1M119 null
	MapCoords GetMaxCoords();
	// BW1W120 00647920 BW1M119 null
	float GetWidth();
	// BW1W120 00647950 BW1M119 null
	float GetDepth();
	// BW1W120 00647980 BW1M119 null
	bool Contains(const MapCoords& pos);
	// BW1W120 00647a00 BW1M119 null
	static void DrawRegion(const LHPoint& start, float width, float depth, LH3DColor* color);
	// BW1W120 00647ca0 BW1M119 null
	static void DrawEdge(const LHPoint& start, float end_x, float end_z, float step_x, float step_z, float height,
	                     LH3DColor* color);
};
#endif

class ShowLine
{
public:
	enum SHOW_LINE
	{
		SHOW_LINE_START_POS = 0x0,
		SHOW_LINE_TOWN = 0x1,
		SHOW_LINE_SELECTED_TOWN = 0x2,
		SHOW_LINE_PAINT_LINE = 0x3,
		SHOW_LINE_CLIMATE = 0x4,
		SHOW_LINE_FOREST = 0x5,
		SHOW_LINE_TREE = 0x6,
		SHOW_LINE_INFLUENCE = 0x7,
		SHOW_LINE_ARENA = 0x8,
		SHOW_LINE_PLANNED = 0x9,
		SHOW_LINE_ARTIFACT = 0xa,
		SHOW_LINE_DEBUG = 0xb,
		SHOW_LINE_FOOTPATHS = 0xc,
		SHOW_LINE_SELECTED_FOREST = 0xd,
		SHOW_LINE_FOOTBALL_DEBUG = 0xe,
		SHOW_LINE_VILLAGER_VISION = 0xf,
		SHOW_LINE_SPELL_DISPENSER = 0x10,
		SHOW_LINE_WORSHIP_SITE_POINTS = 0x11,
		SHOW_LINE_TOWN_PERCENT_AT_WORSHIP_SITE = 0x12,
		SHOW_LINE_LAST = 0x13,
	};

	struct ShowLineItem
	{
		LH3DColor Color; /* 0x0 */
		char*     Name;  /* 0x4 */
		bool32_t  Show;  /* 0x8 */
		bool32_t  Flash; /* 0xc */

		// BW1W120 006481b0 BW1M119 01496e20
		ShowLineItem(const LH3DColor& color, char* name, bool32_t show, bool32_t flash)
		{
			Color = color;
			Name = name;
			Show = show;
		}
	};
	static_assert(sizeof(ShowLineItem) == 0x10, "Data type is of wrong size");

	// BW1W120 00d47840 BW1M119 01b42ce8
	static GatheringText* Font;
	// BW1W120 00d47848 BW1M119 01b42bb8
	static ShowLineItem Items[SHOW_LINE_LAST];

#ifndef VERSION_BW1W100
	// BW1W120 00648200 BW1M119 null
	static void Setup();
	// BW1W120 00648210 BW1M119 null
	static void Line(SHOW_LINE line, const MapCoords& pos, float height);
	// BW1W120 00648380 BW1M119 null
	static void Circle(SHOW_LINE line, const MapCoords& pos, float radius);
	// BW1W120 006485b0 BW1M119 null
	static void MapCell(SHOW_LINE line, const MapCoords& pos);
	// BW1W120 006485e0 BW1M119 null
	static void LineFromHand(SHOW_LINE line, const MapCoords& pos);
#endif
	// BW1W120 00648670 BW1M119 014960c0
	static LH3DColor GetColor(SHOW_LINE line);
	// BW1W120 006483d0 BW1M119 014961f0
	static void TextLine(SHOW_LINE line, const MapCoords& pos, char* text, float height, LH3DColor* color);
	// BW1W120 00648300 BW1M119 01496560
	static void Line(SHOW_LINE line, const MapCoords& from, const MapCoords& to, float height);
	// BW1W120 00648290 BW1M119 014966a0
	static void Line(SHOW_LINE line, const MapCoords& from, const MapCoords& to, float value, float height);
	// Inliner IL size: <= 40
	// BW1W120 inlined BW1M119 014967b0
	static ShowLineItem* GetItems() { return Items; }
};

#endif /* BW1_DECOMP_PLACE_SUPPORT_INCLUDED_H */
