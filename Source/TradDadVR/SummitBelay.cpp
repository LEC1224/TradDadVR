#include "ClimbingCrag.h"

#include "BirchLesson.h"
#include "ClimbBelay.h"
#include "ClimbForest.h"
#include "ClimbRoutes.h"
#include "CragWall.h"
#include "Haller.h"
#include "Hallinden.h"
#include "IndianCreek.h"

namespace
{
// Index the physical cracks so a practice line keeps its support when
// the lesson omits Switchback. The exposed Yosemite exits stay bolted.
bool PineAt(const ClimbRoutes::FRoute& Line)
{
	switch (CragOf(Line.Level))
	{
	case EClimbLevel::BirchSlab: return Line.Seam == 0 || Line.Seam == 4;
	case EClimbLevel::RavensEdge: return Line.Seam == 2 || Line.Seam == 5;
	case EClimbLevel::Greggered: return Line.Seam == 0 || Line.Seam == 4 || Line.Seam == 7;
	case EClimbLevel::Hallinden: return Line.Seam == 2 || Line.Seam == 7;
	case EClimbLevel::Haller: return Line.Seam == 1 || Line.Seam == 5 || Line.Seam == 7;
	default: return false;
	}
}

struct FFinish
{
	FVector Base;
	int32 Id;
	bool bTree;
};

FLinearColor SummitStone(EClimbLevel Level, FVector P, float Mineral)
{
	if (Level == EClimbLevel::Hallinden) return Hallinden::Granite(P.Y, P.Z, Mineral);
	if (Level == EClimbLevel::Haller) return Haller::Granite(P.Y, P.Z);
	if (Level == EClimbLevel::IndianCreek) return IndianCreek::Sandstone(P.Y, P.Z);
	if (IsElCap(Level)) return ElCap::GraniteColor(P.Y, P.Z);
	if (Level == EClimbLevel::Josemity) return FLinearColor(.495f, .446f, .385f);
	return FMath::Lerp(Crag::RockColor(Level), FLinearColor(.164f, .16f, .155f), Mineral * .54f);
}

// A step in the hillside. Carry a split granite front up to a rounded
// lip, then run the soil and rock back down into the actual summit mesh.
void Outcrop(Crag::FSurface& Faces, FProcMeshSection& Plants, const FCragWalk& Walk, const FProcMeshSection& Cap,
	EClimbLevel Level, TConstArrayView<FFinish> Sites, int32 Index, FRandomStream& Random)
{
	using namespace Crag;
	const FVector Base = Sites[Index].Base;
	const float Seed = Sites[Index].Id * 3.17f;
	const bool bWooded = !IsElCap(Level) && Level != EClimbLevel::Josemity && Level != EClimbLevel::IndianCreek;
	auto Width = [&](int32 Side)
	{
		float Reach = Random.FRandRange(330.f, 472.f);
		// Adjacent faces can meet. Leave a strip of level ground on
		// either side of a trunk and keep each landing accessible.
		for (const auto& Other : Sites)
		{
			const float Gap = Side * (Other.Base.Y - Base.Y);
			if (Gap > 0.f) Reach = FMath::Min(Reach, Other.bTree ? Gap - 65.f : Gap * .61f);
		}
		return FMath::Max(76.f, Reach);
	};
	const float Left = Width(-1);
	const float Right = Width(1);
	const float Height = Random.FRandRange(224.f, 269.f);
	const float Dip = Random.FRandRange(-.16f, .16f);
	const float Slant = Random.FRandRange(-.12f, .12f);
	const float Tilt = Random.FRandRange(-.13f, .13f);
	const int32 LeftJoint = Random.RandRange(6, 12);
	const int32 RightJoint = Random.RandRange(6, 12);
	const int32 Half = FMath::CeilToInt(Left / 12.);
	const int32 Columns = Half + FMath::CeilToInt(Right / 12.);
	struct FStrip
	{
		float Y, Front, Floor, Rise, Split, Edge;
	};
	TArray<FStrip, TInlineAllocator<96>> Strips;
	auto FloorAt = [&](double X, double Y)
	{
		double Z;
		return Walk.Height(Cap, FCragWalk::Summit, {X,Y,0.}, Z) ? float(Z) : float(Base.Z);
	};
	for (int32 I = -Half; I <= Columns - Half; ++I)
	{
		const float W = I < 0 ? Left : Right;
		const int32 Count = I < 0 ? Half : Columns - Half;
		// Cluster vertices on both banks of a joint, with a different
		// spacing on each side of the panel carrying the hangers.
		const int32 K = FMath::Abs(I);
		const int32 Period = I < 0 ? LeftJoint : RightJoint;
		const int32 Seam = K % Period;
		const bool bSplit = K > 0 && Seam == 0 && K + 1 < Count;
		const float U = K + (K > 1 && K + 2 < Count && Seam == Period - 1 ? .78f :
			K > 1 && K < Count && Seam == 1 ? -.78f : 0.f);
		const float Y = FMath::Sign(I) * W * U / Count;
		const float Edge = FMath::SmoothStep(.65f, 1.f, U / Count);
		const float Away = FMath::SmoothStep(32.f, 71.f, FMath::Abs(Y));
		const float Block = Noise(Seed, 1.53f * FMath::Sign(I) * (K / Period));
		const float Front = Away * (23.f + 72.f * Noise(.006f * Y, Seed) + 36.f * Block + 62.f * Edge);
		// Adjacent exits can be several metres apart vertically. Bury
		// the sides in a higher shoulder instead of pulling up a rock fin.
		const float Limit = .42f * FMath::Abs(Y);
		const float Floor = Base.Z + Away * FMath::Clamp(FloorAt(Base.X + Front, Base.Y + Y) - float(Base.Z), -Limit, Limit);
		const float Rise = Height + Dip * Y + 25.f * Noise(.013f * Y, Seed) - 13.f * bSplit +
			Away * (48.f * Block - 36.f * Edge);
		Strips.Add({Y, Front, Floor, Rise, bSplit ? 1.f : 0.f, Edge});
	}

	// The horizontal parting cuts across the lower third. Keep the
	// drilling plane flat above it, including behind the dangling locker.
	constexpr float Rows[] = {-80, 0, 9, 27, 55, 74, 78, 80, 83, 91, 109, 136, 156, 178, 195, 207, 216, 220};
	constexpr int32 Lip = UE_ARRAY_COUNT(Rows) - 1;
	constexpr int32 Back = 10;
	Faces.Grid(Columns, Lip + Back, [&](int32 U, int32 V)
	{
		const auto& S = Strips[U];
		const float Row = Rows[FMath::Min(V,Lip)];
		const float T = FMath::Max(0.f, float(V - Lip) / Back);
		const float Away = FMath::SmoothStep(35.f, 70.f, FMath::Abs(S.Y));
		const float Roll = FMath::SmoothStep(191.f, 220.f, Row);
		const float Y = S.Y + Away * (Slant * (Row - 125.f) + 3.f * Noise(.014f * S.Y, .027f * Row + Seed));
		const float Bed = (1.f - FMath::SmoothStep(0.f, 3.f, FMath::Abs(Row - 80.f))) *
			FMath::SmoothStep(-.2f, .39f, Noise(.005f * Y, Seed + .1f) + .11f);
		const float Break = FMath::Clamp(22.f * Noise(.009f * Y, Seed + .37f) + Tilt * Y, -29.f, 29.f);
		const float H = Row + Break * (1.f - FMath::SmoothStep(0.f, 52.f, FMath::Abs(Row - 80.f)));
		const float Grain = Noise(.053f * Y, .041f * Row + Seed);
		const float Rough = Noise(.019f * Y + Seed, .012f * Row);
		const float Exposed = FMath::Max(Away, 1.f - FMath::SmoothStep(82.f, 97.f, Row));
		const double Front = Base.X + S.Front + Exposed * (16.f * Rough + 4.f * Grain +
			.071f * (Row - 112.f)) + S.Split * 16.f + Bed * 8.f + Roll * (14.f + 9.f * Rough);
		const double X = FMath::Lerp(Front, FMath::Min(Base.X + 495., 731.), T);
		const double Z = S.Floor + H * S.Rise / 220.f;
		FVector P(X, Base.Y + Y, Z);
		float Ground = S.Floor;
		if (!V || V > Lip || S.Edge > 0.f)
		{
			const float End = FMath::SmoothStep(.31f, 1.f, T);
			Ground = FloorAt(X, P.Y);
			const float Hummock = 16.f * Noise(.015f * X, .018f * P.Y) + 14.f * FMath::SmoothStep(0.f, .2f, T);
			P.Z = FMath::Lerp(Z + Hummock * FMath::Min(1.f, T * 10.f), FMath::Min(Z, double(Ground - 36.f)),
				V ? double(FMath::Max(End, S.Edge)) : 1.);
		}
		const float Mineral = FMath::SmoothStep(-.46f, .49f, Rough + .46f * Grain);
		const float Shade = (.9f + .29f * Rough + .27f * Grain) * (1.f - .67f * S.Split) *
			(1.f - .64f * Bed) * (.23f + .77f * FMath::SmoothStep(-4.f, 35.f, Row));
		const float Soil = bWooded ? FMath::SmoothStep(.015f, .19f, T + .085f * Rough) * (1.f - S.Edge) : 0.f;
		const FLinearColor Earth = FMath::Lerp(FLinearColor(.105f,.068f,.036f), FLinearColor(.109f,.14f,.044f), Mineral);
		Faces.Point(P, FMath::Lerp(SummitStone(Level, P, Mineral), Earth, Soil) * Shade);
		if (Soil > .32f && T < .56f && S.Edge < .45f && P.Z > Ground && Random.FRand() < .36f)
		{
			const bool bShrub = Random.FRand() < .095f;
			ClimbForest::Add(Plants, Random, bShrub ? ClimbForest::EPlant::Juniper : ClimbForest::EPlant::Grass,
				P - FVector::UpVector * 2., bShrub ? Random.FRandRange(38.f, 85.f) : Random.FRandRange(12.f, 31.f), 1);
		}
	});
}
}

void AClimbingCrag::BuildFinishes(UMaterialInterface* Material)
{
	SummitTrees.Reset();
	SummitGates.Reset();
	TArray<FFinish> Sites;
	for (const auto& Line : ClimbRoutes::For(ClimbLevel))
	{
		if (Line.Level != ClimbLevel) continue;
		FRandomStream Random(7213 + Line.Id);
		const FVector Rim = RimAt(BirchLesson::MasterY(Line));
		// Keep Captain Rock's trail on the right, and clear the daylight
		// crack at the top of Virtual Reality.
		const double Side = IsElCap(ClimbLevel) ? -48. : 0.;
		const double Setback = ClimbLevel == EClimbLevel::Josemity ? 759. : Random.FRandRange(206.f, 230.f);
		FVector Base = Rim + FVector(Setback, Side, 0.);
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
		Sites.Add({Base, Line.Id, PineAt(Line)});
	}

	// Survey all landings before building the faces that meet between
	// them. The master list keeps route order even though we batch by type.
	TArray<Protection::FBelayStation> Stations;
	TArray<Protection::FTreeAnchor> Trees;
	Crag::FSurface Faces;
	FProcMeshSection Plants;
	for (int32 I = 0; I < Sites.Num(); ++I)
	{
		const auto& Site = Sites[I];
		FRandomStream Random(3923 + Site.Id * 157);
		const FVector Base = Site.Base;
		if (Site.bTree)
		{
			const float R = Random.FRandRange(18.f, 25.f);
			const float Height = Random.FRandRange(810.f, 1090.f);
			const float Wrap = Random.FRandRange(164.f, 170.f);
			const FVector Root = Base + FVector(R + 2.5, 0., 0.);
			ClimbForest::AnchorPine(Plants, Random, Root, Height, R, Wrap);
			// Sparse clumps behind the flared roots, clear of the stance.
			for (int32 J = 0; J < 15; ++J)
			{
				const float Angle = Random.FRandRange(-2.2f, 2.2f);
				FVector P = Root + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.) * Random.FRandRange(R + 12.f, R + 51.f);
				double Z;
				if (!WalkHeight(P, true, Z) || FMath::Abs(Z - Root.Z) > 24.) continue;
				P.Z = Z - 2.;
				ClimbForest::Add(Plants, Random, J % 4 ? ClimbForest::EPlant::Grass : ClimbForest::EPlant::Fern,
					P, Random.FRandRange(11.f, 26.f), 1);
			}
			SummitTrees.Emplace(Root, R + 24.);
			Trees.Add({Root + FVector::UpVector * Wrap, R});
			SummitGates.Add(Trees.Last().Master());
		}
		else
		{
			auto& Station = Stations.AddDefaulted_GetRef();
			const double Span = Random.FRandRange(16.f, 25.f);
			Station.Bolts[0] = Base + FVector(0., 3.5 - Span, Random.FRandRange(162.f, 169.f));
			Station.Bolts[1] = Base + FVector(0., 3.5 + Span, Random.FRandRange(169.f, 175.f));
			SummitGates.Add(Station.Master());
			Outcrop(Faces, Plants, WalkMap, Bands.Last().Surface(), CragOf(ClimbLevel), Sites, I, Random);
		}
	}
	Protection::FBelayStation::RenderFinishes(*SummitHardware, Stations, Trees);
	WalkMap.Index(Faces.Section, FCragWalk::Outcrops);
	Faces.Upload(SummitHardware, Material, 1);
	// Replace only the summit plants when the lesson reuses the valley.
	Foliage->SetMaterial(1, Foliage->GetMaterial(0));
	Foliage->SetProcMeshSection(1, Plants);
}
