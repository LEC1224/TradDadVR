#include "ClimbCrack.h"

TConstArrayView<FClimbCrack> FClimbCrack::All()
{
	// Left to right. Vary the recess of the mouth as well as the opening.
	static constexpr FClimbCrack Cracks[] = {
		{ 14.f, -372.f, 852.f, EProfile::Stepped},
		{-24.f, -177.f, 962.f, EProfile::Fingers},
		{  0.f,    0.f, 1000.f, EProfile::Mixed},
		{ 17.f,  198.f, 978.f, EProfile::Splitter},
		{-16.f,  364.f, 896.f, EProfile::Flare}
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

FVector FClimbCrack::Point(double Z) const
{
	const float H = float(Z);
	float Offset = 0.f;
	switch (Profile)
	{
	case EProfile::Mixed:
		Offset = 4.f * FMath::Sin(H / 89.f) + 2.3f * FMath::Sin(H / 36.f) + .6f * FMath::Sin(H / 15.f);
		break;
	case EProfile::Fingers:
		Offset = 24.f - .057f * H + 10.f * FMath::Sin(H / 142.f) + 1.6f * FMath::Sin(H / 25.f);
		break;
	case EProfile::Splitter:
		Offset = 2.3f * FMath::Sin(H / 67.f) - .8f * FMath::Sin(H / 27.f);
		break;
	case EProfile::Flare:
		Offset = 21.f - 44.f * FMath::SmoothStep(216.f, 622.f, H)
			+ 7.f * FMath::Sin(H / 101.f) - 5.f * FMath::Cos(H / 69.f);
		break;
	case EProfile::Stepped:
		Offset = -22.f + 45.f * FMath::SmoothStep(148.f, 393.f, H)
			- 42.f * FMath::SmoothStep(502.f, 751.f, H) + 1.4f * FMath::Sin(H / 34.f);
		break;
	}
	return {X, Y + Offset, Z};
}

static float Opening(FClimbCrack::EProfile Profile, float Z)
{
	using EProfile = FClimbCrack::EProfile;
	switch (Profile)
	{
	case EProfile::Fingers:
		// Thin seam with spaced hand pods.
		return 1.94f + .38f * FMath::Sin(Z / 18.f)
			+ 2.65f * FMath::SmoothStep(.38f, 1.f, FMath::Cos((Z - 238.f) / 39.f));
	case EProfile::Splitter:
		// Long stretches of parallel hand crack interrupted by constrictions.
		return 4.52f + .42f * FMath::Sin(Z / 52.f)
			- 2.25f * FMath::SmoothStep(.63f, 1.f, FMath::Cos((Z - 362.f) / 60.f));
	case EProfile::Flare:
		return 5.1f + 4.2f * FMath::SmoothStep(-.6f, .9f, FMath::Cos((Z - 157.f) / 61.f))
			+ .33f * FMath::Sin(Z / 14.f);
	case EProfile::Stepped:
		return 4.9f + 2.85f * FMath::Sin((Z - 65.f) / 76.f) + .55f * FMath::Sin(Z / 17.f);
	case EProfile::Mixed:
		break;
	}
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
	const float Inset = float(WorldX - X);
	const float Bevel = .6f * FMath::Clamp(1.f - Inset / 1.5f, 0.f, 1.f);
	// Parallel walls, a funnel and a pocket behind a narrow throat give
	// different cross-sections even at the same opening width.
	const float Back = Profile == EProfile::Splitter ? 0.f : Profile == EProfile::Flare ? .65f :
		Profile == EProfile::Stepped ? -.32f : .2f;
	// Weather the last few centimetres into an outward taper. Each wall
	// then meets the summit in a single lip, even above a recessed pocket.
	const float Lip = FMath::SmoothStep(Height - 22.f, Height, float(Z));
	const float Taper = FMath::Lerp(Back, .2f, Lip) * FMath::Clamp((Inset - 1.5f) / (Depth - 1.5f), 0.f, 1.f);
	const float Half = .5f * Opening(Profile, float(Z)) + Bevel - Taper;
	const double Center = Point(Z).Y;
	return {Center - Half, Center + Half};
}
