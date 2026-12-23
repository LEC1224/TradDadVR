#include "ClimbingCrag.h"
#include "ClimbCrack.h"

namespace
{
// Pressure is highest at the technique's natural size. Wider cracks require
// extra expansion, while a tight slot leaves less room to turn the hand.
float Fit(float Width, float Optimum, float Tolerance)
{
	return FMath::Exp(-FMath::Square((Width - Optimum) / Tolerance));
}

double Clearance(const FClimbCrack& Crack, const FVector& P)
{
	if (P.Z < 0. || P.Z >= Crack.Height) return -UE_DOUBLE_BIG_NUMBER;
	const FVector2D Edges = Crack.Section(P.X, P.Z);
	return FMath::Min(P.Y - Edges.X, Edges.Y - P.Y);
}

// Flex at the wrist as the fingers meet the slot. Aim the middle of the
// inserted digits along the local seam, leaving the player in control of
// depth and height. The individual fingers still have to clear both lips.
FTransform GuideFingers(const FClimbCrack& Crack, const FTransform& Palm)
{
	const FVector Forward = Palm.GetUnitAxis(EAxis::X);
	const FVector Wrist = Palm.GetLocation() - Forward * FClimbingHand::WristToPalmCm;
	constexpr double ToDigits = 11.5;
	FRotator Angle = Palm.Rotator();
	// A steep approach can straighten slightly as the pads enter the slot.
	Angle.Pitch += FMath::Clamp(FMath::Clamp(Angle.Pitch, -36., 36.) - Angle.Pitch, -12., 12.);
	const FVector Aim = Wrist + Angle.Vector() * ToDigits;
	const FVector2D Edges = Crack.Section(Crack.X + 1.5, Aim.Z);
	const double Offset = .5 * (Edges.X + Edges.Y) - Aim.Y;
	if (FMath::Abs(Offset) > .35)
	{
		const double Y = Aim.Y + Offset - FMath::Sign(Offset) * .35;
		const double SinYaw = (Y - Wrist.Y) / (Aim - Wrist).Size2D();
		const double Target = FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(SinYaw, -1., 1.)));
		Angle.Yaw += FMath::Clamp(Target - Angle.Yaw, -17., 17.);
	}
	const double EdgeOn = FMath::Sign(Angle.Roll) * 90.;
	Angle.Roll += FMath::Clamp(.8 * (EdgeOn - Angle.Roll), -28., 28.);
	const FQuat Q = Angle.Quaternion();
	FVector P = Wrist + Q.GetAxisX() * FClimbingHand::WristToPalmCm;
	P.X = FMath::Min(P.X, Crack.X - 4.7 * Q.GetAxisX().X);
	return FTransform(Q, P);
}

// Probe a straight digit from the mouth to the tip. Test the narrowest part
// of its path so a fingertip cannot pass through a lip to reach a wider pocket.
bool InsertFinger(const FClimbCrack& Crack, const FTransform& Palm, int32 I, bool bLeft, FVector& Tip)
{
	const FVector Base = Palm.TransformPosition(FClimbingHand::FingerBase(I, bLeft));
	const FVector Finger = Palm.GetUnitAxis(EAxis::X);
	Tip = Base + Finger * FClimbingHand::FingerLength(I);
	if (Tip.X < Crack.X + .25 || Finger.X < .65) return false;
	// Let each finger steer a little as it enters the seam. Bound the
	// correction at the tip and still check the whole path past the lip.
	const FVector2D Faces = Crack.Section(Tip.X, Tip.Z);
	const double Mouth = FMath::Max(Base.X, double(Crack.X));
	const double Radius = I < 2 ? .65 : I == 2 ? .82 : .91;
	if (Faces.Y - Faces.X < 2. * Radius) return false;
	const double TargetY = FMath::Clamp(Tip.Y, Faces.X + Radius, Faces.Y - Radius);
	if (FMath::Abs(TargetY - Tip.Y) > 2.1) return false;
	Tip.Y = TargetY;
	const FVector Run = Tip - Base;
	Tip = Base + Run.GetClampedToMaxSize(FClimbingHand::FingerLength(I));
	for (const double X : {Mouth, .5 * (Mouth + Tip.X), Tip.X})
	{
		const FVector P = Tip + Run * ((X - Tip.X) / Run.X);
		const FVector2D Slot = Crack.Section(FMath::Max(X, Crack.X + 1.5), P.Z);
		if (Slot.Y - Slot.X < 2. * Radius || Clearance(Crack, P) < Radius - .95) return false;
	}
	return Tip.X >= Crack.X + .25;
}
}

float FClimbingHand::JamQuality(EClimbGrip Grip, const FClimbContact& Hit)
{
	if (Grip == EClimbGrip::FingerJam)
	{
		float Support = 0.f;
		for (float Depth : Hit.FingerDepth)
		{
			if (Depth > 0.f) Support += .18f + .82f * FMath::Clamp(Depth / 8.f, 0.f, 1.f);
		}
		const float Ideal = 1.5f + .25f * (Hit.FingerCount - 2);
		return .31f * (Support / 4.f) * (.28f + .72f * Fit(Hit.Width, Ideal, .85f)) * Hit.NeckSupport;
	}
	const float Buried = FMath::Clamp(Hit.DepthCm / 14.f, 0.f, 1.f);
	if (Grip == EClimbGrip::HandJam)
	{
		const float Heel = FMath::SmoothStep(-2.f, 4.f, Hit.ThenarDepth);
		return (.19f + .39f * Buried + .4f * Heel) * Fit(Hit.Width, 4.5f, 3.2f);
	}
	const bool bStack = Grip == EClimbGrip::ThumbFistStack;
	return (.3f + .7f * Buried) * (bStack ? .43f * Fit(Hit.Width, 9.f, 1.4f) : .59f * Fit(Hit.Width, 8.f, 2.45f));
}

EClimbGrip FClimbingHand::MeasureJam(FTransform& Palm, bool bLeft, EClimbGrip Previous, FClimbContact& Out)
{
	FVector P = Palm.GetLocation();
	const FClimbCrack& Crack = FClimbCrack::Nearest(P.Y);
	if (P.X < Crack.X - 13. || P.X > Crack.X + FClimbCrack::Depth || P.Z < 8. || P.Z >= Crack.Height - 2.)
		return EClimbGrip::Free;
	const FVector2D Section = Crack.Section(Crack.X + 1.5, P.Z);
	const double Width = Section.Y - Section.X;
	const double Side = bLeft ? -1. : 1.;
	const FVector Facing = -Palm.GetUnitAxis(EAxis::Z);
	const FVector Forward = Palm.GetUnitAxis(EAxis::X);
	const double Across = Side * Facing.Y;
	const double Offset = P.Y - .5 * (Section.X + Section.Y);
	if (FMath::Abs(Offset) > .5 * Width + (Width < FClimbContact::HandWidthCm ? 2. : .6)) return EClimbGrip::Free;

	// Width gates the technique, never a target position. Approaching a thin
	// crack stops the web at the mouth, leaving the full finger lengths free.
	FClimbContact Hit;
	Hit.Width = float(Width);
	EClimbGrip Grip;
	if (Width < FClimbContact::HandWidthCm)
	{
		// Read the real thumb axis before any assistance. Palm facing alone
		// becomes ambiguous when approaching the crack uphill and sideways.
		const double ThumbZ = -Side * Palm.GetUnitAxis(EAxis::Y).Z;
		if (Forward.X < .55 || FMath::Abs(ThumbZ) < .64 * Forward.Size2D()) return EClimbGrip::Free;
		const FTransform Entry = GuideFingers(Crack, Palm);
		for (int32 I = 0; I < 4; ++I)
		{
			if (!InsertFinger(Crack, Entry, I, bLeft, Hit.Pads[I])) continue;
			Hit.FingerDepth[I] = float(Hit.Pads[I].X - Crack.X);
			Hit.Point += Hit.Pads[I];
			Hit.DepthCm += Hit.FingerDepth[I];
			++Hit.FingerCount;
		}
		if (Hit.FingerCount < 2) return EClimbGrip::Free;
		Hit.Point /= Hit.FingerCount;
		Hit.DepthCm /= Hit.FingerCount;
		Hit.bThumbDown = ThumbZ < 0.;
		Hit.WristAxis = Forward;
		Palm.SetRotation(Entry.GetRotation());
		P = Entry.GetLocation();
		Grip = EClimbGrip::FingerJam;
	}
	else
	{
		const double Difference = FMath::Abs(Facing.X) - FMath::Abs(Across);
		const bool bEndOn = FMath::Abs(Difference) < .09 && IsJam(Previous)
			? IsFist(Previous) : Difference >= 0.;
		const bool bFist = bEndOn && Width >= FClimbContact::FistWidthCm;
		Grip = bFist ? (Width >= 8.55 ? EClimbGrip::ThumbFistStack : EClimbGrip::FistJam) : EClimbGrip::HandJam;
		Hit.bThumbDown = bEndOn ? Facing.X < 0. : Across > 0.;
		// Stop at the back wall. Never move a shallow placement farther in.
		const double Extent = bFist ? 5. : 12. * FMath::Max(0., Forward.X);
		P.X = FMath::Min(P.X, Crack.X + FClimbCrack::Depth - 1. - Extent);
		const FTransform Frame(Palm.GetRotation(), P);
		const FVector Heel = Frame.TransformPosition(FVector(-2.2, -2.1 * Side, -1.));
		Hit.ThenarDepth = Heel.Z >= 0. && Heel.Z < Crack.Height ? float(Heel.X - Crack.X) : -2.f;
		double Pressure = 0.;
		for (int32 I = 0; I < 4; ++I)
		{
			const FVector Knuckle = Frame.TransformPosition(FingerBase(I, bLeft));
			// With the palm facing the player, the knuckle enters first.
			// Turn it out and the curled first joint leads instead.
			const FVector Bearing = bFist ? (Facing.X > 0. ? Knuckle + Facing * 2.4 : Knuckle)
				: Knuckle + Forward * 1.5;
			if (Bearing.X <= Crack.X || Bearing.X > Crack.X + FClimbCrack::Depth) continue;
			const double Margin = Clearance(Crack, Bearing);
			if (Margin < -.6) continue;
			Hit.Point += Bearing;
			Hit.FingerDepth[I] = float(Bearing.X - Crack.X);
			Pressure += FMath::Clamp(Margin + .6, 0., 1.);
			++Hit.FingerCount;
		}
		if (Clearance(Crack, P) < .15 || Facing.SizeSquared2D() < .08) return EClimbGrip::Free;
		if (Hit.FingerCount < 2)
		{
			// Start threading/curling the fingers as they reach the mouth.
			// Until a second pressure point enters, the hand carries no weight.
			if (P.X > Crack.X || P.X < Crack.X - (Extent + 1.)) return EClimbGrip::Free;
			Out = Hit;
			return Grip;
		}
		Hit.Point /= Hit.FingerCount;
		Hit.DepthCm = float(Hit.Point.X - Crack.X);
		const double Centre = FMath::Clamp(1. - FMath::Square(Offset / (.55 * Width)), 0., 1.);
		const double Alignment = bFist ? FMath::Abs(Facing.X) : FMath::Abs(Across);
		Hit.Quality = JamQuality(Grip, Hit) * float(Centre * (.3 + .7 * Alignment) * (.45 + .55 * Pressure / 4.));
	}
	if (Grip == EClimbGrip::FingerJam)
	{
		// A narrowing just below the fingers provides a little extra purchase.
		const FVector2D Below = Crack.Section(Crack.X + 1.5, Hit.Point.Z - 6.);
		const float Neck = FMath::Clamp(float(Width - (Below.Y - Below.X)) / .3f, 0.f, 1.f);
		Hit.NeckSupport = .9f + .1f * Neck;
		Hit.Quality = JamQuality(Grip, Hit);
	}
	Palm.SetLocation(P);
	Out = Hit;
	return Grip;
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FJamScoreTest, "TradDadVR.Climbing.JamPurchase",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FJamScoreTest::RunTest(const FString& Parameters)
{
	FClimbContact Hit;
	Hit.DepthCm = 11.f;
	Hit.ThenarDepth = 4.f;
	auto Peak = [&](EClimbGrip Grip, float Width)
	{
		Hit.Width = Width;
		const float Best = FClimbingHand::JamQuality(Grip, Hit);
		for (float Offset : {-.3f, .3f})
		{
			Hit.Width = Width + Offset;
			TestTrue(FString::Printf(TEXT("Best fit at %.1f cm"), Width), FClimbingHand::JamQuality(Grip, Hit) < Best);
		}
		return Best;
	};
	const float Hand = Peak(EClimbGrip::HandJam, 4.5f);
	const float Fist = Peak(EClimbGrip::FistJam, 8.f);
	const float Stack = Peak(EClimbGrip::ThumbFistStack, 9.f);
	Hit.FingerCount = 2;
	Hit.FingerDepth[0] = Hit.FingerDepth[1] = 5.f;
	const float Two = Peak(EClimbGrip::FingerJam, 1.5f);
	Hit.FingerCount = 4;
	Hit.FingerDepth[2] = Hit.FingerDepth[3] = 5.f;
	const float Four = Peak(EClimbGrip::FingerJam, 2.f);
	TestTrue(TEXT("Comparable depths rank by technique"), Hand > Fist && Fist > Stack && Stack > Four && Four > Two);
	Hit.Width = 4.5f;
	Hit.ThenarDepth = -1.f;
	TestTrue(TEXT("Leaving the thumb muscle outside costs stamina"), FClimbingHand::JamQuality(EClimbGrip::HandJam, Hit) < Hand - .25f);
	return true;
}
#endif
