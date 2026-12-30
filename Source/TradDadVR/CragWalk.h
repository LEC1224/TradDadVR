#pragma once

#include "CoreMinimal.h"

struct FProcMeshSection;

// Index the generated terrain once. The meshes stay render-only on the Frame.
struct FCragWalk
{
	static constexpr double Radius = 6000.;
	double Reach = Radius;
	double MaxX = 800.; // forward edge of the approach terrain to index
	enum ESurface { Valley, Hills, Summit, Terrace, Outcrops, Count };
	struct FCell
	{
		TArray<int32> Triangles[Count];
		TArray<FVector4f> Obstacles; // Base position and clearance radius.
	};
	TMap<FIntPoint, FCell> Cells;
	TArray<FVector> TerraceLip;

	void Index(const FProcMeshSection& Mesh, ESurface Layer, int32 First = 0, int32 End = INDEX_NONE);
	void Block(const FVector& Base, float RadiusCm);
	bool Blocked(const FVector& Feet) const;
	bool Height(const FProcMeshSection& Mesh, ESurface Layer, const FVector& P, double& Z) const;
};
