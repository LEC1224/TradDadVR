#include "ClimbRope.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClimbRopePinTest, "TradDadVR.Climbing.Rope.SettledPin",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FClimbRopePinTest::RunTest(const FString& Parameters)
{
	AClimbingCrag* Wall = nullptr;
	for (const auto& Context : GEngine->GetWorldContexts())
	{
		if (Context.WorldType != EWorldType::Game || !Context.World()) continue;
		TActorIterator<AClimbingCrag> It(Context.World());
		if (It) Wall = *It;
	}
	if (!TestNotNull(TEXT("In game wall"), Wall)) return false;

	// A fixed basket can overlap the centimetre grid by a fraction of a
	// rope radius. The adjoining particle cannot clear the pin itself.
	FVector Pin(0., 10.5, 151.5);
	Pin.X = Wall->RockFront(Pin) - .15;
	if (!TestTrue(TEXT("Draw is on the wall"), FMath::Abs(Pin.X) < 200.)) return false;
	for (const int32 Hz : {60, 90, 120})
	for (const int32 Side : {0, 1})
	{
		FVector Ends[2];
		Ends[Side] = Pin;
		Ends[1 - Side] = Pin + FVector(-35., 0., -80.);
		FRopeSpan Span;
		const double Length = FVector::Dist(Ends[0], Ends[1]) + 1.5;
		auto Step = [&]()
		{
			Span.Simulate(Ends, Length, *Wall, 1. / Hz);
			return Side ? Span.Nodes.Last(1).P : Span.Nodes[1].P;
		};
		FVector First;
		for (int32 I = 0; I < Hz; ++I) First = Step();
		TestTrue(TEXT("Static friction engages"), Span.SettledTime >= .75);
		FVector Last;
		for (int32 I = 0; I < 3 * Hz; ++I) Last = Step();
		TestTrue(TEXT("Stationary draw does not pay out a perpendicular loop"),
			Last.Equals(First, .01) && FVector::Dist(Last, Pin) < 15.);
		TestTrue(TEXT("Both basket and brake end stay pinned"),
			Span.Nodes[0].P.Equals(Ends[0]) && Span.Nodes.Last().P.Equals(Ends[1]));
	}
	return true;
}
#endif
