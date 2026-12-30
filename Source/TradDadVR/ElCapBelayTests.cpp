#include "ClimbRope.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "ElCapTestRoutes.h"
#include "RackTestKit.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_COMPLEX_AUTOMATION_TEST(FElCapBelayTest, "TradDadVR.Climbing.ElCapitan.Belays",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

void FElCapBelayTest::GetTests(TArray<FString>& Names, TArray<FString>& Commands) const
{
	ElCap::TestRoutes(Names, Commands);
}

bool FElCapBelayTest::RunTest(const FString& Parameters)
{
	const EClimbLevel Route = ElCap::TestRoute(Parameters);
	AClimbingCrag* Wall = nullptr;
	for (const auto& Context : GEngine->GetWorldContexts())
	{
		if (Context.WorldType != EWorldType::Game) continue;
		TActorIterator<AClimbingCrag> It(Context.World());
		if (It) { Wall = *It; break; }
	}
	if (!TestNotNull(TEXT("In game wall"), Wall)) return false;
	const EClimbLevel Original = Wall->GetClimbLevel();
	ON_SCOPE_EXIT { Wall->SetClimbLevel(Original); };
	Wall->SetClimbLevel(Route);

	FClimbMotion Motion;
	FClimbRope Rope;
	Protection::FRack Rack{TestRackKit()};
	const FVector Head(0., 0., 163.);
	constexpr float Dt = 1.f / 90.f;
	// Drive the same grab and clip path as the pawn. Releasing at the knot
	// between attempts also exercises the grip latch after a successful clip.
	auto Step = [&](int32 Hand, const FVector& Grip, float Squeeze)
	{
		FClimbInput Input[2];
		Input[Hand] = {Grip - Motion.Origin - FClimbingHand::RopeCentre, Squeeze, true};
		if (!Motion.IsFalling())
		{
			Rack.Read(Motion, Head, Input);
			Rope.Read(Motion, Rack, Head, Input);
		}
		const auto Next = Motion.Step(*Wall, Input, Head, Dt, &Rope);
		Rack.Update(Motion, Head, Input, *Wall, Dt);
		Rope.Update(Motion, Rack, *Wall, Head, Input, Dt);
		Wall->UpdateDetail(Motion.Origin.Z + Head.Z);
		return Next;
	};
	auto Clip = [&](int32 I, int32 Side)
	{
		const FVector Tie = Rope.Tie(Motion.Origin + Head);
		Step(Side, Tie, 0.f);
		Step(Side, Tie, 1.f);
		Step(Side, Rope.Stations[I].Draw(Side).Gate(), 1.f);
	};

	const auto Ledges = ClimbLedges::For(Wall->GetClimbLevel());
	if (!TestEqual(TEXT("Nineteen intermediate stances"), Ledges.Num(), 19)) return false;
	// Begin one reach below the lip. Require a real grip on the rendered
	// granite and a controller pull before the mantle can take over.
	auto Mantle = [&](int32 I)
	{
		const bool bSummit = I == Ledges.Num();
		const float Z = bSummit ? ElCap::Height : Ledges[I];
		Wall->UpdateDetail(Z);
		const FVector Centre = Wall->CrackPoint(Z);
		for (int32 Side : {0, 1})
		for (int32 Offset = 14; Offset <= 38; ++Offset)
		{
			const double Y = Centre.Y + (Side ? Offset : -Offset);
			const FVector Lip = bSummit ? Wall->RimAt(Y) : FVector(Centre.X, Y, Z);
			FClimbMotion Trial;
			Trial.Origin = Centre - Head - FVector(50., 0., 0.);
			FClimbInput Input[2];
			Input[Side] = {Lip - FVector(4., 0., 5.) - Trial.Origin, 1.f, true, FRotator(70., 0., 0.).Quaternion()};
			if (Trial.Step(*Wall, Input, Head, Dt) != EClimbTransition::None ||
				Trial.Hands[Side].Grip != EClimbGrip::Ledge) continue;
			EClimbTransition Result = EClimbTransition::None;
			for (int32 J = 0; J < 40 && Result == EClimbTransition::None; ++J)
			{
				Input[Side].Palm.Z -= 1.;
				Result = Trial.Step(*Wall, Input, Head, Dt);
			}
			if (Result != (bSummit ? EClimbTransition::TopOut : EClimbTransition::Stand)) continue;
			Motion = Trial;
			Rope.Update(Motion, Rack, *Wall, Head, Input, Dt);
			Motion.BeginMantle(bSummit);
			for (int32 J = 0; Motion.IsMantling() && J < 180; ++J)
				Motion.Step(*Wall, Input, Head, Dt, &Rope);
			Wall->UpdateDetail(Motion.Origin.Z + Head.Z);
			return Motion.CanWalk() && (bSummit ? Motion.bOnTop && FMath::Abs(Motion.Origin.Z - Z) < 1. :
				Motion.bOnLedge && Motion.Origin.Equals(Wall->StandingBase(I), .01));
		}
		return false;
	};
	for (int32 I = 0; I < Ledges.Num(); ++I)
	{
		const float Z = Ledges[I];
		const FString Label = FString::Printf(TEXT("Captain Rock at %.0f m"), Z * .01);
		// Leave both clipped and unclipped gear on the preceding pitch.
		for (int32 J : {4, 15})
		{
			auto& Piece = Rack.Pieces[J];
			Piece.Head = FTransform(Wall->CrackPoint(Z - 100.f - J * 8.f));
			Piece.Seat();
		}
		Rack.Pieces[15].bClipped = true;
		Rope.Clips.Insert(15, 0);
		if (!TestTrue(Label + TEXT(" has a grippable lip and a complete mantle"), Mantle(I))) return false;
		Motion.Walk(*Wall, Head, FVector(0., 8., 0.));
		const FVector Feet = Motion.Origin;
		Step(0, Rope.Tie(Feet + Head), 0.f);
		if (!TestTrue(Label + TEXT(" supports a step along the stance"),
			Motion.bOnLedge && Feet.Z == Z && FMath::IsNearlyEqual(Feet.Y - Motion.Landing.Y, 8., .01))) return false;
		const auto& Station = Rope.Stations[I];
		for (int32 Side : {0, 1})
		{
			const auto Draw = Station.Draw(Side);
			const FVector Shoulder = Feet + FVector(0., Side ? 18. : -18., 143.);
			FClimbContact Surface;
			if (!TestTrue(Label + TEXT(" has a reachable draw fixed to solid granite"),
				Wall->FindSloper(Station.Bolts[Side], Surface, true) && Surface.Point.Equals(Station.Bolts[Side], .01) &&
				FVector::Dist(Shoulder, Draw.Gate()) < 60. && Rope.Accessible(Draw, *Wall))) return false;
			for (double Down : {1., 4., 7., 13., 19., 23., 25.})
			for (double Offset : {-1.5, 0., 1.5})
			{
				const FVector P = Draw.Top + Offset * Draw.Side + Down * FVector::DownVector;
				if (!TestTrue(Label + TEXT(" leaves the whole draw clear of the face"), P.X + .46 < Wall->FaceDepth(P)))
					return false;
			}
		}
		const int32 First = I % 2;
		Clip(I, First);
		if (!TestTrue(Label + TEXT(" retains gear until both sides are clipped"),
			Rope.Belay == I - 1 && Rope.AnchorClip == Rope.FixedDraw(I, First) &&
			Rack.Pieces[15].bClipped && Rack.Pieces[4].Location == Protection::ELocation::Placed)) return false;
		Clip(I, First);
		if (!TestTrue(Label + TEXT(" rejects a repeated clip"), Rope.Belay == I - 1 && Rope.Hands[First].IsHolding()))
			return false;
		Step(First, Rope.Tie(Feet + Head), 0.f);
		Clip(I, 1 - First);
		if (!TestTrue(Label + TEXT(" starts a new pitch without moving the climber"),
			Rope.Belay == I && Rope.OnBelayDraw() && Rope.Clips.Num() == 1 && Rope.LeadLength < 70. &&
			Motion.Origin.Equals(Feet, .01) && Motion.CanWalk() && Rope.Spans[16].Nodes.IsEmpty() &&
			Rope.Spans[Rope.AnchorClip + 1].Nodes.Last().P.Equals(Station.Master(), .01))) return false;
		for (const auto& Piece : Rack.Pieces)
			if (!TestTrue(Label + TEXT(" returns the whole rack"),
				Piece.Location == Protection::ELocation::Rack && !Piece.bClipped)) return false;
	}

	const int32 High = Ledges.Num() - 1;
	const FVector Shelf = Motion.Landing;
	const FVector Basket = Rope.Anchor;
	for (bool bProtected : {false, true})
	{
		// A slack line to a piece above the feet should not prevent a
		// soft landing on a shelf crossed in the middle of a long frame.
		FClimbMotion Slip;
		Slip.Origin = Shelf + FVector(0., 0., 30.);
		FClimbRope Slack;
		Slack.AnchorClip = 15;
		Slack.Anchor = Shelf + FVector(45., 0., 120.);
		Slack.LeadLength = 150.;
		const FClimbInput Open[2] = {{{15., -10., 125.}, 0.f, true}, {}};
		const auto Hit = Slip.Step(*Wall, Open, Head, .75f, bProtected ? &Slack : nullptr);
		TestTrue(TEXT("A slip onto the high stance lands on its tread"),
			Hit == EClimbTransition::Stand && Slip.Landing.Equals(Shelf, .01) && Slip.Origin.Z == Shelf.Z);
	}

	Rope = {};
	if (!TestTrue(TEXT("Reloading the last stance restores the outgoing draw immediately"),
		Rope.StartPitch(*Wall, High) && Rope.OnBelayDraw() && Rope.Anchor.Equals(Basket, .01) &&
		!Rope.StartPitch(*Wall, High + 1) && !Rope.StartPitch(*Wall, INDEX_NONE) && Rope.Belay == High)) return false;
	Motion.Origin.Z += 300.;
	EClimbTransition Next = EClimbTransition::None;
	for (int32 J = 0; J < 540 && Next == EClimbTransition::None; ++J)
		Next = Step(0, Rope.Tie(Motion.Origin + Head), 0.f);
	TestTrue(TEXT("A fall on pitch twenty is caught below its own stance"),
		Next == EClimbTransition::None && Rope.bHanging && Motion.Origin.Z < Shelf.Z &&
		Motion.Origin.Z > Shelf.Z - 500. && Rope.Velocity.Size() < 10.);

	// A climber who passes earlier stances off to one side can still
	// establish a new belay higher up without simulating 850 m of links.
	Motion.Stand();
	Rope.Reset(false);
	Clip(High, 0);
	TestTrue(TEXT("A long skipped run keeps bounded rope resolution"),
		Rope.AnchorClip == Rope.FixedDraw(High, 0) && Rope.Spans[Rope.AnchorClip + 1].Nodes.Num() <= 85);
	Clip(High, 1);
	TestTrue(TEXT("A later belay can recover the lead"), Rope.Belay == High && Rope.OnBelayDraw());
	TestTrue(TEXT("The final lip tops out at 900 m"), Mantle(Ledges.Num()));

	// Release on the actual line, with no piece between the leader and the
	// outgoing draw. Let the normal update pay out before the hands let go.
	auto Drop = [&](int32 Belay, double Rise)
	{
		Motion = FClimbMotion();
		Motion.Landing = Wall->StandingBase(Belay);
		Wall->UpdateDetail(Motion.Landing.Z + Head.Z);
		if (!TestTrue(TEXT("Rig the outgoing draw for a lead fall"), Rope.StartPitch(*Wall, Belay))) return false;
		Motion.Origin = Wall->CrackPoint(Motion.Landing.Z + Rise + Head.Z) - Head - FVector(48., 0., 0.);
		Wall->UpdateDetail(Motion.Origin.Z + Head.Z);
		auto Tick = [&](double Pull, float Squeeze)
		{
			return Step(0, Rope.Tie(Motion.Origin + Head) - FVector(0., 0., Pull), Squeeze);
		};
		Tick(0., 0.f);
		const double Paid = Rope.LeadLength;
		double Clearance = Motion.Origin.Z;
		EClimbTransition Result = EClimbTransition::None;
		for (int32 J = 0; J < 7 * 90 && Result == EClimbTransition::None; ++J)
		{
			Result = Tick(0., 0.f);
			Clearance = FMath::Min(Clearance, Motion.Origin.Z - Wall->GroundHeight(Motion.Origin + Head));
		}
		const FString Label = FString::Printf(TEXT("P%d rise %.0f cm, paid %.1f, loaded %.1f, min ground clearance %.1f, final %.1f, speed Z %.1f, hanging %d"),
			Belay + 2, Rise, Paid, Rope.LeadLength, Clearance, Motion.Origin.Z, Rope.Velocity.Z, Rope.bHanging);
		if (!TestTrue(Label, Result == EClimbTransition::None && Rope.bHanging && Rope.OnBelayDraw() &&
			!Motion.HasFooting() && Clearance > 0. && FMath::Abs(Rope.Velocity.Z) < 10. &&
			Paid > Rise - 50. && Motion.Origin.Z < Motion.Landing.Z - .85 * FMath::Min(Rise, Motion.Landing.Z))) return false;
		if (Rise < Motion.Landing.Z)
			TestTrue(TEXT("Ordinary runouts retain all paid rope"), FMath::IsNearlyEqual(Paid, Rope.LeadLength, .01));

		const double Caught = Motion.Origin.Z;
		for (int32 J = 0; J <= 28; ++J) Tick(J, 1.f);
		for (int32 J = 0; J < 90; ++J) Tick(0., 0.f);
		return TestTrue(Label + TEXT(" supports hauling after the catch"),
			Rope.bHanging && Motion.Origin.Z > Caught + 20. && !Rope.Hands[0].IsHolding());
	};
	// The longer runout on P2 tests the first belay's finite ground
	// clearance. The shorter one crosses several detail slices on P7.
	if (!Drop(0, 4900.) || !Drop(5, 950.)) return false;

	if (Route == EClimbLevel::Freerider)
	{
		// Sharing elevations must not let Slow Rider reuse a Snout anchor.
		Wall->UpdateDetail(ElCap::Belays[0] + Head.Z);
		if (!TestTrue(TEXT("Rig Slow Rider after the runout"), Rope.StartPitch(*Wall, 0))) return false;
		const FVector PreviousAnchor = Rope.Anchor;
		Wall->SetClimbLevel(EClimbLevel::ElCapitan);
		Wall->UpdateDetail(ElCap::Belays[0] + Head.Z);
		TestTrue(TEXT("Switching lines recomputes anchors at the same elevation"),
			Rope.StartPitch(*Wall, 0) && FVector::Dist(Rope.Anchor, PreviousAnchor) > 100. &&
			FVector::Dist2D(Rope.Anchor, Wall->StandingBase(0)) < 80.);
	}
	Wall->SetClimbLevel(EClimbLevel::Hallinden);
	TestTrue(TEXT("Returning to Lindhallen invalidates Captain Rock's station coordinates"),
		Rope.StartPitch(*Wall, 0) && Rope.Stations[High].Bolts[0].IsZero() &&
		FMath::IsNearlyEqual(Rope.Stations[0].Bolts[0].Z, ClimbLedges::Heights[0] + 139.5, .01));
	return true;
}
#endif
