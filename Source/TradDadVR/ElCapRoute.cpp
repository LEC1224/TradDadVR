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

// Southwest face. Follow the Freeblast, turn left onto the Hollow Flake,
// stay left of the Ear and leave the headwall for the Round Table. The
// game has one mouth per elevation, so the two descents become rising
// traverses. Scale the chimneys to the fist and thumb-stack solver.
static constexpr FPitch FreeRider[] = {
	{-176, 236,  -46,  18, 4.18f, 1.37f,   21,   44}, // Freeblast
	{-318, 353,  -73,  33, 4.36f, 1.62f,   58,  -24},
	{ -58, 474,   96,  21, 3.64f, 1.37f,    5,   -9}, // slabs
	{ 271, 391,  113, -52, 5.84f, 1.67f, -109, -136}, // Half Dollar
	{ 382, 416,  -91,  46, 4.74f, 1.19f,  -18,  -90},
	{-164, 301,   42, -39, 4.21f, 1.42f,   44,   73}, // Heart Ledges
	{-397, 264,   96,  17, 3.95f, 1.51f,  -29,   25},
	{-832, 177,  -61, -30, 6.15f, 1.77f,  -31, -157}, // Hollow Flake
	{-285, 114,   74,  38, 4.77f, 1.35f,  -71, -126}, // The Ear
	{-526, -76,  -73,  49, 7.03f, 1.81f, -144,  -52}, // Monster Offwidth
	{-182,-202,   89, -29, 5.29f, 1.63f,   14,   66}, // El Cap Spire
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

// The roof grows out of the west bank. Its underside ends in a thin tip
// beside the through-crack, keeping the right-hand exit within reach.
static float Roof(float Y, float Z)
{
	if (Z < 69200.f || Z > 71800.f || Y >= 0.f) return 0.f;
	const float Fin = FMath::SmoothStep(0.f, 265.f, -Y) * FMath::SmoothStep(-1230.f, -501.f, Y);
	const float Under = 69500.f + .18f * Y;
	return -276.f * Fin * FMath::SmoothStep(Under, Under + 30.f, Z)
		* (1.f - FMath::SmoothStep(69650.f, 71800.f, Z));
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
			// A small sequence of thin locks and a sideways reach above the
			// Spire. Ease back to hands on both sides of the crux.
			const float Boulder = bFreeRider && P == 11 ?
				FMath::SmoothStep(51800.f, 51930.f, Z) * (1.f - FMath::SmoothStep(52110.f, 52270.f, Z)) : 0.f;
			const float X = FMath::Lerp(P ? Pitches[P - 1].X : 0.f, Route.X, T)
				+ Route.Bulge * Mid + Free * 25.f * Grain(Z / 525.f, 3.7f);
			const float Y = FMath::Lerp(P ? Pitches[P - 1].Y : 0.f, Route.Y, Traverse)
				+ Route.Bend * Mid - 42.f * Boulder + Free * (45.f * Grain(Z / 320.f, 5.3f) + 10.f * Grain(Z / 98.f, 12.8f));
			const float Step = (P > 0) ? float(ClimbLedges::Depth) * (1.f - FMath::SmoothStep(0.f, .68f, T)) : 0.f;

			for (int32 I = 0; I < UE_ARRAY_COUNT(Seams); ++I)
			{
				const bool bLine = I == Main;
				const float Phase = I * 16.7f + (bFreeRider ? 37.25f : 2.45f);
				const float Dist = FMath::Abs(Seams[I]);
				const float Wander = FMath::Min(132.f, .25f * Dist);
				const float Lateral = Wander * (Grain(Z / 837.f, Phase) + .32f * Grain(Z / 209.f, Phase));
				const float Kink = Grain(Z / 31.f, Phase) * 2.23f + Grain(Z / 12.5f, Phase) * .68f;
				const float Offset = Y + Lateral + Kink * (bLine ? Free : 1.f);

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
				// as the line turns into the wide slot under El Cap Spire.
				const float Blade = bFreeRider && Seams[I] > 0.f ?
					-193.f * FMath::SmoothStep(0.f, 350.f, Seams[I]) *
					FMath::SmoothStep(37100.f, 39600.f, Z) * (1.f - FMath::SmoothStep(40050.f, 40500.f, Z)) : 0.f;
				const float Face = X + Bank + (bFreeRider ? Blade : Roof(Seams[I], Z)) +
					(bLine ? Free : 1.f) * (3.f * Grain(Z / 37.f, Phase + 2.f) + .66f * Grain(Z / 11.f, Phase + 8.f));

				// Pinches, pods and shallow flares at the scale of a hand or
				// piece of gear. Branches intermittently close against a slab.
				const float Neck = Grain(Z / 18.f, Phase + .84f);
				const float Pocket = Grain(Z / 68.f, Phase + 1.f);
				const float Swell = Grain(Z / 285.f, Phase + 6.f);
				const float Aspect = .92f * Neck + 1.46f * Pocket + 1.63f * Swell;
				const float Aperture = FMath::Lerp(Route.Aperture + Route.Swing * Aspect, 2.38f + .35f * Neck, Boulder);
				const float MaxGap = bFreeRider && (P == 7 || P == 9 || P == 17 || P == 18) ? 9.16f : 7.72f;
				const float Width = bLine ? FMath::Clamp(Aperture, 1.86f, MaxGap)
					: FMath::Clamp(4.14f + 2.13f * Aspect + 2.f * Grain(Z / 714.f, Phase), .82f, 10.83f);
				const float Taper = 1.26f * Grain(Z / 22.f, Phase + 5.7f) - .31f * Neck;
				const float Vein = Grain(Z / 623.f, Phase + 4.f) + .32f * Grain(Z / 156.f, Phase + 3.f);
				const float Threshold = FMath::Abs(I - Main) == 1 ? -.18f : -.035f;
				const float Open = bLine ? 1.f : FMath::SmoothStep(Threshold, Threshold + .056f, Vein);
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
