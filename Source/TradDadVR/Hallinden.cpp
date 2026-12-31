#include "Hallinden.h"

#include "ClimbCrack.h"
#include "ClimbForest.h"
#include "ClimbingCrag.h"
#include "CragWall.h"

namespace Hallinden
{
using Crag::Noise;
using Crag::Span;

float Foot(float Y)
{
	// An inclined apron, a short bench under the double crack, then
	// the rising traverse to the eastern trees and the last corner.
	if (Y < 1140.f) return EttanBase * FMath::Clamp((Y - 480.f) / 660.f, 0.f, 1.f);
	if (Y < 1560.f) return EttanBase;
	if (Y < 4530.f)
	{
		const float T = (Y - 1560.f) / 2970.f;
		return FMath::Lerp(EttanBase, CornerBase, T) + 35.f * FMath::Sin(T * 2.f * UE_PI);
	}
	return CornerBase * (1.f - FMath::SmoothStep(5930.f, 7900.f, Y));
}

float HighwayShift(float Z)
{
	// Most of the leftward travel occurs between belays. Keep a plumb
	// section through the first lip and through the last mantle.
	return -580.f * FMath::Clamp((Z - 1120.f) / 3970.f, 0.f, 1.f);
}

float Margin(float Y)
{
	return FMath::Min(Y - WestEnd, EastEnd - Y);
}

// The first break and the rim are independent. The middle steps up
// above the two lower exits on each side. Keeping a short level lip at
// each exit gives the hands room to mantle on either side of the slot.
FSection SectionAt(float Y)
{
	struct FStation { float Y, X, FirstBreak, Rim; };
	constexpr FStation Front[] = {
		{WestEnd,350,792,4420}, {-5360,101,811,4670}, {-5160,-35,862,5040},
		{-4920,-181,918,5300}, {-4670,-173,963,5490}, {-4560,-129,988,5500},
		{Tango,-121,988,5500}, {-4450,-114,988,5500}, {-4200,-53,949,5530},
		{-4010,-36,931,5480}, {-3900,-72,913,5480}, {-3740,-129,940,5500},
		{Flake,-66,961,5500}, {-3450,-55,962,5500}, {-3200,-141,951,5520},
		{-2990,-164,966,5550}, {-2750,-125,985,5520}, {-2590,-48,997,5500},
		{-2475,10,1000,5500}, {Prismaster,12,1000,5500}, {-2405,6,1000,5500},
		{-2190,-23,983,5510}, {-1940,-18,976,5550}, {-1770,-145,951,5550},
		{-1510,-201,927,5510}, {-1360,-95,915,5490}, {-1150,-46,932,5560},
		{-908,-110,957,5500}, {-789,-141,938,5475}, {-715,-132,939,5500},
		{-619,-106,949,5500}, {-540,-81,957,5500}, {-455,-65,967,5520},
		{-363,-20,980,5500}, {-293,13,982,5500}, {-258,24,982,5500},
		{-226,10,982,5500}, {-207,1,978,5500}, {-158,-11,999,5500},
		{-141,-7,1000,5500}, {-110,0,1000,6000}, {110,0,1000,6000},
		{161,-21,979,5660}, {235,-41,954,5500}, {281,-36,956,5500},
		{313,-32,956,5500}, {348,-39,956,5500}, {422,-66,965,5500},
		{503,-97,971,5500}, {594,-66,983,5500}, {712,-89,995,5500},
		{812,-125,1008,5525}, {911,-84,1006,5500}, {1060,-174,1000,5500},
		{1150,-136,1000,5500}, {1210,-98,1000,5500}, {Ettan,-97,1000,5500},
		{Twin,-99,1000,5500}, {1345,-97,1000,5500}, {1560,-133,982,5500},
		{1750,-105,981,5540}, {2020,-61,968,5540}, {2250,-136,962,5510},
		{2520,-192,955,5520}, {2710,-213,973,5560}, {2950,-78,993,5600},
		{3280,-109,1000,5540}, {3510,-211,998,5540}, {3680,-78,962,5530},
		{3860,-42,947,5500}, {4190,-153,953,5530}, {4420,-226,951,5500},
		{4620,-248,979,5500}, {4820,-181,1000,5500}, {4888,-130,1000,5500},
		{Corner,-128,1000,5500}, {4952,-131,1000,5500}, {5050,-196,987,5520},
		{5310,-237,976,5650}, {5470,-273,980,5680}, {5630,-44,986,5780},
		{EastEnd,354,1010,5700}
	};
	int32 I = 1;
	while (I + 1 < UE_ARRAY_COUNT(Front) && Y > Front[I].Y) ++I;
	const auto& A = Front[I - 1];
	const auto& B = Front[I];
	const float T = FMath::Clamp((Y - A.Y) / (B.Y - A.Y), 0.f, 1.f);
	return {FMath::Lerp(A.X, B.X, T), FMath::Lerp(A.FirstBreak, B.FirstBreak, T),
		FMath::Lerp(A.Rim, B.Rim, T) + Foot(Y)};
}

// The two grids approach one common plane before the fine face turns
// into the hillside. Keep the same dip on the neighbouring books.
float Shoulder(float Y, float Z)
{
	return 32.f + .038f * Z + 18.f * Noise(.0029f * Y, .0013f * Z);
}

// Model the walls that meet the slots in the same grid as the hand
// contacts. Local Y follows the surveyed line as it turns up the crag.
void CornerBlocks(const FClimbCrack& Seam, float Y, float Z, float Weather,
	float& Relief, float& Shade, FLinearColor& Tint)
{
	const float D = Y - Seam.Y;
	if (FMath::Abs(D) > 370.f) return;
	const float Across = D + 4.f * Weather;
	const float Cover = Span(D, -218, 218, 148);
	const float Dip = Z + .18f * D + 5.f * Weather;
	const FLinearColor Moss(.63f, .73f, .47f);
	// Intersect a long, leaning ridge with two unequal fracture planes.
	// The ridge feathers to a point where the planes meet. Use the same
	// falloff for the cut and its shadow so the sharp end reads in granite.
	auto Plate = [&](float Along, float From, float To, float Lean, float Width)
	{
		const float AcrossBed = Along + Lean * (Dip - .5f * (From + To)) + 1.7f * Weather;
		const float Ridge = FMath::Min(.37f * (AcrossBed - 21.f), .17f * (Width - AcrossBed));
		const float End = FMath::Min(.17f * (Dip - From - .61f * Along), .41f * (To - Dip + .25f * Along));
		const float Raised = FMath::Max(0.f, FMath::Min(Ridge, End)) * FMath::SmoothStep(17.f, 44.f, Along);
		Relief -= Raised;
		Shade *= 1.f - .17f * FMath::SmoothStep(.2f, 4.f, Raised) * (1.f - FMath::SmoothStep(3.f, 10.f, Raised));
	};
	if (Seam.Y == Prismaster)
	{
		// A shallow right-facing book dissolves into the slab within
		// a forearm's reach. Keep the final roof on the right.
		const float Side = FMath::SmoothStep(-5.f, 15.f, Across);
		const float Depth = FMath::Min(49.f, FMath::Abs(D)) * Span(D, -52, 48, 108);
		const float CornerWall = Span(Z, 388, 4920, 265);
		const float Lap = Span(Dip, 440, 1170, 31) * Span(Across, -194, -16, 29);
		const float Shelf = Span(Dip, 1210, 1510, 16);
		const float Roof = Span(Dip, 4730, 5060, 18) * Span(Across, 23, 280, 34);
		Relief -= Cover * (Depth * (.06f + .32f * Side) * CornerWall + 12.f * Lap + 22.f * Shelf + 42.f * Roof);
		Plate(-D, 3205.f, 3638.f, .17f, 136.f);
		Plate(D, 3440.f, 3907.f, -.22f, 169.f);
		Plate(-D, 3710.f, 4095.f, -.11f, 108.f);
		Plate(D, 4050.f, 4544.f, .13f, 125.f);
		Shade *= 1.f - Cover * (.13f * Side * CornerWall + .3f * Roof);
		Tint = FMath::Lerp(Tint, Moss, .49f * Shelf * Span(Across, -158, -67, 55));
	}
	else if (Seam.Y == Ettan || Seam.Y == Twin)
	{
		// A string of discrete chockstones divides the two openings.
		// The alternating recessed courses expose their top edges.
		const float Stone = Span(Y, Ettan + 7, Twin - 7, 6);
		const float Bed = Z + .31f * (Y - Ettan) + Weather * 3.f;
		const float End = Span(Bed, 345, 680, 10) + Span(Bed, 1100, 1340, 9)
			+ Span(Bed, 1705, 1940, 12) + Span(Bed, 2160, 2350, 10)
			+ Span(Bed, 2410, 2620, 9) + Span(Bed, 3970, 4180, 11)
			+ Span(Bed, 4430, 4620, 8) + Span(Bed, 4930, 5120, 14);
		const float Crux = Span(Z, CruxBottom, CruxTop, 60.f);
		const float Return = Span(Y, Twin + 28, Twin + 149, 51);
		Relief = FMath::Lerp(Relief, -8.f - 15.f * End + Weather * 4.f, Stone);
		Relief -= 18.f * Return * Span(Dip, 1340, 2460, 62);
		if (Seam.Y == Ettan) Plate(-D, 1840.f, 2260.f, -.18f, 137.f);
		else Plate(D, 2016.f, 2455.f, .16f, 116.f);
		Relief *= 1.f - .86f * Crux * Cover;
		Shade *= 1.f - .22f * Stone * (1.f - End);
		Tint = FMath::Lerp(Tint, FLinearColor(1.2f, 1.04f, .79f), Stone * End);
	}
	else if (Seam.Y == Corner)
	{
		// A chockstone, the broad break at twenty metres, then a darker
		// groove interrupted by tawny, staggered blocks near the rim.
		const float Stop = Span(Dip, 228, 312, 10) * Span(Across, -45, 54, 17);
		const float Break = Z + .047f * D;
		const float Shelf = Span(Break, 1290, 1988, 24);
		const float Lip = Span(Break, 1830, 1988, 12) * Span(Across, 24, 288, 33);
		const float Niche = Span(Break, 2008, 2130, 26) * Span(Across, -210, 135, 45);
		const float Groove = Span(Z, 2160, 4190, 254);
		const float Return = FMath::Min(48.f, FMath::Abs(D)) * (D < 0.f ? .07f : .26f) * Groove
			* Span(D, -50, 58, 117);
		const float Block = Span(Across, 16, 238, 29) * (Span(Dip, 4050, 4450, 21)
			+ Span(Dip, 4660, 4920, 23) + Span(Dip, 5025, 5390, 19));
		Relief -= Cover * (21.f * Stop + 18.f * Shelf + 9.f * Lip - 10.f * Niche + Return + 24.f * Block);
		Shade *= 1.f - Cover * (.13f * Groove + .21f * Niche);
		Tint = FMath::Lerp(Tint, Moss, .46f * Block + .26f * Lip);
	}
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
// follows the crossing under the headwall of Sideways to Hell.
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
	const float Recess = Span(Joint, -1080, -962, 31);
	const float Right = Span(Y + .026f * Z, 837, 968, 62);
	const float Roof = Span(Dip, 3978, 4210, 22) * Span(Y, -275, 830, 80);
	const float Side = FMath::SmoothStep(80.f, 197.f, FMath::Abs(Y));
	const float Upper = FMath::SmoothStep(790.f, 1130.f, Z);
	const float West = Span(Dip, 1280, 2650, 36) * Span(Y, -1640, -472, 120);
	const float Block = Span(Dip, 3150, 3710, 23) * Span(Joint, -1020, -455, 45);
	const float Cap = Span(Dip, 4860, 5150, 30) * Span(Y, -507, 1100, 100);
	const float Face = FMath::Max(Upper, FMath::SmoothStep(660.f, 930.f, FMath::Abs(Y)));
	Relief += Side * Face * (58.f * Recess - 61.f * Right - 27.f * West
		- 29.f * Block - 44.f * Roof - 24.f * Cap);
	Shade *= 1.f - Face * (.33f * Recess + .21f * Block + .24f * Roof);
}

// The open pasture runs down the approach. Its irregular margins
// are shared between the ground colour, planting and elevation.
float Meadow(float X, float Y)
{
	const float Wobble = 370.f * Noise(.00067f * X, .00049f * Y);
	return FMath::SmoothStep(1120.f, 2410.f, -X + Wobble) *
		Span(Y + Wobble, -3560.f + .16f * X, 2090.f - .29f * X, 780.f);
}

// Fissures retain small pockets of soil on the lap of Prize Master,
// the broken right wall of Tvåan and the high steps of I Tredje Hand.
// Place the roots on the rendered edges. Both detail levels sample
// row 0 and row 3 of each bed. Reserve shrubs for the shared columns.
void LedgePlants(FProcMeshSection& Woods, TConstArrayView<FClimbBand> Bands)
{
	using namespace ClimbForest;
	FRandomStream Growth(1751);
	for (int32 U = 0; U < Crag::Stride; ++U)
	{
		const auto Column = Crag::ColumnAt(U - Crag::HalfColumns, EClimbLevel::Hallinden);
		const auto& Slot = *Column.Crack;
		if (Slot.Y != Prismaster && Slot.Y != Twin && Slot.Y != Corner) continue;
		if (!FMath::IsWithinInclusive(FMath::Abs(Column.Y - Slot.Y), 68.f, 311.f)) continue;
		for (const auto& Band : Bands)
		{
			const auto& V = Band.Surface().ProcVertexBuffer;
			for (int32 Row = 0; Row < Band.Rows; Row += Crag::RowsPerBed)
			{
				const FVector& A = V[Row * Crag::Stride + U].Position;
				const FVector& B = V[(Row + 3) * Crag::Stride + U].Position;
				const double Depth = B.X - A.X;
				if (Depth < 6. || FMath::Abs(B.Z - A.Z) > .41 * Depth) continue;
				const double H = A.Z - Slot.BaseZ;
				const bool bTerrace = Slot.Y == Corner && H > 1940. && H < 2010. && FMath::Abs(Column.Y - Slot.Y) > 118.f;
				const bool bBlock = Slot.Y == Corner && H > 4110. && H < 5350.;
				const bool bLap = Slot.Y == Prismaster && A.Z > 1100. && A.Z < 1560.;
				const bool bStack = Slot.Y == Twin && H > 2200. && H < 2470.;
				if (!bTerrace && !bBlock && !bLap && !bStack) continue;
				const double Across = (A.Y - Slot.Point(A.Z).Y) * (bLap ? -1. : 1.);
				if (Across < 78. || Across > 275.) continue;
				const int32 Count = bTerrace ? 4 : 2;
				for (int32 I = 0; I < Count; ++I)
				{
					const FVector Root = FMath::Lerp(A, B, Growth.FRandRange(.16f, .73f));
					const EPlant Plant = bTerrace && U % 3 == 0 && I == 0 ? EPlant::Juniper :
						Growth.FRand() < .28f ? EPlant::Fern : EPlant::Grass;
					const float Height = Plant == EPlant::Juniper ? 34.f : Growth.FRandRange(10.f, 24.f);
					Add(Woods, Growth, Plant, Root, Height, 1);
				}
			}
		}
	}
}

// One continuous apron from the meadow to the eastern woods. The
// approach, climber and rope all stand on the same triangles. Only
// index the sloping tread, leaving the steep edge open to the field.
void Terrace(Crag::FSurface& Mesh, FProcMeshSection& Woods, FCragWalk& Walk)
{
	constexpr int32 Rows = 27, Columns = 395;
	const int32 Start = Mesh.Section.ProcIndexBuffer.Num();
	FRandomStream Pines(1381);
	Mesh.Grid(Columns, Rows + 24, [&](int32 I, int32 J)
	{
		const float Y = 100.f + I * 20.f;
		const float T = FMath::Min(1.f, float(J) / Rows);
		const float Back = FMath::Max(0.f, (J - Rows) / 24.f);
		const float Rise = Foot(Y);
		const float TerraceWidth = FMath::SmoothStep(330.f, 4030.f, Y);
		const float Flank = Noise(.00089f * Y, 2.8f);
		const float Shelf = Noise(.0029f * Y + T * .26f, .99f);
		const float Block = Noise(Y * .006f, T * 4.7f + .0021f * Y);
		const float Face = TerraceWidth * (539.f + 214.f * Flank + 95.f * Shelf + 42.f * Block);
		const float X = FMath::Lerp(-861.f - Face + 132.f * T, 160.f, Back);
		const float Soil = Crag::Ground(X, Y, EClimbLevel::Hallinden);
		const float Edge = FMath::SmoothStep(352.f, 835.f, -X) * FMath::SmoothStep(0.f, 910.f, Rise);
		const float Tread = Rise + Edge * (-61.f + 41.f * Flank + 26.f * Shelf + 19.f * Block)
			- 250.f * FMath::SmoothStep(7270.f, 7890.f, Y) - 25.f * (1.f - FMath::SmoothStep(441.f, 480.f, Y));
		const float Z = FMath::Lerp(Soil - 280.f, Tread, T);
		if (J == Rows) Walk.TerraceLip.Emplace(X, Y, Z);
		const FLinearColor Stone = Granite(Y, Z, .5f + Block);
		const float Turf = FMath::SmoothStep(-.043f, .22f, Back + .13f * Block) * (.44f + .56f * Edge);
		Mesh.Point({X, Y, Z}, FMath::Lerp(Stone, FLinearColor(.051f, .077f, .033f), Turf)
			* (.8f + .29f * Block + .34f * Shelf));
		if (J < Rows || (J - Rows) % 5 || X > -650.f || TerraceWidth < .08f || Pines.FRand() > .052f) return;
		// Root the pines on the drawn shelf. Thicker stands fill the
		// hollows, with smaller trees on the exposed outer lip.
		const FVector Root(X, Y, Z);
		const float H = Pines.FRandRange(335.f, 820.f) * (.81f + Back * .48f - .15f * Shelf);
		Walk.Block(Root, 26.f);
		ClimbForest::Add(Woods, Pines, ClimbForest::EPlant::Pine, Root, H, J == Rows ? 1 : 0);
		ClimbForest::Add(Woods, Pines, ClimbForest::EPlant::Juniper, Root, .22f * H, 0);
	});
	Walk.Index(Mesh.Section, FCragWalk::Terrace, Start + Rows * Columns * 6);
}
}
