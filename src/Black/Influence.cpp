#include "GameTimeConstants.h"
#include "Influence.h"
#include "InfluenceInfo.h"

#include <Lionhead/LHLib/ver5.0/LHWin.h> /* For operator new(size_t, const char*, uint32_t) */
#include <stdio.h>                       /* For sprintf */
#include <string.h>                      /* For strlen */

#include "CameraExclusion.h"
#include "Citadel.h"
#include "Game.h"
#include "GameOSFile.h"
#include "InterfaceStatus.h"
#include "Landscape.h"
#include "Player.h"
#include "Script.h"
#include "Setup.h"
#include "Utils.h"
#include "VirtualInfluence.h"

#ifndef VERSION_BW1W100
// BW1W120 005cd4f0 BW1M119 null
float CalculateHighestOtherPlayerInfluence(const MapCoords& coords, GPlayer* player);
// BW1W120 005cd600 BW1M119 null
float CalculateInfluenceLead(const MapCoords& coords, GPlayer* player);
// BW1W120 005cd6c0 BW1M119 null
void FindPosOutsideInfluence(MapCoords* found, const MapCoords& coords, GPlayer* player);
// BW1W120 005cd980 BW1M119 null
void fn_005CD980();
// BW1W120 005cda10 BW1M119 null
void RemoveRingsInInfluence(const MapCoords& coords);
#endif

GInfluenceInfo GInfluenceInfo::Info;

float Influence::CalculatePlayerInfluence(const MapCoords& pos, GPlayer* player, int unused, INFL_CALC_TYPE type,
                                          bool32_t include_allies)
{
	if (player == NULL)
	{
		return 0.0f;
	}
	if (GGame::g_game->Gathering || player->InfiniteInfluence != 0)
	{
		return 1.0f;
	}
	for (GInterfaceStatus* status = player->GetNextInterfaceStatus(NULL); status != NULL;
	     status = player->GetNextInterfaceStatus(status))
	{
		float influence = status->influence->GetInterfaceStatusInfluence(pos, type);
		if (influence != 0.0f)
		{
			return influence;
		}
	}
	float influence = CalculatePlayerRawInfluence(pos, player, unused);
	if (include_allies && influence <= 0.0f)
	{
		return CalculateAllyInfluence(pos, player);
	}
	return influence;
}

float Influence::CalculatePlayerRawInfluence(const MapCoords& coords, GPlayer* player, int unused)
{
	float influence = 0.0f;
	if (player == NULL)
	{
		return 1.0f;
	}
	if (GGame::g_game->IsMultiplayerGame() && player->citadel.Get() == NULL)
	{
		return influence;
	}
	if (GGame::g_game->Gathering || player->InfiniteInfluence != 0)
	{
		return 1.0f;
	}
	if (player->citadel.Get() != NULL)
	{
		influence = player->citadel->CalculateInfluence(coords, unused);
	}
	for (Town* town = NULL; (town = player->towns.GetNext(town)) != NULL;)
	{
		influence += town->CalculateInfluence(coords, unused);
	}
	LHPoint point;
	GLandscape::ConvertMapCoordToLandscapePoint(coords, point);
	if (CameraExclusion::InsideInclusion(point, LHPoint(1.0f, 0.0f, 0.0f), NULL, NULL))
	{
		FOREACH_LH_LIST_HEAD_SAFE(InfluenceRing, ring, GGame::g_game->GameLists.InfluenceRingList)
		{
			GameThingWithPos* thing = ring->GetThing();
			if (thing == NULL || (thing->Flags & GAME_THING_WITH_POS_FLAG_UNAVAILABLE_FOR_STATE_CHANGE) == 0)
			{
				if (ring->Anti)
				{
					if (ring->GetPlayer() == player && ring->IsInInfluence(coords))
					{
						return 0.0f;
					}
				}
				else
				{
					influence += ring->CalculateInfluence(coords, player, unused);
				}
			}
		}
		CLAMP(influence, -1.0f, 1.0f);
	}
	else
	{
		return 0.0f;
	}
	return influence;
}

float Influence::CalculateAllyInfluence(const MapCoords& coords, GPlayer* player)
{
	for (GPlayer* ally = player->GetNextAllyPlayer(NULL); ally != NULL; ally = player->GetNextAllyPlayer(ally))
	{
		if (player->CanAllyUseInfluence(ally))
		{
			float influence = CalculatePlayerRawInfluence(coords, ally, 0);
			if (influence > 0.0f)
			{
				return influence;
			}
		}
	}
	return 0.0f;
}

bool32_t Influence::IsInPlayerRawInfluence(const MapCoords& coords, GPlayer* player)
{
	return CalculatePlayerRawInfluence(coords, player, 0) > 0.0f;
}

bool32_t Influence::IsInAntiInfluence(const MapCoords& coords, GPlayer* player)
{
	FOREACH_LH_LIST_HEAD_SAFE(InfluenceRing, ring, GGame::g_game->GameLists.InfluenceRingList)
	{
		if (ring->GetPlayer() == player && ring->Anti && ring->IsInInfluence(coords))
		{
			return true;
		}
	}
	return false;
}

#ifndef VERSION_BW1W100
float CalculateHighestOtherPlayerInfluence(const MapCoords& coords, GPlayer* player)
{
	float highest = 0.0f;
	for (GPlayer* other = GGame::g_game->GetNextPlayer(NULL); other != NULL;
	     other = GGame::g_game->GetNextPlayer(other))
	{
		if (player != other)
		{
			float influence = Influence::CalculatePlayerInfluence(coords, other, 0, INFL_CALC_TYPE_DEFAULT, true);
			highest = max(influence, highest);
		}
	}
	return highest;
}
#endif

float Influence::CalculateInfluenceOnRange(float distance, float radius, int unused)
{
	float fullRadius = GInfluenceInfo::Info.FullInfluenceRadius * radius;
	if (distance <= fullRadius)
	{
		return 1.0f;
	}
	float falloffRadius = (GInfluenceInfo::Info.FalloffRadius + GInfluenceInfo::Info.FullInfluenceRadius) * radius;
	if (distance <= falloffRadius)
	{
		return (1.0f - (distance - fullRadius) / (falloffRadius - fullRadius)) *
		       (1.0f - GInfluenceInfo::Info.FalloffDrop);
	}
	if (distance < radius)
	{
		return (1.0f - (distance - falloffRadius) / (radius - falloffRadius)) * 0.2;
	}
	return 0.0f;
}

#ifndef VERSION_BW1W100
float CalculateInfluenceLead(const MapCoords& coords, GPlayer* player)
{
	return Influence::CalculatePlayerInfluence(coords, player, 0, INFL_CALC_TYPE_DEFAULT, true) -
	       CalculateHighestOtherPlayerInfluence(coords, player);
}
#endif

GPlayer* Influence::CalculateMostInfluentialPlayer(const MapCoords& pos, float* influence)
{
	float    highest = 0.0f;
	GPlayer* mostInfluential = GGame::g_game->GetNeutralPlayer();
	for (GPlayer* player = GGame::g_game->GetNextPlayer(NULL); player != NULL;
	     player = GGame::g_game->GetNextPlayer(player))
	{
		float playerInfluence = CalculatePlayerInfluence(pos, player, 0, INFL_CALC_TYPE_DEFAULT, true);
		if (playerInfluence > highest)
		{
			highest = playerInfluence;
			mostInfluential = player;
		}
	}
	if (influence != NULL)
	{
		*influence = highest;
	}
	return mostInfluential;
}

#ifndef VERSION_BW1W100
void FindPosOutsideInfluence(MapCoords* found, const MapCoords& coords, GPlayer* player)
{
	MapCoords pos = coords;
	int       attempts = 50;
	long      spiralX = 1;
	long      spiralZ = 1;
	while (true)
	{
		if (Influence::CalculatePlayerInfluence(pos, player, 0, INFL_CALC_TYPE_DEFAULT, true) <= 0.0f)
		{
			*found = pos;
			return;
		}
		attempts--;
		pos += *GUtils::Spiral(spiralX, spiralZ);
		if (attempts == 0)
		{
			return;
		}
	}
}
#endif

InfluenceRing::InfluenceRing(const MapCoords& coords, GPlayer* player, float radius, bool32_t anti)
{
	SetThing(NULL);
	SetPos(coords);
	SetPlayer(player);
	Influence = radius;
	GGame::g_game->GameLists.InfluenceRingList.AddToFirst(this);
	Anti = anti;
}

InfluenceRing::InfluenceRing(GameThingWithPos* thing, GPlayer* player, float radius, bool32_t anti)
{
	SetThing(thing);
	SetPos(thing->Pos);
	SetPlayer(player);
	Influence = radius;
	GGame::g_game->GameLists.InfluenceRingList.AddToFirst(this);
	Anti = anti;
}

void InfluenceRing::ToBeDeleted(bool32_t delete_now)
{
	GGame::g_game->GameLists.InfluenceRingList.Remove(this);
	GameThingWithPos::ToBeDeleted(delete_now);
}

float InfluenceRing::CalculateInfluence(const MapCoords& coords, GPlayer* player, int unused)
{
	if (player != GetPlayer())
	{
		return 0.0f;
	}
	if (Anti)
	{
		return 0.0f;
	}
	float distance = GUtils::GetDistanceInMetres(Pos, coords);
	return Influence::CalculateInfluenceOnRange(distance, this->Influence, unused);
}

void InfluenceRing::SetThing(GameThingWithPos* thing)
{
	if (thing != NULL)
	{
		info.Set(thing);
	}
	else
	{
		info.Clear();
	}
}

#ifndef VERSION_BW1W100
void fn_005CD980() {}
#endif

InfluenceRing* InfluenceRing::Create(GameThingWithPos* thing, GPlayer* player, float radius, bool32_t anti)
{
	return NEW(400) InfluenceRing(thing, player, radius, anti);
}

InfluenceRing* InfluenceRing::Create(const MapCoords& coords, GPlayer* player, float radius, bool32_t anti)
{
	return NEW(410) InfluenceRing(coords, player, radius, anti);
}

#ifndef VERSION_BW1W100
void RemoveRingsInInfluence(const MapCoords& coords)
{
	InfluenceRing* ring = GGame::g_game->GameLists.InfluenceRingList.Get();
	while (ring != NULL)
	{
		InfluenceRing* next = GGame::g_game->GameLists.InfluenceRingList.GetNext(ring);
		if (ring->IsInInfluence(coords))
		{
			ring->ToBeDeleted(false);
		}
		ring = next;
	}
}
#endif

bool32_t InfluenceRing::IsInInfluence(const MapCoords& coords) const
{
	float distance = GUtils::GetDistanceInMetres(Pos, coords);
	float radius = Influence;
	return distance <= radius;
}

bool32_t InfluenceRing::SaveObject(LHOSFile& file, const MapCoords& coords)
{
	char text[200];
	char coordText[100];

	if (&coords != NULL)
	{
		Pos - coords;
	}
	if (info.IsClear())
	{
		sprintf(text, GSetup::GetCommandAsText(SCRIPT_FEATURE_COMMANDS_CREATE_INFLUENCE_RING),
		        Pos.ConvertToText(coordText), GetPlayer()->GetPlayerNumber(), (double)Influence);
		GSetup::WriteToFile(this, file, text, strlen(text));
		return true;
	}
	return false;
}

void InfluenceRing::UpdateInfluence(float influence)
{
	Influence = influence;
}

#ifndef VERSION_BW1W100
bool32_t InfluenceRing::CheckThing()
{
	if (info.IsClear() || info.IsValid())
	{
		return true;
	}
	ToBeDeleted(false);
	return false;
}
#endif

#ifdef VERSION_BW1WCI
bool32_t InfluenceRing::HasInflenceRing(GameThingWithPos* thing)
{
	InfluenceRing* ring = GGame::g_game->GameLists.InfluenceRingList.Get();
	while (ring != NULL)
	{
		InfluenceRing* next = GGame::g_game->GameLists.InfluenceRingList.GetNext(ring);
		if (ring->GetThing() == thing && !ring->Anti)
		{
			return true;
		}
		ring = next;
	}
	return false;
}
#endif

void InfluenceRing::ProcessRings()
{
	InfluenceRing* ring = GGame::g_game->GameLists.InfluenceRingList.Get();
	while (ring != NULL)
	{
		InfluenceRing* next = GGame::g_game->GameLists.InfluenceRingList.GetNext(ring);
		ring->Process();
		ring = next;
	}
}

GameThingWithPos* InfluenceRing::GetThing()
{
	if (!info.IsClear() && info.IsValid())
	{
		return (GameThingWithPos*)info.GetBase();
	}
	return NULL;
}

void InfluenceRing::Process()
{
	if (!info.IsClear())
	{
		if (info.IsValid())
		{
			Pos = ((GameThingWithPos*)info.GetBase())->Pos;
		}
		else
		{
			ToBeDeleted(false);
		}
	}
}

SCRIPT_OBJECT_TYPE InfluenceRing::GetScriptObjectType()
{
	return SCRIPT_OBJECT_TYPE_INFLUENCE_RING;
}

bool32_t InfluenceRing::Save(GameOSFile& file)
{
	if (GameThingWithPos::Save(file))
	{
		file.WritePtr(dynamic_cast<GameThingWithPos*>(info.GetBase()));
		file.WritePtr(player.Get());
		file.WriteIt(Influence);
		file.WriteIt(Anti);
		return true;
	}
	return false;
}

bool32_t InfluenceRing::Load(GameOSFile& file)
{
	if (GameThingWithPos::Load(file))
	{
		GameThingWithPos* thing;
		file.ReadPtr((GameThing**)&thing);
		info.Set(thing);
		file.ReadPtr((GameThing**)&player);
		file.ReadIt(Influence);
		file.ReadIt(Anti);
		return true;
	}
	return false;
}
