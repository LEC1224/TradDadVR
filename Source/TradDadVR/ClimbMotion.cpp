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

	for (int32 I = 0; I < 2; ++I)
	{
		FClimbAnchor& Hand = Hands[I];
		if (!Input[I].bTracked || !Hand.bSqueezing || Hand.IsHolding() || Hand.bNeedsRelease || Hand.Stamina < .18f)
		{
			continue;
		}
		FClimbContact Hit;
		const FVector Palm = Origin + Input[I].Palm;
		const bool bSloper = !Wall.FindGrip(Palm, Hit);
		if (bSloper && (!StartedSqueeze[I] || !Wall.FindSloper(Palm, Hit)))
		{
			continue;
		}
		const FClimbAnchor& Other = Hands[1 - I];
		if (Other.IsHolding() && FVector::DistSquared(Hit.Point, Other.Contact.Point) < 12. * 12.)
		{
			continue;
		}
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
		// Choose at placement. Pulling past a locked fist must never flip it over.
		if (Hit.bLedge) Hand.Grip = EClimbGrip::Ledge;
		else if (Hit.Width < FClimbContact::HandWidthCm) Hand.Grip = EClimbGrip::FingerJam;
		else if (Hit.Width < FClimbContact::FistWidthCm) Hand.Grip = EClimbGrip::HandJam;
		else Hand.Grip = Hit.Point.Z >= Origin.Z + Head.Z ? EClimbGrip::HighFistJam : EClimbGrip::LowFistJam;
	}

	const bool bSharingLoad = Hands[0].IsHolding() && Hands[1].IsHolding();
	for (int32 I = 0; I < 2; ++I)
	{
		FClimbAnchor& Hand = Hands[I];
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
