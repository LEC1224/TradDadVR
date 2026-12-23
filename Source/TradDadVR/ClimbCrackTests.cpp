#include "ClimbCrack.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "ClimbingCrag.h"
#include "Misc/AutomationTest.h"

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
