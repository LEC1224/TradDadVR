#include "ClimbingCrag.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "ClimbRoutes.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGreggeredLandscapeTest, "TradDadVR.Climbing.Greggered.Landscape",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FGreggeredLandscapeTest::RunTest(const FString& Parameters)
{
	AClimbingCrag* Wall = nullptr;
	for (const auto& Context : GEngine->GetWorldContexts())
	{
		if (Context.WorldType != EWorldType::Game || !Context.World()) continue;
		TActorIterator<AClimbingCrag> It(Context.World());
		if (It) { Wall = *It; break; }
	}
	if (!TestNotNull(TEXT("In game wall"), Wall)) return false;
	const auto Previous = Wall->GetClimbLevel();
	ON_SCOPE_EXIT { Wall->SetClimbLevel(Previous); };
	Wall->SetClimbLevel(EClimbLevel::Greggered);

	double Z = 0.;
	// Follow the approach and the cross-trail on the drawn terrain.
	for (double X = -1200.; X <= -400.; X += 25.)
		if (!Wall->WalkHeight({X, 0., 0.}, false, Z) || FMath::Abs(Z) > 1.)
			return TestTrue(TEXT("A level path crosses the clearing"), false);
	for (const auto& Line : ClimbRoutes::For(EClimbLevel::Greggered))
	{
		const FVector Toe = Line.Point(0.);
		for (int32 I = 0; I <= 60; ++I)
		{
			const FVector Feet(-405., Toe.Y * I / 60., 0.);
			if (!Wall->WalkHeight(Feet, false, Z) || FMath::Abs(Z) > 1.)
				return TestTrue(FString::Printf(TEXT("Clear trail to %s at %s"), Line.Name, *Feet.ToString()), false);
		}
		TestTrue(FString::Printf(TEXT("Walkable start at %s"), Line.Name),
			Wall->WalkHeight(Toe - FVector(44., 0., 0.), false, Z) && FMath::Abs(Z - Toe.Z) < 1.);
		const FVector Rim = Wall->RimAt(Line.Point(Line.Height()).Y);
		TestTrue(FString::Printf(TEXT("Room to stand above %s"), Line.Name),
			Wall->WalkHeight(Rim + FVector(110., 0., 0.), true, Z) && FMath::Abs(Z - Rim.Z) < 23.);
	}
	TestTrue(TEXT("The shelf overlooks a lower slope"), Wall->GroundHeight({-4500., 0., 0.}) < -450.);
	return true;
}
#endif
