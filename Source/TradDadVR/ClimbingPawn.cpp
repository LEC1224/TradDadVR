#include "ClimbingPawn.h"

#include "ClimbAudio.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/WidgetComponent.h"
#include "EnhancedInputComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HeadMountedDisplayFunctionLibrary.h"
#include "InputAction.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialParameterCollection.h"
#include "Materials/MaterialParameterCollectionInstance.h"
#include "Misc/App.h"
#include "Misc/CoreDelegates.h"
#include "MotionControllerComponent.h"
#include "UObject/ConstructorHelpers.h"

AClimbingPawn::AClimbingPawn()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostPhysics;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Playspace")));
	ClimbSounds = CreateDefaultSubobject<UClimbAudioComponent>(TEXT("ClimbSounds"));
	Eyes = CreateDefaultSubobject<UCameraComponent>(TEXT("Eyes"));
	Eyes->SetupAttachment(RootComponent);
	Eyes->bUsePawnControlRotation = false;
	Eyes->FieldOfView = 99.f;
	for (int32 I = 0; I < 2; ++I)
	{
		Controllers[I] = CreateDefaultSubobject<UMotionControllerComponent>(I ? TEXT("RightGrip") : TEXT("LeftGrip"));
		Controllers[I]->SetupAttachment(RootComponent);
		Controllers[I]->SetTrackingMotionSource(I ? TEXT("Right") : TEXT("Left"));
		PalmPoses[I] = CreateDefaultSubobject<UMotionControllerComponent>(I ? TEXT("RightPalm") : TEXT("LeftPalm"));
		PalmPoses[I]->SetupAttachment(RootComponent);
		PalmPoses[I]->SetTrackingMotionSource(I ? TEXT("RightPalm") : TEXT("LeftPalm"));
	}
	Skin = ConstructorHelpers::FObjectFinder<UMaterialInterface>(TEXT("/Game/Materials/M_Hands")).Object;
	LedgeEffects = ConstructorHelpers::FObjectFinder<UMaterialParameterCollection>(TEXT("/Game/Materials/MPC_Ledge")).Object;
	Grab[0] = ConstructorHelpers::FObjectFinder<UInputAction>(TEXT("/Game/Input/IA_LeftGrab")).Object;
	Grab[1] = ConstructorHelpers::FObjectFinder<UInputAction>(TEXT("/Game/Input/IA_RightGrab")).Object;
	Trigger[0] = ConstructorHelpers::FObjectFinder<UInputAction>(TEXT("/Game/Input/IA_LeftTrigger")).Object;
	Trigger[1] = ConstructorHelpers::FObjectFinder<UInputAction>(TEXT("/Game/Input/IA_RightTrigger")).Object;
	GearSize[0] = ConstructorHelpers::FObjectFinder<UInputAction>(TEXT("/Game/Input/IA_LeftGearSize")).Object;
	GearSize[1] = ConstructorHelpers::FObjectFinder<UInputAction>(TEXT("/Game/Input/IA_RightGearSize")).Object;
	GearPreview = ConstructorHelpers::FObjectFinder<UMaterialInterface>(TEXT("/Game/Materials/M_GearPreview")).Object;
	GearMaterial = ConstructorHelpers::FObjectFinder<UMaterialInterface>(TEXT("/Game/Materials/M_Protection")).Object;
	ToggleMenu = ConstructorHelpers::FObjectFinder<UInputAction>(TEXT("/Game/Input/IA_Menu")).Object;
	NavigateMenu = ConstructorHelpers::FObjectFinder<UInputAction>(TEXT("/Game/Input/IA_Navigate")).Object;
	SelectMenu = ConstructorHelpers::FObjectFinder<UInputAction>(TEXT("/Game/Input/IA_Select")).Object;
	MenuPanel = CreateDefaultSubobject<UWidgetComponent>(TEXT("ClimbMenu"));
	MenuPanel->SetupAttachment(RootComponent);
	MenuPanel->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	MenuPanel->SetCastShadow(false);
	MenuPanel->SetVisibility(false);
	MenuPanel->SetManuallyRedraw(true);
	// The eyes can be only 21 cm from the wall. Draw over it so the panel
	// can stay at a comfortable stereo distance, even inside a corner.
	MenuPanel->SetMaterial(0, ConstructorHelpers::FObjectFinder<UMaterialInterface>(TEXT("/Game/Materials/M_ClimbMenu")).Object);
}

void AClimbingPawn::SetupPlayerInputComponent(UInputComponent* Input)
{
	Super::SetupPlayerInputComponent(Input);
	UEnhancedInputComponent* Enhanced = CastChecked<UEnhancedInputComponent>(Input);
	Enhanced->BindActionValue(Grab[0]);
	Enhanced->BindActionValue(Grab[1]);
	Enhanced->BindActionValue(Trigger[0]);
	Enhanced->BindActionValue(Trigger[1]);
	Enhanced->BindActionValue(GearSize[0]);
	Enhanced->BindActionValue(GearSize[1]);
	Enhanced->BindActionValue(ToggleMenu);
	Enhanced->BindActionValue(NavigateMenu);
	Enhanced->BindActionValue(SelectMenu);
}

void AClimbingPawn::BeginPlay()
{
	Super::BeginPlay();
	Wall = CastChecked<AClimbingCrag>(UGameplayStatics::GetActorOfClass(this, AClimbingCrag::StaticClass()));
	bVR = UHeadMountedDisplayFunctionLibrary::IsHeadMountedDisplayEnabled();
	Eyes->bLockToHmd = bVR;
	if (bVR)
	{
		FCoreDelegates::VRHeadsetRecenter.AddWeakLambda(this, [this]() { Tracking.RequestRecenter(); });
		const auto Space = UHeadMountedDisplayFunctionLibrary::GetTrackingOrigin();
		if (Space != EHMDTrackingOrigin::LocalFloor && Space != EHMDTrackingOrigin::Stage)
		{
			UHeadMountedDisplayFunctionLibrary::SetTrackingOrigin(EHMDTrackingOrigin::LocalFloor);
			Tracking.RequestRecenter();
		}
	}
	else
	{
		Eyes->SetRelativeLocation(FVector(-15., 0., 163.));
		Eyes->SetRelativeRotation(FRotator(-10., 0., 0.));
	}
	for (int32 I = 0; I < 2; ++I)
	{
		AddTickPrerequisiteComponent(Controllers[I]);
		AddTickPrerequisiteComponent(PalmPoses[I]);
		Hands[I].Initialize(this, RootComponent, Skin, I == 0);
		Hands[I].SetVisible(false);
	}
	Gear.Initialize(this, GearMaterial, GearPreview);
	Rope.Initialize(this, GearMaterial);
	PlacePlayer(EClimbTransition::ReturnToBase);
}

void AClimbingPawn::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	FallAudio.Stop();
	FCoreDelegates::VRHeadsetRecenter.RemoveAll(this);
	Super::EndPlay(EndPlayReason);
}

bool FClimbTracking::Update(FClimbMotion& Motion, bool bValid, const FVector& Position, double Yaw)
{
	// SteamVR can announce the same reset for Local, Stage and LocalFloor
	// before the new poses are available. Sample once on a later frame.
	if (State == EState::AwaitSpace || !bValid)
	{
		if (State == EState::AwaitSpace) State = EState::Calibrate;
		// Ignore movement across spaces without counting time in the
		// dashboard against either controller's tracking grace period.
		Motion.bRebaseGrips = true;
		return false;
	}
	if (State == EState::Calibrate)
	{
		const bool bClimbing = Motion.IsFalling() || (!Motion.bOnTop &&
			((Motion.Origin.Z > .01 && !Motion.bOnLedge) || Motion.Hands[0].IsHolding() || Motion.Hands[1].IsHolding()));
		// At the base or on a shelf, undo any push or sidestep. On the wall,
		// turn around the last tracked head without moving either anchor.
		if (!bClimbing)
		{
			if (!Motion.bOnTop) Motion.Origin = Motion.bOnLedge ? Motion.Landing : FClimbMotion::Base;
			// A local-space runtime may report the initial eye as Z=0.
			Head = FVector(0., 0., Position.Z < 60. ? 163. : Position.Z);
		}
		const FQuat Facing = FRotator(0., -Yaw, 0.).Quaternion();
		Calibration = FTransform(Facing, Head - Facing.RotateVector(Position));
		for (FClimbAnchor& Hand : Motion.Hands) Hand.Preview = EClimbGrip::Free;
		State = EState::Tracking;
	}
	Head = Calibration.TransformPosition(Position);
	return true;
}

void AClimbingPawn::MoveRig()
{
	Wall->UpdateDetail(Motion.Origin.Z + 163.);
	// The same world-space effect reaches both eyes without changing the
	// OpenXR projection, controller transforms or the contact mesh.
	UMaterialParameterCollectionInstance* Effects = GetWorld()->GetParameterCollectionInstance(LedgeEffects);
	Effects->SetScalarParameterValue(TEXT("LedgeHeight"), Motion.Landing.Z);
	Effects->SetScalarParameterValue(TEXT("EdgeWarning"), Motion.EdgeWarning);
	const FTransform& Calibration = Tracking.Calibration;
	SetActorLocationAndRotation(Motion.Origin + Calibration.GetLocation(), Calibration.GetRotation());
}

void AClimbingPawn::PlacePlayer(EClimbTransition Destination)
{
	if (Destination == EClimbTransition::Stand) Motion.Stand();
	else Motion.Place(Destination == EClimbTransition::TopOut);
	DesktopPalm[0] = FVector(44., -31., 132.);
	DesktopPalm[1] = FVector(40., 33., 158.);
	DesktopDirection[0] = DesktopDirection[1] = 0;
	DesktopTrigger[0] = DesktopTrigger[1] = 0.f;
	Gear.Reset(Destination != EClimbTransition::ReturnToBase);
	Rope.Reset(Destination != EClimbTransition::ReturnToBase);
	PulseTime[0] = PulseTime[1] = 0.f;
	FeelCooldown[0] = FeelCooldown[1] = 0.f;
	Felt[0] = Felt[1] = false;
	FeltTwist[0] = FeltTwist[1] = false;
	Tracking.OnPlacement();
	MoveRig();
}

// Two independent virtual controllers for testing in the editor without an HMD.
int32 AClimbingPawn::ReadDesktop(APlayerController& PC, FClimbInput (&Input)[2], float Dt)
{
	Eyes->SetRelativeRotation(FRotator(PC.IsInputKeyDown(EKeys::V) ? -70. : -10., 0., 0.));
	const FKey Keys[] = {EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five,
		EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine, EKeys::Zero};
	// Keep the original desktop shortcuts on their original widths.
	constexpr int32 Slots[] = {4, 6, 8, 10, 11, 13, 14, 15, 16, 17};
	static_assert(UE_ARRAY_COUNT(Keys) == UE_ARRAY_COUNT(Slots));
	int32 Shortcut = INDEX_NONE;
	for (int32 J = 0; J < UE_ARRAY_COUNT(Keys); ++J)
		if (PC.IsInputKeyDown(Keys[J])) Shortcut = Slots[J];
	const auto Axis = [&PC](FKey Positive, FKey Negative)
	{
		return float(PC.IsInputKeyDown(Positive)) - float(PC.IsInputKeyDown(Negative));
	};
	const float Speed = (PC.IsInputKeyDown(EKeys::SpaceBar) ? 8.f : 82.f) * Dt;
	DesktopPalm[0] += FVector(0., Axis(EKeys::D, EKeys::A), Axis(EKeys::W, EKeys::S)) * Speed;
	DesktopPalm[1] += FVector(0., Axis(EKeys::Right, EKeys::Left), Axis(EKeys::Up, EKeys::Down)) * Speed;
	for (int32 I = 0; I < 2; ++I)
	{
		FVector& Palm = DesktopPalm[I];
		Palm.X += Axis(I ? EKeys::Period : EKeys::F, I ? EKeys::Comma : EKeys::C) * Speed * .4f;
		Palm.X = FMath::Clamp(Palm.X, -41., 68.);
		Palm.Y = FMath::Clamp(Palm.Y, -74., 74.);
		Palm.Z = FMath::Clamp(Palm.Z, 95., 199.);
		Input[I] = {Palm, PC.IsInputKeyDown(I ? EKeys::RightMouseButton : EKeys::LeftMouseButton) ? 1.f : 0.f, true};
		if (PC.IsInputKeyDown(EKeys::B))
			Input[I].Palm = Eyes->GetRelativeLocation() + FRappelDevice::Rear;
		const bool bPull = PC.IsInputKeyDown(I ? EKeys::RightControl : EKeys::LeftControl);
		DesktopTrigger[I] = FMath::FInterpConstantTo(DesktopTrigger[I], bPull ? 1.f : 0.f, Dt, 4.f);
		Input[I].Trigger = DesktopTrigger[I];
		Input[I].SizeAxis = I ? Axis(EKeys::L, EKeys::K) : Axis(EKeys::H, EKeys::G);
		int32& Direction = DesktopDirection[I];
		if (PC.WasInputKeyJustPressed(I ? EKeys::E : EKeys::Q)) Direction = (Direction + 1) % 4;
		const double Side = I ? 1. : -1.;
		if (Shortcut != INDEX_NONE || Gear.Hands[I].Held != INDEX_NONE || Gear.Hands[I].Near != INDEX_NONE)
		{
			// Turn around the cable itself to expose the nut's second taper.
			const FQuat Turn(FVector::UpVector, Direction * UE_DOUBLE_HALF_PI);
			Input[I].Rotation = FRotator(-25., 0., 0.).Quaternion() * Turn *
				FRotator(25., 0., Side * 90.).Quaternion();
			continue;
		}
		const bool bSideways = Direction % 2 != 0;
		// In the desktop harness the mouse supplies the twist. Lowering the
		// hand with the movement keys completes the same lock as in VR.
		const bool bTwist = Motion.Hands[I].Preview == EClimbGrip::FingerJam && Input[I].Squeeze > .5f;
		const bool bUndercling = PC.IsInputKeyDown(I ? EKeys::RightShift : EKeys::LeftShift);
		Input[I].Rotation = bUndercling ? FRotator(-45., 0., 180.).Quaternion()
			: FRotator(bSideways ? (bTwist ? 25. : 0.) : 59., 0.,
				Side * (90. * Direction + (bTwist ? 30. : 0.))).Quaternion();
	}
	return Shortcut;
}

void AClimbingPawn::StartTransition(APlayerController& PC, EClimbTransition Next)
{
	FallAudio.Stop();
	Transition = Next;
	FadeTime = .16f;
	PC.PlayerCameraManager->StartCameraFade(0.f, 1.f, FadeTime, FLinearColor::Black, false, true);
}

bool AClimbingPawn::HandleMenu(APlayerController& PC)
{
	const auto* Enhanced = CastChecked<UEnhancedInputComponent>(InputComponent);
	const bool bToggle = PC.IsInputKeyDown(EKeys::M) || PC.IsInputKeyDown(EKeys::Escape)
		|| Enhanced->GetBoundActionValue(ToggleMenu).Get<bool>();
	const bool bAccept = PC.IsInputKeyDown(EKeys::Enter) || Enhanced->GetBoundActionValue(SelectMenu).Get<bool>();
	float Axis = Enhanced->GetBoundActionValue(NavigateMenu).Get<float>();
	if (PC.IsInputKeyDown(EKeys::Up) || PC.IsInputKeyDown(EKeys::W)) Axis = 1.f;
	if (PC.IsInputKeyDown(EKeys::Down) || PC.IsInputKeyDown(EKeys::S)) Axis = -1.f;

	const bool bWasOpen = Menu.bOpen;
	const int32 Previous = Menu.Selection;
	PendingLevel = Menu.Update(Wall->GetClimbLevel(), bToggle, Axis, bAccept);
	if (PC.WasInputKeyJustPressed(EKeys::R))
	{
		Menu.bOpen = false;
		PendingLevel = Wall->GetClimbLevel();
	}
	if (Menu.bOpen != bWasOpen)
	{
		MenuPanel->SetVisibility(Menu.bOpen);
		// Controllers may move a long way during a pause. Resume with
		// fresh pull deltas while keeping the original anchors in place.
		Motion.bRebaseGrips = true;
		if (Menu.bOpen)
		{
			Gear.HideHeld();
			FVector Eye;
			FRotator View;
			PC.GetPlayerViewPoint(Eye, View);
			const FQuat Facing = View.Quaternion() * FRotator(0., 180., 0.).Quaternion();
			MenuPanel->SetWorldLocationAndRotation(Eye + View.Vector() * 120., Facing);
			int32 Width, Height;
			PC.GetViewportSize(Width, Height);
			const double Aspect = Width > 0 && Height > 0 ? double(Width) / Height : 1.;
			MenuPanel->SetWorldScale3D(FVector(bVR ? .115 : FMath::Min(.128, .24 / Aspect)));
			for (int32 I = 0; I < 2; ++I)
			{
				Hands[I].SetVisible(false);
				PulseTime[I] = 0.f;
				if (bVR) PC.SetHapticsByValue(0.f, 0.f, I ? EControllerHand::Right : EControllerHand::Left);
			}
		}
	}
	if (Menu.bOpen && (!bWasOpen || Previous != Menu.Selection))
	{
		Menu.Draw(*MenuPanel, Wall->GetClimbLevel(), bVR);
	}
	if (PendingLevel) StartTransition(PC, EClimbTransition::ReturnToBase);
	return Menu.bOpen || PendingLevel.IsSet();
}

void AClimbingPawn::Tick(float Dt)
{
	Super::Tick(Dt);
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC || !PC->IsLocalController() || !Wall)
	{
		ClimbSounds->SetPaused(true);
		return;
	}
	if (Transition != EClimbTransition::None)
	{
		FadeTime -= Dt;
		if (FadeTime > 0.f)
		{
			return;
		}
		if (PendingLevel)
		{
			Wall->SetClimbLevel(*PendingLevel);
			PendingLevel.Reset();
		}
		PlacePlayer(Transition);
		Transition = EClimbTransition::None;
		PC->PlayerCameraManager->StartCameraFade(1.f, 0.f, .26f, FLinearColor::Black, false, false);
	}

	if (bVR && FApp::UseVRFocus() && !FApp::HasVRFocus())
	{
		ClimbSounds->SetPaused(true);
		FallAudio.Stop();
		Motion.bRebaseGrips = true;
		return;
	}
	if (HandleMenu(*PC))
	{
		ClimbSounds->SetPaused(true);
		FallAudio.Stop();
		return;
	}
	FVector Head;
	FClimbInput Input[2];
	int32 Shortcut = INDEX_NONE;
	if (bVR)
	{
		FRotator Orientation = FRotator::ZeroRotator;
		FVector Position = FVector::ZeroVector;
		const bool bValid = UHeadMountedDisplayFunctionLibrary::HasValidTrackingPosition();
		if (bValid)
		{
			UHeadMountedDisplayFunctionLibrary::GetOrientationAndPosition(Orientation, Position);
		}
		if (!Tracking.Update(Motion, bValid, Position, Orientation.Yaw))
		{
			ClimbSounds->SetPaused(true);
			FallAudio.Stop();
			return;
		}
		Head = Tracking.Head;
		const FTransform& Calibration = Tracking.Calibration;
		const UEnhancedInputComponent* Enhanced = CastChecked<UEnhancedInputComponent>(InputComponent);
		for (int32 I = 0; I < 2; ++I)
		{
			if (!Controllers[I]->IsTracked()) continue;
			const FTransform Grip = Controllers[I]->GetRelativeTransform() * Calibration;
			const FTransform Surface = PalmPoses[I]->IsTracked() ? PalmPoses[I]->GetRelativeTransform() * Calibration : Grip;
			Input[I] = FClimbInput::FromController(Grip, Surface, I == 0, Enhanced->GetBoundActionValue(Grab[I]).Get<float>());
			Input[I].Trigger = Enhanced->GetBoundActionValue(Trigger[I]).Get<float>();
			Input[I].SizeAxis = Enhanced->GetBoundActionValue(GearSize[I]).Get<float>();
		}
	}
	else
	{
		Head = Eyes->GetRelativeLocation();
		Shortcut = ReadDesktop(*PC, Input, Dt);
	}

	const bool bWasFalling = Motion.IsFalling();
	if (!bWasFalling)
	{
		Gear.Read(Motion, Head, Input, Shortcut);
		Rope.Read(Motion, Gear, Head, Input);
	}
	const bool WasHolding[2] = {Motion.Hands[0].IsHolding(), Motion.Hands[1].IsHolding()};
	const float PreviousGripStrength[2] = {Motion.Hands[0].GripStrength, Motion.Hands[1].GripStrength};
	const EClimbTransition Next = Motion.Step(*Wall, Input, Head, Dt, &Rope);
	if (Motion.IsFalling())
	{
		// Free both hands for tracking. Keep placed pieces on the wall
		// in case this drop ends on a ledge.
		if (!bWasFalling)
		{
			Gear.Reset(true);
			for (auto& Hand : Rope.Hands) Hand = {};
		}
		FallAudio.Update(this, Motion.FallSpeed, Next != EClimbTransition::None);
	}
	else if (bWasFalling)
	{
		FallAudio.Stop();
		for (auto& Hand : Gear.Hands) Hand.Pulse = .42f;
	}
	Gear.Update(Motion, Head, Input, Wall->GetClimbLevel(), Dt);
	Rope.Update(Motion, Gear, *Wall, Head, Input, Dt);
	ClimbSounds->Update(Motion, PreviousGripStrength, Gear, Head, Dt);
	if (Next != EClimbTransition::None) StartTransition(*PC, Next);
	MoveRig();
	for (int32 I = 0; I < 2; ++I)
	{
		const FClimbAnchor& Anchor = Motion.Hands[I];
		// A light tick while exploring distinguishes a useful edge or a
		// finger insertion from the stronger pulse that confirms weight.
		if (bVR)
		{
			FeelCooldown[I] = FMath::Max(0.f, FeelCooldown[I] - Dt);
			const EClimbGrip Pose = Anchor.IsHolding() ? Anchor.Grip : Anchor.Preview;
			const bool bFingers = Pose == EClimbGrip::FingerJam;
			const bool bEdge = Pose != EClimbGrip::Free && Pose != EClimbGrip::Sloper && !IsFist(Pose);
			const bool bReady = bFingers ? Anchor.Contact.DepthCm >= (Felt[I] ? 1.f : 2.5f)
				: bEdge && Anchor.Contact.Quality >= (Felt[I] ? .51f : .68f);
			if (bReady && !Felt[I] && !Anchor.IsHolding() && !WasHolding[I] &&
				PulseTime[I] <= 0.f && FeelCooldown[I] <= 0.f)
			{
				PulseTime[I] = .024f;
				PulseStrength[I] = .16f;
				FeelCooldown[I] = .35f;
			}
			Felt[I] = bReady;
			// A second tick marks enough rotation. Reserve the stronger pulse
			// and sound for taking weight once the wrist is below the pads.
			const bool bTurned = bFingers && Anchor.Contact.FingerTwist >= (FeltTwist[I] ? .65f : .95f);
			if (bTurned && !FeltTwist[I] && !Anchor.IsHolding() && !WasHolding[I] && PulseTime[I] <= 0.f)
			{
				PulseTime[I] = .029f;
				PulseStrength[I] = .28f;
			}
			FeltTwist[I] = bTurned;
			if (Gear.Hands[I].Pulse > 0.f)
			{
				PulseTime[I] = .033f;
				PulseStrength[I] = Gear.Hands[I].Pulse;
			}
		}
		// A short pulse confirms that the hand has actually caught the rock.
		if (Anchor.IsHolding() && !WasHolding[I])
		{
			ClimbSounds->Grab(Anchor);
			if (bVR)
			{
				PulseTime[I] = .045f;
				PulseStrength[I] = .42f;
			}
		}
		if (bVR && PreviousGripStrength[I] > .2f && Anchor.GripStrength <= .2f)
		{
			PulseTime[I] = .13f;
			PulseStrength[I] = .42f;
		}
		if (PulseTime[I] > 0.f)
		{
			PC->SetHapticsByValue(0.f, PulseStrength[I], I ? EControllerHand::Right : EControllerHand::Left);
			PulseTime[I] -= Dt;
		}
		Hands[I].SetVisible(Input[I].bTracked || Anchor.IsHolding());
		if (!Input[I].bTracked && !Anchor.IsHolding())
		{
			continue;
		}
		if (Anchor.IsHolding() != WasHolding[I])
		{
			UE_LOG(LogTemp, Display, TEXT("Climb: %s %s at %.1f cm, floor %.1f cm, quality %.2f, grip %.2f, stamina %.2f"),
				I ? TEXT("right") : TEXT("left"),
				!Anchor.IsHolding() ? TEXT("release") : Anchor.Grip == EClimbGrip::Ledge ? TEXT("ledge") :
					Anchor.Grip == EClimbGrip::Undercling ? TEXT("undercling") :
					Anchor.Grip == EClimbGrip::Sidepull ? TEXT("sidepull") :
					Anchor.Grip == EClimbGrip::Gaston ? TEXT("gaston") :
					Anchor.Grip == EClimbGrip::ThumbFistStack ? TEXT("thumb-fist stack") :
					Anchor.Grip == EClimbGrip::Sloper ? TEXT("sloper") :
					Anchor.Grip == EClimbGrip::FingerJam ?
						(Anchor.Contact.bThumbDown ? TEXT("thumb-down finger jam") : TEXT("thumb-up finger jam")) :
					Anchor.Grip == EClimbGrip::HandJam ? TEXT("hand jam") :
					Anchor.Contact.bThumbDown ? TEXT("thumb-down fist jam") : TEXT("thumb-up fist jam"),
				Anchor.Contact.Point.Z, Motion.Origin.Z, Anchor.Contact.Quality, Anchor.GripStrength, Motion.Stamina);
		}
		const EClimbGrip Pose = Anchor.IsHolding() ? Anchor.Grip : Anchor.Preview;
		const FTransform Frame = Motion.bOnTop ? FTransform(Input[I].Rotation, Motion.Origin + Input[I].Palm) : Anchor.PalmWorld;
		Hands[I].Update(Frame, Anchor.Contact, Gear.Hands[I].Held != INDEX_NONE || Rope.HasGrip(I) ? EClimbGrip::Gear : Pose,
			Dt, Anchor.GripStrength, Motion.StaminaFraction(), Wall->GetClimbLevel());
	}
}
