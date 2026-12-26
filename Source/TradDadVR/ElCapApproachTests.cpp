#include "ClimbMotion.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "ElCapTestRoutes.h"
#include "ElCap.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "ProceduralMeshComponent.h"

IMPLEMENT_COMPLEX_AUTOMATION_TEST(FElCapApproachTest, "TradDadVR.Climbing.ElCapitan.Approach",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

void FElCapApproachTest::GetTests(TArray<FString>& Names, TArray<FString>& Commands) const
{
	ElCap::TestRoutes(Names, Commands);
}

bool FElCapApproachTest::RunTest(const FString& Parameters)
{
	const EClimbLevel Route = ElCap::TestRoute(Parameters);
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
	Wall->SetClimbLevel(Route);

	// Use centres of the actual rendered triangles on both buttresses.
	// These are well outside the detailed climbing surface and clear of
	// the apron boulders. Tracing must not turn scenery into a sloper.
	const auto* Rock = Wall->Rock->GetProcMeshSection(0);
	if (!TestNotNull(TEXT("The buttresses are present"), Rock)) return false;
	const auto& V = Rock->ProcVertexBuffer;
	const auto& Indices = Rock->ProcIndexBuffer;
	int32 West = 0, East = 0;
	for (int32 I = 0; I < Indices.Num(); I += 3)
	{
		const FVector P = (V[Indices[I]].Position + V[Indices[I + 1]].Position + V[Indices[I + 2]].Position) / 3.;
		if (P.Z < 30. || P.Z > 380. || FMath::Abs(P.Y) < 2000. || FMath::Abs(P.Y) > 5400.) continue;
		FClimbContact Contact;
		if (!TestTrue(*FString::Printf(TEXT("Approach at Y %.2f m follows the visible stone"), P.Y / 100.),
			FMath::Abs(Wall->FaceDepth(P) - P.X) < .01 && !Wall->FindSloper(P, Contact))) return false;
		if (P.Y < 0.) ++West;
		else ++East;
	}
	TestTrue(TEXT("Both flanks are sampled across several columns"), West > 8 && East > 8);

	const auto* Terrain = Wall->Landscape->GetProcMeshSection(0);
	double Floor;
	TestTrue(TEXT("The east approach has indexed ground beyond the summit slab's footprint"),
		Terrain && Wall->WalkMap.Height(*Terrain, FCragWalk::Valley, {1600., 3800., 0.}, Floor));
	for (double Y : {-1870., 1870.})
	{
		FClimbMotion Motion;
		const FVector Head(0., 0., 163.);
		Motion.Origin = FVector(0., Y, 0.);
		Motion.Origin.Z = Motion.GroundZ = Wall->GroundHeight(Motion.Origin);
		Motion.Walk(*Wall, Head, FVector(800., 0., 0.));
		const FVector Feet = Motion.Origin;
		const double Clearance = FMath::Min(Wall->FaceDepth(Feet + Head) - 21.,
			Wall->FaceDepth(Feet + FVector(0., 0., 85.)) - 16.) - Feet.X;
		TestTrue(TEXT("Walking reaches the wall and stops within a step of its face"),
			Feet.X > 40. && Clearance >= 0. && Clearance <= 4.5);
	}
	return true;
}
#endif
