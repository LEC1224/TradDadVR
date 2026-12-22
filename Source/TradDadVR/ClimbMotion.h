#pragma once

#include "ClimbingCrag.h"
#include "ClimbingHand.h"

// Coordinates in the calibrated playspace, measured in centimetres from the floor.
struct FClimbInput
{
	FVector Palm = FVector::ZeroVector;
	float Squeeze = 0.f;
	bool bTracked = false;
};

struct FClimbAnchor
{
	FClimbContact Contact;
	EClimbGrip Grip = EClimbGrip::Free;
	FVector LastPalm = FVector::ZeroVector;
	float MissingTime = 0.f;
	float Stamina = 1.f;
	bool bSqueezing = false;
	bool bNeedsRelease = false;

	bool IsHolding() const { return Grip != EClimbGrip::Free; }
	void UpdateStamina(bool bSharingLoad, float Dt);
};

enum class EClimbTransition : uint8 { None, ReturnToBase, TopOut };

struct FClimbMotion
{
	static constexpr double Height = 1000.;
	FVector Origin = FVector(-50., 0., 0.);
	FClimbAnchor Hands[2];
	float UnheldTime = 0.f;
	float RestartTime = 0.f;
	bool bOnTop = false;
	bool bRestartArmed = false;

	EClimbTransition Step(const AClimbingCrag& Wall, const FClimbInput (&Input)[2], const FVector& Head, float Dt);
	void Place(bool bSummit);
};
