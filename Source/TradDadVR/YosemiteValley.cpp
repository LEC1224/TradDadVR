#include "YosemiteValley.h"

#include "ClimbForest.h"
#include "CragSurface.h"

namespace Yosemite
{
namespace Canyon
{
using Crag::FSurface;
using Crag::Noise;

// Design distances below are metres. Work in cross sections of the valley,
// keeping the waterfall, riverbanks, roads and forest in the same frame.
constexpr float Scale = 100.f;
constexpr int32 Rows = 214;
constexpr float BridgeY = 480.f;

float DistanceUpValley(int32 Row)
{
	const float R = FMath::Abs(Row - Rows);
	const float A = FMath::Clamp(R - 64.f, 0.f, 88.f);
	const float B = FMath::Max(0.f, R - 152.f);
	return (Row < Rows ? -1.f : 1.f) * (1.25f * FMath::Min(R, 64.f) + 16.f * A + 22.f * B + 1.25f * B * B);
}

float Approach(float X, float Y, float Toe)
{
	const float D = FMath::Sqrt(X * X + Y * Y);
	const float Blend = FMath::SmoothStep(7.5f, 35.f, D);
	// A shallow bench at the gear mat breaks into a talus apron. The
	// same heights are used for walkable ground and for the tree roots.
	const float Apron = FMath::Max(0.f, Toe + 80.f - X);
	const float Track = FMath::SmoothStep(1.3f, 5.f, FMath::Abs(Y + 2.8f * Noise(.081f * X, .1f)));
	const float Gravel = Noise(.29f * X, .31f * Y);
	const float Soil = .92f * Noise(.046f * X, .061f * Y) + .21f * Gravel;
	return Blend * (-.112f * Apron + (.42f + .58f * Track) * Soil);
}

struct FSection
{
	float Y, South, North, SouthRoad, NorthRoad, River, HalfWidth, Water;

	explicit FSection(float Along) : Y(Along)
	{
		const float AbsY = FMath::Abs(Y);
		// Looking east, the long axis opens out beneath Half Dome. The
		// western end turns south beyond Bridalveil and the view narrows.
		const float Axis = -615.f + .105f * Y * FMath::SmoothStep(900.f, 5200.f, Y)
			+ .33f * FMath::Min(Y + 1060.f, 0.f);
		Water = -41.f + Y * .0028f;
		const float Bend = Noise(.0029f * Y, .61f);
		River = Axis + 151.f * Bend + 67.f * Noise(.0067f * Y, 7.12f)
			+ 41.f * FMath::Sin(.0074f * Y - 3.2f) + 13.f * Noise(.019f * Y, 9.18f);
		HalfWidth = FMath::Clamp(13.6f + 6.f * Noise(.0052f * Y, 2.7f)
			+ 3.f * Noise(.018f * Y, .41f) + 1.4f * Noise(.039f * Y, .97f), 7.f, 19.f);
		South = FMath::Min(River - 283.f, Axis - 417.f - 146.f * Noise(.0016f * Y, 3.12f)
			- 43.f * Noise(.006f * Y, .68f));
		const float Wing = -80.f + FMath::Max(0.f, AbsY - 80.f) * (Y > 0.f ? .54f : .38f);
		North = FMath::Lerp(Wing, Axis + 901.f + 227.f * Noise(.0011f * Y, .4f),
			FMath::SmoothStep(845.f, 1800.f, AbsY));
		SouthRoad = FMath::Clamp(Axis - 250.f + 70.f * Noise(.0033f * Y, 9.83f), South + 72.f, River - 101.f);
		NorthRoad = FMath::Clamp(Axis + 333.f + 53.f * Noise(.0027f * Y, .66f), River + 114.f, North - 78.f);
	}

	float FloorZ(float X) const
	{
		const float Edge = FMath::SmoothStep(0.f, 76.f, FMath::Min(X - South, North - X));
		const float Road = FMath::Min(FMath::Abs(X - NorthRoad), FMath::Abs(X - SouthRoad));
		const float Bank = FMath::Abs(X - River) - HalfWidth;
		const float Relief = FMath::SmoothStep(6.f, 48.f, FMath::Min(Road, Bank))
			* (2.1f * Noise(.011f * X, .014f * Y) + 1.4f * Noise(.022f * X, .015f * Y));
		const float Apron = X < River ? Water + 22.f + 8.f * Noise(.005f * Y, .24f)
			: Approach(X, Y, North);
		return FMath::Lerp(Apron, Water + 2.5f + Relief, Edge);
	}

	// Captain Rock Meadow is a long, open patch on the north bank. A few
	// smaller clearings follow old bends of the river up the valley.
	float Meadow(float X) const
	{
		const float Grass = 1.f - FMath::Square((X - NorthRoad + 98.f) / 113.f)
			- FMath::Square((Y - 49.f) / 453.f);
		const float Flat = FMath::Min(X - SouthRoad, NorthRoad - X);
		const float Glade = Noise(.0033f * X, .0024f * Y) - .39f;
		const float Cover = FMath::Max(Grass, Glade * 2.4f)
			+ .29f * Noise(.011f * X, .016f * Y) + .1f * Noise(.051f * X, .037f * Y);
		return FMath::SmoothStep(-.16f, .22f, Cover) * FMath::SmoothStep(3.f, 21.f, Flat)
			* FMath::SmoothStep(HalfWidth + 13.f, HalfWidth + 45.f, FMath::Abs(X - River));
	}

	FLinearColor Soil(float X) const
	{
		const float Moisture = .45f + .71f * Noise(.017f * X, .013f * Y) + .35f * Noise(.043f * X, .057f * Y);
		const float Dry = FMath::Clamp(Moisture, 0.f, 1.f);
		const FLinearColor Fir = FMath::Lerp(FLinearColor(.009f,.019f,.014f), FLinearColor(.037f,.053f,.022f), Dry);
		const FLinearColor Grass = FMath::Lerp(FLinearColor(.067f,.103f,.027f), FLinearColor(.264f,.203f,.067f), Dry);
		return FMath::Lerp(Fir, Grass, Meadow(X));
	}
};

// The long-distance atlas has individual soft-edged crowns and a group of
// small firs for the skyline. Scatter near crowns at independent azimuths,
// with a second layer over the foreground trees visible almost from above.
// These are world-space meshes, so each eye sees the same silhouette.
void Stand(FProcMeshSection& Woods, FRandomStream& Random, const FVector& P, float H, bool bOak)
{
	const float Distance = P.Size2D();
	// Use a single narrow crown on isolated rock shelves. A group would
	// hang in space where a bluff drops away either side of the tree.
	const float GroupStart = P.Z > 147. ? 2360.f : 1070.f;
	const bool bGroup = Distance > Random.FRandRange(GroupStart, GroupStart + 890.f);
	const float Mix = FMath::Clamp(.49f + .46f * Noise(.006f * P.X, .011f * P.Y)
		+ Random.FRandRange(-.41f, .43f), 0.f, 1.f);
	const FLinearColor Hue = bOak
		? FMath::Lerp(FLinearColor(.034f,.062f,.018f), FLinearColor(.106f,.132f,.041f), Mix)
		: FMath::Lerp(FLinearColor(.008f,.019f,.014f), FLinearColor(.041f,.068f,.026f), Mix);
	const FVector Out = P.GetSafeNormal2D();
	const float Angle = Random.FRandRange(-.91f, .91f);
	const int32 Layers = Distance < 362.f ? 2 : 1;
	for (int32 Layer = 0; Layer < Layers; ++Layer)
	{
		const float A = Angle + Layer * 1.53f;
		const FVector Away = Out * FMath::Cos(A) + (FVector::UpVector ^ Out) * FMath::Sin(A);
		const FVector Across = FVector::UpVector ^ Away;
		const float Span = H * Random.FRandRange(.82f, 1.2f) * (bGroup ? .96f : bOak ? .49f : .361f);
		const float Taper = bGroup || bOak ? 1.f : Random.FRandRange(.29f, .69f);
		const float Tilt = bGroup ? .06f : FMath::Min(1.f, 310.f / Distance) * Random.FRandRange(.36f,.81f);
		const FVector Lean = H * (Tilt * Away + Random.FRandRange(-.14f, .14f) * Across);
		const float U = bGroup ? .519f : bOak ? .266f : .016f;
		const float Width = bGroup ? .462f : .218f;
		const bool bMirror = Random.FRand() < .5f;
		const uint32 First = Woods.ProcVertexBuffer.Num();
		for (int32 J = 0; J < 4; ++J)
		{
			const bool bTop = J > 1, bRight = J % 2 != 0;
			const float RootZ = bGroup ? -.56f : -.09f;
			const FVector Side = Across * (bRight ? 1. : -1.);
			const FVector End = bTop ? Lean + H * FVector::UpVector : RootZ * H * FVector::UpVector;
			FProcMeshVertex& V = Woods.ProcVertexBuffer.Emplace_GetRef();
			V.Position = Scale * (P + Side * (bTop ? Taper * Span : Span) + End);
			V.Normal = (FVector::UpVector + .48 * Side - .31 * Away).GetSafeNormal();
			V.Tangent = FProcMeshTangent(Across, false);
			V.Color = (Hue * (bTop ? Random.FRandRange(1.07f, 1.49f) : .46f)).CopyWithNewOpacity(1.f).QuantizeRound();
			V.UV0 = FVector2D(U + (bMirror == bRight ? Width : 0.f), bTop ? .511 : .864);
			Woods.SectionLocalBox += V.Position;
		}
		Woods.ProcIndexBuffer.Append({First, First+3, First+2, First, First+1, First+3});
	}
}

void RiverGrove(FProcMeshSection& Woods, FRandomStream& Random, const FVector& P)
{
	const float D = P.Size2D();
	if (D < 79.f || D > 6000.f) return;
	const FSection S(P.Y);
	const float Bank = FMath::Abs(P.X - S.River) - S.HalfWidth;
	const float Road = FMath::Min(FMath::Abs(P.X - S.NorthRoad), FMath::Abs(P.X - S.SouthRoad));
	const bool bBridge = FMath::Abs(P.Y - BridgeY) < 11. && P.X > S.SouthRoad && P.X < S.NorthRoad;
	if (Bank < 6.f || Road < 7.5f || bBridge || S.Meadow(P.X) > Random.FRandRange(.02f, .997f)) return;
	const float Grove = Noise(.013f * P.X, .016f * P.Y);
	const bool bOak = Bank < 16.f || Grove > .44f;
	const float H = Random.FRandRange(21.f, 43.f) * (1.f + .37f * Grove) * (bOak ? .61f : 1.f);
	if (D < 99.f)
	{
		ClimbForest::Add(Woods, Random, bOak ? ClimbForest::EPlant::Birch : ClimbForest::EPlant::Pine,
			P * Scale, H * Scale, 0);
		return;
	}
	Stand(Woods, Random, P, FMath::Min3(H, Bank * .94f, Road * 1.36f), bOak);
}

void ValleyFloor(FSurface& GroundMesh, FProcMeshSection& Woods)
{
	const FLinearColor Paving(.067f, .064f, .061f);
	const FLinearColor Shoulder(.109f, .091f, .062f);
	const FLinearColor Shingle(.16f, .134f, .087f);
	FRandomStream Random(80335);
	auto& Vertices = GroundMesh.Section.ProcVertexBuffer;

	// Include the river and both lanes in the terrain itself. Adjacent
	// strips share their vertices, so distant road surfaces cannot flicker.
	for (int32 Row = 0; Row <= 2 * Rows; ++Row)
	{
		const FSection S(DistanceUpValley(Row));
		const int32 Start = Vertices.Num();
		auto Emit = [&](float X, float Z, FLinearColor Color)
		{
			GroundMesh.Point(FVector(X, S.Y, Z) * Scale, Color);
		};
		auto Land = [&](float From, float To, int32 Steps)
		{
			for (int32 J = 0; J < Steps; ++J)
			{
				const float X = FMath::Lerp(From, To, float(J) / Steps);
				Emit(X, S.FloorZ(X), S.Soil(X));
			}
		};
		auto Drive = [&](float X)
		{
			for (float Offset : {-6.f, -4.7f, -4.1f, 4.1f, 4.7f, 6.f})
				Emit(X + Offset, S.Water + 2.5f, FMath::Abs(Offset) < 4.5f ? Paving : Shoulder);
		};
		Land(S.South, S.SouthRoad - 15.f, 5);
		Drive(S.SouthRoad);
		Land(S.SouthRoad + 15.f, S.River - S.HalfWidth - 14.f, 7);
		// In the shadow of overhanging firs the river runs almost black.
		// A gravel bar opens up on just one bank of a bend. Catch the sky
		// in broken streaks on the current between the darker shallows.
		const float Bend = Noise(S.Y * .0057f, 4.12f) + .27f * Noise(S.Y * .021f, .41f);
		const float BarL = FMath::SmoothStep(.13f, .52f, Bend);
		const float BarR = FMath::SmoothStep(.13f, .52f, -Bend);
		const float L = S.River - S.HalfWidth, R = S.River + S.HalfWidth;
		const FLinearColor BankL = S.Soil(L - 12.f), BankR = S.Soil(R + 15.f);
		Emit(L - 12.f, S.Water + 2.1f, BankL);
		Emit(L - .9f - 9.f * BarL, S.Water + .8f, FMath::Lerp(BankL, Shingle, .71f * BarL));
		Emit(L - .2f, S.Water, FMath::Lerp(BankL, Shingle, BarL));
		const float Sun = FMath::SmoothStep(.02f, .48f, Noise(S.Y * .0067f, .57f) + .37f * Bend);
		const float Fleck = FMath::SmoothStep(.16f, .57f, Noise(S.Y * .039f, 7.2f));
		const FLinearColor Current = FMath::Lerp(FLinearColor(.029f,.073f,.081f),
			FLinearColor(.134f,.197f,.228f), Sun);
		const FLinearColor Shadow(.009f,.026f,.022f);
		const float Thread = S.River + S.HalfWidth * .72f * Bend;
		Emit(L, S.Water, FMath::Lerp(Shadow, Current, BarL));
		Emit(FMath::Lerp(L, Thread, .52f), S.Water, Current * (.74f + .44f * Bend));
		Emit(Thread, S.Water, Current + FLinearColor(.26f,.291f,.32f) * Fleck);
		Emit(FMath::Lerp(R, Thread, .58f), S.Water, Current * (.79f - .42f * Bend));
		Emit(R, S.Water, FMath::Lerp(Shadow, Current, BarR));
		Emit(R + .2f, S.Water, FMath::Lerp(BankR, Shingle, BarR));
		Emit(R + .8f + 12.f * BarR, S.Water + .63f, FMath::Lerp(BankR, Shingle, .71f * BarR));
		Emit(R + 16.f, S.Water + 2.1f, BankR);
		Land(R + 20.f, S.NorthRoad - 15.f, 10);
		Drive(S.NorthRoad);
		Land(S.NorthRoad + 15.f, S.North, 10);
		Emit(S.North, S.FloorZ(S.North), S.Soil(S.North));

		if (Row == 0) continue;
		const int32 Stride = Vertices.Num() - Start;
		for (int32 J = Start; J + 1 < Vertices.Num(); ++J)
		{
			const int32 K = J - Stride;
			GroundMesh.Triangle(K, J + 1, K + 1);
			GroundMesh.Triangle(K, J, J + 1);
			const FVector A = Vertices[K].Position / Scale;
			const FVector B = Vertices[K + 1].Position / Scale;
			const FVector C = Vertices[J].Position / Scale;
			const FVector D = Vertices[J + 1].Position / Scale;
			const float Area = .5f * (B.X - A.X + D.X - C.X) * (C.Y - A.Y);
			const float Sparse = FMath::SmoothStep(1900.f, 4800.f, float(A.Size2D()));
			const float Spacing = 92.f + (.000126f + .000093f * Sparse) * A.SizeSquared2D();
			const int32 Groups = FMath::Min(17, int32(Area / Spacing + Random.FRand()));
			for (int32 N = 0; N < Groups; ++N)
			{
				const float U = Random.FRand(), V = Random.FRand();
				const FVector Root = U > V ? (1.f-U)*A + (U-V)*B + V*D : (1.f-V)*A + (V-U)*C + U*D;
				RiverGrove(Woods, Random, Root);
			}
		}
	}
}

// Connect the two drives at Captain Rock Bridge. Rise gently from the loop
// roads over the river, with pale kerbs and a darker fascia below the deck.
void Crossing(FSurface& GroundMesh)
{
	const FSection S(BridgeY);
	constexpr int32 Steps = 48;
	GroundMesh.Grid(5, Steps, [&](int32 I, int32 J)
	{
		constexpr float Widths[] = {-5.6f, -5.6f, -4.9f, 4.9f, 5.6f, 5.6f};
		const float T = float(J) / Steps;
		const float X = FMath::Lerp(S.SouthRoad, S.NorthRoad, T);
		const float D = FMath::Abs(X - S.River);
		const bool bDeck = D <= S.HalfWidth + 25.f;
		const bool bEdge = I == 0 || I == 5;
		const bool bRoad = I == 2 || I == 3;
		const float Lift = FMath::SmoothStep(0.f, 44.f, FMath::Min(X - S.SouthRoad, S.NorthRoad - X));
		const float Z = S.Water + 2.58f + 2.5f * Lift - (bEdge ? (bDeck ? 1.f : 5.f) : 0.f);
		const FLinearColor Gravel(.219f,.202f,.167f);
		GroundMesh.Point(FVector(X, BridgeY + Widths[I], Z) * Scale,
			bEdge ? Gravel * .47f : bRoad ? FLinearColor(.11f,.115f,.12f) : Gravel);
	});
}

// Preserve the 60 m walking area at the foot of the wall. The close grid
// and the full valley meet on the X = North line of every cross section.
void Footpath(FSurface& GroundMesh, FProcMeshSection& Woods)
{
	FRandomStream Random(6618);
	const auto& Vertices = GroundMesh.Section.ProcVertexBuffer;
	int32 PreviousSteps = 0;
	for (int32 J = 0; J <= 2 * Rows; ++J)
	{
		const FSection S(DistanceUpValley(J));
		const int32 Steps = FMath::Abs(S.Y) <= 80.f ? 36 : 5;
		const int32 Start = Vertices.Num();
		for (int32 I = 0; I <= Steps; ++I)
		{
			const float X = S.North + 104.f * I / Steps;
			const float Z = Approach(X, S.Y, S.North);
			const float Radius = FMath::Sqrt(X * X + S.Y * S.Y);
			const float Edge = FMath::Abs(S.Y + 2.8f * Noise(.081f * X, .1f));
			const float Path = 1.f - FMath::SmoothStep(2.f, 6.f, Edge);
			const float Grain = .5f + .43f * Noise(.41f * X, .36f * S.Y) + .36f * Noise(.172f * X, .109f * S.Y);
			const FLinearColor Duff = FMath::Lerp(FLinearColor(.042f,.044f,.017f), FLinearColor(.168f,.124f,.076f), Grain);
			const FLinearColor Soil = FMath::Lerp(Duff, FLinearColor(.231f,.194f,.158f), Path);
			const float Cover = FMath::SmoothStep(13.f, 77.f, Radius);
			GroundMesh.Point(FVector(X, S.Y, Z) * Scale, FMath::Lerp(Soil, S.Soil(X), Cover));
		}

		// Once the walking grid ends, join its 36 intervals directly to
		// five on the next hillside row. Share the entire transition edge.
		int32 A = Start - PreviousSteps - 1, B = Start;
		const int32 End = Start + Steps;
		while (J && (A < Start - 1 || B < End))
		{
			const bool Advance = (Start - 1 - A) * Steps > (End - B) * PreviousSteps;
			const int32 C = Advance ? A + 1 : B + 1;
			GroundMesh.Triangle(A, B, C);
			const FVector P = Vertices[A].Position / Scale;
			const FVector U = Vertices[B].Position / Scale - P, V = Vertices[C].Position / Scale - P;
			const float Area = .5 * (V ^ U).Z;
			const float Density = 126.f + .00019f * P.SizeSquared2D();
			const int32 Count = FMath::Min(6, int32(Area / Density + Random.FRand()));
			for (int32 K = 0; K < Count; ++K)
			{
				const float R = FMath::Sqrt(Random.FRand()), T = Random.FRand();
				const FVector Root = P + U * (R * T) + V * (R * (1.f - T));
				const float D = Root.Size2D();
				if (D > 80.f && D < 3600.f && Root.X < S.North + 71.f)
					Stand(Woods, Random, Root, Random.FRandRange(21.f, 37.f), false);
			}
			if (Advance) A = C;
			else B = C;
		}
		PreviousSteps = Steps;
	}
}

void Talus(FSurface& Rock, FRandomStream& Random, const FVector& P, float Size)
{
	const float Angle = Random.FRandRange(0.f, UE_TWO_PI);
	const float Lean = Random.FRandRange(-.35f, .35f);
	const float Tall = Random.FRandRange(.59f, 1.24f);
	const FLinearColor Color = FLinearColor(.274f,.26f,.239f) * Random.FRandRange(.62f, 1.18f);
	Rock.Grid(7, 3, [&](int32 I, int32 J)
	{
		const float A = Angle + (I % 7) * UE_TWO_PI / 7.f;
		const float U = FMath::Cos(A), V = FMath::Sin(A);
		const float ScaleXY = J == 3 ? 0.f : J == 2 ? .77f : 1.f;
		const float Width = ScaleXY * (1.f + .29f * Noise(3.2f * U + Angle, 1.5f * V + .77f * J));
		const float Z = J == 0 ? -.75f : J == 1 ? .07f : J == 2 ? .71f : .89f;
		const FVector Q(U * Width + Lean * Z, .83f * V * Width, Z * Tall + Lean * V * Width);
		Rock.Point(P + Q * Size, Color * (.43f + .21f * J));
	}, true);
}

void Understory(FSurface& GroundMesh, FSurface& Rock, FProcMeshSection& Plants, FProcMeshSection& Woods, FCragWalk& WalkMap)
{
	using namespace ClimbForest;
	FRandomStream Random(1723);
	auto Foot = [&](float X, float Y)
	{
		FVector P(X * Scale, Y * Scale, 0.);
		double Z;
		P.Z = WalkMap.Height(GroundMesh.Section, FCragWalk::Valley, P, Z)
			? Z : Scale * Approach(X, Y, -80.f);
		return P;
	};

	// Open a window south through the trees. Ponderosas on either side of
	// the apron are tall enough to reach the lower half of the first pitch.
	for (int32 Side : {-1, 1})
	{
		for (int32 J = 0; J < 35; ++J)
		{
			const float X = Random.FRandRange(-66.f, -9.f);
			const float Y = Side * Random.FRandRange(9.f, 74.f);
			const FVector P = Foot(X, Y);
			const float Tall = Random.FRandRange(13.f, 33.f);
			const bool bNear = P.SizeSquared2D() < FMath::Square(2900.);
			const int32 Detail = bNear ? 2 : P.SizeSquared2D() < FMath::Square(5700.) ? 1 : 0;
			const bool bOak = J % 7 == 4;
			Add(bNear ? Plants : Woods, Random, bOak ? EPlant::Birch : EPlant::Pine,
				P, Tall * Scale * (bOak ? .47f : 1.f), Detail);
			WalkMap.Block(P, 26.f + 1.42f * Tall);
		}

		for (int32 J = 0; J < 63; ++J)
		{
			const float X = Random.FRandRange(-48.f, -7.f);
			const float Y = Side * Random.FRandRange(4.f, 55.f);
			const float Size = 24.f + 221.f * FMath::Square(Random.FRand());
			const FVector P = Foot(X, Y);
			Talus(Rock, Random, P, Size);
			WalkMap.Block(P, Size * .84f + 19.f);
		}

		for (int32 J = 0; J < 59; ++J)
		{
			const float X = Random.FRandRange(-23.f, -6.9f);
			const float Y = Side * Random.FRandRange(2.4f, 24.f);
			const FVector P = Foot(X, Y);
			if (J % 3 == 0)
				Add(Plants, Random, EPlant::Juniper, P, Random.FRandRange(55.f, 167.f), 1);
			for (int32 K = 0; K < 6; ++K)
			{
				const FVector Q = Foot(X + Random.FRandRange(-.74f,.74f), Y + Random.FRandRange(-.63f,.63f));
				Add(Plants, Random, K == 0 ? EPlant::Fern : EPlant::Grass, Q, Random.FRandRange(17.f, 52.f), 0);
			}
		}
	}
}

// Grey plutonic rock with long iron-stained streaks, cooler recesses and
// deep, tree-filled seams. Surface detail at hand scale is in the material.
FLinearColor Stone(float U, float V, float Key, float Light)
{
	const float Plume = Noise(.021f * U + .0021f * V, .003f * V + Key);
	const float Stain = Noise(.056f * U + .0041f * V + .35f * Plume, .006f * V + Key);
	const float Break = Noise(.013f * U, .032f * V + Key);
	const float Vein = FMath::SmoothStep(.11f, .54f, Stain + .64f * Plume + .34f * Break);
	const float Wash = FMath::SmoothStep(-.2f, .51f, Noise(U * .0073f, Key + .0027f * V));
	const FLinearColor Granite = FMath::Lerp(FLinearColor(.312f,.33f,.361f), FLinearColor(.476f,.418f,.353f), Wash);
	const FLinearColor Diorite(.076f, .073f, .078f);
	return FMath::Lerp(Granite, Diorite, Vein * .83f) * ((1.f + .34f * Break + .2f * Plume) * Light);
}

// Sample the surface of each forested triangle by horizontal area. Planting
// at grid vertices would produce rows of trees along each contour, and
// leave large gaps wherever the ridge mesh gets coarser.
struct FWoodland
{
	FSurface& Rock;
	int32 First, BeginIndex;
	TArray<float> Cover;

	explicit FWoodland(FSurface& Surface) : Rock(Surface), First(Surface.Section.ProcVertexBuffer.Num()),
		BeginIndex(Surface.Section.ProcIndexBuffer.Num()) {}

	void Point(const FVector& P, FLinearColor Hue, float Density)
	{
		const float Shade = Noise(.016f * P.X, .013f * P.Y) + .43f * Noise(.051f * P.Y, .027f * P.Z);
		const FLinearColor Pine = FMath::Lerp(FLinearColor(.008f,.018f,.013f), FLinearColor(.057f,.079f,.031f),
			FMath::Clamp(.48f + Shade, 0.f, 1.f));
		Rock.Point(P * Scale, FMath::Lerp(Hue, Pine, Density));
		Cover.Add(Density);
	}

	void Plant(FProcMeshSection& Woods, FRandomStream& Random) const
	{
		const auto& Triangles = Rock.Section.ProcIndexBuffer;
		const auto& V = Rock.Section.ProcVertexBuffer;
		for (int32 I = BeginIndex; I < Triangles.Num(); I += 3)
		{
			const int32 A = Triangles[I], B = Triangles[I + 1], C = Triangles[I + 2];
			const float Weight = (Cover[A - First] + Cover[B - First] + Cover[C - First]) / 3.f;
			if (Weight < .1f) continue;
			const FVector P = V[A].Position / Scale;
			const FVector U = V[B].Position / Scale - P, W = V[C].Position / Scale - P;
			const FVector N = W ^ U;
			const float D2 = P.SizeSquared2D();
			if (N.Z < .33 * N.Size() || D2 < 141.f * 141.f || D2 > 6500.f * 6500.f) continue;
			// Skip the portion of the north apron behind the Captain Rock
			// massif and the floor buried inside the Cathedral buttresses.
			// Their crowns are supplied by the actual summit meshes.
			const double Across = FMath::Abs(P.Y);
			if (P.X > 115. + .87 * Across && P.Z < 840.) continue;
			if (P.X < -1430. && Across < 515. && P.Z < 302.) continue;
			// A sloping apron occupies more of the view than its footprint.
			// Keep it dense below the cliffs, thinning into the upper forest.
			const float Low = 1.f - FMath::SmoothStep(126.f, 346.f, float(P.Z));
			const float Far = FMath::SmoothStep(2300.f * 2300.f, 4300.f * 4300.f, D2);
			const float Area = 183.f + (.000183f + .00023f * Far) * D2;
			const float Density = Weight * (1.f + .94f * Low);
			const float Patch = .5 * FMath::Lerp(N.Z, N.Size(), .63f * Low);
			const int32 Count = FMath::Min(13, int32(Patch * Density / Area + Random.FRand()));
			for (int32 K = 0; K < Count; ++K)
			{
				const float R = FMath::Sqrt(Random.FRand()), T = Random.FRand();
				const FVector Root = P + U * (R * T) + W * (R * (1.f - T));
				const float Size = Random.FRandRange(14.f, 35.f) * (.54f + .49f * Weight + .19f * Low);
				Stand(Woods, Random, Root, Size, false);
			}
		}
	}
};

// The south wall breaks into hanging valleys between granite shoulders.
// Distort each cross section along the valley as it rises, to keep a
// gully at the foot from extruding in a straight line to the skyline.
void Rim(FSurface& Rock, FProcMeshSection& Woods, int32 Side)
{
	const bool bSouth = Side < 0;
	const float Key = bSouth ? 9.73f : 16.25f;
	FRandomStream Random(bSouth ? 1453 : 973);
	constexpr int32 BrowRow = 30, BackRows = 14;
	FWoodland RimForest(Rock);
	FSection S(0.f);
	float Heel = 0.f, Bed = 0.f;
	Rock.Grid(BrowRow + BackRows, 2 * Rows, [&](int32 I, int32 J)
	{
		if (!I)
		{
			S = FSection(DistanceUpValley(J));
			Heel = bSouth ? S.South : S.North + 104.f;
			Bed = bSouth ? S.FloorZ(Heel) : Approach(Heel, S.Y, S.North);
		}
		const float T = FMath::Min(1.f, float(I) / BrowRow);
		const float B = FMath::Max(0.f, float(I - BrowRow) / BackRows);
		const float Rise = FMath::SmoothStep(0.f, .59f, T);
		const float Y = S.Y + Rise * (137.f * Noise(.00167f * S.Y, Key + T + 4.1f * B)
			+ 34.f * Noise(.0041f * S.Y, 1.94f * T + Key * .4f + 6.f * B));
		const float Fold = Noise(.00067f * Y, Key);
		const float Ridge = Noise(.0024f * Y + .28f * B, Key + .67f * T + 1.73f * B);
		const float Channel = Noise(.0047f * Y + .53f * T, Key + .92f * T + 4.13f * B);
		const float Rib = Noise(.011f * Y - .56f * T + .34f * Channel, Key + 2.71f * T + 7.3f * B);
		const float Split = Noise(.028f * Y + .21f * Rib + .32f * T, Key + 3.91f * T + 9.3f * B);
		const float Gully = FMath::SmoothStep(.04f, .52f, Channel + .46f * Rib + .21f * Split);
		const float Pass = bSouth ? Crag::Span(Y, -1120.f, 890.f, 650.f) : Crag::Span(Y, 1550.f, 2230.f, 570.f);
		float Height = 846.f + 323.f * Fold + 148.f * Ridge - (bSouth ? 327.f : 221.f) * Pass;
		float Setback = 632.f + 158.f * Ridge + 230.f * Fold;
		if (bSouth)
		{
			Setback += 919.f * Pass + 561.f * Crag::Span(Y, -1460.f, -1188.f, 370.f);
			Height += 212.f * Crag::Span(Y, 2330.f, 2860.f, 590.f);
		}
		else
		{
			Height = FMath::Lerp(Height, 641.f, Crag::Span(Y,-780.f,780.f,470.f));
			Setback += 464.f * Crag::Span(Y, -900.f, 810.f, 540.f);
		}

		const float Toe = .32f + .13f * Channel + .07f * Ridge;
		const float Shoulder = .71f + .13f * Ridge - .08f * Rib;
		const float Slope = .32f * T + .43f * FMath::SmoothStep(0.f, Toe, T)
			+ .25f * FMath::SmoothStep(Shoulder, 1.f, T);
		const float Upland = 1820.f * B + 566.f * B * B;
		const float Relief = 102.f * Channel + 48.f * Rib + 14.f * Split + 83.f * Gully;
		const float Axis = -615.f + .105f * Y * FMath::SmoothStep(900.f, 5200.f, Y)
			+ .33f * FMath::Min(Y + 1060.f, 0.f);
		const float Foot = FMath::Lerp(Heel, Axis + (bSouth ? -417.f : 981.f), bSouth ? Rise : .64f * Rise);
		const float X = Foot + Side * (Slope * Setback + FMath::SmoothStep(0.f,.37f,T) * Relief + Upland);
		const float Shelf = Noise(.0014f * X, .00171f * Y + Key);
		const float Terrace = Noise(.0041f * X, .0037f * Y + .34f * Shelf);
		const float Weather = Noise(.0081f * X, .0077f * Y);
		const float Elevation = .36f + .64f * FMath::SmoothStep(.69f, 1.27f, T + B);
		const float Z = FMath::Lerp(Bed, Height, T) - T * (56.f * Channel + 31.f * Rib + 105.f * Gully)
			+ T * Elevation * (255.f * Shelf + 93.f * Terrace + 35.f * Weather)
			+ B * (156.f + 191.f * Fold + (bSouth ? 239.f : 31.f) * Pass);

		const float Low = 1.f - FMath::SmoothStep(Toe - .09f, Toe + .1f, T);
		const float High = FMath::SmoothStep(Shoulder + .05f, 1.08f, T + 1.4f * B);
		const float Patches = .39f * Terrace + .26f * Weather + .21f * Split + .47f * Gully;
		const float WoodsWeight = FMath::SmoothStep(.14f, .88f, Low + High + Patches
			+ (bSouth ? .63f : .07f) * Pass + .12f * Ridge);
		const float Light = (.74f - .36f * Gully + .16f * Ridge) * (.46f + .54f * FMath::SmoothStep(11.f, 312.f, Z));
		const FLinearColor Face = Stone(Y + .27f * X, Z - .26f * X, Key, Light);
		RimForest.Point({X,Y,Z}, Face, WoodsWeight);
	}, !bSouth);
	RimForest.Plant(Woods, Random);
}

// Sculpt overlapping buttresses instead of extracting the landmarks from
// the valley heightfield. Separate flanks give the Spires, the Gunsight
// and the gaps between the Three Brothers real depth in stereo.
struct FButtress
{
	float X, Y, Top;
	float Depth, Width, Turn;
	float LeanX, LeanY;
	float Brow, Fall;
};

void Tower(FSurface& Rock, FProcMeshSection& Woods, const FButtress& B)
{
	const float Key = .012f * B.Y + .0021f * B.X;
	FRandomStream Random(FMath::RoundToInt(Key * 1345.f));
	const float Cos = FMath::Cos(B.Turn), Sin = FMath::Sin(B.Turn);
	const bool bDistant = FMath::Abs(B.Y) > 2500.f, bSpire = B.Width < 135.f;
	const int32 Sides = bDistant ? 40 : bSpire ? 38 : 76;
	const int32 Levels = bDistant ? 22 : bSpire ? 34 : 36;
	const int32 Body = Levels - Levels / 4;
	FWoodland Conifers(Rock);
	Rock.Grid(Sides, Levels, [&](int32 I, int32 J)
	{
		const float A = (I % Sides) * UE_TWO_PI / Sides;
		const float U = FMath::Cos(A), V = FMath::Sin(A);
		// Project rays onto rounded rectangular cross sections. Even spacing
		// across the middle of a slab leaves room for joints and ribs.
		const float Edge = 1.f / FMath::Sqrt(FMath::Sqrt(FMath::Square(U * U) + FMath::Square(V * V)));
		const float X = U * Edge, Y = V * Edge;
		const float Arc = FMath::Max(0.f, float(J - Body) / (Levels - Body)) * UE_HALF_PI;
		const float T = (1.f - B.Brow) * FMath::Min(1.f, float(J) / Body) + B.Brow * FMath::Sin(Arc);
		const float Cap = J == Levels ? 0.f : FMath::Cos(Arc);

		const float Rib = Noise(1.91f * X + .42f * T, 2.08f * Y + .26f * T + Key);
		const float Joint = Noise(4.26f * X - .31f * T, 4.77f * Y + Key + .67f * T);
		const float Chimney = FMath::SmoothStep(.17f, .51f, Joint - .28f * Rib);
		const float Rift = 1.f - FMath::SmoothStep(.007f, .093f, FMath::Abs(Y + .14f * T + .26f * Rib + .37f));
		const float Terrace = Noise(1.12f * X + 1.52f * Y, 4.13f * T - .38f * Y + Key);
		const float Shelf = FMath::SmoothStep(.11f, .29f, Terrace + .23f * Rib);
		const float Flare = 1.f - FMath::SmoothStep(.09f, .43f + .17f * Rib, T);
		const float Step = bSpire ? FMath::SmoothStep(.59f, .7f, T + .12f * Y + .14f * Rib) : 0.f;
		const float Face = .99f - .17f * T + (bSpire ? .67f : .32f) * Flare
			+ .16f * Rib - .091f * Chimney + .029f * Joint + .051f * Shelf - .061f * Rift - .24f * Step;
		const float Radius = Cap * Face;
		const float Along = Radius * (B.Depth * Cos * X - B.Width * Sin * Y);
		const float Across = Radius * (B.Depth * Sin * X + B.Width * Cos * Y);

		// Offset the high point and let one end of the brow run down into
		// the saddle. The near wall of the buttress stays almost vertical.
		const float Drop = FMath::Max(0.f, B.Fall * Y + .1f * X + .076f * Rib - .022f)
			+ .028f * Chimney + .029f * (1.f - Shelf);
		const float Rise = FMath::Lerp(-78.f, B.Top, T) - B.Top * T * Cap * Drop;
		const FVector P(B.X + T * B.LeanX + Along, B.Y + T * B.LeanY + Across,
			Rise + Radius * (6.f * Rib + 4.f * Terrace - 2.f * Chimney));
		const float Light = (.86f - .41f * Chimney + .21f * Terrace + .24f * Rib) * (1.f - .58f * Rift)
			* (.43f + .57f * FMath::SmoothStep(23.f, 282.f, float(P.Z)));
		const float Low = 1.f - FMath::SmoothStep(.16f, .44f, T);
		const float Top = FMath::SmoothStep(.62f, .94f, T) * (bSpire ? .15f : .55f);
		const float Forest = FMath::SmoothStep(.23f, .94f, Low + Top + .48f * Chimney + .26f * Shelf
			+ .38f * Noise(.015f * P.X, .013f * P.Y + .0031f * P.Z));
		Conifers.Point(P, Stone(Across + .68f * Along, P.Z, Key, Light), Forest);
	}, true);
	Conifers.Plant(Woods, Random);
}

void Landmarks(FSurface& Rock, FProcMeshSection& Woods)
{
	constexpr FButtress Outcrops[] = {
		// Lower, Middle and Higher Cathedral Rocks. The narrow dark
		// corridors are the Gunsight and the Cathedral Chimney.
		{-1338,-592,435, 311,236, .19f, -109, 72,.19f,-.41f},
		{-1513,-122,731, 439,311,-.14f,  -76, 48,.14f,-.18f},
		{-1728, 356,808, 408,256,-.42f, -148, 33,.17f, .39f},
		// The Higher and Lower Cathedral Spires and their broken pedestal.
		{-1596, 644,324, 331,284, .35f,  -73, 21,.25f, .36f},
		{-1393, 596,606, 108, 77,-.34f,  -29,-18,.08f,-.11f},
		{-1338, 756,492,  85, 68, .39f,  -29, 10,.21f, .26f},
		// Leaning Tower, the shoulders below Taft Point, Sentinel Rock.
		{-1660,-1900,523, 252,188, .36f,  48, 37,.21f, .23f},
		{-1704, 1920,716, 438,349,-.25f, -90, 72,.31f,-.42f},
		{-1528, 2640,944, 487,420, .18f,-178, 61,.19f, .21f},
		{ -976, 3638,838, 322,174, .74f, -62,119,.21f,-.26f},
		// Three Brothers rise by degrees away from the floor on the north.
		{ 676,1608,523, 353,244, .13f, 141,-15,.21f, .32f},
		{ 992,1773,766, 469,321, .44f, 201, 49,.19f, .37f},
		{1344,1959,1047,529,356, .28f, 180, 51,.17f, .39f},
		// Upland forms framing the view into Tenaya Canyon.
		{ 1491,4530,1169, 674,563, .13f, 196,112,.35f, .29f},
		{ 1755,6780,1283, 821,879, .24f, 144,133,.43f,-.14f},
		{-1338,5232, 891, 768,882,-.26f,-132,107,.36f,-.23f}
	};
	for (const FButtress& B : Outcrops) Tower(Rock, Woods, B);
}

// The dome terminates at the northwest wall. Sweep the rounded back to
// a finite ridge, with the wall on a nearly vertical plane all the way
// up to the lip. The two patches meet with a hard, irregular crease.
void HalfDome(FSurface& Rock)
{
	const FVector Centre(396., 8370., 0.);
	const FVector North(.9165, -.4, 0.), Across(.4, .9165, 0.);
	constexpr int32 Levels = 28;
	for (bool bCut : {false,true})
	{
		const int32 Segments = bCut ? 31 : 48;
		Rock.Grid(Segments, Levels, [&](int32 I, int32 J)
		{
			const float U = float(I) / Segments;
			const float Arc = UE_HALF_PI * FMath::Max(0.f, (J - 8) / 20.f);
			const float T = .412f * FMath::Min(1.f, J / 8.f) + .588f * FMath::Sin(Arc);
			const float Radius = J == Levels ? 0.f : FMath::Cos(Arc);
			const float K = bCut ? 2.f * U - 1.f : FMath::Cos(UE_PI * U);
			const float V = K * (.48f + .52f * Radius);
			const float Flank = Noise(3.21f * V + .38f * T, 1.41f * T);
			const float Joint = Noise(7.43f * V - .53f * T, 1.87f * T);
			const float Stain = FMath::SmoothStep(.11f, .52f, Joint - .34f * Flank);
			const float Seam = 81.f * (1.f - T) + 71.f * Flank + 28.f * Joint;
			const float Shell = bCut ? 0.f : Radius * FMath::Sin(UE_PI * U) * (1510.f + 116.f * Flank);
			const float Z = FMath::Lerp(-56.f, 1459.f, T) + T * (74.f * V - 195.f * V * V + 12.f * Joint);
			const FVector P = Centre + (Seam - Shell) * North + 1080.f * V * Across + FVector::UpVector * Z;
			const float Light = bCut ? .56f + .32f * Flank - .28f * Stain : 1.04f + .14f * Flank;
			Rock.Point(P * Scale, Stone(V * 711.f, Z, 3.34f, Light));
		}, true);
	}
}

// A free fall from the hanging valley west of Lower Cathedral Rock.
// Several thin strands leave the same lip and spread in the wind.
void Bridalveil(FSurface& Rock, FSurface& Water, FProcMeshSection& Woods)
{
	const FVector Crest(-1376., -1390., 237.);
	const FVector Out(.72, .694, 0.), Across(.694, -.72, 0.);
	FRandomStream Random(10855);
	FWoodland Ravine(Rock);
	Rock.Grid(64, 28, [&](int32 I, int32 J)
	{
		const float W = (I - 32.f) / 32.f;
		const float T = FMath::Min(1.f, J / 18.f);
		const float Back = FMath::Max(0.f, (J - 18) / 10.f);
		const float Shoulder = FMath::SmoothStep(.044f, .42f, FMath::Abs(W));
		const float Ribs = Noise(6.5f * W, .54f * T + .916f + 2.73f * Back);
		const float Streak = Noise(15.7f * W + .21f * T, 2.17f * T + 4.12f * Back);
		const float X = -37.f * (1.f - FMath::Pow(T, 12.f)) - 479.f * Back
			+ Shoulder * (75.f * Ribs + 41.f * Streak) - 370.f * FMath::Pow(FMath::Abs(W), 4.f);
		const float Z = (T - 1.f) * 308.f + Shoulder * T * (87.f + 42.f * Ribs + 24.f * Streak)
			+ Back * (64.f + 74.f * Ribs + 37.f * Streak);
		const FVector P = Crest + X * Out + 430.f * W * Across + FVector::UpVector * Z;
		const float Wet = 1.f - FMath::SmoothStep(.03f, .19f, FMath::Abs(W));
		const float Forest = FMath::SmoothStep(.09f, .69f, Back + .36f * Ribs + .46f * Streak)
			+ 1.f - FMath::SmoothStep(.31f, .58f, T);
		const FLinearColor Hue = Stone(W * 420.f, P.Z, 7.12f, (.81f - .6f * Wet) * (1.f + .46f * Ribs));
		Ravine.Point(P, Hue, FMath::Min(1.f, Forest));
	});
	Ravine.Plant(Woods, Random);
	for (int32 Ribbon = -3; Ribbon <= 3; ++Ribbon)
	{
		const float Width = Random.FRandRange(.76f, 1.37f);
		Water.Grid(2, 36, [&](int32 I, int32 J)
		{
			const float T = J / 36.f;
			const float Spray = Noise(.7f * Ribbon, 9.11f * T);
			const float Bend = 14.f * T * T + 2.7f * T * Spray;
			const float X = .17f + 36.f * FMath::Sqrt(T) + 2.2f * Ribbon * T;
			const float Y = (1.8f + 5.3f * T * T) * (Ribbon + Width * (I - 1)) + Bend;
			const FVector P = Crest + X * Out + Y * Across - FVector::UpVector * (248.f * T);
			const float Bright = (.92f + .27f * Spray) * (1.f - .094f * FMath::Abs(Ribbon));
			Water.Point(P * Scale, FLinearColor(.94f,.971f,1.f) * (Bright * (I == 1 ? 1.f : .76f)));
		}, true);
	}
}

// Two more ridgelines beyond the rim. Keep the notch in the east low
// enough that the fractured face of Half Dome reads against the sky.
void HighSierra(FSurface& GroundMesh)
{
	constexpr int32 Segments = 393;
	GroundMesh.Grid(Segments, 18, [&](int32 I, int32 J)
	{
		const float A = (I % Segments) * UE_TWO_PI / Segments;
		const float X = FMath::Cos(A), Y = FMath::Sin(A);
		const float Pass = FMath::Pow(FMath::Abs(Y), 9.f);
		const float Key = .71f + .131f * J;
		const float Mass = Noise(3.14f * X + Key, 3.04f * Y);
		const float Fold = Noise(12.1f * X - .37f * Key, 13.72f * Y + Key);
		const float Cleave = Noise(31.3f * X + .31f * J, 24.7f * Y - .24f * J);
		const float Crest = Noise(83.1f * X + .22f * J, 65.2f * Y + Key);
		const float Hills = 297.f * Mass + 205.f * Fold + 137.f * Cleave + 55.f * Crest;
		const float Near = FMath::SmoothStep(0.f, 5.f, float(J));
		const float Far = FMath::SmoothStep(6.f, 14.f, float(J));
		const float Notch = 859.f * Pass + 134.f * FMath::Pow(FMath::Abs(Y), 127.f);
		const float Z = FMath::Lerp(-1150.f, 1104.f - Notch, Near) + (1.f + Far) * Hills
			+ 748.f * Far - 410.f * Crag::Span(float(J), 8.f, 10.f, 2.91f);
		const float R = 1930.f + J * 622.f + 453.f * Fold
			+ 1910.f * Pass * (1.f - FMath::SmoothStep(5.f, 12.f, float(J)));
		const float Shade = .72f + .31f * Fold + .36f * Cleave + .24f * Crest;
		const FLinearColor Trees(.018f, .036f, .023f);
		const FLinearColor Granite(.172f, .194f, .236f);
		const FLinearColor Color = FMath::Lerp(Trees, Granite, FMath::SmoothStep(992.f, 1880.f, Z + 253.f * Crest));
		GroundMesh.Point(FVector(X * R,Y * R,Z) * Scale, Color * Shade);
	});
}
}

float Ground(float X, float Y)
{
	const Canyon::FSection S(Y / Canyon::Scale);
	const float Across = X / Canyon::Scale;
	const float Z = Across < S.North ? S.FloorZ(Across) : Canyon::Approach(Across, S.Y, S.North);
	return Z * Canyon::Scale;
}

void BuildValley(UProceduralMeshComponent* Landscape, UProceduralMeshComponent* Foliage,
	UMaterialInterface* TerrainMaterial, UMaterialInterface* GraniteMaterial, FCragWalk& WalkMap)
{
	using namespace Canyon;
	FSurface Terrain, Rock;
	FProcMeshSection Plants, Woods;
	ValleyFloor(Terrain, Woods);
	Footpath(Terrain, Woods);
	WalkMap.Index(Terrain.Section, FCragWalk::Valley);
	Understory(Terrain, Rock, Plants, Woods, WalkMap);
	WalkMap.Index(Rock.Section, FCragWalk::Hills);
	Crossing(Terrain);
	for (int32 Side : {-1,1}) Rim(Rock, Woods, Side);
	Landmarks(Rock, Woods);
	Bridalveil(Rock, Terrain, Woods);
	HalfDome(Rock);
	HighSierra(Terrain);
	Terrain.Upload(Landscape, TerrainMaterial);
	Rock.Upload(Landscape, GraniteMaterial, 1);
	Landscape->SetMaterial(2, Foliage->GetMaterial(0));
	Landscape->SetProcMeshSection(2, Woods);
	Foliage->SetProcMeshSection(0, Plants);
}
}
