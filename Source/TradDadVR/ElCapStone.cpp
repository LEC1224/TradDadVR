#include "CragWall.h"
#include "ElCapRoute.h"

namespace ElCap
{
using Crag::Noise;

// Broad joint planes can be followed across blank panels. Only part of a
// plane is open. The rest continues as a wrinkle, or an overhanging edge.
// Keep the two bolt backplates and the hanging draws clear of chips.
// Fade to normal rock a palm's width beyond the hardware.
static float BoltClearance(float Y, float Z)
{
	if (FMath::Abs(Y) > 61.f || Z < Belays[0]) return 1.f;
	const float H = Z - Bottom(PitchAt(Z));
	return 1.f - Crag::Span(H, 106.f, 170.f, 40.f) * Crag::Span(Y, -31.f, 37.f, 24.f);
}

Crag::FJoint Joint(float Y, float Z, float Exposed, float Low, float High)
{
	// Oblique bands of exfoliation carry several neighbouring beds with
	// them. Limit the rate of change with height so beds cannot cross.
	const float Warp = .39f * FMath::Min(Z - Low, High - Z);
	const float Rise = Warp * Noise(.0064f * Y, .0083f * Low);
	const float Dip = 6.7f * Noise(.0061f * Y, .0047f * Z) + 1.94f * Noise(.035f * Y, .018f * Z);
	const float Break = Noise(.008f * Y + .0013f * Z, .047f * Z + .31f);
	const float Strata = Noise(.0037f * Y - .0025f * Z, .0014f * Z);
	const float Seal = .24f + .31f * Strata;
	const float Split = FMath::SmoothStep(Seal + .14f, Seal + .29f, Break);
	const float Cut = FMath::SmoothStep(Seal, Seal + .17f, Break);
	const float Roof = FMath::SmoothStep(.45f, .61f, -Break + .12f * Strata);
	const float Rock = Exposed * BoltClearance(Y, Z + Rise + Dip) * FMath::SmoothStep(0.f, 127.f, Crag::ExtentY - FMath::Abs(Y));
	const float Flake = 1.f + .56f * Noise(.015f * Y, .0057f * Z);
	return {Z + Rise + Dip, Rock * (4.8f * Cut + 7.9f * Split) * Flake,
		Rock * Roof * 9.5f, Rock * Split, .56f + 1.08f * Noise(.029f * Y, .04f * Z)};
}

// Cool fine-grained patches in warmer grey granite. Rain streaks run
// down the large planes independently of the pitches and fracture grid.
FLinearColor GraniteColor(float Y, float Z)
{
	const float Cloud = Noise(.00185f * Y + .00074f * Z, .00118f * Z);
	const float Film = Noise(.0083f * Y + Cloud * .31f, .0019f * Z);
	const float Runoff = Noise(.0032f * Y + .19f * Film, .00034f * Z + 5.3f);
	const float Water = FMath::SmoothStep(.23f, .64f, Runoff + .25f * Film);
	const float Rust = FMath::SmoothStep(.21f, .6f, -Cloud + .27f * Film);
	const float Pale = FMath::SmoothStep(70500.f, 87400.f, Z);
	const FLinearColor Base = FMath::Lerp(FLinearColor(.407f, .397f, .377f), FLinearColor(.47f, .464f, .45f), Pale);
	const FLinearColor Feldspar = FMath::Lerp(Base, FLinearColor(.39f, .31f, .235f), Rust);
	return FMath::Lerp(Feldspar, FLinearColor(.129f, .134f, .142f), Water) * (1.f + .18f * Film + .16f * Cloud);
}

FVector Edge(int32 Side, float Z, EClimbLevel Level)
{
	// A smooth outside boundary is shared with the two huge flanks.
	// Keep the centimetre-scale kinks confined to the actual climb.
	const auto& Shaft = Survey(Level)[Main];
	const int32 P = PitchAt(Z);
	const float A = Bottom(P), B = Top(P);
	// The larger flanks and the climbing bands subdivide these same
	// straight spans. Even grazing rays can't see sky at their boundary.
	auto Corner = [&](float Lip)
	{
		const float Angle = Side < 0 ? 175.f : 271.f;
		const float Roll = FMath::SmoothStep(0.f, 1400.f, Lip);
		const float X = Angle + 114.f * Noise(Lip / 3150.f, 3.13f * Side) * Roll + 76.f * Roll;
		return FVector(X, Side * Crag::ExtentY + Read(Shaft, Lip).Offset, Lip);
	};
	FVector Boundary = FMath::Lerp(Corner(A), Corner(B), (Z - A) / (B - A));
	Boundary.Z = Z;
	return Boundary;
}

static FVector Panel(EClimbLevel Level, const Crag::FColumn& C, float Z, bool bAboveLip)
{
	const auto Cracks = Survey(Level);
	const auto& Slot = *C.Crack;
	const int32 I = int32(&Slot - Cracks.GetData());
	const int32 Side = C.Y < Slot.Y ? -1 : 1;
	const int32 J = I + Side;
	const bool bEnd = !Cracks.IsValidIndex(J);
	auto Centre = [&](int32 N)
	{
		const auto& Other = Cracks[N];
		const auto S = Read(Other, bAboveLip && N == Main ? Z + .02 : Z);
		return FVector(S.Relief, Other.Y + S.Offset, Z);
	};
	const FVector A = Centre(I);
	const FVector B = bEnd ? Edge(Side, Z, Level) : Centre(J);
	const double Span = (bEnd ? Side * Crag::ExtentY : Cracks[J].Y) - Slot.Y;
	const double T = (C.Y - Slot.Y) / Span;
	FVector P = FMath::Lerp(A, B, T);
	if (I == Main || J == Main)
	{
		// Blend the real 90 cm step back into intact rock within the ends
		// of each ledge. Leave an upright wall behind the bolt plates.
		const int32 Pitch = PitchAt(Z);
		const float Landing = FMath::Min(Z - Bottom(Pitch), Top(Pitch) - Z);
		const float Near = 1.f - FMath::SmoothStep(185.f, 354.f, Landing);
		const float Bank = FMath::SmoothStep(70.f, 103.f, FMath::Abs(C.Y));
		const FVector& Middle = I == Main ? A : B;
		const FVector& Outer = I == Main ? B : A;
		P.X = FMath::Lerp(P.X, FMath::Lerp(Middle.X, Outer.X, Bank), Near);
		P.Y = FMath::Lerp(P.Y, Middle.Y + C.Y, Near * (1.f - Bank));
	}
	return P;
}

void Point(Crag::FSurface& Mesh, EClimbLevel Level, const Crag::FColumn& Column, float Z, float Projection, float Recess, bool bAboveLip)
{
	FProcMeshVertex& Vertex = Mesh.Section.ProcVertexBuffer.Emplace_GetRef();
	SetPoint(Mesh, Vertex, Level, Column, Z, Projection, Recess, bAboveLip);
	Mesh.Section.SectionLocalBox += Vertex.Position;
}

void SetPoint(const Crag::FSurface& Mesh, FProcMeshVertex& Vertex, EClimbLevel Level, const Crag::FColumn& Column,
	float Z, float Projection, float Recess, bool bAboveLip)
{
	const FClimbCrack& Crack = *Column.Crack;
	const int32 K = FMath::Abs(Column.Offset);
	const float Side = Column.Offset < 0 ? -1.f : 1.f;
	if (K <= Crag::MouthColumn)
	{
		const auto S = Read(Crack, bAboveLip && Crack.Y == 0.f ? Z + .02 : Z);
		const float Inset = Crag::Inset[K];
		const double X = S.Relief + S.Rise * Inset;
		const FVector2D Edges = Opening(Crack, S, X);
		const double Y = K == 0 ? Crack.Y + S.Offset : Side < 0.f ? Edges.X : Edges.Y;
		const float AO = K == Crag::MouthColumn ? .81f : .024f + .42f * FMath::Square(1.f - Inset / FClimbCrack::Depth);
		Mesh.SetPoint(Vertex, {X, Y, Z}, GraniteColor(Y, Z) * FMath::Lerp(1.f, AO, S.Rise));
		return;
	}

	FVector P = Panel(Level, Column, Z, bAboveLip);
	if (K < Crag::FirstColumn)
	{
		const auto S = Read(Crack, Z);
		const FVector2D Edges = Opening(Crack, S, S.Relief);
		P.Y += Side * .5 * (Edges.Y - Edges.X) * (Crag::FirstColumn - K) / (Crag::FirstColumn - Crag::MouthColumn);
	}
	const float Y = P.Y;
	const float Grain = Noise(.073f * Y, .105f * Z);
	const float Fracture = Noise(.014f * Y + .005f * Z, .0167f * Z);
	const float Block = Noise(.0031f * Y - .00094f * Z, .0032f * Z);
	const float Slant = (.0038f * Y + .0013f * Z);
	const float Flake = Noise(Slant, .0034f * Z) + .048f * Fracture;
	const float Seam = 1.f - FMath::SmoothStep(.006f, .04f, FMath::Abs(Flake));
	const float Plate = FMath::SmoothStep(.002f, .044f, Flake) * (1.f - FMath::SmoothStep(.11f, .43f, Flake));
	const float D = FMath::Abs(Column.Y - Crack.Y);
	const float Free = FMath::SmoothStep(0.f, 32.f, D) * FMath::SmoothStep(0.f, 124.f, Crag::ExtentY - FMath::Abs(Column.Y));
	const float Erode = Free * FMath::SmoothStep(0.f, 114.f, FMath::Min(Height - Z, Z));
	const float Break = .52f * Grain + 1.93f * Fracture + 7.7f * Block + 1.33f * Seam - 4.8f * Plate;
	P.X += BoltClearance(Column.Y, Z) * (Erode * Break - Projection);
	const float Light = 1.f + Free * (.14f * Fracture + .09f * Grain - .44f * Seam + .09f * Plate);
	Mesh.SetPoint(Vertex, P, GraniteColor(Y, Z) * Light * (1.f - .86f * Recess));
}
}
