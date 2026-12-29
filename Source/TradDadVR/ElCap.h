#pragma once

#include "ClimbCrack.h"

// The lines share a 20-pitch vertical scale. One coordinate system all the way
// from Captain Rock Meadow to the rim, in cm like the hands, gear and rope.
namespace ElCap
{
inline constexpr float Height = 90000.f;
inline constexpr float Belays[] = {
	4000, 9200, 12800, 17500, 22500, 26700, 32200, 35500, 40300, 44700,
	48600, 53800, 57200, 62000, 66500, 71900, 75700, 80800, 85000
};
inline constexpr int32 PitchCount = UE_ARRAY_COUNT(Belays) + 1;

constexpr float Bottom(int32 Pitch) { return Pitch == 0 ? 0.f : Belays[Pitch - 1]; }
constexpr float Top(int32 Pitch) { return Pitch == PitchCount - 1 ? Height : Belays[Pitch]; }
static_assert([]()
{
	for (int32 I = 0; I < PitchCount; ++I)
	{
		const float Rise = Top(I) - Bottom(I);
		if (Rise < 3000.f || Rise > 6000.f) return false;
	}
	return true;
}());

// Standing on a belay puts the climber at the start of the next pitch.
inline int32 PitchAt(double Z)
{
	int32 Lo = 0, Hi = PitchCount - 1;
	while (Lo < Hi)
	{
		const int32 Mid = (Lo + Hi) / 2;
		if (Z < Belays[Mid]) Hi = Mid;
		else Lo = Mid + 1;
	}
	return Lo;
}

inline const TCHAR* PitchName(int32 Index, EClimbLevel Level = EClimbLevel::ElCapitan)
{
	static constexpr const TCHAR* Names[] = {
		TEXT("Lower slabs"), TEXT("Right corner"), TEXT("Sickle Ledge"), TEXT("The traverse"),
		TEXT("Stovelegs"), TEXT("Twin splitters"), TEXT("Dolt Tower"), TEXT("Captain Rock Tower"),
		TEXT("Texas Flake"), TEXT("Boot Flake"), TEXT("West traverse"), TEXT("Grey bands"),
		TEXT("The dihedral"), TEXT("Quartz seam"), TEXT("The headwall"), TEXT("Great Roof"),
		TEXT("Pancake Flake"), TEXT("Changing Corners"), TEXT("Final overhang"), TEXT("Summit slabs")
	};
	static constexpr const TCHAR* FreeRiderNames[] = {
		TEXT("Freeblast twin cracks"), TEXT("Roof to Triangle Ledge"), TEXT("Freeblast slabs"), TEXT("Half Dollar"),
		TEXT("Mammoth Terraces"), TEXT("Heart Ledges"), TEXT("Lung Ledge"), TEXT("Hollow Flake"),
		TEXT("The Ear"), TEXT("Monster Offwidth"), TEXT("Captain Rock Spire"), TEXT("Boulder Problem"),
		TEXT("Sewer to the Block"), TEXT("Enduro Corner"), TEXT("Upper Enduro"), TEXT("Round Table traverse"),
		TEXT("Round Table Ledge"), TEXT("Scotty Burk"), TEXT("Final chimney"), TEXT("Summit jugs")
	};
	static_assert(UE_ARRAY_COUNT(Names) == PitchCount && UE_ARRAY_COUNT(FreeRiderNames) == PitchCount);
	const int32 Pitch = FMath::Clamp(Index, 0, PitchCount - 1);
	return Level == EClimbLevel::Freerider ? FreeRiderNames[Pitch] : Names[Pitch];
}
}
