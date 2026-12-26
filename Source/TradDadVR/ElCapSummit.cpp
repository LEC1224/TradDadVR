#include "ElCapSummit.h"

#include "ClimbForest.h"
#include "CragWall.h"
#include "ElCap.h"

namespace Yosemite
{
namespace RimPine
{
struct FNode
{
	FVector P;
	float Radius;
};

// The isolated tree at the top-out is seen from below at arm's length.
// Follow its two crooked leaders and the exposed roots with bark rings,
// keeping the same orientation as the limb turns.
struct FPine
{
	FProcMeshSection& Plants;
	FVector Base;
	FRandomStream Random{70531};

	void Point(FVector Local, FVector Normal, FVector Tangent, FVector2D UV, FLinearColor Color)
	{
		auto& V = Plants.ProcVertexBuffer.Emplace_GetRef();
		V.Position = Base + Local;
		V.Normal = Normal;
		V.Tangent = FProcMeshTangent(Tangent, false);
		V.UV0 = UV;
		V.Color = Color.CopyWithNewOpacity(1.f).QuantizeRound();
		Plants.SectionLocalBox += V.Position;
	}

	void Quad(uint32 A, uint32 B, uint32 C, uint32 D)
	{
		Plants.ProcIndexBuffer.Append({A,B,C,A,C,D});
	}

	void Limb(std::initializer_list<FNode> Path, int32 Sides, bool bDry = false)
	{
		const FLinearColor Bark = bDry ? FLinearColor(.262f,.193f,.124f) : FLinearColor(.152f,.088f,.046f);
		FVector Side = FVector::UpVector;
		float Length = 0.f;
		for (auto* Joint = Path.begin(); Joint != Path.end(); ++Joint)
		{
			const bool bStart = Joint == Path.begin();
			const FVector Before = bStart ? Joint->P : (Joint - 1)->P;
			const FVector After = Joint + 1 == Path.end() ? Joint->P : (Joint + 1)->P;
			const FVector Along = (After - Before).GetSafeNormal();
			Length += FVector::Dist(Before, Joint->P);
			if (bStart) Side = FMath::Abs(Along.Z) > .87 ? FVector::RightVector : FVector::UpVector;
			const FVector Across = (Along ^ Side).GetSafeNormal();
			Side = Across ^ Along;
			for (int32 J = 0; J <= Sides; ++J)
			{
				const float A = UE_TWO_PI * (J % Sides) / Sides;
				const FVector N = Side * FMath::Cos(A) + Across * FMath::Sin(A);
				const float Groove = Crag::Noise(3.21f * N.X + .004f * Length, 4.77f * N.Y);
				const FVector Surface = Joint->P + N * (Joint->Radius * (1.f + .18f * Groove));
				const float Light = (1.f + .72f * Groove) * Random.FRandRange(.82f,1.08f);
				Point(Surface, N, Along, FVector2D(Length / 205.f, .897f + .092f * J / Sides), Bark * Light);
				if (!J || bStart) continue;
				const int32 D = Plants.ProcVertexBuffer.Num() - 1;
				Quad(D - Sides - 2, D - 1, D, D - Sides - 1);
			}
		}
	}

	// The pine spray occupies the upper left of the shared bough atlas.
	// Tilt the three sprays around the actual tip of each twig so that
	// the lower branches have depth seen from the granite slab.
	void Needles(FVector Centre, float Size)
	{
		const float Phase = Random.FRandRange(0.f, UE_TWO_PI);
		const FLinearColor Green = FMath::Lerp(FLinearColor(.018f,.047f,.024f),
			FLinearColor(.091f,.138f,.054f), Random.FRand());
		for (int32 I = 0; I < 3; ++I)
		{
			const float A = Phase + 1.77f * I;
			const FVector Across(FMath::Cos(A), FMath::Sin(A), 0.);
			const FVector Lift = FVector::UpVector * (.84 - .23 * I)
				+ (Across ^ FVector::UpVector) * Random.FRandRange(.39f, .97f);
			const int32 First = Plants.ProcVertexBuffer.Num();
			for (int32 J = 0; J < 4; ++J)
			{
				const FVector Q = Across * (J % 2 ? 1.21 : -1.21) + Lift * (J >= 2 ? 1. : -1.);
				const FVector Normal = (FVector::UpVector + .48 * Q).GetSafeNormal();
				const FVector2D UV(J % 2 ? .484 : .016, J >= 2 ? .016 : .484);
				Point(Centre + Q * Size, Normal, Across, UV, Green * (J >= 2 ? 1.17f : .63f));
			}
			Quad(First, First + 2, First + 3, First + 1);
		}
	}

	void Bough(FVector Start, float Angle, float Reach, float Rise)
	{
		const FVector Out(FMath::Cos(Angle), FMath::Sin(Angle), 0.);
		const FVector Side = FVector::UpVector ^ Out;
		const FVector Fold = Start + .48 * Reach * Out - FVector::UpVector * Random.FRandRange(3.f, 31.f);
		const FVector Tip = Start + Reach * Out + Rise * FVector::UpVector + Random.FRandRange(-47.f, 47.f) * Side;
		const float R = .034f * Reach;
		Limb({{Start,R},{Fold,R * .71f},{Tip,1.6f}}, 6);
		Needles(Tip, .29f * Reach);
		for (int32 I = 0; I < 3; ++I)
		{
			const FVector Joint = FMath::Lerp(Fold, Tip, .29f * I);
			const FVector Twig = Joint + Side * Reach * (I == 1 ? -.34 : .34)
				+ Out * Random.FRandRange(12.f, 37.f) + FVector::UpVector * Random.FRandRange(16.f, 58.f);
			Limb({{Joint,R * .37f},{Twig,1.f}}, 4);
			Needles(Twig, Reach * Random.FRandRange(.18f, .32f));
		}
	}

	void Grow()
	{
		// Flared trunk, bare snapped limbs and a fork bent toward the valley.
		Limb({{{0,0,-29},53}, {{0,0,9},48}, {{-5,3,35},36}, {{-7,1,93},31},
			{{-27,5,156},29}, {{-38,17,229},28}, {{-36,29,297},26}, {{-51,42,405},22},
			{{-78,21,511},19}, {{-81,0,614},15}, {{-99,-29,695},12}, {{-87,-48,802},8},
			{{-108,-61,911},3}}, 19);
		Limb({{{-36,29,297},18}, {{-53,86,367},15}, {{-57,161,452},12},
			{{-47,218,598},10}, {{-86,252,649},6}, {{-89,294,726},3}}, 12);
		Limb({{{-7,1,93},12}, {{27,-32,122},8}, {{46,-43,139},0}}, 7, true);
		Limb({{{-38,17,229},11}, {{-96,-44,224},7}, {{-153,-63,241},0}}, 7, true);
		for (int32 I = 0; I < 8; ++I)
		{
			const float A = .7854f * I + Random.FRandRange(-.21f,.21f);
			const FVector Root(FMath::Cos(A), FMath::Sin(A), 0.);
			const FVector End = Root * Random.FRandRange(85.f, 146.f);
			const FVector Turn = Root * 63. + (FVector::UpVector ^ Root) * Random.FRandRange(-17.f,17.f);
			Limb({{FVector(0,0,29),21}, {Turn + FVector::UpVector * (5. + .076 * Turn.X),13},
				{End + FVector::UpVector * (.076 * End.X - 7.), 3.5f}}, 8);
		}

		Bough({-36,29,297}, -1.41f, 294, 18);
		Bough({-51,42,405}, 3.32f, 301, 51);
		Bough({-51,42,405}, -.19f, 229, 37);
		Bough({-57,161,452}, 1.41f, 217, 55);
		Bough({-47,218,598}, 2.64f, 213, 23);
		Bough({-47,218,598}, .36f, 194, 48);
		Bough({-86,252,649}, 1.59f, 141, 68);
		Bough({-89,294,726}, 3.04f, 124, 56);
		Bough({-78,21,511}, -1.12f, 265, 26);
		Bough({-78,21,511}, -2.72f, 226, 49);
		Bough({-81,0,614}, .57f, 235, 58);
		Bough({-81,0,614}, -1.98f, 242, 19);
		Bough({-99,-29,695}, -.73f, 209, 54);
		Bough({-99,-29,695}, 2.75f, 195, 86);
		Bough({-87,-48,802}, -1.65f, 157, 41);
		Bough({-87,-48,802}, .91f, 168, 63);
		Bough({-108,-61,911}, 2.9f, 108, 36);
		Needles({-105,-65,921}, 78.f);
	}
};
}

void Summit(Crag::FSurface& Rock, FProcMeshSection& Plants, FCragWalk& WalkMap, EClimbLevel Level)
{
	// Match the back of the playable slab and both wings exactly. Rows
	// spread out rapidly once the rim and the big pine are behind us.
	const float West = ElCap::Edge(-1, ElCap::Height, Level).Y;
	const float East = ElCap::Edge(1, ElCap::Height, Level).Y;
	constexpr int32 Strips = 60, Rows = 48;
	const int32 Start = Rock.Section.ProcVertexBuffer.Num();
	constexpr int32 RootRow = 3, RootColumn = 35;
	const float RootY = FMath::Lerp(West, East, float(RootColumn) / Strips);
	Rock.Grid(Strips, Rows, [&](int32 I, int32 J)
	{
		const float T = FMath::Max(0.f, (J - 12) / 36.f);
		const float X = 735.f + 55.f * J + 36625.f * T * T;
		const float Y = FMath::Lerp(West, East, float(I) / Strips);
		const float Side = FMath::SmoothStep(0.f, 540.f, FMath::Min(Y - West, East - Y));
		const float Back = FMath::SmoothStep(735.f, 2370.f, X) * (1.f - FMath::SmoothStep(30700.f, 40000.f, X));
		const float Rise = Crag::Noise(.00051f * X, .0011f * Y);
		const float Bed = Crag::Noise(.0031f * X, .0057f * Y);
		const float Z = SummitEdge(X) + Back * Side * (156.f * Rise + 26.f * Bed);
		const float Root = FMath::Sqrt(FMath::Square(X - 900.f) + FMath::Square(Y - RootY));
		const float Soil = FMath::Max(1.f - FMath::SmoothStep(28.f, 148.f, Root + 36.f * Bed),
			Back * FMath::SmoothStep(.18f, .52f, Rise + .31f * Bed));
		const FLinearColor RockColor = ElCap::GraniteColor(Y, ElCap::Height + X - 735.f) * (1.f + .19f * Bed);
		Rock.Point({X,Y,Z}, FMath::Lerp(RockColor, FLinearColor(.107f,.084f,.042f), Soil));
	});

	auto Foot = [&](int32 Column, int32 Row)
	{
		return Rock.Section.ProcVertexBuffer[Start + Row * (Strips + 1) + Column].Position;
	};
	const FVector RimRoot = Foot(RootColumn, RootRow);
	RimPine::FPine Pine{Plants,RimRoot};
	Pine.Grow();
	WalkMap.Block(RimRoot, 77.f);

	// Isolated trees near the rim, small groups farther back in the soil
	// pockets. Place every trunk at a real vertex of the slab.
	FRandomStream Random(75316);
	for (int32 J = 12; J < Rows; ++J)
	{
		const int32 Count = J < 23 ? (J % 3 == 0 ? 1 : 0) : Random.RandRange(0, 3);
		for (int32 I = 0; I < Count; ++I)
		{
			const int32 Column = J < 23 ? (J % 2 == 0 ? 5 : 51) : 5 + 18 * I + Random.RandRange(0, 12);
			const FVector P = Foot(Column, J);
			const float H = Random.FRandRange(510.f, 1520.f);
			ClimbForest::Add(Plants, Random, ClimbForest::EPlant::Pine, P, H, J < 23 ? 1 : 0);
			WalkMap.Block(P, 26.f + .017f * H);
		}
	}
	for (int32 I = 0; I < 12; ++I)
	{
		const FVector P = Foot(Random.RandRange(1, Strips - 1), Random.RandRange(8, 24));
		ClimbForest::Add(Plants, Random, ClimbForest::EPlant::Juniper, P, Random.FRandRange(47.f,116.f), 1);
	}
}
}
