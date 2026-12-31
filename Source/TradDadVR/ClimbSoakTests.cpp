#include "ClimbingPawn.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Components/AudioComponent.h"
#include "ElCap.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/PlatformMemory.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "ProceduralMeshComponent.h"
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
		int32 PawnCount = 0;
		int32 WallCount = 0;
		double BuildMs = 0.;
		TArray<TWeakObjectPtr<UProceduralMeshComponent>> BirchMeshes, StreamedMeshes;
		FVector BirchRim = FVector::ZeroVector;
		FVector HighProbe = FVector::ZeroVector;
	};
	const auto Results = MakeShared<FResults>();
	const int32 SavedBelay = Player->Camp.ElCapBelay();
	const int32 SavedFree = Player->FreeBelay;
	constexpr int32 High = ElCap::PitchCount - 2;
	const bool bAllCrags = FParse::Param(FCommandLine::Get(), TEXT("ClimbSoakAllCrags"));
	for (int32 Cycle = 1; Cycle <= Cycles; ++Cycle)
	{
		// Keep the original six visits comparable. In the extended pass
		// also switch between the regional rock and landscape materials.
		using L = EClimbLevel;
		TArray<L, TInlineAllocator<10>> Tour{L::BirchTutorial, L::BirchSlab, L::RavensEdge, L::Hallinden};
		if (bAllCrags) Tour.Append({L::Haller, L::Greggered, L::Josemity, L::IndianCreek});
		Tour.Add(Cycle % 2 ? L::ElCapitan : L::Freerider);
		Tour.Add(L::BirchSlab);
		const int32 Visits = Tour.Num();
		for (const auto Level : Tour)
		{
			ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, Player, Results, Level]()
			{
				if (!TestTrue(TEXT("Pawn and crag survive travel"), Player.IsValid() && IsValid(Player->Wall))) return;
				TArray<TWeakObjectPtr<UProceduralMeshComponent>, TInlineAllocator<40>> Before;
				for (auto* Mesh : TInlineComponentArray<UProceduralMeshComponent*>(Player->Wall.Get()))
					Before.Add(Mesh);
				const double Start = FPlatformTime::Seconds();
				Player->Camp.Destination = Level;
				// Replace the initial low tiles with the last belay's window
				// through normal travel, without clipping or saving progress.
				if (IsElCap(Level)) Player->Camp.ResumeBelay = High;
				Player->PendingScene = EPlayScene::Crag;
				Player->PlacePlayer(EClimbTransition::ReturnToBase);
				Results->BuildMs += 1000. * (FPlatformTime::Seconds() - Start);
				// Without VR focus the pawn may not get another rope update.
				if (Level == EClimbLevel::BirchSlab)
					TestFalse(TEXT("Travel clears the upper station before the first tick"), Player->Rope.Stations[High].IsPlaced());
				// Look before GC. A retired component can still own large
				// arrays even though its normal weak reference is invalid.
				for (const auto& Ref : Before)
				{
					const auto* Old = Ref.Get(/*bEvenIfPendingKill=*/true);
					if (Old && !Old->IsRegistered())
						TestEqual(TEXT("Retired rock released its sections before collection"), Old->GetNumSections(), 0);
				}
			}, 0.f));
			ADD_LATENT_AUTOMATION_COMMAND(FWaitForEngineFramesCommand(5));
			ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, Player, Results, Level]()
			{
				if (!TestTrue(TEXT("Arrived at the selected crag"), Player.IsValid() && IsValid(Player->Wall) &&
					Player->Camp.Scene == EPlayScene::Crag && Player->Wall->GetClimbLevel() == Level)) return;
				const auto& Rope = Player->Rope;
				const FVector Rim = Player->Wall->RimAt(0.);
				TestFalse(TEXT("Summit is finite"), Rim.ContainsNaN());
				const TInlineComponentArray<UProceduralMeshComponent*> Meshes(Player->Wall.Get());
				auto HitsHighRock = [&]()
				{
					const FVector A = Results->HighProbe;
					double Along = 0.;
					return Player->Wall->RopeIntrusion(A, A + FVector(0., 2., 0.), Along) > 0.;
				};
				if (IsElCap(Level))
				{
					TestTrue(TEXT("The high start belongs to the selected line"),
						Player->Attempt.Line && Player->Attempt.Line->Level == Level && Player->Attempt.Belay == High);
					TestTrue(TEXT("The last stance has only its outgoing draw"),
						Player->Motion.bOnLedge && Player->Motion.Origin.Equals(Player->Wall->StandingBase(High), .01) &&
						Rope.Belay == High && Rope.OnBelayDraw() && Rope.Clips.Num() == 1);
					Results->HighProbe = Rope.Stations[High].Bolts[0] + FVector(5., 0., 0.);
					TestTrue(TEXT("A rope probe behind the upper hanger hits the streamed wall"), HitsHighRock());
					for (auto* Mesh : Meshes)
					{
						const TWeakObjectPtr<UProceduralMeshComponent> Ref(Mesh);
						if (!Results->BirchMeshes.Contains(Ref)) Results->StreamedMeshes.Add(Ref);
					}
					TestFalse(TEXT("Captain Rock added streaming components"), Results->StreamedMeshes.IsEmpty());
				}
				else
				{
					TestTrue(TEXT("Fresh climb has no stale clips or belay"),
						Rope.Clips.IsEmpty() && Rope.Belay == INDEX_NONE && Rope.AnchorClip == INDEX_NONE);
				}
				if (Level == EClimbLevel::BirchSlab)
				{
					if (Results->StreamedMeshes.IsEmpty())
					{
						Results->BirchRim = Rim;
						Results->BirchMeshes.Reset();
						for (auto* Mesh : Meshes) Results->BirchMeshes.Add(Mesh);
					}
					else
					{
						TestEqual(TEXT("Birch Slab releases the extra wall meshes"), Meshes.Num(), Results->BirchMeshes.Num());
						TestTrue(TEXT("The original small summit returns"), Rim.Equals(Results->BirchRim, .01));
						TestFalse(TEXT("The upper rope contact is gone on Birch Slab"), HitsHighRock());
						TestFalse(TEXT("The high anchors are no longer cached"), Rope.Stations[High].IsPlaced());
					}
				}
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
		ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, Player, Results, Cycle, Visits, SavedBelay, SavedFree]()
		{
			if (!TestTrue(TEXT("Back at the van after collection"), Player.IsValid() && IsValid(Player->Wall) &&
				Player->Camp.Scene == EPlayScene::Cabin && !Player->Tutorial.AtMat())) return;
			TestTrue(TEXT("The temporary start did not replace either saved checkpoint"),
				Player->Camp.ResumeBelay == INDEX_NONE && Player->Camp.ElCapBelay() == SavedBelay &&
				Player->FreeBelay == SavedFree && !Player->Attempt.Line && !Player->Guide.IsOpen());
			for (const auto& Mesh : Results->StreamedMeshes)
				TestFalse(TEXT("No streamed wall component survives collection"), Mesh.IsValid());
			Results->StreamedMeshes.Reset();
			// A resting headset can gain focus halfway through the run. Only
			// discount the exact sound and station instances started on demand.
			// An orphan or a duplicate still counts against its owning actor.
			const auto& Owned = Player->GetComponents();
			const auto& Sounds = *Player->ClimbSounds;
			TSet<UActorComponent*> Lazy;
			for (auto Source : {Sounds.ForestLoop, Sounds.WindLoop, Sounds.BreathLoop, Sounds.Ambient, Sounds.Vocal})
				if (Source.IsValid() && Owned.Contains(Source.Get())) Lazy.Add(Source.Get());
			const int32 AudioCount = Lazy.Num();
			for (const auto& Station : Player->Rope.Stations)
				if (auto* Mesh = Station.Model.Mesh.Get(); Mesh && Owned.Contains(Mesh)) Lazy.Add(Mesh);
			const int32 PawnCount = Owned.Num() - Lazy.Num();
			const int32 WallCount = Player->Wall->GetComponents().Num();
			if (Cycle == 1)
			{
				Results->PawnCount = PawnCount;
				Results->WallCount = WallCount;
			}
			TestEqual(TEXT("No extra pawn components after travel"), PawnCount, Results->PawnCount);
			TestEqual(TEXT("No extra crag components after travel"), WallCount, Results->WallCount);
			const double Memory = FPlatformMemory::GetStats().UsedPhysical / (1024. * 1024.);
			AddInfo(FString::Printf(TEXT("Benchmark Scene cycle %d took %.1f ms for %d visits, %d components (%d pawn, %d crag, %d audio, %d stations), %.1f MiB resident"),
				Cycle, Results->BuildMs, Visits, Owned.Num() + WallCount, PawnCount, WallCount, AudioCount, Lazy.Num() - AudioCount, Memory));
			Results->BuildMs = 0.;
		}, 0.f));
	}
	return true;
}
#endif
