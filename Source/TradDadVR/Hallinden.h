#pragma once

#include "CoreMinimal.h"

struct FProcMeshSection;
struct FClimbCrack;
struct FClimbBand;
struct FCragWalk;
namespace Crag { struct FSurface; struct FJoint; }

// Local coordinates in cm. +Y follows Stora väggen to climber's right.
namespace Hallinden
{
inline constexpr float HighPoint = 6000.f;
// Local stations in the Main Wall panorama. The horizontal scale is
// about 20 cm per source pixel, with Sideways to Hell at the origin.
inline constexpr float WestEnd = -5600.f;
inline constexpr float Tango = -4500.f;
inline constexpr float Flake = -3600.f;
inline constexpr float Prismaster = -2440.f;
inline constexpr float Ettan = 1240.f;
inline constexpr float Twin = 1308.f;
inline constexpr float Corner = 4920.f;
inline constexpr float EastEnd = 5850.f;
// Elevations of the two benches above the field. Route measurements
// are relative to the rock at the start, including the upper break.
inline constexpr float EttanBase = 820.f;
inline constexpr float CornerBase = 1980.f;
// Local belays follow an existing joint in the wall grid (Bed). Z is
// the elevation after scaling the panel to its own foot and skyline.
struct FShelf
{
	float Y, Bed, Z;

	// Carry the lower slab out in front of the upper pitch. Roll the
	// lip through the same two centimetres on the seam and the face.
	float Apron(float Height) const
	{
		const float H = Height - Z;
		return -90.f * FMath::SmoothStep(-690.f, -160.f, H)
			* (1.f - FMath::Clamp(H / 2.f, 0.f, 1.f));
	}
};
inline constexpr FShelf PrismasterShelf{Prismaster, 1995.f, 1900.f};
inline constexpr FShelf CornerShelf{Corner, 2098.f, CornerBase + 2000.f};

inline const FShelf* ShelfAt(float Y)
{
	return Y == Prismaster ? &PrismasterShelf : Y == Corner ? &CornerShelf : nullptr;
}
float Foot(float Y);
inline constexpr float CruxBottom = 3030.f;
inline constexpr float CruxTop = 3370.f;

struct FSection
{
	float X, FirstBreak, Rim;
};

FSection SectionAt(float Y);
float HighwayShift(float Z);
float Margin(float Y);
float Shoulder(float Y, float Z);
void Fault(float Spacing, float Z, float& X, float& Y, float& Light);
FLinearColor Granite(float Y, float Z, float Mineral);
void Plates(float Y, float Z, float Weather, float& Relief, float& Shade);
void CrossJoints(Crag::FJoint& Joint, const FClimbCrack& Seam, float Y, float Z, float Below, float Above);
void CornerBlocks(const FClimbCrack& Seam, float Y, float Z, float Weather,
	float& Relief, float& Shade, FLinearColor& Tint);
float Meadow(float X, float Y);
void LedgePlants(FProcMeshSection& Woods, TConstArrayView<FClimbBand> Bands);
void Terrace(Crag::FSurface& Mesh, FProcMeshSection& Woods, FCragWalk& Walk);
}
