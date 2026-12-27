#include "GreggeredLandscape.h"
#include "ClimbForest.h"
#include "CragSurface.h"

namespace Greggered::Valley
{
using Crag::Noise;
using Crag::Span;
using ClimbForest::EPlant;

// Keep the full width of the shelf level for the starts and the moving
// gear mat. Beyond its edge the slope rolls down into the hayfields.
float Apron(float X, float Y)
{
	const float Edge = FMath::Max(-X - 1230.f, FMath::Abs(Y) - 1730.f);
	const float Roll = FMath::SmoothStep(0.f, 1450.f, Edge);
	const float Hollow = Noise(.00067f * X, .00091f * Y);
	const float Bank = 153.f * Hollow + 38.f * Noise(.0029f * X, .0031f * Y);
	return FMath::Lerp(Bank * Roll, -1040.f, FMath::SmoothStep(0.f, 4870.f, Edge));
}

// A sunny gap between the birches, looking slightly left down the
// slope from the belays. Use the same border for the turf and trunks.
float OpenSlope(float X, float Y)
{
	const float Along = FMath::Max(0.f, -X - 1200.f);
	const float Offset = Y + .28f * Along + 167.f * Noise(.0011f * X, .61f);
	const float Width = 1080.f + .14f * Along;
	return Span(Offset, -Width, Width, 680.f) * Span(-X, 0.f, 5540.f, 980.f);
}

struct FStem
{
	float X, Y, Height;
	EPlant Kind;
};

static constexpr FStem EdgeTrees[] = {
	{-780, -1490, 735, EPlant::Birch}, {-1110, -1805, 895, EPlant::Pine},
	{-1250, -1690, 573, EPlant::Birch}, {-1530, -1920, 965, EPlant::Pine},
	{-675, 1475, 626, EPlant::Birch}, {-945, 1610, 910, EPlant::Birch},
	{-1320, 1840, 1095, EPlant::Pine}, {-1710, 1470, 688, EPlant::Birch}
};

FLinearColor Clearing(float X, float Y, float Grove, FLinearColor Cover)
{
	const float Light = FMath::SmoothStep(-.56f, .52f, Grove + .35f * Noise(.005f * X, .0043f * Y));
	const FLinearColor Turf = FMath::Lerp(FLinearColor(.058f, .092f, .024f),
		FLinearColor(.197f, .213f, .066f), Light);
	const float Meadow = OpenSlope(X, Y) * FMath::SmoothStep(90.f, 460.f, -X + 105.f * Grove);
	Cover = FMath::Lerp(Cover, Turf, Meadow);

	// A worn trail connects all five starts. Branches fall away towards
	// the wooded edges and cast diffuse shadows over its two ends.
	const float Path = Span(X + 64.f * Grove, -276.f, -170.f, 152.f) * Span(Y, -1140.f, 1140.f, 320.f);
	Cover = FMath::Lerp(Cover, FLinearColor(.156f, .107f, .069f) * (.8f + Light * .42f), Path);
	if (X > -2300.f && X < 250.f)
	{
		float Shade = 0.f;
		for (const FStem& Tree : EdgeTrees)
		{
			const float Along = (X - Tree.X) / Tree.Height;
			const float Across = (Y - Tree.Y) / Tree.Height;
			const float D = FMath::Square(Along - .4f) + FMath::Square(Across - .49f);
			Shade = FMath::Max(Shade, 1.f - FMath::SmoothStep(.02f, .23f, D + .09f * Grove));
		}
		Cover *= 1.f - Shade * .45f;
	}
	return Cover;
}

void Glade(FProcMeshSection& Plants, FCragWalk& Walk)
{
	FRandomStream Random(7241);
	for (const FStem& Tree : EdgeTrees)
	{
		const FVector P(Tree.X, Tree.Y, Apron(Tree.X, Tree.Y) - 4.f);
		Walk.Block(P, 22.f + .019f * Tree.Height);
		ClimbForest::Add(Plants, Random, Tree.Kind, P, Tree.Height, 2);
	}

	// Short tufts on the lawn, taller ferns and juniper in the shade.
	// Leave room for the guide, the racking stone and the path between them.
	for (int32 Side : {-1, 1})
	for (int32 I = 0; I < 62; ++I)
	{
		const float X = Random.FRandRange(-1350.f, -530.f);
		const float Y = Side * Random.FRandRange(232.f, 1730.f);
		const bool bWood = FMath::Abs(Y) > 1260.f;
		if (bWood && I % 4 == 0)
			ClimbForest::Add(Plants, Random, EPlant::Juniper, {X,Y,Apron(X,Y) - 4.f}, Random.FRandRange(54.f, 116.f), 1);
		for (int32 Stem = 0; Stem < 9; ++Stem)
		{
			const float PX = X + Random.FRandRange(-83.f, 83.f);
			const float PY = Y + Random.FRandRange(-59.f, 59.f);
			const FVector Root(PX, PY, Apron(PX, PY) - 2.f);
			const float H = Random.FRandRange(12.f, 24.f);
			ClimbForest::Add(Plants, Random, bWood && Stem == 0 ? EPlant::Fern : EPlant::Grass, Root,
				bWood ? 1.94f * H : H, bWood ? 1 : 0);
		}
	}
}
}
