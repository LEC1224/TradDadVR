#include "ClimbingPawn.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/PlatformMemory.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Tests/AutomationCommon.h"

// Use the real pawn and allow the renderer to consume each scene before
// replacing it. Never enter the rack-editing scene or write the player's save.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClimbSceneSoak, "TradDadVR.Soak.SceneChanges",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FClimbSceneSoak::RunTest(const FString& Parameters)
{
	TWeakObjectPtr<AClimbingPawn> Player;
	for (const FWorldContext& Context : GEngine->GetWorldContexts())
	{
		if (Context.WorldType != EWorldType::Game || !Context.World()) continue;
		TActorIterator<AClimbingPawn> It(Context.World());
		if (It) Player = *It;
	}
	if (!TestTrue(TEXT("Begin at the van in a fresh game"),
		Player.IsValid() && Player->Camp.Scene == EPlayScene::Cabin && Player->Wall)) return false;

	int32 Cycles = 1;
	FParse::Value(FCommandLine::Get(), TEXT("ClimbSoakCycles="), Cycles);
	if (!TestTrue(TEXT("Choose 1 to 300 scene cycles"), Cycles >= 1 && Cycles <= 300)) return false;
	struct FResults
	{
		int32 ComponentCount = 0;
		double BuildMs = 0.;
	};
	const auto Results = MakeShared<FResults>();
	for (int32 Cycle = 1; Cycle <= Cycles; ++Cycle)
	{
		for (const auto Level : {EClimbLevel::BirchTutorial, EClimbLevel::BirchSlab,
			EClimbLevel::RavensEdge, EClimbLevel::Hallinden})
		{
			ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, Player, Results, Level]()
			{
				if (!TestTrue(TEXT("Pawn and crag survive travel"), Player.IsValid() && IsValid(Player->Wall))) return;
				const double Start = FPlatformTime::Seconds();
				Player->Camp.Destination = Level;
				Player->PendingScene = EPlayScene::Crag;
				Player->PlacePlayer(EClimbTransition::ReturnToBase);
				Results->BuildMs += 1000. * (FPlatformTime::Seconds() - Start);
			}, 0.f));
			ADD_LATENT_AUTOMATION_COMMAND(FWaitForEngineFramesCommand(5));
			ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, Player, Level]()
			{
				if (!TestTrue(TEXT("Arrived at the selected crag"), Player.IsValid() && IsValid(Player->Wall) &&
					Player->Camp.Scene == EPlayScene::Crag && Player->Wall->GetClimbLevel() == Level)) return;
				TestTrue(TEXT("Fresh climb has a finite summit and no stale clips"),
					!Player->Wall->RimAt(0.).ContainsNaN() && Player->Rope.Clips.IsEmpty());
				Player->PendingScene = EPlayScene::Cabin;
				Player->PlacePlayer(EClimbTransition::ReturnToBase);
			}, 0.f));
			ADD_LATENT_AUTOMATION_COMMAND(FWaitForEngineFramesCommand(3));
		}
		ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([]()
		{
			GEngine->ForceGarbageCollection(true);
		}, 0.f));
		ADD_LATENT_AUTOMATION_COMMAND(FWaitForEngineFramesCommand(4));
		ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, Player, Results, Cycle]()
		{
			if (!TestTrue(TEXT("Back at the van after collection"), Player.IsValid() && IsValid(Player->Wall) &&
				Player->Camp.Scene == EPlayScene::Cabin && !Player->Tutorial.AtMat())) return;
			const int32 Components = Player->GetComponents().Num() + Player->Wall->GetComponents().Num();
			if (Cycle == 1) Results->ComponentCount = Components;
			TestEqual(TEXT("Scene changes do not accumulate components"), Components, Results->ComponentCount);
			const double Memory = FPlatformMemory::GetStats().UsedPhysical / (1024. * 1024.);
			AddInfo(FString::Printf(TEXT("Benchmark Scene cycle %d: %.1f ms placing four crags, %d components, %.1f MiB resident"),
				Cycle, Results->BuildMs, Components, Memory));
			Results->BuildMs = 0.;
		}, 0.f));
	}
	return true;
}
#endif
