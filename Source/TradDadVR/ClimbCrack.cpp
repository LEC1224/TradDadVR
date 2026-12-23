#include "ClimbCrack.h"

TConstArrayView<FClimbCrack> FClimbCrack::All(EClimbLevel Level)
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

	// Birch Slab. An open hand crack arcs right past the low steps.
	// The narrower left line and a flake above it offer a shorter exit.
	static constexpr FStation Birch[] = {
		{0, -21, 3}, {91, -6, 4.4f}, {152, 0, 4.8f}, {204, 2, 4.1f},
		{271, 17, 5.2f}, {324, 21, 4.3f}, {389, 40, 4.7f}, {442, 52, 4.1f},
		{493, 52, 5.2f}, {556, 39, 4.3f}, {632, 41, 5}, {700, 46, 4.5f}
	};
	static constexpr FStation Ramp[] = {
		{0, 26, 6}, {112, 9, 4.4f}, {211, -8, 3.8f}, {257, -6, 2},
		{333, 19, 3.6f}, {391, 24, 4.8f}, {445, 14, 2}, {519, 38, 4}, {663, 42, 4.5f}
	};
	static constexpr FStation Spur[] = {
		{262, -34, 1}, {313, -22, 3.8f}, {377, -16, 5}, {417, 3, 2},
		{428, 7, 4.1f}, {505, 13, 4}, {578, 31, 1}
	};
	static const FClimbCrack Slab[] = {
		{ 52, -640, 518, EProfile::Stepped, West},
		{ 31, -474, 556, EProfile::Branch, LowFlake, 139, 437},
		{-24, -285, 637, EProfile::Slab, Ramp},
		{-11, -142, 663, EProfile::Branch, Spur, 262, 578},
		{  0,    0, 700, EProfile::Slab, Birch},
		{ 49,  228, 676, EProfile::Stepped, West},
		{ 61,  411, 642, EProfile::Branch, Spur, 262, 578},
		{-15,  570, 595, EProfile::Flare, East}
	};

	// Raven's Edge. Follow a shallow overhang left onto the projecting
	// rib, then work back right through two bands of fist-sized openings.
	static constexpr FStation Raven[] = {
		{0, 20, 7}, {94, 3, 5}, {191, 0, 4.3f}, {248, -10, 4.9f},
		{298, -24, 7.7f}, {411, -29, 8.4f}, {464, -41, 4.6f}, {523, -57, 4.2f},
		{606, -61, 5.1f}, {669, -45, 4.5f}, {722, -43, 7.8f}, {813, -18, 8.6f},
		{901, -9, 7.6f}, {954, -12, 4.4f}, {1027, -32, 4.8f}, {1109, -33, 4.2f},
		{1170, -17, 5.1f}, {1246, -6, 4.4f}, {1300, -6, 5}
	};
	static constexpr FStation Crest[] = {
		{0, -17, 2}, {195, 4, 4.2f}, {256, 21, 4.8f}, {318, 7, 2},
		{425, -34, 5}, {575, -35, 7}, {684, -9, 3}, {780, 16, 4.5f},
		{890, 4, 1.8f}, {975, -30, 4.8f}, {1032, -37, 4}, {1195, -12, 4.6f}
	};
	static constexpr FStation Feather[] = {
		{708, -48, 1}, {799, -22, 4}, {834, -16, 2}, {870, 1, 4.7f},
		{936, -5, 4.2f}, {991, 21, 1.8f}, {1128, 43, 2}
	};
	static const FClimbCrack Edge[] = {
		{-84, -668,  954, EProfile::Flare, East},
		{-23, -450, 1060, EProfile::Branch, Shield, 301, 722},
		{ 37, -318, 1138, EProfile::Splitter, Crest},
		{ 55, -184, 1214, EProfile::Branch, Feather, 708, 1128},
		{  0,    0, 1300, EProfile::Arete, Raven},
		{ 82,  154, 1195, EProfile::Stepped, Crest},
		{ 34,  324, 1031, EProfile::Branch, LowFlake, 139, 437},
		{-36,  502,  891, EProfile::Fingers, Thin}
	};
	switch (Level)
	{
	case EClimbLevel::BirchSlab: return Slab;
	case EClimbLevel::RavensEdge: return Edge;
	default: return Cracks;
	}
}

const FClimbCrack& FClimbCrack::Nearest(double WorldY, EClimbLevel Level)
{
	const auto Cracks = All(Level);
	const FClimbCrack* Best = &Cracks[0];
	for (const FClimbCrack& Crack : Cracks)
	{
		if (FMath::Abs(WorldY - Crack.Y) < FMath::Abs(WorldY - Best->Y)) Best = &Crack;
	}
	return *Best;
}

const FClimbCrack& FClimbCrack::NearestAt(const FVector& P, EClimbLevel Level)
{
	const FClimbCrack* Best = nullptr;
	double Closest = UE_DOUBLE_BIG_NUMBER;
	for (const FClimbCrack& Crack : All(Level))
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
	case EProfile::Slab: return X + .105 * FMath::Max(0., H - 185.);
	case EProfile::Arete: return X - 29. * FMath::SmoothStep(175., 535., H) + 52. * FMath::SmoothStep(675., 1140., H);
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
