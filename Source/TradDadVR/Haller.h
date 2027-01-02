#pragma once

#include "ClimbCrack.h"

namespace Crag { struct FSurface; struct FJoint; struct FColumn; }
struct FCragWalk;
struct FProcMeshVertex;

// The toe of Odin Line is the local origin. World Z and the offsets along
// the cliff are centimetres. The exterior shoulders are scenery.
namespace Haller
{
inline constexpr float WestEnd = -7800.f;
inline constexpr float EastEnd = 5650.f;
inline constexpr float HighPoint = 5500.f;
inline constexpr float Terrace = 1200.f;
inline constexpr float CanapeBelay = 2000.f;
inline constexpr float RoofHeel = 1494.f, RoofLip = 1506.f;
inline constexpr float TorBelay = 2200.f;
// Online crosses a convex arris and then an inside fold, in cm.
inline constexpr float OnlineEdge = 750.f, OnlineFold = 1250.f;
inline constexpr int32 Minaret = 0, Ratt = 1, Trampoline = 2, Tor = 4, Offline = 5, Mallorol = 6, Canape = 7;

TConstArrayView<FClimbCrack> Survey();
const FClimbCrack& RoofSlot();
float Foot(float Y);
float Rim(float Y);
FLinearColor Granite(float Y, float Z);
Crag::FJoint Joint(const Crag::FColumn& C, TConstArrayView<float> Joints, int32 Layer);
void SetPoint(const Crag::FSurface& Mesh, FProcMeshVertex& Vertex, const Crag::FColumn& C,
	float Z, float Projection, float Recess);
void BuildTerrace(Crag::FSurface& Terrain, FCragWalk& Walk);
}
