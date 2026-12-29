#include "ClimbingCrag.h"

#include "ClimbBelay.h"
#include "ClimbRoutes.h"
#include "CragSurface.h"

namespace
{
// The bolts need a vertical facet above the walkable cap. Keep the two
// studs on the same split plane, then break away the corners and back.
void SummitBlock(Crag::FSurface& Rock, const FVector& Base, FRandomStream& Random)
{
	const double Left = Random.FRandRange(43.f, 75.f);
	const double Right = Random.FRandRange(44.f, 74.f);
	const double Peak = Random.FRandRange(-.75f, .75f);
	const double Crown = Random.FRandRange(203.f, 259.f);
	const double Bend = Random.FRandRange(-17.f, 17.f);
	const double Cut = Random.FRandRange(28.f, 122.f);
	const FVector Front[] = {
		{0., -Left * .83, -85.}, {0., Right * .65, -85.}, {0., Right + 7., Cut},
		{0., Right - 5., 162. + 24. * Peak}, {0., Right - 14., 186. + 18. * (1. + Peak)},
		{0., Peak * 38., Crown}, {0., -Left + 12., 184. + 16. * (1. - Peak)},
		{0., -Left + Bend, 96. + Cut * .33}, {0., -Left - 6., 25.}
	};
	constexpr int32 Count = UE_ARRAY_COUNT(Front);
	FVector Shoulder[Count], Back[Count];
	const FLinearColor Hue = Crag::Granite * Random.FRandRange(.88f, 1.16f);
	const int32 Start = Rock.Section.ProcVertexBuffer.Num();
	for (int32 I = 0; I < Count; ++I)
	{
		const FVector P = Front[I];
		const double S = I == 5 ? .25 : FMath::Sign(P.Y);
		Shoulder[I] = P + FVector(Random.FRandRange(12.f, 36.f), S * Random.FRandRange(11.f, 36.f),
			P.Z > 170. ? Random.FRandRange(2.f, 17.f) : 0.);
		Back[I] = FVector(Random.FRandRange(85.f, 119.f), P.Y * 1.15 + Bend, P.Z * Random.FRandRange(.55f, .96f));
		Rock.Point(Base + P, Hue * float(P.Z < 0. ? .43 : (P.Z < 120. ? .8 : 1.)));
	}
	Rock.Point(Base + FVector(0., 0., 138.), Hue);
	for (int32 I = 0; I < Count; ++I)
	{
		const int32 J = (I + 1) % Count;
		Rock.Triangle(Start + Count, Start + I, Start + J);
		const int32 A = Rock.Section.ProcVertexBuffer.Num();
		for (int32 K : {I, J})
		{
			Rock.Point(Base + Front[K], Hue * .92f);
			Rock.Point(Base + Shoulder[K], Hue);
			Rock.Point(Base + Back[K], Hue * .82f);
		}
		for (int32 K : {A, A + 1})
		{
			Rock.Triangle(K, K + 1, K + 4);
			Rock.Triangle(K, K + 4, K + 3);
		}
		Rock.Point(Base + FVector(127., 0., 64.), Hue);
		Rock.Triangle(A + 2, A + 6, A + 5);
	}
}
}

void AClimbingCrag::BuildFinishes(UMaterialInterface* Material)
{
	SummitBlocks.Reset();
	SummitGates.Reset();
	TArray<Protection::FBelayStation> Stations;
	Crag::FSurface Blocks;
	auto Place = [&](double Y, int32 Seed)
	{
		FRandomStream Random(7213 + Seed);
		const FVector Rim = RimAt(Y);
		// Captain Rock's summit trail leaves the crack to the right. Seat the
		// block on the left shoulder so the exit stays walkable.
		const double Side = IsElCap(ClimbLevel) ? -48. : 0.;
		// Set the anchor back on solid rock beyond the daylight crack.
		const double Setback = ClimbLevel == EClimbLevel::Josemity ? 759. : Random.FRandRange(206.f, 230.f);
		FVector Base = Rim + FVector(Setback, Side, 0.);
		// Some caps have a raised seam or a tree immediately behind the
		// landing. Keep the locker reachable from the near side of it.
		FVector Feet = Rim + FVector(110., Side, 0.);
		double Floor;
		while (Feet.X < Base.X - 46.)
		{
			Feet.X += 2.;
			if (!WalkHeight(Feet, true, Floor) || FMath::Abs(Floor - Feet.Z) > 2.)
			{
				Base.X = Feet.X + 46.;
				break;
			}
			Feet.Z = Floor;
		}
		if (WalkHeight(Base, true, Floor)) Base.Z = Floor;
		SummitBlock(Blocks, Base, Random);
		SummitBlocks.Emplace(FVector2D(Base) - FVector2D(24., 94.), FVector2D(Base) + FVector2D(144., 94.));
		auto& Station = Stations.AddDefaulted_GetRef();
		const double Span = Random.FRandRange(16.f, 25.f);
		Station.Bolts[0] = Base + FVector(0., 3.5 - Span, Random.FRandRange(158.f, 174.f));
		Station.Bolts[1] = Base + FVector(0., 3.5 + Span, Random.FRandRange(165.f, 178.f));
		SummitGates.Add(Station.Master());
	};
	for (const auto& Line : ClimbRoutes::For(ClimbLevel))
		if (Line.Level == ClimbLevel) Place(Line.Point(Line.Height()).Y, Line.Id);
	if (ClimbLevel == EClimbLevel::BirchTutorial) Place(CrackPoint(695.f).Y, 17);
	Protection::FBelayStation::RenderFinishes(*SummitHardware, Stations);
	Blocks.Upload(SummitHardware, Material, 1);
}
