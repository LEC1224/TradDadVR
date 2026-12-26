#include "ClimbingPawn.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Camera/CameraComponent.h"
#include "Engine/Engine.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "EnhancedInputSubsystems.h"
#include "InputAction.h"
#include "Kismet/GameplayStatics.h"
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
		Shot(TEXT("Hallinden"));
		View({-4930., 0., 180.}, {0., 0., 2450.});
		Shot(TEXT("HallindenField"));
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
	Shot(TEXT("GuideHallinden"));
	Press(Player->ToggleMenu);
	ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, Player]()
	{
		TestTrue(TEXT("Back replaces the guide without pausing or starting a route"),
			!Player->Guide.IsOpen() && !Player->Menu.bOpen && !Player->Attempt.Line &&
			Player->Motion.Origin.Equals(FVanMenu::Approach));
	}, .45f));
	Open();
	Press(Player->NavigateMenu, 1.f);
	Confirm(L::Hallinden, 1);
	Shot(TEXT("Prismaster"));
	Press(Player->ToggleMenu);
	Shot(TEXT("RoutePause"));
	Press(Player->NavigateMenu, -1.f);
	Confirm(L::Hallinden, 1);
	Open();
	Shot(TEXT("GuideAtWall"));
	Press(Player->ToggleMenu);
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.44f));

	// Every base should be walkable, on the correct side of the wall and
	// aligned with the actual grip-height start rather than a slot's datum.
	for (const auto Level : {L::Hallinden, L::BirchSlab, L::RavensEdge})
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
			}
		}, 0.f));
	}
	Enter(L::BirchSlab);
	Open();
	Shot(TEXT("GuideBirch"));
	Confirm(L::BirchSlab, 2);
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
	ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Player]()
	{
		Player->PlacePlayer(EClimbTransition::ReturnToBase);
	}, 0.f));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForEngineFramesCommand(3));
	Open();
	Shot(TEXT("GuideTicks"));
	Press(Player->ToggleMenu);
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.44f));
	Enter(L::RavensEdge);
	Open();
	Shot(TEXT("GuideRaven"));
	Press(Player->ToggleMenu);
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.44f));
	Enter(L::ElCapitan);
	Open();
	Shot(TEXT("GuideNose"));
	// Rows are The Nose, continue The Nose, Free Rider, continue Free Rider.
	Press(Player->NavigateMenu, -1.f);
	Press(Player->NavigateMenu, -1.f);
	Shot(TEXT("GuideFreeRider"));
	Confirm(L::Freerider, 1);
	Shot(TEXT("FreeRiderBase"));
	Open();
	Press(Player->NavigateMenu, -1.f);
	Shot(TEXT("FreeRiderContinue"));
	Confirm(L::Freerider, 1, 14);
	Shot(TEXT("FreeRiderAnchor"));
	if (bShots)
	{
		const auto Camera = Player->Eyes->GetRelativeTransform();
		ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Player]()
		{
			// Freeze desktop look while checking the view along the ledge.
			Player->SetActorTickEnabled(false);
			Player->Eyes->SetRelativeRotation(FRotator(-27., 105., 0.));
		}, 0.f));
		Shot(TEXT("FreeRiderLedge"));
		ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Player, Camera]()
		{
			Player->Eyes->SetRelativeTransform(Camera);
			Player->SetActorTickEnabled(true);
		}, 0.f));
	}
	Press(Player->ToggleMenu);
	Shot(TEXT("FreeRiderPause"));
	Press(Player->NavigateMenu, -1.f);
	Confirm(L::Freerider, 1, 14);
	Enter(L::ElCapitan);
	Open();
	Press(Player->NavigateMenu, -1.f);
	Confirm(L::ElCapitan, 0, 3);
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
	return true;
}
#endif
