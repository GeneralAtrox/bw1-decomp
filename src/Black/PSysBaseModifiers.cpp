#include "ParticleConstants.h"
#include "GameTimeConstants.h"
#include "HalfLifeConstants.h"

#include <d3dtypes.h>

#include "Chain.h"
#include "GJUtils.h"
#include "GJVnoise.h"
#include "Game.h"
#include "ParticleCreator.h"
#include "PSysModifiers.h" /* For class BaseCollectionModifierData */
#include "PSysAtomCore.h"  /* For class AtomCollection, class AtomCore */
#include "PSysBaseModifiers.h"
#include "PSysEvents.h" /* For class TEventCondition */
#include "PSysManager.h"
#include "PSysProperties.h"
#include "PSysRules.h"

// BW1W120 00677490 BW1M119 013f1de0
template <>
void t_spline<LHPoint>(GJArray<KPSI_Element<LHPoint> >& elements, long count, float first_derivative,
                       float last_derivative);

// BW1W120 00c022a8 BW1M119 01988168
static bool32_t UseNoise = true;

float FloatProvider::GetValueForCollection(AtomCollection* collection)
{
	return Value;
}

AtomCollectionModifier::AtomCollectionModifier(PersistentOwner* owner) : Persistent(owner), Group(-1), Condition(NULL)
{
	ReferenceCount = 0;
	RemoveOnCloseDown = false;
	Flags = PSYS_MODIFIER_FLAGS_ATOM_COLLECTION_MODIFIER;
}

void AtomCollectionModifier::AddReference(AtomCollection* collection) const
{
	ReferenceCount++;
}

void AtomCollectionModifier::DeleteReference(AtomCollection* collection) const
{
	ReferenceCount--;
}

bool AtomCollectionModifier::PossiblyModifyAtomCollection(AtomCollection* collection) const
{
	if (Condition != NULL && !Condition->ConditionAlwaysTrueForCollection() &&
	    Condition->ConditionTrueForCollection(collection) == Condition->InvertResponse)
	{
		return true;
	}
	return ModifyAtomCollection(collection);
}

bool AtomCollectionModifier::ModifyAtomCollection(AtomCollection* collection) const
{
	if (Condition != NULL && !Condition->ConditionAlwaysTrueForAtom())
	{
		for (AtomCore* atom = collection->Atoms.First; atom != NULL;)
		{
			AtomCore* next = atom->Next;
			if (Condition->ConditionTrueForAtom(atom) != Condition->InvertResponse)
			{
				ModifyAtomCore(atom);
			}
			atom = next;
		}
	}
	else
	{
		for (AtomCore* atom = collection->Atoms.First; atom != NULL;)
		{
			AtomCore* next = atom->Next;
			ModifyAtomCore(atom);
			atom = next;
		}
	}
	return true;
}

UR_SimpleBeam::UR_SimpleBeam(PersistentOwner* owner) : AtomCreateRule(owner)
{
	Flags ^= PSYS_MODIFIER_FLAGS_CREATES_ATOMS;
	BeamGroup = -1;
	RandomFrac = 0.1f;
	ForkScaleMin = ForkScaleMax = 1.0f;
	ForkGroup = -1;
	NumSplinePoints = 5;
	NumBeams = 3;
	WiggleFreq = 4.0f;
	WiggleSpeed = 1.0f;
	SpeedV = 1.0f;
}

UR_Plasma::UR_Plasma(PersistentOwner* owner) : AtomCreateRule(owner)
{
	Flags ^= PSYS_MODIFIER_FLAGS_CREATES_ATOMS;
	BeamGroup = -1;
	RandomFrac = 0.1f;
	ForkScaleMin = ForkScaleMax = 1.0f;
	ForkGroup = -1;
	NumSplinePoints = 5;
	NumBeams = 3;
	WiggleFreq = 4.0f;
	WiggleSpeed = 1.0f;
	SpeedV = 1.0f;
	MaxAlpha = LH3D_COLOR_CHANNEL_MAX;
	ChainCreator = NULL;
	ScaleTangents = 1.0f;
	RandomTangents = 0.2f;
	JointsPerArc = 19;
}

bool UR_Plasma::ModifyAtomCollection(AtomCollection* collection) const
{
	if (!PCreator)
	{
		return false;
	}
	SpellTargets* targets = &collection->Manager->Targets;
	while (targets->GetNumObjects() > 0)
	{
		GameThing*    target = targets->TakeTargetGameThing();
		UR_PlasmaInf* info = dynamic_cast<UR_PlasmaInf*>(target);
		if (info)
		{
			GJArray<long> groups;
			groups.SetSize(NumBeams);
			groups.FillWith(groups.GetSize(), BeamGroup);
			AtomCore* core = AtomCore::Create();
			collection->InitNewAtom(core, groups);
			core->Particle = PCreator->CreateParticle(core);
			AtomData* data;
			core->GetModifierData(this, data);
			data->Start = info->Start;
			data->End = info->End;
			data->StartNormal = info->StartNormal;
			data->EndNormal = info->EndNormal;
			data->Width = info->Width;
			data->Speed = info->Speed;
			data->Alpha = info->Alpha;
			delete info;

			long index = 0;
			for (GJDoubleLinkList<AtomCollection>::Iterator arc(core->SubCollections); !arc.IsFinished(); arc++)
			{
				CreateArc(arc.GetRef(), index++, data);
			}
		}
	}
	GJDoubleLinkList<AtomCore>::Iterator it(collection->Atoms);
	while (!it.IsFinished())
	{
		GJDoubleLinkList<AtomCore>::Iterator next(it);
		next++;
		AtomCore* atom = it.GetRef();
		AtomData* data;
		atom->GetModifierData(this, data);
		if (atom->GetAtomAge() > data->Width + 0.2f)
		{
			collection->DeleteFromAtomList(atom);
		}
		else
		{
			for (GJDoubleLinkList<AtomCollection>::Iterator arc(atom->SubCollections); !arc.IsFinished(); arc++)
			{
				UpdateArc(arc.GetRef(), data);
			}
		}
		it = next;
	}
	return true;
}

void UR_Plasma::CreateArc(AtomCollection* collection, long index, AtomData* data) const
{
	ParticleBaseChainCreator* creator = ChainCreator->IsParticleBaseChainCreator();
	if (creator)
	{
		SubCollectionData* arcData;
		collection->GetModifierData(this, arcData);
		arcData->Index = index;
		arcData->NumBeams = NumBeams;
		collection->ParticleChain = creator->CreateChain(JointsPerArc);
		collection->ParticleChain->ScrollSpeed = data->Speed * SpeedV;
		if (collection->ParticleChain)
		{
			GPlayer*      player = collection->Manager->GetPlayer();
			unsigned long colour =
				player && player != GGame::g_game->GetNeutralPlayer() ? player->GetPlayerColour() : LH3D_COLOR_WHITE;
			colour &= LH3D_COLOR_RGB_MASK;
			for (long i = 0; i < JointsPerArc; i++)
			{
				AtomCore* joint = AtomCore::Create();
				collection->InitNewAtom(joint, -1);
				joint->Particle = creator->CreateChainParticle(joint, collection->ParticleChain, i);
				joint->Colour = colour | RGBA_MAKE(0, 0, 0, joint->GetAlpha());
			}
		}
	}
}

void UR_Plasma::UpdateArc(AtomCollection* collection, AtomData* data) const
{
	float age = boundf(0.0f, collection->GetAge() / data->Width, 1.0f);
	float offset = age * 2.0f - 1.0f;
	collection->Alpha = (uint8_t)(MaxAlpha * data->Alpha * (1.0f - offset * offset) / LH3D_COLOR_CHANNEL_MAX);

	SimpleSpline<LHPoint> path;
	float                 distance = sqrt((data->Start - data->End).GetSquareNorm());
	LHPoint               startTangent, endTangent, random;
	startTangent = data->StartNormal;
	endTangent = data->EndNormal;
	PSysManager::PSysRandR3(&random);
	startTangent += random * RandomTangents;
	PSysManager::PSysRandR3(&random);
	endTangent += random * RandomTangents;
	startTangent *= distance * ScaleTangents;
	endTangent *= distance * ScaleTangents;
	path.InitParams(data->Start, data->End, startTangent, endTangent);

	SubCollectionData* arc;
	collection->GetModifierData(this, arc);
	KPSplineInterpolator<LHPoint>& spline = arc->Spline;
	spline.SetSize(NumSplinePoints);
	float step = 1.0f / (NumSplinePoints - 1.0f);
	for (long i = 0; i < NumSplinePoints; i++)
	{
		float   t = i * step;
		LHPoint pos = path.EvalAtT(t);
		if (i != 0 && i != NumSplinePoints - 1 && UseNoise)
		{
			float centre = t * 2.0f - 1.0f;
			float scale = 1.0f - centre * centre;
			float time = collection->GetAge() * data->Speed * WiggleSpeed;
			pos.x += Noise::VSNoise1To1(t * WiggleFreq + arc->Index + time) * RandomFrac * scale;
			pos.z += Noise::VSNoise1To1(t * WiggleFreq + time * 0.7f + arc->Index) * RandomFrac * scale;
			pos.y += (Noise::VSNoise1To1(t * WiggleFreq + time * 1.3f + arc->Index) + 1.0f) * RandomFrac * scale * 0.5f;
		}
		spline.SetSP(i, t, pos);
	}
	spline.Comp();
	step = 1.0f / (collection->Atoms.GetCount() - 1.0f);
	long index = 0;
	for (GJDoubleLinkList<AtomCore>::Iterator atom(collection->Atoms); !atom.IsFinished(); atom++)
	{
		float   fraction = index++ * step;
		LHPoint point;
		spline.EvalAtT(fraction, &point);
		atom->SetLocalPos(point);
		float middle = fraction * 2.0f - 1.0f;
		atom->SetScale(GJUtils::Linterp(ForkScaleMin, ForkScaleMax, 1.0f - middle * middle));
	}
}
