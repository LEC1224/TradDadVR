#pragma once

#include "CoreMinimal.h"

struct FProcMeshSection;
struct FClimbCrack;
struct FClimbBand;
struct FCragWalk;
namespace Crag { struct FSurface; }

// Local coordinates in cm. +Y follows Stora väggen to climber's right.
namespace Hallinden
{
inline constexpr float HighPoint = 6000.f;
// Local stations in the Main Wall panorama. The horizontal scale is
// about 20 cm per source pixel, with Highway to Hell at the origin.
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
inline constexpr float CornerPitch = 2000.f;
// The lower slab projects in front of the second pitch. Carry the
// offset through both the surveyed seam and the face around it.
inline float Apron(float Z)
{
	const float H = Z - CornerBase;
	return -90.f * FMath::SmoothStep(1310.f, 1840.f, H)
		* (1.f - FMath::Clamp((H - CornerPitch) / 2.f, 0.f, 1.f));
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
void CornerBlocks(const FClimbCrack& Seam, float Y, float Z, float Weather,
	float& Relief, float& Shade, FLinearColor& Tint);
float Meadow(float X, float Y);
void LedgePlants(FProcMeshSection& Woods, TConstArrayView<FClimbBand> Bands);
void Terrace(Crag::FSurface& Mesh, FProcMeshSection& Woods, FCragWalk& Walk);
}
