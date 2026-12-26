#include "ClimbCrack.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "ClimbingCrag.h"
#include "Hallinden.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMainWallTest, "TradDadVR.Climbing.Hallinden.Lines",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FMainWallTest::RunTest(const FString& Parameters)
{
	const auto Slots = FClimbCrack::All(EClimbLevel::Hallinden);
	// Main Wall #5, #7, #12, #15 and #19 read left to right across
	// the panorama. Check the toe and exit, independent of the UI.
	struct FExpected { int32 Seam; double Start, End; };
	constexpr FExpected Lines[] = {
		{0,-4500,-3860}, {2,-2440,-3500}, {4,0,-580}, {5,1240,1155}, {7,4920,4506}
	};
	for (const FExpected& Line : Lines)
	{
		const auto& Slot = Slots[Line.Seam];
		TestTrue(FString::Printf(TEXT("Course at %.1f m reaches the mapped exit"), .01 * Line.Start),
			FMath::Abs(Slot.Point(Slot.BaseZ).Y - Line.Start) < 20. &&
			FMath::Abs(Slot.Point(Slot.Height).Y - Line.End) < 10.);
	}
	int32 Fists = 0, Hands = 0, Wide = 0, Paired = 0;
	for (int32 Z = Slots[5].BaseZ + 50; Z < Slots[5].Height; Z += 10)
	{
		const auto& Left = Slots[5];
		const FVector P = Left.Point(Z);
		const FVector Q = Slots[6].Point(Z);
		const auto Edges = Left.Section(P.X + 5., Z);
		const double Gap = Edges.Y - Edges.X;
		Hands += Gap >= 3.4 && Gap < 6.;
		Fists += Gap >= 6. && Gap < 8.55;
		Wide += Gap > 10.5;
		Paired += Left.IsOpen(Z) && Slots[6].IsOpen(Z) && Q.Y - P.Y > 45. && Q.Y - P.Y < 95.;
	}
	TestTrue(TEXT("Ettan has fist jams, hand pinches and short offwidths"),
		Fists > Hands && Hands > 60 && Wide > 15);
	TestTrue(TEXT("Twin slots bound blocks over most of Ettan"), Paired > 365);
	for (int32 Z = Slots[5].BaseZ + Hallinden::CruxBottom + 10; Z < Slots[5].BaseZ + Hallinden::CruxTop; Z += 10)
	{
		for (int32 Index : {5, 6})
		{
			const auto& Slot = Slots[Index];
			const auto Edges = Slot.Section(Slot.MouthX(Z) + 2., Z);
			if (Edges.Y - Edges.X > 1.3)
				return TestTrue(TEXT("The upper face crux requires leaving the slots"), false);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClimbCrackProfileTest, "TradDadVR.Climbing.CrackProfiles",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FClimbCrackProfileTest::RunTest(const FString& Parameters)
{
	int32 Branches = 0;
	bool bPocket = false;
	bool bFinger = false, bHand = false, bFist = false, bJog = false, bWaist = false;
	for (const FClimbCrack& Crack : FClimbCrack::All())
	{
		// Measure past the worn bevel, where jam selection checks the opening.
		auto Width = [&Crack](const FVector& P)
		{
			const FVector2D Edges = Crack.Section(P.X + 1.5, P.Z);
			return Edges.Y - Edges.X;
		};
		if (Crack.Profile == FClimbCrack::EProfile::Branch)
		{
			const FVector Mid = Crack.Point(.5 * (Crack.Bottom + Crack.End));
			TestTrue(TEXT("A branch can be selected at its own mouth"),
				Crack.IsOpen(Mid.Z) && Width(Mid) > 0. && &FClimbCrack::NearestAt(Mid) == &Crack);
			for (double Z : {Crack.Bottom - 1., Crack.End + 1.})
			{
				const FVector P = Crack.Point(Z);
				const FVector2D Closed = Crack.Section(P.X + 5., Z);
				TestTrue(TEXT("Beyond a branch the rock closes across its centre"),
					!Crack.IsOpen(Z) && Closed.Equals(FVector2D(P.Y, P.Y), .001));
			}
			if (Crack.Bottom > 0.f && Crack.End < Crack.Height) ++Branches;
		}

		// A straight, leaning seam has no jog. Compare against its local chord.
		constexpr double Span = 16.;
		for (double Z = Span; Z < Crack.Height - Span; Z += 2.)
		{
			if (!Crack.IsOpen(Z - Span) || !Crack.IsOpen(Z) || !Crack.IsOpen(Z + Span)) continue;
			const FVector A = Crack.Point(Z - Span), P = Crack.Point(Z), B = Crack.Point(Z + Span);
			if (Crack.Profile == FClimbCrack::EProfile::Branch)
			{
				const FVector2D Lip = Crack.Section(P.X + 4., Z);
				const FVector2D Inside = Crack.Section(P.X + 10., Z);
				const FVector2D Back = Crack.Section(P.X + 19., Z);
				bPocket |= Inside.Y - Inside.X > .3 + FMath::Max(Lip.Y - Lip.X, Back.Y - Back.X);
			}
			const double Gap = Width(P);
			if (Gap < 1.3) continue;
			bFinger |= Gap < FClimbContact::HandWidthCm;
			bHand |= Gap >= FClimbContact::HandWidthCm && Gap < FClimbContact::FistWidthCm;
			bFist |= Gap >= FClimbContact::FistWidthCm;
			bJog |= FMath::Abs(P.Y - .5 * (A.Y + B.Y)) >= 2.5;
			bWaist |= FMath::Min(Width(A), Width(B)) >= Gap + .6;
		}
	}
	TestTrue(TEXT("Multiple cracks start and end on the face"), Branches >= 2);
	TestTrue(TEXT("Openings include finger, hand and fist sizes"), bFinger && bHand && bFist);
	TestTrue(TEXT("A branch widens behind the lip and narrows again at depth"), bPocket);
	TestTrue(TEXT("A crack jogs sideways within a short reach"), bJog);
	TestTrue(TEXT("A usable constriction opens out above and below"), bWaist);
	return true;
}
#endif
