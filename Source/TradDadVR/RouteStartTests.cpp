#include "ClimbingPawn.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Components/WidgetComponent.h"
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
			const FVector Stone = Mat.Frame.GetLocation();
			TestTrue(FString::Printf(TEXT("Racking boulder within reach of %s at %s, mat at %s"), Line.Name,
				*Feet.ToString(), *Stone.ToString()),
				Mat.bVisible && !Mat.bOnTable && !Mat.Table.Mesh->IsVisible() && Mat.Cloth.Mesh->IsVisible() &&
				Mat.Boulder.Mesh->IsVisible() && Mat.Boulder.Mesh->GetProcMeshSection(0) && Mat.Cloth.Mesh->GetComponentTransform().Equals(Mat.Frame) &&
				FVector::Dist2D(Stone, Feet) < 185. && FMath::Abs(Stone.Z - Feet.Z - 89.) <= 5. &&
				!Mat.Blocks(Feet) && !Mat.Blocks(Player->Rope.GroundFeed) && Mat.Blocks(Stone - FVector::UpVector * 89.));
			TestTrue(TEXT("Mat drapes over the sloping shoulder"),
				Mat.SurfaceZ(0.,0.) - Mat.SurfaceZ(29.,70.) > 3.);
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

			const auto* Chalk = Wall.Chalk->GetProcMeshSection(0);
			if (!TestTrue(TEXT("Marks share one non-colliding mesh"), Chalk && !Chalk->bEnableCollision)) return false;
			constexpr double CellHeight = 168.;
			FBox Patch(ForceInit);
			bool bGrade = false, bName = false;
			for (const auto& Vertex : Chalk->ProcVertexBuffer)
			{
				const FVector2D Pixel = Vertex.UV0 * FVector2D(1024., 2048.);
				const int32 Row = FMath::FloorToInt(Pixel.Y / CellHeight);
				if (2 * Row + FMath::FloorToInt(Pixel.X / 512.) != Line.Id) continue;
				Patch += Vertex.Position;
				const double V = Pixel.Y / CellHeight - Row;
				bGrade |= V > .75;
				bName |= V < .375;
			}
			TestTrue(FString::Printf(TEXT("Name and grade on the stone beside %s"), Line.Name),
				Patch.IsValid && bGrade && bName && Patch.GetSize().Y > 40. &&
				FVector::Dist(Patch.GetCenter(), Line.Point(145.)) < 75.);
		}
	}
	return true;
}
#endif
