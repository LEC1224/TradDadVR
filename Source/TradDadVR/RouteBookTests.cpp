#include "RouteBook.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "ClimbRoutes.h"
#include "ElCap.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRouteBookTest, "TradDadVR.Climbing.RouteBook",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRouteBookTest::RunTest(const FString& Parameters)
{
	FCareer Starter;
	Starter.bActive = true;
	int32 Beginner = 0, Expert = 0;
	for (const auto& Crag : Destinations)
	for (const auto& R : ClimbRoutes::For(Crag.Level))
	{
		if (R.IsBeginner())
		{
			++Beginner;
			const bool bShort = R.Level == EClimbLevel::Greggered ? FMath::IsWithinInclusive(R.Height(), 1200., 1700.) :
				R.Level == EClimbLevel::BirchSlab && R.Height() < 700.;
			TestTrue(R.Name, bShort && Starter.Lock(R).IsEmpty());
		}
		if (R.IsExpert()) ++Expert;
	}
	TestEqual(TEXT("Three Birch Slab and five Groggyred starter lines"), Beginner, 8);
	TestEqual(TEXT("Both big walls, two Håller lines, Virtual Reality and three Creek splitters"), Expert, 8);
	TestTrue(TEXT("The notes around the single route are outside the selection area"),
		FRouteBook::RowAt({200, 190}, 1, 0) == INDEX_NONE &&
		FRouteBook::RowAt({200, 355}, 1, INDEX_NONE) == 0 &&
		FRouteBook::RowAt({200, 530}, 1, 0) == INDEX_NONE);
	FRouteBook Guide;
	FClimbMotion Motion;
	FClimbInput Input[2];
	Protection::FGearMat Mat;
	Mat.Place(Protection::FGearMat::Approach);
	Motion.Origin = Mat.Frame.TransformPosition({-73., -90., -78.});
	const FQuat Look = FRotator(0., -75., 0.).Quaternion();
	const FVector Cover = FRouteBook::OnStand().TransformPosition({-3., 0., 0.});
	TestFalse(TEXT("Standing at the guide leaves the legs clear of the rack"), Mat.Blocks(Motion.Origin));
	TestTrue(TEXT("The cover is within reach from beside the mat"),
		(Cover - Motion.Origin - FVector(0., 0., 163.)).Size() < 70. && !Mat.Over(Cover));

	bool bAvailable = true;
	auto Frame = [&](float Axis = 0.f, bool bAccept = false, bool bBack = false, bool bShortcut = false)
	{
		return Guide.Update(Motion.Origin + FVector(0., 0., 163.), Look, Motion, Input,
			bAvailable, bAccept, bBack, Axis, 1.f / 72.f, bShortcut);
	};
	auto Reach = [&](int32 Hand, double Z)
	{
		Input[Hand].Rotation = Look;
		Input[Hand].Palm = Guide.Book.Pose.TransformPosition({-2., 0., Z}) - Motion.Origin
			- Look.RotateVector(FClimbingHand::PointingTip(Hand == 0));
	};
	auto Settle = [&](float Axis = 0.f, bool bAccept = false)
	{
		for (int32 J = 0; J < 40; ++J)
			if (Frame(Axis, bAccept) != INDEX_NONE) return false;
		return Guide.IsOpen() && Guide.Book.Open == 1.f;
	};

	Guide.Show(EClimbLevel::Hallinden, 2, 0, true);
	for (const auto& Piece : Mat.Samples)
		TestFalse(TEXT("Racking from the mat cannot pick up the book"), Guide.Book.InReach(Piece.GetLocation()));
	int32 Picked = 0;
	for (const auto& Crag : Destinations)
	{
		const auto Level = Crag.Level;
		const auto Routes = ClimbRoutes::For(Level);
		for (int32 I = 0; I < Routes.Num(); ++I)
		{
			Guide.Show(Level, INDEX_NONE, 1u << I, true);
			const int32 Hand = Picked % 2;
			Input[Hand] = {Cover - Motion.Origin, 0.f, true};
			Input[1 - Hand] = {};
			Frame();
			if (Hand) Input[Hand].Squeeze = 1.f;
			else Input[Hand].Trigger = 1.f;
			if (!TestTrue(TEXT("Either hand lifts the guide without confirming a line"), Settle())) return false;
			TestTrue(TEXT("A fresh page has one row per line and retains its ticks"),
				Guide.Spread.Rows.Num() == Routes.Num() && Guide.Spread.Completed == (1u << I));
			// Aim at the printed rows using their physical heights in cm.
			const double Centre = 88. + (I + .5) * 535. / Routes.Num();
			Reach(Hand, (350. - Centre) * FTopoBook::CmPerPixel);
			TestTrue(TEXT("Holding the pickup control previews without choosing"),
				Frame() == INDEX_NONE && Guide.Spread.Selection == I && Guide.IsPointing(Hand) && Guide.Spread.bHighlight);
			Input[Hand].Trigger = Input[Hand].Squeeze = 0.f;
			Frame();
			if (Hand) Input[Hand].Trigger = 1.f;
			else Input[Hand].Squeeze = 1.f;
			TestEqual(FString::Printf(TEXT("Selecting %s returns its local route"), Routes[I].Name), Frame(), I);
			TestFalse(TEXT("A route row starts at the base"), Guide.Resume());
			++Picked;
		}
	}
	TestEqual(TEXT("All routes are reachable with the controllers"), Picked, 37);

	const auto Creek = ClimbRoutes::For(EClimbLevel::IndianCreek);
	if (!TestEqual(TEXT("Two towers flank five single pitches"), Creek.Num(), 7)) return false;
	Starter.Owned[Protection::NutCount] = 2;
	Starter.Rope = 1;
	Starter.Best[Creek[0].Id] = FCareer::EResult::Go;
	Starter.Best[Creek[6].Id] = FCareer::EResult::Onsight;
	Guide.Show(EClimbLevel::IndianCreek, 6, 0x41u, true, INDEX_NONE, INDEX_NONE, &Starter);
	TestTrue(TEXT("The guide maps high save IDs to their own local rows and preserves the 33 m lock"),
		Guide.Spread.Selection == 6 && Guide.Spread.Completed == 0x41u &&
		Guide.Spread.Rows[0].Result == FCareer::EResult::Go &&
		Guide.Spread.Rows[6].Result == FCareer::EResult::Onsight &&
		Guide.Spread.Rows[6].Lock.IsEmpty() && !Guide.Spread.Rows[5].Lock.IsEmpty());

	Guide.Show(EClimbLevel::BirchSlab, 2, 0, true);
	Input[0] = {Cover - Motion.Origin, 0.f, true};
	Input[1] = {};
	Frame();
	bAvailable = false;
	Input[0].Trigger = 1.f;
	Frame(0.f, true);
	bAvailable = true;
	Frame();
	TestFalse(TEXT("A pickup begun while carrying gear is not queued"), Guide.IsOpen());
	Input[0].Trigger = 0.f;
	Frame();
	Input[0].Trigger = 1.f;
	if (!TestTrue(TEXT("The next free trigger opens the guide"), Settle())) return false;
	Reach(0, 3.5);
	Input[0].Trigger = .3f;
	Frame();
	Input[0].Trigger = .8f;
	TestEqual(TEXT("A partial release cannot confirm"), Frame(), INDEX_NONE);
	Input[0].bTracked = false;
	Frame();
	Input[0].bTracked = true;
	TestEqual(TEXT("A trigger held across tracking loss cannot confirm"), Frame(), INDEX_NONE);
	Frame(-1.f);
	Frame(-1.f);
	Frame();
	TestEqual(TEXT("The stick moves once and a resting hand does not take focus back"), Guide.Spread.Selection, 2);
	Input[0].Trigger = 0.f;
	Reach(0, 10.);
	Frame();
	Input[0].Trigger = 1.f;
	TestEqual(TEXT("The header is not a route"), Frame(), INDEX_NONE);
	Frame(0.f, true, true);
	for (int32 J = 0; J < 30; ++J) Frame();
	TestTrue(TEXT("Cancel wins and the closed book returns to the stand"),
		!Guide.IsOpen() && Guide.Book.Pose.Equals(FRouteBook::OnStand()) && !Guide.Resume());

	Input[0] = {Cover - Motion.Origin, 0.f, true, Look};
	Frame();
	Input[0].Squeeze = 1.f;
	if (!TestTrue(TEXT("Grip reopens the guide"), Settle())) return false;
	Input[0].Squeeze = 0.f;
	Input[0].Palm = Guide.Book.Pose.TransformPosition(FTopoBook::CloseCentre) - Motion.Origin
		- Look.RotateVector(FClimbingHand::PointingTip(true));
	Frame();
	TestTrue(TEXT("The X has its own target below the spread"), Guide.IsPointing(0) &&
		Guide.Hands[0].bOnClose && !Guide.Spread.bHighlight);
	Input[0].Squeeze = 1.f;
	TestEqual(TEXT("Grabbing the X never selects a route"), Frame(), INDEX_NONE);
	for (int32 J = 0; J < 30; ++J) Frame();
	TestTrue(TEXT("X puts the book back on the stand"), !Guide.IsOpen() && Guide.Book.Pose.Equals(Guide.Book.Home));

	Input[0] = {};
	Motion.Origin = FVanMenu::Approach;
	Frame(0.f, false, false, true);
	if (!TestTrue(TEXT("Summon a guide with no hands"), Settle())) return false;
	const FVector Away = -Look.GetAxisX();
	Motion.Origin += Away * 45.;
	for (int32 J = 0; J < 180; ++J) Frame();
	TestTrue(TEXT("A small step with hands down leaves the guide open"), Guide.Book.IsReady());
	Motion.Origin += Away * 40.;
	for (int32 J = 0; J < 72; ++J) Frame();
	TestTrue(TEXT("Walking away puts a summoned guide back"), !Guide.IsOpen() && Guide.Book.Pose.Equals(Guide.Book.Home));
	Motion.Origin = FVanMenu::Approach;
	Guide.Show(EClimbLevel::ElCapitan, 0, 3, true, 6, 18);
	Frame();
	Frame(-1.f, true);
	if (!TestTrue(TEXT("A opens the guide from the approach with no hand over the cover"),
		Settle(-1.f, true) && Guide.Spread.Selection == 0)) return false;
	Frame();
	Frame(-1.f);
	Frame();
	TestTrue(TEXT("The Snout has its own continuation"),
		Guide.Spread.Rows[Guide.Spread.Selection].Belay == 6 && Frame(0.f, true) == 0 && Guide.Resume());

	Guide.Show(EClimbLevel::Freerider, 1, 0, false, 6, 18);
	Motion.Origin = FVector(-80., 610., 0.);
	Motion.bOnLedge = true;
	Frame(0.f, false, false, true);
	TestTrue(TEXT("Summon brings the distant guide to a ledge"), Settle() && Guide.Spread.bReadOnly &&
		FVector::Dist(Guide.Book.Pose.GetLocation(), Motion.Origin + FVector(0.,0.,163.)) < 65.);
	TestTrue(TEXT("A ledge preview cannot change routes"), Frame(0.f,true) == INDEX_NONE && Guide.IsOpen());
	Frame(0.f,false,false,true);
	for (int32 J=0; J<40; ++J) Frame();
	TestFalse(TEXT("The shortcut puts the guide back"), Guide.IsOpen());
	Motion.bOnLedge = false;
	Motion.Hands[0].Grip = EClimbGrip::HandJam;
	bAvailable = false;
	Frame(0.f,false,false,true);
	TestTrue(TEXT("Read while hanging on one hand"), Settle() && Guide.Spread.bReadOnly);
	Frame(0.f,false,true);
	for (int32 J=0; J<40; ++J) Frame();
	Motion.Hands[0].Grip = EClimbGrip::Free;
	bAvailable = true;
	Frame(0.f, false, false, true);
	if (!TestTrue(TEXT("The desktop shortcut works from a distant start and preserves the active line"),
		Settle() && Guide.Spread.Selection == 2)) return false;
	Frame(-1.f);
	Frame();
	TestTrue(TEXT("The second line resumes at its own last pitch"),
		Guide.Spread.Rows[Guide.Spread.Selection].Belay == 18 && Frame(0.f, true) == 1 && Guide.Resume());
	Guide.Show(EClimbLevel::ElCapitan, 0, 0, false, -2, ElCap::PitchCount - 1);
	TestEqual(TEXT("Invalid checkpoints expose no continue actions"), Guide.Spread.Rows.Num(), 2);
	for (int32 Required : {0, 2, 3})
	{
		Guide.Show(EClimbLevel::BirchTutorial, Required, (1u << Required) - 1, false);
		Frame(0.f, false, false, true);
		if (!TestTrue(TEXT("The lesson opens to its exact route"), Settle() &&
			Guide.Spread.Selection == Required && Guide.Spread.Rows.Num() == 4)) return false;
		Frame(-1.f);
		Frame();
		TestTrue(TEXT("Another route can be inspected but cannot skip the lesson"),
			Guide.Spread.Selection != Required && Frame(0.f, true) == INDEX_NONE);
		Frame(1.f);
		Frame();
		TestEqual(TEXT("Only the required route starts"), Frame(0.f, true), Required);
	}
	return true;
}
#endif
