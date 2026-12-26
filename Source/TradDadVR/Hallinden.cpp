#include "Hallinden.h"

#include "ClimbForest.h"
#include "CragSurface.h"

namespace Hallinden
{
using Crag::Noise;
using Crag::Span;

// The first break and the rim are independent. The middle steps up
// above the two lower exits on each side. Keeping a short level lip at
// each exit gives the hands room to mantle on either side of the slot.
FSection SectionAt(float Y)
{
	struct FStation { float Y, X, FirstBreak, Rim; };
	constexpr FStation Front[] = {
		{-1740, 382, 628, 4110}, {-1600, 184, 714, 4320}, {-1505, -42, 749, 4350},
		{-1430, -67, 807, 4590}, {-1390, 82, 832, 4510}, {-1340, 97, 850, 4630},
		{-1260, -109, 831, 4750}, {-1134, -182, 857, 4910}, {-1102, -176, 912, 5235},
		{-1005, -128, 950, 5460}, {-953, -111, 956, 5500}, {-927, -106, 956, 5500},
		{-901, -108, 956, 5500}, {-789, -141, 938, 5475}, {-715, -132, 939, 5500},
		{-619, -106, 949, 5500}, {-540, -81, 957, 5500}, {-455, -65, 967, 5520},
		{-363, -20, 980, 5500}, {-293, 13, 982, 5500}, {-258, 24, 982, 5500},
		{-226, 10, 982, 5500}, {-207, 1, 978, 5500}, {-158, -11, 999, 5500},
		{-141, -7, 1000, 5500}, {-110, 0, 1000, 6000}, {110, 0, 1000, 6000},
		{161, -21, 979, 5660}, {235, -41, 954, 5500}, {281, -36, 956, 5500},
		{313, -32, 956, 5500}, {348, -39, 956, 5500}, {422, -66, 965, 5500},
		{503, -97, 971, 5500}, {594, -66, 983, 5500}, {712, -89, 995, 5500},
		{812, -125, 1008, 5525}, {911, -84, 1006, 5500}, {949, -42, 1006, 5500},
		{984, -44, 1006, 5500}, {1055, -121, 1026, 5520}, {1121, -190, 986, 5575},
		{1210, -207, 969, 5680}, {1270, -162, 912, 5710}, {1350, 125, 902, 5540},
		{1384, 97, 870, 5540}, {1492, -82, 824, 5680}, {1570, -29, 810, 5710},
		{1650, 162, 783, 5660}, {1740, 345, 768, 5510}
	};
	int32 I = 1;
	while (I + 1 < UE_ARRAY_COUNT(Front) && Y > Front[I].Y) ++I;
	const auto& A = Front[I - 1];
	const auto& B = Front[I];
	const float T = FMath::Clamp((Y - A.Y) / (B.Y - A.Y), 0.f, 1.f);
	return {FMath::Lerp(A.X, B.X, T), FMath::Lerp(A.FirstBreak, B.FirstBreak, T),
		FMath::Lerp(A.Rim, B.Rim, T)};
}

// The two grids approach one common plane before the fine face turns
// into the hillside. Keep the same dip on the neighbouring books.
float Shoulder(float Y, float Z)
{
	return 32.f + .038f * Z + 18.f * Noise(.0029f * Y, .0013f * Z);
}

// Pin each major cleft to a column of the hill mesh. Gather the two
// banks around its floor so a narrow shaded joint survives on the
// half-metre grid, even where it jogs from one inclined plane to another.
void Fault(float Spacing, float Z, float& X, float& Y, float& Light)
{
	struct FCleft { float Y, Low, High, Drift, Offset, Depth; };
	constexpr FCleft Joints[] = {
		{-8030, 1270, 2480, 54, 59, 25}, {-7130, 310, 2380, 90, -84, 49},
		{-5820, 1690, 3070, -61, 47, 24}, {-4925, 1460, 4120, 265, 50, 65},
		{-4100, 2190, 4230, -107, -91, 45}, {-3210, 175, 3575, 185, 172, 80},
		{-2530, 1530, 3450, -39, 36, 26}, {-1870, 2590, 5735, -184, 59, 65},
		{2130, 430, 5230, 249, -61, 53}, {3050, 2920, 5390, -109, -72, 32},
		{3870, 4560, 6250, 82, 133, 57}, {4810, 1260, 6840, 259, 84, 88},
		{5480, 4100, 5750, -30, -94, 24}, {6140, 2690, 5670, -121, -68, 42},
		{7040, 3750, 7010, 176, -163, 63}, {8170, 1620, 5810, -66, -78, 28}
	};
	for (const FCleft& Cut : Joints)
	{
		const float D = Y - Cut.Y;
		const int32 Banks = Cut.Depth < 38.f ? 4 : 7;
		if (FMath::Abs(D) > Spacing * (Banks + .5f)) continue;
		const int32 Bank = FMath::RoundToInt(D / Spacing);
		const float T = FMath::Clamp((Z - Cut.Low) / (Cut.High - Cut.Low), 0.f, 1.f);
		const float Turn = .43f + .29f * Noise(.002f * Cut.Y, 4.f);
		const float Bend = FMath::Clamp((T - Turn) * 9.f, 0.f, 1.f);
		const float Lean = Cut.Drift * (T - .5f) + Cut.Offset * (Bend - .5f)
			+ 18.f * Noise(.01f * Cut.Y, .004f * Z);
		const int32 Distance = FMath::Abs(Bank);
		const float Weight = FMath::Min(1.f, float(Banks + 1 - Distance) / Banks);
		Y += Weight * Lean;
		const float Open = Span(Z, Cut.Low, Cut.High, 290.f);
		if (Distance == 1) Y -= Bank * Spacing * (.93f - .003f * Cut.Depth) * Open;
		X += Open * (Distance ? -.35f * Cut.Depth * Weight * FMath::Sign(Bank) : Cut.Depth);
		Light *= 1.f - Open * (Distance == 0 ? .89f : Distance == 1 ? .004f * Cut.Depth : .04f * Weight);
		break;
	}
}

// The same strata pass through the climbable panels, the far face
// and the short cliff under the right-hand wood. A dark underside
// follows the crossing under the headwall of Highway to Hell.
FLinearColor Granite(float Y, float Z, float Mineral)
{
	const float Dip = Z + .206f * Y;
	const float Vein = Noise(.0017f * Y, .0028f * Dip);
	const float Bed = Dip + 41.f * Vein;
	const float Rain = Noise(.006f * Y + .0002f * Z, .00052f * Z);
	const float Wet = FMath::SmoothStep(.21f, .49f, Rain + .19f * Vein);
	const float Stain = Noise(.0031f * Y - .0003f * Z, .00073f * Z);
	const float Streak = FMath::SmoothStep(.24f, .59f, .74f * Stain + .4f * Rain + .2f * Vein);
	const float Pale = Span(Bed, 2610, 2660, 42) + Span(Bed, 3740, 3754, 18)
		+ Span(Bed, 5030, 5075, 65);
	const float Roof = Span(Bed, 3890, 3990, 41) * Span(Y, -330, 895, 380);
	const float Oxide = FMath::SmoothStep(-.2f, .37f, Vein + .25f - .51f * Mineral);
	const FLinearColor Rock = FMath::Lerp(FLinearColor(.212f, .206f, .213f),
		FLinearColor(.275f, .223f, .227f), Oxide);
	return Rock * (1.f + .29f * Pale - .24f * Wet - .28f * Streak) * (1.f - .58f * Roof);
}

// Shallow sheeting joints dip rightwards across the taller, near
// vertical books. These offsets are cut into the contact mesh itself.
void Plates(float Y, float Z, float Weather, float& Relief, float& Shade)
{
	const float Dip = Z + .206f * Y + 6.f * Weather;
	const float Joint = Y - .049f * Z + 3.f * Weather;
	const float Corner = Span(Joint, -1080, -962, 31);
	const float Right = Span(Y + .026f * Z, 1095, 1340, 74);
	const float Roof = Span(Dip, 3978, 4210, 22) * Span(Y, -275, 830, 80);
	const float Side = FMath::SmoothStep(80.f, 197.f, FMath::Abs(Y));
	const float Upper = FMath::SmoothStep(790.f, 1130.f, Z);
	const float West = Span(Dip, 1280, 2650, 36) * Span(Y, -1640, -472, 120);
	const float Block = Span(Dip, 3150, 3710, 23) * Span(Joint, -1020, -455, 45);
	const float Cap = Span(Dip, 4860, 5150, 30) * Span(Y, -507, 1100, 100);
	const float Face = FMath::Max(Upper, FMath::SmoothStep(660.f, 930.f, FMath::Abs(Y)));
	Relief += Side * Face * (58.f * Corner - 61.f * Right - 27.f * West
		- 29.f * Block - 44.f * Roof - 24.f * Cap);
	Shade *= 1.f - Face * (.33f * Corner + .21f * Block + .24f * Roof);
}

// The open pasture runs down the approach. Its irregular margins
// are shared between the ground colour, planting and elevation.
float Meadow(float X, float Y)
{
	const float Wobble = 370.f * Noise(.00067f * X, .00049f * Y);
	return FMath::SmoothStep(1120.f, 2410.f, -X + Wobble) *
		Span(Y + Wobble, -3560.f + .16f * X, 2090.f - .29f * X, 780.f);
}

// A lower cliff and a sloping shelf of woodland obscure the foot of
// the high right buttress. The crest rolls back into the main ridge.
void Terrace(Crag::FSurface& Mesh, FProcMeshSection& Woods)
{
	constexpr int32 Rows = 19;
	FRandomStream Pines(1381);
	Mesh.Grid(157, Rows + 11, [&](int32 I, int32 J)
	{
		const float Y = 1400.f + I * 52.f;
		const float T = FMath::Min(1.f, float(J) / Rows);
		const float Back = FMath::Max(0.f, (J - Rows) / 11.f);
		const float TerraceWidth = Span(Y, 3430, 7230, 2010);
		const float Flank = Noise(.00089f * Y, 2.8f);
		const float Shelf = Noise(.0029f * Y + T * .26f, .99f);
		const float Block = Noise(Y * .006f, T * 4.7f + .0021f * Y);
		const float Face = TerraceWidth * (1620.f + 420.f * Flank + 126.f * Shelf + 36.f * Block);
		const float X = FMath::Lerp(-315.f - Face + 146.f * T, 375.f, Back);
		const float Soil = Crag::Ground(X, Y, EClimbLevel::Hallinden);
		const float Rock = TerraceWidth * (1270.f + .16f * (Y - 3200.f)
			+ 420.f * Flank + 156.f * Shelf + 47.f * Block);
		const float Z = FMath::Lerp(Soil - 340.f, Rock + 490.f * Back, T * TerraceWidth);
		const FLinearColor Stone = Granite(Y, Z, .5f + Block);
		const float Turf = FMath::SmoothStep(.02f, .34f, Back + .17f * Block);
		Mesh.Point({X, Y, Z}, FMath::Lerp(Stone, FLinearColor(.051f, .077f, .033f), Turf)
			* (.8f + .29f * Block + .34f * Shelf));
		if (J < Rows || (J - Rows) % 3 || Z < 165.f || Pines.FRand() > .31f) return;
		// Root the pines on the drawn shelf. Thicker stands fill the
		// hollows, with smaller trees on the exposed outer lip.
		const FVector Root(X, Y, Z);
		const float H = Pines.FRandRange(590.f, 1320.f) * (.66f + Back * .48f - .15f * Shelf);
		ClimbForest::Add(Woods, Pines, ClimbForest::EPlant::Pine, Root, H, J == Rows ? 1 : 0);
		ClimbForest::Add(Woods, Pines, ClimbForest::EPlant::Juniper, Root, .22f * H, 0);
	});
}
}
