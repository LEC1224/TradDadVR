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
	return -8800.f + 2050.f * Noise(.00037f * Y, 6.7f) + 850.f * Noise(.00083f * Y, .8f);
}

static float Sand(float X, float Y)
{
	const float Creek = Wash(Y);
	const float Out = FMath::Max(-X, FMath::Abs(Y) * .54f);
	const float Bank = FMath::SmoothStep(1220.f, 7100.f, Out);
	const float Fan = FMath::SmoothStep(1220.f, 4300.f, Out);
	const float Bed = FMath::SmoothStep(0.f, 2200.f, FMath::Abs(X - Creek));
	return Bank * (-1280.f + 160.f * Bed + 540.f * FMath::SmoothStep(4200.f, 20600.f, Creek - X))
		+ Fan * Bed * (493.f * Noise(.00021f * X, .00016f * Y) + 126.f * Noise(.00066f * X, .00068f * Y)
			+ 28.f * Noise(.0024f * X, .0031f * Y));
}

static float Offset(int32 I)
{
	const float N = FMath::Abs(I);
	const float D = N <= 40.f ? N * 72.f : N <= 70.f ? 2880.f + (N - 40.f) * 300.f
		: 11880.f * FMath::Pow(1.194f, N - 70.f);
	return I >= 0 ? D : -D;
}

// One irregular cross-section runs through the whole formation. Alternate
// resistant cliffs with talus fans, ledges and an undercut below the cap.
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
	// Most distant ridges use the silhouette alone. Spend the extra columns
	// on the closer, fluted faces that fill the view from the two belays.
	const float Distance = Base.Size2D();
	const bool bSpire = RX < 2000.f;
	const int32 Sectors = bSpire ? 42 : Distance > 34000.f ? 40 : 88;
	const float Seed = Rand.FRandRange(0.f, 30.f);
	const float Haze = FMath::SmoothStep(18500.f, 69000.f, Distance) * .63f;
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
		const float Erosion = (.31f * Fold + .17f * (Flute - .5f) + .049f * Break) * (bSpire ? .62f : 1.f);
		const float R = B.Size * (1.f + Erosion * (.41f + .59f * Face))
			/ FMath::Pow(FMath::Square(C*C) + FMath::Square(S*S), .25f);
		const float Dip = .103f * Noise(C + Seed, S) + .018f * Cut + (bSpire ? .025f : .087f) * S;
		const float Z = Height * (B.Elevation + Dip + .005f * Break);
		const float Iron = FMath::SmoothStep(-.26f, .37f, Cut - Fold + Break * .47f);
		const auto Rock = FMath::Lerp(FLinearColor(.36f,.097f,.055f), FLinearColor(.56f,.218f,.119f), Iron);
		const float Light = B.Light * (.65f + .52f * Flute + .26f * Break);
		const auto Hue = FMath::Lerp(Rock * Light, FLinearColor(.34f,.244f,.233f), Haze);
		Shape.Point(Base + FVector(C * RX * R, S * RY * R, Z), Hue);
	}, true);
	const int32 End = Shape.Section.ProcVertexBuffer.Num() - 1;
	for (int32 I = 1; I < Sectors - 1; ++I) Shape.Triangle(End, End - I, End - I - 1);
}

static void Talus(FSurface& Rock, FProcMeshSection& Plants, FProcMeshSection& Brush, FCragWalk& Walk, FRandomStream& Rand)
{
	for (int32 I = 0; I < 1280; ++I)
	{
		const bool bNear = I < 400;
		const float X = Rand.FRandRange(bNear ? -4150.f : -17750.f, 600.f);
		const float Y = Rand.FRandRange(-1.f, 1.f) * (bNear ? 4200.f : 13600.f);
		if ((X > -1190.f && FMath::Abs(Y) < 2250.f) || FMath::Abs(X - Wash(Y)) < 310.f) continue;
		const FVector Base(X, Y, Sand(X,Y));
		if (I % 3)
		{
			const bool bBush = Rand.FRand() < (bNear ? .13f : .45f);
			const float H = Rand.FRandRange(.45f, 1.f) * (bBush ? 130.f : 40.f);
			ClimbForest::Add(bNear ? Plants : Brush, Rand, bBush ? ClimbForest::EPlant::Juniper :
				ClimbForest::EPlant::Grass, Base - FVector(0,0,3), H, bNear ? 1 : 0);
			if (bBush) Walk.Block(Base, H * .27f + 15.f);
			continue;
		}
		const float R = 8.f + FMath::Square(Rand.FRand()) * (bNear ? 78.f : 211.f);
		const float YScale = Rand.FRandRange(.55f, 1.44f);
		const float Angle = Rand.FRandRange(0.f, PI);
		const auto Color = FLinearColor(.417f,.126f,.057f) * Rand.FRandRange(.62f,1.32f);
		Rock.Grid(6, 2, [&](int32 U, int32 V)
		{
			const float A = Angle + (U % 6) * (PI / 3.f);
			const float H = .19f * FMath::Sin(A) + .14f * FMath::Cos(3.f * A);
			const float Size = V == 2 ? .54f : 1.f;
			Rock.Point(Base + R * FVector(Size * FMath::Cos(A), Size * YScale * FMath::Sin(A),
				(V == 2 ? .88f : V == 1 ? .51f : -.92f) + H), Color * (.68f + V * .22f));
		}, true);
		const int32 End = Rock.Section.ProcVertexBuffer.Num() - 1;
		for (int32 J = 1; J < 5; ++J) Rock.Triangle(End, End - J, End - J - 1);
		if (R > 36.f) Walk.Block(Base, R * FMath::Max(YScale, 1.f) + 14.f);
	}
}

void Canyon(UProceduralMeshComponent* Valley, UProceduralMeshComponent* Plants,
	UMaterialInterface* Material, FCragWalk& Walk, TConstArrayView<FProcMeshVertex> Back)
{
	FSurface Basin, Rock;
	FRandomStream Rand(284007);
	// Bend an existing row of the coarse valley mesh along the stream bed.
	// This keeps the silt and both gravel banks continuous around bends.
	const float Channel = Offset(-60);
	Basin.Grid(168, 168, [&](int32 U, int32 V)
	{
		const float Row = Offset(V - 84), Y = Offset(U - 84);
		const float Creek = Wash(Y);
		const float Bend = 1.f - FMath::SmoothStep(900.f, 6000.f, FMath::Abs(Row - Channel));
		const float X = Row + Bend * (Creek - Channel);
		const float Bank = FMath::Abs(X - Creek);
		const float Silt = 1.f - FMath::SmoothStep(95.f, 490.f, Bank);
		const float Gravel = Crag::Span(Bank, 398.f, 680.f, 370.f);
		const float T = .43f + .57f * Noise(.0006f * X, .0011f * Y) + .23f * Noise(.012f * X, .012f * Y);
		const auto Soil = FMath::Lerp(FLinearColor(.418f,.144f,.079f), FLinearColor(.658f,.378f,.211f), T);
		Basin.Point({X, Y, Sand(X,Y)}, FMath::Lerp(Soil * (1.f - .31f * Gravel), FLinearColor(.69f,.423f,.252f), Silt));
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
	Walk.Index(Rock.Section, FCragWalk::Hills);

	// Lower the far rim behind the twin spires. Keep the two broad aprons
	// separate so the approach to the nearer one is visible from the wall.
	for (int32 I = 0; I < 20; ++I)
	{
		const float A = (I + .4f) * (2.f * PI / 20.f);
		const float D = Rand.FRandRange(43400.f, 58900.f);
		const float H = Rand.FRandRange(6500.f, 13200.f) * (FMath::Cos(A) < -.67f ? .64f : 1.f);
		Mesa(Rock, Rand, FVector(D * FMath::Cos(A), D * FMath::Sin(A), -2400), 12100, 12600, H);
	}
	Mesa(Rock, Rand, {-25000, 2080, -1800}, 5860, 11030, 4330);
	Mesa(Rock, Rand, {-23900, 6900, 1330}, 1370, 1350, 8230);
	Mesa(Rock, Rand, {-26300,-4010, 1270}, 958, 1140, 6910);
	Mesa(Rock, Rand, {-20900,-8180,-1800}, 2470, 3480, 3600);
	Mesa(Rock, Rand, {-19200,12150,-1700}, 3120, 2850, 4210);
	Mesa(Rock, Rand, {-15500,19180,-1820}, 4080, 4510, 6370);
	Mesa(Rock, Rand, {4120,-14650,-1650}, 5340, 4120, 6270);
	Mesa(Rock, Rand, {6700,13550,-1730}, 5370, 4160, 7180);
	Mesa(Rock, Rand, {18100,200,-1800}, 6300, 10200, 7950);

	Basin.Upload(Valley, Material);
	Rock.Upload(Valley, Material, 1);
	Valley->SetMaterial(2, Plants->GetMaterial(0));
	Valley->SetProcMeshSection(2, Brush);
	Plants->SetProcMeshSection(0, NearPlants);
}
}
