#pragma once

#include "CoreMinimal.h"

struct FProcMeshSection;
namespace Crag { struct FSurface; }

// Local coordinates in cm. +Y follows Stora väggen to climber's right.
namespace Hallinden
{
inline constexpr float HighPoint = 6000.f;

struct FSection
{
	float X, FirstBreak, Rim;
};

FSection SectionAt(float Y);
float Shoulder(float Y, float Z);
void Fault(float Spacing, float Z, float& X, float& Y, float& Light);
FLinearColor Granite(float Y, float Z, float Mineral);
void Plates(float Y, float Z, float Weather, float& Relief, float& Shade);
float Meadow(float X, float Y);
void Terrace(Crag::FSurface& Mesh, FProcMeshSection& Woods);
}
