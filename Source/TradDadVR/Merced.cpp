#include "Josemity.h"

#include "ClimbForest.h"
#include "CragSurface.h"

namespace Josemity
{
using namespace Crag;

// Leave room for the approach and rack on the apron below the flake.
// Around the corner a broader bench accommodates the campsite.
double Terrace(double Y)
{
	return -461. + 51. * FMath::Sin(Y * .006) - 62. * FMath::Sin(Y * .002)
		- 554. * FMath::SmoothStep(203., 779., Y) - .18 * FMath::Max(0., -Y - 240.);
}

static FLinearColor RockTone(float U, float V)
{
	const float Vein = Noise(U * .069f + V * .004f, V * .013f);
	const float Wash = Noise(U * .025f, .006f * V + Vein * .17f);
	return FMath::Lerp(FLinearColor(.47f,.417f,.361f), FLinearColor(.088f,.091f,.098f),
		FMath::SmoothStep(-.43f,.64f,Wash + .46f * Vein)) * (1.f + .33f * Noise(.13f * U, .11f * V));
}

static void Bench(FSurface& Rock, FProcMeshSection& Plants, FCragWalk& Walk)
{
	FRandomStream Random(831);
	Rock.Grid(200, 21, [&](int32 I, int32 R)
	{
		const float Y = 21.f * (I - 100);
		const float X = FMath::Lerp(float(Terrace(Y)), 810.f, R / 21.f);
		const float Stain = Noise(X * .006f, Y * .0035f);
		Rock.Point({X,Y,0.}, RockTone(Y * .16f, X * .32f) * (.8f + .29f * Stain));
	});
	Walk.Index(Rock.Section, FCragWalk::Hills);
	// A broken granite buttress directly below the takeoff. Split the
	// patches at the rim for a sharp edge when looking down past the rope.
	Rock.Grid(200, 42, [&](int32 I, int32 R)
	{
		const float Drop = 9.f * R + 11.f * R * R;
		const float Y = 21.f * (I - 100);
		const float T = FMath::SmoothStep(0.f, 740.f, Drop);
		const float X = Terrace(Y) + T * (41.f + 171.f * Noise(.004f * Y, .0008f * Drop)
			+ 32.f * Noise(Y * .025f, Drop * .009f)) - .21f * Drop;
		Rock.Point({X,Y,-Drop}, RockTone(Y * .078f, -Drop * .065f));
	}, true);
	// Exfoliation sheets rising behind the top-out, split by dark gullies.
	Rock.Grid(124, 29, [&](int32 I, int32 R)
	{
		const float Y = (I - 62) * (47.f + R * R * .094f);
		const float Above = FMath::Max(0.f, R - 17.f);
		const float Z = -120.f + 74.f * R - 5.2f * Above * Above +
			Above * (14.f * Noise(.0011f * Y, .8f) - .002f * Y);
		const float Wave = Noise(.0013f * Y, Z * .00053f) + .43f * Noise(.008f * Y, Z * .004f);
		const float X = 429.f + .23f * Z + (.012f * Z + 72.f) * Wave + 15.f * Above * Above;
		Rock.Point({X,Y,Z}, RockTone(.047f * Y, Z * .053f));
	});
	for (int32 Side : {-1,1})
	for (int32 I = 0; I < 7; ++I)
	{
		const double Y = Side * Random.FRandRange(1560.f,2020.f);
		const FVector Base(Terrace(Y) + Random.FRandRange(48.f,316.f), Y, -9.);
		ClimbForest::Add(Plants, Random, I % 3 ? ClimbForest::EPlant::Juniper : ClimbForest::EPlant::Pine,
			Base, I % 3 ? Random.FRandRange(86.f,247.f) : Random.FRandRange(880.f,1530.f), 1);
		Walk.Block(Base, 37.f);
	}
}

// A skyline tree is a broad vertical cutout. At the steep viewing
// angle down to the river, give each pine its own tapered crown.
static void Pine(FSurface& Forest, FRandomStream& Random, const FVector& Root, float Height)
{
	const float Radius = Random.FRandRange(.126f,.213f) * Height;
	const FLinearColor Hue = FMath::Lerp(FLinearColor(.028f,.055f,.036f), FLinearColor(.126f,.151f,.058f), Random.FRand());
	const float Angle = Random.FRandRange(0.f, UE_TWO_PI);
	const int32 Start = Forest.Section.ProcVertexBuffer.Num();
	Forest.Point(Root + FVector(.13f * Radius,0.,Height), Hue * 1.47f);
	for (int32 I = 0; I < 5; ++I)
	{
		const float A = Angle + I * (UE_TWO_PI / 5.f);
		const float R = Radius * Random.FRandRange(.83f,1.26f);
		Forest.Point(Root + FVector(R * FMath::Cos(A), R * FMath::Sin(A), Height * Random.FRandRange(-.16f,.12f)),
			Hue * Random.FRandRange(.28f,.67f));
	}
	for (int32 I = 0; I < 5; ++I) Forest.Triangle(Start, Start + (I+1)%5 + 1, Start + I + 1);
}

// Cross sections in metres. A bright channel and narrow gravel bars
// wind below the forest. The walls on either side rise at different
// angles, leaving windows down the gorge between successive spurs.
static void Gorge(FSurface& Basin, FSurface& Rock, FProcMeshSection& Woods)
{
	constexpr int32 N = 310;
	FRandomStream Trees(4973);
	auto Along = [](int32 I)
	{
		const float D = I - N / 2;
		return D * (3.f + .00082f * D * D);
	};
	auto Channel = [](float Y)
	{
		return -152.f - 32.f * FMath::Sin(.009f * Y) + 26.f * Noise(.006f * Y, 1.53f)
			- .1f * FMath::Abs(Y);
	};
	auto Width = [](float Y) { return 12.f + 6.f * Noise(.017f * Y, .58f); };
	Basin.Grid(N, 12, [&](int32 I, int32 R)
	{
		const float Y = Along(I);
		const float U = (R - 6) / 5.f;
		const float X = Channel(Y) + Width(Y) * U;
		const float Ripple = Noise(X * .42f, Y * .23f);
		const float Shoal = Noise(.016f * Y, 6.4f);
		const float Foam = FMath::SmoothStep(.41f,.68f,Ripple + .17f * FMath::Abs(U) + .43f * Shoal);
		const auto Water = FMath::Lerp(FLinearColor(.038f,.099f,.108f), FLinearColor(.41f,.49f,.5f), Foam);
		Basin.Point({X * 100., Y * 100., River + 9. * Ripple}, Water);
	});
	for (int32 Side : {-1,1})
	{
		const bool Far = Side < 0;
		Rock.Grid(N, 80, [&](int32 I, int32 R)
		{
			const float Y = Along(I);
			const float T = R / 80.f;
			const float Shoulder = Noise(.0029f * Y + .8f * T, .71f * Side);
			const float Block = Noise(.0062f * Y + 1.4f * T, 6.f * T + Side);
			const float Scree = Noise(Y * .031f, T * 33.f);
			const float Face = FMath::SmoothStep(.05f,.24f,T);
			const float Dome = Span(T,.36f,.61f,.21f) * FMath::SmoothStep(-.32f,.16f, Shoulder + .32f * Block);
			const float WidthM = Width(Y) + R * (Far ? 2.8f + 6.7f * T : 2.45f + 3.8f * T);
			const float Relief = Face * (86.f * Shoulder + 39.f * Block + 11.f * Scree - 74.f * Dome);
			const float X = Channel(Y) + Side * (WidthM + Relief);
			const float Ridge = Far ? 484.f : 344.f;
			float H = -1.f + 2.4f * R + T * T * 88.f + Face * (Ridge - 225.f) * FMath::SmoothStep(.1f,.88f,T)
				+ Face * (149.f * Shoulder + 33.f * Block + 13.f * Scree);
			// Cut back the north slope behind the rock directly beneath us.
			if (!Far) H -= 324.f * Span(Y,-48.f,48.f,143.f) * (1.f - FMath::SmoothStep(15.f,173.f,X)) * Face;
			const float Bare = FMath::Max(Dome, FMath::SmoothStep(.31f,.56f,Block + .39f * Scree));
			const auto Forest = FMath::Lerp(FLinearColor(.019f,.04f,.031f), FLinearColor(.114f,.144f,.082f),
				FMath::Clamp(.32f + .72f * Scree + .51f * Block,0.f,1.f));
			const auto GraniteHue = RockTone(Y, H);
			const FVector P(X * 100., Y * 100., River + H * 100.);
			Rock.Point(P, FMath::Lerp(Forest, GraniteHue, R < 3 ? .85f : Bare));
			if (!I || R < 3 || Bare > .52f || FMath::Abs(Y) > 1600.f || Trees.FRand() > .52f) return;
			// Jitter within an actual triangle so the pines stay planted.
			const auto& V = Rock.Section.ProcVertexBuffer;
			const int32 J = V.Num() - 1;
			const auto& Edge = V[J - (Trees.FRand() < .5f ? 1 : N + 1)].Position;
			const FVector Root = FMath::Lerp(P, FMath::Lerp(Edge, V[J-N-2].Position, Trees.FRand()), FMath::Sqrt(Trees.FRand()));
			if (Root.SizeSquared2D() < 6600. * 6600.) return;
			const float Size = Trees.FRandRange(527.f,1510.f);
			if (Root.SizeSquared2D() < 47500. * 47500.)
			{
				Pine(Basin, Trees, Root, Size);
				if (R < 14 && Trees.FRand() < .24f)
					ClimbForest::Add(Woods, Trees, ClimbForest::EPlant::Birch, Root, Size * .68f, 0);
			}
			else ClimbForest::HorizonTree(Woods, Trees, Root, Size, Trees.FRand() < .13f);
		}, Far);
	}
	// The last ridges close both ends of the canyon.
	Basin.Grid(224, 18, [&](int32 I, int32 R)
	{
		const float Angle = I * UE_TWO_PI / 224.f;
		const float Radius = 62400.f + R * 12600.f;
		const float H = -28000.f + R * 4340.f + 21900.f * Noise(.038f * I, .077f * R)
			+ 4080.f * Noise(.33f * I, .49f * R);
		Basin.Point({Radius * FMath::Cos(Angle), Radius * FMath::Sin(Angle), H},
			FLinearColor(.124f,.152f,.171f) * (1.f + .47f * Noise(.079f * I,.135f * R)));
	});
}

void Canyon(UProceduralMeshComponent* Landscape, UProceduralMeshComponent* Foliage,
	UMaterialInterface* Terrain, UMaterialInterface* StoneMaterial, FCragWalk& Walk)
{
	FSurface Basin, Rock;
	FProcMeshSection Plants, Woods;
	Bench(Rock, Plants, Walk);
	Gorge(Basin, Rock, Woods);
	Basin.Upload(Landscape, Terrain);
	Rock.Upload(Landscape, StoneMaterial, 1);
	Landscape->SetMaterial(2, Foliage->GetMaterial(0));
	Landscape->SetProcMeshSection(2, Woods);
	Foliage->SetProcMeshSection(0, Plants);
}
}
