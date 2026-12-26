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

static constexpr FPitch Pitches[] = {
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
static_assert(UE_ARRAY_COUNT(Pitches) == PitchCount);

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

struct FSurvey
{
	TArray<FClimbCrack::FStation> Paths[UE_ARRAY_COUNT(Seams)];
	FClimbCrack Slots[UE_ARRAY_COUNT(Seams)]{};

	FSurvey()
	{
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
			const float Traverse = P == 10 ? .58f * T + .42f * FMath::SmoothStep(.29f, .74f, T) :
				P == 15 ? .35f * T + .65f * FMath::SmoothStep(.4f, .56f, T) : T;
			const float X = FMath::Lerp(P ? Pitches[P - 1].X : 0.f, Route.X, T)
				+ Route.Bulge * Mid + Free * 25.f * Grain(Z / 525.f, 3.7f);
			const float Y = FMath::Lerp(P ? Pitches[P - 1].Y : 0.f, Route.Y, Traverse)
				+ Route.Bend * Mid + Free * (45.f * Grain(Z / 320.f, 5.3f) + 10.f * Grain(Z / 98.f, 12.8f));
			const float Step = (P > 0) ? float(ClimbLedges::Depth) * (1.f - FMath::SmoothStep(0.f, .68f, T)) : 0.f;

			for (int32 I = 0; I < UE_ARRAY_COUNT(Seams); ++I)
			{
				const bool bLine = I == Main;
				const float Phase = I * 16.7f + 2.45f;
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
					if (P == 17) Plane = FMath::Lerp(Plane, I < Main ? 31.f : -139.f,
						FMath::SmoothStep(.42f, .59f, T));
					Bank = Free * Plane + 35.f * Grain(Z / 544.f, Phase + 3.f);
				}
				else
				{
					Bank = Dist * (I < Main ? .078f : .148f) + 154.f * Grain(Z / 2019.f, Phase)
						+ 54.f * Grain(Z / 462.f, Phase) - 78.f * Free;
				}
				const float Face = X + Bank + Roof(Seams[I], Z) +
					(bLine ? Free : 1.f) * (3.f * Grain(Z / 37.f, Phase + 2.f) + .66f * Grain(Z / 11.f, Phase + 8.f));

				// Pinches, pods and shallow flares at the scale of a hand or
				// piece of gear. Branches intermittently close against a slab.
				const float Neck = Grain(Z / 18.f, Phase + .84f);
				const float Pocket = Grain(Z / 68.f, Phase + 1.f);
				const float Swell = Grain(Z / 285.f, Phase + 6.f);
				const float Aspect = .92f * Neck + 1.46f * Pocket + 1.63f * Swell;
				const float Width = bLine ? FMath::Clamp(Route.Aperture + Route.Swing * Aspect, 1.86f, 7.72f)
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

TConstArrayView<FClimbCrack> Survey()
{
	static const FSurvey SurveyData;
	return SurveyData.Slots;
}
}
