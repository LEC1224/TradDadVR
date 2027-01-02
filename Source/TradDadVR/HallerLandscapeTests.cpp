#include "ClimbingCrag.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "CragWall.h"
#include "ClimbBolts.h"
#include "ClimbingHand.h"
#include "Haller.h"
#include "HallerLandscape.h"
#include "ProtectionRack.h"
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

	// A nearly vertical skyline step used to stretch a single mesh
	// strip down the whole gully between Odin Line and Online. Check
	// the base grid from which the two wall resolutions are built.
	float Worst = 0.f;
	for (int32 I = -Crag::HalfColumns; I < Crag::HalfColumns; ++I)
	{
		const auto A = Crag::ColumnAt(I, EClimbLevel::Haller);
		const auto B = Crag::ColumnAt(I + 1, EClimbLevel::Haller);
		const float Run = B.Y - A.Y;
		if (Run > 0.f) Worst = FMath::Max(Worst, FMath::Abs(B.Rim - A.Rim) / Run);
	}
	AddInfo(FString::Printf(TEXT("Steepest Håller rim strip %.2f:1"), Worst));
	TestTrue(TEXT("No cliff-height step in a narrow strip of granite"), Worst < 5.f);

	// Check the actual contact triangles, including separate granite
	// flakes. A successful jam-only ascent by itself won't catch a
	// ladder of optional ledges on either side of the slot.
	const auto& Wide = Haller::Survey()[Haller::Offline];
	// The first 152 cm of the toe block has straight strike. Chips in
	// the mouth should not corrugate the bank a metre away from it.
	const Crag::FSurface Mesh;
	bool bLeftBank = false, bRightBank = false;
	for (int32 I = Crag::HallerSeams[Haller::Offline] - 25; I <= Crag::HallerSeams[Haller::Offline] + 25; ++I)
	{
		const auto Column = Crag::ColumnAt(I, EClimbLevel::Haller);
		const float D = FMath::Abs(Column.Y - Wide.Y);
		if (D < 54.f || D > 130.f) continue;
		for (float H = 20.f; H < 151.f; H += 5.f)
		{
			FProcMeshVertex V;
			Haller::SetPoint(Mesh, V, Column, H, 0.f, 0.f);
			if (FMath::Abs(V.Position.Y - Column.Y) > .05)
				return TestTrue(TEXT("The chipped edge stops at the intact bank"), false);
		}
		if (Column.Y < Wide.Y) bLeftBank = true;
		else bRightBank = true;
	}
	TestTrue(TEXT("Sampled both sides of the lower bank"), bLeftBank && bRightBank);
	int32 Banks = 0, Shelves = 0;
	const FBox Face = FBox::BuildAABB(Wide.Point(Wide.Height * .5), FVector(600., 350., Wide.Height * .5));
	Wall->VisitStone(Face, [&](const FVector& A, const FVector& B, const FVector& C)
	{
		const FVector P = (A + B + C) / 3.;
		if (P.Z < Haller::OnlineFold + 35. || P.Z > Wide.Height - 10.) return;
		const double Across = FMath::Abs(P.Y - Wide.Point(P.Z).Y);
		if (Across < 9. || Across > 100.) return;
		++Banks;
		const FVector Normal = ((C - A) ^ (B - A)).GetSafeNormal();
		Shelves += FMath::Abs(Normal.Z) > .7;
	});
	AddInfo(FString::Printf(TEXT("Online has %d shelf triangles on %d upper bank triangles"), Shelves, Banks));
	TestTrue(TEXT("No ledges alongside the steep offwidth"), Banks > 1000 && Shelves == 0);
	constexpr float Arris = Haller::OnlineEdge, Fold = Haller::OnlineFold;
	auto Slope = [&](double A, double B) { return (Wide.MouthX(B) - Wide.MouthX(A)) / (B - A); };
	TestTrue(TEXT("Vertical toe, sharp outside edge, leftward slab, sharp inside corner, overhang"),
		FMath::Abs(Slope(0., Arris)) < .05 && FMath::Abs(Slope(Arris - 20., Arris)) < .05 &&
		Slope(Arris, Arris + 20.) > .4 && Slope(Fold - 20., Fold) > .4 && Slope(Fold, Fold + 20.) < -.4 &&
		Wide.Point(Arris).Y - Wide.Point(Fold).Y > 240. && Wide.Point(1541.).Y - Wide.Point(1440.).Y > 80.);
	TestTrue(TEXT("Three separate cracks below the outside edge"),
		Wide.IsOpen(150.) && !Wide.IsOpen(290.) && Wide.IsOpen(412.) && !Wide.IsOpen(503.) && Wide.IsOpen(645.));
	for (double H = Arris; H <= Fold; H += 5.)
	{
		const auto Gap = Wide.Section(Wide.MouthX(H), H);
		if (Wide.IsOpen(H) || Gap.Y != Gap.X || Slope(H - 5., H) < (H == Arris ? -.05 : .36))
			return TestTrue(TEXT("The slab has no hidden slot or continuous bevel"), false);
	}
	for (double H = Fold + 50.; H <= Wide.Height; H += 50.)
	{
		const auto Gap = Wide.Section(Wide.MouthX(H) + 1.5, H);
		if (Slope(H - 50., H) > -.4 || Gap.Y - Gap.X < 11.4)
			return TestTrue(TEXT("The overhang stays wide from the inside corner to the rim"), false);
	}
	for (double H : {1365., 1630.})
	for (bool Left : {false, true})
	{
		auto Jam = [&](double Inset)
		{
			FTransform Palm(FRotator(73., 0., 0.), Wide.Point(H) + FVector(Inset, 0., 0.));
			FClimbContact Contact;
			return FClimbingHand::MeasureJam(Palm, Left, EClimbGrip::Free, Contact, EClimbLevel::Haller);
		};
		TestTrue(TEXT("Only a deep stack catches inside Online's flares"),
			Jam(3.) == EClimbGrip::Free && Jam(10.) == EClimbGrip::ThumbFistStack);
	}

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
	const auto* Start = Wall->RouteStarts().FindByPredicate([](const auto& S) { return S.Index == 0; });
	if (!TestNotNull(TEXT("Dinaret has a start"), Start)) return false;
	const FVector Feet = Start->Feet;
	double Shelf;
	TestTrue(TEXT("Dinaret starts on the walkable high terrace"),
		Wall->WalkHeight(Feet, false, Shelf) && FMath::Abs(Shelf - Haller::Terrace) < .1 &&
		Wall->GroundHeight(Start->Feed) == Haller::Terrace);
	const FVector FirstPull = Fin.Point(Fin.BaseZ + 199.) - FVector(44., 0., 163.);
	TestTrue(TEXT("The first pull right of the corner clears the full shelf"),
		Wall->EdgeOverhang(Feet, false) < 0. && Wall->EdgeOverhang(FirstPull, false) > 0. &&
		Wall->GroundHeight(FirstPull) < 10.);
	for (int32 Rise = 200; Rise < 1950; Rise += 50)
	{
		const FVector Tip = Fin.Point(Fin.BaseZ + Rise);
		const double Left = Wall->FaceDepth(Tip - FVector(0., 48., 0.)) - Tip.X;
		const double Right = Wall->FaceDepth(Tip + FVector(0., 48., 0.)) - Tip.X;
		if (!TestTrue(FString::Printf(TEXT("Distinct arête at %d cm, flanks %.1f and %.1f cm"), Rise, Left, Right),
			Left > 0. && Left < 25. && Right > 60.)) return false;
	}
	for (int32 Rise = 0; Rise < 900; ++Rise)
		if (Fin.IsOpen(Fin.BaseZ + Rise))
			return TestTrue(TEXT("The upright seam stays closed above the starting horizontal"), false);

	// Both heads have to fit the same rendered split, from the actual
	// guide spawn, with the first piece still hanging during the second.
	using namespace Protection;
	FLoadout Kit;
	const int32 Red = Kit.Add(15, 0), Green = Kit.Add(14, 1);
	FRack Gear(Kit);
	FClimbMotion Motion;
	Motion.Origin = Feet;
	Motion.GroundZ = Feet.Z;
	const FVector Head(0., 0., 163.);
	const auto* Slot = Wall->CrossCrack(Feet + FVector(53., -26., 131.));
	if (!TestNotNull(TEXT("Chest-high crack on the starting shelf"), Slot)) return false;
	for (int32 Copy : {Red, Green})
	{
		const int32 Hand = Kit[Copy].Side;
		const double Along = Feet.Y - (Hand ? 16. : 43.) - Slot->Y;
		const double X = Slot->MouthX(Along) + 6.;
		const FVector2D Gap = Slot->Section(X, Along);
		const FVector Point(X, .5 * (Gap.X + Gap.Y), Along);
		const FQuat Axis = FRotationMatrix::MakeFromZX(FVector::ForwardVector,
			Slot->Point(Along - 1.) - Slot->Point(Along + 1.)).ToQuat();
		const FTransform Aim = FTransform(Axis, Point) * Slot->Frame();
		const FQuat Basis = Aim.GetRotation() * FRotator(25., 0., 0.).Quaternion();
		const FQuat R = FRotationMatrix::MakeFromXZ(Basis.GetAxisX(), Basis.GetAxisY() * (Hand ? 1. : -1.)).ToQuat();
		const FVector Palm = Aim.GetLocation() - FRack::Tool(FTransform(R), Hand).GetLocation();
		const FVector Shoulder = Feet + FVector(0., Hand ? 18. : -18., 143.);
		TestTrue(TEXT("Reach the placement without stepping off the ledge"),
			&Wall->CrackAt(Aim.GetLocation()) == Slot && Slot->DepthAt(Along) > 10. && FVector::Dist(Palm, Shoulder) <= 75.);
		auto Step = [&](double Back, float Trigger, float Grip)
		{
			FClimbInput Samples[2] = {};
			Samples[Hand] = {Palm - Feet - FVector(Back, 0., 0.), Grip, true, R};
			Samples[Hand].Trigger = Trigger;
			Gear.Read(Motion, Head, Samples, Kit[Copy].Size);
			Motion.Step(*Wall, Samples, Head, 1.f / 90.f);
			Gear.Update(Motion, Head, Samples, *Wall, 1.f / 90.f);
		};
		Step(18., 1.f, 1.f);
		Step(0., 1.f, 1.f);
		Step(0., 0.f, 1.f);
		Step(0., 0.f, 0.f);
	}
	for (int32 Copy : {Red, Green})
	{
		const auto& Piece = Gear.Pieces[Copy];
		TestTrue(FString::Printf(TEXT("Dinaret cam %d hangs clear and scores good or better (%.2f)"), Kit[Copy].Size, Piece.Fit.Score()),
			Piece.Location == ELocation::Placed && Piece.Fit.Grade() >= EGrade::Good && Piece.Hanging.IsSet() &&
			Piece.Draw().Basket().X < Wall->RockFront(Piece.Draw().Basket()));
	}
	TestTrue(TEXT("Two separate draws before leaving the shelf"), Motion.CanWalk() && Motion.Origin.Equals(Feet, .01) &&
		FVector::Dist(Gear.Pieces[Red].Draw().Basket(), Gear.Pieces[Green].Draw().Basket()) > 20.);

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
