#pragma once

#include "Algo/BinarySearch.h"
#include "ClimbingCrag.h"
#include "CragSurface.h"

namespace Crag
{
void Scatter(FSurface& Mesh, FClimbBand& Band, EClimbLevel Level);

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
