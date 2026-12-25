#include "ClimbRope.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "ClimbCrack.h"
#include "ClimbMesh.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/AutomationTest.h"

namespace
{
AClimbingCrag* RopeWall()
{
	for (const auto& Context : GEngine->GetWorldContexts())
	{
		if (Context.WorldType != EWorldType::Game) continue;
		TActorIterator<AClimbingCrag> Wall(Context.World());
		if (Wall) return *Wall;
	}
	return nullptr;
}

struct FRopeRig
{
	const AClimbingCrag& Wall;
	FClimbMotion Motion;
	FClimbRope Rope;
	Protection::FRack Rack;
	FVector Head{0., 0., 163.};
	FClimbInput Input[2];
	float Dt = 1.f / 90.f;

	explicit FRopeRig(const AClimbingCrag& InWall) : Wall(InWall) {}
	FVector Tie() const { return Rope.Tie(Motion.Origin + Head, Motion.BodyRotation); }

	Protection::FQuickdraw Place(int32 J, double Height, double Depth = 5.)
	{
		const auto& Crack = FClimbCrack::Nearest(0., Wall.GetClimbLevel());
		Protection::FPiece& P = Rack.Pieces[J];
		P.Head = FTransform(FRotator(-25., 0., 0.), Crack.Point(Height) + FVector(Depth, 0., 0.));
		P.Seat();
		return Protection::FQuickdraw(P.Head);
	}

	void Grip(int32 I, const FVector& P, float Squeeze = 1.f, float Trigger = 0.f)
	{
		Input[I] = {P - Motion.Origin - FClimbingHand::RopeCentre, Squeeze, true};
		Input[I].Trigger = Trigger;
	}

	EClimbTransition Update(bool bStep = false)
	{
		if (!Motion.IsFalling())
		{
			Rack.Read(Motion, Head, Input);
			Rope.Read(Motion, Rack, Head, Input);
		}
		const auto Next = bStep ? Motion.Step(Wall, Input, Head, Dt, &Rope) : EClimbTransition::None;
		Rack.Update(Motion, Head, Input, Wall, Dt);
		Rope.Update(Motion, Rack, Wall, Head, Input, Dt);
		return Next;
	}

	void Lead(double ClipHeight, double Above)
	{
		const auto Draw = Place(15, ClipHeight + 37.7);
		Motion.Origin.Z = Draw.Basket().Z + Above - Tie().Z;
		Rack.Pieces[15].bClipped = true;
		Rope.Clips.Add(15);
		Grip(0, Motion.Origin + FVector(16., -34., 130.), 0.f);
		Update();
	}
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClimbBumpTest, "TradDadVR.Climbing.Rope.Bump",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FClimbBumpTest::RunTest(const FString& Parameters)
{
	using namespace Protection;
	auto* Wall = RopeWall();
	if (!TestNotNull(TEXT("In game wall"), Wall)) return false;
	FRopeRig Rig(*Wall);
	auto& RackState = Rig.Rack;
	auto& Rope = Rig.Rope;
	const auto& Seam = FClimbCrack::Nearest(0., Wall->GetClimbLevel());
	Rig.Place(8, 144.);
	FPiece& Nut = RackState.Pieces[8];
	const FVector Pocket = Nut.Head.GetLocation();
	Nut.Location = ELocation::InHand;
	Nut.Release(Rack()[8], Seam);
	for (int32 J = 0; J < 30 && Nut.Location == ELocation::Sliding; ++J) Rig.Update();
	if (!TestTrue(TEXT("Lower nut wedges in the constriction"), Nut.Location == ELocation::Placed)) return false;
	const FQuickdraw Lower(Nut.Head);
	Rig.Place(15, 165.);
	FPiece& Cam = RackState.Pieces[15];
	Cam.Fit = Evaluate(Seam, Rack()[15], Cam.Head, 0.);
	Cam.bClipped = Nut.bClipped = true;
	Rope.Clips = {15, 8};
	const FVector Start = Cam.Head.GetLocation();
	const FVector Finish = Seam.Point(176.) + FVector(5., 0., 0.);
	auto Reach = [&](FVector P, float Grip, float Trigger)
	{
		// Fingers first, beyond the usual stem pickup radius.
		Rig.Input[0] = {P - Rig.Motion.Origin - FVector(11., 0., 0.), Grip, true, FRotator(0., 0., -90.).Quaternion()};
		Rig.Input[0].Trigger = Trigger;
		Rig.Input[0].SizeAxis = 1.f;
		Rig.Update(true);
	};
	Reach(Start, 0.f, 1.f);
	TestTrue(TEXT("A trigger cannot jam through the cam"), Rig.Input[0].bUsingGear &&
		!Rig.Motion.Hands[0].IsHolding() && RackState.Hands[0].Held == INDEX_NONE);
	Reach(Start, 1.f, 1.f);
	Reach(Start - FVector(12., 0., 0.), 1.f, 1.f);
	if (!TestTrue(TEXT("Grip and trigger lift the original cam without swapping sizes"),
		RackState.Hands[0].Held == 15 && Cam.Location == ELocation::InHand && Cam.bClipped)) return false;
	TestTrue(TEXT("Moving gear guides the strand while the lower piece protects the climber"),
		Rope.Clips.Num() == 2 && Rope.Anchor.Equals(Lower.Basket(), 1.) &&
		Rope.Spans[0].Nodes.Last().P.Equals(FQuickdraw(Cam.Head).Basket(), 1.));
	Reach(Finish - FVector(12., 0., 0.), 1.f, 1.f);
	Reach(Finish, 1.f, 1.f);
	Reach(Finish, 1.f, 0.f);
	Reach(Finish, 0.f, 0.f);
	TestTrue(TEXT("Reseating protects from the new location without clipping again"),
		Cam.Location == ELocation::Placed && Cam.Head.GetLocation().Equals(Finish, .1) &&
		Rope.Clips.Num() == 2 && Rope.Anchor.Equals(FQuickdraw(Cam.Head).Basket(), 1.));
	Reach(Finish, 1.f, 1.f);
	Reach(Finish - FVector(12., 0., 0.), 1.f, 1.f);
	Reach(Finish - FVector(12., 0., 0.), 0.f, 1.f);
	TestTrue(TEXT("Dropping a bumped piece leaves no clip or grabbable phantom strand"),
		Rope.Clips.Num() == 1 && Rope.Spans[16].Nodes.IsEmpty() && Rope.Anchor.Equals(Lower.Basket(), 1.));

	const FVector Wedge = Nut.Head.GetLocation();
	Reach(Wedge, 0.f, 0.f);
	Reach(Wedge, 1.f, 0.f);
	Reach(Pocket, 1.f, 0.f);
	TestTrue(TEXT("Lifting the last nut leaves the rope threaded without a floating anchor"),
		RackState.Hands[0].Held == 8 && Nut.Location == ELocation::InHand && Nut.bClipped &&
		Rope.Clips.Num() == 1 && Rope.AnchorClip == INDEX_NONE);
	Reach(Pocket, 0.f, 0.f);
	for (int32 J = 0; J < 30 && Nut.Location == ELocation::Sliding; ++J) Reach(Pocket, 0.f, 0.f);
	TestTrue(TEXT("A sliding nut carries the rope and protects again when it wedges"),
		Nut.Location == ELocation::Placed && Nut.bClipped && Rope.AnchorClip == 8 &&
		Rope.Anchor.Equals(FQuickdraw(Nut.Head).Basket(), 1.));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClimbRopeClipTest, "TradDadVR.Climbing.Rope.Clip",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FClimbRopeClipTest::RunTest(const FString& Parameters)
{
	auto* Wall = RopeWall();
	if (!TestNotNull(TEXT("In game wall"), Wall)) return false;
	FRopeRig Turned(*Wall);
	Turned.Motion.BodyRotation = FRotator(0., 90., 0.).Quaternion();
	const FVector Eye = Turned.Motion.Origin + Turned.Head;
	Turned.Update();
	TestTrue(TEXT("The strand begins at the rotated knot"),
		Turned.Rope.Spans[0].Nodes[0].P.Equals(Eye + FVector(0., 19., -55.), .001));
	const FVector Slot = Protection::FRack::Slot(0, FVector::ZeroVector).GetLocation();
	TestTrue(TEXT("Gear follows the same turn as the knot"),
		Turned.Rack.Pieces[0].Head.GetLocation().Equals(Eye + FVector(-Slot.Y, Slot.X, Slot.Z), .001));
	Turned.Grip(0, Turned.Tie());
	Turned.Update();
	TestTrue(TEXT("The rotated knot can be picked up"), Turned.Rope.Hands[0].IsHolding());
	Turned.Grip(1, Eye + Turned.Motion.BodyRotation.RotateVector(FRappelDevice::Rear));
	Turned.Update();
	TestTrue(TEXT("The rear loop turns with the belt"), Turned.Rope.Device.Hand == 1);
	FRopeRig Rig(*Wall);
	auto& Rope = Rig.Rope;
	const auto Draw = Rig.Place(15, 165.);
	const auto Deep = Rig.Place(8, 193., 23.);
	const auto& Seam = FClimbCrack::Nearest(0., Wall->GetClimbLevel());
	// Centre the basket in the opening, with the gate close to one wall.
	const FVector Basket = Seam.Point(176.) + FVector(8., -.8, 0.);
	const Protection::FQuickdraw Recessed(FTransform(Basket - Protection::FQuickdraw::Eye +
		FVector::UpVector * (Protection::FQuickdraw::Length - 1.15)));
	TestTrue(TEXT("A reachable basket takes a bight even with the gate against rock"), Rope.Accessible(Recessed, *Wall));
	TestFalse(TEXT("A blocked path through the side of the slot cannot clip"), Rope.Accessible(
		Protection::FQuickdraw(FTransform(Recessed.Top + FVector(0., -5., 0.) - Protection::FQuickdraw::Eye)), *Wall));
	const FClimbCrack* Pod = Wall->CrossCrack({0., -64., 200.});
	if (!TestNotNull(TEXT("Low horizontal pocket"), Pod)) return false;
	const FVector Mouth = Pod->Frame().TransformPosition(Pod->Point(-64. - Pod->Y));
	auto Across = [&](double Inset)
	{
		const FVector Top = Mouth + FVector(Inset, 0., Protection::FQuickdraw::Length - 1.15);
		return Protection::FQuickdraw(FTransform(Top - Protection::FQuickdraw::Eye));
	};
	TestTrue(TEXT("A recessed horizontal basket leaves a path for the rope"), Rope.Accessible(Across(5.), *Wall));
	TestFalse(TEXT("Rock behind the horizontal pocket blocks the clip"), Rope.Accessible(Across(19.), *Wall));
	TestTrue(TEXT("Normal draw is exposed"), Rope.Accessible(Draw, *Wall));
	TestFalse(TEXT("Recessed lower gate is inaccessible"), Rope.Accessible(Deep, *Wall));
	Rig.Update();
	const double Initial = Rope.LeadLength;
	Rig.Grip(0, Rig.Tie(), 0.f, 1.f);
	Rig.Update();
	TestFalse(TEXT("Trigger alone leaves the rope alone"), Rope.Hands[0].IsHolding());
	Rig.Grip(0, Rig.Tie());
	Rig.Update();
	TestTrue(TEXT("Grip picks up a bight and suppresses rock"), Rope.Hands[0].IsHolding() &&
		Rig.Input[0].bUsingGear && Rig.Input[0].Squeeze == 0.f);
	Rig.Grip(0, Deep.Gate());
	Rig.Update();
	TestTrue(TEXT("Pulling pays out but cannot clip through granite"), Rope.LeadLength > Initial + 20. && Rope.Clips.IsEmpty());
	Rig.Grip(0, Draw.Top);
	Rig.Update();
	TestTrue(TEXT("Upper carabiner does not clip"), Rope.Clips.IsEmpty());
	Rig.Grip(0, Draw.Basket() + FVector::DownVector * 4.);
	Rig.Update();
	if (!TestEqual(TEXT("Lower gate clips even a red placement"), Rope.Clips.Num(), 1)) return false;
	TestTrue(TEXT("Basket carries both sides of the rope"), Rope.Spans[0].Nodes.Last().P.Equals(Rope.Anchor) &&
		Rope.Anchor.Equals(Draw.Basket(), 1.) && Rope.Spans[16].Nodes[0].P.Equals(Draw.Basket(), 1.));
	TestTrue(TEXT("Clipping frees the hand and clicks once"), !Rope.Hands[0].IsHolding() &&
		Rig.Rack.Pieces[15].bClipped && Rig.Rack.Sounds.Num() == 1);
	Rig.Grip(0, Draw.Gate(), 0.f);
	Rig.Update();
	Rig.Grip(0, Draw.Top);
	Rig.Update();
	TestTrue(TEXT("Grip picks up a threaded piece without unseating it"), Rig.Rack.Hands[0].Held == 15 &&
		Rig.Rack.Pieces[15].Location == Protection::ELocation::Placed);
	Rig.Grip(0, Draw.Top, 0.f);
	Rig.Update();
	const FVector Mid = Rope.Spans[0].Nodes[Rope.Spans[0].Nodes.Num() / 2].P;
	Rig.Grip(1, Mid);
	Rig.Update();
	TestTrue(TEXT("The other hand takes the visible strand"), Rope.Hands[1].IsHolding());
	const auto Higher = Rig.Place(4, 206.);
	Rig.Grip(1, Higher.Gate());
	Rig.Update();
	TestTrue(TEXT("The rope remains threaded through the previous piece"), Rope.Clips.Num() == 2 &&
		Rope.Anchor.Equals(Higher.Basket(), 1.) && Rope.Spans[5].Nodes.Last().P.Equals(Draw.Basket(), 1.));
	Rope.Reset(false);
	TestTrue(TEXT("Reset clears the entire route"), Rope.Clips.IsEmpty() && Rope.Spans.IsEmpty());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClimbRopePalmTest, "TradDadVR.Climbing.Rope.PalmRoute",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FClimbRopePalmTest::RunTest(const FString& Parameters)
{
	auto* Wall = RopeWall();
	if (!TestNotNull(TEXT("In game wall"), Wall)) return false;
	FRopeRig Rig(*Wall);
	Rig.Update();
	for (int32 I : {0, 1})
	{
		Rig.Grip(I, Rig.Tie());
		Rig.Update();
		for (int32 Roll = 0; Roll <= 180; Roll += 15)
		{
			FClimbInput& Sample = Rig.Input[I];
			const double Side = I ? 1. : -1.;
			Sample = {FVector(30., Side * 13., 151.), 1.f, true, FRotator(2., -Side * 14., Side * Roll).Quaternion()};
			Rig.Update();
			const auto& Span = Rig.Rope.Spans[0];
			if (!TestEqual(TEXT("One guided length per hand"), Span.PalmLinks.Num(), 1)) return false;
			const int32 J = Span.PalmLinks[0];
			const FTransform Frame(Sample.Rotation, Rig.Motion.Origin + Sample.Palm);
			const FVector A = Frame.InverseTransformPosition(Span.Nodes[J].P);
			const FVector B = Frame.InverseTransformPosition(Span.Nodes[J + 1].P);
			TestTrue(TEXT("Entire closed hand contains the straight section through a wrist roll"),
				FMath::Min(A.Y, B.Y) < -4. && FMath::Max(A.Y, B.Y) > 4. &&
				((A + B) * .5).Equals(FClimbingHand::RopeCentre, .001) && FMath::Abs(A.Z - B.Z) < .001);
		}
		Rig.Grip(I, Rig.Tie(), 0.f);
		Rig.Update();
	}
	Rig.Grip(0, Rig.Tie());
	Rig.Grip(1, Rig.Tie() - FVector(0., 0., 4.));
	Rig.Update();
	TestEqual(TEXT("Both hands can guide the same strand"), Rig.Rope.Spans[0].PalmLinks.Num(), 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClimbRopeSheathTest, "TradDadVR.Climbing.Rope.Sheath",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FClimbRopeSheathTest::RunTest(const FString& Parameters)
{
	const FVector Points[] = {{0., 0., 0.}, {1., 0., 0.}, {1., 4., 0.}, {1., 4., 2.}};
	FClimbMesh Mesh;
	Mesh.Tube(Points, .53, FLinearColor::White, 8, FVector::UpVector, 0., 7.);
	constexpr int32 Stride = 9;
	const double Distances[] = {0., 1., 5., 7.};
	if (!TestEqual(TEXT("One duplicated seam per ring"), Mesh.UV.Num(), 4 * Stride)) return false;
	for (int32 J = 0; J < 4; ++J)
	{
		const int32 A = J * Stride, B = A + Stride - 1;
		TestTrue(TEXT("No split in the surface or normals"), Mesh.P[A] == Mesh.P[B] && Mesh.N[A] == Mesh.N[B]);
		TestTrue(TEXT("Pattern follows distance across unequal links"),
			Mesh.UV[A].Equals({0., Distances[J] / 7.}) && Mesh.UV[B].Equals({1., Distances[J] / 7.}));
	}
	for (int32 I : Mesh.Indices)
		if (!Mesh.P.IsValidIndex(I)) return TestTrue(TEXT("Rope index in range"), false);
	TestEqual(TEXT("UV seam adds no triangles"), Mesh.Indices.Num(), 3 * (3 * 16 + 12));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClimbRopeDynamicsTest, "TradDadVR.Climbing.Rope.Dynamics",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FClimbRopeDynamicsTest::RunTest(const FString& Parameters)
{
	auto* Wall = RopeWall();
	if (!TestNotNull(TEXT("In game wall"), Wall)) return false;
	FRopeSpan Span;
	const FVector Ends[] = {{-51., -40., 164.}, {-51., 40., 164.}};
	const FVector Bight[] = {Ends[0], {-95., 7., 132.}, Ends[1]};
	for (int32 I = 0; I < 60; ++I) Span.Simulate(Ends, 121., *Wall, 1. / 90.);
	auto Middle = [&]() { return Span.Nodes[Span.Nodes.Num() / 2].P; };
	TestTrue(TEXT("Free particles sag under gravity"), Middle().Z < 140.);
	for (int32 I = 0; I < 45; ++I) Span.Simulate(Bight, 135., *Wall, 1. / 90.);
	double Gap = 100.;
	Span.Nearest(Bight[1], Gap);
	TestTrue(TEXT("A sliding hand pins the bight"), Gap < .001);
	Span.Simulate(Ends, 135., *Wall, 1. / 90.);
	const FVector Released = Middle();
	for (int32 I = 0; I < 32; ++I) Span.Simulate(Ends, 135., *Wall, 1. / 90.);
	TestTrue(FString::Printf(TEXT("Release retains inertia and swings back, %.1f to %.1f"), Released.X, Middle().X),
		Released.X < -70. && Middle().X > Released.X + 8.);
	TestTrue(TEXT("Both ends stay pinned"), Span.Nodes[0].P.Equals(Ends[0]) && Span.Nodes.Last().P.Equals(Ends[1]));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClimbRopeFallTest, "TradDadVR.Climbing.Rope.Arrest",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FClimbRopeFallTest::RunTest(const FString& Parameters)
{
	auto* Wall = RopeWall();
	if (!TestNotNull(TEXT("In game wall"), Wall)) return false;
	double PreviousDepth = 0.;
	for (double Hz : {45., 90., 120.})
	{
		FRopeRig Rig(*Wall);
		Rig.Dt = 1.f / Hz;
		Rig.Lead(520., 150.);
		auto& Rope = Rig.Rope;
		const double Paid = Rope.LeadLength;
		const FVector Top = Rope.Anchor;
		double Fastest = 0., Deepest = 0., LargestStep = 0.;
		bool bCaught = false, bPassed = false;
		for (int32 J = 0; J < 4 * Hz; ++J)
		{
			const double Before = Rig.Tie().Z;
			if (Rig.Update(true) != EClimbTransition::None)
				return TestTrue(TEXT("Protected fall never starts a fade"), false);
			Deepest = FMath::Max(Deepest, Top.Z - Rig.Tie().Z);
			LargestStep = FMath::Max(LargestStep, FMath::Abs(Before - Rig.Tie().Z));
			Fastest = FMath::Max(Fastest, Rig.Motion.FallSpeed);
			bPassed |= Rig.Motion.IsFalling() && Rig.Tie().Z < Top.Z - 100.;
			bCaught |= Rope.bHanging && !Rig.Motion.IsFalling();
		}
		const double Depth = Top.Z - Rig.Tie().Z;
		TestTrue(TEXT("Free fall continues past the highest basket"), bPassed && Fastest > 620.);
		TestTrue(TEXT("Catch preserves the length already paid out"), bCaught && FMath::IsNearlyEqual(Paid, Rope.LeadLength, .01));
		TestFalse(TEXT("Hanging on the rope does not enable walking"), Rig.Motion.CanWalk());
		TestTrue(FString::Printf(TEXT("Catch depth %.1f, max %.1f, speed %.1f"), Depth, Deepest, Rope.Velocity.Size()),
			Depth >= 145. && Depth < 180. && Deepest > Depth + 5. && Deepest < 220. && Rope.Velocity.Size() < 5.);
		TestTrue(TEXT("No single frame warps the view to the draw"), LargestStep < 900. / Hz);
		if (PreviousDepth) TestTrue(TEXT("Similar settled length across frame rates"), FMath::Abs(PreviousDepth - Depth) < 2.);
		PreviousDepth = Depth;

		// Moving a loaded hand down takes in rope. A rebase must not hoist.
		const FVector Middle = Rope.Spans[0].Nodes[Rope.Spans[0].Nodes.Num() / 2].P;
		const FVector Start = Middle - Rig.Motion.Origin;
		Rig.Grip(0, Middle);
		Rig.Update(true);
		if (!TestTrue(TEXT("Grab after catch"), Rope.Hands[0].IsHolding())) return false;
		Rig.Motion.bRebaseGrips = true;
		Rig.Grip(0, Rig.Motion.Origin + Start - FVector(0., 0., 12.));
		Rig.Update(true);
		TestTrue(TEXT("Recenter does not pull"), FMath::IsNearlyEqual(Paid, Rope.LeadLength, .01));
		for (int32 J = 1; J <= 45; ++J)
		{
			Rig.Grip(0, Rig.Motion.Origin + Start - FVector(0., 0., 12. + J));
			Rig.Update(true);
		}
		Rig.Grip(0, Rig.Tie(), 0.f);
		for (int32 J = 0; J < 2 * Hz; ++J) Rig.Update(true);
		TestTrue(TEXT("A downward stroke raises the harness and persists after release"),
			Rig.Tie().Z > Top.Z - Depth + 38. && Rope.bHanging && !Rope.Hands[0].IsHolding());

		// Find a real hand or fist jam on the rendered pitch. The trigger
		// remains available even when the rope passes close to that hold.
		const auto& Hold = Rig.Motion.Hands[1];
		const auto& Crack = FClimbCrack::Nearest(0., Wall->GetClimbLevel());
		for (int32 J = 0; J <= 22 && !Hold.IsHolding(); ++J)
		{
			const double Z = Rig.Motion.Origin.Z + 160. + J;
			const FVector Palm = Crack.Point(Z) + FVector(5., 0., 0.);
			const FVector2D Edges = Crack.Section(Palm.X - 3.5, Z);
			const bool bFist = Edges.Y - Edges.X >= FClimbContact::FistWidthCm;
			const FRotator Pose = bFist ? FRotator(70., 0., 0.) : FRotator(19., 0., 90.);
			Rig.Input[1] = {Palm - Rig.Motion.Origin, 0.f, true, Pose.Quaternion()};
			Rig.Input[1].Trigger = 1.f;
			Rig.Update(true);
		}
		TestTrue(TEXT("A real jam is available from the hanging stance"), Hold.IsHandOrFistJam());
		const double HangingZ = Rig.Motion.Origin.Z;
		Rig.Input[1].Palm.Z -= 12.;
		Rig.Update(true);
		TestTrue(TEXT("Rock support takes over and climbs from the hanging position"),
			!Rope.bLoaded && Hold.IsHolding() && Rig.Motion.Origin.Z >= HangingZ + 11.);
	}
	FRopeRig Slack(*Wall);
	Slack.Lead(520., 150.);
	Slack.Rope.LeadLength += 65.;
	Slack.Motion.UnheldTime = .32f;
	for (int32 J = 0; J < 360; ++J) Slack.Update(true);
	TestTrue(TEXT("A loop paid out before a fall adds to the arrest distance"),
		Slack.Rope.bHanging && Slack.Rope.Anchor.Z - Slack.Tie().Z > PreviousDepth + 55.);
	FRopeRig Shelf(*Wall);
	Shelf.Lead(1120., 120.);
	Shelf.Motion.Origin.X = Wall->StandingBase(0).X;
	Shelf.Motion.Origin.Y = Wall->StandingBase(0).Y;
	Shelf.Rope.LeadLength = 400.;
	Shelf.Motion.UnheldTime = .32f;
	EClimbTransition Landing = EClimbTransition::None;
	for (int32 I = 0; I < 200 && Landing == EClimbTransition::None; ++I) Landing = Shelf.Update(true);
	TestTrue(TEXT("A ledge still interrupts a protected fall"), Landing == EClimbTransition::Stand);
	FRopeRig Low(*Wall);
	Low.Lead(175., 130.);
	EClimbTransition Next = EClimbTransition::None;
	for (int32 I = 0; I < 200 && Next == EClimbTransition::None; ++I) Next = Low.Update(true);
	TestTrue(TEXT("Ground still intercepts a fall before the rope runs out"), Next == EClimbTransition::ReturnToBase);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClimbRappelTest, "TradDadVR.Climbing.Rope.Rappel",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FClimbRappelTest::RunTest(const FString& Parameters)
{
	auto* Wall = RopeWall();
	if (!TestNotNull(TEXT("In game wall"), Wall)) return false;
	FRopeRig Rig(*Wall);
	auto& Rope = Rig.Rope;
	auto& Device = Rope.Device;
	auto Reach = [&](int32 I, FVector Offset, float Squeeze, float Trigger = 0.f)
	{
		Rig.Grip(I, Rig.Motion.Origin + Rig.Head + Offset, Squeeze, Trigger);
		return Rig.Update(true);
	};
	const FVector Rear = FRappelDevice::Rear;
	const FVector Front = FRappelDevice::Front;
	const FVector Knot(19., 0., -55.);
	Reach(1, Rear, 1.f);
	TestTrue(TEXT("Right grip takes the device from behind the harness"),
		Device.Hand == 1 && Rig.Input[1].bUsingGear && Rig.Input[1].Squeeze == 0.f);
	Reach(1, Knot, 0.f);
	TestTrue(TEXT("No overhead protection returns the device to the loop"), !Device.bMounted && Device.Hand == INDEX_NONE);

	Rig.Lead(655., -85.);
	for (int32 J = 0; J < 180; ++J) Rig.Update(true);
	const bool bHanging = Rope.bHanging;
	Reach(0, Rear, 1.f);
	Reach(0, Knot, 1.f);
	TestTrue(TEXT("Reach the loaded rope with the device"), bHanging && Device.bReady);
	Reach(0, Knot, 0.f);
	if (!TestTrue(TEXT("Release threads the device"), Device.bMounted && Device.Hand == INDEX_NONE)) return false;
	TestTrue(TEXT("The visible lead exits the forward aperture"), Rope.Spans[0].Nodes[0].P.Equals(
		Rig.Motion.Origin + Rig.Head + Front + FRappelDevice::Outlet, .001));
	const double Start = Rig.Motion.Origin.Z;
	for (int32 J = 0; J < 90; ++J) Reach(1, Front, 1.f, .5f);
	const double Half = Rig.Motion.Origin.Z;
	for (int32 J = 0; J < 90; ++J) Reach(1, Front, 1.f, 1.f);
	const double Full = Rig.Motion.Origin.Z;
	TestFalse(TEXT("The sticks cannot take over during a rappel"), Rig.Motion.CanWalk());
	TestTrue(FString::Printf(TEXT("Analog descent %.1f then %.1f cm"), Start - Half, Half - Full),
		Start - Half > 22. && Start - Half < 80. && Half - Full > 95. && Half - Full < 145.);
	Rig.Input[1] = {};
	for (int32 J = 0; J < 90; ++J) Rig.Update(true);
	const double Braked = Rig.Motion.Origin.Z;
	for (int32 J = 0; J < 90; ++J) Rig.Update(true);
	TestTrue(TEXT("Tracking loss stops payout and leaves the loaded device mounted"),
		Device.bMounted && Device.Speed == 0. && Full - Braked < 32. &&
		FMath::Abs(Rig.Motion.Origin.Z - Braked) < 1.);
	Reach(1, Front, 0.f);
	Reach(1, Front, 1.f);
	Reach(1, Front + FVector(0., 25., 0.), 1.f);
	TestTrue(TEXT("A separate sideways grip stows it without dropping the climber"),
		!Device.bMounted && Device.Hand == INDEX_NONE && Rope.bHanging);
	Reach(1, Front, 0.f);
	Reach(1, Rear, 1.f);
	Reach(1, Knot, 0.f);
	EClimbTransition Landing = EClimbTransition::None;
	for (int32 J = 0; J < 450 && Landing == EClimbTransition::None && Rig.Motion.Origin.Z > .01; ++J)
		Landing = Reach(1, Front, 1.f, 1.f);
	TestTrue(TEXT("A controlled landing preserves the route and avoids a fall reset"),
		Rig.Motion.Origin.Z <= .01 && Landing == EClimbTransition::None &&
		!Device.bMounted && !Rope.bLoaded && !Rig.Motion.IsFalling() && Rope.Clips.Num() == 1);
	TestTrue(TEXT("Walking resumes after touching down"), Rig.Motion.CanWalk());
	return true;
}
#endif
