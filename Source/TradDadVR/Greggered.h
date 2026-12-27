#pragma once

#include "ClimbCrack.h"

struct FProcMeshVertex;
namespace Crag { struct FColumn; struct FJoint; struct FSurface; }

namespace Greggered
{
inline constexpr float HighPoint = 1700.f;
TConstArrayView<FClimbCrack> Survey();
float Rim(float Y);
void Beds(TArray<float>& Joints);
Crag::FJoint Joint(const Crag::FColumn& C, TConstArrayView<float> Joints, int32 Layer);
void SetPoint(const Crag::FSurface& Mesh, FProcMeshVertex& Vertex, const Crag::FColumn& C,
	float Z, float Projection, float Recess);
}
