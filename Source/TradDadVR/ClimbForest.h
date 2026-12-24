#pragma once

#include "CoreMinimal.h"

struct FProcMeshSection;

namespace ClimbForest
{
enum class EPlant { Pine, Birch, Juniper, Fern, Grass };

// Append a plant rooted at Base, in cm. Detail ranges from 0 (distant
// silhouette) to 2 (nearby branches, foliage and bark).
void Add(FProcMeshSection& Mesh, FRandomStream& Random, EPlant Kind, FVector Base, float Height, int32 Detail);
}
