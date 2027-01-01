#pragma once

#include "CragWall.h"

// Two fracture sets in the west coast cliffs. The first leaves a steep
// return and a much longer planed side. The second cuts off its top or
// toe. Coordinates follow a seam through the wall, before any traversal.
namespace Bohus
{
struct FSlab
{
	float Toe, Head, Near, Far, Lean, Dip, Throw;
};

inline void Outcrops(TConstArrayView<FSlab> Beds, float Across, float Rise, float Weather,
	float& Relief, float& Light)
{
	float Proud = 0.f, Recess = 0.f;
	for (const FSlab& Bed : Beds)
	{
		const float Side = FMath::Sign(Bed.Far);
		const float Run = Across * Side;
		const float H = Rise - Bed.Dip * Run + Weather * 2.4f;
		if (H < Bed.Toe - 25.f || H > Bed.Head + 25.f) continue;
		const float U = Run - (H - .5f * (Bed.Toe + Bed.Head)) * Bed.Lean + Weather * 1.8f;
		const float W = FMath::Abs(Bed.Far);
		const float End = FMath::Min((H - Bed.Toe) * .53f, (Bed.Head - H) * 1.31f);
		const float Flank = FMath::Min(.69f * (U - Bed.Near), (W - U) * .91f);
		// Taking the outer envelope avoids adding several metres of
		// stone when two slabs overlap. A step at the rear can be seen
		// only where the nearer slab has fractured away.
		const float Lip = FMath::Min(End, Flank);
		const float Plane = FMath::Abs(Bed.Throw) - .081f * (U - Bed.Near) + .025f * (H - Bed.Toe);
		const float Offset = FMath::Max(0.f, FMath::Min(Plane, Lip));
		if (Bed.Throw > 0) Proud = FMath::Max(Proud, Offset);
		else Recess = FMath::Max(Recess, Offset);
		const float Root = FMath::Max(0.f, 1.f - FMath::Abs(Lip + 2.f) / 9.f);
		Light *= 1.f - .34f * Root * FMath::SmoothStep(6.f, 28.f, Run);
	}
	Relief += Recess - Proud;
	Light *= 1.f - .32f * FMath::SmoothStep(0.f, 64.f, Recess);
}

// One joint ends against a flank. The crack fans open away from
// the upright split before tapering back into solid granite.
struct FBreak
{
	float Height, Reach, Dip, Flare;
};

inline void CrossCut(Crag::FJoint& Joint, TConstArrayView<FBreak> Cuts,
	float Across, float Height, float Bed, float Below, float Above, float Scale)
{
	const float Run = FMath::Abs(Across);
	if (Run <= 7.f || Run > 242.f || Scale < .34f || Above * Scale < 9.f) return;
	for (const FBreak& Cut : Cuts)
	{
		if (Across * Cut.Reach < 0.f || Run > FMath::Abs(Cut.Reach)) continue;
		const float Delta = Cut.Height - Height;
		if (Delta < -.5f * Below * Scale || Delta >= .5f * Above * Scale) continue;
		const float Cover = FMath::SmoothStep(7.f, 18.f, Run) *
			FMath::SmoothStep(0.f, 31.f, FMath::Abs(Cut.Reach) - Run);
		const float Weather = Crag::Noise(.024f * Across, .003f * Cut.Height);
		// Stay in this bed even when the height of the buttress varies
		// across the slab. The foot of the split follows the lower bank.
		const float Shift = FMath::Clamp(Run * Cut.Dip + Weather * 2.3f, -.31f * Below, .31f * Above);
		Joint.Z = FMath::Lerp(Joint.Z, Bed + Shift * Scale, Cover);
		Joint.Shelf = FMath::Max(Joint.Shelf, Cover * (14.f + 3.f * Weather));
		Joint.Roof *= 1.f - Cover;
		Joint.Split = FMath::Max(Joint.Split, Cover);
		Joint.Widen = Cut.Flare * Cover * FMath::SmoothStep(16.f, 58.f, Run) * (.92f + .36f * Weather);
		return;
	}
}
}
