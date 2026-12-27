#ifndef BW1_DECOMP_P_SYS_GEOM_INCLUDED_H
#define BW1_DECOMP_P_SYS_GEOM_INCLUDED_H

#include <assert.h> /* For static_assert */

#include "FuncT.h" /* For struct FuncT */

// Forward Declares

template <class T> class GJVector;
class GJMesh;
class GJPrimitive;
struct LH3DColor;
struct LHMatrix;
struct LHPlane;
struct UVCoord;

// BW1W120 006858f0 BW1M119 0140cae0
void CreateSurfaceRevolution(GJMesh* mesh, long num_u, long num_v, const FuncT& profile, bool fade_alphas,
                             float fade_in, float fade_out, bool change_spec_color, const LH3DColor& spec_color);
// BW1W120 00685f00 BW1M119 inlined
void ScaleUVs(GJVector<UVCoord>* uvs, float scale_u, float scale_v);
// BW1W120 00686980 BW1M119 0140bb70
void SplitTrianglesByLandscapeTriangles(const LHMatrix& matrix, GJMesh* mesh);
// BW1W120 00686d90 BW1M119 0140c100
void SplitByPlane(GJPrimitive* primitive, LHPlane& plane);

#ifndef VERSION_BW1W100
class TestHourglass : public FuncT
{
public:
	// BW1W120 006857e0 BW1M119 null
	virtual void Eval(float value, float* x, float* y) const;
};

class TestCosine : public FuncT
{
public:
	// BW1W120 00685880 BW1M119 null
	virtual void Eval(float value, float* x, float* y) const;
};

class TestSphere : public FuncT
{
public:
	// BW1W120 006858b0 BW1M119 null
	virtual void Eval(float value, float* x, float* y) const;
};
#endif

class TestDisk : public FuncT
{
public:
	// Override methods

	// BW1W120 00685860 BW1M119 0140d050
	virtual void Eval(float value, float* x, float* y) const;
};

class TestFunnel : public FuncT
{
public:
	// Override methods

	// BW1W120 006868e0 BW1M119 0140d1c0
	virtual void Eval(float value, float* x, float* y) const;
};

class TestFunnelParab : public FuncT
{
public:
	// Override methods

	// BW1W120 00686910 BW1M119 0140d090
	virtual void Eval(float value, float* x, float* y) const;
};

class TestFunnelSpout : public FuncT
{
public:
	// Override methods

	// BW1W120 00686940 BW1M119 0140d0f0
	virtual void Eval(float value, float* x, float* y) const;
};

#endif /* BW1_DECOMP_P_SYS_GEOM_INCLUDED_H */
