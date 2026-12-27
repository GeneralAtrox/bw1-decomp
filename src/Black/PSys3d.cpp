
#include "ZeroPointConstants.h"
#include "GameTimeConstants.h"
#include "HalfLifeConstants.h"
#include <Lionhead/LH3DLib/development/LH3DTech.h>
#include "PSysFileData.h"
#include "ControlHand.h"
#include "Game.h"            /* For GGame */
#include "GameInfo.h"        /* For GGameInfo */
#include "Interface.h"       /* For GInterface */
#include "InterfaceStatus.h" /* For GInterfaceStatus */
#include "JPSysInterface.h"
#include "Landscape.h"
#include "MagicInfo.h"
#include "ParticleCreator.h"
#include "PSysAtomCore.h"
#include "PSysBaseModifiers.h"
#include "PSysEvents.h"
#include "PSysUtilityPSys.h"
#include "Rand.h" /* For struct GRand */
#include "Spell.h"
#include "SpellEventInfo.h"

#ifdef VERSION_BW1WCI
#undef ORIGINAL_LINE
#define ORIGINAL_LINE(line) ((line) + 5)
#endif

PSysUtilityPSys* PSysUtilityPSys::Instance;

bool TEventCondition::TestConditionOnAtom(AtomCore* core)
{
	if (ConditionAlwaysTrueForCollection())
	{
		return ConditionTrueForAtom(core) != InvertResponse;
	}
	return ConditionTrueForCollection(core->Collection) != InvertResponse;
}

SpellTargets::SpellTargets() : CurrentTarget(0)
{
	Points.Clear();
	Objects.Clear();
}

SpellTargets::~SpellTargets()
{
	Points.Clear();
	Objects.Clear();
}

void SpellTargets::AddTarget(GameThing* target)
{
	Objects.PushBack(target);
}

void SpellTargets::ValidateTargets()
{
	for (long i = 0; i < Objects.GetSize();)
	{
		if (!Objects[i].IsValid())
		{
			Objects.RemoveAt(i);
		}
		else
		{
			i++;
		}
	}
}

void SpellTargets::GetNext(LHPoint* point)
{
	if (Objects.GetSize() + Points.GetSize() == 0)
	{
		*point = ZeroPoint;
		return;
	}
	CurrentTarget++;
	CurrentTarget %= Objects.GetSize() + Points.GetSize();
	if (CurrentTarget < Points.GetSize())
	{
		*point = Points[CurrentTarget];
	}
	else
	{
		GameThingWithPos* target = dynamic_cast<GameThingWithPos*>(Objects[CurrentTarget - Points.GetSize()].Get());
		if (target)
		{
			GLandscape::ConvertMapCoordToLandscapePoint(target->Pos, *point);
		}
	}
}

void SpellTargets::TakeTarget(LHPoint* point)
{
	if (Objects.GetSize() + Points.GetSize() == 0)
	{
		*point = ZeroPoint;
		return;
	}
	if (Points.GetSize() > 0)
	{
		Points.Pop(point);
	}
	else if (Objects.GetSize() > 0)
	{
		GTPointer<GameThing> object;
		Objects.Pop(&object);
		GameThingWithPos* target = dynamic_cast<GameThingWithPos*>(object.Get());
		if (target)
		{
			GLandscape::ConvertMapCoordToLandscapePoint(target->Pos, *point);
		}
	}
}

#ifndef VERSION_BW1W100
void SpellTargets::TakeTargetPoint(LHPoint* point)
{
	if (Points.GetSize() == 0)
	{
		*point = ZeroPoint;
	}
	else if (Points.GetSize() > 0)
	{
		Points.Pop(point);
	}
}
#endif

GameThingWithPos* SpellTargets::TakeTargetObject()
{
	return dynamic_cast<GameThingWithPos*>(TakeTargetGameThing());
}

GameThing* SpellTargets::TakeTargetGameThing()
{
	if (Objects.GetSize() == 0)
	{
		return NULL;
	}
	GTPointer<GameThing> target;
	Objects.Pop(&target);
	return target.Get();
}

GameThingWithPos* SpellTargets::GetTargetObject()
{
	return dynamic_cast<GameThingWithPos*>(GetTargetGameThing());
}

GameThing* SpellTargets::GetTargetGameThing()
{
	if (Objects.GetSize() == 0)
	{
		return NULL;
	}
	return Objects[0].Get();
}

long SpellTargets::GetSize()
{
	return Points.GetSize() + Objects.GetSize();
}

long SpellTargets::GetNumPoints()
{
	return Points.GetSize();
}

long SpellTargets::GetNumObjects()
{
	return Objects.GetSize();
}

unsigned long PSysFileData::GetMaxGroups()
{
	return ARRAY_SIZE(Groups);
}

void PSysFileData::SetMaxGroups(unsigned long max_groups) {}

uint32_t PSysManager::GetSaveType()
{
	return GAME_THING_TYPE_PSYS_MANAGER;
}

GPlayer* PSysManager::GetPlayer()
{
	return Player;
}

char* PSysManager::GetDebugText()
{
	return PSYS_DEBUG_TEXT;
}

PSysUtilityPSys::~PSysUtilityPSys()
{
	Reset();
	while (PSysFileData::List.First)
	{
		delete PSysFileData::List.First;
	}
}

PSysInterface* PSysUtilityPSys::GetOrCreateLocalGesturePSys()
{
	if (!LocalGesturePSys)
	{
		LocalGesturePSys = PSysInterface::Create(NULL, PARTICLE_TYPE_GESTURE_LOCAL, LHPoint(0.0f, 0.0f, 0.0f),
		                                         LHPoint(0.0f, 0.0f, 0.0f), 1.0f, PSysInterface::NET_GAME_TYPE_LOCAL);
		if (LocalGesturePSys)
		{
			LocalGesturePSys->SetPlayer(GGame::g_game->MyPlayer());
		}
	}
	return LocalGesturePSys;
}

void PSysUtilityPSys::ResetLocalGesturePSys()
{
	delete LocalGesturePSys;
	LocalGesturePSys = NULL;
	LocalGestureActive = false;
}

PSysInterface* PSysUtilityPSys::GetOrCreateGesturePSys()
{
	if (!GesturePSys)
	{
		GesturePSys = PSysInterface::Create(NULL, PARTICLE_TYPE_GESTURE, LHPoint(0.0f, 0.0f, 0.0f),
		                                    LHPoint(0.0f, 0.0f, 0.0f), 1.0f, PSysInterface::NET_GAME_TYPE_LOCAL);
		if (GesturePSys)
		{
			GesturePSys->SetPlayer(GGame::g_game->MyPlayer());
		}
	}
	return GesturePSys;
}

void PSysUtilityPSys::ResetGesturePSys()
{
	delete GesturePSys;
	GesturePSys = NULL;
}

void PSysUtilityPSys::ProcessGesturePSys()
{
	PSysInterface* system = GetOrCreateGesturePSys();
	if (system)
	{
		PSysProcessInfo info;
		info.Strength = 1.0f;
		if (system->Process(info, GGameInfo::Info.MillisecondsPerGameTurn) == PSysInterface::PROCESS_FINISHED)
		{
			ResetGesturePSys();
		}
	}
}

PSysInterface* PSysUtilityPSys::GetOrCreateOnFirePSys()
{
	if (!OnFirePSys)
	{
		OnFirePSys = PSysInterface::Create(NULL, PARTICLE_TYPE_ON_FIRE, LHPoint(0.0f, 0.0f, 0.0f),
		                                   LHPoint(0.0f, 0.0f, 0.0f), 1.0f, PSysInterface::NET_GAME_TYPE_GAME);
	}
	return OnFirePSys;
}

void PSysUtilityPSys::ResetOnFirePSys()
{
	delete OnFirePSys;
	OnFirePSys = NULL;
}

void PSysUtilityPSys::ProcessOnFirePSys(unsigned long milliseconds)
{
	PSysInterface* system = GetOrCreateOnFirePSys();
	if (system)
	{
		PSysProcessInfo info;
		info.Strength = 1.0f;
		if (system->Process(info, milliseconds) == PSysInterface::PROCESS_FINISHED)
		{
			ResetOnFirePSys();
		}
	}
}

void PSysUtilityPSys::DrawOnFirePSys()
{
	if (OnFirePSys)
	{
		OnFirePSys->Draw(true);
	}
}

PSysInterface* PSysUtilityPSys::GetOrCreateExplodeObjectPSys()
{
	if (!ExplodeObjectPSys)
	{
		ExplodeObjectPSys = PSysInterface::Create(NULL, PARTICLE_TYPE_EXPLODE_OBJECT, LHPoint(0.0f, 0.0f, 0.0f),
		                                          LHPoint(0.0f, 0.0f, 0.0f), 1.0f, PSysInterface::NET_GAME_TYPE_LOCAL);
	}
	return ExplodeObjectPSys;
}

void PSysUtilityPSys::ResetExplodeObjectPSys()
{
	delete ExplodeObjectPSys;
	ExplodeObjectPSys = NULL;
}

void PSysUtilityPSys::ProcessExplodeObjectPSys()
{
	PSysInterface* system = GetOrCreateExplodeObjectPSys();
	if (system)
	{
		PSysProcessInfo info;
		info.Strength = 1.0f;
		if (system->Process(info) == PSysInterface::PROCESS_FINISHED)
		{
			ResetExplodeObjectPSys();
		}
	}
}

void PSysUtilityPSys::DrawExplodeObjectPSys()
{
	if (ExplodeObjectPSys)
	{
		ExplodeObjectPSys->Draw(true);
	}
}

PSysInterface* PSysUtilityPSys::GetOrCreateLightningStrikePSys()
{
	if (!LightningStrikePSys)
	{
		LightningStrikePSys = PSysInterface::Create(NULL, PARTICLE_TYPE_LIGHTNING_STRIKE, LHPoint(0.0f, 0.0f, 0.0f),
		                                            LHPoint(0.0f, 0.0f, 0.0f), 1.0f, PSysInterface::NET_GAME_TYPE_GAME);
	}
	return LightningStrikePSys;
}

void PSysUtilityPSys::ResetLightningStrikePSys()
{
	delete LightningStrikePSys;
	LightningStrikePSys = NULL;
}

void PSysUtilityPSys::ProcessLightningStrikePSys()
{
	PSysInterface* system = GetOrCreateLightningStrikePSys();
	if (system)
	{
		PSysProcessInfo info;
		info.Strength = 1.0f;
		if (system->Process(info, GGameInfo::Info.MillisecondsPerGameTurn) == PSysInterface::PROCESS_FINISHED)
		{
			ResetLightningStrikePSys();
		}
	}
}

void PSysUtilityPSys::DrawLightningStrikePSys()
{
	if (LightningStrikePSys)
	{
		LightningStrikePSys->Draw(true);
	}
}

PSysInterface* PSysUtilityPSys::GetOrCreateSpellPointPSys()
{
	if (!SpellPointPSys)
	{
		SpellPointPSys = PSysInterface::Create(NULL, PARTICLE_TYPE_MANA_PATH, LHPoint(0.0f, 0.0f, 0.0f),
		                                       LHPoint(0.0f, 0.0f, 0.0f), 1.0f, PSysInterface::NET_GAME_TYPE_LOCAL);
	}
	return SpellPointPSys;
}

void PSysUtilityPSys::ResetSpellPointPSys()
{
	delete SpellPointPSys;
	SpellPointPSys = NULL;
}

void PSysUtilityPSys::ProcessSpellPointPSys()
{
	PSysInterface* system = GetOrCreateSpellPointPSys();
	if (system)
	{
		PSysProcessInfo info;
		info.Strength = 1.0f;
		if (system->Process(info, GGameInfo::Info.MillisecondsPerGameTurn) == PSysInterface::PROCESS_FINISHED)
		{
			ResetSpellPointPSys();
		}
	}
}

void PSysUtilityPSys::DrawSpellPointPSys()
{
	if (SpellPointPSys)
	{
		SpellPointPSys->Draw(true);
	}
}

PSysInterface* PSysUtilityPSys::GetOrCreateBeliefSpritePSys()
{
	if (!BeliefSpritePSys)
	{
		BeliefSpritePSys = PSysInterface::Create(NULL, PARTICLE_TYPE_BELIEF_SPRITE, LHPoint(0.0f, 0.0f, 0.0f),
		                                         LHPoint(0.0f, 0.0f, 0.0f), 1.0f, PSysInterface::NET_GAME_TYPE_LOCAL);
		BeliefSpritePSys->SetPlayer(GGame::g_game->MyPlayer());
	}
	return BeliefSpritePSys;
}

void PSysUtilityPSys::ResetBeliefSpritePSys()
{
	delete BeliefSpritePSys;
	BeliefSpritePSys = NULL;
}

void PSysUtilityPSys::ProcessBeliefSpritePSys()
{
	PSysInterface* system = GetOrCreateBeliefSpritePSys();
	if (system)
	{
		PSysProcessInfo info;
		info.Strength = 1.0f;
		if (system->Process(info, GGameInfo::Info.MillisecondsPerGameTurn) == PSysInterface::PROCESS_FINISHED)
		{
			ResetBeliefSpritePSys();
		}
	}
}

void PSysUtilityPSys::DrawBeliefSpritePSys()
{
	if (BeliefSpritePSys)
	{
		BeliefSpritePSys->Draw(true);
	}
}

PSysInterface* PSysUtilityPSys::GetOrCreateSpellSelectionPSys()
{
	if (!SpellSelectionPSys)
	{
		SpellSelectionPSys = PSysInterface::Create(NULL, PARTICLE_TYPE_SPELL_SELECTION, LHPoint(0.0f, 0.0f, 0.0f),
		                                           LHPoint(0.0f, 0.0f, 0.0f), 1.0f, PSysInterface::NET_GAME_TYPE_LOCAL);
	}
	return SpellSelectionPSys;
}

void PSysUtilityPSys::ResetSpellSelectionPSys()
{
	delete SpellSelectionPSys;
	SpellSelectionPSys = NULL;
	SpellSelectionActive = false;
}

void PSysUtilityPSys::ResetPickupPSys()
{
	delete PickupPSys;
	PickupPSys = NULL;
}

void PSysUtilityPSys::DrawPickupPSys()
{
	if (PickupPSys)
	{
		PSysProcessInfo info;
		info.Strength = 1.0f;
		info.GesturePosition = GGame::g_game->MyInterface()->GetRenderHand()->GetPos();
		if (PickupPSys->manager->GetAge() > PSYS_PICKUP_MAX_AGE ||
		    PickupPSys->Process(info, max(1, LH3DTech::GetGameTimeInc())) == PSysInterface::PROCESS_FINISHED)
		{
			ResetPickupPSys();
		}
		else
		{
			PickupPSys->Draw(1.0f, true);
		}
	}
}

void PSysUtilityPSys::ResetPutdownPSys()
{
	delete PutdownPSys;
	PutdownPSys = NULL;
}

void PSysUtilityPSys::DrawPutdownPSys()
{
	if (PutdownPSys)
	{
		PSysProcessInfo info;
		info.Strength = 1.0f;
		info.GesturePosition = PutdownPosition;
		if (PutdownPSys->manager->GetAge() > PutdownMaxAge ||
		    PutdownPSys->Process(info, max(1, LH3DTech::GetGameTimeInc())) == PSysInterface::PROCESS_FINISHED)
		{
			ResetPutdownPSys();
		}
		else
		{
			PutdownPSys->Draw(1.0f, true);
		}
	}
}

GJPSysInterface* PSysUtilityPSys::CreatePutdownPSys(RESOURCE_TYPE type, bool poisoned, float scale)
{
	ResetPutdownPSys();
	PARTICLE_TYPE particleType;
	if (type == RESOURCE_TYPE_FOOD)
	{
		particleType = poisoned ? PARTICLE_TYPE_FOOD_PUTDOWN_POISONED : PARTICLE_TYPE_FOOD_PUTDOWN;
	}
	else
	{
		particleType = PARTICLE_TYPE_WOOD_PUTDOWN;
	}
	PutdownPSys = GJPSysInterface::Create(NULL, particleType, LHPoint(0.0f, 0.0f, 0.0f), LHPoint(0.0f, 0.0f, 0.0f),
	                                      1.0f, PSysInterface::NET_GAME_TYPE_LOCAL);
	PutdownMaxAge = scale;
	PutdownPosition = GGame::g_game->MyInterface()->GetRenderHand()->GetPos();
	return PutdownPSys;
}

GJPSysInterface* PSysUtilityPSys::CreatePickupPSys(PSysGlobal::PICKUP_TYPE type)
{
	ResetPickupPSys();
	PARTICLE_TYPE particleType = PARTICLE_TYPE_FOOD_PICKUP;
	switch (type)
	{
	case PSysGlobal::PICKUP_TYPE_FOOD:
		particleType = PARTICLE_TYPE_FOOD_PICKUP;
		break;
	case PSysGlobal::PICKUP_TYPE_POISONED_FOOD:
		particleType = PARTICLE_TYPE_FOOD_PICKUP_POISONED;
		break;
	case PSysGlobal::PICKUP_TYPE_WOOD:
		particleType = PARTICLE_TYPE_WOOD_PICKUP;
		break;
	case PSysGlobal::PICKUP_TYPE_FOOD_FISH:
		particleType = PARTICLE_TYPE_FOOD_PICKUP_FISH;
		break;
	}
	PickupPSys = GJPSysInterface::Create(NULL, particleType, LHPoint(0.0f, 0.0f, 0.0f), LHPoint(0.0f, 0.0f, 0.0f), 1.0f,
	                                     PSysInterface::NET_GAME_TYPE_LOCAL);
	return PickupPSys;
}

void PSysUtilityPSys::Reset()
{
	ResetOnFirePSys();
	ResetPickupPSys();
	ResetPutdownPSys();
	ResetLocalGesturePSys();
	ResetGesturePSys();
	ResetLightningStrikePSys();
	ResetSpellPointPSys();
	ResetBeliefSpritePSys();
	ResetSpellSelectionPSys();
	ResetExplodeObjectPSys();
}

void PSysUtilityPSys::DrawLoop()
{
	DrawOnFirePSys();
	DrawPickupPSys();
	DrawPutdownPSys();
	DrawExplodeObjectPSys();
	DrawSpellPointPSys();
	DrawBeliefSpritePSys();
	DrawLightningStrikePSys();
	DrawGesturePSys();
}

void PSysUtilityPSys::InitialiseOneTimeOnly() {}

void PSysUtilityPSys::CloseOneTimeOnly() {}

uint32_t GJPSysInterface::Process(const PSysProcessInfo& info)
{
	return Process(info, GGameInfo::Info.MillisecondsPerGameTurn);
}

uint32_t GJPSysInterface::Process(const PSysProcessInfo& info, unsigned long milliseconds)
{
	unsigned long closeDown = PSYS_MANAGER_STATE_CLOSE_DOWN;
	if (manager->IsInState(closeDown) && manager->FileData->DeleteOnCloseDown)
		return PROCESS_FINISHED;
	return manager->DoOneUpdate(info, milliseconds);
}

void GJPSysInterface::Draw(bool draw_flag)
{
	Draw(GGame::g_game->TurnFraction, draw_flag);
}

GJDoubleLinkList<PSysFileData> PSysFileData::List;

void PersistentOwner::Clear()
{
	LHLinkedNode<Persistent*>* node;
	while ((node = Objects.GetStart()) != NULL)
	{
		delete node->payload;
		Objects.Remove(node->payload);
	}
}

void PersistentOwner::DefineProperties(PropertyList* list) {}

PersistentOwner::~PersistentOwner()
{
	Clear();
}

PSysFileData::~PSysFileData()
{
	Clear();
	List.RemoveFromList(this);
}

PSysFileData::PSysFileData() : PersistentOwner(NULL)
{
	for (long group = 0; group < PSYS_FILE_DATA_MAX_GROUPS; group++)
	{
		Groups[group].TransformHierarchy = 0;
		Groups[group].InitiallyCreated = false;
	}
	Previous = NULL;
	Next = List.First;
	if (List.First != NULL)
	{
		List.First->Previous = this;
	}
	List.First = this;
	List.Count++;
	ParticleType = PARTICLE_TYPE_NONE;
	DeleteOnCloseDown = true;
	MaxSpellAge = -1.0f;
}

void PSysFileData::PreLoadData()
{
	for (LHLinkedNode<ParticleCreator*>* node = ParticleCreators.GetStart(); node != NULL; node = node->next.Get())
	{
		node->payload->PreLoadData();
	}
}

bool PSysFileData::GetInitiallyCreated(unsigned long group)
{
	return Groups[group].InitiallyCreated;
}

void PSysFileData::SetInitiallyCreated(unsigned long group, bool initially_created)
{
	Groups[group].InitiallyCreated = initially_created;
}

bool PSysFileData::GetTransformHierarchy(unsigned long group)
{
	return Groups[group].TransformHierarchy == PSYS_FILE_DATA_TRANSFORM_HIERARCHY;
}

void PSysFileData::SetTransformHierarchy(unsigned long group, bool transform_hierarchy)
{
	Groups[group].TransformHierarchy = transform_hierarchy == true ? PSYS_FILE_DATA_TRANSFORM_HIERARCHY : 0;
}

void SpellTargets::AddTarget(const LHPoint& point)
{
	Points.PushBack(point);
}

float PSysManager::TimeStep = 0.0f;
float PSysManager::OneOverTimeStep = 0.0f;

// BW1W120 00672990 BW1M119 013e5c40
static float NoFunction(float range)
{
	return 0.0f;
}

// BW1W120 006729a0 BW1M119 013e5c10
static long NoFunction(long range)
{
	return 0;
}

float (*PSysManager::FloatRandFunction)(float range);
long (*PSysManager::RandFunction)(long range);

float PSysManager::PSysFloatRand(float range)
{
	return FloatRandFunction(range);
}

float PSysManager::PSysFloatRand(float min, float max)
{
	return FloatRandFunction(max - min) + min;
}

long PSysManager::PSysRand(long range)
{
	return RandFunction(range);
}

void PSysManager::PSysRandR3(LHPoint* point)
{
	do
	{
		point->x = FloatRandFunction(2.0f) - 1.0f;
		point->y = FloatRandFunction(2.0f) - 1.0f;
		point->z = FloatRandFunction(2.0f) - 1.0f;
	} while (point->GetNormeSq() > 1.0f);
}

void PSysManager::OnClearMap() {}

class RandInit
{
public:
	// BW1W120 inlined BW1M119 null
	RandInit()
	{
		PSysManager::FloatRandFunction = NoFunction;
		PSysManager::RandFunction = NoFunction;
		Scale = 1.0f / GDATA_FLOAT_RAND_RANGE;
	}

	float Scale;
};

// BW1W120 00d4e0b8 BW1M119 0164e188
static RandInit rand_init;

float PSysManager::FloatRand(float range)
{
	return GAME_RAND(1019, GDATA_FLOAT_RAND_RANGE) * rand_init.Scale * range;
}

long PSysManager::Rand(long range)
{
	return GAME_RAND(1024, range);
}

float PSysManager::LocalFloatRand(float range)
{
	return GRand::LocalRand(GDATA_FLOAT_RAND_RANGE) * rand_init.Scale * range;
}

long PSysManager::LocalRand(long range)
{
	return GRand::LocalRand(range);
}

PSysManager::~PSysManager()
{
	Collections.DeleteAll();
}

const LHPoint* PSysManager::GetOrigin() const
{
	return &Origin;
}

void PSysManager::SetOrigin(const LHPoint& origin)
{
	Origin = origin;
}

void PSysManager::SetOriginAndMoveAllAtoms(const LHPoint& origin)
{
	if (origin == Origin)
	{
		return;
	}
	LHPoint offset = origin - Origin;
	for (LHLinkedNode<AtomCollection*>* node = Collections.GetStart(); node != NULL; node = node->next.Get())
	{
		node->payload->RecursiveMoveAllGlobalAtomsBy(offset);
	}
	Origin = origin;
}

void PSysManager::SetInitialVelocity(const LHPoint& velocity)
{
	InitialDirection = velocity;
	InitialVelocity = velocity;
	InitialSpeed = velocity.GetNorme();
	if (InitialSpeed > PSYS_MANAGER_MIN_SPEED)
	{
		InitialDirection *= 1.0f / InitialSpeed;
	}
	else
	{
		InitialSpeed = 0.0f;
		InitialDirection = LHPoint(1.0f, 0.0f, 0.0f);
	}
}

void PSysManager::SetState(const unsigned long& state)
{
	if (state == PSYS_MANAGER_STATE_CLOSE_DOWN && !IsInState(PSYS_MANAGER_STATE_CLOSE_DOWN))
	{
		CloseDownAge = GetAge();
		Spell* spell = (Spell*)OwnerSpell;
		if (spell && !spell->ClosedDown)
		{
			spell->CloseDown();
		}
	}
	State |= state;
}

bool PSysManager::IsInState(const unsigned long& state) const
{
	return (State & state) != 0;
}

void PSysManager::Start()
{
	Age = 0.0f;
	for (long group = 0; group < PSYS_FILE_DATA_MAX_GROUPS; group++)
	{
		if (FileData->Groups[group].InitiallyCreated)
		{
			CreateCollection(group, NULL);
		}
	}
	SpellEventInfo info(SPELL_EVENT_TYPE_START, Origin);
	SpellEvent(info);
}

AtomCollection* PSysManager::FindBaseCollection(long group)
{
	LHLinkedNode<AtomCollection*>* node;
	for (node = Collections.GetStart(); node != NULL; node = node->next.Get())
	{
		if (node->payload->Group == group)
		{
			break;
		}
	}
	return node ? node->payload : NULL;
}

AtomCore* PSysManager::CreateAtomInBaseGroup(long group, long next_group)
{
	AtomCollection* collection = FindBaseCollection(group);
	if (!collection)
	{
		return NULL;
	}
	AtomCore* atom = AtomCore::Create();
	collection->InitNewAtom(atom, next_group);
	return atom;
}

AtomCore* PSysManager::CreateAtomInBaseGroup(long group, const GJArray<long>& next_groups)
{
	AtomCollection* collection = FindBaseCollection(group);
	if (!collection)
	{
		return NULL;
	}
	AtomCore* atom = AtomCore::Create();
	collection->InitNewAtom(atom, next_groups);
	return atom;
}

bool PSysManager::GetNetUnsafeCanTakeCamera()
{
	return NetUnsafeIsMyInterfaceCasting();
}

long PSysManager::GetPowerUpLevel()
{
	return OwnerSpell ? ((Spell*)OwnerSpell)->GetMagicInfo()->PowerUpType : POWER_UP_TYPE_NONE;
}

bool PSysManager::NetUnsafeIsMyInterfaceCasting()
{
	return OwnerSpell ? ((Spell*)OwnerSpell)->NetUnsafeIsMyInterfaceCasting() == true : true;
}

bool PSysManager::IsCreatureCasting()
{
	if (!OwnerSpell)
	{
		return false;
	}
	return ((Spell*)OwnerSpell)->IsCreatureCasting() == true;
}

bool PSysManager::IsHumanPlayerCasting()
{
	return OwnerSpell ? ((Spell*)OwnerSpell)->IsHumanPlayerCasting() == true : false;
}

bool PSysManager::IsScriptCasting()
{
	return OwnerSpell ? ((Spell*)OwnerSpell)->IsScriptCasting() == true : false;
}

LHPoint PSysManager::GetNetUnsafePos()
{
	return GGame::g_game->MyInterface()->GetRenderHand()->GetPos();
}

void PSysManager::GetCurrentGesturePosn(LHPoint* pos)
{
	*pos = ProcessInfo.GesturePosition;
}

float PSysManager::GetCurrentGestureAngularVel()
{
	return ProcessInfo.GestureAngularVelocity;
}

float PSysManager::GetCurrentHeading()
{
	return (float)atan2(ProcessInfo.CameraForwardUnitVector.z, ProcessInfo.CameraForwardUnitVector.x);
}

void PSysManager::GetCurrentHeading(LHPoint* heading)
{
	*heading = ProcessInfo.CameraForwardUnitVector;
	heading->y = 0.0f;
}
