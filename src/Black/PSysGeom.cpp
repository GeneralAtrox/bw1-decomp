#include "PSysGeom.h"
#include <math.h>
#include <string>
#include <Lionhead/LH3DLib/development/LH3DBoundingBox.h>
#include <Lionhead/LH3DLib/development/LH3DIsland.h>
#include <Lionhead/LH3DLib/development/LH3DMaterial.h>
#include <Lionhead/LH3DLib/development/LH3DMath.h>
#include <Lionhead/LH3DLib/development/LHMatrix.h>
#include <Lionhead/LH3DLib/development/LHPlane.h>
#include "GJMesh.h"
#include "GJUtils.h"
#include "ParticleConstants.h"
#include "GameTimeConstants.h"
#include "HalfLifeConstants.h"
#include "PSysAtomCore.h"
#include "PSysRules.h"
#include <minmax.h>

#ifndef VERSION_BW1W100
void TestHourglass::Eval(float value, float* x, float* y) const
{
	float t = (value - 0.5f) * 2.0f;
	float angle = t * HALF_PI_F;
	*x = cosf(angle);
	*y = sinf(angle);
	float offset = -2.0f * t;
	*x += exp(-2.0) - exp(-offset * offset);
	*x *= 10.0f;
	*y *= 10.0f;
}
#endif

void TestDisk::Eval(float value, float* x, float* y) const
{
	*x = value;
	*y = 0.0f;
}

#ifndef VERSION_BW1W100
void TestCosine::Eval(float value, float* x, float* y) const
{
	// BW1W120 00936508 BW1M119 null
	static const float height = 0.5f;
	*x = value;
	*y = -cosf(value * HALF_PI_F) * height;
}

void TestSphere::Eval(float value, float* x, float* y) const
{
	float angle = (value - 0.5f) * PI_F;
	*x = cosf(angle) * 5.0f;
	*y = sinf(angle) * 5.0f;
}
#endif

void CreateSurfaceRevolution(GJMesh* mesh, long num_u, long num_v, const FuncT& profile, bool fade_alphas,
                             float fade_in, float fade_out, bool change_spec_color, const LH3DColor& spec_color)
{
	float stepV = 1.0f / (num_v - 1.0f);
	float stepU = 1.0f / (num_u - 1.0f);
	mesh->SubMeshes.SetSize(1);
	mesh->SubMeshes[0].Primitives.SetSize(1);
	GJPrimitive& primitive = mesh->SubMeshes[0].Primitives[0];
	long         count = num_u * num_v;
	primitive.Positions.SetSize(count);
	primitive.UVs.SetSize(count);
	primitive.Colours.SetSize(count);
	primitive.Speculars.SetSize(count);

	long index = 0;
	for (long row = 0; row < num_v; row++)
	{
		float   v = row * stepV;
		LHPoint point;
		point.z = 0.0f;
		profile.Eval(v, &point.x, &point.y);
		LH3DColor colour;
		LH3DColor specular(0);
		if (fade_alphas)
		{
			float brightness = 1.0f;
			float alpha = 1.0f;
			if (v < fade_in)
			{
				brightness = v < 0.0f ? 0.0f : v / fade_in;
			}
			else if (v > 1.0f - fade_out)
			{
				float start = 1.0f - fade_out;
				alpha = v > 1.0f ? 0.0f : 1.0f - (v - start) / (1.0f - start);
			}
			uint8_t intensity = brightness * LH3D_COLOR_CHANNEL_MAX;
			colour = LH3DColor(intensity, intensity, intensity, alpha * LH3D_COLOR_OPAQUE);
			uint8_t scale = (1.0f - brightness) * LH3D_COLOR_CHANNEL_MAX;
			if (change_spec_color)
			{
				LH3DColor base = spec_color;
				specular = LH3DColor(LH3D_SCALE_COLOR(base.GetColor(), scale));
			}
		}
		else
		{
			colour =
				LH3DColor(LH3D_COLOR_CHANNEL_MAX, LH3D_COLOR_CHANNEL_MAX, LH3D_COLOR_CHANNEL_MAX, LH3D_COLOR_OPAQUE);
		}
		for (long column = 0; column < num_u; column++)
		{
			float    u = column * stepU;
			LHMatrix rotation;
			rotation.SetRotationY(u * TWO_PI);
			LHPoint position;
			rotation.TransformPoint(position, point);
			primitive.Positions[index] = position;
			primitive.UVs[index] = UVCoord(u, v);
			primitive.Colours[index] = colour;
			primitive.Speculars[index] = specular;
			index++;
		}
	}

	primitive.Triangles.SetSize(2 * (num_u - 1) * (num_v - 1));
	long triangle = 0;
	for (long j = 0; j < num_v - 1; j++)
	{
		for (long i = 0; i < num_u - 1; i++)
		{
			long top = j * num_u + i;
			long bottom = top + num_u;
			primitive.Triangles[triangle++] = SLONGTriangle(bottom, top, bottom + 1);
			primitive.Triangles[triangle++] = SLONGTriangle(bottom + 1, top, top + 1);
		}
	}
}

void ScaleUVs(GJVector<UVCoord>* uvs, float scale_u, float scale_v)
{
	for (long i = 0; i < uvs->Size; i++)
	{
		uvs->Data[i].U = scale_u * uvs->Data[i].U;
		uvs->Data[i].V = scale_v * uvs->Data[i].V;
	}
}

void ZR_SurfRevol::OffsetUVs(const GJVector<UVCoord>& base_uvs, long num_u, long num_v, GJVector<UVCoord>* uvs,
                             float phase) const
{
	long row;
	long column;
	long index = 0;
	for (row = 0; row < num_v; row++)
	{
		float remaining = 1.0f - (float)row / ((float)num_v - 1.0f);
		float shift = remaining * remaining;
		for (column = 0; column < num_u; column++)
		{
			uvs->Data[index].U = shift * MaxUVChange * phase + base_uvs.Data[index].U;
			index++;
		}
	}
}

void ZR_SurfRevol::OffsetVertices(const GJVector<LHPoint>& base_positions, long num_u, long num_v,
                                  GJVector<LHPoint>* positions, float phase) const
{
	long index = 0;
	for (long row = 0; row < num_v; row++)
	{
		float    fraction = row / (num_v - 1.0f);
		LHMatrix rotation;
		rotation.SetIdentity();
		rotation.PostRotateY(fraction * MaxVertexChange * phase);
		for (long column = 0; column < num_u; column++)
		{
			(*positions)[index] = base_positions[index];
			rotation.TransformVector((*positions)[index]);
			index++;
		}
	}
}

ZR_SurfRevol::CollectionData::CollectionData(const AtomCollectionModifier* modifier)
	: BaseCollectionModifierData(modifier)
{
	FirstUpdate = true;
	Material = NULL;
	Particle = NULL;
	NumU = NumV = 0;
	Phase = 0.0f;
}

ZR_SurfRevol::CollectionData::~CollectionData()
{
	if (Material != NULL)
	{
		Material->Release();
	}
}

ZR_SurfRevol::~ZR_SurfRevol() {}

void TestFunnel::Eval(float value, float* x, float* y) const
{
	// BW1W120 00936654 BW1M119 0164eca4
	static const float height = 3.0f;
	*x = value;
	*y = sqrtf(value) - 1.0f;
	*y *= height;
}

void TestFunnelParab::Eval(float value, float* x, float* y) const
{
	// BW1W120 00936658 BW1M119 0164eca4
	static const float height = 3.0f;
	*x = value;
	*y = value * value - 1.0f;
	*y *= height;
}

void TestFunnelSpout::Eval(float value, float* x, float* y) const
{
	// BW1W120 0093665c BW1M119 0164eca4
	static const float height = 3.0f;
	// BW1W120 00936660 BW1M119 0164ec6c
	static const float verticalScale = 2.0f;
	// BW1W120 00936664 BW1M119 0164eca8
	static const float radius = 1.5f;
	*x = radius * value;
	*y = sqrtf(verticalScale * value) - 1.0f;
	*y *= height;
}

void SplitTrianglesByLandscapeTriangles(const LHMatrix& matrix, GJMesh* mesh)
{
	mesh->TransformAllPoints(matrix);
	if (mesh->SubMeshes.GetSize() > 0)
	{
		LH3DBoundingBox box;
		mesh->GetBoundingBox(&box);
		GJSubMesh& subMesh = mesh->SubMeshes[0];
		if (subMesh.Primitives.GetSize() > 0)
		{
			GJPrimitive& primitive = subMesh.Primitives[0];
			long         minX = (long)((box.centre.x - box.size.x) / LAND_CELL_SIZE) - 1;
			long         maxX = (long)((box.centre.x + box.size.x) / LAND_CELL_SIZE) + 1;
			long         minZ = (long)((box.centre.z - box.size.z) / LAND_CELL_SIZE) - 1;
			long         maxZ = (long)((box.centre.z + box.size.z) / LAND_CELL_SIZE) + 1;
			long         x;
			for (x = minX; x <= maxX; x++)
			{
				LHPoint point(x * LAND_CELL_SIZE, 0.0f, 0.0f);
				LHPoint normal(1.0f, 0.0f, 0.0f);
				LHPlane plane(normal, 0.0f);
				plane.Distance = -normal.DotProduct(LHPoint(&point));
				SplitByPlane(&primitive, plane);
			}
			for (long z = minZ; z <= maxZ; z++)
			{
				LHPoint point(0.0f, 0.0f, z * LAND_CELL_SIZE);
				LHPoint normal(0.0f, 0.0f, 1.0f);
				LHPlane plane(normal, 0.0f);
				plane.Distance = -normal.DotProduct(LHPoint(&point));
				SplitByPlane(&primitive, plane);
			}
			long    depth = maxZ - minZ;
			float   diagonal = 1.0f / sqrtf(2.0f);
			LHPoint normal(diagonal, 0.0f, diagonal);
			for (x = minX - depth; x <= maxX; x++)
			{
				LHPoint point(x * LAND_CELL_SIZE, 0.0f, maxZ * LAND_CELL_SIZE);
				LHPlane plane(normal, 0.0f);
				plane.Distance = -normal.DotProduct(LHPoint(&point));
				SplitByPlane(&primitive, plane);
			}
			normal = LHPoint(diagonal, 0.0f, -diagonal);
			for (x = minX; x <= maxX + depth; x++)
			{
				LHPoint point(x * LAND_CELL_SIZE, 0.0f, maxZ * LAND_CELL_SIZE);
				LHPlane plane(normal, 0.0f);
				plane.Distance = -normal.DotProduct(LHPoint(&point));
				SplitByPlane(&primitive, plane);
			}
			float altitude = LH3DIsland::GetAltitude(matrix.GetPos());
			for (long i = 0; i < primitive.Positions.GetSize(); i++)
			{
				primitive.Positions[i].y += LH3DIsland::GetAltitude(primitive.Positions[i]) - altitude;
			}
		}
	}
	LHMatrix inverse;
	inverse.SetInverse(matrix);
	mesh->TransformAllPoints(inverse);
}

void SplitByPlane(GJPrimitive* primitive, LHPlane& plane)
{
	bool hasNormals = primitive->Normals.GetSize() == primitive->Positions.GetSize();
	bool hasColours = primitive->Colours.GetSize() == primitive->Positions.GetSize();
	bool hasSpeculars = primitive->Speculars.GetSize() == primitive->Positions.GetSize();
	// BW1W120 00d4e730 BW1M119 01b424ac
	static GJVector<float> distances;
	distances.SetSize(primitive->Positions.GetSize());
	for (long vertex = 0; vertex < primitive->Positions.GetSize(); vertex++)
	{
		distances[vertex] = primitive->Positions[vertex].DotProduct(plane.Normal) + plane.Distance;
	}

	long count = primitive->Triangles.GetSize();
	for (long i = 0; i < count; i++)
	{
		SLONGTriangle& triangle = primitive->Triangles[i];
		long           vertices[] = {triangle.A, triangle.B, triangle.C};
		if ((distances[triangle.A] > 0.0f) == (distances[triangle.B] > 0.0f) &&
		    (distances[triangle.B] > 0.0f) == (distances[triangle.C] > 0.0f))
		{
			continue;
		}

		long sides[3];
		long j;
		for (j = 0; j < 3; j++)
		{
			sides[j] = distances[vertices[j]] > 0.0f ? 1 : -1;
		}
		long side = 1;
		for (j = 0; j < 3; j++)
		{
			side *= sides[j];
		}
		long single = 0;
		for (j = 0; j < 3; j++)
		{
			if (sides[j] == side)
			{
				single = j;
				break;
			}
		}

		LHPoint   positions[2];
		UVCoord   uvs[2];
		LHPoint   normals[2];
		LH3DColor colours[2];
		LH3DColor speculars[2];
		for (j = 0; j < 2; j++)
		{
			long  from = vertices[single];
			long  to = vertices[(single + j + 1) % 3];
			float t = -distances[from] / (distances[to] - distances[from]);
			GJUtils::Linterp(primitive->Positions[from], primitive->Positions[to], t, &positions[j]);
			GJUtils::Linterp(primitive->UVs[from], primitive->UVs[to], t, &uvs[j]);
			if (hasNormals)
			{
				GJUtils::Linterp(primitive->Normals[from], primitive->Normals[to], t, &normals[j]);
			}
			if (hasColours)
			{
				uint8_t       amount = t * LH3D_COLOR_CHANNEL_MAX;
				unsigned long fromColour = primitive->Colours[from].GetColor();
				unsigned long toColour = primitive->Colours[to].GetColor();
				colours[j] = LH3DColor(LH3D_BLEND_COLOR_AND_ALPHA(fromColour, toColour, amount));
			}
			if (hasSpeculars)
			{
				uint8_t       amount = t * LH3D_COLOR_CHANNEL_MAX;
				unsigned long fromColour = primitive->Speculars[from].GetColor();
				unsigned long toColour = primitive->Speculars[to].GetColor();
				speculars[j] = LH3DColor(LH3D_BLEND_COLOR_AND_ALPHA(fromColour, toColour, amount));
			}
		}

		long first = primitive->Positions.GetSize();
		triangle = SLONGTriangle(vertices[single], first, first + 1);
		long next = vertices[(single + 1) % 3];
		primitive->Triangles.PushBack(SLONGTriangle(next, vertices[(single + 2) % 3], first + 1));
		primitive->Triangles.PushBack(SLONGTriangle(next, first + 1, first));
		primitive->Positions.PushBack(positions[0]);
		primitive->Positions.PushBack(positions[1]);
		primitive->UVs.PushBack(uvs[0]);
		primitive->UVs.PushBack(uvs[1]);
		if (hasNormals)
		{
			primitive->Normals.PushBack(normals[0]);
			primitive->Normals.PushBack(normals[1]);
		}
		if (hasColours)
		{
			primitive->Colours.PushBack(colours[0]);
			primitive->Colours.PushBack(colours[1]);
		}
		if (hasSpeculars)
		{
			primitive->Speculars.PushBack(speculars[0]);
			primitive->Speculars.PushBack(speculars[1]);
		}
	}
}

bool UR_RingSpin::ModifyAtomCollection(AtomCollection* collection) const
{
	CollectionData* data;
	collection->GetModifierData(this, data);
	long count = collection->Atoms.GetCount();
	if (data->FirstUpdate)
	{
		data->FirstUpdate = false;
		float step = 1.0f / count;
		long  index = 0;
		for (GJDoubleLinkList<AtomCore>::Iterator it(collection->Atoms); !it.IsFinished(); it++)
		{
			LHMatrix rotation;
			rotation.SetIdentity();
			rotation.PostRotateY(index * step * PI_F);
			it->SetRotationMatrix(rotation);
			index++;
		}
	}
	float step = 1.0f / (count - 1.0f);
	float period = NRevols * AngularVelocity;
	float phase = fmodf(collection->GetAge(), period) / period;
	float fraction = CLAMPED(PercentToUse * 0.01f, 0.0f, 1.0f);
	long  index = 0;
	for (GJDoubleLinkList<AtomCore>::Iterator it(collection->Atoms); !it.IsFinished(); it++)
	{
		LHMatrix rotation;
		rotation.SetIdentity();
		float midpoint = (index * fraction * step + 1.0f) * 0.5f;
		float progress;
		if (phase < 0.5f)
		{
			progress = 0.5f * powf(2.0f * phase, logf(1.0f - midpoint) * OneOverLogHalf);
		}
		else
		{
			progress = 1.0f - 0.5f * powf(2.0f - 2.0f * phase, logf(1.0f - midpoint) * OneOverLogHalf);
		}
		rotation.PostRotateY(NRevols * progress * TWO_PI);
		it->SetRotationMatrix(rotation);
		index++;
	}
	return true;
}

UR_RingSpin::CollectionData::CollectionData(const AtomCollectionModifier* modifier)
	: BaseCollectionModifierData(modifier)
{
	FirstUpdate = true;
}
