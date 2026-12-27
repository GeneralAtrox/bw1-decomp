#include "CreatureAttitudeConstants.h"
#include "GameTimeConstants.h"
#include "ColourConstants.h"

#include <string.h>

#include "Arena.h"
#include "ControlHand.h"
#include "Creature.h"
#include "Creature3D.h"
#include "CreaturePhysical.h"
#include "FireEffect.h"
#include "FireFly.h"
#include "Game.h"
#include "VirtualInfluence.h"
#include "WorshipSpellIcon.h"
#include "HelpProfile.h"
#include "InterfaceStatus.h"
#include "Object.h"
#include "ParticleContainer.h"
#include "Player.h"
#include "PlayerName.h"
#include "Reaction.h"
#include "Interface.h"

bool32_t GInterface::RemoveCurrentHandObjectAndPlaceOnMap(const MapCoords& pos, Object* object)
{
	if (RemoveFromCurrentHand() == object)
	{
		object->Pos = pos;
		object->InsertMapObject();
		return true;
	}
	return false;
}

GAME_RETURNS GInterface::ApplyChangesToHand(GAME_RETURNS ret, Object* object, const MapCoords* coords)
{
	if (ret == GAME_RETURNS_TO_BE_DELETED)
		return GAME_RETURNS_NONE;
	if (ret != GAME_RETURNS_RESOURCE_TAKEN)
	{
		if (ret == GAME_RETURNS_KEEP_IN_HAND || object == status->GetFirstObjectInCurrentHand())
		{
			Reaction::SetActiveAllReactionsInitiatedByObject(object, true);
			if (ret == GAME_RETURNS_REMOVE_FROM_HAND)
			{
				if (RemoveFromCurrentHand() != object)
					return GAME_RETURNS_NONE;
			}
			else if (ret == GAME_RETURNS_PLACE_ON_MAP)
			{
				if (coords == NULL)
					return GAME_RETURNS_NONE;
				RemoveCurrentHandObjectAndPlaceOnMap(*coords, object);
			}
			else if (ret == GAME_RETURNS_REMOVE_FROM_STATUS_HAND)
			{
				status->RemoveFromCurrentHand();
			}
		}
	}
	return ret;
}

bool32_t GInterface::ApplyInterfaceObjectToHandObject(Object* object, GestureSystemPacketData* data)
{
	MapCoords pos;
	InterfaceActionApplyRecievedPacket();
	if (object == NULL || !object->IsInteractable() || !status->ObjectHeldInHand())
	{
		InterfaceActionForceToNormal();
		return true;
	}
	Object* held = status->GetFirstObjectInCurrentHand();
	if (held == NULL)
		return false;
	if (held->IsInteractable() && held->ValidToApplyThisToObject(GetStatus(), object) == true)
	{
		pos = object->Pos;
		GAME_RETURNS ret = (GAME_RETURNS)held->ApplyThisToObject(GetStatus(), object, data);
		if (this == GGame::g_game->MyInterface())
		{
			if (object->IsSacrificeAltar())
				GGame::g_game->help_profile->Trigger(HELP_EVENT_TYPE_7);
			else
				GGame::g_game->help_profile->Trigger(HELP_EVENT_TYPE_6);
		}
		return ApplyChangesToHand(ret, held, &pos);
	}
	return false;
}

bool32_t GInterface::GiveHandObjectToInterfaceObject(Object* object, bool32_t hand_orientation)
{
	InterfaceActionApplyRecievedPacket();
	Object* held = status->GetFirstObjectInCurrentHand();
	if (object == NULL || !object->IsInteractable() || held == NULL || !held->IsInteractable())
	{
		InterfaceActionForceToNormal();
		return true;
	}
	if (object->InterfaceValidToGiveObject(GetStatus(), held) != true)
		return true;
	if (GGame::g_game->MyInterface() == this)
		GGame::g_game->help_profile->Trigger(HELP_EVENT_TYPE_5);
	Creature* creature = dynamic_cast<Creature*>(object);
	if (creature != NULL && !creature->IsInHandInteract())
	{
		if (GGame::g_game->MyInterface() == this)
			GetRenderHand()->GiveToCreature(creature);
		creature->GetCreature3D()->HandOrientation = hand_orientation;
		creature->TakeFromPlayersHand(GetStatus());
		return true;
	}
	GAME_RETURNS ret = object->InterfaceGiveObject(GetStatus(), held);
	return ApplyChangesToHand(ret, held, NULL);
}

bool32_t GInterface::ApplyCoordToHandObject(GestureSystemPacketData* data)
{
	LHPoint   position = data->Position;
	MapCoords coords(position);
	InterfaceActionApplyRecievedPacket();
	if (!status->ObjectHeldInHand())
	{
		InterfaceActionForceToNormal();
		return false;
	}
	Object* held = status->GetFirstObjectInCurrentHand();
	status->influence->Process();
	if (held->IsAvailable() && held->ValidToApplyThisToMapCoord(GetStatus(), coords) == true)
	{
		GAME_RETURNS ret = (GAME_RETURNS)held->ApplyThisToMapCoord(GetStatus(), coords, data);
		return ApplyChangesToHand(ret, held, &coords);
	}
	return false;
}

bool32_t GInterface::SelectMapCoordToFight(const MapCoords& coords)
{
	Object* fighter = GetFightingObject();
	GArena* arena = dynamic_cast<GArena*>(fighter);
	if (arena != NULL)
	{
		if (arena->LinkedThing != NULL && arena->LinkedThing != GGame::g_game->MyInterfaceStatus())
			return true;
		if (arena->LinkedThing == NULL)
			arena->LinkedThing = status;
	}
	InterfaceActionApplyRecievedPacket();
	if (fighter != NULL && fighter->IsAvailable() &&
	    fighter->ValidToSelectFightThisToMapCoord(GetStatus(), coords) == true)
		return fighter->SelectFightThisToMapCoord(GetStatus(), coords) == true;
	GParticleContainer::CreateSpotVisual(coords, SPOT_VISUAL_COMMAND_FAIL, 1.0f, fighter);
	return true;
}

bool32_t GInterface::ApplyMapCoordToFight(const MapCoords& coords)
{
	Object* fighter = GetFightingObject();
	GArena* arena = dynamic_cast<GArena*>(fighter);
	if (arena != NULL)
	{
		if (arena->LinkedThing != NULL && arena->LinkedThing != GGame::g_game->MyInterfaceStatus())
			return true;
		if (arena->LinkedThing == NULL)
			arena->LinkedThing = status;
	}
	InterfaceActionApplyRecievedPacket();
	if (fighter != NULL && fighter->IsAvailable() &&
	    fighter->ValidToApplyFightThisToMapCoord(GetStatus(), coords) == true)
		return fighter->ApplyFightThisToMapCoord(GetStatus(), coords) == true;
	GParticleContainer::CreateSpotVisual(coords, SPOT_VISUAL_COMMAND_FAIL, 1.0f, fighter);
	return true;
}

bool32_t GInterface::TapInterfaceObject(Object* object)
{
	if (object != NULL && object->IsInteractable() && object->InterfaceValidToTap(GetStatus()) == true)
	{
		if (this == GGame::g_game->MyInterface())
			GGame::g_game->help_profile->Trigger(HELP_EVENT_TYPE_8);
		if (object->IsRock())
			GetPlayer()->ConsiderMakingCreatureMimicPlayer(GetStatus(), DETECTED_PLAYER_ACTION_BREAK_ROCKS, object,
			                                               MAGIC_TYPE_NONE);
		return object->InterfaceTap(GetStatus());
	}
	return false;
}

bool32_t GInterface::PlaceObjectInMagicHand(Object* object)
{
	if (object != NULL && object->IsInteractable() && status->IsSpaceInHands() && !object->IsInMagicHand() &&
	    object->ValidForPlaceInHand(GetStatus()) == true && !object->IsCannotBePickedUp() &&
	    !(object->GameThingWithPos::Flags & GAME_THING_WITH_POS_FLAG_LOCKED_SELECT) &&
	    !(object->GameThing::Flags & GAME_THING_FLAG_PSYS_FLYING))
	{
		uint32_t placed = object->InterfaceSetInMagicHand(GetStatus());
		if (object->GetFireEffect() != NULL)
			object->GetFireEffect()->StartedMoving(!object->IsVillager(NULL));
		if (placed == true)
		{
			FireFly::CheckForFireFly(object->Pos);
			if (status->AddToCurrentHandArray(object) == true)
			{
				Reaction::CreateReaction(GetStatus(), REACTION_REACT_TO_HAND_PICK_UP, GetPlayer(), true);
				if (this == GGame::g_game->MyInterface())
				{
					if (object->InPhysics && object->Pos.Altitude() >= 0.0f)
						GGame::g_game->help_profile->Trigger(HELP_EVENT_TYPE_3);
					else
						GGame::g_game->help_profile->Trigger(HELP_EVENT_TYPE_2);
				}
			}
			else
			{
				InterfaceActionForceToNormal();
				if (object->IsAvailable())
					object->InsertMapObject();
				return false;
			}
		}
		else
		{
			InterfaceActionForceToNormal();
		}
		if (this == GGame::g_game->MyInterface())
		{
			Object* first = GetStatus()->GetFirstObjectInCurrentHand();
			GetRenderHand()->SetHeldObject(first);
		}
		return true;
	}
	InterfaceActionForceToNormal();
	return false;
}

bool32_t GInterface::ApplyUnlockProcess(Object* object, unsigned long unlock_value)
{
	status->UnlockValue = unlock_value;
	if (object != NULL && object->IsInteractable())
		return object->ApplyUnlockProcess(GetStatus());
	InterfaceActionForceToNormal();
	return false;
}

bool32_t GInterface::EmptyHand()
{
	if (status->ObjectHeldInHand())
	{
		Object* held = status->GetFirstObjectInCurrentHand();
		if (held->IsAvailable())
		{
			GAME_RETURNS ret = (GAME_RETURNS)held->ThrowObjectFromHand(GetStatus(), true);
			if (ret != GAME_RETURNS_RESOURCE_TAKEN)
				return ApplyChangesToHand(ret, held, NULL);
		}
	}
	return true;
}

bool32_t GInterface::StartLockedSelect(Object* object)
{
	if (object != NULL && object->IsInteractable() && !object->IsInHandInteract())
	{
		object->NetworkFriendlyStartLockedSelect(GetStatus());
		status->SetObjectInteract(object);
		object->Flags |= GAME_THING_WITH_POS_FLAG_INTERACTING;
		Creature* creature = dynamic_cast<Creature*>(object);
		if (creature != NULL)
		{
			LH3DCreature* creature3d = creature->GetCreature3D();
			memcpy(creature3d->SafeBuffer1, creature3d->SafeBuffer0, creature3d->NumBoneMatrices * sizeof(LHMatrix));
			creature->DestroySpell();
		}
		return true;
	}
	InterfaceActionForceToNormal();
	return false;
}

bool32_t GInterface::EndLockedSelect(Object* object)
{
	if (object == NULL || !object->IsInteractable())
	{
		InterfaceActionForceToNormal();
		if (object == NULL)
			return false;
	}
	object->NetworkFriendlyEndLockedSelect(GetStatus());
	status->SetObjectInteract(NULL);
	object->Flags &= ~GAME_THING_WITH_POS_FLAG_INTERACTING;
	return true;
}

bool32_t GInterface::InteractWithMapCoordObject(Object* object)
{
	if (object != NULL && object->IsInteractable() && object->InterfaceValidToInteractAsMapCoordsObject(GetStatus()))
		return object->InterfaceInteractAsMapCoordsObject(GetStatus());
	InterfaceActionForceToNormal();
	return false;
}

bool32_t GInterface::FightApplyToObject(Object* object, unsigned long action)
{
	Creature* creature;
	if (object != NULL && object->IsInteractable() && (creature = GetPlayer()->creature.Get()) != NULL)
	{
		creature->physical->Creature3d->AddToFightQueue(action, false);
		return true;
	}
	return false;
}

bool32_t GInterface::EndFightToObject(unsigned long time)
{
	GetPlayer()->creature->physical->Creature3d->ValidateFightEvent(time);
	return true;
}

bool32_t GInterface::FightSelectToObject(Object* object, unsigned long action)
{
	Creature* creature;
	if (object != NULL && object->IsInteractable() && (creature = GetPlayer()->creature.Get()) != NULL)
	{
		creature->physical->Creature3d->AddToFightQueue(action, true);
		return true;
	}
	return false;
}

bool32_t GInterface::InterfaceRequestSpell(SPELL_SEED_TYPE type)
{
	GPlayer* player = GetPlayer();
	if (player->ValidForRequestSpell(GetStatus(), type) == true)
		return player->RequestSpell(GetStatus(), type);
	return false;
}

bool32_t GInterface::InterfaceRequestSpellPrevious()
{
	GPlayer* player = GetPlayer();
	if (player->ValidForRequestSpellPrevious(GetStatus()) == true)
		return player->RequestSpellPrevious(GetStatus());
	return false;
}

bool32_t GInterface::RequestPowerUp(WorshipSpellIcon* icon, POWER_UP_TYPE type)
{
	if (icon != NULL && icon->ValidForRequestSpellPowerUp(GetStatus(), type) == true)
		return icon->RequestSpellPowerUp(GetStatus(), type);
	return false;
}
