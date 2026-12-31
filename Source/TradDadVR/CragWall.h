#pragma once

#include "CragSurface.h"

struct FClimbBand;

namespace Crag
{
constexpr int32 RowsPerBed = 10;
constexpr int32 HalfColumns = 252;
constexpr int32 Stride = 2 * HalfColumns + 1;
constexpr int32 MouthColumn = 6;
constexpr float Inset[] = {FClimbCrack::Depth, FClimbCrack::Depth, 19, 10, 4, 1.5f, 0};
constexpr int32 LedgeRows = 26;
constexpr int32 ShelfRows = 38;
// The setback ends within the two adjacent seams. Include one column
// of intact rock past either end, without sweeping the whole cliff.
constexpr int32 LedgeStride = 2 * 47 + 1;
constexpr int32 FirstColumn = 11;
constexpr float StartY = 15.f;
constexpr float Pitch = 2.f;
constexpr float ExtentY = 1740.f;

// The same grid runs the full width of the outcrop, including its returns.
// The jam slots and the small starting flake need denser sampling.
constexpr int32 Seams[] = {-177, -133, -91, -58, 0, 74, 120, 166};
// More of the same 505 columns go into the approaches to the outlying
// lines. The close pair on Tvåan only needs a short block between slots.
constexpr int32 MainWallSeams[] = {-216, -166, -118, -58, 0, 98, 132, 217};
constexpr int32 HallerSeams[] = {-216, -166, -118, -58, 0, 68, 135, 208};
constexpr const auto& SeamColumns(EClimbLevel Level)
{
	if (Level == EClimbLevel::Haller || Level == EClimbLevel::IndianCreek) return HallerSeams;
	return Level == EClimbLevel::Hallinden ? MainWallSeams : Seams;
}

struct FColumn
{
	const FClimbCrack* Crack;
	int32 Offset;
	float Y;
	float X;
	float Top; // Height of the first band.
	float Rim = 0.f; // Independently measured on Lindhallen.
};

struct FJoint
{
	float Z;
	float Shelf;
	float Roof;
	float Split;
	float Widen = 0.f;
};

FColumn ColumnAt(int32 Column, EClimbLevel Level);
void UpperJoints(TArray<float>& Joints, EClimbLevel Level, float Start, float End, FRandomStream& Random);
bool IsLedge(EClimbLevel Level, float Z);
struct FWallSides
{
	int32 FirstVertex, FirstIndex, Columns;
};

FWallSides Wall(FSurface& Mesh, EClimbLevel Level, TConstArrayView<float> Joints, float Summit);
void IndexSplits(const FProcMeshSection& Surface, FClimbBand& Band, EClimbLevel Level);
void IndexFace(const FProcMeshSection& Surface, FClimbBand& Band, EClimbLevel Level);
void GroundCover(FSurface& Mesh, EClimbLevel Level, FCragWalk* WalkMap);
}

namespace ElCap
{
Crag::FJoint Joint(EClimbLevel Level, float Y, float Z, float Exposed, float Low, float High);
void Point(Crag::FSurface& Mesh, EClimbLevel Level, const Crag::FColumn& Column, float Z, float Projection, float Recess, bool bAboveLip);
void SetPoint(const Crag::FSurface& Mesh, FProcMeshVertex& Vertex, EClimbLevel Level, const Crag::FColumn& Column,
	float Z, float Projection, float Recess, bool bAboveLip);
FVector Edge(int32 Side, float Z, EClimbLevel Level);
FLinearColor GraniteColor(float Y, float Z);
void Massif(Crag::FSurface& Rock, FProcMeshSection& Plants, FCragWalk& WalkMap, EClimbLevel Level);
}
