#include "ProtectionRack.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "RackTestKit.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/AutomationTest.h"
#include "ProceduralMeshComponent.h"

namespace
{
constexpr int32 BlueNut = 4;
constexpr int32 GoldNut = 8;
constexpr int32 SmallCam = Protection::NutCount;
constexpr int32 PurpleCam = SmallCam + 2;
constexpr int32 RedCam = SmallCam + 4;
constexpr int32 BlueCam = SmallCam + 6;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FProtectionLoadoutTest, "TradDadVR.Climbing.Protection.MixedRack",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FProtectionLoadoutTest::RunTest(const FString& Parameters)
{
	using namespace Protection;
	FRack Gear(FLoadout{});
	FLoadout& Kit = Gear.Loadout;
	for (int32 Side : {0, 1})
	{
		const int32 One = Kit.Add(RedCam, Side), Two = Kit.Add(RedCam, Side);
		const int32 Nut = Kit.Add(GoldNut, Side), Micro = Kit.Add(21, Side);
		const int32 Wide = Kit.Add(20, Side);
		auto Point = [&](int32 J) { return Gear.Slot(J, FVector::ZeroVector).GetLocation(); };
		TestTrue(TEXT("Width, then copy number orders both families on either hip"),
			Point(Micro).X > Point(Nut).X && Point(Nut).X > Point(One).X && Point(One).X > Point(Two).X &&
			Point(Two).X > Point(Wide).X && (Side ? Point(Nut).Y > 22. : Point(Nut).Y < -22.));
		TestTrue(TEXT("Picker skips duplicate sizes and searches both loops"),
			Gear.Neighbour(Micro, 1) == 0 && Gear.Loadout[Gear.Neighbour(One, 1)].Size == 20);
		const double Back = Point(Wide).X;
		Gear.Pieces[One].Seat();
		TestTrue(TEXT("Loop contracts and the second copy is available"),
			Point(Wide).X > Back && Gear.Neighbour(Micro, 1) == (Side ? 0 : Two));
		const double Short = Point(Wide).X;
		Kit.Remove(Nut);
		TestTrue(TEXT("Three pieces use the four-piece loop"), Point(Wide).X == Short &&
			FRack::LoopPoint(Side, 4, 1.) == FRack::LoopPoint(Side, 0, 1.));
		Gear.Reset(false);
		for (int32 I = 4; I < FLoadout::Limit; ++I) TestTrue(TEXT("Room up to thirteen copies"), Kit.Add(BlueNut, Side) != INDEX_NONE);
		TestTrue(TEXT("Each side has a hard limit"), Kit.Count(Side) == FLoadout::Limit && Kit.Add(RedCam, Side) == INDEX_NONE);
	}
	TestFalse(TEXT("Transfer cannot overfill"), Kit.Move(0, 1));
	Kit.Remove(15);
	TestTrue(TEXT("Transfer keeps the same copy"), Kit.Move(0, 1) && Kit[0].Size == RedCam && Kit[0].Side == 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGearMatTest, "TradDadVR.Climbing.Protection.GearMat",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FGearMatTest::RunTest(const FString& Parameters)
{
	using namespace Protection;
	UWorld* World = nullptr;
	for (const auto& Context : GEngine->GetWorldContexts())
		if (Context.WorldType == EWorldType::Game) World = Context.World();
	if (!TestNotNull(TEXT("Run in game world"), World)) return false;
	TActorIterator<AClimbingCrag> Wall(World);
	if (!TestTrue(TEXT("Wall spawned"), bool(Wall))) return false;
	FRack Gear(FLoadout{});
	auto& Mat = Gear.Mat;
	Mat.Place(FGearMat::Approach);
	for (int32 J = 0; J < Mat.Samples.Num(); ++J)
		TestEqual(TEXT("Each sample can be taken by its cable"),
			Mat.Nearest(Mat.Samples[J].TransformPosition({0., 0., -7.})), J);
	FClimbMotion Motion;
	Motion.Origin = Mat.Frame.TransformPosition({-54., 0., -Mat.Frame.GetLocation().Z});
	TestTrue(TEXT("Walk to the near edge and around the far side of the boulder"),
		!Mat.Blocks(Motion.Origin) && Mat.Blocks(Mat.Frame.TransformPosition({0., 0., -15.})) &&
		!Mat.Blocks(Mat.Frame.TransformPosition({62., 0., -15.})));
	Motion.BodyRotation = Mat.Frame.GetRotation();
	const FVector Head(0., 0., 163.), Eye = Motion.Origin + Head;
	auto Red = [&]() { return Mat.Samples[RedCam].GetLocation(); };
	const FVector Left = Eye + Motion.BodyRotation.RotateVector({4., -24., -55.});
	const FVector Right = Eye + Motion.BodyRotation.RotateVector({4., 24., -55.});
	auto Step = [&](FVector A, FVector B, float Squeeze, bool bTracked = true)
	{
		FClimbInput Input[2];
		for (int32 I : {0, 1})
			Input[I] = {(I ? B : A) - Motion.Origin - FVector(2.4, 0., -3.1), Squeeze, bTracked};
		Gear.Read(Motion, Head, Input);
		Motion.Step(**Wall, Input, Head, 1.f / 90.f);
		Gear.Update(Motion, Head, Input, **Wall, 1.f / 90.f);
	};
	Mat.Owned.SetNumZeroed(Catalogue().Num());
	Mat.Owned[RedCam] = 1;
	Mat.Available = Mat.Owned;
	Mat.Place(FGearMat::Approach);
	Step(Red(), Red(), 1.f);
	TestTrue(TEXT("Last owned cam reserved by one hand"), Gear.Hands[0].Supply == RedCam &&
		Gear.Hands[1].Supply == INDEX_NONE && Mat.Nearest(Red()) == INDEX_NONE);
	Step(Left, Right, 0.f);
	TestTrue(TEXT("Racked cam unavailable"), Mat.Nearest(Red()) == INDEX_NONE);
	Step(Gear.Slot(0, Eye, Motion.BodyRotation).GetLocation(), Eye, 1.f);
	Step(Red(), Eye, 0.f);
	TestEqual(TEXT("Returned cam available again"), Mat.Nearest(Red()), RedCam);
	Mat.Owned.Reset();
	Mat.Available.Reset();
	Mat.Place(FGearMat::Approach);
	Step(Red(), Red(), 1.f);
	Step(Left, Right, 0.f, false);
	TestTrue(TEXT("Both hands can take the same size and keep it through tracking loss"),
		Gear.Hands[0].Supply == RedCam && Gear.Hands[1].Supply == RedCam);
	Step(Left, Right, 0.f);
	auto& Kit = Gear.Loadout;
	TestTrue(TEXT("Release over each hip creates independent copies"),
		Kit[0].Size == RedCam && Kit[0].Side == 0 && Kit[1].Size == RedCam && Kit[1].Side == 1);
	Step(Gear.Slot(0, Eye, Motion.BodyRotation).GetLocation(), Eye, 1.f);
	Step(Right, Eye, 0.f);
	TestTrue(TEXT("Cross-body release changes the assigned side"), Kit.Count(1) == 2 && Kit.Count(0) == 0);
	Step(Gear.Slot(1, Eye, Motion.BodyRotation).GetLocation(), Eye, 1.f);
	Step(Red(), Eye, 0.f);
	TestTrue(TEXT("Return to mat frees just one slot"), Kit.Count(1) == 1 && Kit[1].Size == INDEX_NONE);
	for (int32 J = 0; J < FLoadout::Limit - 2; ++J) Kit.Add(GoldNut, 1);
	Step(Red(), Red(), 1.f);
	Step(Right, Right, 0.f);
	TestTrue(TEXT("Simultaneous releases cannot exceed thirteen"), Kit.Count(1) == FLoadout::Limit && Mat.FullSide == 1 &&
		!Gear.Hands[0].IsCarrying() && !Gear.Hands[1].IsCarrying());
	Step(Red(), Eye, 1.f);
	Step(Eye, Eye, 0.f);
	TestTrue(TEXT("Missed supply returns without granting gear"), Kit.Count(0) == 0 && Kit.Count(1) == FLoadout::Limit);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGearPileTest, "TradDadVR.Climbing.Protection.GearPile",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FGearPileTest::RunTest(const FString& Parameters)
{
	using namespace Protection;
	FGearMat Mat;
	Mat.Owned.SetNumZeroed(Catalogue().Num());
	Mat.Owned[RedCam] = 2;
	Mat.Available = Mat.Owned;
	Mat.Place(FGearMat::Approach);
	if (!TestEqual(TEXT("Duplicate purchases are physical copies"), Mat.Layers.Num(), 2)) return false;
	const int32 Lower = Mat.Layers[0], Upper = Mat.Layers[1];
	// Stack two heads. Their stems point different ways and the lower
	// one can be pulled out by its exposed loop.
	Mat.Loose[Lower].Head = Mat.Loose[Upper].Head = FVector2D::ZeroVector;
	Mat.Loose[Lower].Along = {0.,1.};
	Mat.Loose[Upper].Along = {1.,0.};
	Mat.Settle(true);
	const auto Before = Mat.Samples[Upper];
	TestEqual(TEXT("Exposed cable targets the buried copy"), Mat.Nearest(Mat.Samples[Lower].TransformPosition(FQuickdraw::Eye)), Lower);
	TestEqual(TEXT("Supply identifies the correct size"), Mat.Take(Lower), RedCam);
	TestTrue(TEXT("Only one copy left"), Mat.Layers.Num() == 1 && Mat.Available[RedCam] == 1);
	Mat.Animate(.025f);
	TestTrue(TEXT("Pulling the cable lifts the supported piece"), Mat.Samples[Upper].GetLocation().Z > Before.GetLocation().Z);
	Mat.Animate(.5f);
	TestTrue(TEXT("The upper cam falls back onto the mat"), Mat.Samples[Upper].GetLocation().Z < Before.GetLocation().Z - 1.);
	const auto Final = Mat.Samples[Upper];
	Mat.Animate(.5f);
	TestTrue(TEXT("Settled gear sleeps"), Mat.Samples[Upper].Equals(Final));
	Mat.Drop(RedCam);
	Mat.Animate(.5f);
	TestEqual(TEXT("One return restores exactly two copies"), Mat.Layers.Num(), 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FProtectionFitTest, "TradDadVR.Climbing.Protection.Contacts",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FProtectionFitTest::RunTest(const FString& Parameters)
{
	using namespace Protection;
	const FClimbCrack& Crack = FClimbCrack::Nearest(0.);
	const FSize& Cam = Catalogue()[RedCam];
	TestEqual(TEXT("Eleven nuts and twelve cams"), Catalogue().Num(), 23);
	auto At = [&](double Z, double D, double Offset = 0., double Pitch = -25.)
	{
		return FTransform(FRotator(Pitch, 0., 0.), Crack.Point(Z) + FVector(D, Offset, 0.));
	};
	const FTransform Head = At(165., 5.);
	const FFit Fit = Evaluate(Crack, Cam, Head, 0.);
	TestTrue(TEXT("Even lobes behind the bevel, aligned with the fall"), Fit.Grade() == EGrade::Perfect);
	TestFalse(TEXT("Holding the trigger leaves clearance"), Evaluate(Crack, Cam, Head, 1.).bSeated);
	TestFalse(TEXT("Undersized does not bridge"), Evaluate(Crack, Catalogue()[PurpleCam], Head, 0.).bSeated);
	TestFalse(TEXT("Oversized does not fit"), Evaluate(Crack, Catalogue()[BlueCam], Head, 0.).bSeated);
	TestFalse(TEXT("Air has no bearing surfaces"), Evaluate(Crack, Cam, At(165., -1.), 0.).bSeated);
	TestFalse(TEXT("Cannot place through the back"), Evaluate(Crack, Cam, At(165., 28.), 0.).bSeated);
	TestFalse(TEXT("A closed portion of the seam rejects gear"), Evaluate(Crack, Cam, At(1490., 5.), 0.).bSeated);
	TestTrue(TEXT("Edge exposure costs depth"), Evaluate(Crack, Cam, At(165., 2.8), 0.).Depth < Fit.Depth);
	TestTrue(TEXT("Deep burial costs access"), Evaluate(Crack, Cam, At(165., 15.), 0.).Depth < Fit.Depth);
	TestTrue(TEXT("Stem across the fall line costs alignment"), Evaluate(Crack, Cam, At(165., 6., 0., 34.), 0.).Alignment < .3);
	const FFit Uneven = Evaluate(Crack, Cam, At(165., 5., .21), 0.);
	TestTrue(TEXT("Off-centre hardware has independent stops"), Uneven.bSeated &&
		Uneven.Pull[1] > Uneven.Pull[0] + .25 && Uneven.Contact < Fit.Contact);
	for (double Offset : {-.21, .21})
	{
		const FTransform Start = At(165., 5., Offset);
		FTransform Released = Start;
		OpenCam(Crack, Cam, Released, .4, 1.);
		TestTrue(TEXT("Squeezing never moves the axle"), Released.Equals(Start));
		const FFit Stops = Evaluate(Crack, Cam, Start, 0.);
		const double Mid = FMath::Max(Stops.Pull[0], Stops.Pull[1]) - .08;
		OpenCam(Crack, Cam, Released, 1., Mid);
		const FVector Travel = Released.GetLocation() - Start.GetLocation();
		TestTrue(TEXT("First contact pushes toward the free side during release"),
			Travel.Y * Offset < 0. && FMath::Abs(Travel.Y) < FMath::Abs(Offset) &&
			Travel.X == 0. && Travel.Z == 0. && Released.GetRotation().Equals(Start.GetRotation()) &&
			!Evaluate(Crack, Cam, Released, Mid).bSeated);
		OpenCam(Crack, Cam, Released, Mid, 0.);
		const FFit Balanced = Evaluate(Crack, Cam, Released, 0.);
		TestTrue(TEXT("Opposing faces stop the axle with more even lobe loading"),
			Balanced.bSeated && Balanced.Contact > Stops.Contact);
		FTransform Fast = Start;
		OpenCam(Crack, Cam, Fast, 1., 0.);
		TestTrue(TEXT("Quick and progressive releases reach the same contacts"), Released.Equals(Fast, .006));
		FTransform Air = At(165., -7., Offset);
		OpenCam(Crack, Cam, Air, 1., 0.);
		TestTrue(TEXT("No spring correction outside the crack"), Air.Equals(At(165., -7., Offset)));
	}
	for (int32 I = 0; I < 4; ++I)
	{
		double Closest = 100.;
		for (int32 J = 0; J <= FSize::ArcSteps; ++J)
		for (double Edge : {-Cam.HalfPlate(), Cam.HalfPlate()})
		{
			FVector Local = FLobe(Cam, I, Uneven.Pull[I]).Point(J);
			Local.X += Edge;
			const FVector P = At(165., 5., .21).TransformPosition(Local);
			const FVector2D Slot = Crack.Section(P.X, P.Z);
			Closest = FMath::Min3(Closest, P.Y - Slot.X, Slot.Y - P.Y);
		}
		TestTrue(TEXT("Rendered curve stops against its face"), Closest >= -.001 && Closest < .012);
	}
	TestTrue(TEXT("A wider pod leaves less expansion range"),
		Evaluate(Crack, Cam, At(182., 5.), 0.).Grade() == EGrade::Okay);
	const FFit Tipped = Evaluate(Crack, Cam, At(188., 5.), 0.);
	TestTrue(TEXT("A tipped-out cam can touch but rates bad"), Tipped.bSeated && Tipped.Grade() == EGrade::Bad);
	FFit Closed;
	for (double& Pull : Closed.Pull) Pull = 1.;
	// Deep green and red placements can turn partway, then bind. A
	// retracted cam should be able to leave by the same path it entered.
	for (int32 Id : {PurpleCam + 1, RedCam})
	for (FVector Axis : {FVector::UpVector, FVector::ForwardVector})
	{
		const FSize& Type = Catalogue()[Id];
		const double Z = Id == RedCam ? 158. : 142.;
		const FTransform Inside = At(Z, 9.);
		FTransform Withdraw = At(Z, -12.);
		if (!TestTrue(TEXT("Deep placement is reachable and seated"),
			Slide(Crack, Type, Closed, Withdraw, Inside) && Evaluate(Crack, Type, Inside, 0.).bSeated)) return false;
		FTransform Out = At(Z, -12.);
		Out.SetRotation(FQuat(Axis, 1.3) * Out.GetRotation());
		for (int32 K = 1; K <= 12; ++K)
		{
			FTransform Target;
			Target.Blend(Inside, Out, K / 12.);
			MoveHeld(Crack, Type, Closed, Withdraw, Target, false);
			TestTrue(TEXT("Every withdrawal step respects the rock"), FitsInHand(Crack, Type, Withdraw, 1.));
		}
		TestTrue(TEXT("The head clears the lip and catches up to the wrist"), Withdraw.Equals(Out, .01));
	}
	FTransform Small = At(165., -5., .4);
	const FTransform Loose = At(165., 5., .4);
	TestTrue(TEXT("Loose gear preserves the hand pose"), Slide(Crack, Catalogue()[SmallCam], Closed, Small, Loose) && Small.Equals(Loose));
	FTransform Large = At(165., -9.);
	TestFalse(TEXT("A fast insertion cannot push an oversized head through the lip"),
		Slide(Crack, Catalogue()[BlueCam], Closed, Large, Head));
	TestTrue(TEXT("The large piece stops at the mouth"), Large.GetLocation().X < 1.);
	TestFalse(TEXT("A nut cannot stick in an open pod"), Evaluate(Crack, Catalogue()[GoldNut], Head, 0.).bSeated);
	FTransform Sideways = At(144., -4.);
	Sideways.ConcatenateRotation(FQuat(FVector::UpVector, UE_DOUBLE_HALF_PI));
	FTransform Inside = Sideways;
	Inside.SetLocation(At(144., 5.).GetLocation());
	TestFalse(TEXT("The wider taper of the same nut cannot enter that opening"),
		Slide(Crack, Catalogue()[GoldNut], {}, Sideways, Inside));

	// A blue nut on the second taper near each training constriction.
	// A small amount of extra wrist turn used to leave a single corner
	// of the unchamfered collision box touching, grading these red.
	for (double Z : {132., 456.})
	for (double Extra : {10., 14.})
	{
		FPiece Wide;
		Wide.Head = At(Z, 4., 0., -15.);
		Wide.Head.ConcatenateRotation(FQuat(FVector::UpVector, FMath::DegreesToRadians(90. + Extra)));
		Wide.Location = ELocation::Sliding;
		for (int32 Frame = 0; Frame < 30 && Wide.Location == ELocation::Sliding; ++Frame)
			Wide.Fall(Catalogue()[BlueNut], Crack, 1.f / 90.f);
		TestTrue(TEXT("A turned nut bears on both real faces and earns yellow or green"),
			Wide.Location == ELocation::Placed && (Wide.Fit.Grade() == EGrade::Okay || Wide.Fit.Grade() == EGrade::Good));
		TestTrue(TEXT("Pulling the same nut out past the lip loses the seat"),
			!Evaluate(Crack, Catalogue()[BlueNut], At(Z, -3.), 0.).bSeated);
	}

	for (float Rate : {30.f, 90.f, 144.f})
	{
		FPiece Nut;
		Nut.Location = ELocation::InHand;
		Nut.Head = At(144., 5.);
		const FSize& Size = Catalogue()[GoldNut];
		Nut.Fit = Evaluate(Crack, Size, Nut.Head, 0.);
		Nut.Release(Size, Crack);
		TestTrue(TEXT("Releasing a loose nut starts motion"), Nut.Location == ELocation::Sliding);
		for (int32 Frame = 0; Frame < 40 && Nut.Location == ELocation::Sliding; ++Frame)
		{
			const double Before = Nut.Head.GetLocation().Z;
			Nut.Fall(Size, Crack, 1.f / Rate);
			TestTrue(TEXT("Gravity never pulls the nut upward"), Nut.Head.GetLocation().Z <= Before);
		}
		TestTrue(TEXT("Gravity finds the same constriction at every frame rate"),
			Nut.Location == ELocation::Placed && FMath::Abs(Nut.Head.GetLocation().Z - 137.72) < .04 &&
			Nut.Fit.Grade() == EGrade::Good);
	}
	TestTrue(TEXT("White perfect"), Flash(EGrade::Perfect, .5f) == FLinearColor::White);
	TestTrue(TEXT("Green good"), Flash(EGrade::Good, .5f).G == 1.f && Flash(EGrade::Good, .5f).R < .1f);
	TestTrue(TEXT("Yellow okay"), Flash(EGrade::Okay, .5f).G >= .8f && Flash(EGrade::Okay, .5f).R == 1.f);
	TestTrue(TEXT("Red bad"), Flash(EGrade::Bad, .5f).R == 1.f && Flash(EGrade::Bad, .5f).G < .1f);
	TestTrue(TEXT("Half-second fade"), FlashSeconds == .5f && Flash(EGrade::Perfect, .25f).R == .5f &&
		Flash(EGrade::Good, 0.f) == FLinearColor::Transparent);
	FPiece Miss;
	Miss.Head = Head;
	Miss.Location = ELocation::InHand;
	Miss.Release(Catalogue()[SmallCam], Crack);
	TestTrue(TEXT("No contact gives red without leaving a floating placement"),
		Miss.Location == ELocation::Dropped && Miss.Fit.Grade() == EGrade::Bad);
	for (int32 I = 0; I < 50; ++I)
	{
		Miss.FlashTime -= 1.f / 90.f;
		Miss.Fall(Catalogue()[SmallCam], Crack, 1.f / 90.f);
	}
	TestTrue(TEXT("Miss returns to rack"), Miss.Location == ELocation::Rack);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHairlinePlacementTest, "TradDadVR.Climbing.Protection.Hairlines",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FHairlinePlacementTest::RunTest(const FString& Parameters)
{
	using namespace Protection;
	for (EClimbLevel Level : {EClimbLevel::Hallinden, EClimbLevel::BirchSlab, EClimbLevel::RavensEdge})
	{
		int32 Seats = 0;
		for (const FClimbCrack& Crack : FClimbCrack::All(Level))
		for (const auto& Run : Crack.Hairlines)
		{
			const double Z = Crack.BaseZ + .5 * (Run.Start + Run.Finish) + 6.;
			const FVector P = Crack.Point(Z) + FVector(5., 0., 0.);
			const FVector2D Gap = Crack.Section(P.X, Z);
			TestTrue(TEXT("No finger fits behind the bevel"), Gap.Y - Gap.X < 1.3);
			TestTrue(TEXT("Hairline is a selectable opening"), &FClimbCrack::NearestAt(P, Level) == &Crack);
			TestFalse(TEXT("Too small for a fully retracted cam"),
				FitsInHand(Crack, Catalogue()[SmallCam], FTransform(P), 1.));
			const int32 Before = Seats;
			for (int32 J : {0, 1, 2})
			{
				FPiece Nut;
				Nut.Head = FTransform(FRotator(-25., 0., 0.), P);
				if (!FitsInHand(Crack, Catalogue()[J], Nut.Head, 0.)) continue;
				Nut.Location = ELocation::InHand;
				Nut.Release(Catalogue()[J], Crack);
				for (int32 Step = 0; Step < 30 && Nut.Location == ELocation::Sliding; ++Step)
					Nut.Fall(Catalogue()[J], Crack, 1.f / 90.f);
				if (Nut.Location != ELocation::Placed) continue;
				TestTrue(TEXT("A small nut wedges below its release"), Nut.Head.GetLocation().Z < Z && Nut.Fit.bSeated);
				++Seats;
				break;
			}
			TestTrue(FString::Printf(TEXT("Small nut seats at %.0f cm on level %d"), Z, int32(Level)), Seats > Before);
		}
		TestTrue(TEXT("Multiple small nuts can seat on each crag"), Seats >= 2);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCrossPlacementTest, "TradDadVR.Climbing.Protection.Horizontal",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FCrossPlacementTest::RunTest(const FString& Parameters)
{
	using namespace Protection;
	UWorld* World = nullptr;
	for (const FWorldContext& Context : GEngine->GetWorldContexts())
		if (Context.WorldType == EWorldType::Game) World = Context.World();
	if (!TestNotNull(TEXT("Run in game world"), World)) return false;
	TActorIterator<AClimbingCrag> Wall(World);
	if (!TestTrue(TEXT("Wall spawned"), bool(Wall))) return false;

	const auto& Cam = Catalogue()[PurpleCam];
	int32 Seats = 0;
	for (double Y = -62.; Y <= 62.; Y += 2.)
	{
		const FClimbCrack* Joint = nullptr;
		for (double Z = 280.; Z < 320. && !Joint; Z += 4.) Joint = Wall->CrossCrack({0., Y, Z});
		if (!Joint) continue;
		const double U = Y - Joint->Y;
		FVector P = Joint->Point(U);
		P.X += 4.5;
		const FVector2D Gap = Joint->Section(P.X, U);
		P.Y = .5 * (Gap.X + Gap.Y);
		const FVector Axle = Joint->Point(U - 1.) - Joint->Point(U + 1.);
		const FQuat Orientation = FRotationMatrix::MakeFromZX(FVector::ForwardVector, Axle).ToQuat();
		const FTransform Aim = FTransform(Orientation, P) * Joint->Frame();
		FFit Folded;
		for (double& Pull : Folded.Pull) Pull = 1.;
		FTransform Head = Aim;
		Head.AddToTranslation(FVector(-13., 0., 0.));
		FTransform Big = Head;
		if (!Slide(*Joint, Cam, Folded, Head, Aim)) continue;
		OpenCam(*Joint, Cam, Head, 1., 0.);
		const FFit Fit = Evaluate(*Joint, Cam, Head, 0.);
		if (!Fit.bSeated) continue;
		++Seats;
		TestTrue(TEXT("The chosen slot is also found by the rack"), &Wall->CrackAt(Head.GetLocation()) == Joint);
		TestFalse(TEXT("An oversized folded head stops at the lip"), Slide(*Joint, Catalogue()[BlueCam], Folded, Big, Aim));
		TestTrue(TEXT("Stem leading out over the shelf aligns with the pull"), Fit.Alignment > .9);
		if (Seats != 1) continue;

		// Follow the real hand and trigger path from outside the lip.
		FRack Gear(TestRackKit());
		FClimbMotion Motion;
		const FVector Eye(0., 0., 163.);
		Motion.Origin = Aim.GetLocation() - Eye - FVector(50., 0., 0.);
		const FQuat Basis = Aim.GetRotation() * FRotator(25., 0., 0.).Quaternion();
		const FQuat R = FRotationMatrix::MakeFromXZ(Basis.GetAxisX(), Basis.GetAxisY()).ToQuat();
		auto Step = [&](double X, float Trigger, float Grip)
		{
			FClimbInput Samples[2] = {};
			const FVector Palm = Aim.GetLocation() + FVector(X, 0., 0.) - FRack::Tool(FTransform(R), 1).GetLocation();
			Samples[1] = {Palm - Motion.Origin, Grip, true, R};
			Samples[1].Trigger = Trigger;
			Gear.Read(Motion, Eye, Samples, PurpleCam);
			Motion.Step(**Wall, Samples, Eye, 1.f / 90.f);
			Gear.Update(Motion, Eye, Samples, **Wall, 1.f / 90.f);
		};
		Step(-14., 1.f, 1.f);
		Step(0., 1.f, 1.f);
		Step(0., 0.f, 1.f);
		Step(0., 0.f, 0.f);
		const FPiece& Placed = Gear.Pieces[PurpleCam];
		TestTrue(TEXT("The real trigger seats and releases a horizontal piece at the hand"),
			Placed.Location == ELocation::Placed && Placed.Head.Equals(Head, .01));
	}
	TestTrue(TEXT("Purple cam seats across the central cross joint"), Seats >= 8);
	// Search the low right-hand relief between recorded lines. The
	// same rock folds move in depth when the cliff is resurveyed.
	const FSize& Size = Catalogue()[PurpleCam + 1];
	FFit Closed;
	for (double& Pull : Closed.Pull) Pull = 1.;
	FTransform Target, Green;
	auto FindGroove = [&]() -> const FClimbCrack*
	{
		for (double Y = 140.; Y <= 525.; Y += 2.)
		for (double Z = 81.; Z < 155.; Z += 6.)
		{
			const FVector Probe(Wall->FaceDepth({0., Y, Z}), Y, Z);
			const auto* Slot = Wall->CrossCrack(Probe);
			if (!Slot) continue;
			const double Along = Y - Slot->Y;
			FVector Center = Slot->Point(Along);
			Center.X += 1.5;
			const FVector2D Space = Slot->Section(Center.X, Along);
			Center.Y = .5 * (Space.X + Space.Y);
			const FQuat Turn = FRotationMatrix::MakeFromZX(FVector::ForwardVector,
				Slot->Point(Along - 1.) - Slot->Point(Along + 1.)).ToQuat();
			Target = FTransform(Turn, Center) * Slot->Frame();
			Green = Target;
			Green.AddToTranslation(FVector(-12., 0., 0.));
			if (!Slide(*Slot, Size, Closed, Green, Target)) continue;
			OpenCam(*Slot, Size, Green, 1., 0.);
			if (Evaluate(*Slot, Size, Green, 0.).bSeated) return Slot;
		}
		return nullptr;
	};
	const FClimbCrack* Groove = FindGroove();
	if (!TestNotNull(TEXT("An unmarked groove admits the folded green cam and stops all four lobes"), Groove)) return false;
	AddInfo(FString::Printf(TEXT("Testing removal at %s"), *Green.GetLocation().ToString()));

	// Grip a sideways stem below a jam and roll the wrist while pulling.
	// The shape may have to clear the narrow lip before it can turn.
	FRack Gear(TestRackKit());
	FClimbMotion Motion;
	const FVector Eye(0., 0., 163.);
	const FVector Bar = Green.TransformPosition(FVector(0., 0., -8.));
	Motion.Origin = FVector(Bar.X - 50., Bar.Y, 0.);
	FPiece& Placed = Gear.Pieces[PurpleCam + 1];
	Placed.Head = Green;
	Placed.Fit = Evaluate(*Groove, Size, Green, 0.);
	Placed.Seat();
	auto PullStem = [&](double Out, double TurnDegrees, float Trigger)
	{
		const FQuat R = FRotator(0., 0., 90. + TurnDegrees).Quaternion();
		const FVector Grip = Bar - FVector(Out, 0., 0.);
		const FVector Offset = R.RotateVector(FVector(2.4, 0., -3.1));
		FClimbInput Samples[2] = {};
		Samples[1] = {Grip - Offset - Motion.Origin, 1.f, true, R, Offset, Trigger};
		Gear.Read(Motion, Eye, Samples);
		Motion.Step(**Wall, Samples, Eye, 1.f / 90.f);
		Gear.Update(Motion, Eye, Samples, **Wall, 1.f / 90.f);
	};
	PullStem(0., 0., 0.f);
	PullStem(0., 30., 0.f);
	TestTrue(TEXT("Turning about the controller alone leaves a held green cam seated"),
		Placed.Hand == 1 && Placed.Location == ELocation::Placed);
	for (int32 J = 1; J <= 14; ++J) PullStem(J, 60., .2f);
	TestTrue(TEXT("A twisting withdrawal clears the horizontal groove"),
		Placed.Location == ELocation::InHand && Placed.Head.GetLocation().Equals(Green.GetLocation() - FVector(14., 0., 0.), .05));
	for (double Pull : Placed.Fit.Pull)
		TestTrue(TEXT("Each lobe follows the index trigger again in air"), FMath::IsNearlyEqual(Pull, .2, .001));

	// Thread a nut through the wide end of the break, then walk it
	// across to the neck. A direct approach to the same seat is too big.
	const FClimbCrack* Pod = Wall->CrossCrack({0., -64., 200.});
	if (!TestNotNull(TEXT("Low horizontal pocket"), Pod)) return false;
	auto AlongPocket = [&](double Y, double D)
	{
		const double U = Y - Pod->Y;
		FVector P = Pod->Point(U);
		P.X += D;
		const FVector2D Gap = Pod->Section(P.X, U);
		P.Y = .5 * (Gap.X + Gap.Y);
		const FQuat Q = FRotationMatrix::MakeFromZX(FVector::ForwardVector,
			Pod->Point(U - 1.) - Pod->Point(U + 1.)).ToQuat();
		return FTransform(Q, P) * Pod->Frame();
	};
	int32 Nuts = 0;
	for (int32 J : {8, 9, 10})
	for (double D : {4., 5., 6., 7.})
	{
		const FSize& Nut = Catalogue()[J];
		FPiece Piece;
		Piece.Head = AlongPocket(-64., -5.);
		Piece.Location = ELocation::InHand;
		if (!Slide(*Pod, Nut, Piece.Fit, Piece.Head, AlongPocket(-64., D))) continue;
		for (double Y = -63.; Y < -26.; Y += 1.)
		{
			if (!Slide(*Pod, Nut, Piece.Fit, Piece.Head, AlongPocket(Y, D))) break;
		}
		Piece.Fit = Evaluate(*Pod, Nut, Piece.Head, 0.);
		Piece.Release(Nut, *Pod);
		for (int32 K = 0; K < 24 && Piece.Location == ELocation::Sliding; ++K)
			Piece.Fall(Nut, *Pod, 1.f / 90.f);
		if (Piece.Location == ELocation::Placed && Piece.Head.GetLocation().Y > -56.) ++Nuts;
	}
	TestTrue(TEXT("A nut seats under outward pull after entering from a wider pocket"), Nuts > 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHarnessPickupTest, "TradDadVR.Climbing.Protection.HarnessPickup",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FHarnessPickupTest::RunTest(const FString& Parameters)
{
	using namespace Protection;
	UWorld* World = nullptr;
	for (const FWorldContext& Context : GEngine->GetWorldContexts())
		if (Context.WorldType == EWorldType::Game) World = Context.World();
	if (!TestNotNull(TEXT("Run in game world"), World)) return false;
	TActorIterator<AClimbingCrag> Wall(World);
	if (!TestTrue(TEXT("Wall spawned"), bool(Wall))) return false;
	const FVector Eye(0., 0., 163.);
	const FClimbCrack& Crack = FClimbCrack::Nearest(0.);
	// High on Lindhallen the main seam dies out. The nearest open crack
	// is on a different buttress, metres in front of this stance.
	for (int32 I : {0, 1})
	for (int32 Id : {GoldNut, RedCam})
	{
		const double Side = I ? 1. : -1.;
		FClimbMotion Motion;
		Motion.Origin = Crack.Point(5096.) - Eye;
		Motion.Origin.X = FMath::Min(Motion.Origin.X, Wall->FaceDepth(Motion.Origin + Eye)) - 48.;
		FClimbAnchor& Support = Motion.Hands[1-I];
		Support.Grip = EClimbGrip::Ledge;
		Support.LastGrip = FVector(48., -20. * Side, 153.);
		Support.Contact.Point = Motion.Origin + Support.LastGrip;
		Support.BeginPull(Motion.Origin.Z, -10.);
		FLoadout Kit;
		const int32 J = Kit.Add(Id, I);
		const int32 Larger = Kit.Add(Id + 1, 1-I);
		FRack Gear(Kit);
		const FQuat R = FRotator(0., 0., 90. * Side).Quaternion();
		const FTransform Tip = FRack::Tool(FTransform(R), I);
		const FVector Slot = Gear.Slot(J, Motion.Origin + Eye).GetLocation();
		const FVector Pick = Slot - 4. * FVector::UpVector + Tip.GetUnitAxis(EAxis::Z) * 10.5;
		auto Step = [&](const FVector& Aim, bool bTracked = true, float Axis = 0.f)
		{
			FClimbInput Input[2] = {};
			Input[1-I] = {Support.LastGrip, 1.f, true};
			Input[I] = {Aim - Tip.GetLocation() - Motion.Origin, 1.f, bTracked, R};
			Input[I].SizeAxis = Axis;
			Gear.Read(Motion, Eye, Input);
			Motion.Step(**Wall, Input, Eye, 1.f / 90.f);
			Gear.Update(Motion, Eye, Input, **Wall, 1.f / 90.f);
		};
		auto Follows = [&](int32 Index, const FVector& Aim)
		{
			const FPiece& Piece = Gear.Pieces[Index];
			return Support.IsHolding() && Gear.Hands[I].Held == Index && Piece.Hand == I &&
				Piece.Location == ELocation::InHand && Piece.Head.Equals(FTransform(Tip.GetRotation(), Aim), .01) &&
				Motion.Hands[I].PalmWorld.Equals(FTransform(R, Aim - Tip.GetLocation()), .01);
		};
		Step(Pick);
		TestTrue(TEXT("The loose piece starts at the tracked hip above the ledges"), Follows(J, Pick));
		const FVector Inspect = Motion.Origin + Eye + FVector(22., 8. * Side, -3.);
		for (int32 K = 1; K <= 12; ++K) Step(FMath::Lerp(Pick, Inspect, K / 12.));
		TestTrue(TEXT("The hand and gear reach eye level without releasing"), Follows(J, Inspect));
		const FVector Clear = Inspect + FVector(-4., 7. * Side, 3.);
		Step(Inspect, false);
		Step(Clear);
		TestTrue(TEXT("Both follow the first valid pose with the grip still held"), Follows(J, Clear));
		Step(Clear, true, 1.f);
		TestTrue(TEXT("An unrelated crack cannot veto a size change in air"), Follows(Larger, Clear));
		const FVector Press(Wall->RockFront(Clear) + 4., Clear.Y, Clear.Z);
		Step(Press);
		const FPiece& Stopped = Gear.Pieces[Larger];
		TestTrue(TEXT("The actual face stops the hand and gear together"), Stopped.bTouching &&
			Stopped.Head.GetLocation().X < Press.X && Follows(Larger, Stopped.Head.GetLocation()));
		Step(Clear);
		TestTrue(TEXT("Withdrawing from bare rock immediately frees the hand"), Follows(Larger, Clear));
	}
	for (int32 I : {0, 1})
	for (int32 Id : {GoldNut, RedCam})
	{
		// Side-on next to the wall, the compact hip loop overlaps the face.
		FClimbMotion Motion;
		const double Side = I ? 1. : -1.;
		Motion.Origin = FVector(-22., 24. * Side, 0.);
		Motion.BodyRotation = FRotator(0., -70. * Side, 0.).Quaternion();
		FLoadout Kit;
		const int32 J = Kit.Add(Id, I);
		FRack Gear(Kit);
		const FVector Slot = Gear.Slot(J, Motion.Origin + Eye, Motion.BodyRotation).GetLocation();
		const FQuat R = FRotator(0., 0., 90. * Side).Quaternion();
		const FVector Tip = FRack::Tool(FTransform(R), I).GetLocation();
		auto Step = [&](const FVector& Aim, float Trigger)
		{
			FClimbInput Input[2] = {};
			Input[I] = {Aim - Tip - Motion.Origin, 1.f, true, R};
			Input[I].Trigger = Trigger;
			Gear.Read(Motion, Eye, Input);
			Motion.Step(**Wall, Input, Eye, 1.f / 90.f);
			Gear.Update(Motion, Eye, Input, **Wall, 1.f / 90.f);
		};
		const FVector Pick = Slot - 4. * FVector::UpVector + FRack::Tool(FTransform(R), I).GetUnitAxis(EAxis::Z) * 10.5;
		Step(Pick, 0.f);
		if (!TestTrue(TEXT("Grip the compact stem on the turned hip"), Gear.Hands[I].Held == J)) return false;
		const FPiece& Piece = Gear.Pieces[J];
		const FVector Clear = Pick - FVector(29., 0., 0.);
		for (int32 K = 1; K <= 10; ++K) Step(FMath::Lerp(Pick, Clear, K * .1), .35f);
		TestTrue(TEXT("Hand and full-size piece leave the overlapping loop together"),
			Piece.Head.GetLocation().Equals(Clear, .01) && Motion.Hands[I].PalmWorld.GetLocation().Equals(Clear - Tip, .01));
		const FVector Target = Crack.Point(Id == RedCam ? 165. : 144.) + FVector(5., 0., 0.);
		Step(Target - FVector(17., 0., 0.), 1.f);
		Step(Target, 1.f);
		TestTrue(TEXT("A piece from either hip can enter the wall"), Piece.Head.GetLocation().Equals(Target, .1));
		if (Id == RedCam)
		{
			Step(Target, 0.f);
			TestTrue(TEXT("Normal cam contacts resume after pickup"), Piece.Location == ELocation::Placed);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FProtectionHandsTest, "TradDadVR.Climbing.Protection.Hands",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FProtectionHandsTest::RunTest(const FString& Parameters)
{
	using namespace Protection;
	UWorld* World = nullptr;
	for (const FWorldContext& Context : GEngine->GetWorldContexts())
		if (Context.WorldType == EWorldType::Game) World = Context.World();
	if (!TestNotNull(TEXT("Run in game world"), World)) return false;
	TActorIterator<AClimbingCrag> Wall(World);
	if (!TestTrue(TEXT("Wall spawned"), bool(Wall))) return false;
	const FVector Eye(0., 0., 163.);
	const FClimbCrack& Crack = FClimbCrack::Nearest(0.);
	constexpr float Dt = 1.f / 90.f;
	AActor* Probe = World->SpawnActor<AActor>();
	auto* Root = NewObject<USceneComponent>(Probe);
	Probe->SetRootComponent(Root);
	Root->RegisterComponent();
	FModel Model;
	Model.Initialize(Probe, LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_Protection.M_Protection")));
	FPiece Preview;
	Preview.Location = ELocation::InHand;
	Model.Draw(Catalogue()[RedCam], Preview, false, true);
	const auto* Mesh = Model.Mesh->GetProcMeshSection(0);
	const int32 Vertices = Mesh->ProcVertexBuffer.Num();
	TestTrue(TEXT("The preclipped draw extends below the stem"), Mesh->SectionLocalBox.Min.Z < -38.);
	const FVector Open = Mesh->ProcVertexBuffer[0].Position;
	Preview.Trigger = .7f;
	Preview.FlashTime = .5f;
	Model.Draw(Catalogue()[RedCam], Preview, false, true);
	TestTrue(TEXT("Trigger rotates lobe geometry without rebuilding topology"),
		Mesh->ProcVertexBuffer.Num() == Vertices && !Mesh->ProcVertexBuffer[0].Position.Equals(Open));
	FLinearColor Color;
	TestTrue(TEXT("The mesh uses the flash parameter on its own material"),
		Model.Mesh->GetMaterial(0) == Model.Material.Get() &&
		Model.Material->GetVectorParameterValue(FMaterialParameterInfo(TEXT("Flash")), Color) &&
		Color == Flash(EGrade::Bad, .5f));
	FRack Picker(TestRackKit());
	auto* Camper = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_Camper.M_Camper"));
	Picker.Initialize(Probe, LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_Protection.M_Protection")),
		LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_GearPreview.M_GearPreview")), Camper);
	for (const FModel* Part : {&Picker.Mat.Table, &Picker.Mat.Cloth})
	{
		if (!TestTrue(TEXT("The table and mat use the camper finish"), Camper && Part->Material.IsValid() &&
			Part->Material->GetMaterial() == Camper->GetMaterial())) return false;
		const auto* Section = Part->Mesh.IsValid() ? Part->Mesh->GetProcMeshSection(0) : nullptr;
		if (!TestNotNull(TEXT("The table and mat have uploaded geometry"), Section)) return false;
		const auto& Board = Section->ProcVertexBuffer;
		TestTrue(TEXT("The grain and weave have local texture coordinates"), Board.ContainsByPredicate(
			[](const FProcMeshVertex& V) { return !V.UV0.IsNearlyZero() && V.Color.A > 210; }));
	}
	FPiece& Held = Picker.Pieces[RedCam];
	Picker.Hands[0].Held = RedCam;
	Picker.Hands[0].bGripping = true;
	Held.Location = ELocation::InHand;
	Held.Hand = 0;
	Held.Head = FTransform(FRotator(-25., 0., 0.), FVector(-20., -7., 155.));
	const FTransform FirstPose = Held.Head;
	FClimbInput BrowseInput;
	BrowseInput.bTracked = true;
	auto Tilt = [&](int32 I, float Axis)
	{
		BrowseInput.SizeAxis = Axis;
		Picker.Browse(I, BrowseInput, **Wall, Dt);
		Picker.DrawPicker(I, FVector(-50., 0., 163.));
	};
	Tilt(1, 1.f);
	TestTrue(TEXT("The empty hand cannot shuffle the occupied one"), Picker.Hands[0].Held == RedCam);
	Tilt(0, .35f);
	TestTrue(TEXT("A nudge previews both directions without exchanging gear"), Picker.Hands[0].Held == RedCam &&
		Picker.Previews[0][0].Mesh->IsVisible() && Picker.Previews[0][2].Mesh->IsVisible() &&
		Picker.Previews[0][0].PreviewIndex == RedCam - 1 && Picker.Previews[0][2].PreviewIndex == RedCam + 1 &&
		Picker.Previews[0][0].Mesh->GetComponentLocation().Y < FirstPose.GetLocation().Y &&
		Picker.Previews[0][2].Mesh->GetComponentLocation().Y > FirstPose.GetLocation().Y);
	Picker.Pieces[RedCam + 1].Location = ELocation::Placed;
	Picker.Pieces[RedCam + 2].Location = ELocation::InHand;
	Picker.Pieces[RedCam + 2].Hand = 1;
	Picker.Pieces[RedCam + 2].Head = FTransform(FRotator(-25., 0., 0.), FVector(-20., 7., 155.));
	Picker.Hands[1].Held = RedCam + 2;
	Picker.Hands[1].bGripping = true;
	BrowseInput.Trigger = .67f;
	Tilt(0, 1.f);
	TestTrue(TEXT("Exchange skips occupied sizes and keeps the pose and analog trigger"),
		Picker.Hands[0].Held == RedCam + 3 && Held.Location == ELocation::Rack &&
		Picker.Pieces[RedCam + 3].Head.Equals(FirstPose) && Picker.Pieces[RedCam + 3].Trigger == .67f);
	for (int32 K = 0; K < 15; ++K) Tilt(0, 1.f);
	TestEqual(TEXT("One flick is one step"), Picker.Hands[0].Held, RedCam + 3);
	for (int32 K = 0; K < 30; ++K) Tilt(0, 1.f);
	TestEqual(TEXT("Holding repeats after a delay"), Picker.Hands[0].Held, RedCam + 4);
	Tilt(1, -1.f);
	TestTrue(TEXT("Right-hand stick moves only its own cam"), Picker.Hands[1].Held == RedCam &&
		Picker.Hands[0].Held == RedCam + 4);
	for (int32 K = 0; K < 85; ++K) Tilt(1, 0.f);
	TestFalse(TEXT("Previews fade and hide when the stick rests"), Picker.Previews[1][0].Mesh->IsVisible());
	Held.Location = ELocation::Placed;
	Tilt(1, -1.f);
	TestTrue(TEXT("A seated piece is locked even before grip release"), Picker.Hands[1].Held == RedCam);
	Picker.HideHeld();
	TestFalse(TEXT("Menu hides the picker"), Picker.Previews[0][0].Mesh->IsVisible());
	Picker.Reset(false);
	TestEqual(TEXT("Do not switch from the smallest cam to a nut"), Picker.Neighbour(SmallCam, -1), INDEX_NONE);
	TestEqual(TEXT("Do not switch from the largest nut to a cam"), Picker.Neighbour(SmallCam - 1, 1), INDEX_NONE);
	Picker.Pieces[GoldNut].Hand = 0;
	Picker.Pieces[GoldNut].Location = ELocation::InHand;
	Picker.Pieces[GoldNut].Head = FTransform(FRotator(-25., 0., 0.), Crack.Point(141.) + FVector(5., 0., 0.));
	Picker.Hands[0].Held = GoldNut;
	Picker.Hands[0].bGripping = true;
	Tilt(0, 1.f);
	TestEqual(TEXT("Cannot grow an oversized nut into rock"), Picker.Hands[0].Held, GoldNut);
	Picker.Pieces[GoldNut].Head = FirstPose;
	Tilt(0, 0.f);
	Tilt(0, 1.f);
	TestTrue(TEXT("A nut changes to the next nut once clear of the wall"),
		Picker.Hands[0].Held == GoldNut + 1 && !Catalogue()[Picker.Hands[0].Held].bCam);
	Probe->Destroy();
	for (int32 I : {0, 1})
	{
		FClimbMotion Motion;
		FRack Gear(TestRackKit());
		const FQuat R = FRotator(0., 0., I ? 90. : -90.).Quaternion();
		const FVector Tip = FRack::Tool(FTransform(R), I).GetLocation();
		const FVector Target = Crack.Point(165.) + FVector(5., .04, 0.);
		auto Pickup = [&](int32 Index)
		{
			// Aim the gripping fingers at the middle of the compact stem.
			return Gear.Slot(Index, Motion.Origin + Eye).GetLocation() +
				FRack::Tool(FTransform(R), I).GetUnitAxis(EAxis::Z) * 10.5 - FVector::UpVector * 4.;
		};
		const FVector Start = Pickup(RedCam);
		const FPiece& Piece = Gear.Pieces[RedCam];
		int32 CamHits = 0, NutHits = 0, Clips = 0, Retracts = 0;
		auto Step = [&](const FVector& Aim, float Grip, float Trigger, bool Tracked = true, double Yaw = 0.)
		{
			FClimbInput Samples[2] = {};
			Samples[I] = {Aim - Tip - Motion.Origin, Grip, Tracked, R};
			if (Yaw != 0.) Samples[I].Rotation = FRotator(0., Yaw, 0.).Quaternion() * R;
			Samples[I].Trigger = Trigger;
			Samples[1-I] = {{8., 20., 132.}, 0.f, true};
			Samples[1-I].Trigger = .84f;
			Gear.Read(Motion, Eye, Samples);
			Motion.Step(**Wall, Samples, Eye, Dt);
			Gear.Update(Motion, Eye, Samples, **Wall, Dt);
			for (const FGearSound& Sound : Gear.Sounds)
			{
				CamHits += Sound.Type == EGearSound::CamContact;
				NutHits += Sound.Type == EGearSound::NutContact;
				Clips += Sound.Type == EGearSound::Clip;
				Retracts += Sound.Type == EGearSound::Retract;
			}
		};
		const FVector Jump(-9., 4., 7.);
		auto Regrab = [&](int32 Id, const FVector& Aim)
		{
			FPiece& Placed = Gear.Pieces[Id];
			Placed.bClipped = true;
			const FTransform Head = Placed.Head;
			Step(Aim, 1.f, 0.f);
			const FTransform Palm = Motion.Hands[I].PalmWorld;
			auto StillHeld = [&]()
			{
				return Gear.Hands[I].Held == Id && Placed.Hand == I && Placed.bClipped &&
					Placed.Location == ELocation::Placed && Placed.Head.Equals(Head, .001) &&
					Motion.Hands[I].PalmWorld.Equals(Palm, .001);
			};
			Step(Aim, 0.f, 0.f, false);
			Step(Aim + Jump, 1.f, 0.f, true, 35.);
			Step(Aim + Jump, 1.f, 0.f, true, 35.);
			TestTrue(TEXT("A recovered controller keeps the grip and clip planted"), StillHeld());
			Step(Aim + Jump, 0.f, 0.f, true, 35.);
			TestTrue(TEXT("Releasing after recovery leaves the clip in place"), Placed.Hand == INDEX_NONE &&
				Placed.bClipped && Placed.Location == ELocation::Placed && Placed.Head.Equals(Head, .001));

			Step(Aim, 1.f, 0.f);
			Motion.bRebaseGrips = true; // menu resume or tracking-space reset
			Step(Aim + Jump, 1.f, 0.f);
			Step(Aim + Jump, 1.f, 0.f);
			TestTrue(TEXT("Resuming in a new space keeps the same pickup pose"), StillHeld());
		};
		Step(Start, 1.f, .32f);
		if (!TestTrue(TEXT("Grip picks a single cam off the waist"), Gear.Hands[I].Held == RedCam)) return false;
		for (double Pull : Piece.Fit.Pull)
			TestTrue(TEXT("Only that hand's analog trigger affects the lobes"), FMath::IsNearlyEqual(Pull, .32, .001));
		Step(Start, 0.f, 0.f, false);
		TestTrue(TEXT("Lost tracking does not release gear"), Gear.Hands[I].Held == RedCam);
		Step(Target - FVector(14., 0., 0.), 1.f, 1.f);
		TestTrue(TEXT("One continuous trigger pull in air makes only a retraction sound"),
			Retracts == 1 && CamHits == 0 && Clips == 0);
		Step(Target, 1.f, 1.f);
		TestTrue(TEXT("Holding the trigger allows insertion"), Piece.Head.GetLocation().Equals(Target, .001) &&
			Piece.Location == ELocation::InHand && !Motion.Hands[I].IsHolding());
		Step(Target, 1.f, .12f);
		const FVector Rest = Piece.Head.GetLocation();
		TestTrue(TEXT("Easing the trigger sets the cam at first contact"), Piece.Location == ELocation::Placed &&
			FMath::IsNearlyEqual(Rest.X, Target.X) && FMath::IsNearlyEqual(Rest.Z, Target.Z) &&
			FMath::Abs(Rest.Y - Target.Y) < .12 && Piece.FlashTime == FlashSeconds);
		Step(Target + FVector(0., 1., 0.), 1.f, 0.f);
		Motion.bRebaseGrips = true;
		Step(Target + Jump, 1.f, 0.f);
		Step(Target + Jump - 2. * FVector::ForwardVector, 1.f, 0.f);
		TestTrue(TEXT("Resuming during placement does not arm a grip-only withdrawal"),
			Piece.Location == ELocation::Placed && !Piece.CamGrab.IsSet());
		Step(Target, 0.f, 0.f);
		TestTrue(TEXT("The cam stays fixed through grip release"), Piece.Hand == INDEX_NONE &&
			Piece.Location == ELocation::Placed && Piece.Head.GetLocation().Equals(Rest, .001));
		for (int32 Frame = 0; Frame < 46; ++Frame) Step(Target, 0.f, 0.f);
		TestTrue(TEXT("Cam contact and clip each fire once through seating, release and idle"),
			CamHits == 1 && Clips == 1 && Retracts == 1);
		TestTrue(TEXT("Placement flash fades even if the palm remains near the piece"), Piece.FlashTime == 0.f);
		Gear.Reset(true);
		TestTrue(TEXT("A ledge preserves placed gear"), Piece.Location == ELocation::Placed);
		Regrab(RedCam, Target);
		if (I == 0) Step(Target + Jump, 1.f, 1.f);
		else Step(Target + Jump - 2. * FVector::ForwardVector, 1.f, 0.f);
		TestTrue(TEXT("A deliberate trigger or pull still retracts the cam after resume"),
			Piece.Hand == I && Piece.Location == ELocation::InHand && Piece.bClipped);
		Step(Start + Jump, 1.f, 1.f);
		Step(Start + Jump, 0.f, 1.f);
		TestTrue(TEXT("Releasing outside returns the piece"), Piece.Location == ELocation::Rack && !Motion.Hands[I].IsHolding());
		Gear.Reset(false);
		TestTrue(TEXT("Respawn resets the rack"), Gear.Hands[I].Held == INDEX_NONE && !Gear.Hands[I].bWaitForRelease);

		const FPiece& Nut = Gear.Pieces[GoldNut];
		const FVector NutTarget = Crack.Point(144.) + FVector(5., 0., 0.);
		const FVector Outside = NutTarget - FVector(14., 0., 0.);
		Step(Pickup(GoldNut), 1.f, 0.f);
		if (!TestTrue(TEXT("Grip picks a nut off the waist"), Gear.Hands[I].Held == GoldNut)) return false;
		Step(Outside, 1.f, 0.f);
		Step(NutTarget, 1.f, 0.f);
		Step(NutTarget, 0.f, 0.f);
		TestTrue(TEXT("Releasing the grip starts a slide"), Nut.Location == ELocation::Sliding);
		TestEqual(TEXT("A sliding nut has not clipped yet"), Clips, 1);
		for (int32 Frame = 0; Frame < 20; ++Frame) Step(NutTarget, 0.f, 0.f);
		const FVector Seat = Nut.Head.GetLocation();
		TestTrue(TEXT("Nut settles below release and flashes"), Nut.Location == ELocation::Placed &&
			Seat.Z < NutTarget.Z && Nut.FlashTime > 0.f);
		TestTrue(TEXT("The nut sounds on stone and clips once when it stops"), NutHits == 1 && Clips == 2);
		Regrab(GoldNut, Seat);
		Step(NutTarget + Jump, 1.f, 0.f);
		TestTrue(TEXT("Lifting from the new pickup pose frees the nut"),
			Nut.Hand == I && Nut.Location == ELocation::InHand && Nut.bClipped);
		Step(Outside + Jump, 1.f, 0.f);
		Step(Outside + Jump, 0.f, 0.f);
		TestTrue(TEXT("Cleaned nut returns to its slot"), Nut.Location == ELocation::Rack);
		TestEqual(TEXT("Cleaning and re-racking never clip"), Clips, 2);

		// Repeatedly press the same nut against rock well outside the slot.
		Step(Pickup(GoldNut), 1.f, 0.f);
		const FVector Solid = NutTarget + FVector(0., 22., 0.);
		for (int32 Frame = 0; Frame < 40; ++Frame) Step(Solid, 1.f, 0.f);
		TestTrue(TEXT("Sustained rock contact makes one tap without a placement"),
			NutHits == 2 && Clips == 2 && Nut.Location == ELocation::InHand);
	}
	return true;
}
#endif
