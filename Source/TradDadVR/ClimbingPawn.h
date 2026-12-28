#pragma once

#include "ClimbAudio.h"
#include "ClimbMenu.h"
#include "MenuLaser.h"
#include "ClimbMotion.h"
#include "ClimbRope.h"
#include "ClimbRoutes.h"
#include "ClimbTutorial.h"
#include "ProtectionRack.h"
#include "RouteBook.h"
#include "GameFramework/Pawn.h"
#include "ClimbingPawn.generated.h"

namespace ElCapEndurance { class FPlayback; }

class UCameraComponent;
class UInputAction;
class UTexture2D;
class UMaterialParameterCollection;
class UMotionControllerComponent;

struct FGripWarning
{
	// A set value overrides normal contact ticks, including the silent gap.
	TOptional<float> Update(bool bHolding, float Previous, float Grip, float Dt);
private:
	float Beat = -1.f;
	bool bBuzz = false;
};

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
	EClimbTransition Climb(FClimbMotion& Motion, const AClimbingCrag& Wall, FClimbRope& Rope,
		FClimbInput (&Input)[2], const FQuat& Look, float Dt);
	void Suspend() { bCenterMove = bCenterTurn = true; }

private:
	FQuat Pivot(double Degrees);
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
	friend class FRouteTravelTest;
	friend class FRouteStartTest;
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
	TObjectPtr<UMotionControllerComponent> AimPoses[2];
	UPROPERTY()
	TObjectPtr<UMaterialInterface> PointerMaterial;
	FMenuLaser Laser;
	bool bMenuTrigger[2] = {};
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
	TObjectPtr<UTexture2D> GearPrints;
	UPROPERTY()
	TObjectPtr<UMaterialInterface> GearMaterial;
	UPROPERTY()
	TObjectPtr<UMaterialInterface> TopoPrint;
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
	TObjectPtr<UInputAction> CallTopo;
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
	FSaveMenu Saves;
	bool bBackDown = true, bTopoDown = true;
	bool SelectClimber(int32 Entry);
	void HandleCabinPanel(APlayerController& PC, const FRotator& View, float Across, float Axis, bool bSelect, bool bBack);
	FVanMenu Camp;
	FRouteBook Guide;
	// Physical starts on the loaded face are separate from the scored attempt.
	struct FRouteStart
	{
		int32 Index;
		FVector Feet;
		FTransform Mat;
	};
	TArray<FRouteStart> Starts;
	TOptional<EClimbLevel> StartLevel;
	int32 MatRoute = INDEX_NONE;
	void SurveyStarts();
	void PlaceGear(const FRouteStart& Start);
	void FollowStart(const FVector& Head);
	void BeginAttempt(int32 Choice, bool bRestoreBelay);
	ClimbRoutes::FAttempt Attempt;
	bool bFirstTry = false, bFell = false;
	float Exposure = 0.f;
	TArray<FVector> GoodPlacements;
	FString Receipt;
	void LoadBelays();
	ClimbRoutes::FLogbook Logbook;
	TOptional<int32> PendingRoute;
	int32 FreeBelay = INDEX_NONE;
	bool bBelaySavePending[2] = {};
	float FinishTime = 0.f;
	FClimbTutorial Tutorial;
	TOptional<EPlayScene> PendingScene;
	FClimbingHand Hands[2];
	float PulseTime[2] = {};
	float PulseStrength[2] = {};
	FGripWarning Warnings[2];
	bool bVibrating[2] = {};
	void StopHaptics(APlayerController& PC);
	float FeelCooldown[2] = {};
	bool Felt[2] = {};
	bool FeltTwist[2] = {};
	bool bCenterSize[2] = {};
	FClimbTracking Tracking;
	bool bVR = false;
	EClimbTransition Transition = EClimbTransition::None;
	float FadeTime = 0.f;
	bool bSummitFade = false;
	FVector DesktopPalm[2];
	int32 DesktopDirection[2] = {};
	float DesktopTrigger[2] = {};

	void PlacePlayer(EClimbTransition Destination);
	bool HandleMenu(APlayerController& PC, bool bToggle, bool bAccept, float Axis);
	bool PointAtVan(const FClimbInput (&Input)[2], const FVector& Forward);
	bool CanApproachStart() const;
	bool CanChooseRoute() const;
	bool HandleGuide(APlayerController& PC, const FClimbInput (&Input)[2], const FQuat& Look,
		bool bToggle, bool bAccept, bool bSummon, float Axis, float Dt);
	void StartRoute(int32 Choice, int32 Restart, bool bApproach, int32 WalkUp);
	void TrackRoute(int32 PreviousBelay, const FVector& Head, float Dt);
	bool SaveProgress();
	void StartTransition(APlayerController& PC, EClimbTransition Next);
	bool AdvanceSummitFade(float Dt);
	int32 ReadDesktop(APlayerController& PC, FClimbInput (&Input)[2], float Dt);
	void MoveRig(const FClimbInput* Input = nullptr);
	void PoseHand(int32 I, const FClimbInput& Sample, float Dt);
};
