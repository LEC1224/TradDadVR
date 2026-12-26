#include "CragWalk.h"
#include "ClimbingCrag.h"
#include "CragSurface.h"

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
		if (Bounds.Min.X > MaxX || Bounds.Max.X < -Radius ||
			Bounds.Min.Y > Radius || Bounds.Max.Y < -Radius) continue;
		// Distant scenery and the steep upper face don't meet the approach.
		if (Layer == Hills && Bounds.Min.Z > 450.) continue;
		Cover(Bounds, [&](FIntPoint Cell) { Cells.FindOrAdd(Cell).Triangles[Layer].Add(I); });
	}
}

void FCragWalk::Block(const FVector& Base, float RadiusCm)
{
	if (Base.SizeSquared2D() > FMath::Square(Radius + RadiusCm)) return;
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

double AClimbingCrag::GroundHeight(const FVector& Position) const
{
	if (ClimbLevel == EClimbLevel::Hallinden && Position.Y > 480.)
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

bool AClimbingCrag::WalkHeight(const FVector& Feet, bool bSummit, double& Z) const
{
	if (Feet.SizeSquared2D() > FMath::Square(FCragWalk::Radius) || WalkMap.Blocked(Feet)) return false;
	if (bSummit)
	{
		const FVector Rim = RimAt(Feet.Y);
		if (Feet.X < Rim.X + 12. || Feet.X > 710. || FMath::Abs(Rim.Y - Feet.Y) > 1.) return false;
		return WalkMap.Height(Bands.Last().Surface(), FCragWalk::Summit, Feet, Z);
	}
	Z = GroundHeight(Feet);
	double RockZ;
	return !WalkMap.Height(*Landscape->GetProcMeshSection(1), FCragWalk::Hills, Feet, RockZ) || RockZ <= Z + 14.;
}
