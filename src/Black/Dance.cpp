#include <float.h>
#include "DanceInfo.h"

// BW1W120 008d2858 BW1M119 null
const float DanceTownMaxDistance = FLT_MAX;
// BW1W120 008d285c BW1M119 null
const float MinDanceSpeed = 0.0f;
// BW1W120 008d2860 BW1M119 null
const float MaxDanceSpeed = 4.0f;

#include "GameTimeConstants.h"
#include "CreatureAttitudeConstants.h"
#include "Dance.h"

#include "ColourConstants.h" /* For White */
#include <Lionhead/LH3DLib/development/RPHolder.h>
#include "FootpathLink.h"
#include "DanceKey.h"
#include "Creature.h"
#include "Interface.h"
#include "InterfaceStatus.h"
#include "Rand.h"
#include "DanceLight.h"   /* For class DanceLight */
#include "Game.h"         /* For class GGame */
#include "GameOSFile.h"   /* For class GameOSFile */
#include "GameInfo.h"     /* For class GGameInfo */
#include "Landscape.h"    /* For class GLandscape */
#include "Living.h"       /* For class Living */
#include "VillagerInfo.h" /* For class GVillagerInfo */
#include "Villager.h"     /* For class Villager */
#include "WorshipSite.h"  /* For class WorshipSite */
#include "Footpath.h"     /* For class GFootpath */
#include "StoragePit.h"   /* For class StoragePit */
#include "Town.h"         /* For class Town */

#include <string.h> /* For strcpy */

#define MAP_COORDS_HALF_CELL 0x8000

#ifdef VERSION_BW1W100
#undef ORIGINAL_LINE
#define ORIGINAL_LINE(line) ((line) >= 724 ? (line) - 1 : (line))
#endif

GDanceInfo GDanceInfo::Infos[DANCE_INFO_LAST];
JustXZ     DanceShapePoints[DANCE_SHAPE_LAST][DANCE_SHAPE_NUM_POINTS];

Dance::Dance(const MapCoords& pos, const GDanceInfo* info, GameThingWithPos* target, uint32_t duration,
             bool32_t follow_target, Town* town)
{
	Initialise(info->FileName, (DANCE_INFO)(info - GDanceInfo::GetInfo()), pos, target, duration, follow_target, town);
}

void Dance::Initialise(const char* file_name, DANCE_INFO type, const MapCoords& pos, GameThingWithPos* target,
                       uint32_t duration, bool32_t follow_target, Town* town)
{
	FootpathLink = NULL;
	UseDanceCamera = false;
	DanceCameraDisabled = false;
	Type = type;
	State = DANCE_STATE_WAITING;
	Target = target;
	DanceGroups.DeleteAll();
	DanceGroup* group = NEW(127) DanceGroup();
	group->Dancer = this;
	group->behaviour = this;
	group->Index = 0;
	DanceGroups.Add(group);
	Pos = pos;
	SetWorshipSpeed(DANCE_DEFAULT_WORSHIP_SPEED);
	GGame::g_game->GameLists.dances.AddToFirst(this);
	Duration = duration;
	WaitingForDancers = false;
	NumDancersExpected = 0;
	strcpy(Label, "begin");
	Unused = 0;
	LoadDance(file_name);
	FollowTarget = follow_target;
	if (type != DANCE_INFO_WORSHIP &&
	    (type <= DANCE_INFO_DANCE_AROUND_OBJECT_DIAMETER_GREATER_20 || type > DANCE_INFO_CITADEL_DANCE_6))
	{
		if (town == NULL)
		{
			town = Pos.GetNearestTown(DanceTownMaxDistance);
			if (town == NULL)
			{
				return;
			}
		}
		StoragePit* pit = town->GetStoragePit();
		if (pit != NULL)
		{
			GFootpath::GenerateRoutesBetween(pit, this);
		}
	}
}

Dance::~Dance() {}

void Dance::ToBeDeleted(bool32_t delete_now)
{
	if (GameThing::Flags & GAME_THING_FLAG_UNAVAILABLE)
	{
		return;
	}
	for (LHLinkedNode<DanceGroup*>* node = DanceGroups.GetStart(); node != NULL; node = node->next.Get())
	{
		DanceGroup*            group = node->payload;
		LHLinkedNode<Living*>* next;
		for (LHLinkedNode<Living*>* dancer = group->Dancers.GetStart(); dancer != NULL; dancer = next)
		{
			Living* living = dancer->payload;
			next = dancer->next.Get();
			if (!(living->GameThing::Flags & GAME_THING_FLAG_UNAVAILABLE))
			{
				living->RemoveFromDance(true);
				living->SetStateAfterFinishingDance();
			}
		}
		DanceMembers.RemoveAll();
		group->ToBeDeleted(false);
	}
	DanceGroups.RemoveAll();
	if (Target != NULL)
	{
		Target->RemoveDance();
	}
	GGame::g_game->GameLists.dances.Remove(this);
	GroupBehaviour::ToBeDeleted(false);
}

void Dance::SetState(DANCE_STATE state)
{
	State = state;
	for (int i = 0; i < GROUP_BEHAVIOUR_MAX_LIGHTS; i++)
	{
		if (Lights[i] != NULL)
		{
			delete Lights[i];
			Lights[i] = NULL;
		}
	}
}

void Dance::CleanUpBeforeReset()
{
	Target = NULL;
}

void Dance::StartDance()
{
	State = DANCE_STATE_DANCING;
	StartTurn = GGame::g_game->data.GameTurn;
}

void Dance::ProcessDances()
{
	DanceEditState::UpdateEveryGameTurn();
	FOREACH_LH_LIST_HEAD_SAFE(Dance, dance, GGame::g_game->GameLists.dances)
	{
		dance->Process();
	}
}

void Dance::Process()
{
	if (Target != NULL && !Target->IsAvailable())
	{
		if (IsAvailable())
		{
			Creature* creature = Target->CastCreature();
			if (creature != NULL)
			{
				creature->dance = NULL;
			}
			Target = NULL;
			ToBeDeleted(false);
		}
		return;
	}
	if (FollowTarget)
	{
		Pos = Target->Pos;
	}
	if (State == DANCE_STATE_WAITING && GDanceInfo::GetInfo()[Type].AutoStart && HasDanceProperlyStarted())
	{
		StartDance();
	}
	else if (Duration > 0 && GGame::g_game->GetGameTurn() - StartTurn > Duration)
	{
		State = DANCE_STATE_WAITING;
	}
	if (State == DANCE_STATE_DANCING && NumDancers > 0)
	{
		LHPoint pos;
		GLandscape::ConvertMapCoordToLandscapePoint(Pos, pos);
		LHPoint hand = GGame::g_game->MyInterface()->GetStatus()->GetHandPos();
		if (pos.GetDistanceSq(hand) < DANCE_CAMERA_HAND_DISTANCE_SQ)
		{
			++CameraNearTurns;
			if (!DanceCameraDisabled &&
			    CameraNearTurns > GGameInfo::Info.ConvertRealWorldSecondsToGameTicks(DANCE_CAMERA_DELAY_SECONDS))
			{
				UseDanceCamera = true;
			}
		}
		else
		{
			CameraNearTurns = 0;
		}
		GroupBehaviour::Process();
	}
}

bool32_t Dance::AreDancersMoving()
{
	uint32_t moving = 0;
	for (LHLinkedNode<DanceGroup*>* group = DanceGroups.GetStart(); group != NULL; group = group->next.Get())
	{
		for (LHLinkedNode<Living*>* dancer = group->payload->Dancers.GetStart(); dancer != NULL;
		     dancer = dancer->next.Get())
		{
			if (dancer->payload->IsMoving())
			{
				++moving;
			}
		}
	}
	float groups = DanceGroups.count;
	if (moving / groups > DANCE_MOVING_THRESHOLD)
	{
		return true;
	}
	return false;
}

#ifndef VERSION_BW1W100
float Dance::CalculateAverageFoodDesiredByDancers()
{
	float    total = 0.0f;
	uint32_t numDancers = 0;
	for (LHLinkedNode<DanceGroup*>* group = DanceGroups.GetStart(); group != NULL; group = group->next.Get())
	{
		numDancers += group->payload->Dancers.count;
		for (LHLinkedNode<Living*>* dancer = group->payload->Dancers.GetStart(); dancer != NULL;
		     dancer = dancer->next.Get())
		{
			Villager* villager = dynamic_cast<Villager*>(dancer->payload);
			if (villager != NULL)
			{
				total += villager->GetDesireForFood();
			}
		}
	}
	if (numDancers != 0)
	{
		return total / numDancers;
	}
	return 0.0f;
}
#endif

float Dance::CalculateAverageLifeDesiredByDancers()
{
	float    total = 0.0f;
	uint32_t numDancers = 0;
	for (LHLinkedNode<DanceGroup*>* group = DanceGroups.GetStart(); group != NULL; group = group->next.Get())
	{
		numDancers += group->payload->Dancers.count;
		for (LHLinkedNode<Living*>* dancer = group->payload->Dancers.GetStart(); dancer != NULL;
		     dancer = dancer->next.Get())
		{
			total += dancer->payload->CalculateLifeDesire();
		}
	}
	if (numDancers != 0)
	{
		return total / numDancers;
	}
	return 0.0f;
}

float Dance::CalculateFoodNeededByDancers()
{
	float food = 0.0f;
	for (LHLinkedNode<DanceGroup*>* group = DanceGroups.GetStart(); group != NULL; group = group->next.Get())
	{
		for (LHLinkedNode<Living*>* dancer = group->payload->Dancers.GetStart(); dancer != NULL;
		     dancer = dancer->next.Get())
		{
			Villager* villager = dynamic_cast<Villager*>(dancer->payload);
			if (villager != NULL)
			{
#ifdef VERSION_BW1W100
				food += ((const GVillagerInfo*)villager->info)->FoodReqiredForDinner;
#else
				food += (1.0f - villager->food) * ((const GVillagerInfo*)villager->info)->FoodReqiredForDinner;
#endif
			}
		}
	}
	return food;
}

#ifndef VERSION_BW1W100
void Dance::RemoveDancersBelowLife(void (Living::*action)(), float life)
{
	for (LHLinkedNode<DanceGroup*>* node = DanceGroups.GetStart(); node != NULL; node = node->next.Get())
	{
		DanceGroup* group = node->payload;
		while (group->Dancers.count > 0)
		{
			Living* living = group->Dancers.GetStart()->payload;
			if (1.0 - living->GetLife() > 1.0 - life)
			{
				(living->*action)();
				living->RemoveFromDance(false);
			}
		}
	}
}

void Dance::RemoveDancers(void (Living::*action)())
{
	for (LHLinkedNode<DanceGroup*>* node = DanceGroups.GetStart(); node != NULL; node = node->next.Get())
	{
		DanceGroup* group = node->payload;
		while (group->Dancers.count > 0)
		{
			Living* living = group->Dancers.GetStart()->payload;
			(living->*action)();
			living->RemoveFromDance(false);
		}
	}
}
#endif

void Dance::SetStateOfEveryVillagerDancing(VILLAGER_STATES state)
{
	for (LHLinkedNode<DanceGroup*>* group = DanceGroups.GetStart(); group != NULL; group = group->next.Get())
	{
		LHLinkedNode<Living*>* next;
		for (LHLinkedNode<Living*>* dancer = group->payload->Dancers.GetStart(); dancer != NULL; dancer = next)
		{
			next = dancer->next.Get();
			Villager* villager = dynamic_cast<Villager*>(dancer->payload);
			if (villager != NULL)
			{
				villager->SetTopState(state);
			}
		}
	}
}

void Dance::SetStateOfEveryVillagerDancingToDecideWhatToDo()
{
	for (LHLinkedNode<DanceGroup*>* group = DanceGroups.GetStart(); group != NULL; group = group->next.Get())
	{
		LHLinkedNode<Living*>* next;
		for (LHLinkedNode<Living*>* dancer = group->payload->Dancers.GetStart(); dancer != NULL; dancer = next)
		{
			next = dancer->next.Get();
			Villager* villager = dynamic_cast<Villager*>(dancer->payload);
			if (villager != NULL)
			{
				villager->SetTopState(VILLAGER_STATE_DECIDE_WHAT_TO_DO);
			}
		}
	}
}

#ifndef VERSION_BW1W100
void Dance::ValidateDancers(WorshipSite* site)
{
	if (site->GetFoodPot() != NULL)
	{
		for (LHLinkedNode<DanceGroup*>* group = DanceGroups.GetStart(); group != NULL; group = group->next.Get())
		{
			for (LHLinkedNode<Living*>* dancer = group->payload->Dancers.GetStart(); dancer != NULL;
			     dancer = dancer->next.Get())
			{
				Villager* villager = dynamic_cast<Villager*>(dancer->payload);
			}
		}
	}
}

bool32_t Dance::GetRandomVillager(Villager** villager)
{
	*villager = NULL;
	if (NumDancers != 0)
	{
		int index = GAME_RAND(521, NumDancers);
		for (LHLinkedNode<DanceGroup*>* group = DanceGroups.GetStart(); group != NULL; group = group->next.Get())
		{
			for (LHLinkedNode<Living*>* dancer = group->payload->Dancers.GetStart(); dancer != NULL;
			     dancer = dancer->next.Get())
			{
				if (--index < 0 && dancer->payload->info->type == OBJECT_TYPE_VILLAGER)
				{
					*villager = (Villager*)dancer->payload;
					return true;
				}
			}
		}
	}
	return false;
}

void Dance::ReloadDances(const char* file_name)
{
	FOREACH_LH_LIST_HEAD(Dance, dance, GGame::g_game->GameLists.dances)
	{
		dance->LoadDance(file_name);
	}
}
#endif

bool32_t Dance::Get3DSoundPos(LHPoint* pos)
{
	GLandscape::ConvertMapCoordToLandscapePoint(Pos, *pos);
	return true;
}

bool32_t Dance::HasDanceProperlyStarted()
{
	if (NumDancers > 0)
	{
		if (!WaitingForDancers)
		{
			WaitingForDancers = true;
			WaitStartTurn = GGame::g_game->data.GameTurn;
		}
		if (NumDancers > NumDancersExpected / 2 ||
		    (GGame::g_game->data.GameTurn - WaitStartTurn) / GGameInfo::Info.NumGameTicksPerSecond() >=
		        DANCE_MAX_SECONDS_WAITING_FOR_DANCERS)
		{
			return true;
		}
	}
	return false;
}

float Dance::GetAngle()
{
	WorshipSite* site = dynamic_cast<WorshipSite*>(Target);
	if (site != NULL)
	{
		return site->GetAngleFromCitadel();
	}
	return 0.0f;
}

void Dance::SetWorshipSpeed(float speed)
{
	float step = (float)(uint32_t)(speed * DANCE_WORSHIP_SPEED_STEPS) / DANCE_WORSHIP_SPEED_STEPS;
	Speed = step * (MaxDanceSpeed - MinDanceSpeed) + MinDanceSpeed;
	if (State == DANCE_STATE_DANCING && Speed != LastSpeed)
	{
		LastSpeed = Speed;
		Time = 0.0f;
	}
	WorshipSpeed = speed;
}

SCRIPT_OBJECT_TYPE Dance::GetScriptObjectType()
{
	return SCRIPT_OBJECT_TYPE_DANCE;
}

Living* Dance::FindLiving(int(__cdecl* callback)(GameThingWithPos*, SCRIPT_OBJECT_TYPE, uint32_t),
                          SCRIPT_OBJECT_TYPE type, uint32_t subtype)
{
	for (LHLinkedNode<DanceGroup*>* group = DanceGroups.GetStart(); group != NULL; group = group->next.Get())
	{
		for (LHLinkedNode<Living*>* dancer = group->payload->Dancers.GetStart(); dancer != NULL;
		     dancer = dancer->next.Get())
		{
			Living* living = dancer->payload;
			if (callback(living, type, subtype))
			{
				return living;
			}
		}
	}
	return NULL;
}

uint32_t Dance::GetGameTurnsActiveFor()
{
	return GGame::g_game->data.GameTurn - StartTurn;
}

GDanceInfo* Dance::GetInfo()
{
	return &GDanceInfo::Infos[Type];
}

bool32_t Dance::Save(GameOSFile& file)
{
	if (GroupBehaviour::Save(file))
	{
		file.WriteIt(Type);
		file.WriteIt(Unused);
		file.WriteIt(WorshipSpeed);
		file.WritePtr(Target);
		file.WriteIt(State);
		file.WriteIt(Duration);
		file.WriteIt(StartTurn);
		file.WriteIt(WaitingForDancers);
		file.WriteIt(WaitStartTurn);
		file.WriteIt(NumDancersExpected);
		file.WriteIt(Label);
		file.WriteIt(FollowTarget);
		file.WritePtr(FootpathLink);
		return true;
	}
	return false;
}

bool32_t Dance::Load(GameOSFile& file)
{
	if (GroupBehaviour::Load(file))
	{
		file.ReadIt(Type);
		file.ReadIt(Unused);
		file.ReadIt(WorshipSpeed);
		file.ReadPtr((GameThing**)&Target);
		file.ReadIt(State);
		file.ReadIt(Duration);
		file.ReadIt(StartTurn);
		file.ReadIt(WaitingForDancers);
		file.ReadIt(WaitStartTurn);
		file.ReadIt(NumDancersExpected);
		file.ReadIt(Label);
		file.ReadIt(FollowTarget);
		file.ReadPtr((GameThing**)&FootpathLink);
		return true;
	}
	return false;
}

DANCE_INFO Fixed::GetArtifactDanceInfo()
{
	float diameter = Get2DRadius() * 2.0f;
	if (diameter < 7.0f)
	{
		return DANCE_INFO_DANCE_AROUND_OBJECT_DIAMETER_LESS_7;
	}
	if (diameter < 10.0f)
	{
		return DANCE_INFO_DANCE_AROUND_OBJECT_DIAMETER_LESS_10;
	}
	return DANCE_INFO_DANCE_AROUND_OBJECT_DIAMETER_GREATER_20;
}

bool32_t Dance::AddFootpath(GFootpath* footpath)
{
	if (GetFootpathLink() == NULL)
	{
		FootpathLink = NEW(724) GFootpathLink();
	}
	GetFootpathLink()->AddFootpath(footpath);
	return true;
}

bool32_t Dance::RemoveFootpath(GFootpath* footpath)
{
	if (GetFootpathLink() != NULL)
	{
		FootpathLink->RemoveFootpath(footpath);
	}
	return true;
}

MapCoords Dance::GetArrivePos()
{
	MapCoords pos = Pos;
	pos.AddToWholeX(MAP_COORDS_HALF_CELL);
	return pos;
}

const char DanceKeyAction::ActionTypeNames[_DANCE_GROUP_ACTION_TYPE_COUNT][64] = {
	"SetShape",                       //
	"SetPos",                         //
	"SetSize",                        //
	"SetAction",                      //
	"AddPath",                        //
	"RemovePath",                     //
	"Proportion",                     //
	"ChangeGroup",                    //
	"WaitForSignal",                  //
	"SetState",                       //
	"SetStateOfProportion",           //
	"SetAngle",                       //
	"ShowGroup",                      //
	"HideGroup",                      //
	"SetPath",                        //
	"SetLivingType",                  //
	"SetVillagerType",                //
	"OffsetAngle",                    //
	"SetCamera",                      //
	"SetCameraTravelTime",            //
	"SetLightOnOrOff",                //
	"AttachLightToGroup",             //
	"SetLightBitmap",                 //
	"SetLightSynchronisationOnOrOff", //
};

const char DanceKeyAction::MovementKindNames[][64] = {
	"StandStill",            //
	"RotateDancers",         //
	"LookAt",                //
	"SpinAround",            //
	"RandomDance",           //
	"Pray",                  //
	"Funky",                 //
	"FaceIn",                //
	"FaceOut",               //
	"RotateShape",           //
	"PlayAnim",              //
	"ChangeSize",            //
	"MoveToPos",             //
	"FaceDirection",         //
	"Impressed",             //
	"Sad",                   //
	"Happy",                 //
	"LookingForSomething",   //
	"Sex",                   //
	"Mourning",              //
	"Talk",                  //
	"TalkAndPoint",          //
	"WorshipCreature",       //
	"DanceX",                //
	"DanceXPartner",         //
	"FemaleA",               //
	"FemaleB",               //
	"FemaleC",               //
	"MaleA",                 //
	"MaleB",                 //
	"MaleC",                 //
	"CreatureFaceIn",        //
	"CreatureFaceOut",       //
	"CreatureFaceDirection", //
	"CreatureDance",         //
	"CreatureIndividual",    //
	"CreatureStatic",        //
	"CreatureLookAt",        //
	"CreatureFacial",        //
	"CreatureGesture",       //
	"CreaturePoint",         //
	"",                      //
	"",                      //
};
