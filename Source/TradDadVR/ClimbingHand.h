#pragma once

#include "CoreMinimal.h"

class AActor;
class UMaterialInterface;
class UProceduralMeshComponent;
class USceneComponent;

enum class EClimbGrip : uint8
{
	Free,
	Jug,
	HandJam,
	FistJam
};

/** One skinned surface per controller. Local X runs towards the fingers, Z towards the knuckles. */
class FClimbingHand
{
public:
	void Initialize(AActor* Owner, USceneComponent* Parent, UMaterialInterface* Material, bool bIsLeft);
	void Update(const FTransform& FreePalmWorld, const FTransform& ContactWorld,
		EClimbGrip Grip, float CrackWidthCm, float DeltaSeconds);
	void SetVisible(bool bVisible);

private:
	TWeakObjectPtr<UProceduralMeshComponent> Mesh;
	FTransform DisplayedWorld = FTransform::Identity;
	FTransform StartWorld = FTransform::Identity;
	// Blending joint angles keeps the phalanges at full length even during a tight curl.
	FVector GripWeights = FVector::ZeroVector;
	FVector StartWeights = FVector::ZeroVector;
	EClimbGrip ActiveGrip = EClimbGrip::Free;
	float Transition = 1.f;
	float Gap = 0.f;
	bool bLeft = false;
	bool bPlaced = false;
};
