#include "ClimbingCrag.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/AutomationTest.h"

static AClimbingCrag* DrapeTestWall()
{
	for (const FWorldContext& Context : GEngine->GetWorldContexts())
	{
		if (Context.WorldType != EWorldType::Game || !Context.World()) continue;
		TActorIterator<AClimbingCrag> It(Context.World());
		if (It) return *It;
	}
	return nullptr;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRockDrapeTest, "TradDadVR.Climbing.RockFront",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRockDrapeTest::RunTest(const FString& Parameters)
{
	const AClimbingCrag* Wall = DrapeTestWall();
	if (!TestNotNull(TEXT("Run in game world"), Wall)) return false;
	// Compare against the actual triangle hit, including signed tile
	// boundaries, overhangs and the upper pitches, independently of the cache.
	TArray<FVector> Points;
	for (const double Base : {0., 1000., 2500., 4500.})
	for (int32 Y = -80; Y <= 80; Y += 4)
	for (int32 H = 80; H <= 180; H += 3)
	{
		const FVector P(0., Y, Base + H);
		FClimbContact Surface;
		if (!Wall->FindSloper(P, Surface, true)) continue;
		if (Wall->RockFront(P) > Surface.Point.X + .001)
			return TestTrue(FString::Printf(TEXT("Face missing at %s"), *Surface.Point.ToString()), false);
		Points.Add(Surface.Point);
	}
	if (!TestTrue(TEXT("All four pitches sampled"), Points.Num() > 4000)) return false;
	const FVector Upper(-1000., -52., 46.), Lower(-1000., -70., -47.);
	double Corner;
	TestTrue(TEXT("Crossing a negative tile corner advances both axes"),
		Wall->RopeIntrusion(Upper, Lower, Corner) == 0. && Wall->RopeIntrusion(Lower, Upper, Corner) == 0.);

	// Compare tile skips with an independent dense march in both directions.
	for (int32 I = 0; I + 38 < Points.Num(); I += 13)
	{
		const FVector A = Points[I] - FVector(3., 0., 0.);
		const FVector B = Points[I + 38] - FVector(1., 0., 0.);
		if (FMath::Abs(B.Z - A.Z) > 160.) continue;
		double T = 0., Back = 0.;
		const double D = Wall->RopeIntrusion(A, B, T);
		if (!FMath::IsNearlyEqual(D, Wall->RopeIntrusion(B, A, Back), .001))
			return TestTrue(FString::Printf(TEXT("Same clearance from both directions %s to %s"), *A.ToString(), *B.ToString()), false);
		for (int32 J = 1; J < 250; ++J)
		{
			const FVector P = FMath::Lerp(A, B, J / 250.);
			if (P.X + .55 - D > Wall->RockFront(P) + .001)
				return TestTrue(FString::Printf(TEXT("Skipped obstacle at %s"), *P.ToString()), false);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRockFrontBenchmark, "TradDadVR.Performance.RockFront",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRockFrontBenchmark::RunTest(const FString& Parameters)
{
	const auto* Wall = DrapeTestWall();
	if (!TestNotNull(TEXT("Run in game world"), Wall)) return false;
	// One pitch of 7 cm links, alternating loose sections and close contact.
	FVector Nodes[129];
	for (int32 J = 0; J < UE_ARRAY_COUNT(Nodes); ++J)
	{
		FVector& P = Nodes[J];
		P = FVector(0., 22. + 12. * FMath::Sin(.09 * J), 50. + 7. * J);
		P.X = Wall->FaceDepth(P) - (J % 32 < 16 ? .7 : 20.);
	}
	auto Sweep = [&]()
	{
		double Total = 0.;
		for (int32 J = 1; J < UE_ARRAY_COUNT(Nodes); ++J)
		{
			double T;
			Total += Wall->RopeIntrusion(Nodes[J - 1], Nodes[J], T);
			Total += FMath::Max(0., Nodes[J].X + .55 - Wall->RockFront(Nodes[J]));
		}
		return Total;
	};
	const double Start = FPlatformTime::Seconds();
	const double Result = Sweep();
	const double First = FPlatformTime::Seconds() - Start;
	TestTrue(TEXT("Some links touch rock"), Result > 0.);
	const double Warm = FPlatformTime::Seconds();
	for (int32 J = 0; J < 500; ++J)
		if (Sweep() != Result) return TestTrue(TEXT("Stable cached depths"), false);
	const double Average = (FPlatformTime::Seconds() - Warm) / 500.;
	AddInfo(FString::Printf(TEXT("Benchmark RockFront 128 particles + 128 links: %.2f us first, %.2f us warm"),
		First * 1.e6, Average * 1.e6));
	return true;
}
#endif
