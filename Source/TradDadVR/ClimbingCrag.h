#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ClimbingCrag.generated.h"

class UMaterialInterface;
class UProceduralMeshComponent;

struct FClimbContact
{
	FVector Point = FVector::ZeroVector;
	float Width = 0.f;
	bool bJug = false;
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
	float SurfaceX(const FVector& Palm) const;

private:
	UPROPERTY()
	TObjectPtr<UProceduralMeshComponent> Rock;

	UPROPERTY()
	TObjectPtr<UProceduralMeshComponent> Landscape;
};
