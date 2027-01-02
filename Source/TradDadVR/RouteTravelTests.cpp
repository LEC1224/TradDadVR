#include "ClimbingPawn.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "BirchBlockTests.h"
#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/WidgetComponent.h"
#include "ElCapRoute.h"
#include "Haller.h"
#include "Josemity.h"
#include "Engine/Engine.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/PlayerController.h"
#include "InputAction.h"
#include "InputKeyEventArgs.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialParameterCollection.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialParameterCollectionInstance.h"
#include "ProceduralMeshComponent.h"
#if WITH_EDITOR
#include "ShaderCompiler.h"
#endif
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Tests/AutomationCommon.h"
#include "UnrealClient.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRouteTravelTest, "TradDadVR.Climbing.Routes.Travel",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRouteTravelTest::RunTest(const FString& Parameters)
{
	using L = EClimbLevel;
	AClimbingPawn* Player = nullptr;
	for (const auto& Context : GEngine->GetWorldContexts())
	{
		if (Context.WorldType != EWorldType::Game || !Context.World()) continue;
		TActorIterator<AClimbingPawn> It(Context.World());
		if (It) { Player = *It; break; }
	}
	if (!TestTrue(TEXT("Begin at the van"), Player && Player->Camp.Scene == EPlayScene::Cabin && !Player->bVR)) return false;
	auto* Input = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(Player->GetWorld()->GetFirstLocalPlayerFromController());
	if (!TestNotNull(TEXT("Enhanced input"), Input)) return false;
	const auto Saved = Player->Logbook;
	const int32 Nose = Player->Camp.ElCapBelay(), Free = Player->FreeBelay;
	Player->Logbook.Slot = TEXT("TravelTest_") + FGuid::NewGuid().ToString();
	Player->Logbook.Load();
	Player->Camp.SetElCapBelay(3);
	Player->FreeBelay = 14;

	auto Enter = [Player](L Level)
	{
		ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Player, Level]()
		{
			Player->PendingScene = EPlayScene::Crag;
			Player->Camp.Destination = Level;
			Player->Camp.ResumeBelay = INDEX_NONE;
			Player->PlacePlayer(EClimbTransition::ReturnToBase);
		}, 0.f));
		ADD_LATENT_AUTOMATION_COMMAND(FWaitForEngineFramesCommand(3));
	};
	auto Press = [Input](UInputAction* Action, FInputActionValue Value = true)
	{
		ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Input, Action, Value]()
		{
			Input->InjectInputForAction(Action, Value, {}, {});
		}, 0.f));
		ADD_LATENT_AUTOMATION_COMMAND(FWaitForEngineFramesCommand(3));
	};
	auto Open = [&]()
	{
		Press(Player->SelectMenu);
		ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, Player]()
		{
			TestTrue(TEXT("Select at the base opens the guide"), Player->Guide.IsOpen() && !Player->Menu.bOpen);
		}, .58f));
	};
	auto Confirm = [&](L Expected, int32 Choice, int32 Station = INDEX_NONE)
	{
		Press(Player->SelectMenu);
		ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, Player, Expected, Choice, Station]()
		{
			TestTrue(TEXT("The chosen route owns the wall, guide and respawn"),
				!Player->Guide.IsOpen() && Player->Wall->GetClimbLevel() == Expected &&
				Player->Attempt.Index == Choice && Player->Attempt.Belay == Station &&
				Player->Rope.Belay == Station && Player->Motion.bOnLedge == (Station != INDEX_NONE));
		}, .45f));
	};
	const bool bShots = FParse::Param(FCommandLine::Get(), TEXT("RouteShots"));
	auto Shot = [this, bShots](FString Name)
	{
		if (!bShots) return;
		AddInfo(FString::Printf(TEXT("Requested route capture %s.png"), *Name));
		ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Name]()
		{
			FScreenshotRequest::RequestScreenshot(Name, false, false);
		}, .33f));
		ADD_LATENT_AUTOMATION_COMMAND(FWaitForEngineFramesCommand(4));
	};
	// Review the actual streamed surface and its fitted hardware from
	// a fixed camera. Remove the test camera before resuming the pawn.
	auto Detail = [&](const TCHAR* Name, L Level, int32 Choice, double Z, FVector EyeOffset, FVector AimOffset)
	{
		if (!bShots) return;
		const auto& Route = ClimbRoutes::For(Level)[Choice];
		const auto Center = Route.Point(Z);
		const auto Eye = Center + EyeOffset;
		const auto Aim = Center + AimOffset;
		const auto Camera = MakeShared<FTransform>();
		ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Player, Camera, Eye, Aim]()
		{
			*Camera = Player->Eyes->GetRelativeTransform();
			Player->SetActorTickEnabled(false);
			Player->Wall->UpdateDetail(Eye.Z);
			Player->Rope.FixedGear.Update(*Player->Wall, Eye.Z, 0.f);
			Player->Eyes->SetWorldLocationAndRotation(Eye, (Aim - Eye).Rotation());
		}, 0.f));
		Shot(Name);
		ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Player, Camera]()
		{
			Player->Eyes->SetRelativeTransform(*Camera);
			Player->SetActorTickEnabled(true);
		}, 0.f));
		// The pause panel faces the last rendered camera. Let the player
		// camera manager see the restored eyes before the next button.
		ADD_LATENT_AUTOMATION_COMMAND(FWaitForEngineFramesCommand(3));
	};
	auto ReviewHaller = [&]()
	{
		Detail(TEXT("Haller"), L::Haller, 3, 0., {-14100., -4790., 3250.}, {0., -480., 1580.});
		Detail(TEXT("HallerValley"), L::Haller, 3, 0., {-610., 3750., 3650.}, {-9800., 13300., 45.});
		Detail(TEXT("OdinRoof"), L::Haller, 3, 1500., {-325., -295., -169.}, {0., 4., 7.});
		Detail(TEXT("OdinProw"), L::Haller, 3, 1910., {-1086., 437., -427.}, {0., 45., 23.});
		Detail(TEXT("OdinExit"), L::Haller, 3, Haller::RoofLip, {-114., 106., 112.}, {0., 0., 21.});
		Detail(TEXT("OnlinePods"), L::Haller, 4, 1690., {-563., -217., -245.}, {0., 0., 85.});
		Detail(TEXT("OnlineOffwidth"), L::Haller, 4, 938., {-127., 53., -74.}, {0., 0., 52.});
		Detail(TEXT("CanopySlab"), L::Haller, 6, 781., {-640., 151., -211.}, {0., -37., 47.});
		Detail(TEXT("Alvedon"), L::Haller, 5, 2650., {-180., -85., -112.}, {0., 35., 270.});
		Detail(TEXT("Dinaret"), L::Haller, 0, 0., {-395., 175., 147.}, {0., 0., 405.});
		Detail(TEXT("DinaretCrack"), L::Haller, 0, 0., {-74., -10., 162.}, {0., -24., 136.});
		Detail(TEXT("DinaretExposure"), L::Haller, 0, 225., {-46., 0., 0.}, {-17., 43., -145.});
		Detail(TEXT("DinaretArete"), L::Haller, 0, 0., {-2410., 480., 765.}, {0., 97., 848.});
		Detail(TEXT("DinaretTop"), L::Haller, 0, 2000., {148., -75., 162.}, {0., 8., -32.});
		Detail(TEXT("HallerPanorama"), L::Haller, 3, 0., {-9200., -1080., 5960.}, {80., -707., 2590.});
		Detail(TEXT("WestSlabs"), L::Haller, 1, 1500., {-3760., 410., 1100.}, {0., 755., 536.});
		Detail(TEXT("OdinCorner"), L::Haller, 3, 3170., {-225., 19., -127.}, {0., -20., 60.});
		Detail(TEXT("OdinJaw"), L::Haller, 3, 3210., {-51., -22., 46.}, {2., 2., -4.});
		Detail(TEXT("AlvedonCorner"), L::Haller, 5, 550., {-315., -41., -76.}, {0., -21., 109.});
		Detail(TEXT("AlvedonJaw"), L::Haller, 5, 565., {-48., 24., 39.}, {0., 0., -4.});
		Detail(TEXT("OnlineFromBelow"), L::Haller, 4, 230., {-260., -59., -108.}, {0., -4., 351.});
		Detail(TEXT("OnlineShift"), L::Haller, 4, 230., {-260., -51., -108.}, {0., 4., 351.});
		Detail(TEXT("OnlineProfile"), L::Haller, 4, 1000., {-2040., 95., 711.}, {0., -33., -56.});
		Detail(TEXT("OnlineEdge"), L::Haller, 4, Haller::OnlineEdge, {-555., 237., 315.}, {0., -119., 72.});
		Detail(TEXT("OnlineFold"), L::Haller, 4, Haller::OnlineFold, {-711., -137., -158.}, {0., 104., 71.});
		Detail(TEXT("OnlineBend"), L::Haller, 4, 1490., {-286., -94., -103.}, {0., -4., 42.});
		Detail(TEXT("RightLite"), L::Haller, 1, 1280., {-473., 181., -258.}, {19., -69., 80.});
		Detail(TEXT("Trampolin"), L::Haller, 2, 2200., {-724., -180., -316.}, {0., 74., 84.});
		Detail(TEXT("EastWall"), L::Haller, 5, 1460., {-3650., 1380., 110.}, {0., 306., 406.});
	};
	auto Restore = [&]()
	{
		ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, Player, Saved, Nose, Free]()
		{
			TestTrue(TEXT("Independent belays survive starting over"), Player->Camp.ElCapBelay() == 3 && Player->FreeBelay == 14);
			UGameplayStatics::DeleteGameInSlot(Player->Logbook.Slot, 0);
			Player->Logbook = Saved;
			Player->Camp.SetElCapBelay(Nose);
			Player->FreeBelay = Free;
			Player->PendingScene = EPlayScene::Cabin;
			Player->Camp.Destination = L::Hallinden;
			Player->PlacePlayer(EClimbTransition::ReturnToBase);
			Player->Wall->SetClimbLevel(L::Hallinden);
		}, 0.f));
	};
	// For short iterations on the projected stone, visit just this
	// destination. Normal travel still verifies the full guide sequence.
	if (bShots && FParse::Param(FCommandLine::Get(), TEXT("HallerShots")))
	{
		Enter(L::Haller);
		ReviewHaller();
		Restore();
		return true;
	}
	if (bShots)
	{
		// Compare ground reserves at one start, with the camera fixed to
		// the tarp. Move the tie-in to pay out real, unclipped lead.
		Enter(L::Hallinden);
		const auto Camera = MakeShared<FTransform>();
		const float FOV = Player->Eyes->FieldOfView;
		ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Player, Camera]()
		{
			Player->PendingRoute = 2;
			Player->PlacePlayer(EClimbTransition::ReturnToBase);
			*Camera = Player->Eyes->GetRelativeTransform();
			Player->SetActorTickEnabled(false);
			Player->Eyes->SetFieldOfView(72.f);
		}, 0.f));
#if WITH_EDITOR
		ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([]()
		{
			if (GShaderCompilingManager) GShaderCompilingManager->FinishAllCompilation();
		}, 0.f));
#endif
		auto Reserve = [&](const TCHAR* Name, int32 Metres, double Rise, FVector Offset = FVector(-81.,-21.,99.),
			FVector Aim = FVector(0.,0.,3.))
		{
			ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Player, Metres, Rise, Offset, Aim]()
			{
				auto& Rope = Player->Rope;
				Rope.Mat.Metres = Metres;
				auto Motion = Player->Motion;
				Motion.Origin.Z += Rise;
				FClimbInput Hands[2] = {};
				Rope.Update(Motion, Player->Gear, *Player->Wall, {0.,0.,163.}, Hands, .011f);
				const FTransform Frame = Rope.Mat.Cloth.Mesh->GetComponentTransform();
				const FVector Eye = Frame.TransformPosition(Offset);
				const FVector Goal = Frame.TransformPosition(Aim);
				Player->Eyes->SetWorldLocationAndRotation(Eye, (Goal - Eye).Rotation());
			}, 0.f));
			Shot(Name);
		};
		Reserve(TEXT("Rope20"), 20, 0.);
		Reserve(TEXT("Rope80"), 80, 0.);
		Reserve(TEXT("RopeStopper"), 80, 0., {-35.,-7.,18.}, {-29.,-4.,2.});
		Reserve(TEXT("RopeTail"), 80, 0., {-49.,-21.,39.}, {-26.,-14.,2.});
		Reserve(TEXT("RopeHalf"), 80, 3900.);
		Reserve(TEXT("RopeLast"), 80, 7200.);
		Reserve(TEXT("RopeEmpty"), 80, 8000.);
		ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Player, Camera, FOV]()
		{
			Player->Eyes->SetFieldOfView(FOV);
			Player->Eyes->SetRelativeTransform(*Camera);
			Player->SetActorTickEnabled(true);
		}, 0.f));
	}
	// Try the first move in Career without opening either guide. Leave
	// the floor underfoot so the test never spends a real first attempt.
	Enter(L::Hallinden);
	const auto SavedCareer = Player->Camp.Career;
	ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, Player]()
	{
		auto& Career = Player->Camp.Career;
		Career = FCareer();
		Career.bActive = true;
		auto& Motion = Player->Motion;
		const auto& Routes = ClimbRoutes::For(L::Hallinden);
		const auto* First = Player->Wall->RouteStarts().FindByPredicate([](const auto& Start){ return Start.Index == 0; });
		if (!TestNotNull(TEXT("Career start"), First)) return;
		Motion.Origin = First->Feet;
		Motion.GroundZ = First->Feet.Z;
		Player->FollowStart(Player->Tracking.Head);
		TestTrue(TEXT("A walk-up respects the same rack requirements as the guide"),
			!Career.Lock(Routes[0]).IsEmpty() && !Player->Attempt.Line);
		Career.Owned[Protection::NutCount] = 2;
		Motion.Origin = FVanMenu::Approach;
		Motion.GroundZ = Motion.Origin.Z;
		Motion.Walk(*Player->Wall, Player->Tracking.Head, FClimbMotion::Base - Motion.Origin);
	}, 0.f));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForEngineFramesCommand(3));
	ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Player]()
	{
		Player->GetWorld()->GetFirstPlayerController()->InputKey(
			FInputKeyEventArgs::CreateSimulated(EKeys::LeftMouseButton, IE_Pressed, 1.f));
	}, 0.f));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForEngineFramesCommand(3));
	ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, Player, SavedCareer]()
	{
		TestTrue(TEXT("An eligible walk-up catches and scores the first hold with the guide closed"),
			!Player->Guide.IsOpen() && Player->Motion.Hands[0].IsHolding() && Player->Attempt.Index == 2 &&
			Player->Attempt.SectionsClimbed() == 1 && Player->bFirstTry && !Player->Camp.Career.Tried);
		Player->GetWorld()->GetFirstPlayerController()->InputKey(
			FInputKeyEventArgs::CreateSimulated(EKeys::LeftMouseButton, IE_Released, 0.f));
		Player->Camp.Career = SavedCareer;
	}, 0.f));
	Enter(L::Hallinden);
	Press(Player->ToggleMenu);
	Press(Player->SelectMenu);
	ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, Player]()
	{
		TestTrue(TEXT("Resume at the approach cannot also pick up the guide"),
			!Player->Menu.bOpen && !Player->Guide.IsOpen());
	}, 0.f));
	Shot(TEXT("Approach"));
	if (bShots)
	{
		// Isolate the book and its support with one camera before and during
		// the same displacement a climber sees from the first ledge.
#if WITH_EDITOR
		ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([]()
		{
			// A cold shader cache can leave the widget on the checkerboard
			// fallback for the first few frames of the comparison.
			if (GShaderCompilingManager) GShaderCompilingManager->FinishAllCompilation();
		}, 0.f));
#endif
		const auto Camera = MakeShared<FTransform>();
		ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Player, Camera]()
		{
			*Camera = Player->Eyes->GetRelativeTransform();
			Player->SetActorTickEnabled(false);
			const FTransform& Mat = Player->Gear.Mat.Frame;
			const FVector Eye = Mat.TransformPosition({-260., -140., 100.});
			const FVector Aim = Mat.TransformPosition({0., -46., -43.});
			Player->Eyes->SetWorldLocationAndRotation(Eye, (Aim - Eye).Rotation());
		}, 0.f));
		Shot(TEXT("TopoRest"));
		ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Player]()
		{
			auto* Effects = Player->GetWorld()->GetParameterCollectionInstance(Player->LedgeEffects);
			Effects->SetScalarParameterValue(TEXT("LedgeHeight"), 1000.f);
			Effects->SetScalarParameterValue(TEXT("EdgeWarning"), 1.f);
		}, 0.f));
		Shot(TEXT("TopoVertigo"));
		ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Player, Camera]()
		{
			Player->Eyes->SetRelativeTransform(*Camera);
			Player->MoveRig();
			Player->SetActorTickEnabled(true);
		}, 0.f));
		ADD_LATENT_AUTOMATION_COMMAND(FWaitForEngineFramesCommand(3));
	}
	if (bShots)
	{
		const auto Camera = Player->Eyes->GetRelativeTransform();
		auto View = [Player](const FVector& Eye, const FVector& Target)
		{
			ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Player, Eye, Target]()
			{
				Player->SetActorTickEnabled(false);
				Player->Wall->UpdateDetail(Eye.Z);
				Player->Eyes->SetWorldLocationAndRotation(Eye, (Target - Eye).Rotation());
			}, 0.f));
		};
		View({-8700., -1900., 1540.}, {0., 180., 2970.});
		Shot(TEXT("Lindhallen"));
		View({-4930., 0., 180.}, {0., 0., 2450.});
		Shot(TEXT("LindhallenField"));
		View({-345., 0., 154.}, FRouteBook::OnStand().GetLocation());
		Shot(TEXT("GuideStand"));
		ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Player, Camera]()
		{
			Player->Eyes->SetRelativeTransform(Camera);
			Player->SetActorTickEnabled(true);
		}, 0.f));
	}
	Open();
	Press(Player->NavigateMenu, 1.f);
	Shot(TEXT("GuideLindhallen"));
	if (bShots)
	{
		for (int32 I = 0; I < 2; ++I) Press(Player->NavigateMenu, 1.f);
		Shot(TEXT("GuideITredjeHand"));
	}
	Press(Player->ToggleMenu);
	ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, Player]()
	{
		TestTrue(TEXT("Back replaces the guide without pausing or starting a route"),
			!Player->Guide.IsOpen() && !Player->Menu.bOpen && !Player->Attempt.Line &&
			Player->Motion.Origin.Equals(FVanMenu::Approach));
	}, .45f));
	// Ground locomotion must reach the pawn even while the world guide is open.
	Open();
	ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Player]()
	{
		Player->GetWorld()->GetFirstPlayerController()->InputKey(
			FInputKeyEventArgs::CreateSimulated(EKeys::NumPadEight, IE_Pressed, 1.f));
	}, 0.f));
	ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Player]()
	{
		Player->GetWorld()->GetFirstPlayerController()->InputKey(
			FInputKeyEventArgs::CreateSimulated(EKeys::NumPadEight, IE_Released, 0.f));
	}, .9f));
	ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, Player]()
	{
		TestTrue(TEXT("Walking past the guide returns it without choosing a route"),
			Player->Motion.Origin.X > FVanMenu::Approach.X + 145. && !Player->Guide.IsOpen() && !Player->Attempt.Line);
	}, .8f));
	// Walk to the centre without choosing a route. Use the same input and
	// solver as the desktop player without selecting a page of the guide.
	ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Player]()
	{
		Player->Motion.Walk(*Player->Wall, Player->Tracking.Head, FClimbMotion::Base - Player->Motion.Origin);
	}, 0.f));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForEngineFramesCommand(3));
	ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, Player]()
	{
		Player->GetWorld()->GetFirstPlayerController()->InputKey(
			FInputKeyEventArgs::CreateSimulated(EKeys::LeftMouseButton, IE_Pressed, 1.f));
	}, 0.f));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForEngineFramesCommand(3));
	ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, Player]()
	{
		TestTrue(TEXT("A walk-up stays independent of the guide"),
			Player->Motion.Hands[0].IsHolding() && !Player->Attempt.Line);
		TestTrue(TEXT("Walking to the chalk brings the gear and guide together"),
			!Player->Gear.Mat.Frame.Equals(Protection::FGearMat::Approach) &&
			Player->Guide.Stand.Mesh->GetComponentTransform().Equals(Player->Gear.Mat.Frame));
	}, 0.f));
	Shot(TEXT("RouteChalk"));
	ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Player]()
	{
		Player->GetWorld()->GetFirstPlayerController()->InputKey(
			FInputKeyEventArgs::CreateSimulated(EKeys::LeftMouseButton, IE_Released, 0.f));
	}, 0.f));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForEngineFramesCommand(3));
	if (bShots)
	{
		// Exercise the real desktop grip path and capture the threaded loop
		// through the player's camera, including both ends of the rope.
		const FVector Original = Player->DesktopPalm[1];
		auto Reach = [Player](bool bRear, bool bGrip)
		{
			ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Player, bRear, bGrip]()
			{
				auto* PC = Player->GetWorld()->GetFirstPlayerController();
				if (bRear) PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::V, IE_Pressed, 1.f));
				if (!bRear) Player->DesktopPalm[1] = Player->Tracking.Head + FRappelDevice::Loop;
				PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::B, bRear ? IE_Pressed : IE_Released, bRear ? 1.f : 0.f));
				PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::RightMouseButton,
					bGrip ? IE_Pressed : IE_Released, bGrip ? 1.f : 0.f));
			}, 0.f));
			ADD_LATENT_AUTOMATION_COMMAND(FWaitForEngineFramesCommand(3));
		};
		Reach(true, true);
		Reach(false, true);
		Reach(false, false);
		ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, Player]()
		{
			TestTrue(TEXT("Mount from the rear loop using desktop grips"), Player->Rope.Device.bMounted);
			Player->DesktopPalm[1] = FVector(22., 42., 115.);
		}, 0.f));
		Shot(TEXT("RappelLoop"));
		ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Player, Original]()
		{
			Player->GetWorld()->GetFirstPlayerController()->InputKey(
				FInputKeyEventArgs::CreateSimulated(EKeys::V, IE_Released, 0.f));
			Player->DesktopPalm[1] = Original;
		}, 0.f));
		ADD_LATENT_AUTOMATION_COMMAND(FWaitForEngineFramesCommand(3));
	}
	Open();
	Press(Player->NavigateMenu, 1.f);
	Confirm(L::Hallinden, 1);
	Shot(TEXT("PrizeMaster"));
	Detail(TEXT("RouteMat"), L::Hallinden, 1, 145., {-53., 0., 18.}, {-175., 78., -56.});
	Detail(TEXT("PrizeMasterBelay"), L::Hallinden, 1, 1910., {-156., -86., 172.}, {-37., 0., 74.});
	Detail(TEXT("PrizeMasterCorner"), L::Hallinden, 1, 3470., {-155., 50., -84.}, {0., -32., 90.});
	Detail(TEXT("FromPrizeMaster"), L::Hallinden, 1, 3470., {-54., 0., 0.}, {-119., 408., -94.});
	Detail(TEXT("TvaanBlocks"), L::Hallinden, 3, 2140., {-166., 4., -38.}, {0., 34., 64.});
	Detail(TEXT("TvaanCrux"), L::Hallinden, 3, 3180., {-118., 45., -65.}, {0., 21., 40.});
	Detail(TEXT("ITredjeHand"), L::Hallinden, 4, 2010., {-302., -77., -118.}, {0., -21., 108.});
	Detail(TEXT("ITredjeHandBelay"), L::Hallinden, 4, 2010., {-134., 67., 165.}, {-19., -17., 77.});
	Detail(TEXT("FromITredjeHand"), L::Hallinden, 4, 3220., {-54., 0., 0.}, {-130., -391., -106.});
	Detail(TEXT("ITredjeHandStart"), L::Hallinden, 4, 253., {-92., 66., -35.}, {0., 4., 7.});
	Detail(TEXT("ITredjeHandLip"), L::Hallinden, 4, 260., {-42., 67., 23.}, {0., 4., -12.});
	Detail(TEXT("CornerRamp"), L::Hallinden, 4, 3000., {-703., 243., -290.}, {0., 0., 135.});
	Detail(TEXT("TvaanBlocksHigh"), L::Hallinden, 3, 2720., {-442., 69., -264.}, {0., 55., 34.});
	Detail(TEXT("LindhallenOffRoute"), L::Hallinden, 4, 3370., {-224., -461., -18.}, {0., -474., 46.});
	Detail(TEXT("LindhallenReach"), L::Hallinden, 4, 3370., {-64., -461., 74.}, {0., -461., 74.});
	Detail(TEXT("LindhallenSloper"), L::Hallinden, 4, 3370., {-66., -591., 33.}, {0., -591., 33.});
	Detail(TEXT("LindhallenShelf"), L::Hallinden, 4, 0., {-235., 12., 163.}, {-496., -778., -29.});
	Press(Player->ToggleMenu);
	Shot(TEXT("RoutePause"));
	Confirm(L::Hallinden, 1);
	Open();
	Shot(TEXT("GuideAtWall"));
	ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Player]()
	{
		const FVector Goal = Player->Guide.Book.Pose.TransformPosition({-2., -5., 0.});
		Player->DesktopPalm[1] = Player->Tracking.Calibration.InverseTransformPosition(Goal - Player->Motion.Origin)
			- FRotator(59., 0., 0.).RotateVector(FClimbingHand::PointingTip(false));
	}, 0.f));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForEngineFramesCommand(3));
	ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, Player]()
	{
		TestTrue(TEXT("The right fingertip can preview a different line against the wall"),
			Player->Guide.UsesOverlay() && Player->Guide.IsPointing(1) &&
			Player->Guide.Spread.Selection == 2 && Player->Guide.Spread.bHighlight);
	}, 0.f));
	Shot(TEXT("GuidePointAtWall"));
	Press(Player->ToggleMenu);
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.44f));

	// Every base should be walkable, on the correct side of the wall and
	// aligned with the actual grip-height start rather than a slot's datum.
	for (const auto Level : {L::Hallinden, L::BirchSlab, L::RavensEdge, L::Haller, L::Greggered, L::Josemity, L::IndianCreek})
	{
		Enter(Level);
		ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, Player, Level]()
		{
			const auto Routes = ClimbRoutes::For(Level);
			TestTrue(TEXT("A new approach resets the lower rope"), Player->Rope.GroundFeed == FClimbRope::BaseFeed);
			for (int32 I = 0; I < Routes.Num(); ++I)
			{
				Player->PendingRoute = I;
				Player->PlacePlayer(EClimbTransition::ReturnToBase);
				const auto& Line = Routes[I];
				const auto& Feet = Player->Motion.Origin;
				double Ground;
				const FVector Start = Line.Point(145.);
				TestTrue(FString::Printf(TEXT("Safe start on %s at %s"), Line.Name, *Feet.ToString()),
					Player->Attempt.Line == &Line && Player->Motion.CanWalk() &&
					FMath::Abs(Feet.Y - Start.Y) < .1 && Start.X - Feet.X >= 45. && Start.X - Feet.X <= 90. &&
					Player->Wall->WalkHeight(Feet, false, Ground) && FMath::Abs(Ground - Feet.Z) < .1 &&
					!Player->Gear.Mat.Blocks(Feet));
				TestTrue(FString::Printf(TEXT("Feed rope beside %s"), Line.Name),
					FVector::Dist2D(Player->Rope.GroundFeed, Feet) < 80. &&
					!Player->Gear.Mat.Blocks(Player->Rope.GroundFeed));
				if (Line.HasMiddleBelay())
				{
					for (double H = 150.; H < Line.FirstPitch(); H += 100.) Player->Attempt.Catch(Line.Point(H));
					const int32 Station = Line.MiddleStation();
					TestTrue(TEXT("Rig the second pitch"), Player->Rope.StartPitch(*Player->Wall, Station));
					Player->TrackRoute(INDEX_NONE, FVector(0., 0., 163.), .01f);
					Player->PlacePlayer(EClimbTransition::ReturnToBase);
					TestTrue(FString::Printf(TEXT("Respawn at the active %s changeover"), Line.Name),
						Player->Attempt.Line == &Line && Line.SectionHeight(Player->Attempt.SectionsClimbed()) == Line.FirstPitch() &&
						Player->Rope.OnBelayDraw() && Player->Motion.bOnLedge &&
						Player->Motion.Origin.Equals(Player->Wall->StandingBase(Station), .01));
				}
			}
		}, 0.f));
	}
	if (bShots)
	{
		Enter(L::BirchTutorial);
		Detail(TEXT("BirchLessonApproach"), L::BirchTutorial, 1, 700., {-1480., -260., -510.}, {0., 0., -220.});
		Detail(TEXT("BirchLessonSummit"), L::BirchTutorial, 1, 700., {30., -180., 158.}, {600., 0., 68.});
		Detail(TEXT("TreeSling"), L::BirchTutorial, 1, 700., {141., -23., 154.}, {215., 0., 143.});
		Detail(TEXT("BirchAnchors"), L::BirchTutorial, 1, 700., {-475., -45., 212.}, {220., 0., 67.});
		Detail(TEXT("SummitBolts"), L::BirchTutorial, 3, 595., {46., -33., 150.}, {220., 0., 125.});
		Detail(TEXT("SummitCrown"), L::BirchTutorial, 3, 595., {-25., 135., 405.}, {415., -10., 150.});
	}
	Enter(L::BirchSlab);
#if WITH_EDITOR
	if (bShots)
	{
		// The forest granite can still be using the fallback material on a cold cache.
		ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([]()
		{
			if (GShaderCompilingManager) GShaderCompilingManager->FinishAllCompilation();
		}, 0.f));
	}
#endif
	// Match the small head turn at First Step. The moss should stay above the chalk.
	Detail(TEXT("FirstStep"), L::BirchSlab, 0, 149., {-141., 23., 20.}, {0., -33., -1.});
	Detail(TEXT("FirstStepTurn"), L::BirchSlab, 0, 149., {-141., 23., 20.}, {0., -26., 3.});
	Detail(TEXT("BirchFace"), L::BirchSlab, 2, 330., {-936., -123., 207.}, {0., -69., 2.});
	Detail(TEXT("BirchWest"), L::BirchSlab, 1, 292., {-346., -201., -135.}, {0., -89., 10.});
	Detail(TEXT("BirchSilver"), L::BirchSlab, 2, 258., {-194., -85., -56.}, {0., 0., 25.});
	Detail(TEXT("BirchEast"), L::BirchSlab, 3, 335., {-346., 42., -74.}, {0., 135., 0.});
	Detail(TEXT("FirstStepPods"), L::BirchSlab, 0, 320., {-265., -98., -68.}, {0., -30., 31.});
	Detail(TEXT("BellMouthBrow"), L::BirchSlab, 4, 366., {-268., 141., -81.}, {0., -35., 28.});
	Detail(TEXT("BirchPair"), L::BirchSlab, 1, 184., {-140., -114., 11.}, {-30., -129., 3.});
	Detail(TEXT("BirchPocket"), L::BirchSlab, 2, 212., {-53., 109., 4.}, {29., 139., 0.});
	Detail(TEXT("BirchPlates"), L::BirchSlab, 3, 438., {-128., 108., 23.}, {0., 49., 0.});
	Detail(TEXT("BirchBlock"), L::BirchSlab, 2, 330., {-92., 32., -16.}, {0., 33., 0.});
	if (bShots)
	{
		// Track the controller through a squeeze, including automatic
		// wrist assistance and the final hand pose under load.
		auto Grasp = [&](const TCHAR* Name, FVector Palm, EClimbGrip Expected, bool bPocket, bool bCrimp)
		{
			const auto Camera = MakeShared<FTransform>();
			ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, Player, Camera, Palm, Expected, bPocket, bCrimp]()
			{
				*Camera = Player->Eyes->GetRelativeTransform();
				Player->SetActorTickEnabled(false);
				const FTransform Pose(FRotator(Expected == EClimbGrip::Sloper ? 0. : 59., 0., 0.), Palm);
				FClimbMotion M;
				const auto& Hand = M.Hands[1];
				if (!TestTrue(TEXT("Tracked purchase on a projecting stone"),
					FBirchBlockSample::TakeFace(*Player->Wall, Player->Tracking.Head, Pose, M) &&
					Hand.Grip == Expected && Hand.Contact.IsCrimp(Hand.Grip) == bCrimp &&
					Hand.Contact.bFingerPocket == bPocket)) return;
				Player->Hands[1].Update(Hand.PalmWorld, Hand.Contact, Hand.Grip, .25f, 1.f, 1.f, L::BirchSlab);
				const FVector Eye = M.Origin + Player->Tracking.Head + FVector(14., -13., 11.);
				Player->Eyes->SetWorldLocationAndRotation(Eye, (Hand.Contact.Point - Eye).Rotation());
			}, 0.f));
			Shot(Name);
			ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Player, Camera]()
			{
				Player->Eyes->SetRelativeTransform(*Camera);
				Player->SetActorTickEnabled(true);
			}, 0.f));
			ADD_LATENT_AUTOMATION_COMMAND(FWaitForEngineFramesCommand(3));
		};
		Grasp(TEXT("BirchPocketHand"), {17., 146.5, 206.}, EClimbGrip::Ledge, true, false);
		// Moving two centimetres down and out on the same irregular
		// plate reduces the purchase from a jug to a fingertip edge.
		Grasp(TEXT("BirchJug"), FBirchBlockSample::SilverPlate(false), EClimbGrip::Ledge, false, false);
		Grasp(TEXT("BirchCrimp"), FBirchBlockSample::SilverPlate(true), EClimbGrip::Ledge, false, true);
		Grasp(TEXT("BirchSloper"), {8.998, 568.132, 236.840}, EClimbGrip::Sloper, false, false);
		// Compare actual use of two disconnected meshes at the very
		// same point. Keep the eye fixed while swapping hand for cam.
		const auto Camera = MakeShared<FTransform>();
		ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, Player, Camera]()
		{
			*Camera = Player->Eyes->GetRelativeTransform();
			Player->SetActorTickEnabled(false);
			double U = 0.;
			const auto* Slot = FBirchBlockSample::BetweenPlates(*Player->Wall, 184., U);
			if (!TestNotNull(TEXT("Separate plates enclose a gap"), Slot)) return;
			const FBirchBlockSample Sample{*Slot, U};
			FClimbMotion M;
			if (!TestTrue(TEXT("Jam in the measured opening"), Sample.Jam(*Player->Wall, Player->Tracking.Head, M))) return;
			const auto& Hand = M.Hands[1];
			Player->Hands[1].Update(Hand.PalmWorld, Hand.Contact, Hand.Grip, .25f, 1.f, 1.f, L::BirchSlab);
			const FVector Eye = Sample.Lip() + FVector(-40., -7., 17.);
			Player->Eyes->SetWorldLocationAndRotation(Eye, (Sample.Lip() - Eye).Rotation());
		}, 0.f));
		Shot(TEXT("PairJam"));
		ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, Player]()
		{
			double U = 0.;
			const auto* Slot = FBirchBlockSample::BetweenPlates(*Player->Wall, 184., U);
			if (!TestNotNull(TEXT("Same opening for gear"), Slot)) return;
			const FBirchBlockSample Sample{*Slot, U};
			Protection::FPiece Cam;
			if (!TestTrue(TEXT("Cam sits where the jam was"), Sample.PlaceRed(*Player->Wall, Cam) &&
				&Player->Wall->CrackAt(Cam.Head.GetLocation()) == Slot)) return;
			Cam.FlashTime = 0.f;
			Player->Hands[1].SetVisible(false);
			Player->Gear.Models[0].Draw(Protection::Catalogue()[15], Cam, false, true);
		}, 0.f));
		Shot(TEXT("PairCam"));
		ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Player, Camera]()
		{
			Player->Hands[1].SetVisible(true);
			Player->Gear.Models[0].Mesh->SetVisibility(false);
			Player->Eyes->SetRelativeTransform(*Camera);
			Player->SetActorTickEnabled(true);
		}, 0.f));
		ADD_LATENT_AUTOMATION_COMMAND(FWaitForEngineFramesCommand(3));
	}
	if (bShots)
	{
		const auto Camera = MakeShared<FTransform>();
		ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, Player, Camera]()
		{
			*Camera = Player->Eyes->GetRelativeTransform();
			Player->SetActorTickEnabled(false);
			// A measured opening under the plate, away from the guide line.
			const FVector Approach(8., 44., 333.);
			const auto* Slot = Player->Wall->CrossCrack(Approach);
			if (!TestNotNull(TEXT("Oblique break beside Silver Birch"), Slot)) return;
			const FBirchBlockSample Sample{*Slot, Approach.Y - Slot->Y};
			FClimbMotion M;
			if (!TestTrue(TEXT("Jam in the visible break"), Sample.Jam(*Player->Wall, Player->Tracking.Head, M))) return;
			const FVector Eye = M.Origin + Player->Tracking.Head;
			const auto& Hand = M.Hands[1];
			Player->Hands[1].Update(Hand.PalmWorld, Hand.Contact, Hand.Grip, .25f, 1.f, 1.f, L::BirchSlab);
			Player->Eyes->SetWorldLocationAndRotation(Eye, (Sample.Lip() - Eye).Rotation());
		}, 0.f));
		Shot(TEXT("BirchJam"));
		ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, Player]()
		{
			// Use a spare rack model for the capture. The next normal
			// tick restores it without changing the player's loadout.
			const FVector Approach(8., 82., 322.);
			const auto* Slot = Player->Wall->CrossCrack(Approach);
			if (!TestNotNull(TEXT("Second seat under the same block"), Slot)) return;
			const FBirchBlockSample Sample{*Slot, Approach.Y - Slot->Y};
			Protection::FPiece Cam;
			if (!TestTrue(TEXT("Good reachable red cam"), Sample.PlaceRed(*Player->Wall, Cam) &&
				Cam.Fit.Grade() >= Protection::EGrade::Good && FClimbRope::Accessible(Cam.Draw(), *Player->Wall))) return;
			Cam.FlashTime = 0.f;
			Player->Gear.Models[0].Draw(Protection::Catalogue()[15], Cam, false, true);
			const FVector Eye = Sample.Lip() + FVector(-59., -42., 5.);
			const FVector Aim = Sample.Lip() + FVector(-2., -16., -5.);
			Player->Eyes->SetWorldLocationAndRotation(Eye, (Aim - Eye).Rotation());
		}, 0.f));
		Shot(TEXT("BirchCam"));
		ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Player, Camera]()
		{
			Player->Gear.Models[0].Mesh->SetVisibility(false);
			Player->Eyes->SetRelativeTransform(*Camera);
			Player->SetActorTickEnabled(true);
		}, 0.f));
		ADD_LATENT_AUTOMATION_COMMAND(FWaitForEngineFramesCommand(3));
	}
	Open();
	Shot(TEXT("GuideBirch"));
	Confirm(L::BirchSlab, 2);
	Detail(TEXT("BirchRackingStones"), L::BirchSlab, 2, 145., {-640., 355., 115.}, {-78., 160., -46.});
	Detail(TEXT("SilverBirchMat"), L::BirchSlab, 2, 145., {-57., 206., 22.}, {-176., 120., -59.});
	Detail(TEXT("BirchOffRoute"), L::BirchSlab, 0, 250., {-263., -367., -71.}, {-75., -325., 39.});
	ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, Player]()
	{
		// Supply sampled holds to the pawn. The physical solver is exercised
		// separately by Routes.Holds. Keep all test ticks in a private slot.
		auto& M = Player->Motion;
		const auto& Line = ClimbRoutes::For(L::BirchSlab)[2];
		M.Hands[0].Grip = EClimbGrip::HandJam;
		for (double Z = 150.; Z < Line.Height(); Z += 50.)
		{
			M.Hands[0].Contact.Point = Line.Point(Z);
			Player->TrackRoute(INDEX_NONE, Player->Tracking.Head, .016f);
		}
		TestEqual(TEXT("Grabbing the rim does not finish the route"), Player->Logbook.Ticks(L::BirchSlab), 0u);
		M.Hands[0] = {};
		M.Landing = Player->Wall->RimAt(Line.Point(Line.Height()).Y) + FVector(110., 0., 0.);
		M.Place(true);
		M.Landing = M.Origin;
		Player->TrackRoute(INDEX_NONE, Player->Tracking.Head, .016f);
		Player->Logbook.Load();
		TestEqual(TEXT("The completed mantle is recorded on the right page"), Player->Logbook.Ticks(L::BirchSlab), 4u);
	}, 0.f));
	Shot(TEXT("CompletedRoute"));
	ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, Player]()
	{
		auto& M = Player->Motion;
		const FVector Gate = Player->Wall->FinishClips()[2];
		M.Walk(*Player->Wall, Player->Tracking.Head, FVector(Gate.X - M.Origin.X - 46., Gate.Y - M.Origin.Y, 0.));
		TestTrue(TEXT("Can walk up to the summit locker"), FMath::Abs(M.Origin.X + 46. - Gate.X) < 3.);
		Player->DesktopPalm[0] = FClimbRope::Tie(Player->Tracking.Head) -
			FRotator(59., 0., 0.).RotateVector(FClimbingHand::RopeCentre);
		Player->GetWorld()->GetFirstPlayerController()->InputKey(
			FInputKeyEventArgs::CreateSimulated(EKeys::LeftMouseButton, IE_Pressed, 1.f));
	}, 0.f));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForEngineFramesCommand(3));
	ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, Player]()
	{
		TestTrue(TEXT("Grab a bight on top"), Player->Rope.Hands[0].IsHolding());
		Player->DesktopPalm[0] = Player->Wall->FinishClips()[2] - Player->Motion.Origin -
			FRotator(59., 0., 0.).RotateVector(FClimbingHand::RopeCentre);
	}, 0.f));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForEngineFramesCommand(2));
	ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, Player]()
	{
		TestTrue(TEXT("Clip starts a fade before moving the player"), Player->Motion.bOnTop &&
			Player->Transition == EClimbTransition::ReturnToBase && Player->Rope.FinishIndex == 2 &&
			Player->bSummitFade && Player->PeripheralMask->IsVisible());
		Player->GetWorld()->GetFirstPlayerController()->InputKey(
			FInputKeyEventArgs::CreateSimulated(EKeys::LeftMouseButton, IE_Released, 0.f));
		Player->SetActorTickEnabled(false);
	}, 0.f));
	// Advance the real pawn in controlled steps so even a slow screenshot
	// cannot skip the last frame on top or the first frame back at the base.
	auto CheckFade = [&](const TCHAR* Name, int32 Frames, float Dt, bool bTop, bool bBlack)
	{
		ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([=, this]()
		{
			for (int32 I = 0; I < Frames; ++I) Player->Tick(Dt);
			const float Opacity = Player->FearMaterial ?
				Player->FearMaterial->K2_GetScalarParameterValue(TEXT("SummitFade")) : 0.f;
			TestTrue(Name, Player->Motion.bOnTop == bTop && Player->PeripheralMask->IsVisible() &&
				(bBlack ? Opacity == 1.f : (Opacity > .05f && Opacity < .95f)));
		}, 0.f));
		Shot(Name);
	};
	CheckFade(TEXT("SummitDarkening"), 3, .05f, true, false);
	// Approach full black without relying on the initial input frame time.
	ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Player]()
	{
		for (int32 I = 0; I < 40 && Player->FadeTime < .46f; ++I) Player->Tick(.01f);
	}, 0.f));
	CheckFade(TEXT("SummitBlack"), 1, .5f, true, true);
	CheckFade(TEXT("BaseBlack"), 1, .5f, false, true);
	CheckFade(TEXT("BaseAppearing"), 7, .05f, false, false);
	ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, Player]()
	{
		for (int32 I = 0; I < 30 && Player->bSummitFade; ++I) Player->Tick(1.f / 72.f);
		Player->SetActorTickEnabled(true);
		TestTrue(TEXT("Clear view after the summit return"), !Player->bSummitFade &&
			!Player->PeripheralMask->IsVisible());
		TestTrue(TEXT("The fade returns to the same start with a clean rope and saved tick"),
			Player->Attempt.Index == 2 && Player->Motion.CanWalk() && !Player->Motion.bOnTop &&
			Player->Motion.Origin.Z < 10. && Player->Rope.FinishIndex == INDEX_NONE &&
			Player->Rope.Clips.IsEmpty() && Player->Logbook.Ticks(L::BirchSlab) == 4u);
	}, 0.f));
	Open();
	Shot(TEXT("GuideTicks"));
	Press(Player->ToggleMenu);
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.44f));
	Enter(L::RavensEdge);
	Detail(TEXT("RavenFace"), L::RavensEdge, 2, 836., {-1320., -86., -428.}, {0., 0., 35.});
	Detail(TEXT("SplitFeather"), L::RavensEdge, 0, 1010., {-362., -88., -177.}, {0., 72., 40.});
	Detail(TEXT("PinionWedges"), L::RavensEdge, 3, 640., {-328., 141., -122.}, {0., 33., 40.});
	Detail(TEXT("NeedlepointFace"), L::RavensEdge, 4, 955., {-414., 154., -184.}, {0., 0., 57.});
	Detail(TEXT("Pinion"), L::RavensEdge, 3, 613., {-329., -146., -73.}, {0., -25., 33.});
	Detail(TEXT("BlackWing"), L::RavensEdge, 2, 711., {-171., 115., -121.}, {0., 0., 41.});
	Detail(TEXT("RavenSummit"), L::RavensEdge, 2, 2000., {-308., 230., 242.}, {202., -123., 34.});
	Detail(TEXT("RavenOffRoute"), L::RavensEdge, 4, 589., {-309., 191., -51.}, {-45., 290., 70.});
	Open();
	Shot(TEXT("GuideRaven"));
	Press(Player->ToggleMenu);
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.44f));
	Enter(L::Josemity);
	Open();
	Shot(TEXT("GuideJosemity"));
	Confirm(L::Josemity, 0);
	Detail(TEXT("VirtualReality"), L::Josemity, 0, 0., {-1090.,112.,95.}, {-284.,-24.,554.});
	Detail(TEXT("VirtualBelay"), L::Josemity, 0, 0., {-780.,72.,36.}, {-341.,-37.,689.});
	Detail(TEXT("VirtualRoof"), L::Josemity, 0, 0., {-533.,-19.,646.}, {-249.,16.,830.});
	Detail(TEXT("VirtualDaylight"), L::Josemity, 0, 0., {-312.,13.,691.}, {-307.,13.,862.});
	Detail(TEXT("VirtualSide"), L::Josemity, 0, 0., {-864.,324.,539.}, {-353.,-5.,731.});
	Detail(TEXT("VirtualCrux"), L::Josemity, 0, 0., {-749.,-125.,780.}, {-558.,25.,836.});
	Detail(TEXT("VirtualTooth"), L::Josemity, 0, 0., {-663.,-27.,826.}, {-603.,-10.,837.});
	Detail(TEXT("VirtualStance"), L::Josemity, 0, 0., {-408.,26.,241.}, {-130.,0.,689.});
	Detail(TEXT("VirtualTop"), L::Josemity, 0, 0., {-368.,104.,1057.}, {-92.,33.,925.});
	Detail(TEXT("VirtualLip"), L::Josemity, 0, 0., {-189.,-27.,687.}, {-630.,0.,799.});
	Detail(TEXT("Merced"), L::Josemity, 0, 0., {-694.,100.,984.}, {-16062.,-2953.,-12889.});
	Detail(TEXT("VirtualCorner"), L::Josemity, 0, 0., {-306.,92.,269.}, {-33.,0.,387.});
	if (bShots)
	{
		// Looking out to the river while reaching along the slot must
		// still let the supporting hand take weight against the ceiling.
		const auto Camera = MakeShared<FTransform>();
		ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, Player, Camera]()
		{
			*Camera = Player->Eyes->GetRelativeTransform();
			Player->SetActorTickEnabled(false);
			const auto& Slot = Josemity::RoofSlot();
			const auto Frame = Slot.Frame();
			const FVector Eye(-408., -10., 780.);
			const FVector Forward = FVector(-1., .18, .52).GetSafeNormal();
			FClimbMotion M;
			M.Origin = Eye - Player->Tracking.Head;
			FClimbInput Input[2] = {};
			Input[0] = {FVector(-451.,8.,795.) - M.Origin, 0.f, true, FRotator(59.,180.,-75.).Quaternion()};
			Input[1] = {Frame.TransformPosition(Slot.Point(434.) + FVector(5.,0.,0.)) - M.Origin, 1.f, true,
				Frame.GetRotation() * FRotator(0.,0.,90.).Quaternion()};
			M.Step(*Player->Wall, Input, Player->Tracking.Head, 1.f/72.f);
			TestTrue(TEXT("Jam while looking up and out at the lip"), M.Hands[1].Grip == EClimbGrip::HandJam);
			for (int32 I = 0; I < 2; ++I)
			{
				const auto& Anchor = M.Hands[I];
				Player->Hands[I].Update(Anchor.PalmWorld, Anchor.Contact, Anchor.Grip, .25f, 1.f, 1.f, L::Josemity);
			}
			Player->Eyes->SetWorldLocationAndRotation(Eye, Forward.Rotation());
		}, 0.f));
		Shot(TEXT("VirtualJam"));
		ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Player, Camera]()
		{
			Player->Eyes->SetRelativeTransform(*Camera);
			Player->SetActorTickEnabled(true);
		}, 0.f));
		ADD_LATENT_AUTOMATION_COMMAND(FWaitForEngineFramesCommand(3));
	}
	Enter(L::Greggered);
	Detail(TEXT("HyllanSummit"), L::Greggered, 2, 1700., {-362., -304., 236.}, {202., 23., 34.});
	Open();
	Shot(TEXT("GuideGroggyred"));
	Confirm(L::Greggered, 2);
	Detail(TEXT("Groggyred"), L::Greggered, 2, 0., {-2050., -370., 550.}, {35., 0., 720.});
	Detail(TEXT("Hyllan"), L::Greggered, 2, 0., {-1110., 1260., 242.}, {105., 155., 694.});
	Detail(TEXT("GroggyredView"), L::Greggered, 2, 1500., {-240., 200., 90.}, {-6500., -1000., -1500.});
	Detail(TEXT("Farmor"), L::Greggered, 2, 135., {-178., -42., 28.}, {0., 6., 89.});
	Detail(TEXT("GroggyredNuts"), L::Greggered, 0, 347., {-65., 27., -20.}, {0., 0., 2.});
	Detail(TEXT("GothenburgKnobs"), L::Greggered, 1, 502., {-119., -82., 51.}, {0., -49., 10.});
	Detail(TEXT("ThreeBreaks"), L::Greggered, 4, 773., {-639., -357., -93.}, {0., 0., 15.});
	Detail(TEXT("HyllanWest"), L::Greggered, 0, 602., {-571., -183., -206.}, {0., 143., 53.});
	Detail(TEXT("DuckRib"), L::Greggered, 1, 684., {-429., 98., -166.}, {0., -6., 57.});
	Detail(TEXT("FarmorSlab"), L::Greggered, 2, 781., {-601., -240., -170.}, {0., 21., 48.});
	Detail(TEXT("HansCorner"), L::Greggered, 3, 697., {-501., 182., -214.}, {0., -24., 41.});
	Enter(L::Haller);
	Detail(TEXT("OdinSummit"), L::Haller, 3, 5500., {-189., 195., 182.}, {211., 0., 83.});
	Open();
	Shot(TEXT("GuideHaller"));
	// The seven-line guide opens on Odin Line. Preview the ledge start,
	// then wrap around to the bottom row to exercise the other changeover.
	for (int32 I = 0; I < 3; ++I) Press(Player->NavigateMenu, 1.f);
	Shot(TEXT("GuideDinaret"));
	Confirm(L::Haller, 0);
	Detail(TEXT("DinaretShelf"), L::Haller, 0, 0., {-388., 349., 270.}, {0., -98., 41.});
	Open();
	Press(Player->NavigateMenu, 1.f);
	Shot(TEXT("GuideCanopy"));
	Confirm(L::Haller, 6);
	ReviewHaller();
	Enter(L::ElCapitan);
	Open();
	Shot(TEXT("GuideSnout"));
	// Rows are The Snout, continue The Snout, Slow Rider, continue Slow Rider.
	Press(Player->NavigateMenu, -1.f);
	Press(Player->NavigateMenu, -1.f);
	Shot(TEXT("GuideSlowRider"));
	Confirm(L::Freerider, 1);
	Shot(TEXT("SlowRiderBase"));
	Detail(TEXT("FreeblastStart"), L::Freerider, 1, 505., {-170., 38., -66.}, {0., 0., 199.});
	Detail(TEXT("FreeblastRoof"), L::Freerider, 1, 4660., {-286., -210., -123.}, {0., -53., 32.});
	Detail(TEXT("FreeblastSlab"), L::Freerider, 1, 6855., {-142., 112., -118.}, {0., 0., 130.});
	Detail(TEXT("FreeblastOffRoute"), L::Freerider, 1, 7140., {-227., 436., -71.}, {0., 419., 90.});
	Detail(TEXT("FreeblastBolt"), L::Freerider, 1, 9990., {-65., 12., -41.}, {0., -13., -10.});
	Detail(TEXT("HollowFlake"), L::Freerider, 1, 34250., {-132., -182., -60.}, {-30., 77., 12.});
	Detail(TEXT("TheEar"), L::Freerider, 1, 39030., {-84., -113., 0.}, {-31., 65., 34.});
	Detail(TEXT("Monster"), L::Freerider, 1, 42580., {-130., -77., -90.}, {0., 0., 70.});
	Detail(TEXT("EnduroCorner"), L::Freerider, 1, 59950., {-123., -8., -32.}, {0., 0., 89.});
	Detail(TEXT("FinalChimney"), L::Freerider, 1, 83340., {-202., 36., -74.}, {0., -14., 28.});
	Open();
	Press(Player->NavigateMenu, -1.f);
	Shot(TEXT("SlowRiderContinue"));
	Confirm(L::Freerider, 1, 14);
	Shot(TEXT("SlowRiderAnchor"));
	if (bShots)
	{
		const auto Camera = MakeShared<FTransform>();
		ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Player, Camera]()
		{
			// Freeze desktop look while checking the view along the ledge.
			*Camera = Player->Eyes->GetRelativeTransform();
			Player->SetActorTickEnabled(false);
			Player->Eyes->SetRelativeRotation(FRotator(-27., 105., 0.));
		}, 0.f));
		Shot(TEXT("SlowRiderLedge"));
		ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Player, Camera]()
		{
			Player->Eyes->SetRelativeTransform(*Camera);
			Player->SetActorTickEnabled(true);
		}, 0.f));
		ADD_LATENT_AUTOMATION_COMMAND(FWaitForEngineFramesCommand(3));
	}
	Press(Player->ToggleMenu);
	Shot(TEXT("SlowRiderPause"));
	Confirm(L::Freerider, 1, 14);
	Enter(L::ElCapitan);
	Open();
	Press(Player->NavigateMenu, -1.f);
	Confirm(L::ElCapitan, 0, 3);
	if (bShots)
	{
		const auto& Roof = ElCap::Traverses(L::ElCapitan)[0];
		const double Exit = Roof.ToY - Roof.FromY;
		Detail(TEXT("TexasFlake"), L::ElCapitan, 0, 37670., {-136., 110., -61.}, {-31., -46., 63.});
		Detail(TEXT("BehindTexas"), L::ElCapitan, 0, 37670., {-27., -86., 0.}, {-28., 26., 45.});
		Detail(TEXT("GreatRoof"), L::ElCapitan, 0, Roof.Z, {-535., Exit + 80., -195.}, {0., Exit * .5, 15.});
		Detail(TEXT("UnderGreatRoof"), L::ElCapitan, 0, Roof.Z, {-128., -10., -67.}, {0., Exit * .55, 10.});
		Detail(TEXT("PancakeFlake"), L::ElCapitan, 0, 73400., {-87., 53., -26.}, {-13., -74., 8.});
		Detail(TEXT("ChangingCorners"), L::ElCapitan, 0, 77980., {-172., 7., -49.}, {0., 0., 115.});
	}
	Enter(L::IndianCreek);
	// Photograph the centre chalk before the player racks up on Sundial.
	Detail(TEXT("CreekSundial"), L::IndianCreek, 3, 0., {-130., -22., 160.}, {0., -9., 132.});
	Open();
	Shot(TEXT("GuideIndianCreek"));
	Confirm(L::IndianCreek, 3);
	Detail(TEXT("IndianCreek"), L::IndianCreek, 3, 0., {-6180., 440., 2150.}, {0., 0., 2530.});
	Detail(TEXT("CreekButtress"), L::IndianCreek, 3, 1400., {-3070., -3170., -990.}, {0., 461., 26.});
	Detail(TEXT("WestFin"), L::IndianCreek, 0, 2800., {-2250., -1140., -1350.}, {0., 340., 135.});
	Detail(TEXT("EastProw"), L::IndianCreek, 6, 3020., {-2630., 1470., -970.}, {0., -282., 215.});
	Detail(TEXT("RedFreightRoof"), L::IndianCreek, 4, 1920., {-338., -160., -194.}, {0., 0., 56.});
	Detail(TEXT("HighWire"), L::IndianCreek, 1, 934., {-326., -139., -196.}, {0., 0., 172.});
	Detail(TEXT("CreekLightning"), L::IndianCreek, 0, 0., {-170., 38., 155.}, {0., 0., 106.});
	Detail(TEXT("CreekWire"), L::IndianCreek, 1, 0., {-125., -29., 139.}, {0., 0., 113.});
	Detail(TEXT("CreekChange"), L::IndianCreek, 2, 0., {-196., 67., 165.}, {0., 0., 119.});
	Detail(TEXT("CreekFreight"), L::IndianCreek, 4, 0., {-159., -62., 165.}, {0., 0., 143.});
	Detail(TEXT("CreekCradle"), L::IndianCreek, 5, 0., {-144., 48., 164.}, {0., 0., 138.});
	Detail(TEXT("CreekStar"), L::IndianCreek, 6, 0., {-186., -9., 159.}, {0., 0., 139.});
	Detail(TEXT("LightningBelay"), L::IndianCreek, 0, 2200., {-168., -74., 126.}, {28., 0., 65.});
	Detail(TEXT("StarBelay"), L::IndianCreek, 6, 2400., {-196., 94., 116.}, {28., 0., 65.});
	Detail(TEXT("SundialBulge"), L::IndianCreek, 3, 1500., {-225., -115., -162.}, {0., 0., 151.});
	Detail(TEXT("CradleStack"), L::IndianCreek, 5, 2350., {-80., 16., -32.}, {0., 0., 59.});
	Detail(TEXT("StarBolt"), L::IndianCreek, 6, 884., {-122., 39., -58.}, {0., -14., 15.});
	Detail(TEXT("CreekValley"), L::IndianCreek, 0, 3500., {-102., 0., 0.}, {-10600., 1430., -1150.});
	Restore();
	return true;
}
#endif
