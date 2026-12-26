#pragma once

#include "CoreMinimal.h"

struct FProcMeshSection;
struct FClimbCrack;
struct FClimbBand;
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
void Terrace(Crag::FSurface& Mesh, FProcMeshSection& Woods);
}
