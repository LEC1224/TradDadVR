#pragma once

#include "ClimbCrack.h"
#include "ElCap.h"

// Hallinden's three breaks in the central crack, in centimetres.
namespace ClimbLedges
{
inline constexpr float Heights[] = {1000.f, 2500.f, 4500.f};
inline constexpr double HalfWidth = 80.;
inline constexpr double Depth = 90.;
inline constexpr double Inset = 40.;
inline constexpr double MaxLean = 40.;

inline constexpr int32 MaxStations = UE_ARRAY_COUNT(ElCap::Belays);
static_assert(MaxStations >= UE_ARRAY_COUNT(Heights));

inline TConstArrayView<float> For(EClimbLevel Level)
{
	if (Level == EClimbLevel::Hallinden) return Heights;
	if (Level == EClimbLevel::ElCapitan) return ElCap::Belays;
	return {};
}

inline double Setback(double Z)
{
	double X = 0.;
	for (float Lip : Heights)
	{
		if (Z > Lip) X += Depth;
	}
	return X;
}
}
