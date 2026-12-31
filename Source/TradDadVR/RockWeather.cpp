#include "RockWeather.h"

namespace Crag
{
// A cell has two triangles ABD and ADC. Examine their shared diagonal
// and the bottom and left edges shared with the preceding cells. A knife
// edge has two long faces on almost the same side of the common edge.
// Aspect ratio alone would also reject the flat treads we want to keep.
struct FFoldScan
{
	const TArray<FProcMeshVertex>& V;
	int32 Rows;
	const FColumn* Columns;
	int32 BridgeRow;

	// The underside of the Great Roof has deliberate, deeply curled
	// flakes. Remove true blades there without opening the underclings.
	bool UnderRoof(int32 R) const
	{
		return BridgeRow != INDEX_NONE && FMath::Abs(R - BridgeRow) <= RowsPerBed;
	}

	bool Panel(int32 U, int32 R) const
	{
		const int32 Offset = Columns[U].Offset;
		if (Offset >= -MouthColumn && Offset < MouthColumn) return false;
		// The sealed panel above the Great Roof uses a zipper, not a grid.
		return R + 1 != BridgeRow || U < HalfColumns + Seams[0] || U >= HalfColumns + Seams[UE_ARRAY_COUNT(Seams) - 1];
	}

	bool Movable(int32 I) const
	{
		const int32 U = I % Stride;
		return I >= Stride && I < Rows * Stride && U > 0 && U < Stride - 1 &&
			FMath::Abs(Columns[U].Offset) > MouthColumn;
	}

	struct FCrease { int32 A, B, C, D; };

	template<typename F>
	void Cell(int32 A, F&& Visit) const
	{
		const int32 U = A % Stride, R = A / Stride;
		if (!Panel(U, R)) return;
		const int32 B = A + 1, C = A + Stride, D = C + 1;
		const auto& P = V[A].Position;
		const FVector AB = V[B].Position - P, AC = V[C].Position - P, AD = V[D].Position - P;
		const FVector Low = AD ^ AB, High = AC ^ AD;
		auto Check = [&](const FVector& M, const FVector& N, const FVector& Edge, int32 End, int32 S, int32 T)
		{
			const double Dot = M | N;
			if (Dot >= 0.) return;
			const double L = M.SizeSquared(), H = N.SizeSquared();
			// Start treating a fold at 36 degrees, before it becomes
			// a paper edge. Ignore less than 6 mm of overlap.
			if (Dot * Dot < (UnderRoof(R) ? .81 : .65) * L * H) return;
			const double Span2 = FMath::Min(L, H);
			const double Length2 = Edge.SizeSquared();
			if (Span2 < .36 * Length2) return;
			Visit(A, End, S, T);
		};
		Check(Low, High, AD, D, B, C);
		if (R && Panel(U, R - 1))
			Check(Low, AB ^ (V[A - Stride].Position - P), AB, B, A - Stride, D);
		if (U && Panel(U - 1, R))
			Check(High, (V[A - 1].Position - P) ^ AC, AC, C, A - 1, D);
	}

	template<typename F>
	void Scan(F Visit) const
	{
		for (int32 R = 0; R < Rows; ++R)
			for (int32 U = 0; U < Stride - 1; ++U) Cell(R * Stride + U, Visit);
	}
};

void SmoothFolds(TArray<FProcMeshVertex>& V, int32 Rows, const FColumn* Columns, int32 BridgeRow)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(Climb_SmoothFolds);
	FFoldScan Surface{V, Rows, Columns, BridgeRow};
	TArray<FFoldScan::FCrease> Creases;
	auto Collect = [&](int32 A, int32 B, int32 C, int32 D) { Creases.Add({A, B, C, D}); };
	Surface.Scan(Collect);
	if (Creases.IsEmpty()) return;
	TBitArray<> Marked(false, V.Num());
	TArray<int32> Dirty;
	// At a steep skyline several neighbouring folds can share a vertex.
	// Once the isolated folds are gone, damp the remaining corrections
	// so one bank does not keep undoing the correction to the other.
	for (int32 Pass = 0; Pass < 80 && !Creases.IsEmpty(); ++Pass)
	{
		for (const auto& Edge : Creases)
		{
			const auto& [A, B, C, D] = Edge;
			const FVector S = V[C].Position - V[A].Position;
			const FVector T = V[D].Position - V[A].Position;
			const FVector Axis = V[B].Position - V[A].Position;
			const FVector L = S ^ Axis, R = T ^ Axis;
			const double Dot = L | R;
			const bool bRoof = Surface.UnderRoof(A / Stride);
			if (Dot <= 0. || Dot * Dot < (bRoof ? .78 : .61) * L.SizeSquared() * R.SizeSquared()) continue;
			auto Move = [&](int32 I, const FVector& Offset)
			{
				if (!Surface.Movable(I)) return;
				V[I].Position += Offset;
				// Only the six incident triangles can have changed. Recheck
				// all their edges, including those opposite the moved vertex.
				for (int32 J : {I, I - 1, I - Stride, I - Stride - 1, I + 1, I + Stride})
				{
					if (J < Rows * Stride && J % Stride < Stride - 1 && !Marked[J])
					{
						Marked[J] = true;
						Dirty.Add(J);
					}
				}
			};
			if (Pass < 2)
			{
				// First wear the crest back toward its shoulders.
				const FVector Excess = (.24 * (S + T - Axis)).GetClampedToMaxSize(3.);
				Move(A, Excess);
				Move(B, Excess);
				continue;
			}
			// Residual creases can have a pinned end or a skew diagonal.
			// Project the opening angle constraint along its four gradients.
			const double Inv = 1. / Axis.SizeSquared();
			const double Len = Axis.Size();
			const double Sign = ((L ^ R) | Axis) >= 0. ? 1. : -1.;
			const FVector GC = L * (Sign * Len / L.SizeSquared());
			const FVector GD = R * (-Sign * Len / R.SizeSquared());
			const FVector GB = -(GC * (S | Axis) + GD * (T | Axis)) * Inv;
			const FVector GA = -(GB + GC + GD);
			auto Weight = [&](int32 I, FVector G) { return Surface.Movable(I) ? G.SizeSquared() : 0.; };
			const double W = Weight(A, GA) + Weight(B, GB) + Weight(C, GC) + Weight(D, GD);
			if (W < 1.e-10) continue;
			const double Angle = FMath::Acos(Dot / FMath::Sqrt(L.SizeSquared() * R.SizeSquared()));
			const double Damping = Pass < 32 ? 1. : .31;
			const double Scale = Damping * FMath::Min(((bRoof ? .69 : .86) - Angle) / W, 3. / FMath::Sqrt(W));
			Move(A, GA * Scale);
			Move(B, GB * Scale);
			Move(C, GC * Scale);
			Move(D, GD * Scale);
		}
		Creases.Reset();
		for (int32 I : Dirty)
		{
			Marked[I] = false;
			Surface.Cell(I, Collect);
		}
		Dirty.Reset();
	}
}
}
