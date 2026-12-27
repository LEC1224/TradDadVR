#include "HallerLandscape.h"
#include "Haller.h"
#include "ClimbingCrag.h"
#include "CragWall.h"

namespace Haller::Valley
{
using Crag::Noise;
using Crag::Span;

// Keep the full approach under the wall level, even at Minaret. Its
// raised terrace is a separate surface with its own walkable lip.
float Apron(float X, float Y)
{
	const float Foot = FMath::SmoothStep(1030.f, 2300.f, -X);
	const float Field = FMath::SmoothStep(1150.f, 8140.f, -X);
	const float Fold = 96.f * Noise(.00067f * X, .00052f * Y) + 32.f * Noise(.0023f * X, .0014f * Y);
	const float Hill = Foot * FMath::Lerp(Fold, -1040.f, Field);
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
	return FMath::Lerp(Cover, FLinearColor(.167f, .12f, .074f) * (.93f + Grove * .36f), Trail);
}

// The crown in the drone view is continuous above the shorter front
// towers. Split the upper sheets with broad leaning steps and fine dark
// joints. Keep the central returns behind the entire playable wall.
FVector Buttress(float Y, float Front, float Crest, float T, float Depth, float& Shade, float& Moss)
{
	const float Back = FMath::Max(T - 1.f, 0.f);
	const float Rise = FMath::Min(1.f, T);
	const float Central = Span(Y, WestEnd - 330.f, EastEnd + 330.f, 930.f);
	const float RimHeight = Rim(FMath::Clamp(Y, WestEnd, EastEnd));
	const float Lip = FMath::Lerp(Crest, FMath::Max(Crest, RimHeight + 84.f), Central);
	const float Top = Lip + 73.f * Noise(.0026f * Y, .75f) + 27.f * Noise(.011f * Y, .81f);
	const float Z = FMath::Lerp(Apron(Front, Y) - 460.f, Top, Rise);
	const float Flank = Noise(.0011f * Y, .00094f * Z);
	const float Grain = Noise(.012f * Y, .022f * Z);
	const float Split = Noise(.0036f * (Y + .19f * Z) + .28f * Flank, .00024f * Z);
	const float Joint = 1.f - FMath::SmoothStep(.015f, .126f, FMath::Abs(Split));
	const float Beds = Noise(.00055f * Y, .0043f * (Z - .26f * Y) + .13f * Grain);
	const float Bench = FMath::SmoothStep(-.083f, .052f, Beds);
	const float Slab = FMath::SmoothStep(-.11f, .076f, Split);
	const float Crown = FMath::SmoothStep(.93f, 1.f, Rise);
	const float Weather = Noise(.0037f * Y, .0031f * Z);
	const float Fold = 190.f * Flank + 144.f * Slab + 52.f * Bench + 69.f * Joint
		+ 58.f * Weather + 17.f * Grain + 141.f * Crown;
	const float Face = Front + Fold;
	const float X = FMath::Lerp(Face, FMath::Max(842.f, Face), Central) + Back * Depth;
	float H = Z;
	if (Back > 0.f)
	{
		H += FMath::SmoothStep(0.f, .14f, Back) * (129.f + 164.f * Noise(.0012f * X, .00098f * Y));
		H = FMath::Lerp(H, Crag::Ground(X, Y, EClimbLevel::Haller) - 445.f, FMath::SmoothStep(.28f, 1.f, Back));
	}
	Shade = (.93f + .37f * Weather + .21f * Grain - .14f * Bench) * (1.f - .62f * Joint);
	Moss = FMath::SmoothStep(.31f, .69f, .48f * Weather + .41f * Beds + .62f * Back);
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

void Talus(Crag::FSurface& Hills)
{
	// Broad, angular fallen blocks between the birches. Keep an opening
	// at the approach and the entire length of the path below the cliff.
	FRandomStream Random(19240);
	for (int32 I = 0; I < 52; ++I)
	{
		const float Y = Random.FRandRange(WestEnd - 630.f, EastEnd + 1180.f);
		const float X = Random.FRandRange(-3080.f, -1150.f);
		if (FMath::Abs(Y) < 510.f || (X < -2160.f && Y < -4950.f)) continue;
		const float Width = Random.FRandRange(68.f, 251.f);
		const float Height = Width * Random.FRandRange(.57f, 1.62f);
		const float Z = Apron(X, Y);
		const float Phase = Random.FRandRange(.23f, 2.92f);
		const FLinearColor Stone = FMath::Lerp(FLinearColor(.121f, .119f, .109f),
			FLinearColor(.283f, .194f, .142f), Random.FRand());
		// Split-off slabs retain their planar joint faces. Break off two
		// opposing corners and tip the upper plane across the bedding.
		const FVector Along(FMath::Cos(Phase), FMath::Sin(Phase), 0.);
		const FVector Across(-Along.Y, Along.X, 0.);
		const float Pitch = Random.FRandRange(-.36f, .36f);
		const float Tilt = Random.FRandRange(-.43f, .43f);
		const float Taper = Random.FRandRange(.48f, .93f);
		const FVector2f Corners[] = {{-.72f,-.43f},{-.22f,-1.f},{.74f,-.85f},
			{.71f,.64f},{.32f,1.f},{-.64f,.85f}};
		FVector Bottom[6], Top[6];
		for (int32 J = 0; J < 6; ++J)
		{
			const FVector2f C = Corners[J];
			const FVector Offset = (C.X * Along + C.Y * Across) * Width;
			Bottom[J] = FVector(X, Y, Z - Width * .82f) + Offset;
			Top[J] = FVector(X, Y, Z + Height * (.83f + C.X * Pitch + C.Y * Tilt))
				+ Taper * Offset + .32f * Width * Along;
		}
		for (int32 J = 0; J < 6; ++J)
		{
			const int32 K = (J + 1) % 6;
			const FLinearColor Face = Stone * (.58f + .19f * Noise(X + J, Y * .01f));
			const int32 Start = Hills.Section.ProcVertexBuffer.Num();
			Hills.Point(Bottom[J], Face * .3f);
			Hills.Point(Bottom[K], Face * .3f);
			Hills.Point(Top[J], Face);
			Hills.Point(Top[K], Face);
			Hills.GridCell(Start + 3, 1, true);
		}
		const int32 Lid = Hills.Section.ProcVertexBuffer.Num();
		for (const FVector& P : Top) Hills.Point(P, Stone * .8f);
		for (int32 J = 1; J < 5; ++J) Hills.Triangle(Lid, Lid + J + 1, Lid + J);
	}
}
}
