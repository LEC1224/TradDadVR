#include "ElCapRoute.h"
#include "ClimbLedges.h"

namespace ElCap
{
// Hand-set lines in plan view. Y and X are the end of each pitch, not a
// cumulative translation. The two offsets pull the line toward the inside
// of a corner, or across the face and back onto a flake. All units are cm.
struct FPitch
{
	float Y, X;
	float Bend, Bulge;
	float Aperture, Swing;
	float West, East; // depth of each bank at the neighbouring fracture
};

static constexpr FPitch Nose[] = {
	{ 140, 190,  -76,  34, 4.65f, 1.12f,   48,  -32}, // lower slabs
	{ 420, 204,  122,  46, 4.28f, 1.33f,   26, -137},
	{ 814, 235,  156, -42, 3.65f, 1.55f,  -32,  -83}, // Sickle
	{ 192, 162,  -94, -75, 4.38f, 1.17f,   20,   22},
	{ 252, -19,  -33,  24, 6.05f, 1.54f,  -47,  -17}, // Stovelegs
	{ 477, 124,  -85,  93, 5.20f, 1.38f,  -26,   22},
	{ 594,  94,  113, -66, 4.21f, 1.78f,   43,   72}, // Dolt Tower
	{ 443, 265,   80,  64, 5.41f, 1.76f,  -76,   32},
	{ 123, 347, -133,  33, 5.78f, 1.92f, -138,  -16}, // Texas Flake
	{ 392, 276,  178,  49, 5.10f, 1.56f, -115,   32}, // Boot
	{-526, 248,   48, -22, 3.99f, 1.10f,   52,  -17}, // westward traverse
	{-674, 228,  -95,  48, 4.65f, 1.71f,  -54,  -24},
	{-525, 291, -118,  90, 4.20f, 1.39f, -144,  -89},
	{-854,  77,  -16, -48, 3.53f, 1.03f,   41,  -32},
	{-756,  41,  -70, -42, 4.20f, 1.23f,  -42,   27},
	{-333,-169, -117, 129, 3.83f, 1.40f,  -39,   46}, // Great Roof
	{-485, -14,   45,  36, 4.65f, 1.09f,   37, -105},
	{-112,  90,  136,  56, 3.94f, 1.68f, -152,   34}, // Changing Corners
	{-157,  94,  -98, -84, 5.12f, 1.71f,  -51,   14},
	{  36, 297,   63,  65, 4.74f, 1.04f,   22,   46}
};

// The 32 stretches of the southwest face are grouped into the original
// twenty leads so saved belays keep their meaning. The two downclimbs
// still gain height in the game. The Freeblast slabs recede into the wall.
static constexpr FPitch FreeRider[] = {
	{-176, 236,  -46,  18, 4.18f, 1.37f,   21,   44}, // Freeblast
	{-318, 684, -148,  12, 4.36f, 1.62f,   58,  -24},
	{ -58,1297,  154,  21, 3.64f, 1.37f,    5,   -9}, // slabs
	{ 271,1036,  113, -52, 5.84f, 1.67f, -109, -136}, // Half Dollar
	{ 382, 840,  -91,  46, 4.74f, 1.19f,  -18,  -90},
	{-164, 630,   42, -39, 4.21f, 1.42f,   44,   73}, // Heart Ledges
	{-397, 465,   96,  17, 3.95f, 1.51f,  -29,   25},
	{-832, 288,  -61, -30, 6.15f, 1.77f,  -31, -157}, // Hollow Flake
	{-285, 114,   74,  38, 4.77f, 1.35f,  -71, -126}, // The Ear
	{-526, -76,  -73,  49, 7.03f, 1.81f, -144,  -52}, // Monster Offwidth
	{-182,-202,   89, -29, 5.29f, 1.63f,   14,   66}, // Captain Rock Spire
	{  68,  12,  -44,  21, 4.29f, 1.38f,  -91,   46}, // Boulder Problem
	{ 276,  43,  -72, -67, 4.58f, 1.51f,  -36,  -55},
	{ 539, -64,   84, -25, 3.88f, 1.28f,   16, -162}, // Enduro Corner
	{ 628,-138,  -34, -42, 4.13f, 1.19f,   23, -153},
	{-202,-191,  -64,  22, 4.82f, 1.47f,  -38, -115}, // Round Table
	{-336,-126,  -96,  57, 5.03f, 1.23f,   56,  -86},
	{-308,  43,   51,  -9, 6.31f, 1.65f, -134,  -73}, // Scotty Burk
	{-413, 157,   82, -93, 5.89f, 1.90f, -122, -118}, // chimney
	{-226, 308,  -57,  43, 4.98f, 1.17f,   14,   -7}
};
static_assert(UE_ARRAY_COUNT(Nose) == PitchCount && UE_ARRAY_COUNT(FreeRider) == PitchCount);

static float Grain(float Z, float Phase)
{
	return FMath::PerlinNoise2D({Z, Phase});
}

const FFlake* FlakeAt(EClimbLevel Level, float Z)
{
	// Each leaf rises from an attached heel and merges again above its
	// crown. Texas, Hollow and the Ear admit a body behind the blade.
	static constexpr FFlake Texas{36360, 39210, -1, 53, 38};
	static constexpr FFlake Boot{41410, 43860, -1, 22, 23};
	static constexpr FFlake Pancake{72490, 74540, -1, 9, 14};
	static constexpr FFlake Hollow{33320, 35110, 1, 49, 31};
	static constexpr FFlake Ear{38090, 39910, 1, 54, 46};
	if (Level == EClimbLevel::ElCapitan)
	{
		if (Z > Texas.Base && Z < Texas.Crown) return &Texas;
		if (Z > Boot.Base && Z < Boot.Crown) return &Boot;
		if (Z > Pancake.Base && Z < Pancake.Crown) return &Pancake;
	}
	else if (Level == EClimbLevel::Freerider)
	{
		if (Z > Hollow.Base && Z < Hollow.Crown) return &Hollow;
		if (Z > Ear.Base && Z < Ear.Crown) return &Ear;
	}
	return nullptr;
}

FCorner CornerAt(EClimbLevel Level, float Z)
{
	auto Cut = [Z](float Low, float High, float Bias, bool bCleft = false) -> FCorner
	{
		if (Z <= Low || Z >= High) return {};
		const float W = FMath::SmoothStep(Low, Low + 342.f, Z) * (1.f - FMath::SmoothStep(High - 357.f, High, Z));
		return {W, Bias, bCleft};
	};
	if (Level == EClimbLevel::ElCapitan)
	{
		if (Z < 9200.f) return Cut(4480, 8710, .34f);
		if (Z < 57200.f) return Cut(54280, 56920, -.18f);
		// The steeper wall switches sides above the blind transfer.
		return Cut(76270, 80360, FMath::Lerp(-.51f, .52f, FMath::SmoothStep(77500.f, 78340.f, Z)));
	}
	if (Level == EClimbLevel::Freerider)
	{
		if (Z < 17500.f) return Cut(13570, 16960, -.19f, true);
		if (Z < 62000.f) return Cut(57620, 61650, .48f);
		if (Z < 66500.f) return Cut(62440, 66100, .35f);
		return Cut(81460, 84610, -.23f, true);
	}
	return {};
}

TConstArrayView<FTraverse> Traverses(EClimbLevel Level)
{
	static constexpr FTraverse West[] = {
		{4660, -178, -314, 359, 65},    // roof above the first stance
		{55850, 324, 122, 18, 107},     // left beneath the Sewer roof
		{68960, 458, 38, -147, 0}       // Round Table jug traverse
	};
	if (Level == EClimbLevel::Freerider) return West;
	return {&GreatRoof, 1};
}

// These sections replace part of the central fissure. Scars are remnants
// of the joint, small enough for brass or a micro cam. Wide intervals
// have real opposing walls for large cams but no obligatory hand jam.
struct FSection
{
	float Bottom, Top;
	EMove Type;
};

static TConstArrayView<FSection> Sections(EClimbLevel Level)
{
	using enum EMove;
	static constexpr FSection Prow[] = {
		{830,1180,Scars}, {2420,2690,Edges}, {5130,5420,Wide}, {7910,8220,Edges},
		{10220,10640,Scars}, {14340,14720,Edges}, {19220,19670,Wide},
		{20920,21330,Wide}, {23270,23550,Scars}, {25220,25670,Wide},
		{28920,29440,Edges}, {31110,31460,Scars}, {33640,34180,Wide},
		{36980,37940,Wide}, {39470,39860,Edges}, // Texas Flake
		{41000,42000,Edges}, {43200,43610,Scars}, // Boot Flake bolt line
		{45760,46590,Edges}, {47700,48110,Scars}, {50180,51040,Edges},
		{52480,52900,Scars}, {54900,55460,Wide}, {56000,56890,Edges},
		{58320,58830,Scars}, {60230,61200,Edges}, {63430,64520,Edges},
		{65700,66070,Scars}, {67600,68210,Scars}, {69338,69462,Edges},
		{70560,71430,Edges}, {72730,73190,Wide}, {73850,75020,Edges},
		{76870,78020,Edges}, {78920,79560,Scars}, {81680,82980,Edges},
		{83940,84410,Wide}, {85790,86260,Scars}, {87000,88600,Edges}, {89200,89620,Jugs}
	};
	static constexpr FSection West[] = {
		{930,1260,Slab}, {1670,2010,Wide}, {2920,3270,Scars},
		{4652,4776,Edges}, {5440,5870,Scars}, {6250,8470,Slab}, // Triangle
		{9640,12240,Slab}, {13530,13890,Edges}, {15200,16080,Wide}, // Half Dollar
		{18130,18610,Scars}, {20440,20970,Jugs}, {23940,24530,Edges}, // Heart
		{27000,27450,Edges}, {29920,30480,Scars}, {32870,33360,Edges},
		{33780,34810,Wide}, {36810,37270,Scars}, {38570,39600,Wide}, // Hollow Flake and Ear
		{40920,41240,Scars}, {41600,43900,Wide}, {44020,44380,Jugs}, // Monster
		{45480,46150,Wide}, {46970,47640,Edges}, {50560,50980,Scars},
		{51800,52300,Edges}, {54180,54710,Wide}, {55842,55966,Edges},
		{56490,56870,Scars}, {58440,59450,Edges}, {60520,61020,Scars},
		{63230,64320,Edges}, {65230,65750,Scars}, // Enduro fixed piece to runout
		{68340,69310,Jugs}, {70130,70940,Edges}, {72870,73330,Scars},
		{73960,75090,Wide}, {76550,77040,Scars}, {78150,79190,Wide},
		{79630,80380,Edges}, {81660,82110,Scars}, {82700,83990,Edges},
		{84120,84670,Wide}, {86280,87690,Edges}, {88050,88510,Scars}, {89100,89660,Jugs}
	};
	if (Level == EClimbLevel::Freerider) return West;
	return Prow;
}

static const FSection* SectionAt(EClimbLevel Level, float Z, float Margin)
{
	for (const auto& Band : Sections(Level))
	{
		if (Z < Band.Bottom - Margin) break;
		if (Z <= Band.Top + Margin) return &Band;
	}
	return nullptr;
}

EMove MoveAt(EClimbLevel Level, float Z, float Margin)
{
	const auto* Band = SectionAt(Level, Z, Margin);
	return Band ? Band->Type : EMove::Crack;
}

// Concentrate the lateral motion within a pitch, retaining positive
// height gain through the hand-sized turns on the traverses.
static float Bearing(bool bFreeRider, int32 P, float T)
{
	if (!bFreeRider)
	{
		if (P == 10) return .58f * T + .42f * FMath::SmoothStep(.29f, .74f, T);
		if (P == 15) return .35f * T + .65f * FMath::SmoothStep(.4f, .56f, T);
	}
	else
	{
		if (P == 5) return .48f * T + .52f * FMath::SmoothStep(.29f, .64f, T);
		if (P == 7) return .45f * T + .55f * FMath::SmoothStep(.11f, .54f, T);
		if (P == 15) return .46f * T + .54f * FMath::SmoothStep(.32f, .69f, T);
	}
	return T;
}

struct FSurvey
{
	TArray<FClimbCrack::FStation> Paths[UE_ARRAY_COUNT(Seams)];
	FClimbCrack Slots[UE_ARRAY_COUNT(Seams)]{};

	explicit FSurvey(bool bFreeRider)
	{
		const auto Level = bFreeRider ? EClimbLevel::Freerider : EClimbLevel::ElCapitan;
		const auto& Pitches = bFreeRider ? FreeRider : Nose;
		for (auto& Path : Paths) Path.Reserve(Samples);
		for (int32 Row = 0; Row < Samples; ++Row)
		{
			const float Z = float(Row * Interval);
			const int32 P = PitchAt(Z - .5f);
			const FPitch& Route = Pitches[P];
			const float Start = Z - Bottom(P);
			const float End = Top(P) - Z;
			const float T = FMath::Clamp((Start - 192.f) / (Start + End - 270.f), 0.f, 1.f);
			const float Mid = 4.f * T * (1.f - T);
			const float Free = FMath::SmoothStep(160.f, 360.f, Start) * FMath::SmoothStep(37.f, 211.f, End);
			const float Traverse = Bearing(bFreeRider, P, T);
			const auto* Band = SectionAt(Level, Z, 62.f);
			const EMove Move = Band ? Band->Type : EMove::Crack;
			const float Mix = Band ? FMath::SmoothStep(-62.f, 0.f, FMath::Min(Z - Band->Bottom, Band->Top - Z)) : 0.f;
			const bool bBlank = Move == EMove::Edges || Move == EMove::Jugs || Move == EMove::Slab;
			const float Slab = Move == EMove::Slab ? Mix : 0.f;
			// A blind reach to the right above the Spire, then back left
			// across the face. The crack disappears through the hard moves.
			const float Boulder = bFreeRider && P == 11 ?
				FMath::SmoothStep(51800.f, 51930.f, Z) * (1.f - FMath::SmoothStep(52110.f, 52270.f, Z)) : 0.f;
			// A steeper flare after the low roof gives way to the reclining
			// face above it. Keep the whole lead close to the belay in plan.
			const float Slope = bFreeRider && P == 1 ? .36f * T + .64f * FMath::SmoothStep(.35f, .95f, T) : T;
			const float X = FMath::Lerp(P ? Pitches[P - 1].X : 0.f, Route.X, Slope)
				+ Route.Bulge * Mid + Free * (1.f - Slab) * 25.f * Grain(Z / 525.f, 3.7f);
			const float Y = FMath::Lerp(P ? Pitches[P - 1].Y : 0.f, Route.Y, Traverse)
				+ Route.Bend * Mid + 42.f * Boulder + Free * (45.f * Grain(Z / 320.f, 5.3f) + 10.f * Grain(Z / 98.f, 12.8f));
			const float Step = (P > 0) ? float(ClimbLedges::Depth) * (1.f - FMath::SmoothStep(0.f, .68f, T)) : 0.f;
			const auto* Leaf = FlakeAt(Level, Z);
			const FCorner Corner = CornerAt(Level, Z);

			for (int32 I = 0; I < UE_ARRAY_COUNT(Seams); ++I)
			{
				const bool bLine = I == Main;
				const float Phase = I * 16.7f + (bFreeRider ? 37.25f : 2.45f);
				const float Dist = FMath::Abs(Seams[I]);
				const float Wander = FMath::Min(132.f, .25f * Dist);
				const float Lateral = Wander * (Grain(Z / 837.f, Phase) + .32f * Grain(Z / 209.f, Phase));
				const float Kink = Grain(Z / 31.f, Phase) * 2.23f + Grain(Z / 12.5f, Phase) * .68f;
				float Offset = Y + Lateral + Kink * (bLine ? Free * (1.f - .93f * Mix) : 1.f);
				// Freeblast starts on two opposing seams, close enough to
				// bridge between them before the first slab breaks the line.
				const float Twin = bFreeRider && I == Main - 1 ?
					FMath::SmoothStep(30.f, 170.f, Z) * (1.f - FMath::SmoothStep(740.f, 940.f, Z)) : 0.f;
				Offset = FMath::Lerp(Offset, Y + 112.f + .14f * Lateral + Kink, Twin);

				float Bank = 0.f;
				if (bLine) Bank = Step;
				else if (FMath::Abs(I - Main) == 1)
				{
					float Plane = I < Main ? Route.West : Route.East;
					if (!bFreeRider && P == 17) Plane = FMath::Lerp(Plane, I < Main ? 31.f : -139.f,
						FMath::SmoothStep(.42f, .59f, T));
					Bank = Free * Plane + 35.f * Grain(Z / 544.f, Phase + 3.f);
				}
				else
				{
					Bank = Dist * (I < Main ? .078f : .148f) + 154.f * Grain(Z / 2019.f, Phase)
						+ 54.f * Grain(Z / 462.f, Phase) - 78.f * Free;
				}
				// A projecting blade to the right of the Ear drops away
				// as the line turns into the wide slot under Captain Rock Spire.
				const float Blade = bFreeRider && Seams[I] > 0.f ?
					-193.f * FMath::SmoothStep(0.f, 350.f, Seams[I]) *
					FMath::SmoothStep(37100.f, 39600.f, Z) * (1.f - FMath::SmoothStep(40050.f, 40500.f, Z)) : 0.f;
				float Face = X + FMath::Lerp(Bank + Blade, Step + .11f * Bank,
					Dist < 250.f && !bLine ? FMath::Max(Mix, Twin) : 0.f) +
					(bLine ? Free * (1.f - .96f * Mix) : 1.f) * (3.f * Grain(Z / 37.f, Phase + 2.f) + .66f * Grain(Z / 11.f, Phase + 8.f));
				if (Leaf && I - Main == Leaf->Bank)
				{
					// The outboard joint is on the outside of the flake. Bring
					// both banks and the placement profile out with that face.
					const float Cover = Leaf->Cover(Z);
					Offset = FMath::Lerp(Offset, Y + .28f * Lateral + Kink, Cover);
					Face = FMath::Lerp(Face, X + Step - Leaf->Clearance - Leaf->Thickness + 12.f * Grain(Z / 286.f, Phase), Cover);
				}

				// The horizontal rail crosses closed joints. Merge the banks
				// here, ending the canopy just short of the outgoing crack.
				float Sealed = 0.f;
				for (const auto& Rail : Traverses(Level))
				{
					const float H = Z - Rail.Z;
					if (H < -425.f || H > 910.f) continue;
					const float Flat = FMath::SmoothStep(-425.f, -155.f, H) * (1.f - FMath::SmoothStep(154.f, 690.f, H));
					// Under the Great Roof the old crack closes entirely.
					// Change columns across one flat strip between flakes.
					const float Turn = bFreeRider ? FMath::SmoothStep(6.f, 61.f, H) :
						FMath::Lerp(FMath::SmoothStep(14.f, 18.f, H), FMath::SmoothStep(-145.f, 145.f, H),
							FMath::SmoothStep(475.f, 990.f, Dist));
					const float Across = FMath::Lerp(Rail.FromY, Rail.ToY, Turn);
					Offset = FMath::Lerp(Offset, Across, Flat);
					Face = FMath::Lerp(Face, Rail.X, Flat);
					const float Along = FMath::Sign(Rail.ToY - Rail.FromY) * (Seams[I] + Offset - Rail.ToY);
					// The underside follows a tilted fracture. The lip is
					// broken into overlapping plates, deepest to the left
					// on The Snout, and thinning towards the exit corner.
					const float BladeWidth = FMath::SmoothStep(-1180.f, -780.f, Along) * (1.f - FMath::SmoothStep(-170.f, -28.f, Along));
					const float Rake = 62.f - .081f * Along + 12.f * Grain(Along / 176.f, 3.2f);
					const float Wing = .74f + .29f * FMath::SmoothStep(112.f, 516.f, -Along);
					const float Fold = Wing + .14f * Grain(Along / 235.f, H / 172.f);
					Face -= Rail.RoofDepth * BladeWidth * Fold * FMath::SmoothStep(Rake, Rake + 34.f, H) *
						(1.f - FMath::SmoothStep(146.f, 910.f, H));
					if (!bLine) Sealed = Flat;
				}

				// Pinches, pods and shallow flares at the scale of a hand or
				// piece of gear. Branches intermittently close against a slab.
				const float Neck = Grain(Z / 18.f, Phase + .84f);
				const float Pocket = Grain(Z / 68.f, Phase + 1.f);
				const float Swell = Grain(Z / 285.f, Phase + 6.f);
				const float Aspect = .92f * Neck + 1.46f * Pocket + 1.63f * Swell;
				const float Aperture = FMath::Lerp(Route.Aperture + Route.Swing * Aspect, 2.38f + .35f * Neck, Boulder);
				const float MaxGap = bFreeRider && (P == 7 || P == 9 || P == 17 || P == 18) ? 9.16f : 7.72f;
				float Width = bLine ? FMath::Clamp(Aperture, 1.86f, MaxGap)
					: FMath::Clamp(4.14f + 2.13f * Aspect + 2.f * Grain(Z / 714.f, Phase), .82f, 10.83f);
				float Taper = 1.26f * Grain(Z / 22.f, Phase + 5.7f) - .31f * Neck;
				if (bLine && Move == EMove::Wide)
				{
					Width = FMath::Lerp(Width, 10.86f + 1.38f * FMath::Sin(Z / 68.f) + .96f * Pocket + .71f * Swell, Mix);
					Taper *= 1.f - .66f * Mix;
				}
				if (bLine && Move == EMove::Scars)
				{
					Width = FMath::Lerp(Width, 1.47f + .91f * FMath::Sin(Z / 8.6f + .8f * Swell) + .21f * Pocket, Mix);
					Taper *= 1.f - .87f * Mix;
				}
				if (bLine && !Corner.bCleft && Corner.Amount > 0.f && Move == EMove::Crack)
				{
					// Finger-width grooves in the apex retain occasional hand
					// pods. Existing wide breaks, scars and blank panels survive.
					const float Pod = FMath::SmoothStep(.13f, .54f, Grain(Z / 134.f, 4.77f));
					const float Thin = FMath::Clamp(2.84f + .39f * Aspect, 2.26f, 3.27f);
					Width = FMath::Lerp(Width, Thin, Corner.Amount * (1.f - Pod));
					// The lower dihedral opens progressively before the wide
					// break. Two shorter hand pods interrupt the Upper Enduro
					// seam below the fixed piece. Retain the narrow necks.
					auto Widen = [&](float A, float B)
					{
						const float W = FMath::SmoothStep(A - 43.f, A, Z) * (1.f - FMath::SmoothStep(B, B + 51.f, Z));
						const float Hands = FMath::Clamp(4.85f + .42f * Aspect, 4.25f, 5.57f);
						Width = FMath::Lerp(Width, FMath::Max(Width, Hands), W);
					};
					if (bFreeRider)
					{
						Widen(62528.f, 62663.f);
						Widen(62825.f, 63066.f);
						// Two short openings in the return above the sealed
						// panel. A narrow throat separates the two hand rests.
						Widen(64548.f, 64669.f);
						Widen(64792.f, 64889.f);
					}
					else Widen(54690.f, 54843.f);
				}
				// The final break in the seam of Changing Corners takes
				// a hand under the stance. Taper it shut again at the rim.
				if (bLine && !bFreeRider && P == 17 && End < 122.f)
				{
					const float Rest = FMath::SmoothStep(7.f, 33.f, End) * (1.f - FMath::SmoothStep(74.f, 122.f, End));
					Width = FMath::Lerp(Width, 4.7f + .38f * Neck, Rest);
					Taper *= 1.f - .72f * Rest;
				}
				const float Vein = Grain(Z / 623.f, Phase + 4.f) + .32f * Grain(Z / 156.f, Phase + 3.f);
				const float Threshold = (FMath::Abs(I - Main) == 1 ? -.18f : -.035f) + .22f * Z / Height;
				if (bBlank && Dist < 600.f) Sealed = FMath::Max(Sealed, Mix);
				const float Open = (1.f - Sealed) * (bLine ? 1.f :
					FMath::Max(Twin, FMath::SmoothStep(Threshold, Threshold + .056f, Vein)));
				const float Recess = bLine && End == 0.f && Z < Height ? float(ClimbLedges::Depth) : 0.f;
				Paths[I].Add({Z, Offset, Width, Face, Recess, Open, Taper});
			}
		}

		for (int32 I = 0; I < UE_ARRAY_COUNT(Seams); ++I)
			Slots[I] = {Paths[I][0].Relief, Seams[I], Height, FClimbCrack::EProfile::Yosemite, Paths[I]};
	}
};

TConstArrayView<FClimbCrack> Survey(EClimbLevel Level)
{
	// Lazy immutable paths keep fingers, streamed rock, and protection
	// on the same station data even if the player changes routes.
	if (Level == EClimbLevel::Freerider)
	{
		static const FSurvey WestFace(true);
		return WestFace.Slots;
	}
	static const FSurvey Prow(false);
	return Prow.Slots;
}
}
