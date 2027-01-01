#include "ClimbingPawn.h"
#include "Engine/Texture2D.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"

#include "ClimbAudio.h"
#include "ElCap.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/StaticMeshComponent.h"
#include "Components/WidgetComponent.h"
#include "EnhancedInputComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HeadMountedDisplayFunctionLibrary.h"
#include "InputAction.h"
#include "IXRTrackingSystem.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#if PLATFORM_ANDROID
#include "FrameExit.h"
#endif
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialParameterCollection.h"
#include "Materials/MaterialParameterCollectionInstance.h"
#include "Misc/App.h"
#include "Misc/CoreDelegates.h"
#include "MotionControllerComponent.h"
#include "ProceduralMeshComponent.h"
#include "UObject/ConstructorHelpers.h"

namespace ElCap
{
// Store a completed belay only. The van rack and any unfinished pitch
// are independent, so replaying the approach cannot erase a high point.
static const FString ProgressSlot(TEXT("ElCapitan"));
static const FString FreeSlot(TEXT("FreeRider"));

static int32 ReadStation(const FString& Slot)
{
	// Either copy can be absent until the player has completed two pitches.
	if (!UGameplayStatics::DoesSaveGameExist(Slot, 0)) return INDEX_NONE;
	TArray<uint8> Data;
	if (!UGameplayStatics::LoadDataFromSlot(Data, Slot, 0) || Data.Num() != 3 || Data[0] != 1
		|| Data[1] >= UE_ARRAY_COUNT(Belays) || Data[2] != uint8(~Data[1])) return INDEX_NONE;
	return Data[1];
}

static int32 Load(const FString& Slot)
{
	return FMath::Max(ReadStation(Slot), ReadStation(Slot + TEXT("_B")));
}

static bool Save(const FString& Slot, int32 Belay)
{
	if (Belay < 0 || Belay >= UE_ARRAY_COUNT(Belays)) return false;
	// Progress only moves up. Preserve the higher of two copies until the
	// new station has been written to the other slot and read back.
	const FString Other = Slot + TEXT("_B");
	const int32 A = ReadStation(Slot), B = ReadStation(Other);
	if (FMath::Max(A, B) >= Belay) return true;
	const FString& Target = A <= B ? Slot : Other;
	const TArray<uint8> Data{1, uint8(Belay), uint8(~Belay)};
	return UGameplayStatics::SaveDataToSlot(Data, Target, 0) && ReadStation(Target) == Belay;
}
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FElCapSaveTest, "TradDadVR.Climbing.ElCapitan.Checkpoint",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FElCapSaveTest::RunTest(const FString& Parameters)
{
	const FString Slot = TEXT("ElCapTest_") + FGuid::NewGuid().ToString();
	const FString Other = Slot + TEXT("_B");
	ON_SCOPE_EXIT
	{
		UGameplayStatics::DeleteGameInSlot(Slot, 0);
		UGameplayStatics::DeleteGameInSlot(Other, 0);
	};
	TestEqual(TEXT("An empty slot starts from the approach"), ElCap::Load(Slot), INDEX_NONE);
	TestTrue(TEXT("The first belay is recoverable"), ElCap::Save(Slot, 0) && ElCap::Load(Slot) == 0);
	TestTrue(TEXT("The highest belay survives a reload"),
		ElCap::Save(Slot, ElCap::PitchCount - 2) && ElCap::Load(Slot) == ElCap::PitchCount - 2);
	TestFalse(TEXT("The summit has no outgoing pitch"), ElCap::Save(Slot, ElCap::PitchCount - 1));
	TestTrue(TEXT("Reclimbing a lower pitch preserves the high point"),
		ElCap::Save(Slot, 5) && ElCap::Load(Slot) == ElCap::PitchCount - 2);
	TestTrue(TEXT("A partial write leaves the previous station usable"),
		UGameplayStatics::SaveDataToSlot(TArray<uint8>{1}, Other, 0) && ElCap::Load(Slot) == 0);
	TestTrue(TEXT("Recovered saves can advance again"), ElCap::Save(Slot, 6) && ElCap::Load(Slot) == 6);
	TestTrue(TEXT("A changed station number fails verification"),
		UGameplayStatics::SaveDataToSlot(TArray<uint8>{1, 7, uint8(~6)}, Other, 0) && ElCap::Load(Slot) == 0);
	TestTrue(TEXT("Invalid data cannot move the player onto a ledge"),
		UGameplayStatics::SaveDataToSlot(TArray<uint8>{1, 200}, Slot, 0) && ElCap::Load(Slot) == INDEX_NONE);
	return true;
}
#endif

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
	// Mobile forward rendering has no HDR post-processing pass. The mask
	// uses each eye's view ray, keeping the clear centre at optical infinity.
	PeripheralMask = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PeripheralVision"));
	PeripheralMask->SetupAttachment(Eyes);
	PeripheralMask->SetStaticMesh(ConstructorHelpers::FObjectFinder<UStaticMesh>(TEXT("/Engine/BasicShapes/Plane")).Object);
	PeripheralMask->SetMaterial(0, ConstructorHelpers::FObjectFinder<UMaterialInterface>(TEXT("/Game/Materials/M_Fear")).Object);
	// Keep the full quad clear of the near plane, including runtime overrides.
	PeripheralMask->SetRelativeLocationAndRotation(FVector(40., 0., 0.), FRotator(90., 0., 0.));
	PeripheralMask->SetRelativeScale3D(FVector(4.));
	PeripheralMask->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	PeripheralMask->SetGenerateOverlapEvents(false);
	PeripheralMask->SetCastShadow(false);
	PeripheralMask->SetTranslucentSortPriority(50);
	PeripheralMask->SetVisibility(false);
	for (int32 I = 0; I < 2; ++I)
	{
		Controllers[I] = CreateDefaultSubobject<UMotionControllerComponent>(I ? TEXT("RightGrip") : TEXT("LeftGrip"));
		Controllers[I]->SetupAttachment(RootComponent);
		Controllers[I]->SetTrackingMotionSource(I ? TEXT("Right") : TEXT("Left"));
		PalmPoses[I] = CreateDefaultSubobject<UMotionControllerComponent>(I ? TEXT("RightPalm") : TEXT("LeftPalm"));
		PalmPoses[I]->SetupAttachment(RootComponent);
		PalmPoses[I]->SetTrackingMotionSource(I ? TEXT("RightPalm") : TEXT("LeftPalm"));
		// These components supply simulation poses only. Both rendered
		// hands are attached to the playspace, with contacts solved there.
		// A second pose poll on the render thread has no children to move.
		AimPoses[I] = CreateDefaultSubobject<UMotionControllerComponent>(I ? TEXT("RightLaserAim") : TEXT("LeftLaserAim"));
		AimPoses[I]->SetupAttachment(RootComponent);
		AimPoses[I]->SetTrackingMotionSource(I ? TEXT("RightAim") : TEXT("LeftAim"));
		AimPoses[I]->bDisableLowLatencyUpdate = true;
		Controllers[I]->bDisableLowLatencyUpdate = true;
		PalmPoses[I]->bDisableLowLatencyUpdate = true;
	}
	PointerMaterial = ConstructorHelpers::FObjectFinder<UMaterialInterface>(TEXT("/Game/Materials/M_MenuBrush")).Object;
	Skin = ConstructorHelpers::FObjectFinder<UMaterialInterface>(TEXT("/Game/Materials/M_Hands")).Object;
	LedgeEffects = ConstructorHelpers::FObjectFinder<UMaterialParameterCollection>(TEXT("/Game/Materials/MPC_Ledge")).Object;
	Grab[0] = ConstructorHelpers::FObjectFinder<UInputAction>(TEXT("/Game/Input/IA_LeftGrab")).Object;
	Grab[1] = ConstructorHelpers::FObjectFinder<UInputAction>(TEXT("/Game/Input/IA_RightGrab")).Object;
	Trigger[0] = ConstructorHelpers::FObjectFinder<UInputAction>(TEXT("/Game/Input/IA_LeftTrigger")).Object;
	Trigger[1] = ConstructorHelpers::FObjectFinder<UInputAction>(TEXT("/Game/Input/IA_RightTrigger")).Object;
	// Each horizontal axis is shared with its hand's gear picker.
	StickX[0] = ConstructorHelpers::FObjectFinder<UInputAction>(TEXT("/Game/Input/IA_LeftGearSize")).Object;
	StickX[1] = ConstructorHelpers::FObjectFinder<UInputAction>(TEXT("/Game/Input/IA_RightGearSize")).Object;
	WalkForward = ConstructorHelpers::FObjectFinder<UInputAction>(TEXT("/Game/Input/IA_WalkForward")).Object;
	GearPrints = ConstructorHelpers::FObjectFinder<UTexture2D>(TEXT("/Game/Materials/T_GearCatalog")).Object;
	GearPreview = ConstructorHelpers::FObjectFinder<UMaterialInterface>(TEXT("/Game/Materials/M_GearPreview")).Object;
	GearMaterial = ConstructorHelpers::FObjectFinder<UMaterialInterface>(TEXT("/Game/Materials/M_Protection")).Object;
	TopoPrint = ConstructorHelpers::FObjectFinder<UMaterialInterface>(TEXT("/Game/Materials/M_TopoPrint")).Object;
	CamperMaterial = ConstructorHelpers::FObjectFinder<UMaterialInterface>(TEXT("/Game/Materials/M_Camper")).Object;
	BelayMaterial = ConstructorHelpers::FObjectFinder<UMaterialInterface>(TEXT("/Game/Materials/M_Belay")).Object;
	RopeMaterial = ConstructorHelpers::FObjectFinder<UMaterialInterface>(TEXT("/Game/Materials/M_Rope")).Object;
	ToggleMenu = ConstructorHelpers::FObjectFinder<UInputAction>(TEXT("/Game/Input/IA_Menu")).Object;
	NavigateMenu = ConstructorHelpers::FObjectFinder<UInputAction>(TEXT("/Game/Input/IA_Navigate")).Object;
	SelectMenu = ConstructorHelpers::FObjectFinder<UInputAction>(TEXT("/Game/Input/IA_Select")).Object;
	CallTopo = ConstructorHelpers::FObjectFinder<UInputAction>(TEXT("/Game/Input/IA_Topo")).Object;
	MenuPanel = CreateDefaultSubobject<UWidgetComponent>(TEXT("ClimbMenu"));
	MenuPanel->SetupAttachment(RootComponent);
	// Keep the menu at a comfortable stereo distance even in a corner.
	MenuPanel->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	MenuPanel->SetCastShadow(false);
	MenuPanel->SetVisibility(false);
	MenuPanel->SetManuallyRedraw(true);
	MenuPanel->SetTickMode(ETickMode::Disabled);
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
	Enhanced->BindActionValue(StickX[0]);
	Enhanced->BindActionValue(StickX[1]);
	Enhanced->BindActionValue(WalkForward);
	Enhanced->BindActionValue(ToggleMenu);
	Enhanced->BindActionValue(NavigateMenu);
	Enhanced->BindActionValue(SelectMenu);
	Enhanced->BindActionValue(CallTopo);
}

void AClimbingPawn::BeginPlay()
{
	Super::BeginPlay();
	// Without the translucent override the plane's default material would block both eyes.
	if (PeripheralMask->OverrideMaterials.IsValidIndex(0) && PeripheralMask->OverrideMaterials[0])
		FearMaterial = PeripheralMask->CreateDynamicMaterialInstance(0);
	Wall = CastChecked<AClimbingCrag>(UGameplayStatics::GetActorOfClass(this, AClimbingCrag::StaticClass()));
	bVR = UHeadMountedDisplayFunctionLibrary::IsHeadMountedDisplayEnabled();
	Eyes->bLockToHmd = bVR;
	if (bVR)
	{
		FCoreDelegates::VRHeadsetRecenter.AddWeakLambda(this, [this]()
		{
			Tracking.RequestRecenter();
			if (Saves.bOpen || Camp.Quit.bOpen)
			{
				MenuPanel->SetVisibility(false);
				Saves.bChanged = true;
			}
		});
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
		AddTickPrerequisiteComponent(AimPoses[I]);
		Hands[I].Initialize(this, RootComponent, Skin, I == 0);
		Hands[I].SetVisible(false);
	}
	Laser.Initialize(this, PointerMaterial);
	Gear.Initialize(this, GearMaterial, GearPreview, CamperMaterial);
	Rope.Initialize(this, GearMaterial, RopeMaterial, BelayMaterial);
	Rope.Mat.Initialize(this, CamperMaterial, RopeMaterial);
	Camp.GearPrints = GearPrints;
	Camp.Initialize(this, GearMaterial, CamperMaterial, RopeMaterial);
	LoadBelays();
	Logbook.Load();
	Guide.Initialize(this, GearMaterial, TopoPrint);
	PendingScene = EPlayScene::Cabin;
	PlacePlayer(EClimbTransition::ReturnToBase);
	// The unattended climbing fixtures drive the default sandbox directly.
	if (!FString(FCommandLine::Get()).Contains(TEXT("Automation RunTests"))) Saves.Open();
}

void AClimbingPawn::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (auto* PC = Cast<APlayerController>(GetController())) StopHaptics(*PC);
	SaveProgress();
	FallAudio.Stop();
	FCoreDelegates::VRHeadsetRecenter.RemoveAll(this);
	Super::EndPlay(EndPlayReason);
}

bool FClimbTracking::Update(FClimbMotion& Motion, bool bValid, const FVector& Position, double Yaw, double HomeYaw)
{
	// SteamVR can announce the same reset for Local, Stage and LocalFloor
	// before the new poses are available. Sample once on a later frame.
	if (State == EState::AwaitSpace || !bValid || Position.ContainsNaN() || !FMath::IsFinite(Yaw))
	{
		Suspend();
		if (State == EState::AwaitSpace) State = EState::Calibrate;
		// Ignore movement across spaces without counting time in the
		// dashboard against either controller's tracking grace period.
		Motion.bRebaseGrips = true;
		return false;
	}
	if (State == EState::Calibrate)
	{
		// Undo a physical sidestep at spawn or on a shelf. Keep deliberate
		// travel and the summit position when the runtime resets the space.
		if (Motion.CanWalk())
		{
			if (Motion.bOnLedge) Motion.Origin = Motion.Landing;
			else if (!Motion.bOnTop && !Motion.bWalked)
			{
				Motion.Origin = FClimbMotion::Base;
				Motion.GroundZ = 0.;
			}
			// A local-space runtime may report the initial eye as Z=0.
			Head = FVector(0., 0., Position.Z < 60. ? 163. : Position.Z);
		}
		const FQuat Facing = FRotator(0., HomeYaw - Yaw, 0.).Quaternion();
		Motion.BodyRotation = FRotator(0., HomeYaw, 0.).Quaternion();
		Calibration = FTransform(Facing, Head - Facing.RotateVector(Position));
		for (FClimbAnchor& Hand : Motion.Hands) Hand.Preview = EClimbGrip::Free;
		State = EState::Tracking;
	}
	Head = Calibration.TransformPosition(Position);
	return true;
}

void FClimbTracking::CenterStance(FClimbMotion& Motion)
{
	// Move the playspace origin under the eyes without moving either
	// controller or the camera in world space, or changing the view yaw.
	const FVector Offset(Head.X, Head.Y, 0.);
	Calibration.AddToTranslation(-Offset);
	Head -= Offset;
	Motion.Origin += Offset;
}

FQuat FClimbTracking::Pivot(double Degrees)
{
	// Pivot around the eyes, including after a room-scale sidestep.
	const FQuat Rotation(FVector::UpVector, FMath::DegreesToRadians(Degrees));
	Calibration.SetLocation(Head + Rotation.RotateVector(Calibration.GetLocation() - Head));
	Calibration.SetRotation((Rotation * Calibration.GetRotation()).GetNormalized());
	return Rotation;
}

void FClimbTracking::Drive(FClimbMotion& Motion, const AClimbingCrag& Wall, double ViewYaw,
	FVector2D Stick, double Turn, bool bLeftBusy, bool bRightBusy, float Dt, const FVanMenu* Camp)
{
	// A paused menu, a held piece or a released climbing grip must not
	// turn a deflected stick into a sudden step or turn.
	constexpr double DeadZone = .18;
	if (!Motion.CanWalk() || Motion.IsMantling() || Motion.bRebaseGrips || Dt <= 0.)
	{
		Suspend();
		return;
	}
	const double Amount = Stick.Size();
	if (bLeftBusy) bCenterMove = true;
	else if (Amount <= DeadZone) bCenterMove = false;
	if (bRightBusy) bCenterTurn = true;
	else if (FMath::Abs(Turn) <= DeadZone) bCenterTurn = false;
	else if (!bCenterTurn && FMath::Abs(Turn) >= .6)
	{
		bCenterTurn = true;
		Motion.BodyRotation = (Pivot(30. * FMath::Sign(Turn)) * Motion.BodyRotation).GetNormalized();
	}
	if (!bCenterMove && Amount > DeadZone)
	{
		const double Heading = Calibration.Rotator().Yaw + ViewYaw;
		const FVector Direction = FRotator(0., Heading, 0.).RotateVector(FVector(Stick.Y, Stick.X, 0.) / Amount);
		const double Speed = Motion.bOnLedge ? 67.5 : 225.; // cm/s at full stick
		const double Linear = FMath::Clamp((Amount - DeadZone) / (1. - DeadZone), 0., 1.);
		const double Response = Linear * (.55 + .45 * Linear);
		const FVector Travel = Direction * (Speed * Response * FMath::Min(double(Dt), .1));
		if (Camp) Camp->Walk(Motion, Travel);
		else Motion.Walk(Wall, Head, Travel);
	}
}

EClimbTransition FClimbTracking::Climb(FClimbMotion& Motion, const AClimbingCrag& Wall, FClimbRope& Rope,
	FClimbInput (&Input)[2], const FQuat& Look, float Dt)
{
	// The rope loads at the start of a fall, but only hangs once it arrests
	// the drop. Sitting back onto a mounted rappel device skips the fall.
	const bool bCanCatch = !Rope.IsTopRope() && !Rope.bHanging && (Motion.IsFalling() || !Rope.Device.bMounted);
	const auto Next = Motion.Step(Wall, Input, Head, Dt, &Rope);
	if (!bCanCatch || !Rope.bHanging || Next != EClimbTransition::None) return Next;

	// Face the rock at the catch height, even after turning physically in
	// flight. The harness may have a different yaw from the headset.
	Motion.BodyRotation = Wall.IntoFace(Motion.Origin + Head).ToOrientationQuat();
	const FQuat Turn = Pivot((Motion.BodyRotation * Look.Inverse()).Rotator().Yaw);
	// This frame's poses were read before the pivot. Move them with the rig
	// immediately, without counting the change of space as a pull.
	Motion.bRebaseGrips = true;
	for (int32 I : {0, 1})
	{
		auto& Sample = Input[I];
		Sample.Palm = Head + Turn.RotateVector(Sample.Palm - Head);
		Sample.Rotation = Turn * Sample.Rotation;
		Sample.GripOffset = Turn.RotateVector(Sample.GripOffset);
		auto& Hand = Motion.Hands[I];
		Hand.Preview = EClimbGrip::Free;
		Hand.Contact = {};
		Hand.PalmWorld = FTransform(Sample.Rotation, Motion.Origin + Sample.Palm);
	}
	return Next;
}

// Position only. The shader measures distance to each receiver, so a
// palm that leaves the rock casts no dark patch across the gap.
static void ShadePalms(UMaterialParameterCollectionInstance& Effects, const FClimbMotion& Motion,
	const FClimbInput* Input, bool bElCap)
{
	static const FName Palms[] = {TEXT("LeftPalm"), TEXT("RightPalm")};
	for (int32 I : {0, 1})
	{
		const auto& Anchor = Motion.Hands[I];
		FLinearColor Pose = FLinearColor::Transparent;
		if (Input && (Input[I].bTracked || Anchor.IsHolding()))
		{
			const FVector P = Motion.bOnTop ? Motion.Origin + Input[I].Palm : Anchor.PalmWorld.GetLocation();
			// M_ElCap, shared by Captain Rock and Josemity Classics,
			// uses a 64 cm interval index. At 900 m, centimetres
			// overflow a half float. Other rock uses multiples of 8 cm.
			// Positive remainders keep alpha 0 reserved for hidden hands.
			const double Step = bElCap ? 64. : 8.;
			const double Index = FMath::FloorToDouble((P.Z - 1.) / Step);
			const double High = Index * Step;
			Pose = FLinearColor(P.X, P.Y, bElCap ? Index : High, P.Z - High);
		}
		Effects.SetVectorParameterValue(Palms[I], Pose);
	}
}

void AClimbingPawn::MoveRig(const FClimbInput* Input)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(Climb_Rig);
	Wall->UpdateDetail(Motion.Origin.Z + 163.);
	// The same world-space effect reaches both eyes without changing the
	// OpenXR projection, controller transforms or the contact mesh.
	if (auto* Effects = GetWorld()->GetParameterCollectionInstance(LedgeEffects))
	{
		Effects->SetScalarParameterValue(TEXT("LedgeHeight"), Motion.Landing.Z);
		Effects->SetScalarParameterValue(TEXT("EdgeWarning"), Motion.EdgeWarning);
		ShadePalms(*Effects, Motion, Camp.Scene == EPlayScene::Crag ? Input : nullptr,
			IsElCap(Wall->GetClimbLevel()) || Wall->GetClimbLevel() == EClimbLevel::Josemity);
	}
	const bool bDim = (Motion.Fear > .02f || Motion.Panic > .02f) && Camp.Scene == EPlayScene::Crag && !Menu.bOpen && FearMaterial;
	PeripheralMask->SetVisibility(bDim || bSummitFade);
	if (bDim || bSummitFade)
	{
		FearMaterial->SetScalarParameterValue(TEXT("Fear"), Motion.Fear);
		FearMaterial->SetScalarParameterValue(TEXT("Panic"), Motion.Panic);
	}
	const FTransform& Calibration = Tracking.Calibration;
	SetActorLocationAndRotation(Motion.Origin + Calibration.GetLocation(), Calibration.GetRotation());
}

bool AClimbingPawn::SelectClimber(int32 Entry)
{
	if (!SaveProgress()) return false;
	const bool bNew = Entry == 0;
	const FClimberSave Selected = bNew ? FClimberSave::Create(Saves.Setup.bCareer) : Saves.Entries[Entry - 1].Game;
	FCareer Next;
	if (Selected.bCareer)
	{
		const bool bLoaded = Next.Load(Selected.CareerName());
		if (!bLoaded && !bNew) return false;
		if (bNew) Next.Difficulty = Saves.Setup.CareerRules();
		// Old saves could have been last used in Sandbox.
		Next.bActive = true;
		Next.bDirty = !bLoaded;
		if (!Next.Save()) return false;
	}
	else if (bNew)
	{
		// Store the fixed settings and starting rack in one verified write.
		FVanMenu NewCamp;
		NewCamp.LoadClimber(Selected, Next);
		NewCamp.Sandbox = Saves.Setup.SandboxRules();
		if (!NewCamp.SaveStandard(NewCamp.Standard)) return false;
	}
	Camp.LoadClimber(Selected, Next);
	Logbook.Slot = Selected.Name(TEXT("RouteTicks"));
	Logbook.Load();
	LoadBelays();
	Exposure = 0.f;
	Saves.Current = Selected;
	return true;
}

void AClimbingPawn::HandleCabinPanel(APlayerController& PC, const FRotator& View, float Across, float Axis,
	bool bSelect, bool bBack)
{
	Tracking.Suspend();
	MoveRig();
	Camp.Prompt.Hide();
	ClimbSounds->SetPaused(true);
	for (auto& Hand : Hands) Hand.SetVisible(false);
	auto& Quit = Camp.Quit;
	const auto Hit = bVR && MenuPanel->IsVisible() ? Laser.Point(MenuPanel.Get(), Quit.bOpen) : FMenuLaser::FHit{};
	const bool bAccept = bVR ? Hit.bClick : bSelect;
	const FVector2D* Point = bVR ? &Hit.Pixel : nullptr;
	const bool bHadCurrent = Saves.Current.IsSet();
	const int32 LastFocus = Quit.Focus;
	const bool bShow = !MenuPanel->IsVisible();
	if (Quit.bOpen)
	{
		if (Quit.Update(Across, bAccept, bBack, Point) == FConfirmDialog::EResult::Accept)
		{
#if PLATFORM_ANDROID
			if (bVR && FrameOpenXR::RequestExit(TEXT("Quit"))) return;
#endif
			UKismetSystemLibrary::QuitGame(this, &PC, EQuitPreference::Quit, false);
			return;
		}
	}
	else if (Saves.Update(Across, Axis, bAccept, bBack, Point,
		!bVR && PC.WasInputKeyJustPressed(EKeys::Delete), bVR && Hit.IsValid() && Laser.Rays[Hit.Hand].bDown))
	{
		if (SelectClimber(Saves.Selection))
		{
			Saves.bOpen = false;
			PendingScene = EPlayScene::Cabin;
			StartTransition(PC, EClimbTransition::ReturnToBase);
		}
		else
		{
			Saves.Error = TEXT("Could not read or write save data. Select again to retry.");
			Saves.bChanged = true;
		}
	}
	else if (bHadCurrent && !Saves.Current)
	{
		// Deleting the active game keeps this screen open. Discard its pending
		// writes before SelectClimber or EndPlay can recreate the deleted slots.
		Camp.Career = {};
		Logbook = {};
		bBelaySavePending[0] = bBelaySavePending[1] = false;
	}
	if (!Saves.bOpen && !Quit.bOpen)
	{
		Camp.WaitForRelease();
		Laser.Reset();
		MenuPanel->SetVisibility(false);
		MenuPanel->SetComponentTickEnabled(false);
		return;
	}
	if (bShow)
	{
		const auto Pose = FSaveMenu::PanelPose(Motion.Origin + Tracking.Head,
			Tracking.Calibration.GetRotation() * View.Quaternion());
		MenuPanel->SetWorldLocationAndRotation(Pose.GetLocation(), Pose.GetRotation());
		int32 W, H;
		PC.GetViewportSize(W, H);
		MenuPanel->SetWorldScale3D(FVector(bVR ? .115 : FMath::Min(.135, .215 * H / FMath::Max(1, W))));
		MenuPanel->SetVisibility(true);
	}
	if (Quit.bOpen)
	{
		if (bShow || LastFocus != Quit.Focus) Quit.Draw(*MenuPanel, bVR);
	}
	else if (Saves.bChanged)
	{
		Saves.Draw(*MenuPanel, bVR);
		Saves.bChanged = false;
	}
}

void AClimbingPawn::LoadBelays()
{
	Camp.SetElCapBelay(Camp.Career.bActive ? Camp.Career.Belays[0] : ElCap::Load(Camp.Slot.Name(ElCap::ProgressSlot)));
	FreeBelay = Camp.Career.bActive ? Camp.Career.Belays[1] : ElCap::Load(Camp.Slot.Name(ElCap::FreeSlot));
	bBelaySavePending[0] = bBelaySavePending[1] = false;
}

bool AClimbingPawn::SaveProgress()
{
	Logbook.Flush();
	if (Camp.Career.bActive)
	{
		auto& C = Camp.Career;
		C.Belays[0] = Camp.ElCapBelay();
		C.Belays[1] = FreeBelay;
		C.bDirty |= bBelaySavePending[0] || bBelaySavePending[1];
		bBelaySavePending[0] = bBelaySavePending[1] = !C.Save();
	}
	else
	{
		if (bBelaySavePending[0])
			bBelaySavePending[0] = !ElCap::Save(Camp.Slot.Name(ElCap::ProgressSlot), Camp.ElCapBelay());
		if (bBelaySavePending[1])
			bBelaySavePending[1] = !ElCap::Save(Camp.Slot.Name(ElCap::FreeSlot), FreeBelay);
	}
	return !Camp.Career.bDirty && !Logbook.Pending() && !bBelaySavePending[0] && !bBelaySavePending[1];
}

void AClimbingPawn::PlaceGear(const FRouteStart& Start)
{
	MatRoute = Start.Index;
	Gear.Mat.MoveTo(Start.Mat);
	Guide.SetStand(Start.Mat);
	// Move the flaked rope, but never drag an active protection chain.
	if (Rope.Belay == INDEX_NONE && Rope.Clips.IsEmpty())
	{
		Rope.GroundFeed = Start.Feed;
		Rope.LeadLength = 0.;
		if (!Rope.Spans.IsEmpty()) Rope.Spans[0] = {};
	}
}

void AClimbingPawn::FollowStart(const FVector& Head)
{
	if (Guide.IsOpen() || !CanApproachStart() || Wall->GetClimbLevel() == EClimbLevel::BirchTutorial) return;
	const FVector Feet = Motion.Origin + FVector(Head.X, Head.Y, 0.);
	const FRouteStart* Nearest = nullptr;
	double Best = 115., Current = UE_DOUBLE_BIG_NUMBER;
	for (const auto& Start : Wall->RouteStarts())
	{
		if (FMath::Abs(Feet.Z - Start.Feet.Z) > 40.) continue;
		const double Distance = FVector::Dist2D(Feet, Start.Feet);
		if (Start.Index == MatRoute) Current = Distance;
		else if (Distance < Best)
		{
			Nearest = &Start;
			Best = Distance;
		}
	}
	// Avoid switching back and forth where approaches meet. Allow room
	// for a player leaning over a bare stone before moving the gear.
	if (!Nearest || Best + 25. >= Current ||
		Protection::FGearMat::BlocksAt(Nearest->Mat, Motion.Origin) ||
		Protection::FGearMat::BlocksAt(Nearest->Mat, Feet)) return;
	PlaceGear(*Nearest);
	// Walking up in Career is the same commitment as choosing the line
	// in the book. Never reset a pitch that is still tied to protection.
	if (Camp.Career.bActive && Rope.Belay == INDEX_NONE && Rope.Clips.IsEmpty() && Attempt.Index != Nearest->Index)
	{
		const auto& Line = ClimbRoutes::For(Wall->GetClimbLevel())[Nearest->Index];
		BeginAttempt(Camp.Career.Lock(Line).IsEmpty() ? Nearest->Index : INDEX_NONE, false);
	}
}

void AClimbingPawn::BeginAttempt(int32 Choice, bool bRestoreBelay)
{
	const auto Level = Wall->GetClimbLevel();
	Attempt.Start(Level, Choice, Rope.Belay);
	const auto& C = Camp.Career;
	if (!C.bActive) return;
	GoodPlacements.Reset();
	if (Attempt.Belay == INDEX_NONE) bFell = false;
	else if (IsElCap(Level) && bRestoreBelay)
		bFell = C.BelayFalls[Level == EClimbLevel::Freerider ? 1 : 0];
	bFirstTry = Attempt.Line && Attempt.Belay == INDEX_NONE && !(C.Tried & Attempt.Line->Bit());
}

void AClimbingPawn::StartRoute(int32 Choice, int32 Restart, bool bApproach, int32 WalkUp)
{
	const auto Level = Wall->GetClimbLevel();
	Rope.Mat.Metres = Camp.Career.Length();
	Camp.Park(*Wall);
	MatRoute = INDEX_NONE;
	if (Level == EClimbLevel::BirchTutorial)
	{
		Tutorial.Arrive(this, GearPreview, Motion, Gear, Rope, *Wall, Camp, Guide, Choice, WalkUp, bVR);
		return;
	}
	// Visiting the crag without a route keeps the walk-up start of The Snout.
	if (bApproach && IsElCap(Level)) Choice = Level == EClimbLevel::Freerider ? 1 : 0;
	const auto Routes = ClimbRoutes::For(Level);
	const bool bTwoPitch = Routes.IsValidIndex(Choice) && Routes[Choice].HasMiddleBelay() && Restart == Routes[Choice].MiddleStation();
	if (bTwoPitch || (IsElCap(Level) && Restart >= 0 && Restart < ElCap::PitchCount - 1))
	{
		Wall->UpdateDetail(ClimbLedges::For(Level)[Restart] + 163.);
		if (Rope.StartPitch(*Wall, Restart))
		{
			Motion.Landing = Wall->StandingBase(Restart);
			Motion.Stand();
		}
	}
	BeginAttempt(Choice, bApproach || PendingRoute.IsSet());
	auto& C = Camp.Career;
	uint32 Ticks = Logbook.Ticks(Level);
	if (C.bActive)
	{
		Ticks = 0;
		for (int32 I = 0; I < Routes.Num(); ++I)
			if (C.Best[Routes[I].Id] != FCareer::EResult::None) Ticks |= 1u << I;
	}
	Guide.Show(Level, Choice, Ticks, bVR, Camp.ElCapBelay(), FreeBelay, &C, Gear.Mat.Frame);
	for (auto& Hand : Gear.Hands) Hand.bWaitForRelease = true;
	// An untracked walk-up returns to the clipped line without starting a scored attempt.
	const int32 Index = Attempt.Line ? Attempt.Index : WalkUp;
	if (bApproach && !Motion.bOnLedge) return;
	for (const auto& Start : Wall->RouteStarts())
	{
		if (Start.Index != Index) continue;
		PlaceGear(Start);
		if (Motion.bOnLedge) return;
		Motion.Origin = Start.Feet;
		Motion.GroundZ = Start.Feet.Z;
		Motion.bWalked = true;
		break;
	}
}

void AClimbingPawn::PlacePlayer(EClimbTransition Destination)
{
	if (PendingScene || PendingRoute) InjuryTime = 0.f;
	TRACE_CPUPROFILER_EVENT_SCOPE(Climb_PlacePlayer);
	const bool bTravel = PendingScene.IsSet();
	// Consume the shelf selection before Enter resets the van and loads the standard rack.
	const int32 Choice = bTravel ? Camp.ArrivalRoute : PendingRoute.Get(Attempt.Index);
	const int32 WalkUp = Rope.FinishIndex;
	const int32 Restart = bTravel || PendingRoute ? Camp.ResumeBelay :
		Rope.FinishIndex != INDEX_NONE ? INDEX_NONE : Attempt.Belay;
	if (Destination == EClimbTransition::ReturnToBase)
	{
		SaveProgress();
		Guide.Hide();
		Attempt = {};
		FinishTime = 0.f;
	}
	Camp.Prompt.Hide();
	if (Destination == EClimbTransition::Stand) Motion.Stand();
	else Motion.Place(Destination == EClimbTransition::TopOut);
	DesktopPalm[0] = FVector(44., -31., 132.);
	DesktopPalm[1] = FVector(40., 33., 158.);
	DesktopDirection[0] = DesktopDirection[1] = 0;
	DesktopTrigger[0] = DesktopTrigger[1] = 0.f;
	Gear.Reset(Destination != EClimbTransition::ReturnToBase, Destination == EClimbTransition::Stand);
	Rope.Reset(Destination != EClimbTransition::ReturnToBase);
	if (PendingScene)
	{
		Tutorial.Stop();
		const bool bClimbing = *PendingScene == EPlayScene::Crag;
		if (bClimbing)
		{
			Wall->SetClimbLevel(Camp.Destination);
			Rope.UseStations(Wall->GetClimbLevel());
		}
		if (*PendingScene == EPlayScene::Cabin)
			for (int32 J = 0; J < UE_ARRAY_COUNT(Destinations); ++J)
				Camp.SandboxTicks[J] = Logbook.Ticks(Destinations[J].Level);
		Camp.Enter(*PendingScene, Motion, Gear);
		Camp.Prompt.SetMaterial(bClimbing ? TopoPrint.Get() : nullptr);
		Gear.Mat.Label.SetMaterial(bClimbing ? TopoPrint.Get() : nullptr);
		PendingScene.Reset();
		Rope.Knot.Mesh->SetVisibility(bClimbing);
		Rope.Tube.Mesh->SetVisibility(bClimbing);
		if (!bClimbing)
		{
			for (auto& Station : Rope.Stations) Station.Render(false, false);
			DesktopPalm[0] = FVector(29., -22., 106.);
			DesktopPalm[1] = FVector(29., 22., 106.);
		}
		for (auto& Hand : Gear.Hands) Hand.bWaitForRelease = true;
	}
	if (PendingRoute)
	{
		// Keep any changes made to the rack on the approach.
		Wall->SetClimbLevel(Camp.Destination);
		Rope.UseStations(Camp.Destination);
	}
	if (Destination == EClimbTransition::ReturnToBase && Camp.Scene == EPlayScene::Crag)
		StartRoute(Choice, Restart, bTravel && Choice == INDEX_NONE, WalkUp);
	PendingRoute.Reset();
	PulseTime[0] = PulseTime[1] = 0.f;
	FeelCooldown[0] = FeelCooldown[1] = 0.f;
	Felt[0] = Felt[1] = false;
	FeltTwist[0] = FeltTwist[1] = false;
	Tracking.OnPlacement();
	Tracking.Suspend();
	if (!bVR) Tracking.Calibration = FTransform(Motion.BodyRotation);
	MoveRig();
}

// Two independent virtual controllers for testing in the editor without an HMD.
int32 AClimbingPawn::ReadDesktop(APlayerController& PC, FClimbInput (&Input)[2], float Dt)
{
	// Look up from the pile while aiming horizontally at the sliding door.
	const bool bLookAtTable = Camp.Scene == EPlayScene::Table && !PC.IsInputKeyDown(EKeys::T);
	const double Pitch = bLookAtTable || Tutorial.AtMat() ? -44. : Camp.Scene == EPlayScene::Cabin ? -18. : -10.;
	Eyes->SetRelativeRotation(FRotator(PC.IsInputKeyDown(EKeys::V) ? -70. : Pitch, 0., 0.));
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
	if (!Guide.IsOpen())
	{
		DesktopPalm[0] += FVector(0., Axis(EKeys::D, EKeys::A), Axis(EKeys::W, EKeys::S)) * Speed;
		DesktopPalm[1] += FVector(0., Axis(EKeys::Right, EKeys::Left), Axis(EKeys::Up, EKeys::Down)) * Speed;
	}
	for (int32 I = 0; I < 2; ++I)
	{
		FVector& Palm = DesktopPalm[I];
		Palm.X += Axis(I ? EKeys::Period : EKeys::F, I ? EKeys::Comma : EKeys::C) * Speed * .4f;
		Palm.X = FMath::Clamp(Palm.X, -41., 68.);
		Palm.Y = FMath::Clamp(Palm.Y, -74., 74.);
		Palm.Z = FMath::Clamp(Palm.Z, 54., 210.);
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
		const bool bHorizontal = PC.IsInputKeyDown(EKeys::T);
		if (Shortcut != INDEX_NONE || Gear.Hands[I].IsCarrying() || Gear.Hands[I].Near != INDEX_NONE)
		{
			// Turn around the cable itself to expose the nut's second taper.
			const FQuat Turn(FVector::UpVector, Direction * UE_DOUBLE_HALF_PI);
			const FQuat Stem = bHorizontal
				? FRotationMatrix::MakeFromXZ(FVector::RightVector, FVector::ForwardVector).ToQuat()
				: FRotator(-25., 0., 0.).Quaternion();
			Input[I].Rotation = Stem * Turn * FRotator(25., 0., Side * 90.).Quaternion();
			continue;
		}
		const bool bSideways = Direction % 2 != 0;
		// The mouse supplies the twist. On gentler terrain lower the
		// hand with the movement keys to finish the lock.
		const bool bTwist = Motion.Hands[I].Preview == EClimbGrip::FingerJam && Input[I].Squeeze > .5f;
		if (bHorizontal || PC.IsInputKeyDown(EKeys::Y))
		{
			Input[I].Rotation = bHorizontal ? FRotator(0., 0., Side * (90. * Direction + (bTwist ? 30. : 0.))).Quaternion()
				: FRotator(0., -65. * Side, -90. * Side).Quaternion();
			continue;
		}
		const bool bUndercling = PC.IsInputKeyDown(I ? EKeys::RightShift : EKeys::LeftShift);
		Input[I].Rotation = bUndercling ? FRotator(-45., 0., 180.).Quaternion()
			: FRotator(bSideways ? (bTwist ? 25. : 0.) : 59., 0.,
				Side * (90. * Direction + (bTwist ? 30. : 0.))).Quaternion();
	}
	return Shortcut;
}

void AClimbingPawn::StartTransition(APlayerController& PC, EClimbTransition Next)
{
	StopHaptics(PC);
	Laser.Reset();
	FallAudio.Stop();
	if (!Motion.IsFalling() && (Next == EClimbTransition::Stand || Next == EClimbTransition::TopOut))
	{
		if (bVR) Tracking.CenterStance(Motion);
		Motion.BeginMantle(Next == EClimbTransition::TopOut);
		Gear.Reset(true, Next != EClimbTransition::TopOut);
		Rope.Unload();
		Rope.Device = {};
		for (auto& Hand : Rope.Hands) Hand = {};
		return;
	}
	Transition = Next;
	// Camera fades rely on post-processing that the Frame's mobile
	// forward renderer skips. Use the existing stereo mask for the clip.
	if (Next == EClimbTransition::ReturnToBase && Rope.FinishIndex != INDEX_NONE && FearMaterial)
	{
		bSummitFade = true;
		FadeTime = 0.f;
		return;
	}
	FadeTime = Rope.FinishIndex != INDEX_NONE ? .42f : .16f;
	PC.PlayerCameraManager->StartCameraFade(0.f, 1.f, FadeTime, FLinearColor::Black, false, true);
}

bool AClimbingPawn::AdvanceSummitFade(float Dt)
{
	// Keep both sides of the move black for at least one rendered frame,
	// even when loading the base or saving progress stalls the game thread.
	constexpr float Out = .45f, Hold = .10f, In = .55f;
	FadeTime += FMath::Min(Dt, .05f);
	const bool bLeaving = Transition != EClimbTransition::None;
	const float Opacity = bLeaving ? FMath::SmoothStep(0.f, Out, FadeTime)
		: 1.f - FMath::SmoothStep(Hold, Hold + In, FadeTime);
	FearMaterial->SetScalarParameterValue(TEXT("SummitFade"), Opacity);
	if (bLeaving)
	{
		if (FadeTime >= Out + Hold)
		{
			PlacePlayer(Transition);
			Transition = EClimbTransition::None;
			FadeTime = 0.f;
		}
		return true;
	}
	if (FadeTime >= Hold + In) bSummitFade = false;
	// Recalibrate under black, then let the normal tick refresh the hands
	// and rope as the base becomes visible.
	if (FadeTime > Hold) return false;
	MoveRig();
	return true;
}

bool AClimbingPawn::HandleMenu(APlayerController& PC, bool bToggle, bool bAccept, float Axis)
{
	if (Guide.IsOpen())
	{
		Menu.Observe(bToggle, bAccept);
		return false;
	}
	const bool bWasOpen = Menu.bOpen;
	const int32 Previous = Menu.Selection;
	TOptional<int32> Target;
	if (bVR)
	{
		const auto Hit = bWasOpen ? Laser.Point(MenuPanel.Get()) : FMenuLaser::FHit{};
		Target = FClimbMenu::PointAt(Hit.Pixel, Attempt.Line!=nullptr);
		bAccept = Hit.bClick;
	}
	auto Action = Menu.Update(bToggle, Axis, bAccept, Target);
	if (!bVR && PC.WasInputKeyJustPressed(EKeys::R))
	{
		Menu.bOpen = false;
		Action = FClimbMenu::EAction::DesktopReset;
	}
	if (Menu.bOpen != bWasOpen)
	{
		Tracking.Suspend();
		MenuPanel->SetVisibility(Menu.bOpen);
		if (!Menu.bOpen)
		{
			Laser.Hide();
			MenuPanel->SetComponentTickEnabled(false);
		}
		// Controllers may move a long way during a pause. Resume with
		// fresh pull deltas while keeping the original anchors in place.
		Motion.bRebaseGrips = true;
		if (Menu.bOpen)
		{
			Camp.ParkedVan.Highlight(FLinearColor::Transparent);
			Laser.Hide();
			// A held Resume or a grip begun while paused cannot pick up the guide.
			Guide.WaitForRelease();
			PeripheralMask->SetVisibility(false);
			Tutorial.Hide();
			if (Camp.Scene == EPlayScene::Crag) Camp.Prompt.Hide();
			Gear.HideHeld();
			if (auto* Effects = GetWorld()->GetParameterCollectionInstance(LedgeEffects))
				ShadePalms(*Effects, Motion, nullptr, false);
			FVector Eye;
			FRotator View;
			PC.GetPlayerViewPoint(Eye, View);
			const FQuat Facing = View.Quaternion() * FRotator(0., 180., 0.).Quaternion();
			MenuPanel->SetWorldLocationAndRotation(Eye + View.Vector() * 120., Facing);
			int32 Width, Height;
			PC.GetViewportSize(Width, Height);
			const double Aspect = Width > 0 && Height > 0 ? double(Width) / Height : 1.;
			MenuPanel->SetWorldScale3D(FVector(bVR ? .115 : FMath::Min(.128, .24 / Aspect)));
			StopHaptics(PC);
			for (auto& Hand : Hands) Hand.SetVisible(false);
		}
	}
	if (Menu.bOpen && (!bWasOpen || Previous != Menu.Selection))
	{
		const auto Level = Wall->GetClimbLevel();
		// The summit is uneven. Walking across a dip still counts as a top-out.
		const double Height = Attempt.bComplete ? Attempt.Line->Crack().Height : Motion.Origin.Z;
		Menu.Draw(*MenuPanel, Level, bVR, Height, Attempt, Motion.Origin + Tracking.Head);
	}
	if (Action == FClimbMenu::EAction::Van) PendingScene = EPlayScene::Cabin;
	if (Action != FClimbMenu::EAction::None) StartTransition(PC, EClimbTransition::ReturnToBase);
	return Menu.bOpen || (bVR && bWasOpen) || Action != FClimbMenu::EAction::None;
}

bool AClimbingPawn::PointAtVan(const FClimbInput (&Input)[2], const FVector& Forward)
{
	// Nearby previews must not disarm a free controller. Only hands
	// actually holding something are unavailable to point.
	bool Free[2];
	for (int32 I : {0,1})
		Free[I] = Input[I].bTracked && !Motion.Hands[I].IsHolding() && !Gear.Hands[I].IsCarrying() &&
			!Rope.Hands[I].IsHolding() && Rope.Device.Hand != I;

	// Match the ledge dolly in WallMaterials.py. Aim at the rendered
	// van, then check the corresponding physical point against the crag.
	const double Drop = FMath::Max(0., Motion.Landing.Z - Camp.Parking.GetLocation().Z);
	const double K = .16 * Motion.EdgeWarning * FMath::SmoothStep(25., 160., Drop);
	const FTransform Dolly(FQuat::Identity, {0., 0., -K * Motion.Landing.Z}, {1., 1., 1. + K});
	const FVector Eye = Motion.Origin + Tracking.Head;
	const auto Hit = Laser.PointBox(Camp.Parking * Dolly, FVanMenu::Exterior, Free, Eye, Forward, 1.25,
		[&](const FVector& Point) { return Wall->HasSightLine(Eye, Dolly.InverseTransformPosition(Point)); });
	Camp.ParkedVan.Highlight(Hit.IsValid() ? FLinearColor(.008f,.34f,.055f,.34f) : FLinearColor::Transparent);
	return Hit.bClick;
}

bool AClimbingPawn::CanApproachStart() const
{
	return Motion.CanWalk() && !Motion.bOnTop && !Motion.bOnLedge && !Motion.IsMantling() &&
		!Rope.Hands[0].IsHolding() && !Rope.Hands[1].IsHolding() && Rope.Device.Hand == INDEX_NONE;
}

bool AClimbingPawn::CanChooseRoute() const
{
	return CanApproachStart() && !Gear.Hands[0].IsCarrying() && !Gear.Hands[1].IsCarrying();
}

bool AClimbingPawn::HandleGuide(APlayerController& PC, const FClimbInput (&Input)[2], const FQuat& Look,
	bool bToggle, bool bAccept, bool bSummon, float Axis, float Dt)
{
	if (Wall->GetClimbLevel() == EClimbLevel::BirchTutorial && !Tutorial.Choosing()) return false;
	const bool bWasOpen = Guide.IsOpen();
	// A hand supporting the climber or holding equipment stays anchored.
	FClimbInput Reader[] = {Input[0], Input[1]};
	for (int32 I : {0, 1})
		Reader[I].bTracked &= !Motion.Hands[I].IsHolding() && !Gear.Hands[I].IsCarrying() &&
			!Rope.Hands[I].IsHolding() && Rope.Device.Hand != I;
	const bool bAtBase = CanChooseRoute();
	const int32 Selected = Guide.Update(Motion.Origin + Tracking.Head, Look, Motion, Reader,
		bAtBase, bAccept && !(bVR && bWasOpen), bToggle, Axis, Dt, bSummon);
	if (!bWasOpen && !Guide.IsOpen()) return false;
	Tutorial.Hide();
	Laser.Hide();
	Camp.ParkedVan.Highlight(FLinearColor::Transparent);

	Camp.Prompt.Hide();
	// On the ground the reader can walk away with their harness. While
	// reading on the wall or on a ledge, keep the climb paused as before.
	if (!bAtBase || !bWasOpen) Tracking.Suspend();
	Motion.bRebaseGrips = !bAtBase;
	if (bAtBase)
	{
		const FClimbInput Idle[2] = {};
		Gear.Update(Motion, Tracking.Head, Idle, *Wall, Dt);
		Rope.Update(Motion, Gear, *Wall, Tracking.Head, Idle, Dt);
	}
	for (int32 I : {0, 1})
	{
		if (!Reader[I].bTracked)
		{
			if (!Input[I].bTracked && !Motion.Hands[I].IsHolding()) Hands[I].SetVisible(false);
			continue;
		}
		Gear.Hands[I].bWaitForRelease = true;
		Motion.Hands[I].Preview = EClimbGrip::Free;
		Motion.Hands[I].Contact = {};
		Motion.Hands[I].PalmWorld = FTransform(Input[I].Rotation, Motion.Origin + Input[I].Palm);
		Hands[I].SetVisible(Input[I].bTracked);
		if (Input[I].bTracked) PoseHand(I, Input[I], Dt);
	}
	if (!bWasOpen) StopHaptics(PC);
	MoveRig(Input);
	if (Selected != INDEX_NONE)
	{
		PendingRoute = Selected;
		Camp.Destination = ClimbRoutes::For(Wall->GetClimbLevel())[Selected].Level;
		Camp.ResumeBelay = Guide.Resume() ? (Selected == 0 ? Camp.ElCapBelay() : FreeBelay) : INDEX_NONE;
		StartTransition(PC, EClimbTransition::ReturnToBase);
	}
	return true;
}

void AClimbingPawn::GroundFall()
{
	auto& Career = Camp.Career;
	if (!Motion.bUseSkills || !Career.bActive) return;
	const double Drop = FMath::Max(0., Motion.FallStartZ - Motion.Origin.Z);
	if (Career.Difficulty.Fatal(Drop))
	{
		// Only the selected career owns this fall. Disarm both paths that
		// flush progress during the transition and shutdown before deleting.
		if (!Saves.Current || !Camp.Slot.bCareer || *Saves.Current != Camp.Slot) return;
		const FClimberSave Lost = Camp.Slot;
		Saves.Current.Reset();
		Career = {};
		Logbook = {};
		bBelaySavePending[0] = bBelaySavePending[1] = false;
		const bool bRemoved = Lost.DeleteFiles();
		PendingScene = EPlayScene::Cabin;
		Saves.Open();
		Saves.Error = bRemoved ? FString::Printf(TEXT("Fatal %.1f m ground fall. Career deleted."), Drop / 100.) :
			TEXT("Fatal fall. Could not remove all save files.");
		return;
	}
	if (!Career.Difficulty.bHospital) return;
	const int32 Fee = Career.Difficulty.HospitalFee(Drop, Career.Cash);
	Career.Cash -= Fee;
	Career.bDirty = true;
	Injury = FString::Printf(TEXT("%.1f m fall    Hospital $%d    $%d left"), Drop / 100., Fee, Career.Cash);
	InjuryTime = 6.f;
	SaveProgress();
}

void AClimbingPawn::TrackRoute(int32 PreviousBelay, const FVector& Head, float Dt)
{
	const auto Level = Wall->GetClimbLevel();
	if (Level == EClimbLevel::BirchTutorial) return;
	const FVector Eye = Motion.Origin + Head;
	const bool bBigWall = IsElCap(Level);
	const int32 Side = Level == EClimbLevel::Freerider ? 1 : 0;
	const bool bTwoPitch = Attempt.Line && Attempt.Line->HasMiddleBelay();
	if (Rope.Belay > PreviousBelay && Attempt.Clip(Rope.Belay) && bBigWall)
	{
		const int32 Best = Side ? FreeBelay : Camp.ElCapBelay();
		if (Rope.Belay > Best || (Camp.Career.bActive && Rope.Belay == Best && !bFell && Camp.Career.BelayFalls[Side]))
		{
			if (Side) FreeBelay = Rope.Belay;
			else Camp.SetElCapBelay(Rope.Belay);
			if (Camp.Career.bActive) Camp.Career.BelayFalls[Side] = bFell;
			bBelaySavePending[Side] = true;
			SaveProgress();
		}
	}
	if (Attempt.Line && !Attempt.bFinished)
	{
		for (const auto& Hand : Motion.Hands)
			if (Hand.IsHolding() && !Hand.Contact.bOffRoute) Attempt.Catch(Hand.Contact.Point);
		if (Motion.bOnTop && !Motion.IsMantling())
		{
			if (Attempt.Finish(Motion.Landing))
			{
				if (Camp.Career.bActive)
				{
					using R = FCareer::EResult;
					const R Result = bFell ? R::Go : bFirstTry ? R::Onsight : R::Redpoint;
					const int32 Reward = Camp.Career.Award(*Attempt.Line, Result);
					Receipt = FString::Printf(TEXT("%s   +$%d   %d XP"), bFell ? TEXT("GO") : bFirstTry ? TEXT("Onsight") : TEXT("Redpoint"), Reward, Camp.Career.XP);
					SaveProgress();
				}
				else Logbook.Record(*Attempt.Line);
				UE_LOG(LogTemp, Display, TEXT("Route complete: %s / %s"), ClimbRoutes::CragName(Level), Attempt.Line->Name);
			}
			FinishTime = 6.f;
		}
	}
	FinishTime = FMath::Max(0.f, FinishTime - Dt);
	if (InjuryTime > 0.f)
	{
		InjuryTime -= Dt;
		if (Motion.HasFooting())
		{
			Camp.Prompt.Show(Injury, Eye + Motion.BodyRotation.RotateVector(FVector(78.,0.,-13.)), Eye, 3.2);
			return;
		}
		InjuryTime = 0.f;
	}
	if (Attempt.bFinished && FinishTime > 0.f)
	{
		const FString Status = Attempt.bComplete ?
			(Camp.Career.bActive ? (Camp.Career.bDirty ? FString(TEXT("Save failed")) : Receipt) : FString(Logbook.Pending() ? TEXT("Complete. Save failed") : TEXT("Route complete"))) :
			(bBigWall || (bTwoPitch && Attempt.Belay == INDEX_NONE) ? TEXT("Missed belay") : TEXT("Off-route finish"));
		Camp.Prompt.Show(Status + TEXT("   /   ") + Attempt.Line->Name, Motion.Landing + FVector(85., 0., 194.), Eye, 8.);
		return;
	}
	if ((bBigWall || (bTwoPitch && Motion.Landing.Z == Attempt.Line->MiddleHeight())) && Motion.bOnLedge && !Motion.IsMantling())
	{
		const int32 Stance = bTwoPitch ? Attempt.Line->MiddleStation() : ElCap::PitchAt(Motion.Landing.Z) - 1;
		const FVector Label = Motion.Landing + FVector(34., 0., bVR ? 184. : 169.);
		if ((bBigWall && Stance > Attempt.Belay + 1) || (bTwoPitch && Attempt.NextHeight() <= Attempt.Line->MiddleHeight()))
		{
			Camp.Prompt.Show(bTwoPitch ? FString(TEXT("Missed a section on pitch 1. Return to the van to retry.")) :
				FString::Printf(TEXT("Missed belay at %.0f m. Return to the van to retry."), Attempt.NextHeight() / 100.),
				Label, Eye, 2.45);
			return;
		}
		if (Stance > Rope.Belay)
		{
			const bool bOne = Rope.Clips.Contains(FClimbRope::FixedDraw(Stance, 0)) ||
				Rope.Clips.Contains(FClimbRope::FixedDraw(Stance, 1));
			Camp.Prompt.Show(bOne ? TEXT("Clip the other draw") : TEXT("Clip both draws to start the next pitch"),
				Label, Eye, 2.45);
			return;
		}
		if (bBigWall && bBelaySavePending[Side])
		{
			Camp.Prompt.Show(TEXT("Save failed. Belay kept for this session."), Label, Eye, 2.45);
			return;
		}
	}
	if (CanChooseRoute() && Guide.NearStand(Eye))
	{
		const FString Lock = Camp.Career.bActive && !Attempt.Line && MatRoute != INDEX_NONE ?
			Camp.Career.Lock(ClimbRoutes::For(Level)[MatRoute]) : FString();
		Camp.Prompt.Show(Lock.IsEmpty() ? FString(Guide.ApproachHint()) : Lock, Guide.Home() + FVector(0., 0., 25.), Eye, 8.);
		return;
	}
	Camp.Prompt.Hide();
}

// IsTracked reports whether a pose is available. OpenXR can supply an
// inferred pose after losing tracking, including the last known position.
static bool HasHandPose(const UMotionControllerComponent& Source)
{
	return Source.IsTracked() && Source.CurrentTrackingStatus == ETrackingStatus::Tracked &&
		Source.GetRelativeTransform().IsValid();
}

TOptional<float> FGripWarning::Update(bool bHolding, float Previous, float Grip, float Dt)
{
	if (!bHolding)
	{
		*this = {};
		return {};
	}
	// The cuff rounds up to five marks. Warn only on the way down.
	if (Grip <= .2f) bBuzz = true;
	if (bBuzz) return .52f;
	if (Previous > .4f && Grip <= .4f) Beat = 0.f;
	if (Beat < 0.f) return {};
	const float T = Beat;
	Beat += Dt;
	if (Beat >= .205f) Beat = -1.f;
	if (T < .065f) return .62f;
	return T < .15f ? 0.f : .44f;
}

void AClimbingPawn::StopHaptics(APlayerController& PC)
{
	for (int32 I : {0, 1})
	{
		if (bVibrating[I]) PC.SetHapticsByValue(0.f, 0.f, I ? EControllerHand::Right : EControllerHand::Left);
		Warnings[I] = {};
		bVibrating[I] = false;
		PulseTime[I] = 0.f;
	}
}

void AClimbingPawn::Tick(float Dt)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(Climb_Tick);
	Super::Tick(Dt);
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC || !PC->IsLocalController() || !Wall)
	{
		ClimbSounds->SetPaused(true);
		return;
	}
	if (!bSummitFade && Transition != EClimbTransition::None)
	{
		FadeTime -= Dt;
		if (FadeTime > 0.f)
		{
			return;
		}
		PlacePlayer(Transition);
		Transition = EClimbTransition::None;
		PC->PlayerCameraManager->StartCameraFade(1.f, 0.f, .26f, FLinearColor::Black, false, false);
	}

	if (bVR && FApp::UseVRFocus() && !FApp::HasVRFocus())
	{
		StopHaptics(*PC);
		Laser.Reset();
		Guide.WaitForRelease();
		Camp.WaitForRelease();
		Tracking.Suspend();
		ClimbSounds->SetPaused(true);
		FallAudio.Stop();
		Motion.bRebaseGrips = true;
		return;
	}
	const bool bClimbing = Camp.Scene == EPlayScene::Crag;
	const auto* Enhanced = CastChecked<UEnhancedInputComponent>(InputComponent);
	const bool bSelect = PC->IsInputKeyDown(EKeys::Enter) || Enhanced->GetBoundActionValue(SelectMenu).Get<bool>();
	const bool bBack = PC->IsInputKeyDown(EKeys::M) || PC->IsInputKeyDown(EKeys::Escape)
		|| Enhanced->GetBoundActionValue(ToggleMenu).Get<bool>();
	const bool bTopo = Enhanced->GetBoundActionValue(CallTopo).Get<bool>();
	const bool bSummon = (bTopo && !bTopoDown) || PC->WasInputKeyJustPressed(EKeys::G);
	bTopoDown = bTopo;
	const float RightStickY = Enhanced->GetBoundActionValue(NavigateMenu).Get<float>();
	// Keep the right stick for rappelling. Sample aim even when the
	// simulation is paused, without rebasing either climbing grip.
	const bool bReadVan = Camp.Scene == EPlayScene::Cabin && Camp.HasBookOut();
	const bool bLaser = Saves.bOpen || Camp.Quit.bOpen || Menu.bOpen || Camp.Scene == EPlayScene::Gym;
	if (bVR)
	{
		for (int32 I : {0,1})
		{
			const bool bTracked = HasHandPose(*Controllers[I]);
			const auto& Aim = HasHandPose(*AimPoses[I]) ? AimPoses[I] : Controllers[I];
			const float Pull=Enhanced->GetBoundActionValue(Trigger[I]).Get<float>();
			Laser.Rays[I].Sample(Controllers[I]->GetComponentTransform(),Aim->GetComponentTransform(),bTracked,Pull,Dt,
				Enhanced->GetBoundActionValue(Grab[I]).Get<float>());
			// Consume a trigger used to resume until the player lets it go.
			if (bLaser && Pull>=.56f) bMenuTrigger[I]=true;
			else if (bTracked && Pull<.26f) bMenuTrigger[I]=false;
		}
	}
	float Axis = bVR ? 0.f : RightStickY;
	if (PC->IsInputKeyDown(EKeys::Up) || PC->IsInputKeyDown(EKeys::W)) Axis = 1.f;
	if (PC->IsInputKeyDown(EKeys::Down) || PC->IsInputKeyDown(EKeys::S)) Axis = -1.f;
	if (bClimbing && !bSummitFade && HandleMenu(*PC, bBack, bSelect, Axis))
	{
		ClimbSounds->SetPaused(true);
		FallAudio.Stop();
		return;
	}
	FClimbInput Input[2];
	int32 Shortcut = INDEX_NONE;
	float X[2] = {};
	bool Busy[2] = {};
	bool Tracked[2] = {};
	for (int32 I = 0; I < 2; ++I)
	{
		X[I] = Enhanced->GetBoundActionValue(StickX[I]).Get<float>();
		Tracked[I] = bVR && HasHandPose(*Controllers[I]);
		Busy[I] = Gear.Hands[I].IsCarrying() || (bVR && (!Tracked[I] ||
			Enhanced->GetBoundActionValue(Grab[I]).Get<float>() >= .26f ||
			Enhanced->GetBoundActionValue(Trigger[I]).Get<float>() >= .26f));
	}
	FVector2D Stick(X[0], Enhanced->GetBoundActionValue(WalkForward).Get<float>());
	double Turn = X[1];
	FRotator View = FRotator::ZeroRotator;
	if (bVR)
	{
		FQuat Orientation = FQuat::Identity;
		FVector Position = FVector::ZeroVector;
		const auto& XR = GEngine->XRSystem;
		constexpr int32 Hmd = IXRTrackingSystem::HMDDeviceId;
		const bool bValid = XR.IsValid() && XR->IsTracking(Hmd) &&
			XR->GetCurrentPose(Hmd, Orientation, Position) && Orientation.IsNormalized();
		if (bValid) View = Orientation.Rotator();
		const double HomeYaw = !bClimbing ? FVanMenu::Site.Rotator().Yaw :
			Tutorial.AtMat() ? Gear.Mat.Frame.Rotator().Yaw : Tutorial.Returning() ? 180. : 0.;
		if (!Tracking.Update(Motion, bValid, Position, View.Yaw, HomeYaw))
		{
			StopHaptics(*PC);
			Laser.Reset();
			Guide.WaitForRelease();
			Camp.WaitForRelease();
			ClimbSounds->SetPaused(true);
			FallAudio.Stop();
			return;
		}
	}
	else
	{
		Tracking.Head = Tracking.Calibration.TransformPosition(Eyes->GetRelativeLocation());
		Stick.X += int32(PC->IsInputKeyDown(EKeys::NumPadSix)) - int32(PC->IsInputKeyDown(EKeys::NumPadFour));
		Stick.Y += int32(PC->IsInputKeyDown(EKeys::NumPadEight)) - int32(PC->IsInputKeyDown(EKeys::NumPadTwo));
		Turn += int32(PC->IsInputKeyDown(EKeys::NumPadNine)) - int32(PC->IsInputKeyDown(EKeys::NumPadSeven));
	}
	if (bSummitFade && AdvanceSummitFade(Dt)) return;
	const bool bOpenSaves = bBack && !bBackDown && Camp.CanOpenMenu();
	bBackDown = bBack;
	if (bOpenSaves && !Saves.bOpen)
	{
		Camp.Bed.Highlight(FLinearColor::Transparent);
		Laser.Reset();
		Saves.Open();
	}
	float Across = bVR ? 0.f : X[1];
	if (PC->IsInputKeyDown(EKeys::Left)) Across = -1.f;
	if (PC->IsInputKeyDown(EKeys::Right)) Across = 1.f;
	if (Saves.bOpen || Camp.Quit.bOpen)
	{
		HandleCabinPanel(*PC, bVR ? View : Eyes->GetRelativeRotation(), Across, Axis, bSelect, bBack);
		return;
	}
	const FVector BeforeWalk = Motion.Origin;
	if ((!Guide.IsOpen() || CanChooseRoute()) && Camp.Scene != EPlayScene::Gym && !Tutorial.Graduating())
		Tracking.Drive(Motion, *Wall, View.Yaw, Stick, Turn, Busy[0], Busy[1], Dt, bClimbing ? nullptr : &Camp);
	if (Gear.Mat.Blocks(Motion.Origin) || Camp.BlocksWalk(Motion.Origin)) Motion.Origin = BeforeWalk;
	const FVector Head = Tracking.Head;
	if (bVR)
	{
		const FTransform& Calibration = Tracking.Calibration;
		for (int32 I = 0; I < 2; ++I)
		{
			if (!Tracked[I]) continue;
			const FTransform Grip = Controllers[I]->GetRelativeTransform() * Calibration;
			const FTransform Surface = HasHandPose(*PalmPoses[I]) ? PalmPoses[I]->GetRelativeTransform() * Calibration : Grip;
			Input[I] = FClimbInput::FromController(Grip, Surface, I == 0, Enhanced->GetBoundActionValue(Grab[I]).Get<float>());
			Input[I].Trigger = bMenuTrigger[I] && !bLaser ? 0.f : Enhanced->GetBoundActionValue(Trigger[I]).Get<float>();
			// A strafe or turn already in progress when picking up a piece
			// must not select a different size.
			if (Gear.Hands[I].Held == INDEX_NONE) bCenterSize[I] = true;
			if (FMath::Abs(X[I]) < .18f) bCenterSize[I] = false;
			Input[I].SizeAxis = bCenterSize[I] ? 0.f : X[I];
		}
	}
	else
	{
		Shortcut = ReadDesktop(*PC, Input, Dt);
		View = Eyes->GetRelativeRotation();
		for (int32 I : {0,1})
		{
			auto& Sample = Input[I];
			Sample.Palm = Tracking.Calibration.TransformPosition(Sample.Palm);
			Sample.Rotation = Tracking.Calibration.GetRotation() * Sample.Rotation;
			const FTransform Aim(Sample.Rotation,Motion.Origin + Sample.Palm);
			Laser.Rays[I].Sample(Aim,Aim,Sample.bTracked,Sample.Trigger,Dt,Sample.Squeeze);
		}
	}

	const FQuat Look = Tracking.Calibration.GetRotation() * FRotator(0., View.Yaw, 0.).Quaternion();
	if (Tutorial.Graduating())
	{
		StopHaptics(*PC);
		for (int32 I : {0, 1})
		{
			Hands[I].SetVisible(Input[I].bTracked);
			if (Input[I].bTracked) PoseHand(I, Input[I], Dt);
		}
		MoveRig(Input);
		if (Tutorial.Celebrate(Motion.Origin + Head, Look, Dt))
			StartTransition(*PC, EClimbTransition::ReturnToBase);
		return;
	}
	if (bClimbing) FollowStart(Head);
	if (bClimbing && !bSummitFade && HandleGuide(*PC, Input, Look, bBack, bSelect, bSummon, Axis, Dt)) return;
	if (!bClimbing)
	{
		// Mouse clicks also select on desktop. Keep the original grips intact for racking.
		FClimbInput MenuHands[] = {Input[0], Input[1]};
		const bool bTable = Camp.Scene == EPlayScene::Table;
		if (!bVR)
			for (auto& Hand : MenuHands)
				if (!bTable || !Gear.Mat.Over(Motion.Origin + Hand.Palm))
					Hand.Trigger = FMath::Max(Hand.Trigger, Hand.Squeeze);
		int32 AimHand = INDEX_NONE;
		if (bVR && Camp.Scene == EPlayScene::Gym)
			FMenuLaser::Project(MenuHands, Laser.Point(Camp.Gym.Panel.Get()), Motion.Origin);
		else if (bTable || Camp.CanOpenMenu())
		{
			const bool Free[] = {!Gear.Hands[0].IsCarrying(), !Gear.Hands[1].IsCarrying()};
			const auto& Target = bTable ? FVanMenu::DoorFace : FVanMenu::Mattress;
			AimHand = Laser.PointBox(FVanMenu::Site, Target, Free, Motion.Origin + Head,
				Tracking.Calibration.GetRotation().RotateVector(View.Vector())).Hand;
		}
		else Laser.Hide();
		PendingScene = Camp.Update(Motion.Origin + Head, Look, Motion, MenuHands, Gear,
			bSelect && !(bVR && (bReadVan || bLaser)), bBack, Dt, Across, AimHand);
		if (AimHand != INDEX_NONE && Camp.Hover != (bTable ? FVanMenu::ETarget::Door : FVanMenu::ETarget::Bed))
			Laser.Hide();
		if (Camp.Quit.bOpen)
		{
			// Pause all gameplay while the user decides. Report a failed flush
			// before offering a way out with unsaved changes.
			Laser.Reset();
			if (!SaveProgress())
				Camp.Quit.Open(TEXT("Quit Trad Dad VR?"), TEXT("Saving failed. Unsaved progress will be lost."), TEXT("Quit anyway"));
			HandleCabinPanel(*PC, View, Across, Axis, bSelect, bBack);
			return;
		}
		if (PendingScene)
		{
			StartTransition(*PC, EClimbTransition::ReturnToBase);
			return;
		}
		Motion.bRebaseGrips = false;
		for (int32 I : {0, 1})
			Motion.Hands[I].PalmWorld = FTransform(Input[I].Rotation, Motion.Origin + Input[I].Palm);
	}

	const bool bWasFalling = Motion.IsFalling();
	if (bClimbing && (bWasFalling || Motion.IsMantling() || bSummitFade))
	{
		Camp.ParkedVan.Highlight(FLinearColor::Transparent);
		Laser.Hide();
	}
	if (Motion.IsMantling())
	{
		// A squeeze carried over the lip must not take gear or grab the back wall.
		for (auto& Hand : Gear.Hands) Hand.bWaitForRelease = true;
	}
	else if (!bWasFalling && Camp.Scene != EPlayScene::Cabin && Camp.Scene != EPlayScene::Gym)
	{
		// Resolve a deliberate click before the same grip can pick up a
		// nearby rope or piece. A hand already in use stays in use.
		if (bClimbing && !bSummitFade && PointAtVan(Input, Tracking.Calibration.GetRotation().RotateVector(View.Vector())))
		{
			PendingScene = EPlayScene::Cabin;
			StartTransition(*PC, EClimbTransition::ReturnToBase);
			return;
		}
		if (bClimbing) Motion.FollowHead(Look, View.Pitch, Dt);
		Gear.Read(Motion, Head, Input, Shortcut);
		if (bClimbing)
		{
			const float Rappel = !bVR && PC->IsInputKeyDown(EKeys::NumPadThree) ? -1.f : RightStickY;
			Rope.Read(Motion, Gear, Head, Input, Rappel);
		}
	}
	if (Tutorial.Step != FClimbTutorial::EStep::Off) Tutorial.Filter(Input, Motion, Gear, Head);
	else if (bClimbing && Camp.Career.bActive && !Attempt.Line)
		for (auto& Sample : Input) Sample.bUsingGear = true;
	const bool WasHolding[2] = {Motion.Hands[0].IsHolding(), Motion.Hands[1].IsHolding()};
	const bool WasShaking[2] = {Motion.Hands[0].ShakeOut.IsActive(), Motion.Hands[1].ShakeOut.IsActive()};
	const float PreviousGripStrength[2] = {Motion.Hands[0].GripStrength, Motion.Hands[1].GripStrength};
	EClimbTransition Next = bClimbing ? Tracking.Climb(Motion, *Wall, Rope, Input, Look, Dt) : EClimbTransition::None;
	// Only the physics step returns this for a ground impact. A summit
	// clip, travel or a menu restart can request the same transition later.
	const bool bGroundFall = Next == EClimbTransition::ReturnToBase;
	if (Motion.IsFalling())
	{
		// Free both hands for tracking. Keep placed pieces on the wall
		// in case this drop ends on a ledge.
		if (!bWasFalling)
		{
			Gear.Reset(true, true);
			for (auto& Hand : Rope.Hands) Hand = {};
		}
		FallAudio.Update(this, Motion.FallSpeed, Next != EClimbTransition::None);
	}
	else if (bWasFalling)
	{
		FallAudio.Stop();
		for (auto& Hand : Gear.Hands) Hand.Pulse = .42f;
	}
	if (Camp.Scene != EPlayScene::Cabin && Camp.Scene != EPlayScene::Gym) Gear.Update(Motion, Head, Input, *Wall, Dt);
	const int32 PreviousBelay = Rope.Belay;
	if (bClimbing)
	{
		const bool bLanded = Rope.bRappelLanded;
		Rope.Update(Motion, Gear, *Wall, Head, Input, Dt);
		if (Tutorial.Step != FClimbTutorial::EStep::Off)
			Tutorial.Update(Motion, Gear, Rope, *Wall, Guide, Head, Look * FRotator(View.Pitch, 0., 0.).Quaternion(),
				Dt, bVR, bLanded);
		else if (bLanded) BeginAttempt(Attempt.Index, false);
		if (Rope.FinishIndex != INDEX_NONE && !Tutorial.Graduating()) Next = EClimbTransition::ReturnToBase;
	}
	if (bClimbing)
	{
		if (Camp.Career.bActive && Attempt.Line && !Attempt.bFinished)
		{
			auto& C = Camp.Career;
			bFell |= Motion.IsFalling() || Rope.bHanging;
			if (bFell && IsElCap(Attempt.Line->Level) && Attempt.Belay != INDEX_NONE)
			{
				const int32 Side = Attempt.Line->Level == EClimbLevel::Freerider ? 1 : 0;
				if (Attempt.Belay == C.Belays[Side] && !C.BelayFalls[Side])
				{
					C.BelayFalls[Side] = true;
					C.bDirty = true;
				}
			}
			if (!Motion.HasFooting() && !Motion.IsMantling())
			{
				const uint64 Bit = Attempt.Line->Bit();
				if (!(C.Tried & Bit))
				{
					C.Tried |= Bit;
					C.bDirty = true;
					C.Save();
				}
				Exposure += Dt;
				if (Exposure >= 1.f)
				{
					Exposure -= 1.f;
					C.bDirty = true;
					if (++C.XP % 30 == 0) C.Save();
				}
				for (const auto& Piece : Gear.Pieces)
				{
					if (Piece.Location != Protection::ELocation::Placed || Piece.Fit.Grade() < Protection::EGrade::Good) continue;
					const FVector P = Piece.Head.GetLocation();
					if (GoodPlacements.ContainsByPredicate([&](const FVector& Q){ return FVector::DistSquared(P,Q) < 2500.; })) continue;
					GoodPlacements.Add(P);
					C.XP += 12;
					C.bDirty = true;
				}
			}
		}
		TrackRoute(PreviousBelay, Head, Dt);
		if (bGroundFall) GroundFall();
	}
	ClimbSounds->Update(Motion, PreviousGripStrength, Gear, Head, Dt,
		Next != EClimbTransition::None, Camp.Scene == EPlayScene::Cabin || Camp.Scene == EPlayScene::Gym);
	if (Next != EClimbTransition::None) StartTransition(*PC, Next);
	MoveRig(Input);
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
				: Anchor.bWallPress || (bEdge && Anchor.Contact.Quality >= (Felt[I] ? .51f : .68f));
			if (bReady && !Felt[I] && !Anchor.IsHolding() && !WasHolding[I] &&
				PulseTime[I] <= 0.f && FeelCooldown[I] <= 0.f)
			{
				PulseTime[I] = .024f;
				PulseStrength[I] = .16f;
				FeelCooldown[I] = .35f;
			}
			Felt[I] = bReady;
			// A twist that takes weight immediately gets the stronger catch pulse below.
			const float TurnThreshold = Anchor.Contact.bTwistOnly ? 1.f : .95f;
			const bool bTurned = bFingers && Anchor.Contact.FingerTwist >= (FeltTwist[I] ? .65f : TurnThreshold);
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
			// The lowered cuff is out of sight. Confirm the shake once,
			// then give a longer tick when this hand is ready at full grip.
			if (Anchor.ShakeOut.IsActive() && PulseTime[I] <= 0.f &&
				(!WasShaking[I] || Anchor.GripStrength >= 1.f))
			{
				PulseTime[I] = Anchor.GripStrength >= 1.f ? .07f : .03f;
				PulseStrength[I] = .22f;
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
		if (bVR)
		{
			const bool bActive = Input[I].bTracked && Next == EClimbTransition::None && !Motion.IsMantling();
			const auto Warning = Warnings[I].Update(bActive && !Motion.IsFalling() && Anchor.IsHolding(),
				PreviousGripStrength[I], Anchor.GripStrength, Dt);
			if (Warning || !bActive) PulseTime[I] = 0.f;
			const float Amplitude = Warning.Get(PulseTime[I] > 0.f ? PulseStrength[I] : 0.f);
			if (Amplitude > 0.f || bVibrating[I])
				PC->SetHapticsByValue(0.f, Amplitude, I ? EControllerHand::Right : EControllerHand::Left);
			bVibrating[I] = Amplitude > 0.f;
			PulseTime[I] = FMath::Max(0.f, PulseTime[I] - Dt);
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
				!Anchor.IsHolding() ? TEXT("release") :
					Anchor.Contact.bFingerPocket ? TEXT("finger pocket") :
					Anchor.Contact.IsCrimp(Anchor.Grip) ? (Anchor.Contact.bFullCrimp ? TEXT("full crimp") : TEXT("open crimp")) :
					Anchor.Grip == EClimbGrip::Ledge ? (Anchor.Contact.Quality > .68f ? TEXT("jug") : TEXT("ledge")) :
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
		PoseHand(I, Input[I], Dt);
	}
}

void AClimbingPawn::PoseHand(int32 I, const FClimbInput& Sample, float Dt)
{
	const auto& Anchor = Motion.Hands[I];
	const bool bPoint = Camp.Scene == EPlayScene::Crag ? Guide.IsPointing(I) : Camp.IsPointing(I);
	const EClimbGrip Pose = bPoint ? EClimbGrip::Point : Anchor.IsHolding() ? Anchor.Grip : Anchor.Preview;
	const FTransform Frame = Motion.bOnTop ? FTransform(Sample.Rotation, Motion.Origin + Sample.Palm) : Anchor.PalmWorld;
	const EClimbGrip HeldPose = Rope.Hands[I].IsHolding() ? EClimbGrip::Rope :
		Gear.Hands[I].IsCarrying() || Rope.Device.Hand == I ? EClimbGrip::Gear : Pose;
	// Near the wall the pages draw through rock. Keep the fingertip in front of them.
	const bool bOverlay = HeldPose == EClimbGrip::Point && Guide.UsesOverlay();
	Hands[I].SetMaterial(bOverlay ? PointerMaterial.Get() : Skin.Get(),
		bOverlay ? Frame.InverseTransformPosition(Motion.Origin + Tracking.Head).GetSafeNormal() : FVector::ZeroVector);
	Hands[I].Update(Frame, Anchor.Contact, HeldPose,
		Dt, Anchor.GripStrength, Motion.StaminaFraction(), Wall->GetClimbLevel(),
		Motion.IsResting() || Motion.bOnLedge);
}
