#include "ClimbMotion.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "ClimbRope.h"
#include "ClimbRoutes.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUpdraftStartTest, "TradDadVR.Climbing.Routes.UpdraftStart",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FUpdraftStartTest::RunTest(const FString& Parameters)
{
	AClimbingCrag* Wall = nullptr;
	for (const auto& Context : GEngine->GetWorldContexts())
	{
		if (Context.WorldType != EWorldType::Game || !Context.World()) continue;
		TActorIterator<AClimbingCrag> It(Context.World());
		if (It) { Wall = *It; break; }
	}
	if (!TestNotNull(TEXT("In game wall"), Wall)) return false;
	const auto Original = Wall->GetClimbLevel();
	ON_SCOPE_EXIT { Wall->SetClimbLevel(Original); };
	constexpr auto Level = EClimbLevel::RavensEdge;
	Wall->SetClimbLevel(Level);
	const auto* Line = ClimbRoutes::For(Level).FindByPredicate([](const auto& Route) { return Route.Id == 11; });
	if (!TestNotNull(TEXT("Updraft in the guide"), Line)) return false;
	const auto* Site = ClimbBolts::Survey(Level).FindByPredicate([&](const auto& S) { return S.Seam == Line->Seam; });
	if (!TestNotNull(TEXT("First bolt above the starting face"), Site)) return false;
	ClimbBolts::FBolt Bolt;
	if (!TestTrue(TEXT("Draw hangs clear of the face"), Bolt.Place(*Wall, *Site) &&
		FClimbRope::Accessible(Bolt.Draw, *Wall))) return false;

	struct FRig
	{
		FClimbMotion Motion;
		FClimbInput Input[2];
	} Rig;
	const FVector Head(0., 0., 163.);
	constexpr float Dt = 1.f / 60.f;
	constexpr double Rise = 34.;
	Rig.Motion.Origin = Line->Point(Head.Z) - Head - FVector(44., 0., 0.);
	Rig.Motion.Origin.Z = Rig.Motion.GroundZ = Wall->GroundHeight(Rig.Motion.Origin);

	// Each trial starts from the last successful stance. Transfer the load
	// before releasing the lower hold, then pull at a little over 50 cm/s.
	auto Reach = [&](int32 I, FVector Palm, FQuat Pose, bool bJam)
	{
		const FVector Start = Rig.Motion.Origin;
		const FVector Pull = Line->Point(Start.Z + Head.Z + Rise) - Start - Head - FVector(44., 0., 0.);
		const double Side = I ? 1. : -1.;
		const FClimbInput Sample{Palm - Start, 1.f, true, Pose};
		const FVector Arm = Sample.Wrist() - FVector(0., Side * 18., 143.);
		if (Sample.Palm.X < 16. || Sample.Palm.X > 68. || Arm.Size() > 75. || (Arm - Pull).Size() > 75.) return false;
		FRig Trial = Rig;
		Trial.Input[I] = Sample;
		auto Step = [&]() { return Trial.Motion.Step(*Wall, Trial.Input, Head, Dt) == EClimbTransition::None; };
		const auto& Hand = Trial.Motion.Hands[I];
		const auto& Other = Trial.Motion.Hands[1 - I];
		if (!Step() || !Hand.IsHolding() || !Hand.Contact.bLoaded || Hand.Contact.bOffRoute) return false;
		const FVector Contact = Hand.Contact.Point;
		if (!Line->OnLine(Contact) || Hand.Contact.Cross) return false;
		if (!Trial.Motion.HasFooting() && (!Other.IsHolding() || Contact.Z < Other.Contact.Point.Z + 14.)) return false;
		if (bJam)
		{
			if (Hand.Grip != EClimbGrip::HandJam || Contact.Z <= Bolt.Stud.Z) return false;
		}
		else if (IsJam(Hand.Grip) || FMath::Abs(Line->OffsetFrom(Contact)) < 9. ||
			Contact.Z > Bolt.Stud.Z || (I == 1 && Contact.Z < Bolt.Stud.Z - 36.)) return false;

		Trial.Input[1 - I] = {{17., -24. * Side, 100.}, 0.f, true};
		for (int32 Frame = 1; Frame <= 40; ++Frame)
		{
			Trial.Input[I].Palm = Sample.Palm - Pull * (Frame / 40.);
			if (!Step() || !Hand.IsHolding() || !Hand.Contact.Point.Equals(Contact, .01)) return false;
		}
		if (!FMath::IsNearlyEqual(Trial.Motion.Origin.Z, Start.Z + Rise, .01)) return false;
		AddInfo(FString::Printf(TEXT("Updraft %s at %s, %.1f cm purchase"),
			bJam ? TEXT("hand jam") : I ? TEXT("right face hold") : TEXT("left face hold"),
			*Contact.ToString(), Hand.Contact.DepthCm));
		Rig = Trial;
		return true;
	};

	// Probe the actual projections on either bank, outside the seam.
	auto FaceMove = [&](int32 I)
	{
		const double Side = I ? 1. : -1.;
		for (double Up = 193.; Up >= 153.; Up -= 2.)
		for (double Distance : {18., 24., 32., 40., 48., 56., 13.})
		for (double Sign : {Side, -Side})
		{
			const FVector Probe = Line->Point(Rig.Motion.Origin.Z + Up) + FVector(0., Sign * Distance, 0.);
			FClimbContact Surface;
			if (!Wall->FindSloper(Probe, Surface, true)) continue;
			const FVector Palm = Surface.Point - FVector(4., 0., 0.);
			if (Reach(I, Palm, FRotator(59., 0., 0.).Quaternion(), false) ||
				Reach(I, Palm, FRotator(-45., 0., 180.).Quaternion(), false) ||
				Reach(I, Surface.Point - FVector(1.5, 0., 0.), (-Surface.Normal).Rotation().Quaternion(), false)) return true;
		}
		return false;
	};
	if (!TestTrue(TEXT("Start on the face with the left hand"), FaceMove(0)) ||
		!TestTrue(TEXT("Transfer to a higher right-hand face hold beside the first draw"), FaceMove(1))) return false;

	// Reach the gate with the free hand while still hanging on the face.
	const FVector Gate = Bolt.Draw.Gate() - Rig.Motion.Origin;
	Rig.Input[0] = {Gate, 0.f, true};
	if (!TestTrue(TEXT("Free left hand can reach the first draw"), FVector::Dist(Gate, FVector(0., -18., 143.)) < 75. &&
		Rig.Motion.Step(*Wall, Rig.Input, Head, Dt) == EClimbTransition::None && Rig.Motion.Hands[1].IsHolding())) return false;
	for (double Up = 173.; Up <= 193.; Up += 2.)
	{
		const FVector Mouth = Line->Point(Rig.Motion.Origin.Z + Up);
		if (Reach(0, Mouth + FVector(7., 0., 0.), FRotator(19., 0., -90.).Quaternion(), true)) return true;
	}
	AddError(TEXT("No hand jam supported the move from the face into the crack above the first bolt"));
	return false;
}
#endif
