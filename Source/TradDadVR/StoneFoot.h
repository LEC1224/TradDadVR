#pragma once

#include "CoreMinimal.h"

struct FClimbBand;
struct FProcMeshVertex;
struct FStonePart;

namespace StoneFoot
{
constexpr int32 Lanes = 18;
constexpr double Spacing = 3.;
constexpr double FirstToe = 9.;
constexpr double Minimum = 3.5;

struct FSample
{
	double X = 0., Z = 0., Depth = 0., Rise = 0.;
	const FStonePart* Part = nullptr;
};

using FToes = FSample[2][Lanes];
using FBed = TFunctionRef<void(const TArray<FProcMeshVertex>&, int32, int32, int32)>;

// Clip the existing wall treads and measure exposed blocks in the same lanes.
void AddParts(const TArray<FClimbBand>& Bands, const FVector& Feet, const FBox& Reach, FToes& Toe,
	TFunctionRef<void(const FBox&, FBed)> VisitBeds);
}
