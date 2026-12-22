#include "FingerIK.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#endif

void FingerIK::Solve(const FVector& Lengths, const FVector& Target, const FVector& PadDirection,
	FVector& First, FVector& Second, FVector& Tip, FVector& Back)
{
	// Choose the plane containing the target closest to the finger's natural
	// flexion plane. This stays continuous as the pad passes below its base.
	const FVector Ray = Target.GetSafeNormal(UE_DOUBLE_SMALL_NUMBER, FVector::ForwardVector);
	const FVector Dorsal = (Ray ^ FVector::RightVector).GetSafeNormal(UE_DOUBLE_SMALL_NUMBER, FVector::UpVector);
	const FVector Hinge = (Dorsal ^ Ray).GetSafeNormal();
	const double A = Lengths.X, B = Lengths.Y, C = Lengths.Z;
	auto Span = [](double X, double Y, double CosBend)
	{
		return FMath::Sqrt(X * X + Y * Y + 2. * X * Y * CosBend);
	};
	auto Angle = [](double X, double Y, double Opposite)
	{
		return FMath::Acos(FMath::Clamp((X * X + Y * Y - Opposite * Opposite) / (2. * X * Y), -1., 1.));
	};

	// Limit the two hinges to 105 and 75 degrees. At full curl the first
	// and last bones point in opposite directions, giving the minimum reach.
	const double CosDIP = FMath::Cos(FMath::DegreesToRadians(75.));
	const double CosPIP = -CosDIP;
	const double R = FMath::Clamp(Target.Size(), Span(A - C, B, CosPIP), A + B + C);
	Tip = Ray * R;

	// Bound the angle of the distal bone relative to the target ray. Each
	// endpoint occurs when one hinge is straight or the other is fully bent.
	const double MinAngle = R >= Span(A, B + C, CosPIP)
		? Angle(R, B + C, A) : Angle(R, C, Span(A, B, CosPIP));
	const double Folded = Span(B, C, CosDIP);
	const double MaxAngle = R >= Span(A + B, C, CosDIP)
		? Angle(R, C, A + B) : Angle(R, Folded, A) + Angle(Folded, C, B);
	const double Preferred = FMath::Atan2(-(PadDirection | Dorsal), PadDirection | Ray);
	const double Mid = .5 * (MinAngle + MaxAngle);
	const double Turn = FMath::Clamp(Mid + FMath::UnwindRadians(Preferred - Mid), MinAngle, MaxAngle);
	double S, Co;
	FMath::SinCos(&S, &Co, Turn);
	const FVector Distal = Co * Ray - S * Dorsal;
	Second = Tip - C * Distal;
	Back = Distal ^ Hinge;

	// Intersect the two remaining bone circles on the knuckle side only.
	const double Distance = Second.Size();
	const FVector Axis = Second / Distance;
	const double Along = (Distance * Distance + A * A - B * B) / (2. * Distance);
	const double Rise = FMath::Sqrt(FMath::Max(0., A * A - Along * Along));
	First = Along * Axis + Rise * (Axis ^ Hinge);
}

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClimbFingerIKTest, "TradDadVR.Climbing.FingerIK",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FClimbFingerIKTest::RunTest(const FString& Parameters)
{
	const FVector Lengths(3.65, 2.35, 2.05);
	FVector First, Second, Tip, Back;
	// Reconstruct a known pose from its contact point and pad direction.
	const FVector A = FRotator(-12., 0., 0.).Vector();
	const FVector B = FRotator(-72., 0., 0.).Vector();
	const FVector C = FRotator(-104., 0., 0.).Vector();
	const FVector Target = A * Lengths.X + B * Lengths.Y + C * Lengths.Z;
	FingerIK::Solve(Lengths, Target, C, First, Second, Tip, Back);
	TestTrue(TEXT("Reachable contact keeps the requested pad direction"),
		Tip.Equals(Target, .0001) && (Tip - Second).Equals(C * Lengths.Z, .0001) &&
		First.Equals(A * Lengths.X, .0001));

	for (const FVector& Goal : {FVector::ZeroVector, FVector(14., 0., 0.), FVector(1., .3, -5.),
		FVector(4., -.8, -4.), FVector(0., 0., -7.), FVector(-1., .2, -3.)})
	{
		for (const FVector& Pad : {FVector::UpVector, -FVector::UpVector, FVector::ForwardVector})
		{
			FingerIK::Solve(Lengths, Goal, Pad, First, Second, Tip, Back);
			const FVector Bones(First.Size(), (Second - First).Size(), (Tip - Second).Size());
			TestTrue(TEXT("Clamping preserves bone lengths"), Bones.Equals(Lengths, .0001));
			if (Goal.Size() >= 2.5 && Goal.Size() <= 8.05)
				TestTrue(TEXT("Pad stays on the contact"), Tip.Equals(Goal, .0001));
			const FVector Hinge = Back ^ (Tip - Second).GetSafeNormal();
			TestTrue(TEXT("Nail faces away from the pad"), Hinge.IsUnit(.0001));
			TestTrue(TEXT("Both joints bend into the palm"),
				((First ^ (Second - First)) | Hinge) >= -.0001 &&
				(((Second - First) ^ (Tip - Second)) | Hinge) >= -.0001);
		}
	}
	return true;
}
#endif
