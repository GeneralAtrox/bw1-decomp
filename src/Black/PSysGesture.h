#ifndef BW1_DECOMP_PSYS_GESTURE_INCLUDED_H
#define BW1_DECOMP_PSYS_GESTURE_INCLUDED_H

#include <chlasm/Enum.h> /* For enum GESTURE_TYPE, enum SPELL_SEED_TYPE, enum LEASH_TYPE, enum POWER_UP_TYPE */

#include "GJBaseUtils.h"
#include "PSysModifiers.h"
#include "PSysRules.h"

#include <Lionhead/LH3DLib/development/LH3DObject.h>
#include <Lionhead/LH3DLib/development/LHMatrix.h>
#include <Lionhead/LH3DLib/development/LightSheet.h>
#include <Lionhead/LH3DLib/development/LHPoint.h>

#define GESTURE_CHAIN_FADE_TIME        5.0f
#define GESTURE_SPARKLE_PERIOD         2.0f
#define GESTURE_SPARKLE_FADE_TIME      2.0f
#define GESTURE_SHEET_POINTS           50
#define GESTURE_SHEET_SAMPLE_INTERVAL  0.03f
#define DISPLAY_GESTURE_WIDTH          0.035f
#define DISPLAY_GESTURE_SPACING        0.005f
#define DISPLAY_GESTURE_MARGIN         0.015f
#define DISPLAY_GESTURE_DURATION       2.0f
#define DISPLAY_GESTURE_CAMERA_HEIGHT  0.2f
#define DISPLAY_GESTURE_FRAMES_PER_ROW 4
#define DISPLAY_GESTURE_DEPTH          10.0f
#define GESTURE_LANDSCAPE_DISTANCE     400.0f

class AnimatedGesture;
struct LH3DMaterial;
struct LH3DSprite;
struct LHRegionF;

// BW1W120 00689f20 BW1M119 inlined
void GetGestureLandscapePoint(const LHRegionF& region, const LHPoint& point, LHPoint* result);

class UR_GesturingRecognised::AtomData : public BaseAtomModifierData
{
public:
	AtomData*     Previous;
	AtomData*     Next;
	bool          SheetInitialised;
	LightSheet    Sheet;
	GRQueueInf*   Gesture;
	GJArray<long> AtomIndices;
	float         StartAge;
	float         Scale;
	LHPoint       MinPosition;
	LHPoint       MaxPosition;
	uint32_t      Colour;
	bool          Initialised;

	// BW1W120 00688140 BW1M119 inlined
	AtomData(const AtomCollectionModifier* modifier);

	// BW1W120 006882f0 BW1M119 inlined
	GInterfaceStatus* GetLocalStatus();
	// BW1W120 006883c0 BW1M119 01017730
	static void DrawLightSheets();
	// BW1W120 00688320 BW1M119 inlined
	void Draw();

	// BW1W120 00688200 BW1M119 014129f0
	virtual ~AtomData();
};
static_assert(sizeof(UR_GesturingRecognised::AtomData) == 0xc8, "Data type is of wrong size");

class DistanceIndexedPointArray
{
public:
	struct PntAndDist
	{
		LHPoint Point;
		float   Distance;
	};

	// BW1W120 00689750 BW1M119 inlined
	DistanceIndexedPointArray()
	{
		Current = 0;
		DistancesDirty = true;
	}
	// BW1W120 00687be0 BW1M119 inlined
	void Clear();
	// BW1W120 00687c80 BW1M119 inlined
	float GetTotalDistance();
	// BW1W120 00687cb0 BW1M119 inlined
	void CalculateDistances();
	// BW1W120 00687d20 BW1M119 inlined
	void SetPoint(long index, const LHPoint& point);
	// BW1W120 00687d50 BW1M119 inlined
	void SetSize(long size);
	// BW1W120 00687e30 BW1M119 inlined
	void GetPointAtFrac(float frac, LHPoint* point);
	// BW1W120 00687e60 BW1M119 01412cb0
	void GetPointAtDistance(float distance, LHPoint* point);

	long                 Current;
	GJVector<PntAndDist> Points;
	bool                 DistancesDirty;
};
static_assert(sizeof(DistanceIndexedPointArray) == 0x1c, "Data type is of wrong size");

enum GESTURE_DISPLAY_ORDER
{
	GESTURE_DISPLAY_ORDER_NONE = 0,
	GESTURE_DISPLAY_ORDER_CREATURE_SPECIAL_MOVE = 1,
	GESTURE_DISPLAY_ORDER_LEASH = 2,
	GESTURE_DISPLAY_ORDER_LEASH_TYPE = 3,
	GESTURE_DISPLAY_ORDER_FIRST_SPELL_SELECTION = 8,
	GESTURE_DISPLAY_ORDER_SECOND_SPELL_SELECTION = 9,
	GESTURE_DISPLAY_ORDER_REPEAT_SPELL = 10,
	GESTURE_DISPLAY_ORDER_SPELL = 11,
	GESTURE_DISPLAY_ORDER_CAST_SPELL = 12,
	GESTURE_DISPLAY_ORDER_CANCEL_POWER_UP = 13,
	GESTURE_DISPLAY_ORDER_POWER_UP = 14,
};

struct LookingFor
{
	// BW1W120 inlined BW1M119 inlined
	bool operator==(const LookingFor& other) const
	{
		return Order == other.Order && SpellSeedType == other.SpellSeedType && LeashType == other.LeashType &&
		       PowerUpType == other.PowerUpType;
	}

	GESTURE_DISPLAY_ORDER Order;
	SPELL_SEED_TYPE       SpellSeedType;
	LEASH_TYPE            LeashType;
	POWER_UP_TYPE         PowerUpType;
};

class LookingForArray
{
public:
	LookingFor Gestures[GESTURE_TYPE_LAST];

	// BW1W120 inlined BW1M119 inlined
	LookingForArray() { SetToZero(); }

	// BW1W120 inlined BW1M119 01088680
	void SetToZero()
	{
		for (LookingFor* lookingFor = Gestures; lookingFor < Gestures + GESTURE_TYPE_LAST; lookingFor++)
		{
			lookingFor->Order = GESTURE_DISPLAY_ORDER_NONE;
			lookingFor->SpellSeedType = SPELL_SEED_TYPE_NONE;
			lookingFor->LeashType = LEASH_TYPE_NONE;
			lookingFor->PowerUpType = POWER_UP_TYPE_NONE;
		}
	}
};

struct DisplayLeash
{
	LH3DObject* Object;
	LHMatrix    Matrix;

	// BW1W120 inlined BW1M119 inlined
	DisplayLeash() : Object(NULL) { Matrix.SetIdentity(); }

	// BW1W120 inlined BW1M119 inlined
	~DisplayLeash() { Clear(); }

	// BW1W120 inlined BW1M119 inlined
	void Clear()
	{
		if (Object != NULL)
		{
			Object->Release();
			Object = NULL;
		}
	}
};
static_assert(sizeof(DisplayLeash) == 0x34, "Data type is of wrong size");

class DisplayGesture
{
public:
	// BW1W120 0068aed0 BW1M119 inlined
	static void GetScreenRegion(long index, LHPoint* start, LHPoint* end);
	// BW1W120 0068af90 BW1M119 0140fa70
	DisplayGesture();
	// BW1W120 0068b060 BW1M119 inlined
	~DisplayGesture();
	// BW1W120 0068b0a0 BW1M119 inlined
	void SetIndex(long index);
	// BW1W120 0068b380 BW1M119 0140f700
	void Init(long index, GESTURE_TYPE type, GESTURE_DISPLAY_ORDER order, SPELL_SEED_TYPE spell_seed_type,
	          POWER_UP_TYPE power_up_type, LEASH_TYPE leash_type);
	// BW1W120 0068b420 BW1M119 inlined
	void GetScreenPoint(const LHPoint& point, LHPoint* result);
	// BW1W120 0068b480 BW1M119 0140efa0
	void Draw();
	// BW1W120 0068a6c0 BW1M119 01410230
	void DrawBackground();
	// BW1W120 0068b740 BW1M119 inlined
	void SetCamera(float distance);
	// BW1W120 0068b7d0 BW1M119 inlined
	void RestoreCamera();
	// BW1W120 0068b7e0 BW1M119 0140e350
	void DrawSpellSeedOrLeash(SPELL_SEED_TYPE spell_seed_type, LEASH_TYPE leash_type);

	float                 Time;
	float                 Fraction;
	long                  Index;
	GESTURE_TYPE          Type;
	SPELL_SEED_TYPE       SpellSeedType;
	LEASH_TYPE            LeashType;
	POWER_UP_TYPE         PowerUpType;
	AnimatedGesture*      Gesture;
	LH3DSprite*           TraceSprite;
	LH3DSprite*           Sprite;
	LH3DMaterial*         Material;
	uint32_t              Colour;
	uint32_t              TraceColour;
	GESTURE_DISPLAY_ORDER Order;
	float                 Duration;
	float                 Progress;
	float                 Elapsed;
	LHPoint               Start;
	LHPoint               End;
};
static_assert(sizeof(DisplayGesture) == 0x5c, "Data type is of wrong size");

template <class T> inline void GJVector<T>::AddAt(long index, const T& value)
{
	SetCapacity(Size + 1);
	T* end = Data + Size;
	if (index != Size)
	{
		MemoryAllocator.Construct(end, end[-1]);
		for (T* entry = end - 1; entry > Data + index; --entry)
		{
			*entry = entry[-1];
		}
		Data[index] = value;
	}
	else
	{
		MemoryAllocator.Construct(end, value);
	}
	Size++;
}

class DisplayGestures
{
public:
	// BW1W120 0068aa10 BW1M119 0140ffd0
	static void OnClearMap();
	// BW1W120 0068ab70 BW1M119 inlined
	static void UpdateIndices();
	// BW1W120 0068add0 BW1M119 inlined
	static void Clear();
	// BW1W120 0068aba0 BW1M119 010887e0
	static void SetLookingFor(const LookingForArray& looking_for);
	// BW1W120 0068aa60 BW1M119 01017f70
	static void AddDrawingAll();
};

#endif /* BW1_DECOMP_PSYS_GESTURE_INCLUDED_H */
