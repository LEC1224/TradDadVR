#include "ClimbingPawn.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Components/WidgetComponent.h"
#include "Engine/Engine.h"
#include "Engine/Texture2D.h"
#include "EngineUtils.h"
#include "Materials/MaterialInterface.h"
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
	const auto* Atlas = LoadObject<UTexture2D>(nullptr, TEXT("/Game/Materials/T_RouteChalk.T_RouteChalk"));
	// NullRHI skips platform texture data. Check the imported image size,
	// which also stays independent of streaming and device mip limits.
	if (TestNotNull(TEXT("Load the route chalk atlas"), Atlas))
		TestEqual(TEXT("Chalk atlas with four marks per row"), Atlas->GetImportedSize(), FIntPoint(2048, 2048));
	auto& Camp = Player->Camp;
	auto& Mat = Player->Gear.Mat;
	auto& Guide = Player->Guide;
	auto& Motion = Player->Motion;
	const FVector Head(0., 0., 163.);
	auto BookOnMat = [&]()
	{
		const FTransform Home = FRouteBook::OnStand(Mat.Frame);
		return Guide.Stand.Mesh->GetComponentTransform().Equals(Mat.Frame) &&
			Guide.Book.Pose.Equals(Home) && Guide.Book.Home.Equals(Home) &&
			Guide.Book.InReach(Home.TransformPosition({-3., 0., 0.})) &&
			Guide.Book.Title->IsVisible() && Guide.Book.Title->GetMaterial(0) == Player->TopoPrint.Get() &&
			FVector::Dist(Guide.Book.Title->GetComponentLocation(), Home.GetLocation()) < 4.;
	};
	auto& Wall = *Player->Wall;
	const auto Destination = Camp.Destination, Original = Wall.GetClimbLevel();
	ON_SCOPE_EXIT
	{
		Player->PendingScene = EPlayScene::Cabin;
		Camp.Destination = Destination;
		Player->PlacePlayer(EClimbTransition::ReturnToBase);
		Wall.SetClimbLevel(Original);
	};
	int32 VisibleStarts = 0;
	for (const auto& Crag : Destinations)
	{
		Player->PendingScene = EPlayScene::Crag;
		Camp.Destination = Crag.Level;
		Camp.ResumeBelay = INDEX_NONE;
		Player->PlacePlayer(EClimbTransition::ReturnToBase);
		const FVector ApproachEye = FVanMenu::Approach + Head;
		const FVector VanRoof = Camp.Parking.TransformPosition({0.,0.,240.});
		TestTrue(TEXT("The van is visible from the approach"), Wall.HasSightLine(ApproachEye,VanRoof));
		if (Crag.Level == EClimbLevel::Hallinden)
			TestFalse(TEXT("Solid granite interrupts the sightline"), Wall.HasSightLine({400.,55.,208.}, VanRoof));
		if (IsElCap(Crag.Level))
			TestTrue(TEXT("A clear view above the camper has no pitch limit"),
				Wall.HasSightLine(VanRoof + FVector(0.,0.,90000.), VanRoof));
		TestFalse(TEXT("The landscape hides points below ground"), Wall.HasSightLine(ApproachEye,
			Camp.Parking.TransformPosition({0.,0.,-50.})));
		TestTrue(TEXT("Approach starts with the mat beside the book"), Mat.Frame.Equals(Mat.Approach) &&
			!Mat.bOnTable && BookOnMat());
		auto& Rack = Player->Gear.Loadout;
		Rack = {};
		Rack.Add(Protection::NutCount, 1);
		const auto Routes = ClimbRoutes::For(Crag.Level);
		double Low = UE_DOUBLE_BIG_NUMBER, High = -UE_DOUBLE_BIG_NUMBER;
		double Narrow = UE_DOUBLE_BIG_NUMBER, Wide = 0.;
		// All stones must already exist before the first guide selection.
		const auto* Stones = Wall.Landscape->GetProcMeshSection(3);
		if (!TestTrue(TEXT("Permanent racking stones on arrival"), Stones && Stones->bSectionVisible &&
			Wall.RouteStarts().Num() == (IsElCap(Crag.Level) ? 1 : Routes.Num()))) return false;
		for (const auto& Start : Wall.RouteStarts())
		{
			const FVector Centre = Start.Mat.GetLocation();
			const double Height = Centre.Z - Start.Feet.Z;
			Low = FMath::Min(Low, Height);
			High = FMath::Max(High, Height);
			double Ground;
			TestTrue(FString::Printf(TEXT("Bare stone at %s blocks walking"), Routes[Start.Index].Name),
				!Start.Mat.Equals(Mat.Approach) && !Wall.WalkHeight({Centre.X,Centre.Y,Start.Feet.Z}, false, Ground));
			FBox Crown(ForceInit);
			for (const auto& Vertex : Stones->ProcVertexBuffer)
			{
				const FVector P = Start.Mat.InverseTransformPosition(Vertex.Position);
				if (FMath::Abs(P.X) > 46. || FMath::Abs(P.Y) > 98. || P.Z < -18.) continue;
				if (FMath::Abs(P.Z - Mat.StoneZ(Start.Mat, P.X, P.Y)) < .01) Crown += P;
			}
			TestTrue(TEXT("The surveyed crown is in the permanent mesh"), Crown.IsValid && Crown.GetSize().X > 60.);
			Narrow = FMath::Min(Narrow, Crown.GetSize().X);
			Wide = FMath::Max(Wide, Crown.GetSize().X);
		}
		if (Wall.RouteStarts().Num() > 1)
			TestTrue(TEXT("Racking heights and footprints vary across the crag"), High - Low >= 10. && Wide - Narrow > 1.);
		if (Crag.Level == EClimbLevel::Hallinden)
		{
			// Check the direct paths past the bare stones before any travel.
			FClimbMotion Walk;
			const FVector Diagonal = FVector(-1., 1., 0.).GetSafeNormal() * 225.;
			Walk.Walk(Wall, Head, Diagonal);
			TestTrue(TEXT("The diagonal from Sideways to Hell stays open"), Walk.Origin.Equals(FClimbMotion::Base + Diagonal, .01));
			// Leave room to physically pivot around a forward lean, then step toward the wall.
			const FVector Lean = FRotator(0., 37., 0.).RotateVector({18., 22., 0.});
			const FRotator Snap(0., 30., 0.);
			Walk.Origin += Lean - Snap.RotateVector(Lean);
			const FVector Ahead = Snap.Vector() * 22.5;
			const FVector Expected = Walk.Origin + Ahead;
			Walk.Walk(Wall, Head + Snap.RotateVector(Lean), Ahead);
			TestTrue(TEXT("The turn back toward Sideways to Hell stays clear"), Walk.Origin.Equals(Expected, .01));
			Walk.Origin = {-343., 0., 0.};
			Walk.Walk(Wall, Head, {0., 4920., 0.});
			TestTrue(FString::Printf(TEXT("The eastern path stays open past Tvåan at %s"), *Walk.Origin.ToString()),
				Walk.Origin.Equals(FVector(-343., 4920., 1980.), 1.));
		}
		const auto Pile = Mat.Layers;
		const FVector2D FirstHead = Mat.Loose[Pile[0]].Head;
		for (int32 I = 0; I < Routes.Num(); ++I)
		{
			const auto& Line = Routes[I];
			Camp.Destination = Line.Level;
			Player->PendingRoute = I;
			Player->PlacePlayer(EClimbTransition::ReturnToBase);
			const FVector Feet = Player->Motion.Origin;
			const FVector Stone = Mat.Frame.GetLocation();
			auto& Tarp = Player->Rope.Mat;
			FVector Pin = Player->Rope.GroundFeed;
			Pin.Z = Wall.GroundHeight(Pin) + .6;
			Tarp.Update(Wall, Pin, 150.);
			const FTransform Frame = Tarp.Cloth.Mesh->GetComponentTransform();
			const FVector LocalPin = Frame.InverseTransformPosition(Pin);
			bool bClear = LocalPin.Y < -37. && FMath::Abs(LocalPin.X) <= 41.;
			double MinGap = UE_DOUBLE_BIG_NUMBER, MaxGap = -UE_DOUBLE_BIG_NUMBER;
			for (const auto& Vertex : Tarp.Cloth.Mesh->GetProcMeshSection(0)->ProcVertexBuffer)
			{
				const FVector P = Frame.TransformPosition(Vertex.Position);
				const double Gap = P.Z - Wall.GroundHeight(P);
				MinGap = FMath::Min(MinGap, Gap);
				MaxGap = FMath::Max(MaxGap, Gap);
				bClear &= !Mat.Blocks(P);
			}
			TestTrue(FString::Printf(TEXT("Rope tarp at %s, feed %s, clearance %.2f to %.2f cm, frame %s"), Line.Name,
				*LocalPin.ToString(), MinGap, MaxGap, *Frame.ToString()), bClear && MinGap > 0. && MaxGap < 5.);
			const FVector Eye = Feet + Head;
			const FVector Camper = Camp.Parking.TransformPosition(FVanMenu::Exterior.GetCenter());
			const FVector Towards = (Camper - Eye).GetSafeNormal();
			// Start at the selected route with a nearby local preview. It is
			// not a held object and must not cancel an intentional return.
			if (Wall.HasSightLine(Eye, Camper))
			{
				Player->Tracking.Head = Head;
				FClimbInput Hands[2] = {};
				Hands[1].bTracked = true;
				const FTransform Aim(Towards.Rotation(), Eye + Towards * 20.);
				auto& Ray = Player->Laser.Rays[1];
				Ray.Sample(Aim,Aim,true,0.f,.011f);
				Motion.Hands[1].Preview = EClimbGrip::HandJam;
				Player->PointAtVan(Hands,Towards);
				TestTrue(FString::Printf(TEXT("Visible camper highlights from %s"), Line.Name), Camp.ParkedVan.Glow.G > .3f);
				Ray.Sample(Aim,Aim,true,1.f,.011f);
				TestTrue(FString::Printf(TEXT("Trigger can return from %s"), Line.Name), Player->PointAtVan(Hands,Towards));
				++VisibleStarts;
				Motion.Hands[1].Preview = EClimbGrip::Free;
				Player->Laser.Reset();
				Camp.ParkedVan.Highlight(FLinearColor::Transparent);
			}
			TestTrue(FString::Printf(TEXT("Topo travels with the gear to %s"), Line.Name),
				BookOnMat() && Mat.Layers == Pile && Mat.Loose[Pile[0]].Head == FirstHead &&
				((Feet + Head - Guide.Home()) | Guide.Book.Home.GetUnitAxis(EAxis::X)) < 0.);
			TestTrue(FString::Printf(TEXT("Racking boulder within reach of %s at %s, mat at %s"), Line.Name,
				*Feet.ToString(), *Stone.ToString()),
				Mat.bVisible && !Mat.bOnTable && !Mat.Table.Mesh->IsVisible() && Mat.Cloth.Mesh->IsVisible() &&
				Mat.Cloth.Mesh->GetComponentTransform().Equals(Mat.Frame) && !Mat.Frame.Equals(Mat.Approach) &&
				FVector::Dist2D(Stone, Feet) < 215. && Stone.Z - Feet.Z >= 71. && Stone.Z - Feet.Z <= 102. &&
				!Mat.Blocks(Feet) && !Mat.Blocks(Player->Rope.GroundFeed) && Mat.Blocks(Stone - FVector::UpVector * 89.));
			const auto* Cloth = Mat.Cloth.Mesh->GetProcMeshSection(0);
			if (!TestTrue(TEXT("The mat has a complete edge"), Cloth && Cloth->ProcVertexBuffer.IsValidIndex(42))) return false;
			const auto& Edge = Cloth->ProcVertexBuffer[42].Position;
			const double Gap = Edge.Z - Mat.StoneZ(Mat.Frame, Edge.X, Edge.Y);
			TestTrue(TEXT("The cloth mesh follows this stone over the shoulder"),
				Mat.SurfaceZ(0.,0.) - Edge.Z > 3. && Gap > 0. && Gap < 2.2);
			double Ground;
			TestFalse(TEXT("The bare guide boulder still blocks walking"),
				Wall.WalkHeight(Mat.Approach.GetLocation() - FVector::UpVector * 78., false, Ground));
			auto Walk = Player->Motion;
			const FVector Stance = Mat.Frame.TransformPosition({-54., 0., -89.});
			Walk.Walk(Wall, {0., 0., 163.}, Stance - Feet);
			TestTrue(FString::Printf(TEXT("Walk from %s to the open side"), Line.Name),
				FVector::Dist2D(Walk.Origin, Stance) < .1 && !Mat.Blocks(Walk.Origin));
			const FVector Reader = Mat.Frame.TransformPosition({-60., -72., -89.});
			Motion = Walk;
			for (int32 Step = 1; Step <= 12; ++Step)
			{
				Motion.Walk(Wall, Head, FMath::Lerp(Stance, Reader, Step / 12.) - Motion.Origin);
				Player->FollowStart(Head);
			}
			Walk = Motion;
			TestEqual(FString::Printf(TEXT("Approaching the cover keeps the mat at %s"), Line.Name), Player->MatRoute, I);
			Motion.Origin = Feet;
			Motion.GroundZ = Feet.Z;
			const FVector Cover = Guide.Book.Home.TransformPosition({-3., 0., 0.});
			TestTrue(FString::Printf(TEXT("Reach the guide beside %s"), Line.Name),
				!Mat.Blocks(Walk.Origin) && FVector::Dist(Walk.Origin + Head, Cover) < 70.);
			FClimbInput Input[2] = {};
			Input[0] = {Cover - Walk.Origin, 0.f, true};
			auto Read = [&](bool bBack)
			{
				Guide.Update(Walk.Origin + Head, Mat.Frame.GetRotation(), Walk, Input,
					true, false, bBack, 0.f, 1.f / 72.f);
			};
			Read(false);
			Input[0].Squeeze = 1.f;
			Read(false);
			TestTrue(TEXT("The relocated cover opens on a grip"), Guide.IsOpen());
			Input[0].Squeeze = 0.f;
			Read(true);
			TestTrue(TEXT("The closed guide returns to this mat"), !Guide.IsOpen() && BookOnMat());
			TestTrue(TEXT("Travel keeps the edited rack"), Rack.Count(0) == 0 && Rack.Count(1) == 1 &&
				Rack[0].Size == Protection::NutCount);
			TestEqual(TEXT("All sizes travel"), Mat.Samples.Num(), Protection::Catalogue().Num());
			for (int32 J = 0; J < Mat.Samples.Num(); ++J)
				TestTrue(TEXT("The displayed gear is grabbable at its new position"), Mat.Stock[J].Mesh->IsVisible() &&
					Mat.Stock[J].Mesh->GetComponentTransform().Equals(Mat.Samples[J]) &&
					Mat.Nearest(Mat.Samples[J].TransformPosition({0., 0., -7.})) == J);

			const auto* Chalk = Wall.Chalk->GetProcMeshSection(0);
			if (!TestTrue(TEXT("Marks share one non-colliding mesh"), Chalk && !Chalk->bEnableCollision)) return false;
			// Check the physical lettering against the 15 rows in BakeChalk.py.
			constexpr double CellHeight = 136.;
			FBox Patch(ForceInit);
			bool bGrade = false, bName = false;
			for (const auto& Vertex : Chalk->ProcVertexBuffer)
			{
				const FVector2D Pixel = Vertex.UV0 * 2048.;
				const int32 Row = FMath::FloorToInt(Pixel.Y / CellHeight);
				if (4 * Row + FMath::FloorToInt(Pixel.X / 512.) != Line.Id) continue;
				Patch += Vertex.Position;
				const double V = Pixel.Y / CellHeight - Row;
				bGrade |= V > .75;
				bName |= V < .375;
			}
			TestTrue(FString::Printf(TEXT("Name and grade on the stone beside %s"), Line.Name),
				Patch.IsValid && bGrade && bName && Patch.GetSize().Y > 40. &&
				FVector::Dist(Patch.GetCenter(), Line.Point(145.)) < 75.);

			// Walk the last part of the approach to a different line. The
			// guide selection, rack and tracking origin must all survive.
			if (IsElCap(Line.Level) || Routes.Num() < 2) continue;
			const int32 Other = (I + 1) % Routes.Num();
			const auto* Next = Wall.RouteStarts().FindByPredicate([Other](const auto& S) { return S.Index == Other; });
			if (!TestNotNull(TEXT("Other start on the same crag"), Next)) return false;
			const FVector OldCover = Guide.Home();
			Motion.Origin = Next->Mat.TransformPosition({-39., 78., -89.});
			Motion.GroundZ = Motion.Origin.Z;
			Player->FollowStart(Head);
			TestEqual(TEXT("Leave the gear alone while leaning over a bare stone"), Player->MatRoute, I);
			Motion.Origin = Next->Feet - FVector(33., 0., 0.);
			Motion.GroundZ = Motion.Origin.Z;
			Motion.bOnLedge = true;
			Player->FollowStart(Head);
			TestEqual(TEXT("Walking on a ledge leaves the mat alone"), Player->MatRoute, I);
			Motion.bOnLedge = false;
			Motion.Walk(Wall, Head, FVector(33., 0., 0.));
			const FVector Arrived = Motion.Origin;
			Player->Gear.Hands[0].Supply = Protection::NutCount;
			Player->FollowStart(Head);
			TestEqual(TEXT("A carried cam stays in hand"), Player->Gear.Hands[0].Supply, int32(Protection::NutCount));
			TestTrue(TEXT("Moving the mat leaves the whole rock mesh in place"),
				Stones == Wall.Landscape->GetProcMeshSection(3) && !Wall.WalkHeight(Stone - FVector::UpVector * 80., false, Ground));
			Player->Gear.Hands[0].Supply = INDEX_NONE;
			TestTrue(FString::Printf(TEXT("Walking from %s to %s moves the mat and pickup together"),
				Line.Name, Routes[Other].Name), Player->MatRoute == Other && Mat.Frame.Equals(Next->Mat) &&
				BookOnMat() && !Guide.Book.InReach(OldCover) && !Mat.Blocks(Arrived) &&
				Mat.Layers == Pile && Mat.Loose[Pile[0]].Head == FirstHead &&
				FVector::Dist2D(Player->Rope.GroundFeed, Next->Feet) < 80.);
			TestTrue(TEXT("Walking preserves the player's position, selection and rack"),
				Arrived.Equals(Motion.Origin) && Player->Attempt.Line == &Line &&
				Rack.Count(1) == 1 && Rack[0].Size == Protection::NutCount);
		}
	}
	AddInfo(FString::Printf(TEXT("Confirmed camper aim from %d selected route starts"), VisibleStarts));
	TestTrue(TEXT("Remote return after multiple route changes"), VisibleStarts > 1);
	return true;
}
#endif
