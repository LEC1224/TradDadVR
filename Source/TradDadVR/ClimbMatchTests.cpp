#include "ClimbMotion.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Haller.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClimbMatchTest, "TradDadVR.Climbing.RockGrip.Matching",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FClimbMatchTest::RunTest(const FString& Parameters)
{
	AClimbingCrag* Wall = nullptr;
	for (const auto& Context : GEngine->GetWorldContexts())
	{
		if (Context.WorldType != EWorldType::Game || !Context.World()) continue;
		TActorIterator<AClimbingCrag> It(Context.World());
		if (It) { Wall = *It; break; }
	}
	if (!TestNotNull(TEXT("In game wall"), Wall)) return false;
	const auto Level = Wall->GetClimbLevel();
	ON_SCOPE_EXIT { Wall->SetClimbLevel(Level); };
	Wall->SetClimbLevel(EClimbLevel::Haller);
	// Frame capture 20270101231333. Dinaret starts on the 12 m terrace.
	// The right crimp at 1550.7 cm only transferred to the left on release.
	const FVector Edge = Haller::Survey()[Haller::Minaret].Point(1550.65);
	const FVector Head(0., 0., 163.);
	const FVector Origin = Edge - FVector(50., -11., 175.55);
	auto Reach = [&](double Y)
	{
		FClimbContact Face;
		const bool bFound = Wall->FindSloper(Edge + FVector(0., Y, -5.), Face, true);
		TestTrue(TEXT("Find the face just under the crimp"), bFound);
		return FClimbInput{Face.Point - Origin - FVector(4., 0., 0.), 1.f, true, FRotator(59., 0., 0.).Quaternion()};
	};
	const FClimbInput Target[] = {Reach(-16.), Reach(-7.)};
	for (int32 First : {1, 0})
	for (int32 Hz : {45, 72, 120})
	{
		const int32 Second = 1 - First;
		FClimbMotion M;
		M.Origin = Origin;
		FClimbInput Input[2];
		auto Step = [&]() { return M.Step(*Wall, Input, Head, 1.f / Hz); };
		Input[First] = Target[First];
		Step();
		const auto& Held = M.Hands[First];
		const auto& Catch = M.Hands[Second];
		if (!TestTrue(TEXT("First hand establishes the crimp"), Held.Contact.IsCrimp(Held.Grip) &&
			FMath::Abs(Held.Contact.Point.Z - Edge.Z) < .3 && Held.Contact.FingerCount == 4)) return false;
		const FTransform Plant = Held.PalmWorld;
		const auto Original = Held.Contact;
		Input[Second] = Input[First];
		Step();
		TestFalse(TEXT("Cannot claim the same finger positions twice"), Catch.IsHolding());
		Input[Second] = Reach(-11.);
		Step();
		TestFalse(TEXT("Overlapping palms cannot share the edge"), Catch.IsHolding());
		// Still squeezing, slide to the unused half of the lip.
		Input[Second] = Target[Second];
		if (!TestTrue(TEXT("Two hands share the same Dinaret crimp"), Step() == EClimbTransition::None &&
			Held.IsHolding() && Catch.Contact.IsCrimp(Catch.Grip) && Held.Contact.bMatching && Catch.Contact.bMatching)) return false;
		const auto& C = Catch.Contact;
		const double Spacing = FVector::Dist(C.Point, Original.Point);
		TestTrue(TEXT("Two distinct placements about nine centimetres apart"),
			Spacing > 8.5 && Spacing < 9.5 && FMath::Abs(C.Point.Z - Edge.Z) < .3 && C.FingerCount == 4);
		TestTrue(TEXT("Matching never moves or rescores the planted hand"), Held.PalmWorld.Equals(Plant) &&
			Held.Contact.Point.Equals(Original.Point) && Held.Contact.Quality == Original.Quality);
		if (Hz == 72) AddInfo(FString::Printf(TEXT("First hand %d, %.2f cm apart, %.1f / %.1f cm, quality %.2f / %.2f"),
			First, Spacing, Original.Point.Z, C.Point.Z, Original.Quality, C.Quality));
		const FVector NewHold = C.Point;
		Input[First].Squeeze = 0.f;
		Input[Second].Palm.Z -= 4.;
		TestTrue(TEXT("New hand takes the pull without a gap"), Step() == EClimbTransition::None &&
			!Held.IsHolding() && Catch.IsHolding() && !C.bMatching && C.Point.Equals(NewHold) &&
			FMath::IsNearlyEqual(M.Origin.Z, Origin.Z + 4., .01));
	}

	// Both wrists angled in, as in the screenshot. The left index
	// cannot share the right index's strip. The other three pads fit.
	FClimbMotion Tilted;
	Tilted.Origin = Origin;
	FClimbInput Pair[2];
	Pair[1] = Reach(-6.);
	Pair[1].Rotation = FRotator(59., -30., -25.).Quaternion();
	Tilted.Step(*Wall, Pair, Head, 1.f / 72.f);
	Pair[0] = Reach(-17.);
	Pair[0].Rotation = FRotator(59., 30., 25.).Quaternion();
	Tilted.Step(*Wall, Pair, Head, 1.f / 72.f);
	const auto& L = Tilted.Hands[0];
	const auto& R = Tilted.Hands[1];
	TestTrue(TEXT("Turned wrists fit with seven pads on the crimp"),
		L.Contact.IsCrimp(L.Grip) && R.Contact.IsCrimp(R.Grip) &&
		L.Contact.FingerCount == 3 && L.Contact.FingerDepth[0] == 0.f && R.Contact.FingerCount == 4 &&
		FVector::Dist(L.Contact.Point, R.Contact.Point) < 9.);

	// Compare each right hand reach alone and beside a planted left hand.
	for (int32 Pads : {3, 2})
	{
		FClimbMotion Tight;
		Tight.Origin = Origin;
		Pair[0] = Target[0];
		Pair[1] = {};
		Tight.Step(*Wall, Pair, Head, 1.f / 72.f);
		Pair[1] = Reach(Pads == 3 ? -8. : -9.);
		Pair[1].Rotation = FRotator(59., Pads == 3 ? -15. : 20., 0.).Quaternion();
		FTransform Alone(Pair[1].Rotation, Origin + Pair[1].Palm);
		FClimbContact Full;
		Wall->SeatFaceGrip(Alone, false, Full);
		Tight.Step(*Wall, Pair, Head, 1.f / 72.f);
		const auto& Partial = Tight.Hands[1].Contact;
		float Depth = 0.f;
		for (int32 I = 0; I < 4; ++I)
		{
			TestEqual(TEXT("Only the outside fingers have space"), Partial.FingerDepth[I] > 0.f, I >= 4 - Pads);
			Depth += Partial.FingerDepth[I];
		}
		TestTrue(TEXT("Only unused finger pads contribute to purchase"), Tight.Hands[0].IsHolding() &&
			Tight.Hands[1].Grip == EClimbGrip::Ledge && Full.FingerCount == 4 && Partial.FingerCount == Pads &&
			Partial.Quality > 0.f && Partial.Quality < Full.Quality && FMath::IsNearlyEqual(Partial.DepthCm, Depth / Pads));
	}
	return true;
}
#endif
