#include "IndianCreek.h"
#include "ClimbForest.h"
#include "CragSurface.h"

namespace IndianCreek
{
using Crag::FSurface;
using Crag::Noise;

// Keep the approach clear and level. The talus drops to a sandy wash, then
// climbs out of the creek bed toward the mesas on the far side of the canyon.
static float Wash(float Y)
{
	return -10100.f + 1870.f * FMath::Sin(.00037f * Y + .8f)
		+ 1300.f * Noise(.00032f * Y, 6.7f) + 340.f * Noise(.00085f * Y, .8f);
}

static float Sand(float X, float Y)
{
	const float Creek = Wash(Y);
	const float Out = FMath::Max(-X, FMath::Abs(Y) * .37f);
	const float Bank = FMath::SmoothStep(1280.f, 7400.f, Out);
	const float Fan = FMath::SmoothStep(1280.f, 3700.f, Out);
	const float Bed = FMath::SmoothStep(135.f, 2090.f, FMath::Abs(X - Creek));
	const float Gully = Noise(.00018f * X + 1.4f, .00042f * Y);
	const float Spur = FMath::SmoothStep(.03f, .48f, Gully) * Crag::Span(Out, 2800.f, 5000.f, 1530.f);
	return Bank * (-1810.f + 175.f * Bed + 560.f * FMath::SmoothStep(7110.f, 34000.f, Creek - X))
		+ Fan * Bed * (478.f * Spur + 340.f * Noise(.00017f * X, .00012f * Y)
			+ 102.f * Noise(.00052f * X, .00066f * Y) + 33.f * Noise(.0024f * X, .0031f * Y));
}

static float Offset(int32 I)
{
	const float N = FMath::Abs(I);
	const float D = N <= 40.f ? N * 72.f : N <= 70.f ? 2880.f + (N - 40.f) * 300.f
		: 11880.f * FMath::Pow(1.194f, N - 70.f);
	return I >= 0 ? D : -D;
}

// The distant canyon rim. Keep the top almost level across the valley
// and let the big irregularities run along the base of the cliff.
static void Mesa(FSurface& Shape, FRandomStream& Rand, FVector Base, float RX, float RY, float Height)
{
	struct FBed { float Elevation, Size, Light; };
	static const FBed Strata[] = {
		{0.f,1.68f,.61f}, {.19f,1.39f,1.3f}, {.27f,1.27f,.96f}, {.31f,1.12f,.58f},
		{.36f,1.1f,.98f}, {.41f,1.09f,.72f}, {.47f,1.07f,1.13f}, {.49f,1.01f,.69f},
		{.508f,1.015f,1.27f}, {.56f,.92f,.61f}, {.619f,.88f,.83f}, {.66f,.85f,.63f},
		{.68f,.855f,.92f}, {.79f,.84f,1.09f}, {.89f,.82f,.86f}, {.924f,.80f,.53f},
		{.932f,.84f,1.18f}, {.973f,.83f,1.27f}, {1.f,.795f,1.53f}, {1.f,.04f,1.25f}
	};
	const float Distance = Base.Size2D();
	const int32 Sectors = Distance > 57000.f ? 44 : 84;
	const float Seed = Rand.FRandRange(0.f, 30.f);
	const float Haze = FMath::SmoothStep(11500.f, 83000.f, Distance) * .8f;
	Shape.Grid(Sectors, UE_ARRAY_COUNT(Strata) - 1, [&](int32 I, int32 J)
	{
		const float A = (I % Sectors) * (2.f * PI / Sectors);
		const float C = FMath::Cos(A), S = FMath::Sin(A);
		const auto& B = Strata[J];
		const float Fold = Noise(2.42f * C + Seed, 2.42f * S);
		const float Cut = Noise(8.7f * C + Seed, 8.7f * S);
		const float Flute = FMath::SmoothStep(-.28f, .27f, Cut + .41f * Fold);
		const float Break = Noise(Seed + J * .81f, float(I % Sectors) * .87f);
		const float Face = FMath::SmoothStep(.13f, .51f, B.Elevation);
		const float Erosion = .31f * Fold + .17f * (Flute - .5f) + .049f * Break;
		const float R = B.Size * (1.f + Erosion * (.41f + .59f * Face))
			/ FMath::Pow(FMath::Square(C*C) + FMath::Square(S*S), .25f);
		const float Dip = .061f * Noise(C + Seed, S) + .024f * Cut + .018f * S;
		const float Z = Height * (B.Elevation + Dip + .005f * Break);
		const float Iron = FMath::SmoothStep(-.26f, .37f, Cut - Fold + Break * .47f);
		const auto Rock = FMath::Lerp(FLinearColor(.239f,.064f,.045f), FLinearColor(.431f,.139f,.083f), Iron);
		const float Light = B.Light * (.65f + .52f * Flute + .26f * Break);
		const auto Hue = FMath::Lerp(Rock * Light, FLinearColor(.364f,.287f,.329f), Haze);
		Shape.Point(Base + FVector(C * RX * R, S * RY * R, Z), Hue);
	}, true);
	const int32 End = Shape.Section.ProcVertexBuffer.Num() - 1;
	for (int32 I = 1; I < Sectors - 1; ++I) Shape.Triangle(End, End - I, End - I - 1);
}

// A talus cone supports each isolated needle. The nearer buttresses use
// the same jointed plan with a wider cap and an almost vertical foot.
// Duplicate the vertices at changes in bedding to keep the strata angular.
static void Buttress(FSurface& Shape, FRandomStream& Rand, FVector Base, float RX, float RY, float Height,
	float Turn, bool bNeedle = false)
{
	struct FBed { float Z, Scale, Light; };
	static constexpr FBed Tower[] = {
		{0,1.22f,.65f},{.21f,.85f,.95f},{.232f,.83f,.57f},{.25f,.76f,1.25f},
		{.31f,.70f,.84f},{.415f,.51f,1.07f},{.433f,.51f,.69f},{.449f,.43f,1.15f},
		{.505f,.37f,.87f},{.58f,.235f,1.25f},{.605f,.198f,.61f},{.641f,.192f,.89f},
		{.654f,.16f,1.09f},{.717f,.136f,.74f},{.937f,.129f,.95f},{.956f,.113f,.63f},
		{.962f,.121f,1.07f},{.983f,.119f,1.46f},{1,.085f,1.22f}
	};
	static constexpr FBed Wall[] = {
		{0,1.24f,.39f},{.155f,1.055f,1.26f},{.215f,1.006f,.55f},{.236f,1.028f,1.04f},
		{.274f,1.016f,.89f},{.299f,.949f,1.29f},{.38f,.933f,.73f},{.712f,.87f,1.13f},
		{.871f,.856f,.91f},{.917f,.819f,.51f},{.932f,.878f,1.14f},{.967f,.874f,1.33f},{1,.8f,1.28f}
	};
	const TConstArrayView<FBed> BedsOnFace = bNeedle ? MakeArrayView(Tower) : MakeArrayView(Wall);
	static const FVector2f Plan[] = {
		{1.f,-.62f}, {1.f,.31f}, {.87f,.34f}, {.82f,.86f}, {.46f,1.f}, {-.42f,.92f},
		{-.93f,.68f}, {-1.f,.32f}, {-.78f,.21f}, {-.76f,-.45f}, {-.92f,-.76f},
		{-.35f,-.96f}, {.55f,-1.f}, {.61f,-.76f}
	};
	constexpr int32 Sides = UE_ARRAY_COUNT(Plan);
	const FVector Forward(FMath::Cos(Turn), FMath::Sin(Turn), 0.);
	const FVector Across(-Forward.Y, Forward.X, 0.);
	const float Dip = Rand.FRandRange(-.038f,.04f);
	const float Seed = Rand.FRandRange(1.f, 40.f);
	const float Haze = FMath::SmoothStep(12000.f, 59000.f, float(Base.Size2D())) * .53f;
	auto PointAt = [&](int32 I, int32 J)
	{
		const FVector2f P = Plan[I];
		const FBed& B = BedsOnFace[J];
		const float Ridge = .12f * Noise(Seed, .712f * I);
		const float Cut = Noise(Seed + J * .618f, I * .62f);
		const float Radius = B.Scale * (1.f + Ridge + .041f * Cut);
		const float Z = B.Z + Dip * P.Y + .016f * P.X + .009f * Cut;
		return Base + Forward * (RX * Radius * P.X) + Across * (RY * Radius * P.Y) + FVector(0.,0.,Height * Z);
	};
	for (int32 I = 0; I < Sides; ++I)
	{
		const int32 Next = (I + 1) % Sides;
		const float Iron = FMath::SmoothStep(-.47f, .31f, Noise(Seed * .76f, I * .71f));
		const auto Red = FMath::Lerp(FLinearColor(.156f,.048f,.036f), FLinearColor(.435f,.12f,.058f), Iron);
		for (int32 J = 1; J < BedsOnFace.Num(); ++J)
		{
			Shape.Grid(1,1,[&](int32 U, int32 V)
			{
				const auto& B = BedsOnFace[J - 1 + V];
				const float Light = B.Light * (V ? 1.f : .89f);
				const auto Color = FMath::Lerp(Red * Light, FLinearColor(.339f,.243f,.26f), Haze);
				Shape.Point(PointAt(U ? Next : I, J - 1 + V), Color);
			}, true);
		}
		const int32 Start = Shape.Section.ProcVertexBuffer.Num();
		const FLinearColor Cap(.374f,.138f,.088f);
		Shape.Point(Base + FVector(0.,0.,Height), Cap);
		Shape.Point(PointAt(I, BedsOnFace.Num() - 1), Cap);
		Shape.Point(PointAt(Next, BedsOnFace.Num() - 1), Cap);
		Shape.Triangle(Start, Start + 2, Start + 1);
	}
}

static void Talus(FSurface& Rock, FProcMeshSection& Plants, FProcMeshSection& Brush, FCragWalk& Walk, FRandomStream& Rand)
{
	// Boulders collect at the toes of the pillars. The sandy approach
	// links all seven starts, each gear mat and the trail back to the van.
	for (int32 I = 0; I < 1490; ++I)
	{
		const bool bNear = I < 525;
		const bool bFall = I < 206;
		const float X = Rand.FRandRange(bFall ? -2850.f : bNear ? -5050.f : -18700.f, 270.f);
		const float Y = bFall ? (I % 2 ? -1.f : 1.f) * Rand.FRandRange(3610.f, 5830.f) :
			Rand.FRandRange(-1.f, 1.f) * (bNear ? 4900.f : 17700.f);
		if ((X > -1190.f && FMath::Abs(Y) < 3290.f) || FMath::Abs(X - Wash(Y)) < 310.f) continue;
		const FVector Base(X, Y, Sand(X,Y));
		if (!bFall && I % 3)
		{
			const bool bBush = Rand.FRand() < (bNear ? .18f : .42f);
			const float H = Rand.FRandRange(.45f, 1.f) * (bBush ? 185.f : 39.f);
			ClimbForest::Add(bNear ? Plants : Brush, Rand, bBush ? ClimbForest::EPlant::Juniper :
				ClimbForest::EPlant::Grass, Base - FVector(0,0,bNear ? 5 : 14), H, bNear ? 1 : 0);
			if (bBush) Walk.Block(Base, H * .27f + 15.f);
			continue;
		}
		const float R = 11.f + FMath::Square(Rand.FRand()) * (bFall ? 218.f : bNear ? 93.f : 201.f);
		const float YScale = Rand.FRandRange(.55f, 1.44f);
		const float Angle = Rand.FRandRange(0.f, PI);
		const float Tilt = Rand.FRandRange(-.4f, .4f);
		const auto Color = FLinearColor(.306f,.082f,.039f) * Rand.FRandRange(.51f,1.53f);
		// Truncated square prisms with one broken shoulder. Keep the
		// cap separate from the sides so light catches each fracture.
		const FVector Fwd(FMath::Cos(Angle), FMath::Sin(Angle), Tilt);
		const FVector Across(-Fwd.Y, Fwd.X, .13);
		static const FVector2f Corners[] = {{1,.6f},{.4f,.87f},{-.83f,.78f},{-1,-.38f},{-.53f,-.79f},{.82f,-.88f}};
		auto Corner = [&](int32 U, int32 V)
		{
			const auto P = Corners[U % 6];
			const float Size = V == 2 ? .81f : 1.f;
			const FVector XY = Fwd * P.X + Across * (P.Y * YScale);
			return Base + R * (XY * Size + FVector(0., 0., V == 2 ? .9f : V == 1 ? .66f : -1.35f));
		};
		Rock.Grid(6, 2, [&](int32 U, int32 V)
		{
			Rock.Point(Corner(U,V), Color * (.41f + V * .29f));
		}, true);
		for (int32 J = 0; J < 6; ++J) Rock.Point(Corner(J,2), Color * 1.26f);
		const int32 End = Rock.Section.ProcVertexBuffer.Num() - 1;
		for (int32 J = 1; J < 5; ++J) Rock.Triangle(End, End - J, End - J - 1);
		if (R > 36.f) Walk.Block(Base, R * FMath::Max(YScale, 1.f) + 14.f);
	}

	// The intermittent wash is dry. Vegetation follows the two high
	// banks in little stands, with bare silt in the channel between.
	for (int32 I = 0; I < 76; ++I)
	{
		const float Along = Rand.FRandRange(-20100.f, 21600.f);
		const float Side = Rand.FRand() > .5f ? 1.f : -1.f;
		for (int32 J = 0; J < 6; ++J)
		{
			const float Y = Along + Rand.FRandRange(-560.f, 560.f);
			const float X = Wash(Y) + Side * Rand.FRandRange(419.f, 905.f);
			const float H = Rand.FRandRange(146.f, 366.f);
			ClimbForest::Add(Brush, Rand, ClimbForest::EPlant::Juniper, {X,Y,Sand(X,Y)-31.f}, H, 0);
		}
	}
}

void Canyon(UProceduralMeshComponent* Valley, UProceduralMeshComponent* Plants,
	UMaterialInterface* Material, FCragWalk& Walk, TConstArrayView<FProcMeshVertex> Back)
{
	FSurface Basin, Rock;
	FRandomStream Rand(197084);
	// Bend an existing row of the coarse valley mesh along the stream bed.
	// This keeps the silt and both gravel banks continuous around bends.
	const float Channel = Offset(-64);
	Basin.Grid(168, 168, [&](int32 U, int32 V)
	{
		const float Row = Offset(V - 84), Y = Offset(U - 84);
		const float Creek = Wash(Y);
		const float Bend = 1.f - FMath::SmoothStep(800.f, 7800.f, FMath::Abs(Row - Channel));
		const float X = Row + Bend * (Creek - Channel);
		const float Bank = FMath::Abs(X - Creek);
		const float Silt = 1.f - FMath::SmoothStep(62.f, 480.f, Bank);
		const float BankCover = Crag::Span(Bank, 418.f, 832.f, 393.f);
		const float T = .39f + .51f * Noise(.00048f * X, .00093f * Y) + .27f * Noise(.008f * X, .009f * Y);
		const auto Soil = FMath::Lerp(FLinearColor(.265f,.075f,.036f), FLinearColor(.557f,.274f,.128f), T);
		const auto Verge = FMath::Lerp(Soil, FLinearColor(.122f,.099f,.053f), .89f * BankCover);
		Basin.Point({X, Y, Sand(X,Y)}, FMath::Lerp(Verge, FLinearColor(.575f,.373f,.238f), Silt));
	});
	Walk.Index(Basin.Section, FCragWalk::Valley);
	// Match every vertex of the summit apron, including its little channels.
	Rock.Grid(Back.Num() - 1, 1, [&](int32 U, int32 V)
	{
		FVector P = Back[U].Position;
		if (!V) P.Z = -300.;
		Rock.Point(P, Sandstone(P.Y,P.Z));
	}, true);
	FProcMeshSection NearPlants, Brush;
	Talus(Rock, NearPlants, Brush, Walk, Rand);
	// Continue the end returns into the shoulders of the mesa. Keep
	// these pieces behind the climbs where their plans overlap the rim.
	Buttress(Rock, Rand, {2300,-5610,-840}, 1910, 2040, 4030, .07f);
	Buttress(Rock, Rand, {2280, 5890,-860}, 1880, 2320, 4500,-.17f);
	Buttress(Rock, Rand, { -80,-6370,-870}, 1410, 1380, 3390, .29f);
	Buttress(Rock, Rand, {-610, 6860,-960}, 1770, 1570, 3720,-.32f);
	Walk.Index(Rock.Section, FCragWalk::Hills);

	// A gap in the far canyon opens onto two isolated sandstone needles.
	// Their separate aprons descend to the floodplain. Across the wash
	// the escarpment steps back in deep, squared-off promontories.
	for (int32 I = 0; I < 18; ++I)
	{
		const float A = (I + .4f) * (2.f * PI / 18.f);
		const float D = Rand.FRandRange(63700.f, 80700.f);
		const float H = Rand.FRandRange(8300.f, 14200.f) * (FMath::Cos(A) < -.67f ? .56f : 1.f);
		Mesa(Rock, Rand, FVector(D * FMath::Cos(A), D * FMath::Sin(A), -2600), 17200, 18400, H);
	}
	Buttress(Rock, Rand, {-25700,  7640,-2330}, 10700, 9970, 13850, .42f, true);
	Buttress(Rock, Rand, {-36700, -9420,-2180}, 12270,10600, 11920,-.26f, true);
	Mesa(Rock, Rand, {-25300,23000,-2440}, 5890, 7190, 6340);
	Mesa(Rock, Rand, {-28740,-25100,-2590}, 7180, 6900, 4640);
	Mesa(Rock, Rand, {11200,-17600,-2450}, 7100, 8260, 7940);
	Mesa(Rock, Rand, {18700, 12100,-2350}, 8020, 8760, 9630);
	Mesa(Rock, Rand, {23800, -3700,-2460}, 6110, 9150, 8740);
	Buttress(Rock, Rand, {4660, -9930,-2090}, 4760, 3860, 6020, .21f);
	Buttress(Rock, Rand, {3440, 11550,-2140}, 4990, 5100, 7780,-.13f);
	Buttress(Rock, Rand, {7190,  2880,-1920}, 3550, 4160, 6350,-.09f);
	Buttress(Rock, Rand, {5700, -4720,-1830}, 2910, 3530, 5740, .38f);
	Buttress(Rock, Rand, {-3340, 13740,-2150}, 3670, 3360, 5910, .44f);
	Buttress(Rock, Rand, {-1870,-11820,-2180}, 3990, 3780, 4660,-.41f);

	Basin.Upload(Valley, Material);
	Rock.Upload(Valley, Material, 1);
	Valley->SetMaterial(2, Plants->GetMaterial(0));
	Valley->SetProcMeshSection(2, Brush);
	Plants->SetProcMeshSection(0, NearPlants);
}
}
