#include "ClimbMotion.h"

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

namespace
{
EClimbGrip ChooseJam(FClimbContact& Hit, const FQuat& Rotation, bool bLeft, EClimbGrip Previous, bool bWasDown)
{
	// +X faces the rock. Mirror sideways palm directions so the actual
	// thumb and the simulated thumb agree on both hands.
	const FVector Facing = -Rotation.GetAxisZ();
	const double Sideways = Facing.Y * (bLeft ? -1. : 1.);
	if (Hit.Width < FClimbContact::HandWidthCm)
	{
		// Slide the first two fingers in edge-on with the wrist straight.
		const FVector Fingers = Rotation.GetAxisX();
		if (Fingers.X < .75 || FMath::Abs(Fingers.Z) > .5 || FMath::Abs(Sideways) < .65)
			return EClimbGrip::Free;
		Hit.bThumbDown = Sideways > 0.;
		Hit.FingerLock = 0.f;
		return EClimbGrip::FingerJam;
	}
	const bool bWide = Hit.Width >= FClimbContact::FistWidthCm;
	const bool bWasFist = Previous == EClimbGrip::FistJam;
	const bool bHadPreview = bWasFist || Previous == EClimbGrip::HandJam;
	// Keep the last direction near a diagonal or when the palm is almost
	// horizontal. Small tracking errors there can otherwise turn the hand over.
	const double Difference = FMath::Abs(Facing.X) - FMath::Abs(Sideways);
	if (bHadPreview && (Facing.SizeSquared2D() < .045 || FMath::Abs(Difference) < .1))
	{
		Hit.bThumbDown = bWasDown;
		return bWasFist && bWide ? EClimbGrip::FistJam : EClimbGrip::HandJam;
	}
	Hit.bThumbDown = Difference >= 0. ? Facing.X < 0. : Sideways > 0.;
	return Difference >= 0. && bWide ? EClimbGrip::FistJam : EClimbGrip::HandJam;
}
}

bool FClimbAnchor::UpdateFingerLock(const FClimbInput& Sample, const FVector& Palm, bool bCanGrab)
{
	// Keep the initial slot fixed as the wrist drops. Withdrawing the hand
	// or moving beyond finger reach abandons the placement without a pull.
	const FVector Offset = Palm - Contact.Point;
	if (Offset.X < -13. || Offset.X > 14. || FMath::Abs(Offset.Y) > 6. || Offset.Z < -13. || Offset.Z > 4.)
		return false;

	// Remove the swing of the extended fingers to isolate roll about them.
	// Bending down alone or twisting in place cannot take weight.
	const FQuat Swing = FQuat::FindBetweenNormals(EntryRotation.GetAxisX(), Sample.Rotation.GetAxisX());
	const double CosTurn = Swing.RotateVector(EntryRotation.GetAxisZ()) | Sample.Rotation.GetAxisZ();
	if (CosTurn < -.2) return false;
	const double Twist = FMath::SmoothStep(6., 24., FMath::RadiansToDegrees(FMath::Acos(CosTurn)));
	// A change of support on the other hand can move the rig or remove a
	// reach bonus. Only a drop measured in tracking space counts as input.
	const double TrackedZ = Sample.Wrist().Z;
	const double BelowSlot = Contact.Point.Z - (Palm.Z + TrackedZ - Sample.Palm.Z);
	const double Drop = FMath::SmoothStep(.8, 4., FMath::Min(EntryWristZ - TrackedZ, BelowSlot));
	Contact.FingerLock = float(FMath::Min(Twist, Drop));
	if (bCanGrab && Contact.FingerLock >= .95f)
	{
		Contact.FingerLock = 1.f;
		Grip = EClimbGrip::FingerJam;
	}
	else
	{
		Preview = EClimbGrip::FingerJam;
	}
	return true;
}

void FClimbAnchor::UpdateStamina(bool bSharingLoad, float Dt)
{
	// Each forearm recovers independently. Sharing weight lightens a poor hold,
	// but a pair of small crimps will still tire both hands.
	float Rate = .24f;
	if (IsHolding())
	{
		const float Quality = Contact.Quality;
		constexpr float Neutral = .68f;
		Rate = Quality >= Neutral
			? .14f * (Quality - Neutral) / (1.f - Neutral)
			: -.17f * (1.f - Quality / Neutral) * (bSharingLoad ? .57f : 1.f);
	}
	Stamina = FMath::Clamp(Stamina + Rate * Dt, 0.f, 1.f);
	if (IsHolding() && Stamina <= 0.f)
	{
		Grip = EClimbGrip::Free;
		bNeedsRelease = true;
	}
}

void FClimbMotion::Place(bool bSummit)
{
	*this = FClimbMotion();
	bOnTop = bSummit;
	if (bSummit)
	{
		Origin = FVector(110., 0., Height);
	}
}

EClimbTransition FClimbMotion::Step(const AClimbingCrag& Wall, const FClimbInput (&Input)[2], const FVector& Head, float Dt)
{
	if (bOnTop)
	{
		const bool bTracked = Input[0].bTracked && Input[1].bTracked;
		if (bTracked && Input[0].Squeeze < .26f && Input[1].Squeeze < .26f)
		{
			bRestartArmed = true;
		}
		const bool bRestart = bRestartArmed && bTracked
			&& Input[0].Squeeze > .65f && Input[1].Squeeze > .65f;
		RestartTime = bRestart ? RestartTime + Dt : 0.f;
		return RestartTime >= 1.f ? EClimbTransition::ReturnToBase : EClimbTransition::None;
	}

	// Use controller deltas, never a snap from the controller to a selected grip.
	// Average simultaneous pulls. Releasing either hand leaves the other at zero error.
	FVector Pull = FVector::ZeroVector;
	int32 Pullers = 0;
	bool StartedSqueeze[2] = {};
	for (int32 I = 0; I < 2; ++I)
	{
		FClimbAnchor& Hand = Hands[I];
		const FClimbInput& Sample = Input[I];
		if (!Sample.bTracked)
		{
			Hand.MissingTime += Dt;
			if (Hand.MissingTime > .2f)
			{
				Hand.Grip = EClimbGrip::Free;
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
		const FVector Grip = Sample.Palm + Sample.GripOffset;
		if (Hand.IsHolding() && Hand.MissingTime == 0.f)
		{
			const FVector Delta = Hand.LastGrip - Grip;
			if (Delta.SizeSquared() < FMath::Square(30.))
			{
				Pull += Delta;
				++Pullers;
			}
		}
		Hand.LastGrip = Grip;
		Hand.MissingTime = 0.f;
	}
	if (Pullers)
	{
		Origin += Pull / Pullers;
		Origin.X = FMath::Clamp(Origin.X, -56., -33.);
		Origin.Y = FMath::Clamp(Origin.Y, -90., 90.);
		Origin.Z = FMath::Clamp(Origin.Z, 0., Height);
	}
	Origin.X = FMath::Min(Origin.X, -21. - Head.X);

	// A thumbs-up jam allows a little more extension on the next high reach.
	// Compute both before placing new grips so simultaneous grabs stay symmetric.
	for (int32 I = 0; I < 2; ++I)
	{
		const FClimbAnchor& Other = Hands[1 - I];
		const double NearWall = FMath::SmoothStep(-28., -12., Origin.X + Input[I].Palm.X);
		Hands[I].ExtraReach = Other.IsHandOrFistJam() && !Other.Contact.bThumbDown
			? 6. * NearWall * FMath::SmoothStep(0., 22., Input[I].Palm.Z - Head.Z) : 0.;
	}
	for (int32 I = 0; I < 2; ++I)
	{
		FClimbAnchor& Hand = Hands[I];
		const EClimbGrip Previous = Hand.Preview;
		Hand.Preview = EClimbGrip::Free;
		if (!Input[I].bTracked || Hand.IsHolding() || Hand.bNeedsRelease)
		{
			continue;
		}
		FClimbContact Hit;
		const FVector Palm = Origin + Input[I].Palm + FVector::UpVector * Hand.ExtraReach;
		const bool bCanGrab = Hand.bSqueezing && Hand.Stamina >= .18f;
		const FClimbAnchor& Other = Hands[1 - I];
		auto Occupied = [&Other](const FVector& Point)
		{
			return Other.IsHolding() && FVector::DistSquared(Point, Other.Contact.Point) < 12. * 12.;
		};
		if (Previous == EClimbGrip::FingerJam && Hand.Contact.Insertion == 1.f &&
			!Occupied(Hand.Contact.Point) && Hand.UpdateFingerLock(Input[I], Palm, bCanGrab))
		{
			continue;
		}
		const bool bSloper = !Wall.FindGrip(Palm, Hit);
		if (bSloper && (!StartedSqueeze[I] || !Wall.FindSloper(Palm, Hit)))
		{
			continue;
		}
		if (Occupied(Hit.Point)) continue;
		if (!bSloper && !Hit.bLedge)
		{
			Hand.Preview = ChooseJam(Hit, Input[I].Rotation, I == 0, Previous, Hand.Contact.bThumbDown);
			if (Hand.Preview == EClimbGrip::Free) continue;
			// Start shaping the hand at the mouth, then follow the controller
			// into the slot. A preview cannot move the rig or support weight.
			const double Depth = Palm.X - Hit.Point.X;
			const bool bFinger = Hand.Preview == EClimbGrip::FingerJam;
			Hit.Insertion = float(FMath::SmoothStep(-11., bFinger ? -7.5 : -3., Depth));
			if (bFinger)
			{
				Hand.EntryRotation = Input[I].Rotation;
				Hand.EntryWristZ = Input[I].Wrist().Z;
			}
			else if (bCanGrab && Hit.Insertion >= .5f)
			{
				Hand.Grip = Hand.Preview;
				Hand.Preview = EClimbGrip::Free;
				Hit.Insertion = 1.f;
			}
			Hand.Contact = Hit;
			continue;
		}
		if (!bCanGrab) continue;
		Hand.Contact = Hit;
		if (bSloper)
		{
			// Plant an open hand along the surface. Keep it fixed while the
			// player adjusts the angle of the loaded wrist.
			FVector Along = FVector::VectorPlaneProject(Input[I].Rotation.GetAxisX(), Hit.Normal);
			if (Along.SizeSquared() < .04)
			{
				Along = FVector::VectorPlaneProject(FVector::UpVector, Hit.Normal);
			}
			Hand.Contact.Tangent = Along.GetSafeNormal(UE_SMALL_NUMBER, FVector::RightVector);
			Hand.Grip = EClimbGrip::Sloper;
			continue;
		}
		Hand.Grip = EClimbGrip::Ledge;
	}

	const bool bSharingLoad = Hands[0].IsHolding() && Hands[1].IsHolding();
	for (int32 I = 0; I < 2; ++I)
	{
		FClimbAnchor& Hand = Hands[I];
		if (Hand.IsHandOrFistJam() && Input[I].bTracked)
		{
			// Estimate arm extension from the tracked head and wrist. Only an
			// overhead hang on a straight arm gets the thumbs-down rest bonus.
			const FVector Shoulder = Head + FVector(0., I ? 18. : -18., -20.);
			const FVector Arm = Input[I].Wrist() - Shoulder;
			const float Rest = Hand.Contact.bThumbDown
				? float(FMath::SmoothStep(48., 66., Arm.Size()) * FMath::SmoothStep(0., 30., Arm.Z)) : 0.f;
			Hand.Contact.Quality = Hand.Grip == EClimbGrip::HandJam ? .89f + .11f * Rest : .49f + .15f * Rest;
		}
		if (Hand.Grip == EClimbGrip::Sloper && Input[I].bTracked)
		{
			// The axial load normal to the surface is sin(wrist-to-face angle).
			// Squaring keeps a shallow 15 degree smear close to a desperate crimp.
			Hand.Contact.Quality = float(FMath::Square(Input[I].Rotation.GetAxisX() | Hand.Contact.Normal));
		}
		Hand.UpdateStamina(bSharingLoad, Dt);
	}

	// The final pull has brought the lip below chest height. Finish the mantle
	// behind a brief fade, rather than animating the user's head through the rock.
	for (const FClimbAnchor& Hand : Hands)
	{
		if (Hand.IsHolding() && Hand.Contact.Point.Z >= Height - 38. && Origin.Z + Head.Z >= Height + 31.)
		{
			return EClimbTransition::TopOut;
		}
	}
	if (Hands[0].IsHolding() || Hands[1].IsHolding() || Origin.Z <= .01)
	{
		UnheldTime = 0.f;
	}
	else if (Input[0].bTracked || Input[1].bTracked)
	{
		UnheldTime += Dt;
	}
	return UnheldTime > .32f ? EClimbTransition::ReturnToBase : EClimbTransition::None;
}
