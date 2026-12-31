#pragma once

#include "ClimbCrack.h"

namespace Crag { struct FSurface; struct FJoint; struct FColumn; }
struct FCragWalk;
struct FProcMeshVertex;
class UProceduralMeshComponent;
class UMaterialInterface;

namespace IndianCreek
{
inline constexpr int32 Lightning = 0, Wire = 1, Change = 2, SpurSeam = 3, Sundial = 4, Freight = 5, Cradle = 6, Star = 7;
inline constexpr float Belays[] = {2200.f, 2400.f};
inline constexpr float HighPoint = 5400.f, Wing = 3050.f;

TConstArrayView<FClimbCrack> Survey();
float Rim(float Y);
FLinearColor Sandstone(float Y, float Z);
void Beds(TArray<float>& Joints, float Start, float End);
Crag::FJoint Joint(const Crag::FColumn& C, TConstArrayView<float> Joints, int32 Layer);
void SetPoint(const Crag::FSurface& Mesh, FProcMeshVertex& Vertex, const Crag::FColumn& C,
	float Z, float Projection, float Recess);
void Canyon(UProceduralMeshComponent* Valley, UProceduralMeshComponent* Plants,
	UMaterialInterface* Material, FCragWalk& Walk, TConstArrayView<FProcMeshVertex> Back);
}
