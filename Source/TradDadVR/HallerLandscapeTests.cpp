#include "ClimbingCrag.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "CragWall.h"
#include "ClimbBolts.h"
#include "Haller.h"
#include "HallerLandscape.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHallerValleyTest, "TradDadVR.Climbing.Haller.Valley",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FHallerValleyTest::RunTest(const FString& Parameters)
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
	Wall->SetClimbLevel(EClimbLevel::Haller);

	const auto& Nose = Haller::Survey()[Haller::Tor];
	TestTrue(TEXT("The jam roof projects over a metre in less than a metre of rise"),
		Nose.MouthX(1460.) - Nose.MouthX(1550.) > 100.);
	for (const auto& Site : ClimbBolts::Survey(EClimbLevel::Haller))
	{
		ClimbBolts::FBolt Bolt;
		TestTrue(FString::Printf(TEXT("A draw hangs clear of Canapé at %.1f m"), Site.Z * .01),
			Site.Seam == Haller::Canape && Site.Z < Haller::CanapeBelay && Bolt.Place(*Wall, Site));
	}
	const auto& Fin = Haller::Survey()[Haller::Minaret];
	const FVector Feet = Fin.Point(Fin.BaseZ) - FVector(44., 0., 0.);
	double Shelf;
	TestTrue(TEXT("Minaret starts on the walkable high terrace"),
		Wall->WalkHeight(Feet, false, Shelf) && FMath::Abs(Shelf - Haller::Terrace) < .1);
	for (int32 Rise = 0; Rise < 900; ++Rise)
		if (Fin.IsOpen(Fin.BaseZ + Rise))
			return TestTrue(TEXT("First nine metres of Minaret are sealed"), false);

	const auto* Terrain = Wall->Landscape->GetProcMeshSection(0);
	const auto* Ridge = Wall->Landscape->GetProcMeshSection(1);
	if (!TestNotNull(TEXT("Pastures"), Terrain) || !TestNotNull(TEXT("Granite ridge"), Ridge) ||
		!TestTrue(TEXT("Climbing face"), !Wall->Bands.IsEmpty())) return false;

	// Use the rendered triangles. The wider polar cells at the outermost
	// routes must not introduce a step under the approach or terrace.
	double Z;
	for (double Y = Haller::WestEnd; Y <= Haller::EastEnd; Y += 50.)
	{
		const FVector P(-680., Y, 0.);
		if (!TestTrue(*FString::Printf(TEXT("Level approach at Y %.2f m"), Y / 100.),
			Wall->WalkMap.Height(*Terrain, FCragWalk::Valley, P, Z) && FMath::Abs(Z) < .1 &&
			!Wall->WalkMap.Blocked(P))) return false;
	}
	const FVector Shed(-3630., -6470., Haller::Valley::Yard.Z);
	TestTrue(TEXT("The nearest outbuilding sits on the lawn and stops walking"),
		Wall->WalkMap.Height(*Terrain, FCragWalk::Valley, Shed, Z) &&
		FMath::Abs(Z - Shed.Z) < 1. && Wall->WalkMap.Blocked(Shed));

	// Follow the rear edge all the way across the changing route heights.
	const auto& Band = Wall->Bands.Last();
	const auto& Cap = Band.Surface().ProcVertexBuffer;
	const int32 Rear = (Band.Rows + Crag::ShelfRows + 1) * Crag::Stride;
	const auto& Rock = Ridge->ProcVertexBuffer;
	const int32 First = Rock.IndexOfByPredicate([&](const FProcMeshVertex& V)
	{
		return V.Position.Equals(Cap[Rear].Position, .01);
	});
	if (!TestTrue(TEXT("Rear ledge reaches the first column"), First >= 0 && First + Crag::Stride <= Rock.Num()))
		return false;
	for (int32 I = 0; I < Crag::Stride; ++I)
		if (!Rock[First + I].Position.Equals(Cap[Rear + I].Position, .01))
			return TestTrue(*FString::Printf(TEXT("Closed ledge at column %d"), I), false);

	for (int32 Route : {Haller::Ratt, Haller::Offline})
	{
		const FClimbCrack& Crack = Haller::Survey()[Route];
		const FVector Top = Crack.Point(Crack.Height);
		TestTrue(TEXT("The lower finishes have a second tier of granite behind them"),
			Rock.ContainsByPredicate([&](const FProcMeshVertex& V)
			{
				const FVector& P = V.Position;
				return P.X > 800. && P.X < 2400. && FMath::Abs(P.Y - Top.Y) < 200. && P.Z > Top.Z + 1200.;
			}));
	}

	// The first farm and its painted driveway share the same UV map.
	// Check both sides of that transform against the visible valley.
	const auto& Fields = Terrain->ProcVertexBuffer;
	const FVector2D Drive = FVector2D(512. + 39., 256. + 139.) / 1024.;
	const auto* Yard = Fields.FindByPredicate([&](const FProcMeshVertex& V)
	{
		return V.UV1.X > .9 && (V.UV0 - Drive).Size() < .005;
	});
	if (!TestNotNull(TEXT("Eastern farm sits on the field atlas"), Yard)) return false;
	TestTrue(TEXT("House alongside the lane below Mallorol"), Yard->Position.Y > 10000. &&
		Fields.ContainsByPredicate([&](const FProcMeshVertex& V)
		{
			return V.UV1.Y < 0. && FVector::Dist2D(V.Position, Yard->Position) < 950. &&
				V.Position.Z > Yard->Position.Z + 300.;
		}));
	return true;
}
#endif
