#include "CellSize.h"
#include <Lionhead/LH3DLib/development/LH3DScaleConstants.h>
#include <Lionhead/LH3DLib/development/LH3DMathConstants.h>
#include "GameTimeConstants.h"
#if defined(VERSION_BW1W120) || defined(VERSION_BW1W130)
#include <string>
#endif
#include "Villager.h"

#include "chlasm/GStates.h"

#include "Abode.h"
#include "Field.h"
#include "FishFarm.h"
#include "Map.h"
#include "MultiMapFixed.h"
#include "Object.h"
#include "PlaceSupport.h"
#include "Player.h"
#include "TotemStatue.h"
#include "Town.h"
#include "TownCentre.h"
#include "Tree.h"
#include "Utils.h"
#include "VillagerInfo.h"
#include "VillagerStates.h"
#include "WorshipSite.h"

Villager* SortedObject::InteractingVillager = NULL;

// BW1W120 00db9dd0 BW1M119 null
static uint32_t UnusedStatic = 0;

bool32_t Villager::InteractDecideWhatToDoForOtherVillager()
{
	MapCoords pos = Pos;
	int       remaining = VILLAGER_INTERACT_SPIRAL_CELLS;
	long      spiralX = 1;
	long      spiralZ = 1;
	while (remaining != 0)
	{
		for (Object* object = pos.GetFirstObjectFixed(); object != NULL; object = object->GetMapChild(pos))
		{
			if (object != this && object->IsAvailable() && object->IsAbode())
			{
				Abode* abode = dynamic_cast<Abode*>(object);
				if (CheckMoveHouse(abode) == true)
					return true;
			}
		}
		remaining--;
		pos += *GUtils::Spiral(spiralX, spiralZ);
	}
	return DecideWhatToDo();
}

bool32_t Villager::InteractDecideWhatToDo()
{
	return DecideWhatToDo();
}

#ifndef VERSION_BW1W100
uint32_t Villager::GetDiscipleInteractState()
{
	switch (DiscipleType)
	{
	case VILLAGER_DISCIPLE_FARMER:
		return VILLAGER_STATE_CHECK_INTERACT_WITH_FIELD;
	case VILLAGER_DISCIPLE_FORESTER:
		return VILLAGER_STATE_CHECK_INTERACT_WITH_TREE;
	case VILLAGER_DISCIPLE_FISHERMAN:
		return VILLAGER_STATE_CHECK_INTERACT_WITH_FISH_FARM;
	case VILLAGER_DISCIPLE_BREEDER:
		return VILLAGER_STATE_CHECK_INTERACT_WITH_VILLAGER;
	case VILLAGER_DISCIPLE_BUILDER:
	case VILLAGER_DISCIPLE_MISSIONARY:
	case VILLAGER_DISCIPLE_CRAFTSMAN:
	case VILLAGER_DISCIPLE_CHANGE_HOUSE:
		return VILLAGER_STATE_CHECK_INTERACT_WITH_ABODE;
	default:
		return VILLAGER_STATE_INVALID_STATE;
	}
}
#endif

bool32_t Villager::FindCloseObjectsForInteract(LHOrderedLinkedList<SortedObject>* objects, const MapCoords& pos)
{
	MapCoords searchPos = pos;
	if (objects == NULL)
		return false;

	SortedObject::InteractingVillager = this;
	bool32_t found = false;
	long     spiralX = 1;
	long     spiralZ = 1;
	for (int remaining = VILLAGER_INTERACT_SPIRAL_CELLS; remaining != 0; remaining--)
	{
		if (searchPos.InBounds())
		{
			for (MapCellIterator it = searchPos.GetFirstIterator(); it.object != NULL;)
			{
				if (it.object != this && it.object->IsAvailable())
				{
					SortedObject* object = (SortedObject*)it.object;
					float         desire = object->GetInteractDesire();
					if (desire > VILLAGER_MIN_INTERACT_DESIRE)
					{
						ShowLine::Line(ShowLine::SHOW_LINE_DEBUG, pos, object->Pos, desire, 1.0f);
						objects->Insert(object);
						found = true;
					}
				}
				it.object = it.object->GetMapChild(*it.cell);
				it.MoveToMobileObsIfNeededAndPoss();
			}
		}
		searchPos += *GUtils::Spiral(spiralX, spiralZ);
	}
	return found;
}

bool32_t Villager::CheckMoveHouse(Object* object)
{
	Abode* abode = dynamic_cast<Abode*>(object);
	if (abode != NULL)
	{
		float fullness;
		if (IsChild())
			fullness = abode->GetPercentAbodeFullWithChildren();
		else
			fullness = abode->GetPercentAbodeFullWithAdults();
		if (fullness < 1.0f)
		{
			ForceMoveVillagerToAbode(abode);
			return true;
		}
		Town* town = abode->GetTown();
		if (town != NULL)
			return CheckMoveIntoTown(*town);
	}
	return false;
}

bool32_t Villager::CheckMoveIntoTown(Town& target_town)
{
	Abode* abode = target_town.FindAbodeWithSpaceInTown(this, 0.0f);
	if (abode == NULL && target_town.IsSpaceForNewVillager())
	{
		if (target_town.town_centre != NULL)
			abode = target_town.town_centre;
		else
			abode = target_town.AbodeList.head;
	}
	if (abode != NULL)
	{
		ForceMoveVillagerToAbode(abode);
		return true;
	}
	return false;
}

bool32_t Villager::CheckInteractWithAnimal()
{
	return false;
}

bool32_t Villager::CheckInteractWithWorshipSite()
{
	MultiMapFixed* building = dynamic_cast<MultiMapFixed*>(InteractObject.Get());
	if ((!building->IsBuilt() || building->GetDesireToBeRepaired() > 0.0f) && building->GetPlayer() == GetPlayer() &&
	    SetupBuildingObject(building) == true)
	{
		if (GetPlayer() != NULL)
			GetPlayer()->MakeCreatureEmpathiseWithPlayerTownDesire(TOWN_DESIRE_INFO_TO_BUILD, 0.5f, Pos);
		return true;
	}
	Town* town = GetTown();
	if (town != NULL)
	{
		WorshipSite* site = GetWorshipSite();
		if (site != NULL)
		{
			if (InteractObject.Get()->GetPlayer() == site->GetPlayer() && site->IsFunctional())
			{
				if (GetPlayer() != NULL)
					GetPlayer()->MakeCreatureEmpathiseWithPlayerTownDesire(TOWN_DESIRE_INFO_FOR_SUPPLY_WORSHIP, 0.5f,
					                                                       Pos);
				if (CheckNeededForWorship() == true)
					return true;

				float percentage = town->worship_percentage + 1.0 / town->GetPopulation();
				if (percentage <= 1.0f && town->GetTotemStatue() != NULL)
					town->GetTotemStatue()->SetWorshipPercentage(percentage);
				if (CheckNeededForWorship() == true)
					return true;
			}
		}
	}
	return false;
}

bool32_t Villager::CheckInteractWithAbode()
{
	MultiMapFixed* mmf = dynamic_cast<MultiMapFixed*>(InteractObject.Get());
	if (mmf != NULL && mmf->IsAvailable())
	{
		bool32_t build = false;
		if ((!mmf->IsBuilt() || mmf->GetDesireToBeRepaired() > 0.0f) && mmf->GetPlayer() == GetPlayer())
		{
			if (GetTown() == mmf->GetTown())
				build = true;
			else if (mmf->IsTownCentre())
			{
				ForceMoveVillagerToAbode((Abode*)mmf);
				build = true;
			}
		}
		if (build)
		{
			if (SetupBuildingObject(mmf) == true)
			{
				GetPlayer()->MakeCreatureEmpathiseWithPlayerTownDesire(TOWN_DESIRE_INFO_FOR_ABODES, 0.5f, Pos);
				return true;
			}
			return DecideWhatToDo();
		}
		if (CheckMoveHouse(mmf) == true)
			return true;
		if (mmf->GetPlayer() != GetPlayer())
		{
			SetCurrentUnion2Element(UNION2_TRADER);
			TradeTown = mmf->GetTown();
			SetTopState(VILLAGER_STATE_DECIDE_WHAT_TO_DO);
			return true;
		}
		if (mmf->IsWorkshop())
		{
			SetTopState(VILLAGER_STATE_DECIDE_WHAT_TO_DO);
			return true;
		}
		if (mmf == GetAbode())
			return GoHome();
	}
	return false;
}

bool32_t Villager::CheckInteractWithField()
{
	Field* field = dynamic_cast<Field*>(InteractObject.Get());
	if (field->GetPlayer() == GetPlayer())
	{
		if (SetFarmerGotoField(field, 1) == true)
		{
			if (GetPlayer() != NULL)
				GetPlayer()->MakeCreatureEmpathiseWithPlayerTownDesire(TOWN_DESIRE_INFO_FOR_FOOD, 0.5f, Pos);
			return true;
		}
	}
	return false;
}

bool32_t Villager::CheckInteractWithFishFarm()
{
	FishFarm* fishFarm = dynamic_cast<FishFarm*>(InteractObject.Get());
	if (fishFarm->GetPlayer() == GetPlayer())
	{
		if (VillagerBecomesFisherman(fishFarm) == true)
		{
			if (GetPlayer() != NULL)
				GetPlayer()->MakeCreatureEmpathiseWithPlayerTownDesire(TOWN_DESIRE_INFO_FOR_FOOD, 0.5f, Pos);
			return true;
		}
	}
	return false;
}

bool32_t Villager::CheckInteractWithTree()
{
	Tree* tree = dynamic_cast<Tree*>(InteractObject.Get());
	if (tree != NULL && FindTreeNearVillager(&tree))
	{
		if (GetPlayer() != NULL)
			GetPlayer()->MakeCreatureEmpathiseWithPlayerTownDesire(TOWN_DESIRE_INFO_FOR_WOOD, 0.5f, Pos);
		SetTopState(VILLAGER_STATE_FORESTER_ARRIVES_AT_FOREST);
		return ForesterArrivesAtForest();
	}
	SetTopState(VILLAGER_STATE_INTERACT_DECIDE_WHAT_TO_DO);
	return true;
}

bool32_t Villager::CheckInteractWithBall()
{
	return false;
}

bool32_t Villager::CheckInteractWithPot()
{
	return true;
}

bool32_t Villager::CheckInteractWithRock()
{
	return true;
}

bool32_t Villager::CheckInteractWithFootBall()
{
	return false;
}

bool32_t Villager::CheckInteractWithVillager()
{
	Villager* other = dynamic_cast<Villager*>(InteractObject.Get());
	if (other != NULL && other->IsFunctional())
	{
		if (other->GetPlayer() == GetPlayer() && IsSexuallyActive() && other->IsSexuallyActive() &&
		    GetInfo()->sex != other->GetInfo()->sex)
		{
			MakeVillagesMeet(other, VILLAGER_STATE_START_HAVING_SEX, 0.562f);
			SetCurrentUnion2Element(UNION2_PARTNER);
			Partner.Set(other);
			other->SetCurrentUnion2Element(UNION2_PARTNER);
			other->Partner.Set(this);
			return true;
		}
		MakeVillagesMeet(other, VILLAGER_STATE_VILLAGER_GOSSIPS, 3.0f);
		return true;
	}
	return false;
}

void Villager::SetDiscipleFollower(VILLAGER_DISCIPLE disciple_type)
{
	Flags |= VILLAGER_FLAG_DISCIPLE_FOLLOWER;
	DiscipleType = disciple_type;
	SetTopState(VILLAGER_STATE_DECIDE_WHAT_TO_DO);
}

bool32_t Villager::CheckInteractWithMagicLiving()
{
	return false;
}
