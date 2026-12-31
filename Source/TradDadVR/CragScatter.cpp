#include "CragScatter.h"
#include "CragWall.h"
#include "ClimbRoutes.h"
#include "ElCapRoute.h"

namespace Crag
{
// Cast against the indexed sheet before upload. A silhouette or a
// recess behind the front face must not sprout a floating flake.
bool ProjectBed(const FSurface& Mesh, const FClimbBand& Band, FVector2D Q, FBedHit& Hit)
{
	const auto& V = Mesh.Section.ProcVertexBuffer;
	auto Test = [&](int32 I, int32 J, int32 K)
	{
		const auto& A = V[I].Position;
		const auto& B = V[J].Position;
		const auto& C = V[K].Position;
		const double U = (B.Y - Q.X) * (C.Z - Q.Y) - (C.Y - Q.X) * (B.Z - Q.Y);
		if (U < -1.e-6) return;
		const double W = (A.Y - Q.X) * (B.Z - Q.Y) - (B.Y - Q.X) * (A.Z - Q.Y);
		if (W < -1.e-6) return;
		const double T = (C.Y - Q.X) * (A.Z - Q.Y) - (A.Y - Q.X) * (C.Z - Q.Y);
		const double Area = U + T + W;
		if (T < -1.e-6 || Area < 1.e-6) return;
		const double X = (U * A.X + T * B.X + W * C.X) / Area;
		if (X >= Hit.X) return;
		Hit.X = X;
		Hit.Color = (V[I].Color.ReinterpretAsLinear() * float(U) + V[J].Color.ReinterpretAsLinear() * float(T)
			+ V[K].Color.ReinterpretAsLinear() * float(W)) / float(Area);
	};
	auto Covers = [Q](const FBox& B)
	{
		return Q.X >= B.Min.Y && Q.X <= B.Max.Y && Q.Y >= B.Min.Z && Q.Y <= B.Max.Z;
	};
	for (const auto& Group : Band.Face)
	{
		if (!Covers(Group.Bounds)) continue;
		for (const auto& Strip : Group.Strips)
		{
			if (!Covers(Strip.Bounds)) continue;
			for (int32 Bed = 0; Bed < Band.Rows / RowsPerBed; ++Bed)
			{
				if (!Covers(Strip.Beds[Bed])) continue;
				int32 A = Bed * RowsPerBed * Stride + Strip.Column;
				for (int32 Step = 0; Step < RowsPerBed; ++Step, A += Stride)
				{
					Test(A, A + 1, A + Stride + 1);
					Test(A, A + Stride + 1, A + Stride);
				}
			}
		}
	}
	return Hit.X < UE_DOUBLE_BIG_NUMBER;
}

namespace
{
bool ClearOfClimbs(EClimbLevel Level, double Y, double Z)
{
	if (Z < 65.) return false;
	const auto Cracks = FClimbCrack::All(Level);
	// Leave room for both hands, protection and route scoring, including
	// the continuation of a line through closed or bolted sections.
	for (int32 I = 0; I < Cracks.Num(); ++I)
	{
		const auto& Slot = Cracks[I];
		const double Gap = FMath::Abs(Slot.Point(Z).Y - Y);
		if (Gap < 29. && Slot.IsOpen(Z)) return false;
		if (IsElCap(Level))
		{
			if (I == ElCap::Main && Gap < 133.) return false;
		}
		else if (Gap < 124.)
		{
			for (const auto& Line : ClimbRoutes::For(CragOf(Level)))
				if (Line.Seam == I || Line.Partner == I) return false;
		}
	}
	if (IsElCap(Level))
	{
		for (const auto& Traverse : ElCap::Traverses(Level))
		{
			if (FMath::Abs(Z - Traverse.Z) < 124. && Y > FMath::Min(Traverse.FromY, Traverse.ToY) - 125.
				&& Y < FMath::Max(Traverse.FromY, Traverse.ToY) + 125.) return false;
		}
	}
	return true;
}

bool ChipAt(FSurface& Mesh, FClimbBand& Band, const FVector2D& Centre, const FBedHit& Bed,
	FRandomStream& Random, bool bSlope)
{
	const float Tilt = bSlope ? Random.FRandRange(-.56f, .56f) :
		Random.FRand() < .24f ? Random.FRandRange(1.09f, 1.53f) * (Random.FRand() < .5f ? -1.f : 1.f) :
		Random.FRandRange(-.58f, .58f);
	const FVector2D Along(FMath::Cos(Tilt), FMath::Sin(Tilt));
	const FVector2D Up(-Along.Y, Along.X);
	const double Half = bSlope ? Random.FRandRange(11.5f, 16.8f) : Random.FRandRange(8.1f, 13.6f);
	const double Depth = bSlope ? Random.FRandRange(4.1f, 5.2f) : Random.FRandRange(2.2f, 3.4f);
	const double Skew = Random.FRandRange(-2.6f, 2.6f);
	const double Camber = Random.FRandRange(-.46f, .56f);
	// The perimeter tucks into the original rock on all four sides. The
	// middle two columns carry the finger edge or a full palm contact.
	const double Across[] = {-1., -Random.FRandRange(.38f, .63f), Random.FRandRange(.38f, .63f), 1.};
	const double Rise[] = {-Random.FRandRange(7.5f, 10.5f), bSlope ? -3.4 : -1.6, bSlope ? 3.4 : 0., bSlope ? 6.8 : .36};
	const double Proud[] = {-1.3, bSlope ? Depth : Depth * .8, bSlope ? .56 : Depth, bSlope ? -1.5 : -.68};
	constexpr int32 W = FClimbChip::Width;
	FVector P[FClimbChip::Rows + 1][W];
	FColor Stone[FClimbChip::Rows + 1][W];
	for (int32 Row = 0; Row <= FClimbChip::Rows; ++Row)
	for (int32 J = 0; J < W; ++J)
	{
		const bool bEnd = J == 0 || J == W - 1;
		const double D = Across[J] * Half + Skew * Rise[Row] / 10.;
		const double Z = Rise[Row] + (bEnd ? -1.3 + (J ? Skew : -Skew) : J == 1 ? Camber : -Camber);
		const FVector2D UV = Centre + Along * D + Up * Z;
		FBedHit Sample;
		if (!ProjectBed(Mesh, Band, UV, Sample) || FMath::Abs(Sample.X - Bed.X) > (bEnd ? 22. : 14.)) return false;
		const double Bend = J == 1 ? Camber : -Camber;
		const double X = Sample.X - (bEnd ? -1.4 : Proud[Row] + (Row == 1 || Row == 2 ? Bend : 0.));
		P[Row][J] = FVector(X, UV.X, UV.Y);
		// Inherit the actual granite and its mineral mask at each corner.
		// Only the worn centre of a sloper is a little paler.
		FLinearColor Color = Sample.Color;
		if (bSlope && !bEnd && (Row == 1 || Row == 2)) Color *= FLinearColor(1.035f, 1.035f, 1.035f, 1.f);
		Stone[Row][J] = Color.QuantizeRound();
	}
	// Reject broken attachment sites across a deep old fracture. A
	// sloper needs a broad, rising pad and a crimp needs a real lip.
	const int32 Lip = bSlope ? 1 : 2;
	for (int32 J : {1, 2})
	{
		const double Bearing = P[Lip + 1][J].X - P[Lip][J].X;
		if (Bearing < (bSlope ? 1.5 : 2.1) || Bearing > 8.) return false;
		if (bSlope)
		{
			// Keep the bearing patch planar across the width of the palm.
			P[1][J].X = P[2][J].X - Depth;
		}
	}
	if (bSlope)
	{
		const FVector Normal = ((P[2][1] - P[1][1]) ^ (P[2][2] - P[2][1])).GetSafeNormal();
		if (Normal.Z < .29 || Normal.X > -.5 || FMath::Abs(Normal.Y) > .51) return false;
		const double Mid = .25 * (P[1][1].X + P[1][2].X + P[2][1].X + P[2][2].X);
		if (Mid > Bed.X - 1. || Mid < Bed.X - 5.5) return false;
	}
	// A patch over a discontinuity can itself fold into a blade. Try
	// another placement instead of displaying or indexing that shape.
	FVector Above[W];
	for (int32 Row = 0; Row < FClimbChip::Rows; ++Row)
	{
		FVector Left = FVector::ZeroVector;
		for (int32 J = 0; J < W - 1; ++J)
		{
			const FVector A = P[Row][J], Diagonal = P[Row+1][J+1] - A;
			const FVector Low = (Diagonal ^ (P[Row][J+1] - A)).GetSafeNormal();
			const FVector High = ((P[Row+1][J] - A) ^ Diagonal).GetSafeNormal();
			if ((Low | High) < -.82 || (High | Left) < -.82 || (Row && (Low | Above[J]) < -.82)) return false;
			Above[J] = High;
			Left = Low;
		}
	}
	FClimbChip& Chip = Band.Chips.AddDefaulted_GetRef();
	Chip.Start = Mesh.Section.ProcVertexBuffer.Num();
	Chip.FirstIndex = Mesh.Section.ProcIndexBuffer.Num();
	// All vertices of this flake recede to one point just inside the bed.
	// Store small relative offsets to preserve precision high on Captain Rock.
	// The actual positions and normals still drive hand and rope contact.
	const FVector Buried(Bed.X + 1.6, Centre.X, Centre.Y);
	for (int32 Row = 0; Row <= FClimbChip::Rows; ++Row)
	for (int32 J = 0; J < W; ++J)
	{
		auto& V = Mesh.Section.ProcVertexBuffer.AddDefaulted_GetRef();
		V.Position = P[Row][J];
		V.Normal = FVector::ZeroVector;
		V.Color = Stone[Row][J];
		const FVector Offset = Buried - V.Position;
		V.UV0 = FVector2D(Offset.X, Offset.Y);
		V.UV1 = FVector2D(Offset.Z, 1.);
		Chip.Bounds += V.Position;
		if (Row && J) Mesh.GridCell(Chip.Start + Row * W + J, W - 1, false);
	}
	Band.Bounds += Chip.Bounds;
	Mesh.Section.SectionLocalBox += Chip.Bounds;
	return true;
}
}

void Scatter(FSurface& Mesh, FClimbBand& Band, EClimbLevel Level, TSet<FIntPoint>* Placed)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(Climb_Scatter);
	// A rotated triangular lattice gives fewer dead spots than random
	// darts. Jitter in world space, independently of band or load order.
	const bool bSmall = CragOf(Level) == EClimbLevel::BirchSlab || Level == EClimbLevel::RavensEdge ||
		Level == EClimbLevel::Greggered;
	const double Step = bSmall ? 110. : 119., HeightStep = Step * .8660254;
	const FVector2D U(.9701425, .2425356), V(-U.Y, U.X);
	FBox2D Limits(ForceInit);
	const auto& Box = Band.Bounds;
	for (double Y : {Box.Min.Y, Box.Max.Y})
	for (double Z : {Box.Min.Z, Box.Max.Z})
	{
		const FVector2D P(Y, Z);
		Limits += FVector2D((P | U) / Step, (P | V) / HeightStep);
	}
	for (int32 J = FMath::FloorToInt(Limits.Min.Y); J <= FMath::CeilToInt(Limits.Max.Y); ++J)
	for (int32 I = FMath::FloorToInt(Limits.Min.X) - 1; I <= FMath::CeilToInt(Limits.Max.X); ++I)
	{
		FRandomStream Random(int32(uint32(I) * 73856093u ^ uint32(J) * 19349663u ^ uint32(CragOf(Level)) * 83492791u));
		const FVector2D Cell = U * (Step * (I + .5 * (J & 1))) + V * (HeightStep * J);
		if (Cell.X < Box.Min.Y - 36. || Cell.X > Box.Max.Y + 36. || Cell.Y < Box.Min.Z - 36. || Cell.Y > Box.Max.Z + 36.) continue;
		// Two bands can cover the same ray where the granite curls
		// over itself. Never scatter twice in one lattice cell.
		if (Placed && Placed->Contains(FIntPoint(I, J))) continue;
		const FVector2D Drift(18. * Noise(.0016f * Cell.X, .0017f * Cell.Y),
			18. * Noise(.0015f * Cell.Y + 7.f, .0019f * Cell.X));
		const bool bSlope = Random.FRand() < (bSmall ? .63f : .39f);
		// If a chip straddles a break, try a different orientation or
		// nudge it inside its cell. Only the band under the first ray
		// owns the cell, so reloading a neighbour never duplicates it.
		const int32 Trials = bSmall ? 10 : 5;
		for (int32 Trial = 0; Trial < Trials; ++Trial)
		{
			const double Jitter = Random.FRandRange(1.f, bSmall ? 12.f : 15.f);
			const double Angle = Random.FRandRange(0.f, UE_TWO_PI);
			const FVector2D P = Cell + Drift + Jitter * FVector2D(FMath::Cos(Angle), FMath::Sin(Angle));
			FBedHit Bed;
			if (!ProjectBed(Mesh, Band, P, Bed))
			{
				if (!Trial) break;
				continue;
			}
			if (!ClearOfClimbs(Level, P.X, P.Y)) continue;
			if (ChipAt(Mesh, Band, P, Bed, Random, Trial + 1 < Trials ? bSlope : !bSlope))
			{
				if (Placed) Placed->Add({I, J});
				break;
			}
		}
	}
	Band.Chips.Sort([](const FClimbChip& A, const FClimbChip& B) { return A.Bounds.Min.Z < B.Bounds.Min.Z; });
}
}
