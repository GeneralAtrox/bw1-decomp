#ifndef BW1_DECOMP_VILLAGER_STATES_INCLUDED_H
#define BW1_DECOMP_VILLAGER_STATES_INCLUDED_H

#include <assert.h> /* For static_assert */
#include <minmax.h> /* For max */
#include <stdint.h> /* For uint32_t, uint8_t */

#include <chlasm/GStates.h> /* For VILLAGER_STATE_LAST_STATE */
#include <re_common.h>      /* For bool32_t */

#include "Villager.h"

class GameOSFile;

struct VillagerStateTableEntry
{
	bool32_t (Villager::*State)();
	bool32_t (Villager::*EntryState)(uint8_t current, uint8_t destination);
	bool32_t (Villager::*ExitState)(uint8_t state);
	bool32_t (Villager::*SaveState)(GameOSFile& file);
	bool32_t (Villager::*LoadState)(GameOSFile& file);
	uint32_t (Villager::*ReactToTownEmergency)();
	uint32_t (Villager::*Animation)();
	uint32_t (Villager::*TransitionAnimation)(bool32_t into, uint8_t state);
	void (Villager::*Validate)();

	// BW1W120 00d09198
	static VillagerStateTableEntry StateTable[VILLAGER_STATE_LAST_STATE];
};
static_assert(sizeof(VillagerStateTableEntry) == 0x90, "Data type is of wrong size");

class SortedObject : public Object
{
public:
	// BW1W120 00db9dcc BW1M119 01b9a958
	static Villager* InteractingVillager;

	// BW1W120 inlined BW1M119 inlined
	float GetInteractDesire()
	{
		float distance = max(GetDistanceFromObject(InteractingVillager), 0.0f);
		float desire = info->VillagerInteractDesire;
		float change = InteractingVillager->CalculateDesireChangeByDistance(distance, VILLAGER_INTERACT_DISTANCE);
		return desire * change;
	}

	// BW1W120 inlined BW1M119 0157b300
	bool operator<(SortedObject& other) { return GetInteractDesire() > other.GetInteractDesire(); }
};

#endif /* BW1_DECOMP_VILLAGER_STATES_INCLUDED_H */
