#include "HallerLandscape.h"
#include "Haller.h"
#include "ClimbingCrag.h"
#include "ClimbForest.h"
#include "CragWall.h"

namespace Haller::Valley
{
using Crag::Noise;
using Crag::Span;

// Keep the full approach under the wall level, even at Dinaret. Its
// raised terrace is a separate surface with its own walkable lip.
float Apron(float X, float Y)
{
	const float Foot = FMath::SmoothStep(1030.f, 2300.f, -X);
	const float Field = FMath::SmoothStep(1150.f, 8140.f, -X);
	const float Fold = 96.f * Noise(.00067f * X, .00052f * Y) + 32.f * Noise(.0023f * X, .0014f * Y);
	// Scree fans below the two channels. Keep the traversing trail
	// up against the foot level all the way to the west terrace.
	const float Scree = Span(X, -2080, -1560, 516) * (1.f + .52f * Noise(.002f * X, .002f * Y));
	const float Fans = 153.f * Span(Y + .38f * X, -5260, -3980, 1280)
		+ 187.f * Span(Y - .28f * X, 2090, 3050, 1070);
	const float Hill = Foot * FMath::Lerp(Fold, -1040.f, Field) + Scree * Fans;
	const float Lawn = Span(X, -7600, -2350, 1200) * Span(Y, -11200, -5290, 1400);
	return FMath::Lerp(Hill, float(Yard.Z), Lawn);
}

FLinearColor Pasture(float X, float Y, float Grove, FLinearColor Cover)
{
	// A strip of mixed woodland and angular boulders separates the
	// bouldering path from open grazing. The farm cuts into its west end.
	const float Edge = 3340.f - 840.f * Noise(.00037f * Y, .34f);
	const float Open = FMath::SmoothStep(Edge - 605.f, Edge + 325.f, -X + 310.f * Grove);
	const float Green = FMath::SmoothStep(-.65f, .64f, Grove * .36f + Noise(.00037f * X, .00016f * Y));
	const FLinearColor Grass = FMath::Lerp(FLinearColor(.044f, .083f, .018f),
		FLinearColor(.098f, .153f, .032f), Green);
	const float Furrow = -X + .16f * Y + 65.f * Grove;
	const float Ditch = 1.f - FMath::SmoothStep(50.f, 272.f, FMath::Abs(Furrow - 6840.f));
	const float Track = FMath::SmoothStep(0.f, 230.f, FMath::Abs(Furrow - 6490.f));
	const FLinearColor Hay = FMath::Lerp(FLinearColor(.215f, .184f, .083f), Grass, Track);
	Cover = FMath::Lerp(Cover, Hay * (1.f - .58f * Ditch), Open);
	const float Clearing = Span(X, -7560, -2600, 650) * Span(Y, -11050, -5270, 680);
	Cover = FMath::Lerp(Cover, Grass * .87f, Clearing);
	// The horizontal footpath connects the spread-out starts.
	const float Path = 1.f - FMath::SmoothStep(99.f, 290.f, FMath::Abs(X + 273.f + 77.f * Grove));
	const float Trail = Span(Y, WestEnd, EastEnd, 640) * Path;
	const float TalusSoil = Span(X, -2110, -1240, 511) * Span(Y, WestEnd, EastEnd, 760)
		* FMath::SmoothStep(.04f, .52f, Grove + .22f);
	Cover = FMath::Lerp(Cover, FLinearColor(.085f, .078f, .072f), TalusSoil);
	return FMath::Lerp(Cover, FLinearColor(.167f, .12f, .074f) * (.93f + Grove * .36f), Trail);
}

// The open books above the short finishes are bounded by long, pitched
// joints. A transverse break shears each plate at a different height.
// Y is the centre of its brow, Z is the elevation of the transverse cut.
struct FPanel
{
	float Y, HalfWidth, Lean, Z, Dip, Throw;
};

static constexpr FPanel Panels[] = {
	{-12900, 842, .24f, 1380,-.16f, 243}, {-11630, 505,-.15f, 1660, .39f, 121},
	{ -8630, 450, .15f,  860, .33f, 178}, { -7560, 563, .33f, 2190, .07f, 252},
	{ -6820, 341,-.11f, 2510,-.22f,  95}, { -6310, 264, .25f, 3240,-.27f, 171},
	{ -5820, 221, .15f, 3820, .12f, 154}, { -5300, 333, .28f, 3450,-.18f, 251},
	{ -4800, 195, .23f, 3170,-.35f, 113}, { -4060, 586, .14f, 3740, .18f, 283},
	{ -3400, 184,-.14f, 3870, .35f, 132}, { -2930, 378, .11f, 4380,-.09f, 197},
	{ -2300, 257, .25f, 4110,-.14f, 102}, { -1470, 542, .18f, 4890,-.41f, 236},
	{  -670, 232,-.14f, 4620,-.09f, 129}, {   460, 412, .04f, 4080, .26f, 181},
	{  1080, 233,-.06f, 3870, .36f, 128}, {  1720, 475,-.15f, 3230,-.27f, 224},
	{  2420, 384,-.13f, 4120,-.08f, 176}, {  3220, 323, .18f, 3370,-.32f, 183},
	{  3870, 442,-.24f, 3010,-.21f, 207}, {  4700, 405,-.13f, 2650, .15f, 257},
	{  5320, 251, .07f, 1960, .23f, 143}, {  6220, 602,-.24f, 2060,-.18f, 243},
	{  7110, 348,-.16f, 1230, .28f, 192}, {  7960, 538, .17f, 1310, .13f, 131}
};

FVector Buttress(float Y, float Front, float Crest, float T, float Depth, float& Shade, float& Moss)
{
	const float Back = FMath::Max(T - 1.f, 0.f);
	const float Rise = FMath::Min(1.f, T);
	const float Central = Span(Y, WestEnd - 170.f, EastEnd + 170.f, 480.f);
	// The shelf mesh extends 7.35 m behind the central start. Keep a
	// clearance even where a plate juts out above an intermediate top.
	const float Lip = FMath::Lerp(Crest, FMath::Max(Crest, Rim(FMath::Clamp(Y, WestEnd, EastEnd)) + 48.f), Central);
	const float Top = Lip + 34.f * Noise(.0034f * Y, .81f);
	const float Z = FMath::Lerp(Apron(Front, Y) - 460.f, Top, Rise);
	const float Rough = Noise(.0031f * Y, .0037f * Z);
	const float Fleck = Noise(.0086f * Y, .0071f * Z);
	float Cleft = 0.f, Relief = 0.f, Step = 0.f;
	for (const FPanel& Block : Panels)
	{
		const float U = Y - Block.Y - Block.Lean * (Block.Z - Z) + 9.f * Rough;
		const float Side = Block.HalfWidth - FMath::Abs(U);
		if (Side < -85.f) continue;
		const float V = Z - Block.Z - Block.Dip * U + 8.f * Fleck;
		const float Cut = FMath::Clamp(.5f + V / 73.f, 0.f, 1.f);
		const float Width = FMath::Clamp(Side / 91.f, 0.f, 1.f);
		// Adjacent panels overlap in projection. Only the nearer plane
		// casts its shadow across the return of its neighbour.
		const float Offset = Width * (Block.Throw * (1.38f - Cut) - .14f * U);
		Relief = FMath::Max(Relief, Offset);
		Step = FMath::Max(Step, Width * FMath::Max(0.f, 1.f - FMath::Abs(V) / 80.f));
		Cleft = FMath::Max(Cleft, 1.f - FMath::Abs(Side) / 73.f);
	}
	Cleft *= 1.f - FMath::Clamp(Relief / 137.f, 0.f, 1.f);
	const float Break = 62.f * FMath::Clamp(1.f - (Top - Z) / 128.f, 0.f, 1.f);
	const float Face = Front + 110.f - Relief + 112.f * Cleft + Break + 17.f * Rough + 5.f * Fleck;
	const float X = FMath::Lerp(Face, FMath::Max(843.f, Face), Central) + Back * Depth;
	float H = Z;
	if (Back > 0.f)
	{
		const float U = X - .19f * Y;
		const float Split = FMath::Abs(Noise(.002f * U, .001f * Y));
		H += FMath::Min(1.f, Back * 7.f) * (87.f + 106.f * Noise(.0012f * X, .00098f * Y)
			- 94.f * FMath::Max(0.f, 1.f - Split / .12f));
		H = FMath::Lerp(H, Crag::Ground(X, Y, EClimbLevel::Haller) - 445.f, FMath::SmoothStep(.32f, 1.f, Back));
	}
	const float Rain = Span(Y - .09f * Z, 390, 1050, 372) * Span(Z, 2050, 4490, 413);
	Shade = (.99f + .18f * Rough + .09f * Fleck - .31f * Rain) * (1.f - .56f * Cleft) * (1.f - .39f * Step);
	Moss = FMath::SmoothStep(.23f, .76f, .3f * Rough + .38f * Step + .45f * Cleft + Back);
	return {X,Y,H};
}

// Carry the actual last row of the walkable cap back into the outcrop,
// including its split edges. No interpolation across unrelated route tops.
void BackLedge(Crag::FSurface& Hills, const FClimbBand& Summit)
{
	const auto& LastBand = Summit.Surface().ProcVertexBuffer;
	const int32 Rear = (Summit.Rows + 1 + Crag::ShelfRows) * Crag::Stride;
	const int32 First = Hills.Section.ProcVertexBuffer.Num();
	Hills.Grid(Crag::Stride - 1, 8, [&](int32 I, int32 J)
	{
		const FProcMeshVertex& Lip = LastBand[Rear + I];
		FVector P = Lip.Position;
		const float T = J * .125f;
		P.X += 1680.f * T;
		const float Worn = Noise(P.X * .0076f, P.Y * .0071f);
		P.Z += T * (37.f + 112.f * Worn) - 172.f * FMath::SmoothStep(.74f, 1.f, T);
		const float Cut = 1.f - FMath::SmoothStep(0.f, .093f, FMath::Abs(Noise(.002f * P.X, .003f * P.Y)));
		const float Light = 1.f - T * (.13f + .4f * Cut - .17f * Worn);
		Hills.Point(P, Lip.Color.ReinterpretAsLinear() * Light);
	});

	// Continue the exposed ends of the side walls into the taller ridge.
	for (int32 Edge : {0, Crag::Stride - 1})
	{
		Hills.Grid(8, 15, [&](int32 I, int32 J)
		{
			FVector P = Hills.Section.ProcVertexBuffer[First + I * Crag::Stride + Edge].Position;
			P.Z = FMath::Lerp(-460., P.Z, J / 15.);
			const float Worn = Noise(P.X * .0049f, P.Z * .0043f);
			Hills.Point(P, Haller::Granite(P.Y, P.Z) * (.79f + .39f * Worn));
		}, Edge == 0);
	}
}

// Keep independent planes at the broken ends of the hillside and on
// the pieces shed by those ends. A single block has two clipped corners,
// a tilted lid, and a hard normal along each change in fracture direction.
static void Splinter(Crag::FSurface& Hills, FRandomStream& Random,
	float X, float Y, float Width, float Height, float Yaw)
{
	const float Z = Apron(X, Y);
	const FVector Along(FMath::Cos(Yaw), FMath::Sin(Yaw), 0.);
	const FVector Across(-Along.Y, Along.X, 0.);
	const float Pitch = Random.FRandRange(-.21f, .29f);
	const float Tilt = Random.FRandRange(-.18f, .24f);
	const float Taper = Random.FRandRange(.65f, .98f);
	const float Shear = Random.FRandRange(-.24f, .29f);
	const float Chip = Random.FRandRange(.13f, .46f);
	const float Aspect = Random.FRandRange(.62f, 1.07f);
	const FVector2f Corners[] = {{-.72f,-.41f},{-.22f,-1.f},{.74f,-.85f},
		{.71f,.64f},{Chip,1.f},{-.64f,.85f}};
	FVector Bottom[6], Top[6];
	for (int32 J = 0; J < 6; ++J)
	{
		const FVector2f C = Corners[J];
		const FVector Offset = (C.X * Along + Aspect * C.Y * Across) * Width;
		// Near the far wings the polar terrain cells can span several
		// metres. Bury even tiny chips below those interpolated slopes.
		Bottom[J] = FVector(X, Y, Z - FMath::Max(Width, 142.f)) + Offset;
		Top[J] = FVector(X, Y, Z + Height + Width * (C.X * Pitch + C.Y * Tilt))
			+ Taper * Offset + Shear * Width * Along;
	}
	const FLinearColor Stone = Haller::Granite(Y, Z + Height);
	for (int32 J = 0; J < 6; ++J)
	{
		const int32 K = (J + 1) % 6;
		const FLinearColor Face = Stone * Random.FRandRange(.64f, 1.f);
		const int32 Start = Hills.Section.ProcVertexBuffer.Num();
		Hills.Point(Bottom[J], Face * .3f);
		Hills.Point(Bottom[K], Face * .3f);
		Hills.Point(Top[J], Face);
		Hills.Point(Top[K], Face);
		Hills.GridCell(Start + 3, 1, true);
	}
	const int32 Lid = Hills.Section.ProcVertexBuffer.Num();
	for (const FVector& P : Top) Hills.Point(P, Stone * .94f);
	for (int32 J = 1; J < 5; ++J) Hills.Triangle(Lid, Lid + J + 1, Lid + J);
}

void Talus(Crag::FSurface& Hills)
{
	// A broken flight of blocks rises out of the saddle on the left.
	// The longer eastern spur dips away through the trees in two rows.
	FRandomStream Random(19240);
	struct FSpur { float X, Y, Width, Height, Yaw; };
	static constexpr FSpur Steps[] = {
		{-890,-10140,543,518,.21f}, {-711,-9660,482,872,.41f}, {-370,-9140,591,1030,.33f},
		{152,-8750,641,1330,.46f}, {356,-8520,327,1508,-.25f}, {-551,-9030,317,476,.17f},
		{-364,6420,482,1730,-.38f}, {-211,6900,560,1940,-.26f}, {-479,7450,617,1420,-.08f},
		{-665,8160,557,1180,.14f}, {-521,8580,796,1030,.24f}, {-795,9190,611,723,.22f},
		{-1180,7830,352,540,-.51f}, {-1470,8300,453,493,-.24f}, {-1380,8680,397,733,-.42f},
		{-1520,9010,427,512,-.37f}, {-1430,9590,363,218,.12f}
	};
	for (const FSpur& S : Steps) Splinter(Hills, Random, S.X, S.Y, S.Width, S.Height, S.Yaw);

	// Overlapping fans of rubble. Leave the traversing trail, the
	// direct approach to Odin and the camping farm unobstructed.
	for (int32 I = 0; I < 52; ++I)
	{
		const float Y = Random.FRandRange(WestEnd - 630.f, EastEnd + 670.f);
		const float X = Random.FRandRange(-2920.f, -1240.f);
		if (FMath::Abs(Y) < 730.f || (X < -2060.f && Y < -4950.f)) continue;
		const float Width = Random.FRandRange(68.f, 245.f);
		const float Height = Width * Random.FRandRange(.57f, 1.62f);
		const float Phase = Random.FRandRange(.23f, 2.92f);
		Splinter(Hills, Random, X, Y, Width, Height, Phase);
		for (int32 J = 0; J < 5; ++J)
		{
			const float R = Random.FRandRange(31.f, 83.f);
			const float U = X + Random.FRandRange(-1.3f, 1.1f) * Width;
			const float V = Y + Random.FRandRange(-1.4f, 1.4f) * Width;
			const float H = Random.FRandRange(.57f, 1.18f) * R;
			Splinter(Hills, Random, U, V, R, H, Phase + .84f * J);
		}
	}
}

// Root the wood in soil on the exposed upper ledges and just over the
// skyline. The lip of the walkable cap is always clear of these plants.
void PlantLedges(FProcMeshSection& Woods, Crag::FSurface& Hills, int32 Width, int32 FaceRows)
{
	using namespace ClimbForest;
	auto& V = Hills.Section.ProcVertexBuffer;
	FRandomStream Sites(714), Twigs(854);
	for (int32 Col = 12; Col < Width - 12; Col += Sites.RandRange(2, 5))
	{
		const int32 Row = FaceRows + Sites.RandRange(1, 5);
		const FVector P = V[Row * Width + Col].Position;
		if (P.Z < 245.) continue;
		const float Patch = Noise(.0011f * P.Y, .72f);
		if (Patch < -.21f) continue;
		const float Height = Sites.FRandRange(227.f, 607.f) * (.79f + .47f * Patch);
		Add(Woods, Twigs, Sites.FRand() < .29f ? EPlant::Birch : EPlant::Pine, P, Height, 0);
	}

	// Sample one upward-facing tread per column. Select only the
	// unoccluded part of the second tier, above the first wall's rim.
	for (int32 Col = 20; Col < Width - 20; Col += Sites.RandRange(1, 4))
	{
		const float Y = V[Col].Position.Y;
		if (Y < -9100.f || Y > 8650.f) continue;
		const float Low = Y < WestEnd || Y > EastEnd ? 180.f : Rim(Y) + 77.f;
		for (int32 Row = FaceRows - 3; Row > 0; --Row)
		{
			auto& Root = V[Row * Width + Col];
			if (Root.Position.Z < Low) break;
			if (Root.Normal.GetSafeNormal().Z < .66) continue;
			const bool bTree = Sites.FRand() < .21f;
			Add(Woods, Twigs, bTree ? EPlant::Pine : EPlant::Juniper, Root.Position,
				bTree ? Sites.FRandRange(145.f, 264.f) : Sites.FRandRange(69.f, 146.f), 0);
			Root.Color = (Root.Color.ReinterpretAsLinear() * .54f).QuantizeRound();
			break;
		}
	}
}
}
