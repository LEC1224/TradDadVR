#pragma once

#include "CoreMinimal.h"

struct FCragWalk;
struct FProcMeshSection;

namespace Greggered::Valley
{
float Apron(float X, float Y);
float OpenSlope(float X, float Y);
FLinearColor Clearing(float X, float Y, float Grove, FLinearColor Cover);
void Glade(FProcMeshSection& Plants, FCragWalk& Walk);
}
