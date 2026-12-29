#pragma once

class UMaterialInterface;
class UProceduralMeshComponent;
struct FCragWalk;

// The foot of Captain Rock is (0,0,0). Unreal +X is north into the wall,
// +Y runs up-valley towards Half Dome. The public interface uses cm.
namespace Yosemite
{
float Ground(float X, float Y);
void BuildValley(UProceduralMeshComponent* Landscape, UProceduralMeshComponent* Foliage,
	UMaterialInterface* TerrainMaterial, UMaterialInterface* GraniteMaterial, FCragWalk& WalkMap);
}
