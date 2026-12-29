#pragma once

#include "ClimbCrack.h"

namespace Crag { struct FSurface; }
struct FClimbBand;
struct FCragWalk;
class UProceduralMeshComponent;
class UMaterialInterface;

namespace Josemity
{
// Centimetres from the hanging terrace. X runs into the cliff.
// A slight pitch keeps the route invertible in height for the guide.
inline constexpr float Heel = 810.f, Lip = 822.f, Run = 600.f, Rim = 900.f;
inline constexpr float Jug = 838.f;
inline constexpr double River = -20000.;
TConstArrayView<FClimbCrack> Survey();
const FClimbCrack& RoofSlot();
// Both books show the side elevation. A front view hides the traverse.
inline TArray<FVector2f> Profile(float X, float Y, float Scale)
{
	TArray<FVector2f> Line;
	for (const auto& P : Survey()[0].Path)
		Line.Add({X + Scale * P.Relief, Y - Scale * P.Z});
	return Line;
}

double Skyline(double Y);
double Front(double Y);
double Terrace(double Y);
void Carve(Crag::FSurface& Rock, FClimbBand& Band, FCragWalk& Walk);
void Canyon(UProceduralMeshComponent* Landscape, UProceduralMeshComponent* Foliage,
	UMaterialInterface* Terrain, UMaterialInterface* StoneMaterial, FCragWalk& Walk);
}
