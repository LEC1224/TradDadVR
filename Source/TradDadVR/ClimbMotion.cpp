#include "ClimbMotion.h"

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
		Hand.bSqueezing = Sample.Squeeze >= (Hand.bSqueezing ? .26f : .56f);
		if (!Hand.bSqueezing)
		{
			Hand.Grip = EClimbGrip::Free;
			Hand.bNeedsRelease = false;
		}
		if (Hand.IsHolding() && Hand.MissingTime == 0.f)
		{
			const FVector Delta = Hand.LastPalm - Sample.Palm;
			if (Delta.SizeSquared() < FMath::Square(30.))
			{
				Pull += Delta;
				++Pullers;
			}
		}
		Hand.LastPalm = Sample.Palm;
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
		if (!Wall.FindGrip(Origin + Input[I].Palm, Hit))
		{
			continue;
		}
		const FClimbAnchor& Other = Hands[1 - I];
		if (Other.IsHolding() && FVector::DistSquared(Hit.Point, Other.Contact.Point) < 12. * 12.)
		{
			continue;
		}
		Hand.Contact = Hit;
		// Choose at placement. Pulling past a locked fist must never flip it over.
		if (Hit.bLedge) Hand.Grip = EClimbGrip::Ledge;
		else if (Hit.Width < FClimbContact::HandWidthCm) Hand.Grip = EClimbGrip::FingerJam;
		else if (Hit.Width < FClimbContact::FistWidthCm) Hand.Grip = EClimbGrip::HandJam;
		else Hand.Grip = Hit.Point.Z >= Origin.Z + Head.Z ? EClimbGrip::HighFistJam : EClimbGrip::LowFistJam;
	}

	const bool bSharingLoad = Hands[0].IsHolding() && Hands[1].IsHolding();
	for (FClimbAnchor& Hand : Hands)
	{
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
