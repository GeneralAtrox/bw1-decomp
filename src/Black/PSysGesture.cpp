#include <math.h>

#include "ParticleConstants.h"
#include "GameTimeConstants.h"
#include "HalfLifeConstants.h"
#include "GestureConstants.h"
#include "PSysGesture.h"

#include "ParticleCreator.h"
#include "PSysAtomCore.h"
#include "PSysManager.h"

#include <Lionhead/LHLib/ver5.0/LHWin.h>

#include <Lionhead/LH3DLib/development/LH3DCamera.h>
#include <Lionhead/LH3DLib/development/LH3DComplexObject.h>
#include <Lionhead/LH3DLib/development/LH3DIsland.h>
#include <Lionhead/LH3DLib/development/LH3DMem.h>
#include <Lionhead/LH3DLib/development/LH3DRender.h>
#include <Lionhead/LH3DLib/development/LH3DSprite.h>
#include <Lionhead/LH3DLib/development/LH3DTech.h>
#include <Lionhead/LH3DLib/development/LH3DZSorter.h>
#include <Lionhead/LHFile/ver3.0/LHOSFile.h>
#include <Lionhead/LHLib/ver5.0/LHSystem.h>
#include <Lionhead/LHLog/ver4.0/LHSPrintf.h>

#include <chlasm/LHSample.h>

#include "AnimatedGesture.h"
#include "Audio.h"
#include "ControlHand.h"
#include "Game.h"
#include "GJUtils.h"
#include "Global.h"
#include "Interface.h"
#include "InterfaceStatus.h"
#include "SpellSeedGraphic.h"
#include "SpriteBank.h"
#include "Utils.h"

#if defined(VERSION_BW1W130)
#undef ORIGINAL_LINE
#define ORIGINAL_LINE(line) ((line) < 1296 ? (line) : (line) < 2039 ? (line) + 3 : (line) + 12)
#elif defined(VERSION_BW1WCI)
#undef ORIGINAL_LINE
#define ORIGINAL_LINE(line) ((line) < 1296 ? (line) : (line) + 7)
#endif

struct UR_GesturingRecognised::GRQueueInf
{
	DistanceIndexedPointArray Drawn;
	DistanceIndexedPointArray Ideal;
	GInterfaceStatus*         Status;
	LHPoint                   Position;
};
static_assert(sizeof(UR_GesturingRecognised::GRQueueInf) == 0x48, "Data type is of wrong size");

void DistanceIndexedPointArray::Clear()
{
	Points.SetSize(0);
	Current = 0;
	DistancesDirty = false;
}

float DistanceIndexedPointArray::GetTotalDistance()
{
	if (DistancesDirty)
	{
		CalculateDistances();
	}
	return Points.GetSize() == 0 ? 0.0f : Points[Points.GetSize() - 1].Distance;
}

void DistanceIndexedPointArray::CalculateDistances()
{
	if (Points.GetSize() != 0)
	{
		Points[0].Distance = 0.0f;
		for (long i = 1; i < Points.GetSize(); i++)
		{
			Points[i].Distance = Points[i - 1].Distance + (Points[i].Point - Points[i - 1].Point).GetNormSq();
		}
		Current = 0;
		DistancesDirty = false;
	}
}

void DistanceIndexedPointArray::SetPoint(long index, const LHPoint& point)
{
	Points[index].Point = point;
	DistancesDirty = true;
}

void DistanceIndexedPointArray::SetSize(long size)
{
	Points.SetSize(size);
	DistancesDirty = true;
}

void DistanceIndexedPointArray::GetPointAtFrac(float frac, LHPoint* point)
{
	GetPointAtDistance(frac * Points[Points.GetSize() - 1].Distance, point);
}

void DistanceIndexedPointArray::GetPointAtDistance(float distance, LHPoint* point)
{
	if (DistancesDirty)
	{
		CalculateDistances();
	}
	if (distance > Points[Points.GetSize() - 1].Distance)
	{
		*point = Points[Points.GetSize() - 1].Point;
		return;
	}
	if (Points[Current].Distance > distance)
	{
		Current = 0;
	}
	if (Points.GetSize() > 2)
	{
		while (distance > Points[Current + 1].Distance)
		{
			Current++;
		}
		float length = Points[Current + 1].Distance - Points[Current].Distance;
		if (length != 0.0f)
		{
			GJUtils::LinterpNoBoundsCheck(Points[Current].Point, Points[Current + 1].Point,
			                              (distance - Points[Current].Distance) / length, point);
		}
		else
		{
			*point = Points[Current].Point;
		}
	}
	else
	{
		*point = Points[0].Point;
	}
}

LHRegionF UR_GesturingRecognised::TransformedRegion;

// BW1W120 00d4eb28 BW1M119 01b428b0
static GJDoubleLinkList<UR_GesturingRecognised::AtomData> GesturingRecognisedList;

// BW1W120 00d4eb10 BW1M119 01b42890
static GJVector<UR_GesturingRecognised::GRQueueInf*> GestureQueue;

void UR_GesturingRecognised::OnClearMap()
{
	for (long i = 0; i < GestureQueue.GetSize(); i++)
	{
		GRQueueInf*& gesture = GestureQueue[i];
		if (gesture != NULL)
		{
			delete gesture;
			gesture = NULL;
		}
	}
	GestureQueue.Clear();
}

UR_GesturingRecognised::AtomData::AtomData(const AtomCollectionModifier* modifier)
	: BaseAtomModifierData(modifier), Previous(NULL), Next(NULL)
{
	GesturingRecognisedList.InsertIntoList(this);
	Gesture = NULL;
	Initialised = false;
	SheetInitialised = false;
	Scale = 1.0f;
}

UR_GesturingRecognised::AtomData::~AtomData()
{
	GInterfaceStatus* status = GetLocalStatus();
	if (status != NULL)
	{
		LH3DComplexObject* hand = status->GetInterface()->hand.Get()->Get3DObject();
		if (hand != NULL)
		{
			hand->SetColorSpecular(hand->color, 0);
		}
	}
	if (SheetInitialised)
	{
		Sheet.Close();
	}
	if (Gesture != NULL)
	{
		delete Gesture;
		Gesture = NULL;
	}
	GesturingRecognisedList.RemoveFromList(this);
}

GInterfaceStatus* UR_GesturingRecognised::AtomData::GetLocalStatus()
{
	if (Gesture != NULL && Gesture->Status == GGame::g_game->MyInterface()->GetStatus())
	{
		return Gesture->Status;
	}
	return NULL;
}

void UR_GesturingRecognised::AtomData::Draw()
{
	float       time = GGame::g_game->Paused ? 0.0f : LH3DTech::GetGameTimeInc() * 0.001f;
	LightSheet* sheet = &Sheet;
	sheet->Update(time);
	sheet->Material = GlobalTextures::GetLightSheetMaterial();
	if (LH3DRender::StartedFrame())
	{
		LH3DRender::g_zsorter->NewZObject(sheet, (LH3DZSorter::DrawCallback)&LightSheet::Draw,
		                                  LH3DTech::GetValueForZSorter(sheet->Centre), 0);
	}
}

void UR_GesturingRecognised::AtomData::DrawLightSheets()
{
	for (AtomData* data = GesturingRecognisedList.First; data != NULL; data = data->Next)
	{
		data->Draw();
	}
}

bool UR_GesturingRecognised::ModifyAtomCollection(AtomCollection* collection) const
{
	if (GestureQueue.GetSize() > 0)
	{
		if (PCreator == NULL)
		{
			return false;
		}
		AtomCore* core = AtomCore::Create();
		collection->InitNewAtom(core, NextGroups);
		AtomData* data;
		core->GetModifierData(this, data);
		GestureQueue.Pop(&data->Gesture);
		core->Particle = PCreator->CreateParticle(core);
		if (data->GetLocalStatus() != NULL)
		{
			GGlobal::Global.audio->PlaySoundEffect(NULL, LH_SAMPLE_G_SPELLGESTURERECOGNISE, LH_SAMPLE_PLAY_TYPE_RESTART,
			                                       0, false, false, AUDIO_SFX_BANK_TYPE_IN_GAME);
		}
		else
		{
			LHPoint              pos = data->Gesture->Position;
			LH_SamplePlayOptions options;
			options.Bank = GGlobal::Global.audio->GetBank(AUDIO_SFX_BANK_TYPE_IN_GAME);
			options.SampleNumber = LH_SAMPLE_G_SPELLGESTURERECOGNISE;
			options.AttachedObject = data;
			options.Positional = true;
			options.Follow = false;
			options.XPos = pos.x;
			options.YPos = pos.y;
			options.ZPos = pos.z;
			GGlobal::Global.audio->PlaySoundEffect(&options);
		}
	}
	GJDoubleLinkList<AtomCore>::Iterator it(collection->Atoms);
	while (!it.IsFinished())
	{
		GJDoubleLinkList<AtomCore>::Iterator next(it);
		next++;
		if (it->GetAtomAge() > DieAge)
		{
			collection->DeleteFromAtomList(it.GetRef());
		}
		it = next;
	}
	for (AtomCore* atom = collection->Atoms.First; atom != NULL; atom = atom->Next)
	{
		AtomData* data;
		atom->GetModifierData(this, data);
		for (AtomCollection* subCollection = atom->SubCollections.First; subCollection != NULL;
		     subCollection = subCollection->Next)
		{
			if (subCollection->Group == SparkleGroup && data->Initialised)
			{
				float   frac = (float)fmod(atom->GetAtomAge() / GESTURE_SPARKLE_PERIOD, 1.0f);
				LHPoint point;
				data->Gesture->Ideal.GetPointAtFrac(frac, &point);
				atom->SetLocalPos(point);
				float remaining = DieAge - atom->GetAtomAge();
				if (remaining < GESTURE_SPARKLE_FADE_TIME)
				{
					uint8_t alpha =
						(uint8_t)boundf(0.0f, remaining * (PSYS_MAX_ALPHA / GESTURE_SPARKLE_FADE_TIME), PSYS_MAX_ALPHA);
					atom->SetAlpha(alpha);
					subCollection->Alpha = alpha;
				}
			}
			else
			{
				ModifySubCollection(subCollection, data);
			}
		}
		LightSheet* sheet = &data->Sheet;
		if (!data->SheetInitialised)
		{
			data->SheetInitialised = true;
			sheet->Init(GESTURE_SHEET_POINTS);
			for (long i = 0; i < GESTURE_SHEET_POINTS; i++)
			{
				LHPoint point;
				data->Gesture->Ideal.GetPointAtFrac(i * (1.0f / (GESTURE_SHEET_POINTS - 1)), &point);
				sheet->Points[i] = point;
			}
			sheet->Colour = data->Colour & LH3D_COLOR_RGB_MASK;
			sheet->SetWaveHeight(data->Scale * LightSheetHeightScale);
			sheet->SampleInterval = GESTURE_SHEET_SAMPLE_INTERVAL;
		}
		float pulse = boundf(0.0f, atom->GetAtomAge() / LightSheetDieAge, 1.0f) * 2.0f - 1.0f;
		sheet->PulseLevel = 1.0f - pulse * pulse;
	}
	return true;
}

void GetGestureLandscapePoint(const LHRegionF& region, const LHPoint& point, LHPoint* result)
{
	LHCoord screen((int)(region.start.X() + point.x * (region.end.X() - region.start.X() + 1.0f)),
	               (int)(region.start.Y() + point.z * (region.end.Y() - region.start.Y() + 1.0f)));
	if (LH3DIsland::RayCastFrom2DPoint(screen, &result->x, &result->z, false, 0.0f))
	{
		result->y = LH3DIsland::GetAltitude(result);
	}
	else
	{
		GUtils::SetPointFromScreenPointAndDistance(&screen, GESTURE_LANDSCAPE_DISTANCE, result);
	}
}

ZR_ChainGesture::ZR_ChainGesture(PersistentOwner* owner) : AtomCreateRule(owner)
{
	Flags &= ~PSYS_MODIFIER_FLAGS_CREATES_ATOMS;
	AdjustInitialScale = NULL;
	PredictNextPosition = true;
	DieAge = 1.0f;
	DrawOnFirstUpdate = true;
	MinEmitDist = 0.0f;
	InTestMode = false;
}

bool ZR_ChainGesture::ModifyAtomCollection(AtomCollection* collection) const
{
	if (PCreator == NULL)
	{
		return false;
	}
	ParentCollectionData* parent;
	collection->GetModifierData(this, parent);
	bool wasActive = parent->Active;
	parent->Active = InTestMode || collection->Manager->IsInState(PSYS_MANAGER_STATE_ENABLED);
	if (wasActive != parent->Active && !wasActive)
	{
		while (collection->Atoms.First != NULL)
		{
			collection->DeleteFromAtomList(collection->Atoms.First);
		}
		AtomCore* core = AtomCore::Create();
		core->Particle = PCreator->CreateParticle(core);
		collection->InitNewAtom(core, NextGroups);
	}
	GJDoubleLinkList<AtomCore>::Iterator it(collection->Atoms);
	while (!it.IsFinished())
	{
		GJDoubleLinkList<AtomCore>::Iterator next(it);
		next++;
		AtomData* data;
		it->GetModifierData(this, data);
		if (!data->Emitting && it->GetAtomAge() - data->StopAge > GESTURE_CHAIN_FADE_TIME)
		{
			collection->DeleteFromAtomList(it.GetRef());
		}
		else if (data->Emitting == true)
		{
			if (!parent->Active)
			{
				data->Emitting = false;
				data->StopAge = it->GetAtomAge();
			}
			if (data->Emitting == true)
			{
				AtomCollection* subCollection = it->SubCollections.First;
				if (subCollection == NULL)
				{
					return false;
				}
				ModifySubCollection(data, subCollection, it->GetLocalPos());
			}
		}
		it = next;
	}
	return true;
}

ZR_ChainGesture::ParentCollectionData::ParentCollectionData(const AtomCollectionModifier* modifier)
	: BaseCollectionModifierData(modifier), Active(false)
{
}

ZR_ChainGesture::AtomData::AtomData(const AtomCollectionModifier* modifier) : BaseAtomModifierData(modifier)
{
	FirstUpdate = true;
	Emitting = true;
	NumEmitted = 0.0f;
	Emission = 0.0f;
}

void ZR_ChainGesture::ModifySubCollection(AtomData* data, AtomCollection* collection, const LHPoint& position) const
{
	if (collection->Atoms.GetCount() == 0)
	{
		return;
	}
	if (data->FirstUpdate)
	{
		data->LastEmitPosition = position;
		data->PreviousPosition = position;
		for (AtomCore* core = collection->Atoms.First; core != NULL; core = core->Next)
		{
			core->SetLocalPos(position);
			core->SetScale(0.0f);
		}
	}
	float scale = AdjustInitialScale != NULL ? AdjustInitialScale->GetValue() : 1.0f;
	float previous = data->Emission;
	float timeStep = collection->Atoms.GetCount() / DieAge * PSysManager::TimeStep;
	float distanceStep =
		data->NumEmitted == 0.0f ? 1.0f : (data->LastEmitPosition - position).GetNormSq() / MinEmitDist;
	float step = GJUtils::Min2(timeStep, distanceStep);
	if (!data->Emitting)
	{
		step = 0.0f;
	}
	data->Emission += step;
	float current = data->Emission;
	while (data->Emission - 1.0f > data->NumEmitted)
	{
		data->NumEmitted++;
		long    index = 0;
		LHPoint previousPos;
		float   previousAge;
		float   previousScale;
		for (AtomCore* atom = collection->Atoms.First; atom != NULL; atom = atom->Next, index++)
		{
			LHPoint pos = atom->GetLocalPos();
			float   age = atom->GetAtomAge();
			float   baseScale = atom->BaseScale;
			if (index != 0)
			{
				atom->SetLocalPos(previousPos);
				atom->SetAtomAge(previousAge);
				atom->BaseScale = previousScale;
			}
			previousPos = pos;
			previousAge = age;
			previousScale = baseScale;
		}
		AtomCore* first = collection->Atoms.First;
		if (first == NULL)
		{
			return;
		}
		LHPoint emitPos;
		if (current != previous)
		{
			float frac = (data->NumEmitted - previous) / (current - previous);
			GJUtils::Linterp(data->PreviousPosition, position, frac, &emitPos);
			first->SetAtomAge(PSysManager::TimeStep * frac);
		}
		else
		{
			emitPos = position;
		}
		first->SetLocalPos(emitPos);
		data->LastEmitPosition = emitPos;
		first->BaseScale = scale;
		first->SetScale(1.0f);
	}
	data->FirstUpdate = false;
	data->PreviousPosition = position;
}

// BW1W120 00d4eaf0 BW1M119 01b42874
static LHPoint SavedCameraPosition;

// BW1W120 00d4eae0 BW1M119 01b42868
static LHPoint SavedCameraFocus;

// BW1W120 00d4eac8 BW1M119 01b42848
static GJVector<DisplayGesture*> Gestures;

// BW1W120 00d4e940 BW1M119 01b426c8
static LookingForArray LookingForGestures;

// BW1W120 00d4e898 BW1M119 01b4261c
static SpellSeedGraphic* SpellSeeds[MAGIC_TYPE_LAST];

// BW1W120 00d4e7c8 BW1M119 01b42540
static DisplayLeash Leashes[LEASH_TYPE_LAST + 1];

void DisplayGestures::OnClearMap()
{
	Clear();
	for (long i = 0; i < (long)ARRAY_SIZE(Leashes); i++)
	{
		Leashes[i].Clear();
	}
	for (long j = 0; j < MAGIC_TYPE_LAST; j++)
	{
		if (SpellSeeds[j] != NULL)
		{
			SpellSeeds[j]->ToBeDeleted(false);
			SpellSeeds[j] = NULL;
		}
	}
}

void DisplayGestures::UpdateIndices()
{
	for (long i = 0; i < Gestures.GetSize(); i++)
	{
		Gestures[i]->SetIndex(i);
	}
}

void DisplayGestures::SetLookingFor(const LookingForArray& looking_for)
{
	bool changed = false;
	for (long i = 0; i < GESTURE_TYPE_LAST && !changed; i++)
	{
		changed = !(LookingForGestures.Gestures[i] == looking_for.Gestures[i]);
	}
	if (changed)
	{
		Clear();
		for (long j = 0; j < GESTURE_TYPE_LAST; j++)
		{
			LookingForGestures.Gestures[j] = looking_for.Gestures[j];
		}
		for (long type = 0; type < GESTURE_TYPE_LAST; type++)
		{
			const LookingFor& entry = looking_for.Gestures[type];
			if (entry.Order != GESTURE_DISPLAY_ORDER_NONE)
			{
				long index = 0;
				while (index < Gestures.GetSize() && Gestures[index]->Order > entry.Order)
				{
					index++;
				}
				DisplayGesture* gesture = NEW(1296) DisplayGesture();
				gesture->Init(index, (GESTURE_TYPE)type, entry.Order, entry.SpellSeedType, entry.PowerUpType,
				              entry.LeashType);
				Gestures.AddAt(index, gesture);
			}
		}
		UpdateIndices();
	}
}

void DisplayGestures::Clear()
{
	for (long i = 0; i < Gestures.GetSize(); i++)
	{
		delete Gestures[i];
	}
	Gestures.SetSize(0);
	LookingForGestures.SetToZero();
}

void DisplayGesture::GetScreenRegion(long index, LHPoint* start, LHPoint* end)
{
	start->x = (1.0f - (index * (DISPLAY_GESTURE_SPACING + DISPLAY_GESTURE_WIDTH) + DISPLAY_GESTURE_WIDTH +
	                    DISPLAY_GESTURE_MARGIN)) *
	           LHSys.screen.Width();
	end->x = (1.0f - (index * (DISPLAY_GESTURE_SPACING + DISPLAY_GESTURE_WIDTH) + DISPLAY_GESTURE_MARGIN)) *
	         LHSys.screen.Width();
	start->y = LHSys.screen.Height() - LHSys.screen.Width() * DISPLAY_GESTURE_WIDTH;
	end->y = LHSys.screen.Height();
	start->z = 0.0f;
	end->z = 0.0f;
}

DisplayGesture::~DisplayGesture()
{
	if (TraceSprite != NULL)
	{
		SpriteBank::ReleaseSprite(TraceSprite);
		TraceSprite = NULL;
	}
	if (Sprite != NULL)
	{
		SpriteBank::ReleaseSprite(Sprite);
		Sprite = NULL;
	}
}

void DisplayGesture::SetIndex(long index)
{
	Index = index;
	GetScreenRegion(index, &Start, &End);
}

void DisplayGesture::Init(long index, GESTURE_TYPE type, GESTURE_DISPLAY_ORDER order, SPELL_SEED_TYPE spell_seed_type,
                          POWER_UP_TYPE power_up_type, LEASH_TYPE leash_type)
{
	Type = type;
	SpellSeedType = spell_seed_type;
	LeashType = leash_type;
	PowerUpType = power_up_type;
	Order = order;
	SetIndex(index);
	Gesture = AnimatedGestures::GetGesture(type);
	Sprite = SpriteBank::CreateSprite(false);
	long offset;
	Material = GlobalTextures::GetGestureMaterialAndOffset(type, &offset);
	Sprite->SetOffset(offset);
	Sprite->FramesPerRow = DISPLAY_GESTURE_FRAMES_PER_ROW;
	Duration = AnimatedGestures::RelativeTotalDistance(type) * DISPLAY_GESTURE_DURATION;
	Progress = 0.0f;
	Elapsed = 0.0f;
}

void DisplayGesture::GetScreenPoint(const LHPoint& point, LHPoint* result)
{
	result->x = GJUtils::Linterp(Start.x, End.x, point.x);
	result->y = GJUtils::Linterp(Start.y, End.y, point.z);
	LH3DTech::Get3DPointFromScreen(LHCoord((int)result->x, (int)result->y), *result, DISPLAY_GESTURE_DEPTH);
}

void DisplayGesture::SetCamera(float distance)
{
	SavedCameraPosition = *LH3DTech::GetCameraPosition();
	SavedCameraFocus = *LH3DTech::GetCameraTarget();
	LHPoint position(0.0f, DISPLAY_GESTURE_CAMERA_HEIGHT * distance, 0.0f);
	LHPoint focus(0.0f, 0.0f, distance);
	LH3DTech::UpdateCamera(position, focus);
}

void DisplayGesture::RestoreCamera()
{
	LH3DTech::UpdateCamera(SavedCameraPosition, SavedCameraFocus);
}

AnimatedGesture* AnimatedGestures::Gestures[GESTURE_TYPE_LAST];

AnimatedGesture::AnimatedGesture()
{
	TotalDistance = 0.0f;
	AspectRatio = 1.0f;
	MaxZ = 1.0f;
	MaxX = 1.0f;
	MinZ = 0.0f;
	MinX = 0.0f;
}

void AnimatedGesture::GetUnitSquareRegion(LHRegionF* region)
{
	float centreX = (region->start.X() + region->end.X()) * 0.5f;
	float halfWidth = (region->end.X() - region->start.X()) * 0.5f;
	float centreY = (region->end.Y() + region->start.Y()) * 0.5f;
	float halfHeight = (region->end.Y() - region->start.Y()) * 0.5f;
	float height = halfHeight / (MaxZ - MinZ);
	float width = halfWidth / (MaxX - MinX);
	region->start.Set(centreX - width, centreY - height);
	region->end.Set(centreX + width, centreY + height);
}

void AnimatedGesture::GetPoint(long index, LHPoint* point, bool on_landscape) const
{
	*point = Points.Entry(index);
}

long AnimatedGesture::GetNumPoints() const
{
	return Points.GetSize();
}

float AnimatedGesture::GetTotalDistance() const
{
	return TotalDistance;
}

void AnimatedGesture::LoadFromFile(GESTURE_TYPE type)
{
	if (type == GESTURE_TYPE_NONE)
	{
		return;
	}
	uint32_t size = 0;
	char     path[200];
	while (true)
	{
		strcpy(path, ANIMATED_GESTURE_PATH);
		strcat(path, LHSPrintf("%d.cam", type));
		LHFileLength(path, &size);
		if (size != 0)
		{
			break;
		}
		if (type == GESTURE_TYPE_CIRCLE)
		{
			return;
		}
		type = GESTURE_TYPE_CIRCLE;
	}
	void* data = LH3DMem::Alloc(size);
	LHLoadData(path, data, size, NULL);
	LH3DCamera* camera = LH3DCamera::Create(data);
	LH3DMem::Free(data);
	MaxZ = MaxX = -ANIMATED_GESTURE_BOUND_LIMIT;
	MinZ = MinX = ANIMATED_GESTURE_BOUND_LIMIT;
	DistanceIndexedPointArray points;
	points.Clear();
	points.SetSize(camera->NumKeys);
	for (long i = 0; i < camera->NumKeys; i++)
	{
		LHPoint point = camera->Keys[i].Position;
		point.x = (point.x + ANIMATED_GESTURE_HALF_EXTENT) * (0.5f / ANIMATED_GESTURE_HALF_EXTENT);
		point.z = (ANIMATED_GESTURE_HALF_EXTENT - point.z) * (0.5f / ANIMATED_GESTURE_HALF_EXTENT);
		points.SetPoint(i, point);
		MaxX = max(MaxX, point.x);
		MinX = min(MinX, point.x);
		MaxZ = max(MaxZ, point.z);
		MinZ = min(MinZ, point.z);
	}
	AspectRatio = 1.0f;
	float height = MaxZ - MinZ;
	if (height > 0.0001f)
	{
		AspectRatio = (MaxX - MinX) / height;
	}
	points.CalculateDistances();
	long  numPoints = camera->NumKeys;
	float step = 1.0f / camera->NumKeys;
	Points.SetSize(numPoints);
	for (long j = 0; j < camera->NumKeys; j++)
	{
		points.GetPointAtFrac(j * step, &Points[j]);
	}
	TotalDistance = points.GetTotalDistance();
	if (camera != NULL)
	{
		camera->Release();
	}
}

float AnimatedGestures::RelativeTotalDistance(GESTURE_TYPE type)
{
	return GetGesture(type)->GetTotalDistance() / GetGesture(GESTURE_TYPE_CIRCLE)->GetTotalDistance();
}

AnimatedGesture* AnimatedGestures::GetGesture(GESTURE_TYPE type)
{
	if (Gestures[type] == NULL)
	{
		Gestures[type] = NEW(2039) AnimatedGesture();
		Gestures[type]->LoadFromFile(type);
	}
	return Gestures[type];
}
