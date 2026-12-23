#include "ClimbCrack.h"

TConstArrayView<FClimbCrack> FClimbCrack::All()
{
	// Survey stations in cm give height, lateral offset and aperture just
	// behind the mouth. Closely spaced changes put necks between wider pods.
	static constexpr FStation West[] = {
		{0, 29, 4}, {112, 6, 6}, {124, 9, 3}, {146, 12, 6}, {213, -14, 8},
		{237, -36, 5}, {253, -37, 2}, {296, -41, 5}, {372, 23, 3},
		{398, 20, 6}, {521, 14, 7}, {539, 5, 3}, {548, -5, 6}, {596, -8, 4},
		{716, -58, 2}, {756, -54, 7}, {802, -66, 4}, {844, -46, 6}, {905, -50, 5}
	};
	static constexpr FStation Thin[] = {
		{0, -67, 1}, {126, -59, 2.4f}, {138, -54, 1.4f}, {163, -40, 2.8f},
		{217, -43, 2}, {236, -39, 4.8f}, {258, -36, 4}, {271, -26, 1.7f},
		{354, 10, 2.6f}, {383, 6, 2}, {408, 19, 4}, {448, 24, 2},
		{482, 7, 1}, {566, -3, 2.4f}, {643, 40, 4}, {663, 43, 1.6f},
		{715, 38, 2}, {798, 17, .9f}, {901, 37, 1}, {982, 42, .8f}
	};
	static constexpr FStation Centre[] = {
		{0, 17, 0}, {52, 4, 0}, {66, 6, 0}, {96, 0, 0}, {277, 0, 0},
		{290, -11, 0}, {334, -11, 0}, {345, -18, 0}, {362, -18, 0},
		{376, -5, 0}, {397, -5, 0}, {405, 0, 0}, {490, 0, 0},
		{501, 10, 0}, {518, 10, 0}, {529, 17, 0}, {573, 17, 0},
		{588, 6, 0}, {604, 6, 0}, {615, 0, 0}, {659, 0, 0},
		{673, -12, 0}, {715, -12, 0}, {728, 0, 0}, {825, 0, 0},
		{838, 9, 0}, {882, 9, 0}, {896, 17, 0}, {913, 17, 0}, {925, 0, 0}
	};
	static constexpr FStation Hands[] = {
		{0, -38, 1}, {113, -38, 2}, {151, -17, 4}, {252, -24, 4.7f}, {266, -20, 2.6f},
		{292, -1, 5.2f}, {328, 6, 4}, {356, 4, 2.2f}, {384, 10, 4.6f},
		{463, -24, 4.4f}, {484, -26, 2.3f}, {503, -22, 5}, {614, -14, 4},
		{713, 31, 4.6f}, {746, 28, 2}, {771, 12, 5}, {835, 13, 4}, {956, -12, 4.6f}
	};
	static constexpr FStation East[] = {
		{0, 99, 3}, {91, 62, 6}, {108, 48, 4}, {134, 46, 9}, {167, 47, 8},
		{205, 57, 4}, {225, 57, 7}, {309, 11, 6}, {378, 6, 9}, {431, 14, 5},
		{469, -17, 2}, {493, -8, 7}, {542, 3, 9}, {638, -36, 4}, {707, -31, 7},
		{745, -10, 3}, {762, -12, 8}, {836, -51, 6}, {891, -59, 8}, {1034, -95, 4}
	};
	static constexpr FStation LowFlake[] = {
		{139, -65, 1}, {195, -39, 3.2f}, {211, -39, 1.3f}, {232, -34, 3.7f},
		{290, 21, 4.3f}, {325, 29, 2.2f}, {359, 24, 4}, {437, 64, 1.5f}
	};
	static constexpr FStation HighFlake[] = {
		{490, -43, 1.8f}, {529, -34, 2.1f}, {558, -3, 4.5f}, {594, 11, 4},
		{605, 6, 1.5f}, {651, 17, 2.6f}, {692, 55, 1.7f}, {777, 68, 1}
	};
	static constexpr FStation Shield[] = {
		{301, -84, 1.3f}, {433, -66, 4.6f}, {494, -31, 2}, {508, -17, 3},
		{549, -7, 4.3f}, {614, -15, 2.7f}, {646, 5, 4}, {722, 62, 1.7f}
	};
	static const FClimbCrack Cracks[] = {
		{-76.f, -561.f, 905.f, EProfile::Stepped, West},
		{-81.f, -414.f, 957.f, EProfile::Branch, LowFlake, 139, 437},
		{ 24.f, -258.f, 982.f, EProfile::Fingers, Thin},
		{-11.f, -158.f, 999.f, EProfile::Branch, HighFlake, 490, 777},
		{  0.f,    0.f, 1000.f, EProfile::Mixed, Centre},
		{-32.f,  189.f, 956.f, EProfile::Splitter, Hands},
		{-66.f,  352.f, 983.f, EProfile::Branch, Shield, 301, 722},
		{-38.f,  524.f, 1034.f, EProfile::Flare, East}
	};
	return Cracks;
}

const FClimbCrack& FClimbCrack::Nearest(double WorldY)
{
	const FClimbCrack* Best = &All()[0];
	for (const FClimbCrack& Crack : All())
	{
		if (FMath::Abs(WorldY - Crack.Y) < FMath::Abs(WorldY - Best->Y)) Best = &Crack;
	}
	return *Best;
}

const FClimbCrack& FClimbCrack::NearestAt(const FVector& P)
{
	const FClimbCrack* Best = nullptr;
	double Closest = UE_DOUBLE_BIG_NUMBER;
	for (const FClimbCrack& Crack : All())
	{
		if (!Crack.IsOpen(P.Z)) continue;
		const double Distance = FMath::Abs(P.Y - Crack.Point(P.Z).Y);
		if (Distance < Closest)
		{
			Best = &Crack;
			Closest = Distance;
		}
	}
	return *Best;
}

float FClimbCrack::Exposure(double Z) const
{
	if (Profile != EProfile::Branch) return 1.f;
	return FMath::SmoothStep(Bottom, Bottom + 22.f, float(Z)) * (1.f - FMath::SmoothStep(End - 29.f, End, float(Z)));
}

static FClimbCrack::FStation Interpolate(TConstArrayView<FClimbCrack::FStation> Path, float Z)
{
	for (int32 I = 1; I < Path.Num(); ++I)
	{
		const auto& B = Path[I];
		if (B.Z < Z) continue;
		const auto& A = Path[I - 1];
		const float T = FMath::Max(0.f, (Z - A.Z) / (B.Z - A.Z));
		return {Z, FMath::Lerp(A.Offset, B.Offset, T), FMath::Lerp(A.Width, B.Width, T)};
	}
	return Path.Last();
}

double FClimbCrack::MouthX(double Z) const
{
	const double H = FMath::Clamp(Z, 0., double(Height));
	switch (Profile)
	{
	case EProfile::Stepped: return X + .105 * H - 18. * FMath::SmoothStep(348., 459., H);
	case EProfile::Fingers: return X + .061 * H + 17. * FMath::SmoothStep(710., 922., H);
	case EProfile::Splitter: return X - .035 * H + 29. * FMath::SmoothStep(425., 682., H);
	case EProfile::Flare: return X + .089 * H - 12. * FMath::SmoothStep(620., 762., H);
	case EProfile::Branch:
		return X + .027 * H - 12. * Exposure(H);
	default: return X;
	}
}

FVector FClimbCrack::Point(double Z) const
{
	const float H = float(Z);
	float Offset = Interpolate(Path, H).Offset;
	if (Profile == EProfile::Mixed)
	{
		Offset += 4.f * FMath::Sin(H / 89.f) + 2.3f * FMath::Sin(H / 36.f) + .6f * FMath::Sin(H / 15.f);
	}
	else
	{
		Offset += 2.4f * FMath::PerlinNoise1D(H * .029f + Y) + .73f * FMath::PerlinNoise1D(H * .102f);
	}
	if (Profile == EProfile::Branch)
	{
		const float Fade = FMath::SmoothStep(Bottom - 135.f, Bottom, H) * (1.f - FMath::SmoothStep(End, End + 135.f, H));
		Offset *= Fade;
	}
	return {MouthX(Z), Y + Offset, Z};
}

static float TrainingWidth(float Z)
{
	// Preserve the original training seam, including its two-finger pinch.
	const float Wave = .5f + .5f * FMath::Sin((Z - 198.f) / 51.f);
	const float Normal = 3.65f + 3.7f * Wave + 2.05f * FMath::SmoothStep(.72f, 1.f, Wave)
		+ .2f * FMath::Sin(Z / 28.f);
	const float Distance = FMath::Min3(FMath::Abs(Z - 115.f), FMath::Abs(Z - 440.f), FMath::Abs(Z - 765.f));
	const float Finger = 2.04f - .56f * (1.f - FMath::SmoothStep(3.f, 19.f, FMath::Abs(Z - 440.f)));
	return FMath::Lerp(Finger, Normal, FMath::SmoothStep(4.f, 52.f, Distance));
}

FVector2D FClimbCrack::Section(double WorldX, double Z) const
{
	const float Recess = float(WorldX - MouthX(Z));
	const float Bevel = .6f * FMath::Clamp(1.f - Recess / 1.5f, 0.f, 1.f);
	// Parallel walls, a funnel and a pocket behind a narrow throat give
	// different cross-sections even at the same opening width.
	const float Back = Profile == EProfile::Splitter ? 0.f : Profile == EProfile::Flare ? .65f :
		Profile == EProfile::Stepped ? -.32f : .2f;
	// Weather the last few centimetres into an outward taper. Each wall
	// then meets the summit in a single lip, even above a recessed pocket.
	const float Lip = FMath::SmoothStep(Height - 22.f, Height, float(Z));
	const float Taper = FMath::Lerp(Back, .2f, Lip) * FMath::Clamp((Recess - 1.5f) / (Depth - 1.5f), 0.f, 1.f);
	// Some joints die out into a hairline or first open above a cross break.
	const float Open = Profile == EProfile::Fingers ? 1.f - FMath::SmoothStep(694.f, 835.f, float(Z))
		: Profile == EProfile::Splitter ? FMath::SmoothStep(118.f, 228.f, float(Z)) : 1.f;
	const float Width = Profile == EProfile::Mixed ? TrainingWidth(float(Z)) : Interpolate(Path, float(Z)).Width;
	// Fracture chips vary independently down the slot. Keep the original
	// training widths behind the bevel for the existing hand techniques.
	const float Chip = FMath::PerlinNoise2D({Z * .137, Recess * .071 + Y});
	const float Wear = Profile == EProfile::Mixed ? .55f * Bevel : .35f;
	const float Half = Exposure(Z) * FMath::Max(.11f,
		FMath::Lerp(.36f, .5f * Width, Open) + Bevel - Taper + Chip * Wear * (1.f - Lip));
	// A lip can overhang just one wall. Behind that tooth the slot
	// broadens into a pocket, then pinches again towards the back.
	const float Neck = Profile == EProfile::Branch ? .8f : Profile == EProfile::Stepped ? .53f : 0.f;
	const float Pocket = Neck * Exposure(Z) * (1.f - Lip)
		* FMath::SmoothStep(4.f, 10.f, Recess) * (1.f - FMath::SmoothStep(10.f, Depth, Recess))
		* FMath::SmoothStep(-.14f, .43f, FMath::PerlinNoise1D(float(Z) * .026f + Y));
	const double Center = Point(Z).Y;
	return {Center - Half - (Y < 0.f ? Pocket : 0.f), Center + Half + (Y > 0.f ? Pocket : 0.f)};
}
