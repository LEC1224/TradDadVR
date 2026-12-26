#pragma once

#include "CoreMinimal.h"
#include <cfloat>

namespace RopeTime
{
constexpr double ParticleHz = 120.;
constexpr double LoadHz = 180.;

inline int32 Substeps(double Seconds, double Hz)
{
	// Tick supplies a float. Its rounded 1/120 s can be slightly longer
	// than a double-precision step. Allow half a float epsilon when
	// counting steps only. Both solvers still integrate the full interval.
	if (Seconds <= 0.) return 0;
	return FMath::Max(1, FMath::CeilToInt32(Seconds * Hz * (1. - .5 * FLT_EPSILON)));
}
}
