#include "BirchSlab.h"
#include "BirchLesson.h"
#include "BohusFractures.h"

namespace BirchSlab
{
using namespace Crag;

// Work in the unrolled sheet, before the upright faults displace it.
// The grid reference Z is in thousandths of the rim, Y and throw in cm.
// Carry the tilt through the neighbouring rock so rows cannot cross.
static float Dip(float Y, float Z)
{
	auto Tilt = [=](float Centre, float Slope)
	{
		return FMath::Clamp((Y - Centre) * Slope, -42.f, 42.f);
	};
	return Tilt(-564, -.49f) * Span(Y, -745, -381, 100) * Span(Z, 398, 490, 158)
		+ Tilt(-359, .58f) * Span(Y, -514, -205, 95) * Span(Z, 657, 736, 165)
		+ Tilt(-139, -.43f) * Span(Y, -246, -62, 63) * Span(Z, 248, 308, 128)
		+ Tilt(47, -.39f) * Span(Y, -49, 176, 77) * Span(Z, 389, 448, 159)
		+ Tilt(237, .61f) * Span(Y, 143, 374, 82) * Span(Z, 536, 612, 144)
		+ Tilt(481, -.63f) * Span(Y, 373, 583, 88) * Span(Z, 327, 375, 131)
		+ Tilt(558, .45f) * Span(Y, 437, 734, 72) * Span(Z, 712, 806, 151);
}

FJoint Joint(const FColumn& Column, float Z, int32 Layer)
{
	if (Z == 0.f || Z == 1000.f) return {Z, 0, 0, 0};
	const float Y = Column.Y;
	const auto& Seam = *Column.Crack;
	const float D = Y - Seam.Y;
	const float Wear = Noise(.023f * Y, .026f * Z);
	const float Facet = Noise(.013f * (Y + .31f * Z), .071f * Z + 7.6f);
	const float Drift = 17.f * Noise(.006f * Y, .004f * Z) + 4.f * Wear;
	float H = Z + Dip(Y, Z) + Drift * Span(Z, 94, 890, 87);
	// Most of the granite is intact. Small scales weather out on one
	// bank, often disappearing into the middle of a much broader plane.
	float Throw = FMath::Clamp((Facet - .13f) * 2.9f, 0.f, 1.f) * (5.4f + 3.2f * Wear);
	float Roof = FMath::Clamp((-Facet - .31f) * 3.2f, 0.f, 1.f) * (6.6f - 3.f * Wear);
	float Split = 0.f, Gap = 0.f;
	auto Break = [&](float Start, float End, float Depth, float Opening)
	{
		const float Cover = Span(Y + 4.f * Wear, Start, End, 19.f);
		if (!Cover) return;
		Throw = FMath::Lerp(Throw, Depth + 2.4f * Wear, Cover);
		Roof *= 1.f - Cover;
		Split = Opening > 0.f ? Cover : 0.f;
		Gap = Opening + 1.65f * Noise(.016f * Y, Z + 3.1f);
	};
	// Long fractures meet, turn or pinch out against different blocks.
	// Each open break is one folded surface, including its buried back.
	switch (int32(Z))
	{
	case 162: Break(-780, -650, 14, 3.2f); break;
	case 200: Break(-351, -319, 5, 0); Break(-191, -103, 9, 1.9f); Break(223, 383, 16, 3.3f); break;
	case 234: Break(349, 473, 11, 2.7f); break;
	case 265: Break(-771, -632, 10, 0); Break(21, 64, 8, 0); break;
	case 299: Break(-109, 13, 14, 3.1f); break;
	case 320: Break(-637, -532, 7, 0); Break(248, 283, 4, 0); break;
	case 357: Break(366, 674, 19, 4.7f); break;
	case 382: Break(-652, -486, 12, 2.9f); break;
	case 411: Break(-24, 136, 18, 4.5f); Break(-762, -647, 16, 2.1f); break;
	case 435: Break(109, 209, 7, 0); break;
	case 480: Break(-622, -459, 15, 3.7f); Break(529, 576, 7, 0); Break(191, 283, 7, 0); break;
	case 516: Break(-184, -41, 12, 2.3f); Break(155, 229, 9, 0); break;
	case 552: Break(-732, -642, 6, 0); Break(209, 439, 19, 5.2f); break;
	case 584: Break(565, 744, 18, 2.8f); Break(166, 272, 7, 0); break;
	case 611: Break(9, 117, 6, 0); Break(-719, -651, 9, 0); Break(237, 335, 6, 0); break;
	case 635: Break(-639, -583, 7, 0); break;
	case 658: Break(84, 259, 14, 3.3f); Break(-686, -621, 8, 0); break;
	case 681: Break(-637, -260, 19, 3.2f); break;
	case 707: Break(-786, -641, 9, 0); break;
	case 736: Break(371, 635, 18, 3.9f); Break(-638, -527, 6, 0); break;
	case 770: Break(-177, 64, 15, 2.4f); break;
	case 795: Break(-700, -465, 11, 0); break;
	case 827: Break(171, 413, 14, 2.1f); Break(-411, -262, 12, 2.8f); break;
	case 892: Break(-713, -613, 6, 0); break;
	}
	using P = FClimbCrack::EProfile;
	if (Seam.Profile == P::Slab && Seam.Y < 0.f)
	{
		// Thin flakes left in the blank slab above Switchback's bolt.
		const float Slab = Span(D, -56, 55, 17) * Span(Z, 337, 606, 62);
		const float Flake = Span((Layer & 1) ? D : -D, 13, 31 + 18 * Facet, 17);
		Throw = FMath::Lerp(Throw, (3.4f + 1.6f * Wear) * Flake, Slab);
		Roof *= 1.f - Slab;
		Split *= 1.f - Slab;
	}
	// The walk-up to Silver Birch and Climbing 101 share the first two
	// hand positions. Keep the reaches unchanged.
	const float First = Z == 136 ? Span(Y, -38, -23, 16) : Z == 162 ? Span(Y, 22, 43, 16) : 0.f;
	H = FMath::Lerp(H, Z, First);
	Throw = FMath::Lerp(Throw, 6.25f, First);
	Roof *= 1.f - First;
	if ((Seam.Profile == P::Practice || Seam.Profile == P::Parallel) && Seam.Y != 0.f)
	{
		const bool bFirst = Seam.Y < 0.f;
		const float Cover = Span(D, -40, 40, 22);
		const int32 Move = MakeConstArrayView(BirchLesson::Steps).IndexOfByKey(Z);
		const int32 Interval = Seam.Profile == P::Parallel ? 4 : 2;
		float Relief = 0.f;
		if (bFirst && Move != INDEX_NONE)
		{
			const float Along = D * BirchLesson::Side(Move);
			// A shallow broken tip and a broader root on opposite banks.
			const float Width = 32.f + 9.f * Facet;
			Relief = (BirchLesson::Crimp(Move) && Along > 0.f ? 2.38f : 6.5f + .7f * Wear)
				* Span(FMath::Abs(D), 9, FMath::Max(29.f, Width), 20);
		}
		else if (!bFirst && Layer % Interval == 0)
			Relief = (6.2f + 1.2f * Wear) * Span((Layer / Interval) % 2 ? D : -D, 12, 39, 18);
		const float Curve = (FMath::Abs(D) - 24.f) * (.11f + .16f * Facet) * FMath::Sign(D);
		H = FMath::Lerp(H, Z + Curve, Cover);
		Throw = FMath::Lerp(Throw, Relief, Cover);
		Roof *= 1.f - Cover;
		Split *= 1.f - Cover;
	}
	const float Free = FMath::SmoothStep(3.f, 16.f, FMath::Abs(D)) *
		(1.f - FMath::SmoothStep(716.f, 980.f, FMath::Abs(Y)));
	return {H, Free * Throw, Free * Roof, Free * Split, Gap};
}

// Section through successive plates. A narrow bevel meets an
// inclined facet, with a different rake at each end. The opposing roof
// returns towards the climber independently of the lower bank.
void Section(const FColumn& Column, const FJoint& Lower, const FJoint& Upper,
	int32 Step, float& Z, float& Projection, float& Recess)
{
	const float Y = Column.Y;
	const float T = float(Step) / RowsPerBed;
	const float Erosion = Noise(.037f * Y, .013f * Lower.Z);
	const float Grain = Noise(.011f * Y, .031f * Lower.Z);
	const float Depth = Lower.Shelf;
	const float Amount = FMath::SmoothStep(.22f, 2.35f, Depth);
	const float Split = Lower.Split;
	auto Nose = [](const FJoint& J) { return (.45f - .17f * J.Split) * J.Shelf + .52f * J.Roof; };
	const float Front = Nose(Lower);
	// Convert the vertical component back to sheet coordinates. A
	// worn facet can slope away from the hand or curl back over it.
	const float Scale = 1000.f / FMath::Max(260.f, Column.Top);
	const float Worn = Column.Crack->Profile == FClimbCrack::EProfile::Practice && Column.Crack->Y < 0.f
		? Span(FMath::Abs(Y - Column.Crack->Y), 16, 31, 12) : 0.f;
	const float Rake = FMath::Lerp(FMath::Lerp(.094f + .32f * Grain + .23f * Erosion,
		-.014f + .032f * Grain, Split), .045f + .06f * Grain, Worn);
	const float Radius = FMath::Lerp(.266f + .19f * Erosion, .21f + .06f * Erosion, Worn) * Amount;
	const float Heel = Radius + Depth * Rake;
	const float Even = FMath::Lerp(Lower.Z, Upper.Z, T);
	if (Step <= 3)
	{
		const float Run = Step == 0 ? 0.f : Step == 1 ? .17f + .07f * Grain : Step == 2 ? .56f + .14f * Erosion : 1.f;
		const float Rise = (Step == 0 ? 0.f : Step == 1 ? .84f : 1.f) * Radius + Depth * Run * Rake;
		Z = FMath::Lerp(Even, Lower.Z + Scale * Rise, Amount);
		Projection = Front - Depth * Run;
		Recess = Amount * Run * (.28f + .61f * Split);
		return;
	}
	const float S = (Step - 3.f) / (RowsPerBed - 3.f);
	Z = FMath::Lerp(Even, FMath::Lerp(Lower.Z + Scale * Heel, Upper.Z, S), Amount);
	Projection = FMath::Lerp(Front - Depth, Nose(Upper), FMath::Lerp(T, S, Amount));
	Recess = .28f * Amount * FMath::Square(1.f - S);
	if (Split > 0.f)
	{
		const float Lip = Lower.Z + Scale * (Heel + FMath::Max(1.05f, Lower.Widen));
		const float Overhang = Front - 1.4f + Grain * 1.6f;
		const float Above = FMath::Max(0.f, (Step - 6.f) / (RowsPerBed - 6.f));
		const float Back = Step == 4 ? 1.f : Step == 5 ? .13f : 0.f;
		const float Height = Lip + Scale * (Back * (.47f + .45f * Erosion) + (Step >= 6 ? .41f : 0.f));
		Z = FMath::Lerp(Z, FMath::Lerp(Height, Upper.Z, Above), Split);
		const float X = FMath::Lerp(Overhang, Front - Depth - .37f, Back);
		Projection = FMath::Lerp(Projection, FMath::Lerp(X, Nose(Upper), Above), Split);
		Recess = FMath::Lerp(Recess, .84f * Back + .12f * (1.f - Above), Split);
	}
	if (Step >= RowsPerBed - 2 && Upper.Roof > 0.f)
	{
		const bool bBack = Step == RowsPerBed - 2;
		const float Cut = FMath::SmoothStep(.2f, 3.f, Upper.Roof);
		const float Thickness = FMath::Min(Scale * (3.9f + 1.5f * Grain), .23f * (Upper.Z - Lower.Z));
		Z = FMath::Lerp(Z, Upper.Z - Thickness - (bBack ? 0.f : .53f + .35f * Erosion), Cut);
		Projection = FMath::Lerp(Projection, (bBack ? -.48f : .52f) * Upper.Roof, Cut);
		Recess = bBack ? .63f * Cut : 0.f;
	}
}

// The broad faces have a different dip to the small plates spalling off
// their edges. Measure along the unrolled sheet so the upright joints
// shear the whole bank and its return together.
static void Buttresses(float Y, float Z, float Wear, float& Relief, float& Shade)
{
	// First Step. The top block rests on a much narrower tilted foot.
	// The dark groove is on the outside of its right-hand fracture.
	static constexpr Bohus::FSlab West[] = {
		{39,260,5,-168,.13f,.19f,34}, {126,361,6,166,-.05f,-.21f,52},
		{218,381,159,265,.24f,.06f,-32}, {369,498,-9,-152,-.33f,.38f,43},
		{355,526,51,195,-.11f,-.14f,27}
	};
	// A smooth plane behind the bolt meets a low, broken lip. Above
	// the bolt the slab runs back into a pair of opposed corners.
	static constexpr Bohus::FSlab Ramp[] = {
		{41,129,11,153,.37f,.12f,31}, {257,401,12,-137,-.28f,-.11f,-29},
		{408,521,7,-178,.20f,.1f,47}, {403,576,16,134,-.16f,-.21f,37},
		{501,649,126,287,.11f,.22f,-35}
	};
	// The big wedge is bounded by the two branches of Double Take.
	// Its back is split off under a second, overhanging corner.
	static constexpr Bohus::FSlab East[] = {
		{57,173,10,170,.20f,-.12f,35}, {184,402,-2,179,.11f,-.24f,49},
		{277,458,22,-136,-.24f,.11f,-26}, {422,561,-13,-166,.03f,-.18f,38},
		{388,541,23,163,-.32f,.11f,-28}, {529,648,-14,214,.23f,.08f,44}
	};
	static constexpr Bohus::FSlab Mouth[] = {
		{42,218,14,194,-.19f,.15f,47}, {218,403,4,-154,-.11f,-.22f,42},
		{262,448,18,187,.36f,-.09f,-39}, {446,548,11,-170,.23f,.31f,31},
		{405,554,-6,162,-.06f,.34f,43}
	};
	if (Y < -360.f) Bohus::Outcrops(West, Y + 640.f, Z * .54f, Wear, Relief, Shade);
	if (Y < 70.f) Bohus::Outcrops(Ramp, Y + 285.f, Z * .64f, Wear, Relief, Shade);
	if (Y > 0.f) Bohus::Outcrops(East, Y - 228.f, Z * .67f, Wear, Relief, Shade);
	if (Y > 300.f) Bohus::Outcrops(Mouth, Y - 570.f, Z * .59f, Wear, Relief, Shade);
}

// Small scales tend to survive along the ends of the longer joints.
void Weather(const FColumn& Column, float Z, float Y, float Wear, float& Relief, float& Shade)
{
	struct FBlock
	{
		float Y, Z, HalfWidth, HalfHeight, Lean, Dip, Throw;
	};
	constexpr FBlock Blocks[] = {
		{-735, 302, 54, 74, -.17f, .52f, 9}, {-677, 672, 57, 91, .32f, -.34f, 11},
		{-543, 401, 49, 74, .26f, -.52f, 9},
		{-414, 208, 68, 154, .45f, .32f, 12}, {-410, 809, 93, 125, .35f, .53f, 17},
		{-216, 724, 51, 125, -.41f, .38f, 11}, {-98, 406, 70, 114, -.23f, -.37f, 18},
		{-62, 654, 47, 135, .23f, .45f, 10}, {85, 303, 79, 111, .36f, -.39f, 12},
		{134, 662, 76, 158, -.24f, .51f, 13}, {362, 483, 55, 75, -.32f, .63f, 12},
		{341, 786, 48, 101, .51f, .33f, 14}, {468, 239, 74, 108, .36f, -.63f, 16},
		{512, 534, 48, 93, .19f, -.45f, 12}, {666, 529, 54, 153, -.39f, .52f, 17}
	};
	const float U = Column.Y;
	if (FMath::Abs(U) > 875.f) return;
	Buttresses(U, Z, Wear, Relief, Shade);
	for (const auto& Block : Blocks)
	{
		const float V = Z - Block.Z, D = U - Block.Y;
		if (FMath::Abs(D) > Block.HalfWidth + 114.f || FMath::Abs(V) > Block.HalfHeight + 95.f) continue;
		const float Across = D - Block.Lean * V + 4.f * Wear;
		const float Up = (V - Block.Dip * D + 5.f * Wear) * .63f;
		const float Edge = FMath::Min3(Block.HalfWidth - FMath::Abs(Across),
			Block.HalfHeight * .63f - FMath::Abs(Up), Block.HalfWidth * 1.24f - FMath::Abs(.69f * Across + Up));
		if (Edge < -11.f) continue;
		const float Fissure = FMath::Max(0.f, 1.f - FMath::Abs(Edge + 1.f) / 6.7f);
		const float Corner = FMath::Max(0.f, Up - .38f * Across - .17f * Block.HalfHeight);
		const float Plane = FMath::Clamp((Edge + 4.f) / 10.f, 0.f, 1.f) *
			(.73f + .24f * Across / Block.HalfWidth + (.29f * Up - .56f * Corner) / Block.HalfHeight);
		Relief += 2.8f * Fissure - Block.Throw * Plane;
		Shade *= 1.f - .39f * Fissure;
	}
	// Narrow diagonal faults split from a main lip, fading where
	// the intervening plate thins. These use the displaced world Y.
	const float Grain = Noise(.051f * Y, .043f * Z);
	const float Vein = FMath::Abs(Noise(.009f * Y + .0043f * Z, .003f * Z + 14.f) + .032f * Grain);
	const float Cut = (1.f - FMath::SmoothStep(.002f, .031f, Vein)) * Span(Z, 120, 848, 96);
	Relief += 2.3f * Cut;
	Shade *= 1.f - .27f * Cut;
}
}
