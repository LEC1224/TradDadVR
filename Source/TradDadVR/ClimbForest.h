#pragma once

#include "CoreMinimal.h"

struct FProcMeshSection;

namespace ClimbForest
{
enum class EPlant { Pine, Birch, Juniper, Fern, Grass };

void HorizonTree(FProcMeshSection& Mesh, FRandomStream& Random, FVector Base, float Height, bool bBirch);

// Append a plant rooted at Base, in cm. Detail ranges from 0 (distant
// silhouette) to 2 (nearby branches, foliage and bark).
void Add(FProcMeshSection& Mesh, FRandomStream& Random, EPlant Kind, FVector Base, float Height, int32 Detail);

// Keep a branch-free section of trunk at the measured sling height.
void AnchorPine(FProcMeshSection& Mesh, FRandomStream& Random, FVector Base, float Height, float Radius, float WrapHeight);
}
