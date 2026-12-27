#include "ClimbingCrag.h"

#include "ClimbRoutes.h"
#include "ProceduralMeshComponent.h"

namespace
{
// Pick the less broken of the two cheeks beside the starting holds.
// Check the engraved face, including projecting chips and transverse seams.
FVector ChalkSite(const AClimbingCrag& Wall, const ClimbRoutes::FRoute& Line)
{
	FVector Best = Line.Point(145.);
	double Cost = UE_DOUBLE_BIG_NUMBER;
	for (double Z : {149., 168., 129.})
	for (double Side : {-1., 1.})
	{
		const FVector Centre = Line.Point(Z) + FVector(0., Side * 31., 0.);
		const double Mid = Wall.RockFront(Centre);
		double Score = .18 * FMath::Abs(Z - 149.);
		for (int32 I = -4; I <= 4; ++I)
		for (int32 J = -1; J <= 1; ++J)
		{
			const double Depth = Wall.RockFront(Centre + FVector(0., I * 5., J * 6.));
			Score += FMath::Square(FMath::Min(20., FMath::Abs(Depth - Mid)));
		}
		if (Score < Cost)
		{
			Cost = Score;
			Best = Centre;
		}
	}
	return Best;
}

// Clip the actual granite triangles at the four edges of the atlas cell.
// The marks inherit every change in slope, with no plane over the crack.
using FChalkPolygon = TArray<FVector, TInlineAllocator<8>>;
void TrimChalk(FChalkPolygon& Poly, int32 Axis, double Limit, double Sign)
{
	if (Poly.IsEmpty()) return;
	FChalkPolygon Out;
	FVector A = Poly.Last();
	for (const FVector& B : Poly)
	{
		const double D = (A[Axis] - Limit) * Sign, E = (B[Axis] - Limit) * Sign;
		if ((D > 0.) != (E > 0.)) Out.Add(FMath::Lerp(A, B, D / (D - E)));
		if (E <= 0.) Out.Add(B);
		A = B;
	}
	Poly = MoveTemp(Out);
}
}

void AClimbingCrag::BuildChalk()
{
	// BakeChalk.py packs two 512 x 168 labels per row. Keep the same
	// 44 cm writing width and derive the height from the cell aspect.
	constexpr double CellHeight = 168., Width = 44., Height = Width * CellHeight / 512.;
	Chalk->ClearAllMeshSections();
	FProcMeshSection Mesh;
	for (const auto& Line : ClimbRoutes::For(ClimbLevel))
	{
		if (Line.Level != ClimbLevel) continue; // Each Yosemite face has its own start.
		const FVector Centre = ChalkSite(*this, Line);
		const FBox Patch = FBox::BuildAABB(Centre, FVector(UE_BIG_NUMBER, Width / 2., Height / 2.));
		const FVector2D Cell(512 * (Line.Id % 2), CellHeight * (Line.Id / 2));
		VisitStone(Patch, [&](const FVector& A, const FVector& B, const FVector& C)
		{
			FChalkPolygon Points{A, B, C};
			for (int32 Axis : {1, 2})
			{
				TrimChalk(Points, Axis, Patch.Min[Axis], -1.);
				TrimChalk(Points, Axis, Patch.Max[Axis], 1.);
			}
			if (Points.Num() < 3) return;
			const int32 Start = Mesh.ProcVertexBuffer.Num();
			const FVector N = ((C - A) ^ (B - A)).GetSafeNormal();
			const float Deposit = float(.86 + .13 * FMath::Abs(N.X));
			for (const FVector& P : Points)
			{
				auto& V = Mesh.ProcVertexBuffer.AddDefaulted_GetRef();
				V.Position = P - FVector(.045, 0., 0.);
				V.Normal = N;
				V.Color = FLinearColor(Deposit, Deposit, .94f * Deposit).QuantizeRound();
				// Leave a two-texel guard inside each cell.
				const FVector2D UV((P.Y - Patch.Min.Y) / Width, (Patch.Max.Z - P.Z) / Height);
				V.UV0 = (Cell + FVector2D(2.) + UV * FVector2D(508., CellHeight - 4.)) / FVector2D(1024., 2048.);
				Mesh.SectionLocalBox += V.Position;
			}
			for (int32 I = 2; I < Points.Num(); ++I)
				Mesh.ProcIndexBuffer.Append({uint32(Start), uint32(Start + I - 1), uint32(Start + I)});
		});
	}
	if (!Mesh.ProcIndexBuffer.IsEmpty()) Chalk->SetProcMeshSection(0, Mesh);
}
