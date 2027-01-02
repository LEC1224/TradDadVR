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
	if (P.Z < 0. || P.Z >= Crack.Height || !Crack.IsOpen(P.Z)) return -UE_DOUBLE_BIG_NUMBER;
	const FVector2D Edges = Crack.Section(P.X, P.Z);
	return FMath::Min(P.Y - Edges.X, Edges.Y - P.Y);
}

// Measured sections are sampled along a wall axis. A diagonal opening
// is narrower perpendicular to its banks than it looks on that axis.
// Take the direction over the width of the inserted knuckles.
FVector AlongGap(const FClimbCrack& Crack, double Z)
{
	if (Crack.Profile == FClimbCrack::EProfile::Offwidth)
	{
		// At a diagonal step the gap across a horizontal slice can be
		// much greater than a fist. Measure normal to the surveyed run
		// across the hand. The individual pads still test the rough mesh.
		const float A = FMath::Max(Crack.BaseZ, float(Z) - 5.f);
		const float B = FMath::Min(Crack.Height, float(Z) + 5.f);
		return FVector(0., Crack.PathOffset(B) - Crack.PathOffset(A), B - A).GetSafeNormal();
	}
	if (!Crack.IsCross() || (Crack.SlotFrame && !Crack.SlotFrame->GetRotation().IsIdentity()))
		return FVector::UpVector;
	const double A = FMath::Max(0., Z - 3.);
	const double B = FMath::Min(double(Crack.Height), Z + 3.);
	return FVector(0., Crack.Point(B).Y - Crack.Point(A).Y, B - A).GetSafeNormal();
}

// Flex at the wrist as the fingers meet the slot. Aim the middle of the
// inserted digits along the local seam, leaving the player in control of
// depth and height. The individual fingers still have to clear both lips.
FTransform GuideFingers(const FClimbCrack& Crack, const FTransform& Palm, const FVector& Tangent)
{
	const FVector Forward = Palm.GetUnitAxis(EAxis::X);
	const FVector Wrist = Palm.GetLocation() - Forward * FClimbingHand::WristToPalmCm;
	constexpr double ToDigits = 11.5;
	FRotator Angle = Palm.Rotator();
	// A steep approach can straighten slightly as the pads enter the slot.
	Angle.Pitch += FMath::Clamp(FMath::Clamp(Angle.Pitch, -36., 36.) - Angle.Pitch, -12., 12.);
	const FVector Aim = Wrist + Angle.Vector() * ToDigits;
	const double Bearing = Crack.CornerSlope(Aim.Z) != 0. ? Aim.X : Crack.MouthX(Aim.Z) + 1.5;
	const FVector2D Edges = Crack.Section(Bearing, Aim.Z);
	const double Offset = .5 * (Edges.X + Edges.Y) - Aim.Y;
	if (FMath::Abs(Offset) > .35)
	{
		const double Y = Aim.Y + Offset - FMath::Sign(Offset) * .35;
		const double SinYaw = (Y - Wrist.Y) / (Aim - Wrist).Size2D();
		const double Target = FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(SinYaw, -1., 1.)));
		Angle.Yaw += FMath::Clamp(Target - Angle.Yaw, -17., 17.);
	}
	const double Roll = FMath::UnwindDegrees(Angle.Roll - FMath::RadiansToDegrees(FMath::Atan2(Tangent.Y, Tangent.Z)));
	Angle.Roll += FMath::Clamp(.8 * (FMath::Sign(Roll) * 90. - Roll), -28., 28.);
	const FQuat Q = Angle.Quaternion();
	FVector P = Wrist + Q.GetAxisX() * FClimbingHand::WristToPalmCm;
	const FVector Web = 4.7 * Q.GetAxisX();
	P.X = FMath::Min(P.X, Crack.MouthX(P.Z + Web.Z) - Web.X);
	return FTransform(Q, P);
}

// Probe a straight digit from the mouth to the tip. Test the narrowest part
// of its path so a fingertip cannot pass through a lip to reach a wider pocket.
bool InsertFinger(const FClimbCrack& Crack, const FTransform& Palm, int32 I, bool bLeft, double Projection, FVector& Tip)
{
	const FVector Base = Palm.TransformPosition(FClimbingHand::FingerBase(I, bLeft));
	const FVector Finger = Palm.GetUnitAxis(EAxis::X);
	Tip = Base + Finger * FClimbingHand::FingerLength(I);
	if ((Finger | Crack.InsertionAxis(Tip.Z)) < .65 || Crack.Inset(Tip) < .25 || !Crack.IsOpen(Tip.Z)) return false;
	if (Crack.IsCross())
		Tip.X = FMath::Min(Tip.X, Crack.MouthX(Tip.Z) + Crack.DepthAt(Tip.Z) - .55);
	// Let each finger steer a little as it enters the seam. Bound the
	// correction at the tip and still check the whole path past the lip.
	const FVector2D Faces = Crack.Section(Tip.X, Tip.Z);
	const double Radius = (I < 2 ? .65 : I == 2 ? .82 : .91) / Projection;
	if (Faces.Y - Faces.X < 2. * Radius) return false;
	const double TargetY = FMath::Clamp(Tip.Y, Faces.X + Radius, Faces.Y - Radius);
	if (FMath::Abs(TargetY - Tip.Y) > 2.1) return false;
	Tip.Y = TargetY;
	Tip = Base + (Tip - Base).GetClampedToMaxSize(FClimbingHand::FingerLength(I));
	const double TipDepth = Crack.Inset(Tip);
	if (TipDepth < .25) return false;
	// The mouth can lean towards or away from the finger. Interpolate the
	// signed depths across this digit to start probing where it enters.
	const double BaseDepth = Crack.Inset(Base);
	const double Entry = BaseDepth >= 0. ? 0. : -BaseDepth / (TipDepth - BaseDepth);
	for (const double T : {Entry, .5 * (Entry + 1.), 1.})
	{
		const FVector P = FMath::Lerp(Base, Tip, T);
		const FVector2D Slot = Crack.Section(FMath::Max(P.X, Crack.MouthX(P.Z) + 1.5), P.Z);
		if (Slot.Y - Slot.X < 2. * Radius || Clearance(Crack, P) < Radius - .95) return false;
	}
	return true;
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

EClimbGrip FClimbingHand::MeasureJam(FTransform& Palm, bool bLeft, EClimbGrip Previous, FClimbContact& Out,
	EClimbLevel Level, const FClimbCrack* Cross)
{
	if (!Cross) return MeasureSlot(Palm, bLeft, Previous, Out, FClimbCrack::NearestAt(Palm.GetLocation(), Level));
	const FTransform Frame = Cross->Frame();
	FTransform Local = Palm.GetRelativeTransform(Frame);
	const EClimbGrip Grip = MeasureSlot(Local, bLeft, Previous, Out, *Cross);
	if (Grip != EClimbGrip::Free)
	{
		Palm = Local * Frame;
		Out.Cross = Cross;
		Out.TransformJam(Frame);
	}
	return Grip;
}

EClimbGrip FClimbingHand::MeasureSlot(FTransform& Palm, bool bLeft, EClimbGrip Previous, FClimbContact& Out,
	const FClimbCrack& Crack)
{
	FVector P = Palm.GetLocation();
	if (P.Z < (Crack.IsCross() ? 2. : 8.) || P.Z >= Crack.Height - 2. || !Crack.IsOpen(P.Z)) return EClimbGrip::Free;
	const double MouthX = Crack.MouthX(P.Z);
	if (P.X < MouthX - 13. || P.X > MouthX + Crack.DepthAt(P.Z)) return EClimbGrip::Free;
	// A flared offwidth only takes a stack once the palm actually
	// reaches the narrower banks. Never pull the hand in to find a fit.
	const double BearingX = Crack.Profile == FClimbCrack::EProfile::Offwidth ?
		FMath::Max(MouthX + 1.5, P.X) : MouthX + 1.5;
	const FVector2D Section = Crack.Section(BearingX, P.Z);
	const FVector Tangent = AlongGap(Crack, P.Z);
	const FVector Into = Crack.InsertionAxis(P.Z);
	const FVector Transverse = Tangent ^ Into;
	const double Width = (Section.Y - Section.X) * Transverse.Y;
	const double Side = bLeft ? -1. : 1.;
	const FVector Facing = -Palm.GetUnitAxis(EAxis::Z);
	const FVector Forward = Palm.GetUnitAxis(EAxis::X);
	const double Across = Side * (Facing | Transverse);
	// Compare the palm and the throat in the same perpendicular plane.
	// In a corner the palm can be well to one side of the visible crack.
	const double Offset = (P.Y - .5 * (Section.X + Section.Y)) * Transverse.Y + (P.X - BearingX) * Transverse.X;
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
		const double ThumbZ = -Side * (Palm.GetUnitAxis(EAxis::Y) | Tangent);
		if ((Forward | Into) < .55 || FMath::Abs(ThumbZ) < .64 * FVector::VectorPlaneProject(Forward, Tangent).Size()) return EClimbGrip::Free;
		const FTransform Entry = GuideFingers(Crack, Palm, Tangent);
		if (!Crack.IsOpen(Entry.GetLocation().Z)) return EClimbGrip::Free;
		for (int32 I = 0; I < 4; ++I)
		{
			FVector Pad;
			if (!InsertFinger(Crack, Entry, I, bLeft, Transverse.Y, Pad)) continue;
			Hit.Pads[I] = Pad;
			Hit.FingerDepth[I] = float(Crack.Inset(Pad) / Into.X);
			Hit.Point += Pad;
			++Hit.FingerCount;
		}
		if (Hit.FingerCount < 2) return EClimbGrip::Free;
		Hit.Point /= Hit.FingerCount;
		Hit.DepthCm = float(Crack.Inset(Hit.Point) / Into.X);
		Hit.bThumbDown = ThumbZ < 0.;
		Hit.WristAxis = Forward;
		Palm.SetRotation(Entry.GetRotation());
		P = Entry.GetLocation();
		Grip = EClimbGrip::FingerJam;
	}
	else
	{
		const double EndOn = Facing | Into;
		const double Difference = FMath::Abs(EndOn) - FMath::Abs(Across);
		const bool bEndOn = FMath::Abs(Difference) < .09 && IsJam(Previous)
			? IsFist(Previous) : Difference >= 0.;
		const bool bFist = bEndOn && Width >= FClimbContact::FistWidthCm;
		// At an offwidth the hand cannot span the opening, even with the
		// thumb stacked. Let the fingers try the lip or a neighbouring
		// block instead of consuming the squeeze with an impossible jam.
		// A narrower mouth still needs actual opposition inside the slot.
		if (Width > (bFist ? 10.5 : 8.5)) return EClimbGrip::Free;
		Grip = bFist ? (Width >= 8.55 ? EClimbGrip::ThumbFistStack : EClimbGrip::FistJam) : EClimbGrip::HandJam;
		Hit.bThumbDown = bEndOn ? EndOn < 0. : Across > 0.;
		// Stop at the back wall. Never move a shallow placement farther in.
		const double Extent = bFist ? 5. : 12. * FMath::Max(0., Forward.X);
		const double EndZ = P.Z + (bFist ? 5. : 12.) * Forward.Z;
		const double Back = FMath::Min(MouthX + Crack.DepthAt(P.Z), Crack.MouthX(EndZ) + Crack.DepthAt(EndZ));
		P += Into * (FMath::Min(0., Back - 1. - Extent - P.X) / Into.X);
		const FTransform Frame(Palm.GetRotation(), P);
		const FVector Heel = Frame.TransformPosition(FVector(-2.2, -2.1 * Side, -1.));
		Hit.ThenarDepth = Heel.Z >= 0. && Heel.Z < Crack.Height && Crack.IsOpen(Heel.Z) ? float(Crack.Inset(Heel) / Into.X) : -2.f;
		double Pressure = 0.;
		for (int32 I = 0; I < 4; ++I)
		{
			const FVector Knuckle = Frame.TransformPosition(FingerBase(I, bLeft));
			// With the palm facing the player, the knuckle enters first.
			// Turn it out and the curled first joint leads instead.
			const FVector Bearing = bFist ? (EndOn > 0. ? Knuckle + Facing * 2.4 : Knuckle)
				: Knuckle + Forward * 1.5;
			const double Depth = Crack.Inset(Bearing);
			if (Depth <= 0. || Depth > Crack.DepthAt(Bearing.Z)) continue;
			const double Margin = Transverse.Y * Clearance(Crack, Bearing);
			if (Margin < -.6) continue;
			Hit.Point += Bearing;
			Hit.FingerDepth[I] = float(Depth / Into.X);
			Pressure += FMath::Clamp(Margin + .6, 0., 1.);
			++Hit.FingerCount;
		}
		if (Transverse.Y * Clearance(Crack, P) < .15 || FMath::Square(Across) + FMath::Square(EndOn) < .08)
			return EClimbGrip::Free;
		if (Hit.FingerCount < 2)
		{
			// Start threading/curling the fingers as they reach the mouth.
			// Until a second pressure point enters, the hand carries no weight.
			if (P.X > MouthX || P.X < MouthX - (Extent + 1.)) return EClimbGrip::Free;
			Out = Hit;
			return Grip;
		}
		Hit.Point /= Hit.FingerCount;
		Hit.DepthCm = float(Crack.Inset(Hit.Point) / Into.X);
		const double Centre = FMath::Clamp(1. - FMath::Square(Offset / (.55 * Width)), 0., 1.);
		const double Alignment = bFist ? FMath::Abs(EndOn) : FMath::Abs(Across);
		Hit.Quality = JamQuality(Grip, Hit) * float(Centre * (.3 + .7 * Alignment) * (.45 + .55 * Pressure / 4.));
	}
	if (Grip == EClimbGrip::FingerJam)
	{
		// A narrowing just below the fingers provides a little extra purchase.
		const double BelowZ = Hit.Point.Z - 6.;
		const FVector2D Below = Crack.Section(Crack.MouthX(BelowZ) + 1.5, BelowZ);
		const float Neck = FMath::Clamp(float(Width - (Below.Y - Below.X) * Tangent.Z * Crack.InsertionAxis(BelowZ).X) / .3f, 0.f, 1.f);
		Hit.NeckSupport = Crack.LoadsOverLip() ? 1.f : .9f + .1f * Neck;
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
	// Use a uniform slot to isolate technique limits from the many
	// different tapers and chips along the playable cracks.
	auto Preview = [](float Width, bool bFist)
	{
		const FClimbCrack::FStation Section[] = {{0, 0, Width, 0, 26}, {100, 0, Width, 0, 26}};
		const FClimbCrack Slot{0, 0, 100, FClimbCrack::EProfile::Cross, Section};
		FTransform Palm = FTransform(bFist ? FRotator(73., 0., 0.) : FRotator(19., 0., 90.),
			FVector(7., 0., 50.)) * Slot.Frame();
		FClimbContact Touch;
		return FClimbingHand::MeasureJam(Palm, false, EClimbGrip::Free, Touch, EClimbLevel::Hallinden, &Slot);
	};
	TestTrue(TEXT("A nine centimetre slot takes a stack but exceeds hand span"),
		Preview(9.f, true) == EClimbGrip::ThumbFistStack && Preview(9.f, false) == EClimbGrip::Free);
	TestTrue(TEXT("Neither orientation claims an offwidth"),
		Preview(12.f, false) == EClimbGrip::Free && Preview(12.f, true) == EClimbGrip::Free);
	return true;
}
#endif
