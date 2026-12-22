#pragma once

#include "CoreMinimal.h"

class AActor;
class UMaterialInterface;
class UProceduralMeshComponent;
class USceneComponent;
struct FClimbContact;

enum class EClimbGrip : uint8
{
	Free,
	Ledge,
	Sloper,
	FingerJam,
	HandJam,
	HighFistJam,
	LowFistJam
};

inline bool IsFistJam(EClimbGrip Grip)
{
	return Grip == EClimbGrip::HighFistJam || Grip == EClimbGrip::LowFistJam;
}

/** One skinned surface per controller. Local X runs towards the fingers, Z towards the knuckles. */
class FClimbingHand
{
public:
	static constexpr double WristToPalmCm = 4.75;
	void Initialize(AActor* Owner, USceneComponent* Parent, UMaterialInterface* Material, bool bIsLeft);
	void Update(const FTransform& FreePalmWorld, const FClimbContact& Contact, EClimbGrip Grip,
		float DeltaSeconds, float Stamina = 1.f);
	void SetVisible(bool bVisible);

private:
	TWeakObjectPtr<UProceduralMeshComponent> Mesh;
	FTransform DisplayedWorld = FTransform::Identity;
	FTransform StartWorld = FTransform::Identity;
	// Blending joint angles keeps the phalanges at full length even during a tight curl.
	// Edge, hand, fist, finger. The remaining weight belongs to the free pose.
	FVector4 GripWeights{0., 0., 0., 0.};
	FVector4 StartWeights{0., 0., 0., 0.};
	float FlatWeight = 0.f;
	float StartFlat = 0.f;
	EClimbGrip ActiveGrip = EClimbGrip::Free;
	float Transition = 1.f;
	float Gap = 0.f;
	float Depth = 9.f;
	float Tilt = 0.f;
	int32 ChargeBars = 5;
	bool bLeft = false;
	bool bLowFist = false;
	bool bPlaced = false;
};
