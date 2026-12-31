#pragma once

#include "ClimbCrack.h"
#include "ElCap.h"
#include "Hallinden.h"
#include "Haller.h"
#include "IndianCreek.h"

// Lindhallen's three breaks in the central crack, in centimetres.
namespace ClimbLedges
{
inline constexpr float Heights[] = {1000.f, 2500.f, 4500.f};
// Keep station IDs stable for saved climbs. These two ledges are local
// to their respective seams and do not cut across the central wall.
inline constexpr int32 CornerStation = UE_ARRAY_COUNT(Heights);
inline constexpr int32 PrismasterStation = CornerStation + 1;
inline constexpr float MainWall[] = {
	Heights[0], Heights[1], Heights[2], Hallinden::CornerShelf.Z, Hallinden::PrismasterShelf.Z
};
inline constexpr int32 CanapeStation = 0, TorStation = 1;
inline constexpr float HallerWall[] = {Haller::CanapeBelay, Haller::TorBelay};
inline constexpr double HalfWidth = 80.;
inline constexpr double Depth = 90.;
inline constexpr double Inset = 40.;
inline constexpr double MaxLean = 40.;

inline constexpr int32 MaxStations = UE_ARRAY_COUNT(ElCap::Belays);
static_assert(MaxStations >= UE_ARRAY_COUNT(MainWall));

inline TConstArrayView<float> For(EClimbLevel Level)
{
	if (Level == EClimbLevel::Hallinden) return MainWall;
	if (Level == EClimbLevel::Haller) return HallerWall;
	if (Level == EClimbLevel::IndianCreek) return IndianCreek::Belays;
	if (IsElCap(Level)) return ElCap::Belays;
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
