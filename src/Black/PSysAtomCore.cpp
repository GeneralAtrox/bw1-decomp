#include <Lionhead/LH3DLib/development/LHMatrixHelpers.h>

#include "Chain.h"
#include "GameTimeConstants.h"
#include "HalfLifeConstants.h"
#include "PSysAtomCore.h"
#include "PSysBaseModifiers.h"
#include "PSysFileData.h"
#include "PSysManager.h"
#include "PSysRenderParticle.h"

uint32_t AtomCore::GetSaveType()
{
	return GAME_THING_TYPE_ATOM_CORE;
}

char* AtomCore::GetDebugText()
{
	return PSYS_DEBUG_TEXT;
}

uint32_t AtomCollection::GetSaveType()
{
	return GAME_THING_TYPE_ATOM_COLLECTION;
}

char* AtomCollection::GetDebugText()
{
	return PSYS_DEBUG_TEXT;
}

// BW1W120 00d4e11c BW1M119 01b41e9c
static long AtomCollectionCount;
// BW1W120 00d4e118 BW1M119 01b41ea0
static long AtomCoreCount;
// BW1W120 00d4e108 BW1M119 01b41ea4
static const LHPoint NoParentVelocity(0.0f, 0.0f, 0.0f);

#ifndef VERSION_BW1W100
void AtomCore::OnClearMap() {}
#endif

AtomCore* AtomCore::Create()
{
	AtomCore* core = NEW(46) AtomCore();
	core->RandomSeed = PSysManager::PSysRand(ATOM_CORE_RANDOM_SEED_COUNT);
	return core;
}

AtomCore::AtomCore()
	: Previous(NULL), Next(NULL), Velocity(0.0f, 0.0f, 0.0f), BirthTime(-1.0f), BaseScale(1.0f), Scale(1.0f),
	  StretchHeight(1.0f), LocalPos(0.0f, 0.0f, 0.0f), Colour(LH3D_COLOR_WHITE), Specular(0), DrawOnFirstUpdate(false),
	  DrawPosState(DRAW_POS_STATE_NEW), HasBeenDeflected(false), InUse(false), PreviousFrameTime(0.0f), FrameTime(0.0f),
	  GravityScale(1.0f), Collection(NULL), Offset(NULL), Particle(NULL)
{
	AtomCoreCount++;
	RotationMatrix.SetIdentity();
	RandomSeed = 0;
}

AtomCore::~AtomCore()
{
	DeleteSubCollections();
	if (Particle != NULL)
	{
		delete Particle;
		Particle = NULL;
	}
	while (PSysSound* sound = Sounds.Head())
	{
		DetachSound(sound);
	}
	while (BaseAtomModifierData* data = ModifierData.Head())
	{
		ModifierData.DeleteFromList(data);
	}
	if (Offset != NULL)
	{
		Offset->DecReference();
		Offset = NULL;
	}
	AtomCoreCount--;
}

void AtomCore::SetDrawOffset(DrawOffset* offset)
{
	if (Offset != NULL)
	{
		Offset->DecReference();
	}
	Offset = offset;
	offset->AddReference();
}

void AtomCore::DeleteSubCollections()
{
	while (AtomCollection* collection = SubCollections.Head())
	{
		SubCollections.RemoveFromList(collection);
		delete collection;
	}
}

void AtomCore::AddSubCollections(const GJArray<long>& groups)
{
	for (long i = 0; i < groups.GetSize(); i++)
	{
		long group = groups.Entry(i);
		if (group != -1)
		{
			Collection->Manager->CreateCollection(group, this);
		}
	}
}

void AtomCore::AddSubCollection(long group)
{
	if (group != -1)
	{
		Collection->Manager->CreateCollection(group, this);
	}
}

void AtomCore::MoveToBaseGroup(long group)
{
	PSysManager* manager = Collection->Manager;
	MoveToCollection(manager->FindBaseCollection(group));
}

void AtomCore::MoveToCollection(AtomCollection* collection)
{
	if (Collection != NULL)
	{
		Collection->Atoms.RemoveFromList(this);
	}
	Collection = collection;
	if (Collection != NULL)
	{
		Collection->Atoms.InsertIntoList(this);
	}
}

float AtomCore::GetRadius()
{
	if (Particle == NULL)
	{
		return 1.0f;
	}
	return Particle->GetRadius(Scale * BaseScale);
}

long AtomCore::GetIndexInCollection()
{
	long index = 0;
	for (AtomCore* atom = Collection->Atoms.First; atom != NULL; atom = atom->Next)
	{
		if (atom == this)
		{
			return index;
		}
		index++;
	}
	return 0;
}

float AtomCore::GetAtomAge() const
{
	PSysManager* manager = Collection->Manager;
	if (manager == NULL)
	{
		return 0.0f;
	}
	return manager->Age - BirthTime;
}

void AtomCore::SetAtomAge(float age)
{
	PSysManager* manager = Collection->Manager;
	if (manager != NULL)
	{
		BirthTime = manager->Age - age;
	}
}

void AtomCore::LocalToGlobal(LHPoint* pos) const
{
	if (Collection != NULL)
	{
		Collection->LocalToGlobal(pos);
	}
}

void AtomCore::LocalToGlobal(LHMatrix* matrix) const
{
	if (Collection != NULL)
	{
		Collection->LocalToGlobal(matrix);
	}
}

void AtomCore::GlobalToLocal(LHPoint* pos) const
{
	if (Collection != NULL)
	{
		Collection->GlobalToLocal(pos);
	}
}

#ifndef VERSION_BW1W100
void AtomCore::GlobalToLocal(LHMatrix* matrix) const
{
	if (Collection != NULL)
	{
		Collection->GlobalToLocal(matrix);
	}
}
#endif

void AtomCore::CalculateGlobalPos(LHPoint* pos) const
{
	*pos = LocalPos;
	LocalToGlobal(pos);
}

void AtomCore::CompLocalMatrix(LHMatrix* matrix) const
{
	*matrix = RotationMatrix;
	float scale = Scale * BaseScale;
	float stretchedScale = scale * StretchHeight;
	matrix->GetVectorX().x *= scale;
	matrix->GetVectorX().y *= scale;
	matrix->GetVectorX().z *= scale;
	matrix->GetVectorY().x *= stretchedScale;
	matrix->GetVectorY().y *= stretchedScale;
	matrix->GetVectorY().z *= stretchedScale;
	matrix->GetVectorZ().x *= scale;
	matrix->GetVectorZ().y *= scale;
	matrix->GetVectorZ().z *= scale;
	matrix->GetPos().x = LocalPos.x;
	matrix->GetPos().y = LocalPos.y;
	matrix->GetPos().z = LocalPos.z;
}

void AtomCore::CalculateGlobalPos(LHMatrix* matrix) const
{
	CompLocalMatrix(matrix);
	LocalToGlobal(matrix);
}

void AtomCore::GetRandomSurfacePos(LHPoint* pos) const
{
	if (Particle != NULL)
	{
		LHMatrix matrix;
		CalculateGlobalPos(&matrix);
		Particle->GetRandomSurfacePos(matrix, pos);
	}
}

long AtomCore::GetFrame() const
{
	return (long)fmodf(FrameTime, (float)AnimInfo.FrameCount);
}

void AtomCore::SetFrame(long frame)
{
	PreviousFrameTime = frame;
	FrameTime = frame;
}

void AtomCore::SetRotationMatrix(const LHMatrix& matrix)
{
	RotationMatrix = matrix;
	RotationMatrix.GetPos().Set(0.0f, 0.0f, 0.0f);
}

void AtomCore::SetMatrix(const LHMatrix& matrix)
{
	LocalPos.Set(matrix.GetPos().x, matrix.GetPos().y, matrix.GetPos().z);
	Scale = matrix.GetVectorY().GetNorme();
	RotationMatrix = matrix;
	RotationMatrix.ScaleMatrixOnly(1.0f / Scale);
	RotationMatrix.GetPos().Set(0.0f, 0.0f, 0.0f);
}

void AtomCore::SetAngleXYZ(float angle_x, float angle_y, float angle_z)
{
	RotationMatrix.SetRotationX(angle_x);
	RotationMatrix.PostRotateY(angle_y);
	RotationMatrix.PostRotateZ(angle_z);
}

void AtomCore::SetAngleY(float angle)
{
	RotationMatrix.SetRotationY(angle);
}

void AtomCore::SetAngleZ(float angle)
{
	SetRotationZ(RotationMatrix, angle);
}

void AtomCore::RandomiseOrientation()
{
	SetAngleXYZ(PSysManager::PSysFloatRand(TWO_PI), PSysManager::PSysFloatRand(TWO_PI),
	            PSysManager::PSysFloatRand(TWO_PI));
}

void AtomCore::GetLastGlobalMovement(LHPoint* movement) const
{
	if (DrawPosState == DRAW_POS_STATE_READY)
	{
		*movement = LastDrawPosInfo.Transform.GetPos() - DrawPosInfo.Transform.GetPos();
	}
	else
	{
		*movement = NoParentVelocity;
	}
}

void AtomCore::PostMultTransToTop(LHMatrix* matrix) const
{
	if (Collection == NULL)
	{
		return;
	}
	if (GetTransmitsTransform())
	{
		AtomCore* parent = GetParentAtom();
		if (parent != NULL)
		{
			parent->PostMultTransToTop(matrix);
		}
	}
	else
	{
		LHMatrix local;
		CompLocalMatrix(&local);
		matrix->PostMultiply(local);
	}
}

void AtomCore::StopSound(PSysSound* sound)
{
	DetachSound(sound);
}

PSysSound* AtomCore::GetSoundOfAction(long action)
{
	GJDoubleLinkList<PSysSound>::Iterator sound(Sounds);
	while (true)
	{
		if (sound.IsFinished())
		{
			return NULL;
		}
		if (sound->SoundAction.Action == action)
		{
			return sound.GetRef();
		}
		sound++;
	}
}

bool AtomCore::HasActiveSoundOfAction(long action)
{
	bool active = false;
	for (GJDoubleLinkList<PSysSound>::Iterator sound(Sounds); !active && !sound.IsFinished(); sound++)
	{
		active = sound->SoundAction.Action == action && sound->IsActive();
	}
	return active;
}

#ifndef VERSION_BW1W100
bool AtomCore::HasActiveSound()
{
	bool active = false;
	for (GJDoubleLinkList<PSysSound>::Iterator sound(Sounds); !active && !sound.IsFinished(); sound++)
	{
		active = sound->IsActive();
	}
	return active;
}
#endif

void AtomCore::StopAllSounds()
{
	while (PSysSound* sound = Sounds.Head())
	{
		DetachSound(sound);
	}
}

#ifndef VERSION_BW1W100
void AtomCollection::OnClearMap() {}
#endif

AtomCollection::AtomCollection() : Previous(NULL), Next(NULL)
{
	Init();
}

AtomCollection::AtomCollection(AtomCore* parent, PSysManager* manager, long group) : Previous(NULL), Next(NULL)
{
	Init();
	ParentAtom = parent;
	Manager = manager;
	Group = group;
	BirthTime = Manager->GetAge();
	TransmitsTransform = Manager->FileData->Groups[Group].TransformHierarchy;
	if (parent != NULL)
	{
		parent->InsertSubCollection(this);
	}
	for (AtomCore* atom = parent; atom != NULL; atom = atom->GetParentAtom())
	{
		if (atom->GetTransmitsTransform())
		{
			InGlobalCoords = false;
		}
	}
	AddGroupModifiers(Group);
}

void AtomCollection::Init()
{
	AtomCollectionCount++;
	InterpolateDrawPos = true;
	ParentAtom = NULL;
	Group = -1;
	Manager = NULL;
	Alpha = LH3D_COLOR_OPAQUE;
	ParticleChain = NULL;
	ShouldBeEmitting = true;
	InGlobalCoords = true;
	BirthTime = 0.0f;
	TransmitsTransform = false;
}

AtomCollection::~AtomCollection()
{
	RemoveAllModifiers();
	while (AtomCore* atom = Atoms.Head())
	{
		DeleteFromAtomList(atom);
	}
	delete ParticleChain;
	while (ModifierData.First != NULL)
	{
		ModifierData.DeleteFromList(ModifierData.First);
	}
	AtomCollectionCount--;
}

void AtomCollection::SetParentAtom(AtomCore* parent)
{
	if (ParentAtom != NULL && parent != ParentAtom)
	{
		ParentAtom->SubCollections.RemoveFromList(this);
	}
	if (parent != NULL && parent != ParentAtom)
	{
		parent->InsertSubCollection(this);
	}
	ParentAtom = parent;
}

void AtomCollection::AddGroupModifiers(long group)
{
	if (group != -1)
	{
		for (LHLinkedNode<const AtomCollectionModifier*>* node = Manager->FileData->Groups[group].Modifiers.GetStart();
		     node != NULL; node = node->next.Get())
		{
			AddModifier(node->payload);
		}
	}
}

const LHPoint* AtomCollection::GetCurrentParentPos()
{
	if (ParentAtom == NULL)
	{
		return Manager->GetOrigin();
	}
	return &ParentAtom->LocalPos;
}

void AtomCollection::GetCurrentParentPosInLocals(LHPoint* pos)
{
	if (ParentAtom == NULL)
	{
		*pos = *Manager->GetOrigin();
		GlobalToLocal(pos);
		return;
	}
	*pos = ParentAtom->LocalPos;
	ParentAtom->LocalToGlobal(pos);
	GlobalToLocal(pos);
}

#ifndef VERSION_BW1W100
void AtomCollection::GetCurrentParentPosInGlobals(LHPoint* pos)
{
	*pos = ParentAtom->GetLocalPos();
	ParentAtom->CalculateGlobalPos(pos);
}
#endif

const LHPoint* AtomCollection::GetCurrentParentVel()
{
	if (ParentAtom == NULL)
	{
		return &NoParentVelocity;
	}
	return &ParentAtom->Velocity;
}

void AtomCollection::AddToAtomList(AtomCore* core)
{
	Atoms.InsertIntoList(core);
	Manager->NumAtoms++;
}

void AtomCollection::DeleteFromAtomList(AtomCore* core)
{
	Atoms.RemoveFromList(core);
	delete core;
	Manager->NumAtoms--;
}

void AtomCollection::CommonInitNewAtom(AtomCore* core)
{
	if (core != NULL)
	{
		core->Collection = this;
		AddToAtomList(core);
		core->Velocity = LHPoint(0.0f, 0.0f, 0.0f);
		core->SetAtomAge(0.0f);
		core->InUse = true;
		if (ParentAtom == NULL)
		{
			core->SetLocalPos(*Manager->GetOrigin());
		}
		else if (ParentAtom->GetTransmitsTransform())
		{
			core->SetLocalPos(LHPoint(0.0f, 0.0f, 0.0f));
		}
		else
		{
			LHMatrix matrix;
			matrix.SetIdentity();
			ParentAtom->PostMultTransToTop(&matrix);
			LHPoint pos(0.0f, 0.0f, 0.0f);
			matrix.TransformPoint(pos);
			core->SetLocalPos(pos);
		}
	}
}

void AtomCollection::InitNewAtom(AtomCore* core, const GJArray<long>& groups)
{
	CommonInitNewAtom(core);
	core->AddSubCollections(groups);
}

#ifndef VERSION_BW1W100
long AtomCollection::CountModifiersOfType(long flags)
{
	long count = 0;
	for (LHLinkedNode<const AtomCollectionModifier*>* node = Modifiers.GetStart(); node != NULL;
	     node = node->next.Get())
	{
		if ((node->payload->Flags & flags) && node->payload->ReferenceCount != 0)
		{
			count++;
		}
	}
	for (AtomCore* atom = Atoms.First; atom != NULL; atom = atom->Next)
	{
		for (AtomCollection* sub = atom->SubCollections.First; sub != NULL; sub = sub->Next)
		{
			count += sub->CountModifiersOfType(flags);
		}
	}
	return count;
}
#endif

bool AtomCollection::IsThereAModifierOfType(long flags)
{
	for (LHLinkedNode<const AtomCollectionModifier*>* node = Modifiers.GetStart(); node != NULL;
	     node = node->next.Get())
	{
		if (node->payload->Flags & flags)
		{
			return true;
		}
	}
	for (AtomCore* atom = Atoms.First; atom != NULL; atom = atom->Next)
	{
		for (AtomCollection* sub = atom->SubCollections.First; sub != NULL; sub = sub->Next)
		{
			if (sub->IsThereAModifierOfType(flags))
			{
				return true;
			}
		}
	}
	return false;
}

void AtomCollection::InitNewAtom(AtomCore* core, long group)
{
	CommonInitNewAtom(core);
	core->AddSubCollection(group);
}

float AtomCollection::GetAge()
{
	if (Manager == NULL)
	{
		return 0.0f;
	}
	return Manager->Age - BirthTime;
}

void AtomCollection::AddModifier(const AtomCollectionModifier* modifier)
{
	if (Modifiers.Add(modifier))
	{
		modifier->AddReference(this);
	}
}

#ifndef VERSION_BW1W100
void AtomCollection::RecursiveAddModifier(long group, const AtomCollectionModifier* modifier)
{
	if (group == Group)
	{
		AddModifier(modifier);
	}
	for (AtomCore* atom = Atoms.First; atom != NULL; atom = atom->Next)
	{
		for (AtomCollection* sub = atom->SubCollections.First; sub != NULL; sub = sub->Next)
		{
			sub->RecursiveAddModifier(group, modifier);
		}
	}
}
#endif

void AtomCollection::RecursiveMoveAllGlobalAtomsBy(const LHPoint& offset)
{
	if (IsInGlobalCoords())
	{
		for (GJDoubleLinkList<AtomCore>::Iterator atom(Atoms); !atom.IsFinished(); atom++)
		{
			atom->SetLocalPos(atom->GetLocalPos() + offset);
			for (GJDoubleLinkList<AtomCollection>::Iterator sub(atom->GetSubCollections()); !sub.IsFinished(); sub++)
			{
				sub->RecursiveMoveAllGlobalAtomsBy(offset);
			}
		}
	}
}

void AtomCollection::RemoveAllModifiers(long flags)
{
	LHLinkedNode<const AtomCollectionModifier*>* node = Modifiers.GetStart();
	while (node != NULL)
	{
		LHLinkedNode<const AtomCollectionModifier*>* next = node->next.Get();
		if (node->payload->Flags & flags)
		{
			node->payload->DeleteReference(this);
			Modifiers.Remove(node->payload);
		}
		node = next;
	}
}

#ifndef VERSION_BW1W100
void AtomCollection::RecursiveRemoveAllModifiers(long group, long flags)
{
	if (group == Group)
	{
		RemoveAllModifiers(flags);
	}
	for (AtomCore* atom = Atoms.First; atom != NULL; atom = atom->Next)
	{
		for (AtomCollection* sub = atom->SubCollections.First; sub != NULL; sub = sub->Next)
		{
			sub->RecursiveRemoveAllModifiers(group, flags);
		}
	}
}
#endif

void AtomCollection::ApplyModifiers()
{
	LHLinkedNode<const AtomCollectionModifier*>* node = Modifiers.GetStart();
	while (node != NULL)
	{
		const AtomCollectionModifier*                modifier = node->payload;
		bool                                         keep = modifier->PossiblyModifyAtomCollection(this);
		LHLinkedNode<const AtomCollectionModifier*>* next = node->next.Get();
		if (!keep || (modifier->RemoveOnCloseDown == true && Manager->IsInState(PSYS_MANAGER_STATE_CLOSE_DOWN)))
		{
			modifier->DeleteReference(this);
			Modifiers.Remove(modifier);
		}
		node = next;
	}
	for (AtomCore* atom = Atoms.First; atom != NULL; atom = atom->Next)
	{
		for (AtomCollection* sub = atom->SubCollections.First; sub != NULL; sub = sub->Next)
		{
			sub->ApplyModifiers();
		}
	}
}

void AtomCollection::CalculateDrawPos(const CalculateDrawPosInfo* parent_info)
{
	for (AtomCore* atom = Atoms.First; atom != NULL; atom = atom->Next)
	{
		atom->CalculateDrawPos(parent_info);
	}
}

void AtomCollection::LocalToGlobal(LHPoint* pos) const
{
	if (!InGlobalCoords && ParentAtom != NULL)
	{
		LHMatrix matrix;
		matrix.SetIdentity();
		LocalToGlobal(&matrix);
		matrix.TransformPoint(*pos);
	}
}

void AtomCollection::LocalToGlobal(LHMatrix* matrix) const
{
	if (!InGlobalCoords)
	{
		for (AtomCore* atom = ParentAtom; atom != NULL; atom = atom->GetParentAtom())
		{
			if (atom->GetTransmitsTransform())
			{
				LHMatrix local;
				atom->CompLocalMatrix(&local);
				matrix->PostMultiply(local);
			}
		}
	}
}

#ifndef VERSION_BW1W100
void AtomCollection::GlobalToLocal(LHMatrix* matrix) const
{
	if (!InGlobalCoords)
	{
		LHMatrix transform;
		transform.SetIdentity();
		for (AtomCore* atom = ParentAtom; atom != NULL; atom = atom->GetParentAtom())
		{
			if (atom->GetTransmitsTransform())
			{
				LHMatrix local;
				atom->CompLocalMatrix(&local);
				transform.PostMultiply(local);
			}
		}
		LHMatrix inverse;
		inverse.SetInverse(transform);
		matrix->PostMultiply(inverse);
	}
}
#endif

void AtomCollection::GlobalToLocal(LHPoint* pos) const
{
	if (!InGlobalCoords)
	{
		LHMatrix transform;
		bool     hasTransform = false;
		for (AtomCore* atom = ParentAtom; atom != NULL; atom = atom->GetParentAtom())
		{
			if (atom->GetTransmitsTransform())
			{
				LHMatrix local;
				atom->CompLocalMatrix(&local);
				LHMatrix inverse;
				inverse.SetInverse(local);
				if (!hasTransform)
				{
					transform.SetIdentity();
					hasTransform = true;
				}
				transform.PreMultiply(inverse);
			}
		}
		if (hasTransform == true)
		{
			transform.TransformPoint(*pos);
		}
	}
}
