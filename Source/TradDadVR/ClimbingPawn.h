#pragma once

#include "ClimbMotion.h"
#include "GameFramework/Pawn.h"
#include "ClimbingPawn.generated.h"

class UCameraComponent;
class UInputAction;
class UMotionControllerComponent;

UCLASS()
class TRADDADVR_API AClimbingPawn : public APawn
{
	GENERATED_BODY()

public:
	AClimbingPawn();
	virtual void Tick(float DeltaSeconds) override;
	virtual void SetupPlayerInputComponent(UInputComponent* Input) override;

protected:
	virtual void BeginPlay() override;

private:
	UPROPERTY()
	TObjectPtr<UCameraComponent> Eyes;
	UPROPERTY()
	TObjectPtr<UMotionControllerComponent> Controllers[2];
	UPROPERTY()
	TObjectPtr<UMotionControllerComponent> PalmPoses[2];
	UPROPERTY()
	TObjectPtr<UInputAction> Grab[2];
	UPROPERTY()
	TObjectPtr<UMaterialInterface> Skin;
	UPROPERTY()
	TObjectPtr<AClimbingCrag> Wall;

	FClimbMotion Motion;
	FClimbingHand Hands[2];
	float PulseTime[2] = {};
	float PulseStrength[2] = {};
	float FeelCooldown[2] = {};
	bool Felt[2] = {};
	FTransform Calibration = FTransform::Identity;
	bool bCalibrated = false;
	bool bAwaitFloor = false;
	bool bVR = false;
	EClimbTransition Transition = EClimbTransition::None;
	float FadeTime = 0.f;
	FVector DesktopPalm[2];
	int32 DesktopDirection[2] = {};

	void PlacePlayer(bool bSummit);
	void ReadDesktop(APlayerController& PC, FClimbInput (&Input)[2], float Dt);
	void MoveRig();
};
