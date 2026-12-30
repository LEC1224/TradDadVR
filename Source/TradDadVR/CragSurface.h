#pragma once

#include "CoreMinimal.h"
#include "ClimbCrack.h"
#include "CragWalk.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"

struct FClimbBand;

namespace Crag
{
inline float Noise(float A, float B)
{
	return FMath::PerlinNoise2D(FVector2D(A, B));
}

// Each patch shares vertices internally. Separate patches keep a hard crease
// where a rock face turns over a lip. No collision cooking or per-frame updates.
struct FSurface
{
	FProcMeshSection Section;
	FLinearColor Tint = FLinearColor::White;

	void SetPoint(FProcMeshVertex& V, const FVector& Position, FLinearColor Color) const
	{
		V.Position = Position;
		V.Normal = FVector::ZeroVector;
		Color.A = 1.f;
		V.Color = (Color * Tint).QuantizeRound();
	}

	void Point(const FVector& Position, FLinearColor Color)
	{
		SetPoint(Section.ProcVertexBuffer.Emplace_GetRef(), Position, Color);
		Section.SectionLocalBox += Position;
	}

	void Triangle(int32 A, int32 B, int32 C)
	{
		TArray<FProcMeshVertex>& V = Section.ProcVertexBuffer;
		const FVector N = ((V[C].Position - V[A].Position) ^ (V[B].Position - V[A].Position)).GetSafeNormal();
		V[A].Normal += N;
		V[B].Normal += N;
		V[C].Normal += N;
		Section.ProcIndexBuffer.Add(A);
		Section.ProcIndexBuffer.Add(B);
		Section.ProcIndexBuffer.Add(C);
	}

	// Clockwise front faces in Unreal. The grid normal is dV cross dU.
	void GridCell(int32 D, int32 Columns, bool bFlip)
	{
		const int32 A = D - Columns - 2;
		const int32 B = bFlip ? D - 1 : A + 1;
		const int32 C = bFlip ? A + 1 : D - 1;
		Triangle(A, B, D);
		Triangle(A, D, C);
	}

	template <typename AddPoint>
	void Grid(int32 Columns, int32 RowCount, AddPoint Emit, bool bFlip = false)
	{
		const int32 Start = Section.ProcVertexBuffer.Num();
		for (int32 V = 0; V <= RowCount; ++V)
		{
			for (int32 U = 0; U <= Columns; ++U)
			{
				Emit(U, V);
				if (U && V) GridCell(Start + V * (Columns + 1) + U, Columns, bFlip);
			}
		}
	}

	void Finish()
	{
		for (FProcMeshVertex& V : Section.ProcVertexBuffer)
		{
			V.Normal = V.Normal.GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector);
			const FVector Axis = FMath::Abs(V.Normal.Z) < .95 ? FVector::UpVector : FVector::RightVector;
			V.Tangent = FProcMeshTangent((Axis ^ V.Normal).GetSafeNormal(), false);
		}
	}

	void Upload(UProceduralMeshComponent* Component, UMaterialInterface* Material, int32 SectionIndex = 0)
	{
		Finish();
		Component->SetMaterial(SectionIndex, Material);
		Component->SetProcMeshSection(SectionIndex, Section);
	}
};

inline const FLinearColor Granite(.246f, .185f, .164f);

inline float Span(float Y, float Start, float End, float Taper)
{
	return FMath::SmoothStep(Start - Taper, Start, Y) * (1.f - FMath::SmoothStep(End, End + Taper, Y));
}

void Farm(FSurface& Mesh, FVector Base, float Yaw, int32 Variant);
void RackBoulder(FSurface& Mesh);
float Ground(float X, float Y, EClimbLevel Level);
FLinearColor RockColor(EClimbLevel Level);
double MeetRidge(const FVector& P, float Along, EClimbLevel Level);
void BuildLandscape(UProceduralMeshComponent* Landscape, UProceduralMeshComponent* Foliage,
	UMaterialInterface* TerrainMaterial, UMaterialInterface* Material, EClimbLevel Level, FCragWalk& WalkMap,
	TConstArrayView<FClimbBand> Cliff = {});
}
