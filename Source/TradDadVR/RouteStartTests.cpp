#include "ClimbingPawn.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "ProceduralMeshComponent.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRouteStartTest, "TradDadVR.Climbing.Routes.Starts",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRouteStartTest::RunTest(const FString& Parameters)
{
	AClimbingPawn* Player = nullptr;
	for (const auto& Context : GEngine->GetWorldContexts())
	{
		if (Context.WorldType != EWorldType::Game || !Context.World()) continue;
		TActorIterator<AClimbingPawn> It(Context.World());
		if (It) { Player = *It; break; }
	}
	if (!TestTrue(TEXT("Begin at the van"), Player && Player->Camp.Scene == EPlayScene::Cabin)) return false;
	auto& Camp = Player->Camp;
	auto& Mat = Player->Gear.Mat;
	auto& Wall = *Player->Wall;
	const auto Destination = Camp.Destination, Original = Wall.GetClimbLevel();
	ON_SCOPE_EXIT
	{
		Player->PendingScene = EPlayScene::Cabin;
		Camp.Destination = Destination;
		Player->PlacePlayer(EClimbTransition::ReturnToBase);
		Wall.SetClimbLevel(Original);
	};
	for (const auto& Crag : Destinations)
	{
		Player->PendingScene = EPlayScene::Crag;
		Camp.Destination = Crag.Level;
		Camp.ResumeBelay = INDEX_NONE;
		Player->PlacePlayer(EClimbTransition::ReturnToBase);
		TestTrue(TEXT("Approach starts with the mat beside the book"), Mat.Frame.Equals(Mat.Approach) && !Mat.bOnTable);
		auto& Rack = Player->Gear.Loadout;
		Rack = {};
		Rack.Add(Protection::NutCount, 1);
		const auto Routes = ClimbRoutes::For(Crag.Level);
		for (int32 I = 0; I < Routes.Num(); ++I)
		{
			const auto& Line = Routes[I];
			Camp.Destination = Line.Level;
			Player->PendingRoute = I;
			Player->PlacePlayer(EClimbTransition::ReturnToBase);
			const FVector Feet = Player->Motion.Origin;
			const FVector Table = Mat.Frame.GetLocation();
			TestTrue(FString::Printf(TEXT("Table within reach of %s at %s, mat at %s"), Line.Name,
				*Feet.ToString(), *Table.ToString()),
				Mat.bVisible && Mat.bOnTable && Mat.Table.Mesh->IsVisible() && Mat.Cloth.Mesh->IsVisible() &&
				Mat.Table.Mesh->GetComponentTransform().Equals(Mat.Frame) && Mat.Cloth.Mesh->GetComponentTransform().Equals(Mat.Frame) &&
				FVector::Dist2D(Table, Feet) < 185. && FMath::Abs(Table.Z - Feet.Z - 89.) <= 5. &&
				!Mat.Blocks(Feet) && !Mat.Blocks(Player->Rope.GroundFeed) && Mat.Blocks(Table - FVector::UpVector * 89.));
			double Ground;
			TestFalse(TEXT("The bare guide boulder still blocks walking"),
				Wall.WalkHeight(Mat.Approach.GetLocation() - FVector::UpVector * 78., false, Ground));
			auto Walk = Player->Motion;
			const FVector Stance = Mat.Frame.TransformPosition({-54., 0., -89.});
			Walk.Walk(Wall, {0., 0., 163.}, Stance - Feet);
			TestTrue(FString::Printf(TEXT("Walk from %s to the open side"), Line.Name),
				FVector::Dist2D(Walk.Origin, Stance) < .1 && !Mat.Blocks(Walk.Origin));
			TestTrue(TEXT("Travel keeps the edited rack"), Rack.Count(0) == 0 && Rack.Count(1) == 1 &&
				Rack[0].Size == Protection::NutCount);
			TestEqual(TEXT("All sizes travel"), Mat.Samples.Num(), Protection::Catalogue().Num());
			for (int32 J = 0; J < Mat.Samples.Num(); ++J)
				TestTrue(TEXT("The displayed gear is grabbable at its new position"), Mat.Stock[J].Mesh->IsVisible() &&
					Mat.Stock[J].Mesh->GetComponentTransform().Equals(Mat.Samples[J]) &&
					Mat.Nearest(Mat.Samples[J].TransformPosition({0., 0., -7.})) == J);
		}
	}
	return true;
}
#endif
