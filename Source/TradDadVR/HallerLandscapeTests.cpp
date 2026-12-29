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
	const double Run = Nose.MouthX(Haller::RoofHeel) - Nose.MouthX(Haller::RoofLip);
	const double RoofRise = Haller::RoofLip - Haller::RoofHeel;
	TestTrue(TEXT("Odin Line has over a metre of roof within six degrees of horizontal"),
		Run > 100. && RoofRise > 0. && FMath::RadiansToDegrees(FMath::Atan2(RoofRise, Run)) < 6.);
	const auto& Roof = Haller::RoofSlot();
	// Sample the rendered underside and the buried floor in the slot's
	// own coordinates. A steep mouth with a shallow X-only cut looks
	// like a roof but leaves no room for an upward hand.
	int32 Samples = 0;
	for (const auto& Part : Wall->Bands)
	{
		if (Part.Bottom >= Haller::RoofHeel || Part.Top <= Haller::RoofLip) continue;
		const auto& Vertices = Part.Surface().ProcVertexBuffer;
		for (int32 Row = 0; Row <= Part.Rows; ++Row)
		{
			const int32 Centre = Row * Crag::Stride + Crag::HalfColumns;
			const FVector& Lip = Vertices[Centre + Crag::MouthColumn].Position;
			if (Lip.Z < Haller::RoofHeel || Lip.Z > Haller::RoofLip) continue;
			const FVector Floor = Roof.Frame().InverseTransformPosition(Vertices[Centre].Position);
			const FVector Edge = Roof.Frame().InverseTransformPosition(Lip);
			if (FMath::Abs(Edge.X) > .02 || FMath::Abs(Floor.X - FClimbCrack::Depth) > .02)
				return TestTrue(TEXT("The visible lip and roof slot keep the measured depth"), false);
			++Samples;
		}
	}
	TestTrue(TEXT("Odin Line roof has dense rows for the entire horizontal traverse"), Samples >= 20);
	for (double Along : {18., 49., 79., 108.})
	{
		const FVector Hand = Roof.Frame().TransformPosition(Roof.Point(Along) + FVector(7., 0., 0.));
		TestTrue(TEXT("An upward insertion selects the ceiling slot on Odin Line"),
			&Wall->CrackAt(Hand) == &Roof && Roof.DepthAt(Along) >= 20.);
	}
	for (const auto& Site : ClimbBolts::Survey(EClimbLevel::Haller))
	{
		ClimbBolts::FBolt Bolt;
		TestTrue(FString::Printf(TEXT("A draw hangs clear of Canopy at %.1f m"), Site.Z * .01),
			Site.Seam == Haller::Canape && Site.Z < Haller::CanapeBelay && Bolt.Place(*Wall, Site));
	}
	const auto& Fin = Haller::Survey()[Haller::Minaret];
	const FVector Feet = Fin.Point(Fin.BaseZ) - FVector(44., 0., 0.);
	double Shelf;
	TestTrue(TEXT("Dinaret starts on the walkable high terrace"),
		Wall->WalkHeight(Feet, false, Shelf) && FMath::Abs(Shelf - Haller::Terrace) < .1);
	for (int32 Rise = 0; Rise < 900; ++Rise)
		if (Fin.IsOpen(Fin.BaseZ + Rise))
			return TestTrue(TEXT("First nine metres of Dinaret are sealed"), false);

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
	TestTrue(TEXT("House alongside the lane below Alvedon"), Yard->Position.Y > 10000. &&
		Fields.ContainsByPredicate([&](const FProcMeshVertex& V)
		{
			return V.UV1.Y < 0. && FVector::Dist2D(V.Position, Yard->Position) < 950. &&
				V.Position.Z > Yard->Position.Z + 300.;
		}));
	return true;
}
#endif
