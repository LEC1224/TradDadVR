#pragma once

#include "ClimbAudio.h"
#include "ClimbMenu.h"
#include "ClimbMotion.h"
#include "ClimbRope.h"
#include "ClimbTutorial.h"
#include "ProtectionRack.h"
#include "VanMenu.h"
#include "GameFramework/Pawn.h"
#include "ClimbingPawn.generated.h"

namespace ElCapEndurance { class FPlayback; }

class UCameraComponent;
class UInputAction;
class UMaterialParameterCollection;
class UMotionControllerComponent;

// Map the HMD and both controllers into the same calibrated playspace.
struct FClimbTracking
{
	FTransform Calibration = FTransform::Identity;
	FVector Head = FVector::ZeroVector;

	void RequestRecenter() { State = EState::AwaitSpace; }
	void OnPlacement() { if (State == EState::Tracking) State = EState::Calibrate; }
	void CenterStance(FClimbMotion& Motion);
	bool Update(FClimbMotion& Motion, bool bValid, const FVector& Position, double Yaw, double HomeYaw = 0.);
	void Drive(FClimbMotion& Motion, const AClimbingCrag& Wall, double ViewYaw,
		FVector2D Stick, double Turn, bool bLeftBusy, bool bRightBusy, float Dt, const FVanMenu* Camp = nullptr);
	void Suspend() { bCenterMove = bCenterTurn = true; }

private:
	bool bCenterMove = false, bCenterTurn = false;
	enum class EState { AwaitSpace, Calibrate, Tracking };
	EState State = EState::Calibrate;
};

UCLASS()
class TRADDADVR_API AClimbingPawn : public APawn
{
	GENERATED_BODY()

public:
	AClimbingPawn();
	void SetMaxStamina(float Points) { Motion.SetMaxStamina(Points); }
	void SetBoldness(float Multiplier) { Motion.SetBoldness(Multiplier); }
	virtual void Tick(float DeltaSeconds) override;
	virtual void SetupPlayerInputComponent(UInputComponent* Input) override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	friend class FClimbMenuTest;
	friend class FClimbSceneSoak;
	friend class FClimbViewTest;
	friend class ElCapEndurance::FPlayback;
	friend class FClimbTutorialTest;

	UPROPERTY()
	TObjectPtr<UCameraComponent> Eyes;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> PeripheralMask;
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> FearMaterial;
	UPROPERTY()
	TObjectPtr<UMotionControllerComponent> Controllers[2];
	UPROPERTY()
	TObjectPtr<UMotionControllerComponent> PalmPoses[2];
	UPROPERTY()
	TObjectPtr<UInputAction> Grab[2];
	UPROPERTY()
	TObjectPtr<UInputAction> Trigger[2];
	UPROPERTY()
	TObjectPtr<UInputAction> StickX[2];
	UPROPERTY()
	TObjectPtr<UInputAction> WalkForward;
	UPROPERTY()
	TObjectPtr<UMaterialInterface> GearPreview;
	UPROPERTY()
	TObjectPtr<UMaterialInterface> GearMaterial;
	UPROPERTY()
	TObjectPtr<UMaterialInterface> CamperMaterial;
	UPROPERTY()
	TObjectPtr<UMaterialInterface> BelayMaterial;
	UPROPERTY()
	TObjectPtr<UMaterialInterface> RopeMaterial;
	UPROPERTY()
	TObjectPtr<UInputAction> ToggleMenu;
	UPROPERTY()
	TObjectPtr<UInputAction> NavigateMenu;
	UPROPERTY()
	TObjectPtr<UInputAction> SelectMenu;
	UPROPERTY()
	TObjectPtr<UWidgetComponent> MenuPanel;
	UPROPERTY()
	TObjectPtr<UMaterialInterface> Skin;
	UPROPERTY()
	TObjectPtr<UMaterialParameterCollection> LedgeEffects;
	UPROPERTY()
	TObjectPtr<AClimbingCrag> Wall;
	UPROPERTY()
	TObjectPtr<UClimbAudioComponent> ClimbSounds;

	FClimbMotion Motion;
	Protection::FRack Gear;
	FClimbRope Rope;
	ClimbAudio::FFall FallAudio;
	FClimbMenu Menu;
	FVanMenu Camp;
	bool bBelaySavePending = false;
	FClimbTutorial Tutorial;
	TOptional<EPlayScene> PendingScene;
	FClimbingHand Hands[2];
	float PulseTime[2] = {};
	float PulseStrength[2] = {};
	float FeelCooldown[2] = {};
	bool Felt[2] = {};
	bool FeltTwist[2] = {};
	bool bCenterSize[2] = {};
	FClimbTracking Tracking;
	bool bVR = false;
	EClimbTransition Transition = EClimbTransition::None;
	float FadeTime = 0.f;
	FVector DesktopPalm[2];
	int32 DesktopDirection[2] = {};
	float DesktopTrigger[2] = {};

	void PlacePlayer(EClimbTransition Destination);
	bool HandleMenu(APlayerController& PC);
	void StartTransition(APlayerController& PC, EClimbTransition Next);
	int32 ReadDesktop(APlayerController& PC, FClimbInput (&Input)[2], float Dt);
	void MoveRig(const FClimbInput* Input = nullptr);
	void PoseHand(int32 I, const FClimbInput& Sample, float Dt);
};
