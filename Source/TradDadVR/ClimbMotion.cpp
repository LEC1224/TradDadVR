#include "ClimbMotion.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "ClimbCrack.h"
#include "ClimbLedges.h"
#include "ClimbRope.h"
#include "Josemity.h"

namespace
{
bool UsesEdgePads(EClimbGrip Grip)
{
	return Grip == EClimbGrip::Ledge || Grip == EClimbGrip::Undercling ||
		Grip == EClimbGrip::Sidepull || Grip == EClimbGrip::Gaston;
}

// Measure a body-length section once at the catch. A shelf's upward normal
// says little about the wall below it. Inside a jam use the mouth, not the
// opposing walls or the back of the slot. +X recedes away from the player.
float TerrainLoad(const AClimbingCrag& Wall, const FClimbAnchor& Hand)
{
	const FVector& P = Hand.Contact.Point;
	const FClimbCrack& Crack = FClimbCrack::NearestAt(P, Wall.GetClimbLevel());
	const double Top = FMath::Min(P.Z + 30., double(Crack.Height));
	const double Bottom = FMath::Max(0., Top - 130.);
	auto Depth = [&](double Z)
	{
		return IsJam(Hand.Grip) && !Hand.Contact.Cross ? Crack.MouthX(Z) : Wall.FaceDepth(FVector(P.X, P.Y, Z));
	};
	const float Slope = float((Depth(Top) - Depth(Bottom)) / FMath::Max(1., Top - Bottom));
	return FMath::Clamp(1.f - 2.8f * Slope, .62f, 1.65f);
}

// When the fingertips meet solid rock, bend about the tracked wrist only
// as much as required to clear the wall. Keep the sleeve on its original axis.
void Brace(FTransform& Frame, FClimbContact& Hit)
{
	const FVector Forward = Frame.GetUnitAxis(EAxis::X);
	const FVector Wrist = Frame.GetLocation() - Forward * FClimbingHand::WristToPalmCm;
	const double Distance = (Wrist - Hit.Point) | Hit.Normal;
	const double Limit = FMath::Clamp((Distance - 1.55) / (FClimbingHand::WristToPalmCm + 12.9), 0., 1.);
	const double Into = -(Forward | Hit.Normal);
	if (Into <= Limit) return;
	// At normal incidence the back of the hand disambiguates which way to bend.
	FVector Along = FVector::VectorPlaneProject(Forward, Hit.Normal);
	if (Into > .9)
	{
		Along += FVector::VectorPlaneProject(Frame.GetUnitAxis(EAxis::Z), Hit.Normal) *
			FMath::SmoothStep(.9, 1., Into);
	}
	Along = Along.GetSafeNormal(UE_DOUBLE_SMALL_NUMBER, FVector::UpVector);
	const FVector Axis = Along * FMath::Sqrt(1. - Limit * Limit) - Limit * Hit.Normal;
	Hit.WristAxis = Forward;
	Frame.SetRotation(FQuat::FindBetweenNormals(Forward, Axis) * Frame.GetRotation());
	Frame.SetLocation(Wrist + Axis * FClimbingHand::WristToPalmCm);
}
}

FClimbInput FClimbInput::FromController(const FTransform& Grip, const FTransform& Surface, bool bLeft, float Squeeze)
{
	// OpenXR grip_surface points along the extended index finger. When the runtime
	// only provides grip, UE aliases Palm to it and +X runs along the handle instead.
	const bool bHandle = Surface.GetRotation().Equals(Grip.GetRotation(), .001);
	const FVector Fingers = bHandle ? -Grip.GetRotation().GetAxisZ() : Surface.GetRotation().GetAxisX();
	const FVector Back = Surface.GetRotation().GetAxisY() * (bLeft ? -1. : 1.);
	const FQuat Rotation = FRotationMatrix::MakeFromXZ(Fingers, Back).ToQuat();
	// Estimate the wrist from the centre of the palm surface. Allow an extra
	// handle radius when all we have is the centre of the controller.
	const FVector Palm = Surface.GetLocation() + Back * (bHandle ? 3. : 1.45);
	return {Palm, Squeeze, true, Rotation, Grip.GetLocation() - Palm};
}

void FClimbAnchor::BeginPull(double OriginZ, double PalmAboveEyes)
{
	// How far below eye level this palm can finish the pull, in cm.
	// Fix the limit at the catch so ducking or rolling the wrist can't move it.
	double Depth = 45.;
	if (IsHandOrFistJam()) Depth = Contact.bThumbDown ? 36. : 58.;
	else if (Grip == EClimbGrip::Undercling) Depth = 58.;
	else if (Grip == EClimbGrip::FingerJam) Depth = 52.;

	GripAnchorZ = OriginZ + LastGrip.Z;
	PressStartZ = LastGrip.Z;
	MaxOriginZ = OriginZ + FMath::Max(0., PalmAboveEyes + Depth);
}

bool FClimbAnchor::UpdateFingerLock(const FClimbInput& Sample, const FVector& Palm, bool bLeft, EClimbLevel Level)
{
	// Extract signed twist about the finger axis from the raw controller
	// delta. Swinging the elbow or flexing the virtual wrist adds no roll.
	const FQuat Relative = EntryController.Inverse() * Sample.Rotation;
	const double Roll = FMath::UnwindDegrees(FMath::RadiansToDegrees(2. * FMath::Atan2(Relative.X, Relative.W)));
	const double Turn = FMath::Abs(Roll);
	// Follow the original slot as the wrist turns past nearby branches.
	const FClimbCrack& Crack = EntryPads.Cross ? *EntryPads.Cross : FClimbCrack::NearestAt(FingerEntry.GetLocation(), Level);
	const FTransform Frame = Crack.Frame();
	const FQuat EntryRotation = Frame.InverseTransformRotation(FingerEntry.GetRotation());
	const FVector Entry = Frame.InverseTransformPosition(FingerEntry.GetLocation());
	if (!Crack.IsOpen(Entry.Z)) return false;
	const FVector Travel = Frame.InverseTransformVectorNoScale(Palm + Sample.GripOffset - EntryGrip);
	const FVector Into = Crack.InsertionAxis(Entry.Z);
	const FVector Across = FVector::UpVector ^ Into;
	const double Feed = Travel | Into;
	const double Drift = Travel | Across;
	const double PalmDepth = Crack.Inset(Frame.InverseTransformPosition(Palm));
	if (Turn < 6. || Turn > 115. || PalmDepth < -13. || PalmDepth > Crack.DepthAt(Entry.Z) ||
		FMath::Abs(Drift) > 4. || FMath::Abs(Travel.Z) > 11.) return false;
	// A little roll while feeding the fingers must not pin the first few
	// millimetres of insertion. Keep measuring until the pads start to bite.
	if (Feed > .08 && (Turn < 16. || EntryPads.DepthCm < 1.5f)) return false;

	// The virtual palm sweeps a circle around the controller while twisting.
	// Measure the drop from the handle so this arc neither helps nor fights
	// the gesture on an inverted hand. Ignore motion of the rig.
	Contact = EntryPads;
	if (Crack.IsCross()) Contact.TransformJam(Frame.Inverse());
	const double Mid = Contact.Point.Z;
	constexpr double LockDegrees = 25.;
	const double Twist = FMath::Clamp((Turn - 6.) / (Contact.bTwistOnly ? LockDegrees - 6. : 18.), 0., 1.);
	Contact.FingerTwist = float(Twist);
	if (Contact.bTwistOnly)
	{
		// Lowering the wrist here would pull the fingers out of the ceiling.
		Contact.FingerLock = Turn >= LockDegrees - UE_DOUBLE_KINDA_SMALL_NUMBER ? 1.f : 0.f;
	}
	else
	{
		const double Drop = FMath::SmoothStep(.4, 2.8, EntryWristZ - (Sample.Wrist().Z + Sample.GripOffset.Z));
		Contact.FingerLock = float(FMath::Min(Twist, Drop));
	}

	// Roll the hand visibly as the pads cam against opposite walls, even
	// before lowering the wrist. The inserted fingers resist further roll.
	const double Set = Contact.bTwistOnly ? 0. : Contact.FingerLock;
	const double Angle = FMath::DegreesToRadians(19. * Set);
	const FQuat Pivot(-Across, Angle);
	const FQuat TwistPose(FVector::ForwardVector, FMath::DegreesToRadians(14. * Twist * FMath::Sign(Roll)));
	const FQuat Rotation = Pivot * EntryRotation * TwistPose;
	const FVector Lever = EntryRotation.GetAxisX() * 4.;
	FVector P = Entry + Lever - Pivot.RotateVector(Lever);
	P += Into * FMath::Min(0., Feed + .35) + Across * (.18 * Drift);
	P.Z += FMath::Clamp(Travel.Z * .18, -1., 1.);
	if (!Crack.IsOpen(P.Z)) return false;
	const FVector Web = 4.7 * Rotation.GetAxisX();
	P.X = FMath::Min(P.X, Crack.MouthX(P.Z + Web.Z) - FMath::Max(0., Web.X));
	const FTransform LocalPalm(Rotation, P);

	// Torque seats the upper and lower pads against opposing faces. Keep
	// their height and limit the sideways travel to what the twist permits.
	const bool bUpperRight = Roll < 0.;
	FVector Sum = FVector::ZeroVector;
	Contact.FingerCount = 0;
	for (int32 I = 0; I < 4; ++I)
	{
		float& Depth = Contact.FingerDepth[I];
		if (Depth <= 0.f) continue;
		FVector& Pad = Contact.Pads[I];
		if (!Crack.IsOpen(Pad.Z))
		{
			Depth = 0.f;
			continue;
		}
		const FVector2D Slot = Crack.Section(Pad.X, Pad.Z);
		const bool bRight = (Pad.Z > Mid) == bUpperRight;
		const double Edge = bRight ? Slot.Y - .46 / Into.X : Slot.X + .46 / Into.X;
		const double Arc = FMath::Min(2., Depth * .4) * Twist;
		Pad.Y += FMath::Clamp(Edge - Pad.Y, -Arc, Arc);
		const FVector Base = LocalPalm.TransformPosition(FClimbingHand::FingerBase(I, bLeft));
		const FVector Delta = Pad - Base;
		const double Run = FMath::Square(FClimbingHand::FingerLength(I)) - Delta.Y * Delta.Y - Delta.Z * Delta.Z;
		Pad.X = FMath::Min(Pad.X, Base.X + FMath::Sqrt(FMath::Max(0., Run)));
		const double Inset = Crack.Inset(Pad);
		if (Run <= 0. || Inset < .25 || Inset > Crack.DepthAt(Pad.Z))
		{
			Depth = 0.f;
			continue;
		}
		Depth = float(Inset / Into.X);
		Sum += Pad;
		++Contact.FingerCount;
	}
	if (Contact.FingerCount < 2) return false;
	Contact.Point = Sum / Contact.FingerCount;
	Contact.DepthCm = float(Crack.Inset(Contact.Point) / Into.X);
	Contact.Quality = FClimbingHand::JamQuality(EClimbGrip::FingerJam, Contact);
	PalmWorld = LocalPalm * Frame;
	if (Crack.IsCross()) Contact.TransformJam(Frame);
	return true;
}

void FClimbShakeOut::Update(const FVector& Grip, const FVector& Head, float Dt)
{
	// The belt sits about 50 cm below the eyes. Allow the hand to hang
	// past it, even when the player crouches or stands on a different ledge.
	const FVector Reach = Grip - Head;
	if (Reach.Z > -42. || Reach.Z < -100. || Reach.SizeSquared2D() > FMath::Square(55.) ||
		Dt <= 0.f || Dt > .1f)
	{
		*this = {};
		return;
	}

	// Measure excursions from each turning point in any direction. The
	// distance rejects jitter, and two quick reversals rule out a single
	// reach to the hip and back. Holding still lets the boost expire.
	constexpr double Stroke = 3.; // cm
	constexpr float Window = .30f; // allow some variation at two shakes per second
	if (Elapsed < 0.f || Elapsed + Dt > Window)
	{
		*this = {};
		Peak = Grip;
		Elapsed = 0.f;
		return;
	}
	Elapsed += Dt;
	const FVector Travel = Grip - Peak;
	// The first sample may be in the middle of a stroke. Establish
	// direction over half the distance, then require full reversals.
	if (Direction.IsZero())
	{
		if (Travel.SizeSquared() < FMath::Square(.5 * Stroke)) return;
	}
	else
	{
		const double Along = Travel | Direction;
		if (Along > 0.) Peak = Grip;
		if (Along > -Stroke) return;
		++Reversals;
	}
	Direction = Travel.GetSafeNormal();
	Peak = Grip;
	Elapsed = 0.f;
}

void FClimbAnchor::UpdateGrip(bool bSharingLoad, float Reserve, float Dt, bool bResting, float Endurance,
	float Stress, float PullCost)
{
	// Each forearm recovers independently. Sharing weight lightens a poor hold,
	// but a pair of small crimps will still tire both hands.
	float Rate = ShakeOut.IsActive() ? .50f : .10f;
	if (IsHolding())
	{
		constexpr float Neutral = .68f;
		const float Recovery = .06f * FMath::Max(0.f, Contact.Quality - Neutral) / (1.f - Neutral);
		// The thumb takes some of the load off the fingers. Keep the
		// measured purchase for balance, rests and the cost of the edge.
		const float Strain = .17f * FMath::Max(0.f, 1.f - Contact.Quality / Neutral) *
			(Contact.bFullCrimp ? .68f : 1.f);
		// Even a jug becomes hard to keep at exhaustion. Never forcibly
		// detach both hands when the shared reserve reaches zero.
		const float Fatigue = 1.f - Reserve;
		Rate = Recovery * FMath::SmoothStep(.08f, .55f, Reserve)
			- (Strain * (1.f + Fatigue) + .105f * Fatigue * Fatigue * Fatigue) * (bSharingLoad ? .57f : 1.f);
		// Pushing out with a raised elbow costs the working arm even
		// when the crack lip is deep enough to rest on as a sidepull.
		if (Grip == EClimbGrip::Gaston) Rate -= .085f * (bSharingLoad ? .57f : 1.f);
		// A settled stance takes most of the load off the fingers.
		if (bResting) Rate = .024f + .08f * Rate;
	}
	// White-knuckling a runout costs even a good jam. A released arm can
	// still shake out, but needs protection to recover at its normal rate.
	if (IsHolding()) Rate -= Stress * (bSharingLoad ? .17f : .25f);
	else Rate *= 1.f - .84f * Stress;
	float Change = Rate * Dt;
	if (IsHolding()) Change -= PullCost;
	if (Change < 0.f) Change /= Endurance;
	GripStrength = FMath::Clamp(GripStrength + Change, 0.f, 1.f);
	if (IsHolding() && GripStrength <= 0.f)
	{
		Grip = EClimbGrip::Free;
		Contact.bFullCrimp = false;
		bNeedsRelease = true;
	}
}

void FClimbMotion::SetMaxStamina(float Points)
{
	if (!FMath::IsFinite(Points) || Points < 1.f) return;
	Stamina = StaminaFraction() * Points;
	MaxStamina = Points;
}

void FClimbMotion::SetBoldness(float Multiplier)
{
	if (FMath::IsFinite(Multiplier) && Multiplier >= 1.f) Boldness = Multiplier;
}

void FClimbMotion::UpdateFear(const FClimbRope* Rope, const FVector& Head, float Dt)
{
	if (Rope && Rope->IsTopRope())
	{
		Fear = Panic = PanicTarget = 0.f;
		return;
	}
	float Target = 0.f;
	PanicTarget = 0.f;
	if (!HasFooting() && !IsMantling() && !(Rope && Rope->bHanging))
	{
		// Near the ground a bad clip should never feel worse than no clip.
		// Once protected, measure the runout from the harness to the same
		// basket used for the catch, even on a pitch high above the valley.
		const float Height = float(Origin.Z - GroundZ) / Boldness;
		Target = FMath::SmoothStep(35.f, 395.f, Height);
		// Even a bold climber still feels exposed on a long pitch. Keep
		// the ordinary fear curve separate from the onset of panic.
		const float Scale = bUseSkills ? FMath::Lerp(1.f, Boldness, .75f) : Boldness;
		const float Start = bUseSkills ? 310.f : 450.f;
		const float Span = bUseSkills ? 340.f : 400.f;
		PanicTarget = FMath::SmoothStep(Start, Start + Span, float(Origin.Z - GroundZ) / Scale);
		if (Rope && Rope->AnchorClip != INDEX_NONE)
		{
			const double TieZ = FClimbRope::Tie(Origin + Head, BodyRotation).Z;
			const float Above = float(TieZ - Rope->Anchor.Z) / Boldness;
			const float Doubt = (1.f - Rope->Confidence) / Boldness;
			const float Runout = FMath::SmoothStep(10.f, 560.f - 300.f * Doubt, Above);
			Target = FMath::Min(Target, FMath::Lerp(.48f * Doubt * Doubt, 1.f, Runout));
			const float Onset = Start + 90.f - 160.f * Doubt;
			PanicTarget = FMath::Min(PanicTarget, FMath::SmoothStep(Onset, Onset + Span, float(TieZ - Rope->Anchor.Z) / Scale));
		}
	}
	// Let exposure build over a couple of moves. A clip provides faster relief.
	const float Speed = Target > Fear ? 1.35f : 2.8f;
	Fear = FMath::Lerp(Target, Fear, FMath::Exp(-Speed * Dt));
	Panic = FMath::Lerp(PanicTarget, Panic, FMath::Exp(-(PanicTarget > Panic ? 1.6f : 3.6f) * Dt));
	if (Panic < .001f && PanicTarget == 0.f) Panic = 0.f;
	if (Fear < .001f && Target == 0.f) Fear = 0.f;
}

// The same arm extension and purchase that affect fatigue also affect
// balance. Score the whole stance, including unequal holds and jams.
struct FClimbMotion::FRestStance
{
	int32 Count = 0;
	float Terrain = 0.f;
	float Support = 0.f;
	bool bGood = true, bTracked = false;

	void Add(const FClimbAnchor& Hand, float Extension, bool bTracking)
	{
		if (Hand.MissingTime > .05f) return;
		bTracked = bTracked || bTracking;
		++Count;
		const bool bRoof = Hand.Contact.Cross && Hand.Contact.Cross->SlotFrame &&
			Hand.Contact.Cross->Frame().GetUnitAxis(EAxis::X).Z > .5;
		Terrain = FMath::Max(Terrain, bRoof ? 1.65f : Hand.TerrainLoad);
		const float Quality = Hand.Contact.Quality;
		bGood = bGood && Quality >= .55f; // Original Sandbox foothold check.
		Support += .78f * Quality + .22f * (Extension - .5f);
	}

	EClimbRest Balance(EClimbRest Feet, int32 Skill, float Pressure, float& Recovery) const
	{
		// In Technique levels, two typical good holds cost about three on
		// vertical rock. A gentle slab saves one and a roof adds two.
		const float Step = Feet == EClimbRest::Shelf ? 1.65f : Feet == EClimbRest::Corner ? 1.05f :
			Feet == EClimbRest::Brace ? .75f : 0.f;
		const float Footing = Step * (1.f - FMath::SmoothStep(1.05f, 1.6f, Terrain));
		if (Count < 2 && Footing <= 0.f) return EClimbRest::None;
		const float Demand = 3.85f + 3.f * (Terrain - 1.f) - Support - Footing + FMath::Square(Pressure);
		const float Margin = Skill - Demand;
		if (Margin < 0.f) return EClimbRest::None;
		Recovery = (4.f + 2.f * Footing / 1.65f) * (.65f + .35f * FMath::SmoothStep(0.f, 1.5f, Margin));
		if (Footing <= 0.f) return EClimbRest::Brace;
		return Feet == EClimbRest::Shelf ? Feet : EClimbRest::Corner;
	}
};

void FClimbMotion::CheckRest(const AClimbingCrag& Wall, const FVector& Head, float Dt, const FRestStance& Stance)
{
	const FVector Feet = Origin + FVector(Head.X, Head.Y, 0.);
	// Looking sideways or leaning in to inspect gear is not a pull.
	const bool bMoved = FMath::Abs(Feet.Z - RestFeet.Z) > 8. ||
		FVector::DistSquared2D(Feet, RestFeet) > FMath::Square(16.);
	const float Pressure = bUseSkills ? FMath::Max(Fear, PanicTarget) : 0.f;
	if (!Stance.bTracked || HasFooting() || Pressure >= .95f || (StillTime > 0.f && bMoved))
	{
		StillTime = 0.f;
		Rest = EClimbRest::None;
		return;
	}
	if (StillTime == 0.f)
	{
		RestFeet = Feet;
		bMissedStep = false;
	}
	const bool bBraced = Stance.Count == 2 && (bUseSkills || Stance.bGood);
	const float Delay = bUseSkills ? 1.35f - .12f * Technique + 2.4f * FMath::Square(Pressure) :
		(bBraced ? .75f : 1.05f);
	StillTime += Dt;
	if (StillTime >= Delay || (Rest == EClimbRest::Brace && !bBraced))
	{
		const auto Step = Wall.FootSupport(Feet, bUseSkills || bBraced);
		const auto Support = bUseSkills ? Stance.Balance(Step, Technique, Pressure, RestRate) : Step;
		// Ignore one missed sample at a lip, never movement or a lost hand.
		if (Support != EClimbRest::None || bMissedStep || (Rest == EClimbRest::Brace && !bBraced))
			Rest = Support;
		bMissedStep = Support == EClimbRest::None;
		StillTime = Delay - .2f;
	}
}

void FClimbMotion::UpdateEffort(const AClimbingCrag& Wall, const FClimbInput (&Input)[2], const FVector& Head,
	float PullSpeed, float Dt, float Rise)
{
	if (bUnlimitedEndurance)
	{
		Stamina = MaxStamina;
		Exertion = 0.f;
		for (auto& Hand : Hands) Hand.GripStrength = 1.f;
		return;
	}
	FRestStance Stance;
	const bool bSharing = Hands[0].IsHolding() && Hands[1].IsHolding();
	float Load = 0.f;
	for (int32 I = 0; I < 2; ++I)
	{
		FClimbAnchor& Hand = Hands[I];
		if (!Hand.IsHolding()) continue;
		const FVector Shoulder = Head + BodyRotation.RotateVector(FVector(0., I ? 18. : -18., -20.));
		const FVector Arm = Input[I].Wrist() - Shoulder;
		// No elbow tracker. Treat a short shoulder-to-wrist distance as a
		// lock-off and use a neutral estimate during brief tracking loss.
		const float Extension = Input[I].bTracked ? float(FMath::SmoothStep(32., 65., Arm.Size())) : .5f;
		if (Hand.IsHandOrFistJam() && Input[I].bTracked)
		{
			const float ThumbBonus = Hand.Contact.bThumbDown
				? float(FMath::SmoothStep(48., 66., Arm.Size()) * FMath::SmoothStep(0., 30., Arm.Z)) : 0.f;
			Hand.Contact.Quality = FMath::Min(1.f, Hand.Purchase * (1.f + .14f * ThumbBonus));
		}
		Stance.Add(Hand, Extension, Input[I].bTracked);
		const float Hold = .35f + 1.55f * (1.f - Hand.Contact.Quality);
		Load += Hold * FMath::Lerp(1.48f, .66f, Extension) * Hand.TerrainLoad *
			(Hand.Contact.bFullCrimp ? 1.45f : 1.f);
	}
	CheckRest(Wall, Head, Dt, Stance);
	Exertion = 0.f;
	const bool bSupported = IsResting() || bOnLedge;
	const float Stress = FMath::Square(Panic);
	// Charge the actual rise against the current runout, even on a pull
	// faster than the mask and breathing can react. Clipping or descending
	// stops that charge immediately. Neither hand swaps nor rests erase it.
	const float ExposedRise = bUseSkills ? FMath::Square(PanicTarget) * FMath::Max(0.f, Rise) : 0.f;
	if (bSupported && Load > 0.f)
	{
		float Rate = bOnLedge || Rest == EClimbRest::Shelf ? 6.f : Rest == EClimbRest::Corner ? 5.f : 4.f;
		if (bUseSkills && !bOnLedge)
			Rate = RestRate * (.55f + .11f * Technique) * (1.f - .75f * FMath::Square(Fear));
		Stamina = FMath::Min(MaxStamina, Stamina + Rate * Dt);
	}
	else if (Load > 0.f)
	{
		// Average the two support costs with a modest benefit for sharing.
		// Normal pulls pay for time under tension. Explosive pulls also pay
		// per centimetre, so rushing the same move doesn't make it cheaper.
		const float Burst = .029f * PullSpeed * FMath::SmoothStep(75.f, 185.f, PullSpeed);
		const float Effort = Load * (bSharing ? .4f : 1.f) + Burst;
		Exertion = FMath::Min(1.f, Effort / 2.8f);
		const float Tension = FMath::Lerp(.62f, 2.1f, Fear * Fear) + 1.8f * Stress;
		const float Tired = bUseSkills ? 1.f / GripDuration : 1.f;
		const float Drain = (Effort * Tension + 3.f * Stress) * Dt;
		Stamina = FMath::Max(0.f, Stamina - Drain - Tired * (.085f * ExposedRise +
			(bUseSkills ? .012f * FMath::Max(0.f, Rise) : 0.f)));
	}
	else if (HasFooting())
	{
		Stamina = FMath::Min(MaxStamina, Stamina + 6.f * Dt);
	}
	// Both skills at the cap let the climber work through panic. Vision,
	// breathing and stamina costs still apply, and a long pause is costly.
	const float GripStress = bUseSkills ? Stress * (bRunoutMastery ? .36f : 1.f) : 0.f;
	const float PullCost = (bRunoutMastery ? .00105f : .0054f) * ExposedRise;
	for (FClimbAnchor& Hand : Hands)
		Hand.UpdateGrip(bSharing, StaminaFraction(), Dt, bSupported, GripDuration, GripStress, PullCost);
}

void FClimbMotion::Place(bool bSummit)
{
	const FVector Destination = bSummit ? Landing : Base;
	const float Capacity = MaxStamina;
	const float Duration = GripDuration;
	const float Courage = Boldness;
	const bool bSkills = bUseSkills;
	const bool bMastery = bRunoutMastery;
	const int32 Skill = Technique;
	*this = FClimbMotion();
	SetMaxStamina(Capacity);
	SetBoldness(Courage);
	GripDuration = Duration;
	bUseSkills = bSkills;
	bRunoutMastery = bMastery;
	Technique = Skill;
	bOnTop = bSummit;
	Origin = Destination;
}

void FClimbMotion::Stand()
{
	Rest = EClimbRest::None;
	StillTime = 0.f;
	Origin = Landing;
	BodyRotation = FQuat::Identity;
	bOnLedge = true;
	Exertion = 0.f;
	EdgeWarning = 0.f;
	FallSpeed = 0.;
	UnheldTime = 0.f;
	// Release the lip without granting a fresh pair of arms. Free hands
	// recover normally, and a held grip cannot catch the back wall.
	for (FClimbAnchor& Hand : Hands)
	{
		const float GripStrength = Hand.GripStrength;
		const bool bSqueezing = Hand.bSqueezing;
		Hand = FClimbAnchor();
		Hand.GripStrength = GripStrength;
		Hand.bNeedsRelease = bSqueezing;
	}
}

EClimbTransition FClimbMotion::FindMantle(const AClimbingCrag& Wall, const FVector& Head)
{
	const FVector Eye = Origin + Head;
	const auto Ledges = ClimbLedges::For(Wall.GetClimbLevel());
	for (const FClimbAnchor& Hand : Hands)
	{
		if (!Hand.IsHolding() || Hand.MissingTime > 0.f) continue;
		const FVector& Hold = Hand.Contact.Point;
		// A planted palm stays on the rock. Measure the controller below
		// the eyes before the other arm's reach stop or averaging can mask it.
		constexpr double Chest = 31.;
		const bool bPress = Head.Z - Hand.LastGrip.Z >= Chest && Hand.PressStartZ - Hand.LastGrip.Z >= 8.;
		auto ClearsLip = [&](double Z)
		{
			if (Hold.Z < Z - 38.) return false;
			if (Eye.Z >= Z + Chest) return true;
			// A hand on the lip can press from overhead even if the other
			// hand pins the rig. On a lower hold, first see over the edge.
			return bPress && (Eye.Z > Z || (Hold.Z >= Z - 12. && Eye.Z >= Z - 45.));
		};
		for (int32 I = 0; I < Ledges.Num(); ++I)
		{
			const double Z = Ledges[I];
			if (Origin.Z >= Z || Hold.Z > Z + 2. || !ClearsLip(Z)) continue;
			const FVector Shelf = Wall.StandingBase(I);
			if (FMath::Abs(Hold.Y - Shelf.Y) > ClimbLedges::HalfWidth ||
				FMath::Abs(Eye.Y - Shelf.Y) > ClimbLedges::HalfWidth || Hold.X > Shelf.X) continue;
			Landing = Shelf;
			return EClimbTransition::Stand;
		}
		const FVector Rim = Wall.RimAt(Hold.Y);
		if (ClearsLip(Rim.Z))
		{
			Landing = FVector(Rim.X + 110., Rim.Y, Rim.Z);
			return EClimbTransition::TopOut;
		}
	}
	return EClimbTransition::None;
}

void FClimbMotion::BeginMantle(bool bSummit)
{
	Rest = EClimbRest::None;
	StillTime = 0.f;
	MantleStart = Origin;
	MantleTime = 0.;
	bMantleToSummit = bSummit;
	UnheldTime = EdgeWarning = 0.f;
	for (int32 I = 0; I < 2; ++I)
	{
		Planted[I].Reset();
		if (Hands[I].IsHolding()) Planted[I] = Hands[I].PalmWorld;
	}
}

void FClimbMotion::Mantle(const FClimbInput (&Input)[2], float Dt)
{
	// Give the press and the step their own travel times. A high pull
	// needs more lift before crossing, even when starting close to the lip.
	constexpr double Speed = 135.; // cm/s before easing
	const double Lift = FMath::Max(.8, (Landing.Z - MantleStart.Z) / Speed);
	const double StepStart = .6 * Lift;
	const double Finish = FMath::Max(Lift, StepStart + FMath::Max(.72, FVector::Dist2D(MantleStart, Landing) / Speed));
	MantleTime = FMath::Min(Finish, MantleTime + FMath::Clamp(Dt, 0.f, .05f));
	Origin = FMath::Lerp(MantleStart, Landing, FMath::SmoothStep(StepStart, Finish, MantleTime));
	Origin.Z = FMath::Lerp(MantleStart.Z, Landing.Z, FMath::SmoothStep(0., Lift, MantleTime));
	const double Release = FMath::SmoothStep(.24 * Lift, StepStart, MantleTime);
	for (int32 I = 0; I < 2; ++I)
	{
		FClimbAnchor& Hand = Hands[I];
		const FClimbInput& Sample = Input[I];
		// Keep the initial contact stable through a release or occlusion.
		if (Hand.IsHolding() && Release == 0.) continue;
		Hand.Grip = Hand.Preview = EClimbGrip::Free;
		Hand.Contact = {};
		Hand.ShakeOut = {};
		Hand.bNeedsRelease = !Sample.bTracked || Sample.Squeeze >= .26f;
		if (!Sample.bTracked) continue;
		const FTransform Tracked(Sample.Rotation, Origin + Sample.Palm);
		Hand.PalmWorld = Tracked;
		if (Planted[I] && Release < 1.) Hand.PalmWorld.Blend(*Planted[I], Tracked, Release);
	}
	if (MantleTime < Finish) return;
	Origin = Landing;
	bOnTop = bMantleToSummit;
	bOnLedge = !bOnTop;
	MantleTime = -1.;
}

void FClimbMotion::Walk(const AClimbingCrag& Wall, const FVector& Head, const FVector& Travel)
{
	if (!CanWalk() || Travel.IsNearlyZero()) return;
	// Small steps keep a slow frame from crossing a tree or a narrow ledge.
	const int32 Steps = FMath::Max(1, FMath::CeilToInt(Travel.Size2D() / 4.));
	const FVector Step = Travel / Steps;
	auto TryStep = [&](double X, double Y)
	{
		FVector Feet = Origin + FVector(X, Y, 0.);
		if (bOnLedge)
		{
			// A stick moves the feet. The 40 cm allowance is for leaning.
			if (Wall.LedgeOverhang(Landing, Feet) > 0. ||
				Feet.X > Landing.X - ClimbLedges::Inset + ClimbLedges::Depth - 18.) return false;
		}
		else
		{
			// Leave the feet at the crossing height for Step to start the
			// fall. Never snap to the valley or slide along an invisible wall.
			if (Wall.EdgeOverhang(Feet, bOnTop) > 0.)
			{
				Origin = Feet;
				bWalked = true;
				return true;
			}
			double Floor;
			if (!Wall.WalkHeight(Feet, bOnTop, Floor) ||
				FMath::Abs(Floor - Origin.Z) > 2. + .8 * FMath::Sqrt(X * X + Y * Y)) return false;
			Feet.Z = Floor;
		}
		if (!bOnTop)
		{
			const FVector Eye = Feet + Head;
			if (Eye.X > Wall.FaceDepth(Eye) - 21. ||
				Feet.X > Wall.FaceDepth(Feet + FVector(0., 0., 85.)) - 16.) return false;
		}
		Origin = Feet;
		bWalked = true;
		if (!bOnLedge && !bOnTop) GroundZ = Feet.Z;
		return true;
	};
	for (int32 I = 0; I < Steps; ++I)
	{
		if (TryStep(Step.X, Step.Y)) continue;
		// Slide along a blocked axis so a diagonal input can follow the wall.
		if (!FMath::IsNearlyZero(Step.X)) TryStep(Step.X, 0.);
		if (!FMath::IsNearlyZero(Step.Y)) TryStep(0., Step.Y);
	}
}

void FClimbMotion::FollowHead(const FQuat& Heading, double Pitch, float Dt)
{
	if (CanWalk() || IsFalling() || IsMantling() || bRebaseGrips || Dt <= 0.f) return;

	// Fade out as the climber looks down so the loops stay still during a
	// reach. Only the body follows. Tracking and planted palms stay fixed.
	const double Time = FMath::Min(double(Dt), .1) * FMath::SmoothStep(-40., -20., Pitch);
	if (Time <= 0.) return;
	const double Error = (Heading * BodyRotation.Inverse()).Rotator().Yaw;
	const double Limit = 45. * Time;
	const double Degrees = FMath::Clamp(Error * (1. - FMath::Exp(-5. * Time)), -Limit, Limit);
	BodyRotation = (FQuat(FVector::UpVector, FMath::DegreesToRadians(Degrees)) * BodyRotation).GetNormalized();
}

void FClimbMotion::UpdateEdgeWarning(float Target, float Dt)
{
	// Filter tracking jitter in the visual effect only. Support is immediate.
	if (EdgeWarning == Target) return;
	EdgeWarning = FMath::Lerp(Target, EdgeWarning, FMath::Exp(-10.f * Dt));
	if (FMath::Abs(EdgeWarning - Target) < .001f) EdgeWarning = Target;
}

// Inside a detached flake, the eye has two stops. If the gap
// narrows above the climber, follow the return towards the open
// side. Pushing straight out would take the head through the slab.
void FClimbMotion::ClearFlake(const AClimbingCrag& Wall, const FVector& Head, FVector* Velocity)
{
	const FVector Eye = Origin + Head;
	FVector2D Gap;
	if (!Wall.FlakeGap(Eye, Gap) || Eye.X <= Gap.X - 5.) return;
	if (Gap.Y - Gap.X < 42.)
	{
		double Blocked = Eye.Y, Open = Wall.CrackPoint(Eye.Z).Y;
		for (int32 I = 0; I < 8; ++I)
		{
			const double Y = .5 * (Blocked + Open);
			FVector2D Room;
			if (Wall.FlakeGap({Eye.X, Y, Eye.Z}, Room) && Room.Y - Room.X < 42.) Blocked = Y;
			else Open = Y;
		}
		Origin.Y = Open - Head.Y;
		if (Velocity && (Open - Eye.Y) * Velocity->Y < 0.) Velocity->Y = 0.;
		if (!Wall.FlakeGap(Origin + Head, Gap) || Gap.Y - Gap.X < 42.) return;
	}
	const double X = FMath::Clamp(Eye.X, Gap.X + 21., Gap.Y - 21.);
	if (Velocity && (X - Eye.X) * Velocity->X < 0.) Velocity->X = 0.;
	Origin.X = X - Head.X;
}

EClimbTransition FClimbMotion::Fall(const AClimbingCrag& Wall, const FClimbInput (&Input)[2], const FVector& Head, double Dt)
{
	constexpr double Gravity = 981.; // cm/s²
	constexpr double OutwardSpeed = 115.; // cm/s away from the face
	const auto Ledges = ClimbLedges::For(Wall.GetClimbLevel());
	UpdateEdgeWarning(0.f, Dt);
	EClimbTransition LandingType = EClimbTransition::None;

	// Limit the distance between clearance checks even during a long frame.
	// Integrate from velocity instead of advancing by the end-of-frame speed.
	while (Dt > 0.)
	{
		// Invert d = v*t + g*t²/2 without subtracting nearly equal speeds.
		const auto TimeToDrop = [this](double Distance)
		{
			return Distance <= 0. ? 0. : 2. * Distance /
				(FallSpeed + FMath::Sqrt(FallSpeed * FallSpeed + 2. * Gravity * Distance));
		};
		const double T = FMath::Min(Dt, TimeToDrop(20.));
		const double Drop = (FallSpeed + .5 * Gravity * T) * T;
		double Travel = T;
		const double Ground = Wall.GroundHeight(Origin + Head - FVector(OutwardSpeed * T, 0., 0.));
		if (Origin.Z - Drop <= Ground)
		{
			Travel = TimeToDrop(Origin.Z - Ground);
			LandingType = EClimbTransition::ReturnToBase;
		}
		else
		{
			for (int32 I = 0; I < Ledges.Num(); ++I)
			{
				const double Gap = Origin.Z - Ledges[I];
				if (Gap <= 0. || Gap > Drop) continue;
				// Test the actual crossing, without the allowance for leaning
				// from an already planted stance. Never catch the departure lip.
				const double Hit = TimeToDrop(Gap);
				const FVector Shelf = Wall.StandingBase(I);
				const FVector Foot(Origin.X + Head.X - OutwardSpeed * Hit, Origin.Y + Head.Y, Shelf.Z);
				if (Foot.X > Shelf.X - ClimbLedges::Inset + ClimbLedges::Depth ||
					Wall.LedgeOverhang(Shelf, Foot) > 0.) continue;
				Landing = Shelf;
				LandingType = EClimbTransition::Stand;
				Travel = Hit;
				break;
			}
		}
		Origin.X -= OutwardSpeed * Travel;
		Origin.Z -= (FallSpeed + .5 * Gravity * Travel) * Travel;
		FallSpeed += Gravity * Travel;
		if (IsElCap(Wall.GetClimbLevel())) ClearFlake(Wall, Head);
		Origin.X = FMath::Min(Origin.X, Wall.FaceDepth(Origin + Head) - 21. - Head.X);
		if (LandingType != EClimbTransition::None)
		{
			Origin.Z = LandingType == EClimbTransition::Stand ? Landing.Z : Wall.GroundHeight(Origin + Head);
			break;
		}
		Dt -= T;
	}

	// No contact previews or automatic catches in flight.
	for (int32 I = 0; I < 2; ++I)
	{
		FClimbAnchor& Hand = Hands[I];
		Hand.Preview = EClimbGrip::Free;
		Hand.Contact = {};
		Hand.bSqueezing = Input[I].bTracked && Input[I].Squeeze >= .26f;
		Hand.PalmWorld = FTransform(Input[I].Rotation, Origin + Input[I].Palm);
	}
	return LandingType;
}

EClimbTransition FClimbMotion::Step(const AClimbingCrag& Wall, const FClimbInput (&Input)[2], const FVector& Head, float Dt,
	FClimbRope* Rope)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(Climb_Motion);
	if (IsMantling())
	{
		UpdateFear(Rope, Head, Dt);
		Exertion = 0.f;
		Mantle(Input, Dt);
		return EClimbTransition::None;
	}
	auto Airborne = [&](double Time)
	{
		// One continuous drop can run through several failed pieces. An
		// actual catch, ledge or controlled descent starts a new measurement.
		if (!IsFalling()) FallStartZ = Origin.Z;
		Rest = EClimbRest::None;
		StillTime = 0.f;
		if (!Rope || !Rope->bHanging)
			for (FClimbAnchor& Hand : Hands) Hand.ShakeOut = {};
		if (!Rope || (Rope->AnchorClip == INDEX_NONE && !Rope->IsTopRope())) return Fall(Wall, Input, Head, Time);
		UpdateEdgeWarning(0.f, Time);
		return Rope->Advance(*this, Wall, Input, Head, Time);
	};
	if (IsFalling()) return Airborne(Dt);
	if (bOnTop || (!bOnLedge && HasFooting() && (Wall.GetClimbLevel() == EClimbLevel::Hallinden || Wall.GetClimbLevel() == EClimbLevel::Haller ||
		Wall.GetClimbLevel() == EClimbLevel::Josemity)))
	{
		// Lowering from the summit first backs the player across the cap.
		// Clear the lip before engaging the hanging headset constraint.
		const bool bLowering = bOnTop && Rope && Rope->IsTopRope() && Rope->Device.bMounted;
		if (bLowering) Origin.X -= 85. * Rope->Device.Feed * FMath::Min(Dt, .1f);
		const double Feet = Wall.EdgeOverhang(Origin, bOnTop);
		const double Lean = Wall.EdgeOverhang(Origin + FVector(Head.X, Head.Y, 0.), bOnTop);
		constexpr double LeanLimit = 23.;
		if (bLowering ? (Feet > 50. || Lean > 35.) : (Feet > 0. || Lean > LeanLimit))
		{
			bOnTop = bOnLedge = false;
			UnheldTime = 0.f;
			GroundZ = Wall.GroundHeight(Origin + Head);
			// Room-scale movement has no controller delta. Let the tracked
			// position, including any physical step, determine the drop.
			return Airborne(Dt);
		}
		if (bOnTop) UpdateEdgeWarning(FMath::SmoothStep(-28., LeanLimit, FMath::Max(Feet, Lean)), Dt);
	}
	if (bOnTop)
	{
		bRebaseGrips = false;
		UpdateFear(Rope, Head, Dt);
		UpdateEffort(Wall, Input, Head, 0.f, Dt);
		return EClimbTransition::None;
	}

	// Resolve releases on both sides before deciding which grip limits the pull.
	bool StartedSqueeze[2] = {};
	for (int32 I = 0; I < 2; ++I)
	{
		FClimbAnchor& Hand = Hands[I];
		const FClimbInput& Sample = Input[I];
		Hand.bWallPress = false;
		if (!Sample.bTracked)
		{
			Hand.bPressTracked = false;
			Hand.ShakeOut = {};
			Hand.MissingTime += Dt;
			if (Hand.MissingTime > .2f)
			{
				Hand.Grip = EClimbGrip::Free;
				Hand.Contact.bFullCrimp = false;
				Hand.bSqueezing = false;
			}
			continue;
		}
		StartedSqueeze[I] = !Hand.bSqueezing && Sample.Squeeze >= .56f;
		Hand.bSqueezing = StartedSqueeze[I] || (Hand.bSqueezing && Sample.Squeeze >= .26f);
		if (!Hand.bSqueezing)
		{
			Hand.Grip = EClimbGrip::Free;
			Hand.bNeedsRelease = false;
		}
		// Only a trigger pull after the catch can wrap the thumb. Keep
		// the same anchor and pads through both directions of the change.
		if (Hand.Contact.IsCrimp(Hand.Grip))
		{
			if (Sample.Trigger < .26f) Hand.bCrimpReady = true;
			Hand.Contact.bFullCrimp = Hand.bCrimpReady && Sample.Trigger >= (Hand.Contact.bFullCrimp ? .26f : .56f);
		}
		// A wrist which flattens or rolls off the patch loses support before
		// the controller can contribute even one more frame of lift.
		if (Hand.Grip == EClimbGrip::Sloper)
		{
			Hand.Contact.Quality = Hand.Contact.SloperQuality(Sample.Rotation);
			if (Hand.Contact.Quality <= 0.f)
			{
				Hand.Grip = EClimbGrip::Free;
				Hand.bNeedsRelease = true;
			}
		}
	}

	const EClimbLevel Level = Wall.GetClimbLevel();
	const auto Ledges = ClimbLedges::For(Level);
	double Limit = Level == EClimbLevel::Hallinden || Level == EClimbLevel::Haller || Level == EClimbLevel::Greggered ||
		Level == EClimbLevel::Josemity || Level == EClimbLevel::IndianCreek ?
		Wall.RimAt(Origin.Y + Head.Y).Z :
		FClimbCrack::Nearest(0., Level).Height;
	for (const FClimbAnchor& Hand : Hands)
	{
		if (Hand.IsHolding()) Limit = FMath::Min(Limit, Hand.MaxOriginZ);
	}

	// Average controller deltas. Both hands stop at the same rig height.
	FVector Pull = FVector::ZeroVector;
	float PullSpeed = 0.f;
	int32 Pullers = 0;
	double Drive[2] = {};
	for (int32 I = 0; I < 2; ++I)
	{
		FClimbAnchor& Hand = Hands[I];
		const FClimbInput& Sample = Input[I];
		if (!Sample.bTracked) continue;
		const FVector Grip = Sample.Palm + Sample.GripOffset;
		FVector Delta = Hand.LastGrip - Grip;
		const bool bReset = Hand.MissingTime > 0.f || bRebaseGrips || Delta.SizeSquared() >= FMath::Square(30.);
		// Track the controller, not wrist rotation or motion of the hanging rig.
		const bool bAvailable = Rope && Rope->bLoaded && Rope->bHanging && !Hand.IsHolding() &&
			!Sample.bUsingGear && !Rope->Hands[I].IsHolding() && Rope->Device.Hand != I;
		if (bAvailable && Hand.bPressTracked && !bReset && Dt > 0.f && Dt <= .1f)
			Drive[I] = FMath::Max(0., -Delta.X);
		Hand.bPressTracked = bAvailable;
		const bool bCanShake = !Hand.bSqueezing && !Sample.bUsingGear && Hand.GripStrength < 1.f;
		// A new tracking space supplies a starting point, never a stroke.
		if (bReset || !bCanShake) Hand.ShakeOut = {};
		if (bCanShake) Hand.ShakeOut.Update(Grip, Head, Dt);
		if (Hand.IsHolding())
		{
			Hand.PressStartZ = bReset ? Grip.Z : FMath::Max(Hand.PressStartZ, Grip.Z);
			if (bReset)
			{
				// Discard this stroke without spending the remaining travel.
				Hand.GripAnchorZ -= Delta.Z;
			}
			else
			{
				// Clamp both samples. Returning from below the stop should
				// do nothing until the controller crosses it again.
				const double MinGripZ = Hand.GripAnchorZ - Limit;
				Delta.Z = FMath::Max(Hand.LastGrip.Z, MinGripZ) - FMath::Max(Grip.Z, MinGripZ);
				if (Dt > 0.f) PullSpeed += FMath::Min(350.f, float(Delta.Size() / Dt));
				Pull += Delta;
				++Pullers;
			}
		}
		Hand.LastGrip = Grip;
		Hand.MissingTime = 0.f;
	}
	bRebaseGrips = false;
	const double PreviousZ = Origin.Z;
	if (Pullers)
	{
		Origin += Pull / Pullers;
		Origin.Z = FMath::Min(Origin.Z, Limit);
	}
	// A few centimetres of rise can move the face several metres.
	// Resolve the ceiling before wall clearance, including standing
	// up in tracking space underneath the long roof.
	const bool bVisor = Level == EClimbLevel::Josemity;
	const bool bTor = Level == EClimbLevel::Haller && Pullers && PreviousZ + Head.Z <= Haller::RoofLip;
	if ((bVisor || bTor) && Origin.Z + Head.Z > (bVisor ? Josemity::Heel : Haller::RoofHeel) - 21.)
	{
		const auto& Slot = bVisor ? Josemity::RoofSlot() : Haller::RoofSlot();
		const FTransform Frame = Slot.Frame();
		const FVector Eye = Origin + Head;
		const FVector Local = Frame.InverseTransformPosition(Eye);
		const double Front = bVisor ? Josemity::Front(Eye.Y) : Haller::Survey()[Haller::Tor].MouthX(Haller::RoofLip);
		if (Eye.X > Front - 21. && Local.Z >= 0. && (bVisor ? Local.X < 45. : FMath::Abs(Local.Y) < 80.))
		{
			const double Ceiling = Origin.Z - (Local.X + 21.) / Frame.GetUnitAxis(EAxis::X).Z;
			Origin.Z = FMath::Min(Origin.Z, bVisor ? Ceiling : FMath::Max(PreviousZ, Ceiling));
		}
	}
	if (IsElCap(Level)) ClearFlake(Wall, Head);
	// A sideways lean into the return must stop against the side of
	// the corner. Projecting it out along X could skip the entire roof.
	const FVector Probe = Origin + Head;
	const double StopX = Wall.FaceDepth(Probe) - 21.;
	if (bVisor && Probe.X > StopX && Probe.Y < -80. && Probe.Y > -312. && Probe.Z < Josemity::Heel &&
		Probe.X < Wall.FaceDepth({Probe.X, -72., Probe.Z}) - 21.)
	{
		double Blocked = Probe.Y, Clear = -72.;
		for (int32 I = 0; I < 8; ++I)
		{
			const double Y = .5 * (Blocked + Clear);
			if (Probe.X > Wall.FaceDepth({Probe.X, Y, Probe.Z}) - 21.) Blocked = Y;
			else Clear = Y;
		}
		Origin.Y = Clear - Head.Y;
	}
	else Origin.X = FMath::Min(Origin.X, StopX - Head.X);

	GroundZ = Wall.GroundHeight(Origin);
	Origin.Z = FMath::Max(Origin.Z, GroundZ);

	// Allow a little controller drift when letting go over a ledge.
	// While gripping, even a small pull must lift the climber off the floor.
	const FVector Eye = Origin + Head;
	const double Settle = Hands[0].IsHolding() || Hands[1].IsHolding() ? 0. : 3.;
	bOnLedge = false;
	float WarningTarget = !Hands[0].IsHolding() && !Hands[1].IsHolding() && Origin.Z <= GroundZ + .01 ?
		FMath::SmoothStep(-28., 23., Wall.EdgeOverhang({Eye.X, Eye.Y, Origin.Z}, false)) : 0.;
	if (!Ledges.IsEmpty() && Landing.Z > 0. && PreviousZ >= Landing.Z &&
		Origin.Z <= Landing.Z + Settle && Eye.X <= Landing.X - ClimbLedges::Inset + ClimbLedges::Depth)
	{
		// Leaning the head is fine while the stance is still on the shelf.
		// Pulling the whole rig out over the drop can't extend the floor.
		const double Overhang = Wall.LedgeOverhang(Landing, Eye);
		// Keep the warning at full strength during the brief recovery window.
		WarningTarget = FMath::SmoothStep(-20., ClimbLedges::MaxLean, Overhang);
		bOnLedge = Overhang <= 0. || (Overhang <= ClimbLedges::MaxLean + UE_DOUBLE_SMALL_NUMBER &&
			Wall.LedgeOverhang(Landing, Origin) <= 0.);
		if (bOnLedge) Origin.Z = Landing.Z;
	}
	UpdateEdgeWarning(WarningTarget, Dt);

	for (int32 I = 0; I < 2; ++I)
	{
		FClimbAnchor& Hand = Hands[I];
		const EClimbGrip Previous = Hand.Preview;
		Hand.Preview = EClimbGrip::Free;
		if (!Input[I].bTracked || Hand.IsHolding())
		{
			continue;
		}
		const FClimbInput& Sample = Input[I];
		const FVector Palm = Origin + Sample.Palm;
		Hand.PalmWorld = FTransform(Sample.Rotation, Palm);
		if (Sample.bUsingGear)
		{
			Hand.Contact = {};
			continue;
		}
		const FClimbAnchor& Other = Hands[1 - I];
		const FPlantedEdge OtherEdge{Other.PalmWorld, Other.Contact};
		const FPlantedEdge* Occupied = UsesEdgePads(Other.Grip) ? &OtherEdge : nullptr;
		// Moving to a different slot starts a fresh insertion and twist.
		FCrossStorage JointOwner;
		const FClimbCrack* Cross = Wall.CrossCrack(Palm, &JointOwner);
		if (Cross)
		{
			// A short slot can seat a wire even where a hand has no
			// space. Keep the 2 cm end clearance used by MeasureSlot.
			const double U = Cross->Frame().InverseTransformPosition(Palm).Z;
			if (U < 2. || U >= Cross->Height - 2.) Cross = nullptr;
		}
		const bool bSameBank = Previous == EClimbGrip::FingerJam && !Hand.EntryPads.Cross &&
			&FClimbCrack::NearestAt(Hand.FingerEntry.GetLocation(), Level) == &FClimbCrack::NearestAt(Palm, Level);
		if (bSameBank && Cross)
		{
			// A nearby opening may be nearer to the wrist but unable to
			// take the fingers. Keep accumulating the turn on the bank
			// actually entered, even while that opening stays in range.
			FTransform Trial = Hand.PalmWorld;
			FClimbContact Pads;
			if (FClimbingHand::MeasureJam(Trial, I == 0, Previous, Pads, Level, Cross) == EClimbGrip::Free)
				Cross = nullptr;
		}
		const bool bSameEntry = Cross ? Previous == EClimbGrip::FingerJam && Cross == Hand.EntryPads.Cross : bSameBank;
		const bool bTurning = bSameEntry && Hand.UpdateFingerLock(Sample, Palm, I == 0, Level);
		if (bTurning)
		{
			Hand.Preview = EClimbGrip::FingerJam;
		}
		else
		{
			Hand.Contact = {};
			Hand.Preview = FClimbingHand::MeasureJam(Hand.PalmWorld, I == 0, Previous, Hand.Contact, Level, Cross);
			if (Cross && Hand.Preview == EClimbGrip::Free)
			{
				// The wrist can align with the other bank at an intersection.
				Hand.Contact = {};
				Hand.Preview = FClimbingHand::MeasureJam(Hand.PalmWorld, I == 0, Previous, Hand.Contact, Level);
				if (IsJam(Hand.Preview)) Cross = nullptr;
			}
			if (Hand.Contact.Cross) Hand.Contact.CrossOwner = MoveTemp(JointOwner);
			// A straight insertion previews a jam. Curling around the lip
			// before twisting can instead take the shelf or underside.
			if (Cross && Hand.bSqueezing && (Sample.Rotation.GetAxisX() | Cross->Frame().GetUnitAxis(EAxis::X)) < .93 &&
				(Hand.Preview == EClimbGrip::FingerJam ||
				(Hand.Preview == EClimbGrip::HandJam && Hand.Contact.Quality == 0.f)))
			{
				FTransform Reach(Sample.Rotation, Palm);
				FClimbContact Edge;
				const EClimbGrip Side = Wall.SeatFaceGrip(Reach, I == 0, Edge, Occupied);
				if (Side == EClimbGrip::Ledge || Side == EClimbGrip::Undercling)
				{
					Hand.Preview = Side;
					Hand.PalmWorld = Reach;
					Hand.Contact = Edge;
				}
			}
			if (!Cross && IsJam(Hand.Preview) && Hand.Contact.Quality == 0.f)
			{
				const FVector Into = FClimbCrack::NearestAt(Palm, Level).InsertionAxis(Palm.Z);
				if (FMath::Abs(Sample.Rotation.GetAxisX() | (FVector::UpVector ^ Into)) > .55)
					Hand.Preview = EClimbGrip::Free;
			}
			if (Hand.Preview == EClimbGrip::FingerJam)
			{
				// Accumulate small per-frame turns against the initial roll.
				if (!bSameEntry || Hand.EntryPads.bThumbDown != Hand.Contact.bThumbDown ||
					(Hand.EntryPads.DepthCm < 1.5f && Hand.Contact.DepthCm >= 1.5f))
					Hand.EntryController = Sample.Rotation;
				Hand.FingerEntry = Hand.PalmWorld;
				Hand.EntryGrip = Palm + Sample.GripOffset;
				Hand.Contact.bTwistOnly = Wall.IsSteepOverhang(Hand.Contact);
				Hand.EntryPads = Hand.Contact;
				Hand.EntryWristZ = Sample.Wrist().Z + Sample.GripOffset.Z;
			}
			else if (Hand.Preview == EClimbGrip::Free)
			{
				FClimbContact Surface;
				const bool bRock = Wall.FindSloper(Palm, Surface, true);
				const FClimbCrack& Crack = FClimbCrack::NearestAt(Palm, Level);
				const bool bMouth = !bRock && Palm.Z > 0. && Palm.Z < Crack.Height &&
					Crack.IsOpen(Palm.Z) && Crack.Inset(Palm) > -20. && FMath::Abs(Palm.Y - Crack.Point(Palm.Z).Y) < 14.;
				if (bMouth)
				{
					// The ray can pass between the two faces even when the
					// hand is too wide to enter in its current orientation.
					Surface.Point = FVector(Crack.MouthX(Palm.Z), Palm.Y, Palm.Z);
					const double Slope = Crack.MouthX(Palm.Z + .5) - Crack.MouthX(Palm.Z - .5);
					Surface.Normal = FVector(-1., 0., Slope).GetSafeNormal();
				}
				if (bRock || bMouth)
				{
					// Under the visor a horizontal trace can hit the lip
					// metres away. Do not move a hand through the roof to it.
					if (bVisor && Eye.Z < Josemity::Lip && Palm.Z > Josemity::Heel - 26. &&
						Palm.X - Surface.Point.X > 5.)
					{
						const auto Frame = Josemity::RoofSlot().Frame();
						FVector SlotPalm = Frame.InverseTransformPosition(Palm);
						SlotPalm.X = FMath::Min(SlotPalm.X, -1.5);
						Hand.PalmWorld.SetLocation(Frame.TransformPosition(SlotPalm));
						continue;
					}
					FVector Constrained = Palm;
					Constrained.X = FMath::Min(Palm.X, Surface.Point.X - 1.5);
					Hand.PalmWorld.SetLocation(Constrained);
				}
				Hand.Preview = Wall.SeatFaceGrip(Hand.PalmWorld, I == 0, Hand.Contact, Occupied);
				const bool bApproaching = bMouth && Palm.X < Surface.Point.X - 8. && Sample.Rotation.GetAxisX().X > .6 &&
					FMath::Abs(Sample.Rotation.GetAxisZ().Y) > .6;
				if (Hand.Preview == EClimbGrip::Free && (bRock || bMouth) && !bApproaching && Palm.X > Surface.Point.X - 14.)
				{
					Hand.Contact = Surface;
				}
				if (Hand.Preview == EClimbGrip::Sloper)
				{
					// Lay the actual palm on the measured patch. Keep the sleeve
					// pointing along the wrist that supplies the pressure.
					Hand.Contact.WristAxis = Sample.Rotation.GetAxisX();
					const FQuat Flat = FRotationMatrix::MakeFromZX(Hand.Contact.Normal, Hand.Contact.Tangent).ToQuat();
					Hand.PalmWorld = FTransform(Flat, Hand.Contact.Point + 1.3 * Hand.Contact.Normal);
				}
				else if (Hand.Preview == EClimbGrip::Free && !Hand.Contact.Normal.IsNearlyZero())
				{
					Brace(Hand.PalmWorld, Hand.Contact);
					// Only a real face can take pressure. Exclude the virtual
					// plane across an empty crack and any travel through air.
					if (bRock && Hand.bPressTracked && Surface.Normal.X < -.5)
					{
						const double Depth = Palm.X + 1.5 - Surface.Point.X;
						Hand.bWallPress = Depth >= 0.;
						Drive[I] = FMath::Min(Drive[I], Depth);
					}
				}
			}
		}
		// Insertion may look promising before a twist or squeeze. Only a
		// wedged hand can signal a good resting grip or become an anchor.
		const bool bFinger = Hand.Preview == EClimbGrip::FingerJam;
		if (bFinger && Hand.Contact.FingerLock < .95f) continue;
		if (IsJam(Hand.Preview) && Hand.Contact.Quality > 0.f &&
			!FClimbingHand::HasOpposition(Hand.PalmWorld, I == 0, Hand.Preview, Hand.Contact, Level))
			Hand.Contact.Quality = 0.f;
		if (Hand.Preview == EClimbGrip::Free || !Hand.bSqueezing || Hand.bNeedsRelease ||
			Hand.GripStrength < .18f || Hand.Contact.Quality <= 0.f) continue;
		if (Hand.Preview == EClimbGrip::Sloper && !StartedSqueeze[I]) continue;
		// Jams and slopers need room for opposing pressure or a whole palm.
		if (Other.IsHolding() && (!Occupied || !UsesEdgePads(Hand.Preview)) &&
			FVector::DistSquared(Hand.Contact.Point, Other.Contact.Point) < FMath::Square(12.)) continue;

		// Keep the measured placement as the fingers tighten under load.
		Hand.Contact.bLoaded = true;
		Hand.bCrimpReady = Sample.Trigger < .26f;
		Hand.Grip = Hand.Preview;
		Hand.Preview = EClimbGrip::Free;
		Hand.Purchase = Hand.Contact.Quality;
		Hand.TerrainLoad = TerrainLoad(Wall, Hand);
		Hand.BeginPull(Origin.Z, Sample.Palm.Z - Head.Z);
	}

	// Give both hands room at the lip without changing either loaded grip.
	const bool bMatching = UsesEdgePads(Hands[0].Grip) && UsesEdgePads(Hands[1].Grip) &&
		FVector::DistSquared(Hands[0].PalmWorld.GetLocation(), Hands[1].PalmWorld.GetLocation()) < FMath::Square(13.);
	for (auto& Hand : Hands) Hand.Contact.bMatching = bMatching;
	UpdateFear(Rope, Head, Dt);
	// Count a completed press even if paying for that last stroke empties
	// the fingers. A hand that slipped on an earlier frame cannot press.
	const EClimbTransition Next = FindMantle(Wall, Head);
	UpdateEffort(Wall, Input, Head, Pullers ? PullSpeed / Pullers : 0.f, Dt, float(Origin.Z - PreviousZ));
	if (Next != EClimbTransition::None) return Next;
	// A completed station can take the player's weight directly. Start
	// backing out only at this pitch's own ledge, with both hands free.
	if (bOnLedge && Rope && Rope->OnBelayDraw() && Rope->Device.Feed > 0. &&
		!Hands[0].IsHolding() && !Hands[1].IsHolding() && Ledges[Rope->Belay] == Landing.Z)
	{
		bOnLedge = false;
		return Airborne(Dt);
	}
	if (Hands[0].IsHolding() || Hands[1].IsHolding() || (HasFooting() && !(Rope && Rope->IsLifting())))
	{
		// A chip used while hanging is a temporary brace. Keep the same
		// loaded length and let a sideways stroke feed the pendulum on
		// release. Reaching normal rock hands control back to climbing.
		const bool bBracing = Rope && Rope->bLoaded && Rope->bHanging && !HasFooting() &&
			(!Hands[0].IsHolding() || Hands[0].Contact.bOffRoute) &&
			(!Hands[1].IsHolding() || Hands[1].Contact.bOffRoute);
		if (bBracing)
		{
			// Average the last few frames, never a tracking discontinuity.
			const double Speed = Pullers && Dt > 0.f ? Pull.Y / (Pullers * Dt) : 0.;
			const double Gain = 1. - FMath::Exp(-21. * Dt);
			const double Side = Pullers ? FMath::Lerp(Rope->Velocity.Y, FMath::Clamp(1.45 * Speed, -245., 245.), Gain) : 0.;
			Rope->Velocity = FVector(0., Side, 0.);
			Rope->SwingTime = FMath::Abs(Side) > 24. ? 2.4 : 0.;
		}
		else if (Rope) Rope->Unload();
		UnheldTime = 0.f;
	}
	else if (Rope && Rope->bLoaded)
	{
		Stamina = FMath::Min(MaxStamina, Stamina + 6.f * Dt);
		// A palm is a one-way constraint. Match the faster hand's outward
		// speed without adding two impulses or disturbing a sideways swing.
		// The rope still governs height, tension and the return to the wall.
		for (int32 I = 0; I < 2; ++I)
		{
			if (Hands[I].bWallPress && Dt > 0.f && Drive[I] > 8. * Dt)
				Rope->Velocity.X = FMath::Min(Rope->Velocity.X, -FMath::Min(175., Drive[I] / Dt));
		}
		const auto Result = Airborne(Dt);
		// Advance moves the rig. Fit the open hand against the current
		// surface again so it slides along the rock and frees on withdrawal.
		for (int32 I = 0; I < 2; ++I)
		{
			FClimbAnchor& Hand = Hands[I];
			if (!Hand.bPressTracked || Hand.Preview != EClimbGrip::Free || Hand.Contact.Normal.IsNearlyZero()) continue;
			const FVector Palm = Origin + Input[I].Palm;
			if (!Wall.FindSloper(Palm, Hand.Contact, true) || Palm.X < Hand.Contact.Point.X - 14.)
			{
				Hand.Contact = {};
				Hand.bWallPress = false;
				continue;
			}
			Hand.PalmWorld.SetLocation({FMath::Min(Palm.X, Hand.Contact.Point.X - 1.5), Palm.Y, Palm.Z});
			Brace(Hand.PalmWorld, Hand.Contact);
		}
		return Result;
	}
	else if (Input[0].bTracked || Input[1].bTracked)
	{
		UnheldTime += Dt;
	}
	// Only the portion of the first frame after the grace period is airborne.
	return UnheldTime > .32f ? Airborne(UnheldTime - .32f) : EClimbTransition::None;
}
