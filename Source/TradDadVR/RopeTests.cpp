#include "ClimbRope.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "ClimbCrack.h"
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
	FVector Tie() const { return Rope.Tie(Motion.Origin + Head); }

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
		Input[I] = {P - Motion.Origin - FVector(2.4, 0., -3.1), Squeeze, true};
		Input[I].Trigger = Trigger;
	}

	void Update()
	{
		Rack.Read(Motion, Head, Input);
		Rope.Read(Motion, Rack, Head, Input);
		Rack.Update(Motion, Head, Input, Wall.GetClimbLevel(), Dt);
		Rope.Update(Motion, Rack, Wall, Head, Input, Dt);
	}
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClimbRopeClipTest, "TradDadVR.Climbing.Rope.Clip",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FClimbRopeClipTest::RunTest(const FString& Parameters)
{
	auto* Wall = RopeWall();
	if (!TestNotNull(TEXT("In game wall"), Wall)) return false;
	FRopeRig Rig(*Wall);
	auto& Rope = Rig.Rope;
	const auto Draw = Rig.Place(15, 165.);
	const auto Deep = Rig.Place(8, 193., 16.);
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
	Rig.Grip(0, Draw.Gate());
	Rig.Update();
	if (!TestEqual(TEXT("Lower gate clips even a red placement"), Rope.Clips.Num(), 1)) return false;
	TestTrue(TEXT("Basket carries both sides of the rope"), Rope.Spans[0].Nodes.Last().P.Equals(Rope.Anchor) &&
		Rope.Anchor.Equals(Draw.Basket(), 1.) && Rope.Spans[16].Nodes[0].P.Equals(Draw.Basket(), 1.));
	TestTrue(TEXT("Clipping frees the hand and clicks once"), !Rope.Hands[0].IsHolding() &&
		Rig.Rack.Pieces[15].bClipped && Rig.Rack.Sounds.Num() == 1);
	Rig.Grip(0, Draw.Gate(), 0.f);
	Rig.Update();
	Rig.Grip(0, Draw.Top, 1.f, 1.f);
	Rig.Update();
	TestTrue(TEXT("Cannot pull out a threaded piece"), Rig.Rack.Hands[0].Held == INDEX_NONE);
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
#endif
