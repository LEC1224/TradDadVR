#include "GreggeredNuts.h"

namespace Greggered
{
FVector2D NutSection(double Center, float Height, float SeamY, float Recess, float Width, float Exposure)
{
	// Each short stretch of the seam has a narrow waist with an opening
	// above it. Keep the two shoulders inside their stretch so the banks
	// meet at the surveyed width without a step at the next boundary.
	const int32 Bed = FMath::FloorToInt(Height / 80.f);
	FRandomStream Stone(1613 * Bed + int32(SeamY));
	const float Rise = Height - 80.f * Bed - Stone.FRandRange(21.f, 42.f);
	const float Neck = Stone.FRandRange(.48f, 1.15f);
	const float Pod = .34f * Width + Stone.FRandRange(1.7f, 2.8f);
	const float Slope = Stone.FRandRange(.13f, .17f);
	const float Gap = FMath::Clamp(Neck + Slope * Rise, Neck, Pod);
	const float Blend = FMath::SmoothStep(-20.f, -5.f, Rise) * (1.f - FMath::SmoothStep(24.f, 37.f, Rise));

	// Broken lips soften the entrance without spoiling the bearing
	// surfaces. Continue the taper into the rock for the full head depth.
	const float Bevel = .32f * FMath::Clamp(1.f - Recess / 1.5f, 0.f, 1.f);
	const float Half = Exposure * (.5f * FMath::Lerp(Width, Gap, Blend) + Bevel);
	return {Center - Half, Center + Half};
}
}
