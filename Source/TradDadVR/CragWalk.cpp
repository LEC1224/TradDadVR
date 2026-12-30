#include "CragWalk.h"
#include "ClimbingCrag.h"
#include "Josemity.h"
#include "CragSurface.h"
#include "ProtectionRack.h"
#include "Algo/BinarySearch.h"

namespace
{
FIntPoint CellAt(const FVector& P)
{
	return FIntPoint(FMath::FloorToInt32(P.X / 100.), FMath::FloorToInt32(P.Y / 100.));
}

template<typename Emit>
void Cover(const FBox& Bounds, Emit Visit)
{
	const FIntPoint Low = CellAt(Bounds.Min), High = CellAt(Bounds.Max);
	for (int32 X = Low.X; X <= High.X; ++X)
	for (int32 Y = Low.Y; Y <= High.Y; ++Y)
		Visit(FIntPoint(X, Y));
}
}

void FCragWalk::Index(const FProcMeshSection& Mesh, ESurface Layer, int32 First, int32 End)
{
	const auto& Indices = Mesh.ProcIndexBuffer;
	const auto& V = Mesh.ProcVertexBuffer;
	if (End == INDEX_NONE) End = Indices.Num();
	for (int32 I = First; I < End; I += 3)
	{
		FBox Bounds(ForceInit);
		for (int32 J = 0; J < 3; ++J) Bounds += V[Indices[I + J]].Position;
		if (Bounds.Min.X > MaxX || Bounds.Max.X < -Reach ||
			Bounds.Min.Y > Reach || Bounds.Max.Y < -Reach) continue;
		// Distant scenery and the steep upper face don't meet the approach.
		if (Layer == Hills && Bounds.Min.Z > 450.) continue;
		Cover(Bounds, [&](FIntPoint Cell) { Cells.FindOrAdd(Cell).Triangles[Layer].Add(I); });
	}
}

void FCragWalk::Block(const FVector& Base, float RadiusCm)
{
	if (Base.SizeSquared2D() > FMath::Square(Reach + RadiusCm)) return;
	Cover(FBox::BuildAABB(Base, FVector(RadiusCm)), [&](FIntPoint Cell)
	{
		Cells.FindOrAdd(Cell).Obstacles.Emplace(Base.X, Base.Y, Base.Z, RadiusCm);
	});
}

bool FCragWalk::Blocked(const FVector& Feet) const
{
	const FCell* Cell = Cells.Find(CellAt(Feet));
	if (!Cell) return true;
	for (const FVector4f& Obstacle : Cell->Obstacles)
	{
		if (FMath::Abs(Feet.Z - Obstacle.Z) < 160. &&
			FMath::Square(Feet.X - Obstacle.X) + FMath::Square(Feet.Y - Obstacle.Y) < FMath::Square(Obstacle.W))
			return true;
	}
	return false;
}

bool FCragWalk::Height(const FProcMeshSection& Mesh, ESurface Layer, const FVector& P, double& Z) const
{
	const FCell* Cell = Cells.Find(CellAt(P));
	if (!Cell) return false;
	const auto& Indices = Mesh.ProcIndexBuffer;
	const auto& V = Mesh.ProcVertexBuffer;
	bool bFound = false;
	for (int32 I : Cell->Triangles[Layer])
	{
		const FVector A = V[Indices[I]].Position - P;
		const FVector B = V[Indices[I + 1]].Position - P;
		const FVector C = V[Indices[I + 2]].Position - P;
		const double WA = (B ^ C).Z, WB = (C ^ A).Z, WC = (A ^ B).Z;
		const double Area = WA + WB + WC;
		if (FMath::Abs(Area) < UE_DOUBLE_SMALL_NUMBER ||
			FMath::Min3(WA / Area, WB / Area, WC / Area) < -UE_DOUBLE_SMALL_NUMBER) continue;
		const double Hit = P.Z + (WA * A.Z + WB * B.Z + WC * C.Z) / Area;
		if (!bFound || Hit > Z) Z = Hit;
		bFound = true;
		if (Layer == Valley) break;
	}
	return bFound;
}

bool AClimbingCrag::HasSightLine(const FVector& Eye, const FVector& Target) const
{
	// The crag is render-only. Reuse its hand and walking indices instead
	// of a physics trace, which would see through the entire mountain.
	const FVector Delta = Target - Eye;
	FVector P, N;
	bool bBlocked = false;
	auto Intersect = [&](const FVector& A, const FVector& B, const FVector& C)
	{
		if (!bBlocked) bBlocked = FMath::SegmentTriangleIntersection(Eye, Target, A, B, C, P, N);
	};
	// Keep the query box local even on long diagonals across a tall face.
	const int32 Steps = FMath::Max(1, FMath::CeilToInt32(Delta.GetAbsMax() / 100.));
	for (int32 I = 0; I < Steps; ++I)
	{
		FBox Box(ForceInit);
		Box += Eye + Delta * (double(I) / Steps);
		Box += Eye + Delta * (double(I+1) / Steps);
		VisitStone(Box, Intersect);
		if (bBlocked) return false;
	}
	if (Stream && DistantBlocksSight(Eye, Target)) return false;

	const FProcMeshSection* Surfaces[] = {Landscape->GetProcMeshSection(0), Landscape->GetProcMeshSection(1),
		&Bands.Last().Surface(), Landscape->GetProcMeshSection(1), SummitHardware->GetProcMeshSection(1)};
	static_assert(UE_ARRAY_COUNT(Surfaces) == FCragWalk::Count);
	// Traverse just the metre cells crossed by the sightline. Each cell
	// refers to the same triangles that supply footing on the approach.
	FIntPoint Here = CellAt(Eye);
	const FIntPoint End = CellAt(Target);
	const int32 SX = Delta.X > 0. ? 1 : -1, SY = Delta.Y > 0. ? 1 : -1;
	for (;;)
	{
		if (const auto* Cell = WalkMap.Cells.Find(Here))
		{
			for (int32 Layer = 0; Layer < FCragWalk::Count; ++Layer)
			{
				if (!Surfaces[Layer] || Cell->Triangles[Layer].IsEmpty()) continue;
				const auto& V = Surfaces[Layer]->ProcVertexBuffer;
				const auto& Id = Surfaces[Layer]->ProcIndexBuffer;
				for (int32 I : Cell->Triangles[Layer])
				{
					Intersect(V[Id[I]].Position, V[Id[I+1]].Position, V[Id[I+2]].Position);
					if (bBlocked) return false;
				}
			}
		}
		if (Here == End) return true;
		const double TX = Here.X == End.X ? 2. : (100. * (Here.X + int32(SX > 0)) - Eye.X) / Delta.X;
		const double TY = Here.Y == End.Y ? 2. : (100. * (Here.Y + int32(SY > 0)) - Eye.Y) / Delta.Y;
		if (TX <= TY) Here.X += SX;
		if (TY <= TX) Here.Y += SY;
	}
}

double AClimbingCrag::GroundHeight(const FVector& Position) const
{
	if (ClimbLevel == EClimbLevel::Josemity)
		return Position.X < Josemity::Terrace(Position.Y) ? Josemity::River : 0.;
	if ((ClimbLevel == EClimbLevel::Hallinden && Position.Y > 480.) ||
		(ClimbLevel == EClimbLevel::Haller && Position.Y < -5100.))
	{
		double Shelf;
		if (WalkMap.Height(*Landscape->GetProcMeshSection(1), FCragWalk::Terrace, Position, Shelf))
			return Shelf;
	}
	// The close approach is level. Farther away, the triangles on the
	// widening rings can differ significantly from the source noise.
	if (Position.SizeSquared2D() <= FMath::Square(620.)) return 0.;
	double Z;
	if (WalkMap.Height(*Landscape->GetProcMeshSection(0), FCragWalk::Valley, Position, Z)) return Z;
	return Crag::Ground(Position.X, Position.Y, ClimbLevel);
}

// Positive past the actual mesh edge. The scaffold of a rope, the
// mapped route and the point where the mantle landed have no bearing
// on which part of the summit or the sloping terrace can support feet.
double AClimbingCrag::EdgeOverhang(const FVector& Feet, bool bSummit) const
{
	if (bSummit)
	{
		const FVector Rim = RimAt(Feet.Y);
		const double Side = FMath::Abs(Rim.Y - Feet.Y);
		return Side > .01 ? FMath::Max(Side, Rim.X - Feet.X) : Rim.X - Feet.X;
	}
	if (ClimbLevel == EClimbLevel::Josemity) return Josemity::Terrace(Feet.Y) - Feet.X;
	const auto& Lip = WalkMap.TerraceLip;
	if (Lip.IsEmpty() || Feet.Y <= Lip[0].Y || Feet.Y >= Lip.Last().Y) return -UE_DOUBLE_BIG_NUMBER;
	const int32 I = Algo::LowerBoundBy(Lip, Feet.Y, &FVector::Y);
	const FVector& A = Lip[I - 1];
	const FVector& B = Lip[I];
	const FVector Edge = FMath::Lerp(A, B, (Feet.Y - A.Y) / (B.Y - A.Y));
	if (Edge.Z < 45. || Feet.Z < 12. || Feet.Z < Edge.Z - 60.) return -UE_DOUBLE_BIG_NUMBER;
	return Edge.X - Feet.X;
}

bool AClimbingCrag::WalkHeight(const FVector& Feet, bool bSummit, double& Z) const
{
	if (Feet.SizeSquared2D() > FMath::Square(WalkMap.Reach) || WalkMap.Blocked(Feet)) return false;
	if (bSummit)
	{
		for (const FSphere& Tree : SummitTrees)
			if (FVector::DistSquared2D(Tree.Center, Feet) < FMath::Square(Tree.W)) return false;
		const FVector Rim = RimAt(Feet.Y);
		if (Feet.X < Rim.X || Feet.X > 710. || FMath::Abs(Rim.Y - Feet.Y) > 1.) return false;
		// Bridge the slot under a shoe without following its buried floor.
		if (Feet.X <= Rim.X + 12.) { Z = Rim.Z; return true; }
		// Bridge the daylight crack on top of the roof as well as the rim.
		FVector Sample = Feet;
		if (ClimbLevel == EClimbLevel::Josemity && FMath::Abs(Sample.Y) < 6.) Sample.Y = 6.;
		if (!WalkMap.Height(Bands.Last().Surface(), FCragWalk::Summit, Sample, Z)) return false;
		// The same triangles that stop a step into a cliff carry the
		// walker onto its crown when approaching from the low side.
		double Top;
		const auto* Faces = SummitHardware->GetProcMeshSection(1);
		if (Faces && WalkMap.Height(*Faces, FCragWalk::Outcrops, Sample, Top)) Z = FMath::Max(Z, Top);
		return true;
	}
	// Every racking stone remains an obstacle while the cloth is elsewhere.
	if (ClimbLevel == EClimbLevel::Josemity && (FMath::Abs(Feet.Y) > 1540. || Feet.X < Josemity::Terrace(Feet.Y))) return false;
	if (ClimbLevel != EClimbLevel::BirchTutorial && Protection::FGearMat::BoulderBlocks(Feet)) return false;
	for (const auto& Start : Starts)
		if (Protection::FGearMat::BlocksAt(Start.Mat, Feet)) return false;
	Z = GroundHeight(Feet);
	double RockZ;
	return !WalkMap.Height(*Landscape->GetProcMeshSection(1), FCragWalk::Hills, Feet, RockZ) || RockZ <= Z + 14.;
}
