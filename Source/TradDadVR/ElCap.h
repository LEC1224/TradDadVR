#pragma once

#include "CoreMinimal.h"

// The simulated line runs up the prow. One coordinate system all the way
// from El Cap Meadow to the rim, in cm like the hands, gear and rope.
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

inline const TCHAR* PitchName(int32 Index)
{
	static constexpr const TCHAR* Names[] = {
		TEXT("Lower slabs"), TEXT("Right corner"), TEXT("Sickle ledge"), TEXT("The traverse"),
		TEXT("Stovelegs"), TEXT("Twin splitters"), TEXT("Dolt Tower"), TEXT("El Cap Tower"),
		TEXT("Texas Flake"), TEXT("Boot Flake"), TEXT("West traverse"), TEXT("Grey bands"),
		TEXT("The dihedral"), TEXT("Quartz seam"), TEXT("The headwall"), TEXT("Great Roof"),
		TEXT("Pancake Flake"), TEXT("Changing Corners"), TEXT("Final overhang"), TEXT("Summit slabs")
	};
	static_assert(UE_ARRAY_COUNT(Names) == PitchCount);
	return Names[FMath::Clamp(Index, 0, PitchCount - 1)];
}
}
