#include "CragWall.h"
#include "ElCapRoute.h"

namespace ElCap
{
using Crag::Noise;

// On Upper Enduro the left bank breaks off in a short, flatter facet.
// The last draw before the runout hangs down this face. Keep its stud
// at the surveyed -25 cm offset, well outside the finger seam.
static constexpr float EnduroStud = 63190.f;
static float EnduroFacet(EClimbLevel Level, float Y, float Z)
{
	if (Level != EClimbLevel::Freerider || FMath::Abs(Z - EnduroStud) > 84.f) return 0.f;
	return Crag::Span(Y, -44.f, -16.f, 11.f) * Crag::Span(Z - EnduroStud, -48.f, 14.f, 36.f);
}

// On the last moves out of the lower dihedral, and where the steep
// wall switches sides in Changing Corners, a narrow strip of crystals
// follows the sealed fracture before the next finger locks appear.
static float Transfer(EClimbLevel Level, float Z)
{
	if (Level != EClimbLevel::ElCapitan) return 0.f;
	return Z < 57200.f ? Crag::Span(Z, 56113.f, 56728.f, 143.f) : Crag::Span(Z, 77511.f, 77944.f, 166.f);
}

// Broad joint planes can be followed across blank panels. Only part of a
// plane is open. The rest continues as a wrinkle, or an overhanging edge.
// Keep the two bolt backplates and the hanging draws clear of chips.
// Fade to normal rock a palm's width beyond the hardware.
static float BoltClearance(float Y, float Z)
{
	if (FMath::Abs(Y) > 61.f || Z < Belays[0]) return 1.f;
	const float H = Z - Bottom(PitchAt(Z));
	return 1.f - Crag::Span(H, 106.f, 170.f, 40.f) * Crag::Span(Y, -31.f, 37.f, 24.f);
}

// The Great Roof splits along several intersecting flakes. Distances
// follow the underside from the approach crack to the right-hand corner.
// The lip dies into solid granite between flakes. Depth is measured from
// the back of the undercut, independently of any top-facing edge.
static Crag::FJoint GreatRoofLip(float Along, float Z)
{
	struct FBreak { float Y, Lift, Depth, Crest; };
	static constexpr FBreak Trace[] = {
		{-31,-7,0,0}, {-7,-3,6,1}, {14,1,11,2}, {42,3,8,0}, {54,0,0,0},
		{73,-4,0,0}, {82,-10,8,2}, {103,-16,13,4}, {119,-18,8,1}, {128,-18,0,0},
		{144,-5,0,0}, {153,-2,10,0}, {175,-1,8,0}, {192,-3,7,0}, {202,-4,0,0},
		{216,-14,0,0}, {226,-18,12,3}, {240,-15,13,3}, {255,-7,0,0},
		{268,-5,0,0}, {282,-6,9,0}, {310,1,13,3}, {323,3,0,0}, {336,-8,0,0},
		{357,-8,8,0}, {383,0,11,0}, {398,4,7,0}, {413,0,0,0}
	};
	if (Along <= Trace[0].Y || Along >= Trace[UE_ARRAY_COUNT(Trace) - 1].Y) return {Z, 0, 0, 0};
	int32 I = 1;
	while (Along > Trace[I].Y) ++I;
	const auto& A = Trace[I - 1];
	const auto& B = Trace[I];
	const float T = (Along - A.Y) / (B.Y - A.Y);
	const float Split = FMath::Lerp(A.Depth, B.Depth, T);
	const float Chip = Noise(Along * .073f, 4.7f);
	const float Dip = FMath::Lerp(A.Lift, B.Lift, T) + 1.15f * Chip;
	return {Z + Dip, FMath::Lerp(A.Crest, B.Crest, T), Split * (1.f + .18f * Chip), 0.f};
}

static Crag::FJoint GreatRoofJoint(float Y, float Z, float H)
{
	if (H == 0.f) return GreatRoofLip(Y, Z);
	// The crack below the roof provides its own jams. Leave the opposite
	// bank bare where a flake has broken off. The first handoff on the
	// exit reaches right, the next catches the small horn to the left.
	auto Chip = [&](float Centre, float Length, float Depth, float Dip)
	{
		const float Dist = Y - Centre;
		const float Mask = Crag::Span(Dist, -Length, Length * .53f, Length * .75f);
		const float Weather = Noise(Y * .053f + .3f, H * .032f);
		const float Tilt = FMath::Clamp(Dist * Dip + 2.4f * Weather, -7.f, 7.f);
		const float Bend = Tilt * Crag::Span(Dist, -26.f, 24.f, 36.f);
		return Crag::FJoint{Z + Bend, (Depth + Weather * 2.2f) * Mask, 0.f, 0.f};
	};
	if (H < -95.f || (H > -57.f && H < 0.f)) return {Z, 0, 0, 0};
	if (H < 0.f) return Chip(-36.f, 19.f, 3.8f, .32f);
	if (H < 48.f) return {GreatRoof.Z + 34.f, 6.f * Crag::Span(Y, 11.f, 33.f, 9.f), 0.f, 0.f};
	if (H < 91.f) return Chip(-17.f, 9.f, 6.7f, -.23f);
	if (H < 120.f) return Chip(22.f, 16.f, 5.2f, .24f);
	return Chip(-18.f, 14.f, 6.f, -.17f);
}

Crag::FJoint Joint(EClimbLevel Level, float Y, float Z, float Exposed, float Low, float High)
{
	for (const auto& Rail : Traverses(Level))
	{
		const float H = Z - Rail.Z;
		if (FMath::Abs(H) > 140.f) continue;
		if (Level == EClimbLevel::ElCapitan) return GreatRoofJoint(Y, Z, H);
		const float Direction = FMath::Sign(Rail.ToY - Rail.FromY);
		const float Along = Direction * Y;
		const float Reach = FMath::Abs(Rail.ToY - Rail.FromY);
		if (H == 0.f)
		{
			// A curled underside beneath the roofs, a juggy lip on
			// the Round Table. Carry it across all the closed seams.
			const float RailMask = Crag::Span(Along, -38.f, Reach + 47.f, 38.f);
			const float Flake = RailMask * (1.f + .14f * Noise(.031f * Y, Z / 77.f));
			return {Z, Flake * (Rail.RoofDepth ? 5.2f : 8.6f), Rail.RoofDepth ? Flake * 9.8f : 0.f, 0.f};
		}
		// Steps around the lip only appear on the *exit* side. Keep
		// the beds level through the sharp bend in these columns.
		const float Across = Along + Reach * FMath::SmoothStep(6.f, 61.f, H);
		const float Side = 27.f * Noise(Z / 22.f, 7.13f);
		const float ReachY = H > 0.f ? Across - Reach : Along;
		const float Chip = Noise(ReachY * .047f, Z / 31.f);
		if (Rail.Z < Belays[1])
		{
			// On Freeblast, short flakes climb one bank at a time
			// before the crack turns under the roof. The lips taper
			// irregularly and stay level through the traverse itself.
			const float Shift = H < 0.f ? (H < -73.f ? -24.f : 19.f) : (H < 78.f ? -19.f : 23.f);
			const float D = ReachY - Shift - .64f * Side;
			const float Cover = Crag::Span(D, -14.f, 11.f + 4.f * Chip, 14.f);
			const float Dip = (H < 0.f || H > 65.f) ? FMath::Clamp(.013f * D * Side + 2.8f * Chip, -6.f, 6.f) : 0.f;
			return {Z + Dip * Cover, (5.7f + 2.18f * Chip) * Cover, 0.f, 0.f};
		}
		const float Cover = Crag::Span(ReachY, Side - 30.f, Side + 35.f, 19.f);
		return {Z, (5.8f + 1.26f * Chip) * Cover, 0.f, 0.f};
	}

	// Oblique bands of exfoliation carry several neighbouring beds with
	// them. Limit the rate of change with height so beds cannot cross.
	const float Warp = .39f * FMath::Min(Z - Low, High - Z);
	const float Rise = Warp * Noise(.0064f * Y, .0083f * Low);
	const float Dip = 6.7f * Noise(.0061f * Y, .0047f * Z) + 1.94f * Noise(.035f * Y, .018f * Z);
	const float Break = Noise(.008f * Y + .0013f * Z, .047f * Z + .31f);
	const float Strata = Noise(.0037f * Y - .0025f * Z, .0014f * Z);
	// Give the lower cracks more nearby flakes for a shake-out or a
	// handoff. Higher up the same planes more often close flush.
	const float Hard = Z / Height;
	const float Seal = .24f + .31f * Strata + .28f * (Hard - .54f);
	const float Split = FMath::SmoothStep(Seal + .14f, Seal + .29f, Break);
	const float Cut = FMath::SmoothStep(Seal, Seal + .17f, Break);
	const float Roof = FMath::SmoothStep(.45f, .61f, -Break + .12f * Strata);
	float Rock = Exposed * BoltClearance(Y, Z + Rise + Dip) * FMath::SmoothStep(0.f, 127.f, Crag::ExtentY - FMath::Abs(Y));
	Rock *= 1.f - EnduroFacet(Level, Y, Z + Rise + Dip);
	// A through-going fracture cannot also be a step repeated across
	// the inside and outside of the same thin sheet.
	if (const auto* Sheet = FlakeAt(Level, Z))
		Rock *= 1.f - Sheet->Cover(Z) * Crag::Span(Y * Sheet->Bank, 49, 159, 13);
	const float Flake = 1.f + .56f * Noise(.015f * Y, .0057f * Z);
	Crag::FJoint Bed{Z + Rise + Dip, Rock * (4.8f * Cut + 7.9f * Split) * Flake,
		Rock * Roof * 9.5f, Rock * Split, .56f + 1.08f * Noise(.029f * Y, .04f * Z)};
	const auto Move = MoveAt(Level, Z, 82.f);
	if (Move == EMove::Crack || FMath::Abs(Y) > 620.f) return Bed;
	if (Level == EClimbLevel::Freerider && Move == EMove::Wide && Z > Bottom(7) && Z < Top(9))
	{
		// In the Hollow Flake, Ear and Monster the swollen banks
		// shed isolated spalls. Where the joint closes down to fists
		// most of the edge has worn away. Never repeat a whole bed
		// across the gap or stretch its tail down behind the blade.
		const float Wing = 1.f - FMath::SmoothStep(52.f, 92.f, FMath::Abs(Y));
		if (!Wing) return Bed;
		const float Width = Read(Survey(Level)[Main], Z).Width;
		const float Open = FMath::SmoothStep(9.12f, 10.36f, Width);
		const float Side = Noise(Z * .041f, 2.61f) < 0.f ? -1.f : 1.f;
		const float CutY = Noise(Z * .055f, 6.81f);
		const float Tilt = Noise(Z * .031f, .34f);
		const float Along = Y * Side;
		const float D = Along - (24.f + 12.f * CutY);
		const float Chip = Noise(Y * .095f, Z * .031f);
		const float Rind = Crag::Span(D + 2.1f * Chip, -7.f, 6.f + 5.f * Tilt, 7.f + 3.f * CutY);
		const float Tail = Crag::Span(D, 2.f, 18.f + 9.f * CutY, 8.f);
		const float Shear = FMath::Clamp(D * (.59f * Tilt - .08f) + 2.5f * Chip, -6.8f, 6.8f);
		const float Tip = FMath::Max(Rind, Tail * (.35f + .37f * Chip));
		const float Wear = FMath::Lerp(.21f, 1.f, Open) * (5.63f + 2.3f * Chip + 1.16f * CutY);
		const float Return = Y > 0.f && Z < Top(8) ? 1.f - FMath::SmoothStep(28.f, 37.f, Y) : 1.f;
		Bed.Shelf = FMath::Lerp(Bed.Shelf, Rock * Wear * Tip * Return, Wing);
		Bed.Z = FMath::Lerp(Bed.Z, Z + .65f * Dip + Shear, Wing);
		Bed.Roof *= 1.f - Wing;
		Bed.Split *= 1.f - Wing;
		return Bed;
	}
	// Shallow, staggered crystal edges replace jams on polished rock.
	// The longer runouts higher up have fewer secondary flakes within
	// reach. Preserve the positive slab angle between the little lips.
	const bool bSlab = Move == EMove::Slab;
	const bool bJug = Move == EMove::Jugs;
	const float Side = Noise(Z * .041f, 2.61f) < 0.f ? -1.f : 1.f;
	const float Along = Y * Side;
	const float Crossover = Transfer(Level, Z);
	const float Centre = 28.f - 8.f * Crossover + (21.f - 13.f * Crossover) * Noise(.059f * Z, 3.25f);
	const float Length = 13.f + 9.f * Noise(.081f * Z, 5.45f) - 3.f * Hard;
	const float MainEdge = Crag::Span(Along, Centre - Length, Centre + Length, 11.f);
	const float Other = 34.f + 29.f * Noise(.043f * Z, 1.14f);
	const float Second = Crag::Span(-Along, Other - 9.f, Other + 12.f, 9.f) *
		FMath::SmoothStep(-.16f + .51f * Hard, .18f + .51f * Hard, Noise(.062f * Z, 9.2f));
	const float Size = bSlab ? 3.25f : bJug ? 8.4f : 5.9f - 1.35f * Hard;
	const float Purchase = (Size + 1.18f * Crossover) * (1.f + .24f * Noise(.046f * Y, Z / 95.f));
	const float Cover = 1.f - FMath::SmoothStep(bSlab ? 395.f : 68.f, bSlab ? 610.f : 116.f, FMath::Abs(Y));
	// Broken crystals continue as faint steps beyond the handholds.
	// Let their ends rise and fall independently across the slab.
	const float Chips = .47f * FMath::SmoothStep(.04f, .52f, Break) * FMath::SmoothStep(32.f, 79.f, FMath::Abs(Y));
	const float Bent = .69f * Dip + 4.4f * Noise(.018f * Y + .021f * Z, Z / 38.f);
	Bed.Z = FMath::Lerp(Bed.Z, Z + Bent, Cover);
	Bed.Shelf = FMath::Lerp(Bed.Shelf, Rock * Purchase * FMath::Max3(MainEdge, Second, Chips), Cover);
	Bed.Roof *= 1.f - Cover;
	Bed.Split *= 1.f - Cover;
	return Bed;
}

// Each small exposed arris wears at its own angle. Use the same lateral
// coordinates all along the pitch, even when streaming replaces a tile.
// The measured pinch of a split and the six Great Roof flakes are fixed.
void Rake(float Y, const Crag::FJoint& Bed, int32 Step, float& Z, float& Projection)
{
	if (Step == 0 || Step > 3 || Bed.Shelf < .25f || Bed.Split > 0.f ||
		FMath::Abs(Bed.Z - GreatRoof.Z) < 144.f) return;
	const float Coarse = Noise(.023f * Y + .0047f * Bed.Z, .014f * Bed.Z);
	const float Fine = Noise(.047f * Y, .041f * Bed.Z + 2.7f);
	const float Open = FMath::SmoothStep(.25f, 2.35f, Bed.Shelf);
	const float T = Step == 1 ? .2f : Step == 2 ? .62f : 1.f;
	// Flatter polish on short ripples. A deeper lip may tip outwards
	// into a palm smear or rise back behind the fingertip.
	const float Radius = .36f + .29f * Fine;
	const float Rise = FMath::Clamp(Bed.Shelf * (.013f + .21f * Coarse + .142f * Fine), -1.6f, 1.53f);
	const float Roll = Step == 1 ? .38f : Step == 2 ? .52f : .64f;
	Z += Open * (Radius * (Step == 1 ? .82f : 1.f) + T * Rise - Roll);
	Projection -= Open * Bed.Shelf * (Step == 1 ? .112f : Step == 2 ? .21f : 0.f) * Fine;
}

// Cool fine-grained patches in warmer grey granite. Rain streaks run
// down the large planes independently of the pitches and fracture grid.
FLinearColor GraniteColor(float Y, float Z)
{
	const float Cloud = Noise(.00185f * Y + .00074f * Z, .00118f * Z);
	const float Film = Noise(.0083f * Y + Cloud * .31f, .0019f * Z);
	const float Runoff = Noise(.0032f * Y + .19f * Film, .00034f * Z + 5.3f);
	const float Water = FMath::SmoothStep(.23f, .64f, Runoff + .25f * Film);
	const float Rust = FMath::SmoothStep(.21f, .6f, -Cloud + .27f * Film);
	const float Pale = FMath::SmoothStep(70500.f, 87400.f, Z);
	const FLinearColor Base = FMath::Lerp(FLinearColor(.407f, .397f, .377f), FLinearColor(.47f, .464f, .45f), Pale);
	const FLinearColor Feldspar = FMath::Lerp(Base, FLinearColor(.39f, .31f, .235f), Rust);
	return FMath::Lerp(Feldspar, FLinearColor(.129f, .134f, .142f), Water) * (1.f + .18f * Film + .16f * Cloud);
}

FVector Edge(int32 Side, float Z, EClimbLevel Level)
{
	// A smooth outside boundary is shared with the two huge flanks.
	// Keep the centimetre-scale kinks confined to the actual climb.
	const auto& Shaft = Survey(Level)[Main];
	const int32 P = PitchAt(Z);
	const float A = Bottom(P), B = Top(P);
	// The larger flanks and the climbing bands subdivide these same
	// straight spans. Even grazing rays can't see sky at their boundary.
	auto Corner = [&](float Lip)
	{
		const float Angle = Side < 0 ? 175.f : 271.f;
		const float Roll = FMath::SmoothStep(0.f, 1400.f, Lip);
		const float X = Angle + 114.f * Noise(Lip / 3150.f, 3.13f * Side) * Roll + 76.f * Roll;
		return FVector(X, Side * Crag::ExtentY + Read(Shaft, Lip).Offset, Lip);
	};
	FVector Boundary = FMath::Lerp(Corner(A), Corner(B), (Z - A) / (B - A));
	Boundary.Z = Z;
	return Boundary;
}

// Horizontal section from the main seam to the next joint on the
// outside of a detached sheet. Traverse the main wall, round the root,
// return along the BACK of the flake, then turn over the exposed nose.
// Thus the hand, eye and rope can actually enter the gap from the side.
static void TurnSheet(FVector& P, const FVector& Middle, const FVector& Outer,
	const FFlake& Leaf, float D, float Z, float& Shade, float& Surface)
{
	const float Weight = Leaf.Cover(Z);
	const float Drift = Noise(Z * .0049f, Leaf.Bank + .46f);
	const float Slant = Noise(Z * .0018f, 4.71f);
	const float H = (Z - Leaf.Base) / (Leaf.Crown - Leaf.Base);
	const float Root = 139.f + 8.f * Slant;
	const float Tip = 41.f + 24.f * Slant - 12.f * H + 7.f * Drift;
	const float Gap = Leaf.Clearance * (1.f + .14f * Drift + .078f * Slant);
	const float Skin = Leaf.Thickness * (1.f + .28f * Slant + .15f * Drift);
	const float Width = (Outer.Y - Middle.Y) * Leaf.Bank;
	float X, Y;
	if (D <= 55.f)
	{
		// Keep the first 30 cm beside the mouth at hand scale.
		const float T = FMath::Max(0.f, (D - 30.f) / 25.f);
		Y = D + (Root - 55.f) * T * T;
		X = -.021f * Y;
	}
	else if (D <= 65.f)
	{
		const float T = (D - 55.f) / 10.f;
		Y = Root + 16.f * T * (1.f - T);
		X = FMath::Lerp(-.021f * Root, -Gap * .94f, T);
	}
	else if (D <= 106.f)
	{
		const float T = (D - 65.f) / 41.f;
		Y = FMath::Lerp(Root, Tip, T);
		X = -Gap * (.94f + .06f * T);
	}
	else if (D <= 124.f)
	{
		const float T = (D - 106.f) / 18.f;
		Y = Tip - (22.f + 11.f * Drift) * T * (1.f - T);
		X = -Gap - Skin * T;
	}
	else
	{
		const float End = FMath::Abs(Leaf.Bank < 0.f ? Seams[Main - 1] : Seams[Main + 1]);
		// Ease the stretched outside of the blade back to the
		// original sampling interval at the outboard joint.
		const float U = (D - 124.f) / (End - 124.f);
		const float T = U + U * U * (1.f - U) * (1.f - (End - 124.f) / (Width - Tip));
		Y = FMath::Lerp(Tip, Width, T);
		X = FMath::Lerp(-Gap - Skin, float(Outer.X - Middle.X), T)
			- (7.f + 21.f * Drift) * T * (1.f - T);
	}
	const float Shadow = Crag::Span(D, 52.f, 78.f, 31.f);
	const float Back = Crag::Span(D, 70.f, 104.f, 9.f);
	Shade *= 1.f - Weight * (.59f * Shadow + .24f * Back);
	Surface *= 1.f - .88f * Weight * Crag::Span(D, 45, 144, 21);
	P.X = FMath::Lerp(P.X, Middle.X + X, Weight);
	P.Y = FMath::Lerp(P.Y, Middle.Y + Leaf.Bank * Y, Weight);
}

static FVector Panel(EClimbLevel Level, const Crag::FColumn& C, float Z, bool bAboveLip,
	float& Shade, float& Surface)
{
	const auto Cracks = Survey(Level);
	const auto& Slot = *C.Crack;
	const int32 I = int32(&Slot - Cracks.GetData());
	const int32 Side = C.Y < Slot.Y ? -1 : 1;
	const int32 J = I + Side;
	const bool bEnd = !Cracks.IsValidIndex(J);
	auto Centre = [&](int32 N)
	{
		const auto& Other = Cracks[N];
		const auto S = Read(Other, bAboveLip && N == Main ? Z + .02 : Z);
		return FVector(S.Relief, Other.Y + S.Offset, Z);
	};
	const FVector A = Centre(I);
	const FVector B = bEnd ? Edge(Side, Z, Level) : Centre(J);
	const double Span = (bEnd ? Side * Crag::ExtentY : Cracks[J].Y) - Slot.Y;
	const double T = (C.Y - Slot.Y) / Span;
	FVector P = FMath::Lerp(A, B, T);
	if (I == Main || J == Main)
	{
		// Blend the real 90 cm step back into intact rock within the ends
		// of each ledge. Leave an upright wall behind the bolt plates.
		const int32 Pitch = PitchAt(Z);
		const float Landing = FMath::Min(Z - Bottom(Pitch), Top(Pitch) - Z);
		const float Near = 1.f - FMath::SmoothStep(185.f, 354.f, Landing);
		const float Bank = FMath::SmoothStep(70.f, 103.f, FMath::Abs(C.Y));
		const FVector& Middle = I == Main ? A : B;
		const FVector& Outer = I == Main ? B : A;
		P.X = FMath::Lerp(P.X, FMath::Lerp(Middle.X, Outer.X, Bank), Near);
		P.Y = FMath::Lerp(P.Y, Middle.Y + C.Y, Near * (1.f - Bank));
		if (const auto* Leaf = FlakeAt(Level, Z); Leaf && C.Y * Leaf->Bank > 0.f)
			TurnSheet(P, Middle, Outer, *Leaf, FMath::Abs(C.Y), Z, Shade, Surface);
		const auto Corner = CornerAt(Level, Z);
		if (Corner.Amount > 0.f)
		{
			// A narrow throat at the back widens into two shoe planes.
			// The cleft has much steeper returns and a body-width floor.
			const float D = FMath::Abs(C.Y);
			const float S = C.Y > 0.f ? 1.f : -1.f;
			const float Bend = Noise(Z * .0078f, .74f);
			const float Weight = Corner.Amount * (1.f - FMath::SmoothStep(71.f, 159.f, D));
			const float Roll = Transfer(Level, Z) * (1.f - FMath::SmoothStep(27.f, 68.f, D));
			const float Slope = (.85f + S * (.84f * Corner.Bias + .128f * Bend)) * (1.f - .61f * Roll);
			const float Throat = 31.f + 4.f * Bend;
			const float Depth = Corner.bCleft ? (83.f + 17.f * S * Bend) * FMath::SmoothStep(Throat, Throat + 24.f, D) :
				Slope * FMath::Max(0.f, FMath::Min(91.f, D) - 9.f);
			P.X = FMath::Lerp(P.X, Middle.X - Depth, Weight);
			P.Y = FMath::Lerp(P.Y, Middle.Y + C.Y, Weight);
			Shade *= 1.f - .34f * Weight * (1.f - FMath::SmoothStep(4.f, Corner.bCleft ? 53.f : 34.f, D));
			Surface *= 1.f - .68f * Weight;
		}
		// The corner recedes diagonally from the lip. The first hand-length
		// beside the exit slot stays clear even under the deepest roof.
		for (const auto& Rail : Traverses(Level))
		{
			const float H = Z - Rail.Z;
			if (!Rail.RoofDepth || H < 64.f || H > 910.f || C.Y * (Rail.FromY - Rail.ToY) <= 0.f) continue;
			const float Chip = Noise(.018f * H, .023f * C.Y);
			const float Sweep = FMath::SmoothStep(115.f, 430.f, H);
			const float ReturnY = 90.f + 62.f * Sweep + 13.f * Chip;
			const float End = FMath::SmoothStep(17.f + 22.f * Sweep, ReturnY, FMath::Abs(C.Y));
			P.X = FMath::Lerp(FMath::Lerp(Middle.X, Outer.X, End), P.X, FMath::SmoothStep(167.f, 910.f, H));
		}
	}
	return P;
}

void Point(Crag::FSurface& Mesh, EClimbLevel Level, const Crag::FColumn& Column, float Z, float Projection, float Recess, bool bAboveLip)
{
	FProcMeshVertex& Vertex = Mesh.Section.ProcVertexBuffer.Emplace_GetRef();
	SetPoint(Mesh, Vertex, Level, Column, Z, Projection, Recess, bAboveLip);
	Mesh.Section.SectionLocalBox += Vertex.Position;
}

// Carry the broken ends of the lip up into overlapping plates and down
// into the wall below. Work in rock space here, since the buried seam
// sweeps from the approach to the exit behind this section of granite.
static void RoofPlates(FVector& P, FLinearColor& Color, const FTraverse& Roof)
{
	const float H = P.Z - Roof.Z;
	const float Y = P.Y - Roof.FromY;
	const float Cover = Crag::Span(Y, -40.f, 445.f, 89.f) * Crag::Span(H, -88.f, 90.f, 51.f);
	if (Cover <= 0.f) return;
	// Protect the measured walls of the open approach and exit cracks.
	const float Bank = FMath::SmoothStep(12.f, 53.f, FMath::Abs(H < 0.f ? Y : float(P.Y) - Roof.ToY));
	const float Rough = Noise(.024f * Y, .023f * H + 8.6f);
	const float Shear = Y - .37f * H + 6.f * Rough;
	const float Cross = Y + .61f * H - 4.5f * Rough;
	const float Break = Crag::Span(Shear, 73.f, 120.f, 17.f) + Crag::Span(Shear, 265.f, 309.f, 21.f);
	const float Rib = Crag::Span(Cross, 154.f, 187.f, 9.f) + Crag::Span(Cross, 352.f, 387.f, 16.f);
	const float Scarp = FMath::SmoothStep(-8.f, 18.f, H + Rough * 10.f);
	const float Plate = (Break * 10.f + Rib * 7.f) * Scarp;
	const float Face = Noise(.008f * Y + .0021f * H, H * .012f);
	const float Root = FMath::Min(1.f, 4.f * (Break * (1.f - Break) + Rib * (1.f - Rib)));
	const float Wear = Cover * Bank * (1.f - Crag::Span(H, 10.f, 22.f, 7.f));
	P.X += Wear * (FMath::Lerp(2.4f, 9.f, FMath::SmoothStep(12.f, 69.f, FMath::Abs(H))) * Face
		+ 1.8f * Rough - Plate);
	Color *= 1.f + Wear * (.17f * Face + .09f * Rough + .09f * Break - .19f * Root);
}

void SetPoint(const Crag::FSurface& Mesh, FProcMeshVertex& Vertex, EClimbLevel Level, const Crag::FColumn& Column,
	float Z, float Projection, float Recess, bool bAboveLip)
{
	const FClimbCrack& Crack = *Column.Crack;
	const int32 K = FMath::Abs(Column.Offset);
	const float Side = Column.Offset < 0 ? -1.f : 1.f;
	auto Emit = [&](FVector P, FLinearColor Color)
	{
		if (Level == EClimbLevel::ElCapitan && FMath::Abs(Z - GreatRoof.Z) < 141.f) RoofPlates(P, Color, GreatRoof);
		Mesh.SetPoint(Vertex, P, Color);
		const float Distance = FMath::Abs(Column.Y - Crack.Y);
		Vertex.Color.A = FMath::RoundToInt(255.f * (1.f - FMath::SmoothStep(76.f, 159.f, Distance)));
	};
	if (K <= Crag::MouthColumn)
	{
		const auto S = Read(Crack, bAboveLip && Crack.Y == 0.f ? Z + .02 : Z);
		const float Inset = Crag::Inset[K];
		const double X = S.Relief + S.Rise * Inset - (1.f - S.Rise) * Projection;
		const FVector2D Edges = Opening(Crack, S, X);
		const double Y = K == 0 ? Crack.Y + S.Offset : Side < 0.f ? Edges.X : Edges.Y;
		const float AO = K == Crag::MouthColumn ? .81f : .024f + .42f * FMath::Square(1.f - Inset / FClimbCrack::Depth);
		Emit({X, Y, Z}, GraniteColor(Y, Z) * FMath::Lerp(1.f, AO, S.Rise));
		return;
	}

	float Shade = 1.f, Surface = 1.f;
	FVector P = Panel(Level, Column, Z, bAboveLip, Shade, Surface);
	if (K < Crag::FirstColumn)
	{
		const auto S = Read(Crack, Z);
		const FVector2D Edges = Opening(Crack, S, S.Relief);
		P.Y += Side * .5 * (Edges.Y - Edges.X) * (Crag::FirstColumn - K) / (Crag::FirstColumn - Crag::MouthColumn);
	}
	const float Y = P.Y;
	const float Grain = Noise(.073f * Y, .105f * Z);
	const float Fracture = Noise(.014f * Y + .005f * Z, .0167f * Z);
	const float Block = Noise(.0031f * Y - .00094f * Z, .0032f * Z);
	const float Slant = (.0038f * Y + .0013f * Z);
	const float Flake = Noise(Slant, .0034f * Z) + .048f * Fracture;
	const float Seam = 1.f - FMath::SmoothStep(.006f, .04f, FMath::Abs(Flake));
	const float Plate = FMath::SmoothStep(.002f, .044f, Flake) * (1.f - FMath::SmoothStep(.11f, .43f, Flake));
	const float D = FMath::Abs(Column.Y - Crack.Y);
	float Free = FMath::SmoothStep(0.f, 32.f, D) * FMath::SmoothStep(0.f, 124.f, Crag::ExtentY - FMath::Abs(Column.Y));
	float Weather = 0.f;
	for (const auto& Rail : Traverses(Level))
	{
		const float H = Z - Rail.Z;
		if (H < 0.f || H > 690.f) continue;
		// Water streaks mustn't follow the buried seam as it sweeps across
		// the unbroken panel above the hand traverse.
		Free *= 1.f - Crag::Span(H, 5.f, 62.f, 9.f);
		const float Reach = (Rail.ToY - Y) * FMath::Sign(Rail.ToY - Rail.FromY);
		Weather = Crag::Span(Reach, 92.f, 745.f, 59.f) * Crag::Span(H, 103.f, 346.f, 77.f) *
			FMath::SmoothStep(0.f, 195.f, Rail.RoofDepth);
	}
	const float Erode = Free * FMath::SmoothStep(0.f, 114.f, FMath::Min(Height - Z, Z));
	const float Break = .52f * Grain + 1.93f * Fracture + 7.7f * Block + 1.33f * Seam - 4.8f * Plate;
	// Glacial polish softens the blocks between the small raised lips.
	// Retain the mottling in the grain so blank rock still has scale.
	const float Polish = 1.f - Read(Crack, Z).Rise;
	P.X += BoltClearance(Column.Y, Z) * (Surface * (1.f - .72f * Polish + 2.4f * Weather) * Erode * Break - Projection);
	const float Facet = EnduroFacet(Level, Column.Y, Z);
	if (Facet > 0.f)
	{
		const auto Axis = Read(Survey(Level)[Main], EnduroStud);
		const double Plane = Axis.Relief - 9. + .11 * (Y - Axis.Offset + 25.) - .033 * (Z - EnduroStud);
		P.X = FMath::Lerp(P.X, Plane, Facet);
	}
	const float Light = 1.f + Free * (.14f * Fracture + .09f * Grain - .44f * Seam + .09f * Plate - .12f * Weather);
	Emit(P, GraniteColor(Y, Z) * (Shade * Light) * (1.f - .86f * Recess));
}
}
