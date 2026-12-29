#include "ClimbingPawn.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Camera/CameraComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Misc/AutomationTest.h"
#include "RHIStats.h"

// Keep render measurements separate from the CPU tests that use NullRHI.
// As in stat unit, these counters include every pass on the primary GPU.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClimbViewTest, "TradDadVR.Rendering.Hallinden",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::EngineFilter)

bool FClimbViewTest::RunTest(const FString& Parameters)
{
	TWeakObjectPtr<AClimbingPawn> Player;
	for (const FWorldContext& Context : GEngine->GetWorldContexts())
	{
		if (Context.WorldType != EWorldType::Game || !Context.World()) continue;
		TActorIterator<AClimbingPawn> It(Context.World());
		if (It) Player = *It;
	}
	if (!TestTrue(TEXT("Start at the van in a fresh desktop game"), Player.IsValid() && !Player->bVR &&
		Player->Camp.Scene == EPlayScene::Cabin && Player->Wall &&
		Player->Wall->GetClimbLevel() == EClimbLevel::Hallinden)) return false;

	const auto Previous = Player->Camp.Destination;
	const auto Camera = Player->Eyes->GetRelativeTransform();
	const bool bTick = Player->IsActorTickEnabled();
	Player->SetActorTickEnabled(false);
	Player->Camp.Destination = EClimbLevel::Hallinden;
	Player->PendingScene = EPlayScene::Crag;
	Player->PlacePlayer(EClimbTransition::ReturnToBase);

	struct FView { const TCHAR* Name; float Height, Pitch; };
	for (const FView View : {FView{TEXT("Base"), 163.f, 0.f}, FView{TEXT("Up"), 163.f, 70.f},
		FView{TEXT("Halfway"), 3000.f, 0.f}, FView{TEXT("Down"), 4800.f, -70.f}})
	{
		const FVector Eye = Player->Wall->CrackPoint(View.Height) - FVector(100., 0., 0.);
		const FRotator Look(View.Pitch, 0., 0.);
		ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, Player, View, Eye, Look, Frame = 0,
			Draws = TArray<int32>(), Primitives = TArray<int32>()]() mutable
		{
			if (!TestTrue(TEXT("Camera and crag survive the run"), Player.IsValid() && IsValid(Player->Wall))) return true;
			if (Frame == 0)
			{
				Player->Wall->UpdateDetail(Eye.Z);
				Player->Eyes->SetWorldLocationAndRotation(Eye, Look);
			}
			// Let detail, visibility and the GPU counters settle before sampling.
			if (++Frame <= 45) return false;
			Draws.Add(GNumDrawCallsRHI[0]);
			Primitives.Add(GNumPrimitivesDrawnRHI[0]);
			constexpr int32 Samples = 31, Middle = Samples / 2;
			if (Draws.Num() < Samples) return false;
			const auto* Controller = Cast<APlayerController>(Player->GetController());
			if (!TestNotNull(TEXT("Local player controller"), Controller)) return true;
			FVector Location;
			FRotator Rotation;
			Controller->GetPlayerViewPoint(Location, Rotation);
			TestTrue(TEXT("Active camera reached the benchmark view"), Location.Equals(Eye, .1) && Rotation.Equals(Look, .1));
			Draws.Sort();
			Primitives.Sort();
			TestTrue(TEXT("Renderer submitted geometry"), Draws[Middle] > 0 && Primitives[Middle] > 0);
			AddInfo(FString::Printf(TEXT("Benchmark Lindhallen %s: median %d draws, %d primitives per frame"),
				View.Name, Draws[Middle], Primitives[Middle]));
			return true;
		}));
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([Player, Previous, Camera, bTick]()
	{
		if (!Player.IsValid() || !IsValid(Player->Wall)) return true;
		Player->Eyes->SetRelativeTransform(Camera);
		Player->Camp.Destination = Previous;
		Player->PendingScene = EPlayScene::Cabin;
		Player->PlacePlayer(EClimbTransition::ReturnToBase);
		Player->SetActorTickEnabled(bTick);
		return true;
	}));
	return true;
}
#endif
