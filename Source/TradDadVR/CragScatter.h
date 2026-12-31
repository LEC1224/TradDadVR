#pragma once

#include "Algo/BinarySearch.h"
#include "ClimbingCrag.h"
#include "CragSurface.h"

namespace Crag
{
struct FBedHit
{
	double X = UE_DOUBLE_BIG_NUMBER;
	FLinearColor Color;
};

bool ProjectBed(const FSurface& Mesh, const FClimbBand& Band, FVector2D Q, FBedHit& Hit);
void Scatter(FSurface& Mesh, FClimbBand& Band, EClimbLevel Level, TSet<FIntPoint>* Placed = nullptr);

template<typename F>
void VisitParts(const TArray<FClimbBand>& Bands, const FBox& Box, F Visit)
{
	for (const auto& Band : Bands)
	{
		if (!Band.Bounds.Intersect(Box)) continue;
		for (const auto& Part : Band.Parts)
			if (Part.Bounds.Intersect(Box)) Visit(Band.Surface(), Part);
	}
}

template<typename F>
void PartTriangles(const FProcMeshSection& Surface, const FStonePart& Part, F Visit)
{
	const auto& V = Surface.ProcVertexBuffer;
	const auto& T = Surface.ProcIndexBuffer;
	for (int32 I = Part.First; I < Part.End; I += 3)
		Visit(V[T[I]], V[T[I+1]], V[T[I+2]]);
}

template<typename F>
void VisitChips(const TArray<FClimbBand>& Bands, const FBox& Box, F Visit)
{
	for (const auto& Band : Bands)
	{
		if (!Band.Bounds.Intersect(Box)) continue;
		// Sorted by bottom height. Even the longest tilted chip is < 40 cm high.
		auto Bottom = [](const FClimbChip& C) { return C.Bounds.Min.Z; };
		const int32 First = Algo::LowerBoundBy(Band.Chips, Box.Min.Z - 40., Bottom);
		for (int32 I = First; I < Band.Chips.Num(); ++I)
		{
			const auto& Chip = Band.Chips[I];
			if (Chip.Bounds.Min.Z > Box.Max.Z) break;
			if (Chip.Bounds.Intersect(Box)) Visit(Band.Surface().ProcVertexBuffer, Chip);
		}
	}
}

template<typename F>
void ChipTriangles(const TArray<FProcMeshVertex>& V, const FClimbChip& Chip, F Visit)
{
	constexpr int32 W = FClimbChip::Width;
	for (int32 Row = 0; Row < FClimbChip::Rows; ++Row)
	for (int32 I = 0; I + 1 < W; ++I)
	{
		const int32 A = Chip.Start + Row * W + I;
		Visit(V[A], V[A + 1], V[A + W + 1]);
		Visit(V[A], V[A + W + 1], V[A + W]);
	}
}
}
