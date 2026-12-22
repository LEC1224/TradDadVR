#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ClimbingCrag.generated.h"

class UMaterialInterface;
class UProceduralMeshComponent;

struct FClimbContact
{
	static constexpr float HandWidthCm = 3.4f;
	static constexpr float FistWidthCm = 6.f;
	FVector Point = FVector::ZeroVector;
	float Width = 0.f;
	bool bThumbDown = false;
	float Insertion = 1.f;
	float FingerLock = 1.f;
	bool bLedge = false;
	float Quality = 0.f;
	float TiltDegrees = 0.f;
	float DepthCm = 0.f;
	FVector Normal = FVector::ZeroVector; // Outward surface normal for a palm placement.
	FVector Tangent = FVector::ZeroVector;
};

/** One fixed route in centimetres. The climber faces +X and the base is at the origin. */
UCLASS()
class TRADDADVR_API AClimbingCrag : public AActor
{
	GENERATED_BODY()

public:
	AClimbingCrag();

	void Build(UMaterialInterface* Material);
	bool FindGrip(const FVector& Palm, FClimbContact& Out) const;
	bool FindSloper(const FVector& Palm, FClimbContact& Out) const;
	float SurfaceX(const FVector& Palm) const;
	FVector CrackPoint(float Z) const;

	/** Local Y coordinates of the two faces, including the worn bevel at the mouth. */
	static FVector2D CrackSection(float X, float Z);

private:
	UPROPERTY()
	TObjectPtr<UProceduralMeshComponent> Rock;

	UPROPERTY()
	TObjectPtr<UProceduralMeshComponent> Landscape;
};
