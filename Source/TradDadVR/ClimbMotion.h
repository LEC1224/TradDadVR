#pragma once

#include "ClimbingCrag.h"
#include "ClimbingHand.h"

// Coordinates in the calibrated playspace, measured in centimetres from the floor.
struct FClimbInput
{
	FVector Palm = FVector::ZeroVector;
	float Squeeze = 0.f;
	bool bTracked = false;
	FQuat Rotation = FQuat::Identity;
	FVector GripOffset = FVector::ZeroVector;
	float Trigger = 0.f;
	bool bUsingGear = false;
	float SizeAxis = 0.f;

	FVector Wrist() const { return Palm - Rotation.GetAxisX() * FClimbingHand::WristToPalmCm; }
	static FClimbInput FromController(const FTransform& Grip, const FTransform& Surface, bool bLeft, float Squeeze);
};

// Track successive back-and-forth strokes in the controller's tracking space.
struct FClimbShakeOut
{
	FVector Peak = FVector::ZeroVector;
	FVector Direction = FVector::ZeroVector;
	float Elapsed = -1.f;
	int32 Reversals = 0;

	void Update(const FVector& Grip, const FVector& Head, float Dt);
	bool IsActive() const { return Reversals >= 2; }
};

struct FClimbAnchor
{
	FClimbContact Contact;
	// The same world transform drives sampling, display and the planted hand.
	FTransform PalmWorld = FTransform::Identity;
	float Purchase = 0.f;
	EClimbGrip Grip = EClimbGrip::Free;
	EClimbGrip Preview = EClimbGrip::Free;
	double GripAnchorZ = 0.; // World height of the controller at the catch.
	double MaxOriginZ = 0.; // Highest the rig can rise on this hold.
	double PressStartZ = 0.; // Highest tracked grip since the catch or tracking reset, in playspace.
	FTransform FingerEntry = FTransform::Identity;
	FQuat EntryController = FQuat::Identity;
	FVector EntryGrip = FVector::ZeroVector;
	FClimbContact EntryPads;
	double EntryWristZ = 0.;
	FVector LastGrip = FVector::ZeroVector;
	float MissingTime = 0.f;
	float GripStrength = 1.f;
	FClimbShakeOut ShakeOut;
	float TerrainLoad = 1.f;
	bool bSqueezing = false;
	bool bCrimpReady = false;
	bool bNeedsRelease = false;
	bool bPressTracked = false;
	bool bWallPress = false;

	bool IsHolding() const { return Grip != EClimbGrip::Free; }
	bool IsHandOrFistJam() const { return IsFist(Grip) || Grip == EClimbGrip::HandJam; }
	void BeginPull(double OriginZ, double PalmAboveEyes);
	bool UpdateFingerLock(const FClimbInput& Sample, const FVector& Palm, bool bLeft,
		EClimbLevel Level = EClimbLevel::Hallinden);
	void UpdateGrip(bool bSharingLoad, float Reserve, float Dt, bool bResting = false, float Endurance = 1.f,
		float Stress = 0.f, float PullCost = 0.f);
};

enum class EClimbTransition : uint8 { None, ReturnToBase, Stand, TopOut };

struct FClimbMotion
{
	inline static const FVector Base = FVector(-50., 0., 0.);
	FVector Origin = Base;
	FVector Landing = Base;
	FQuat BodyRotation = FQuat::Identity;
	double GroundZ = 0.;
	FClimbAnchor Hands[2];
	// Shared between arms. Costs are in points, so increasing capacity buys time.
	float GripDuration = 1.f;
	bool bUnlimitedEndurance = false;
	float Stamina = 100.f;
	float StaminaFraction() const { return Stamina / MaxStamina; }
	void SetMaxStamina(float Points);
	float Fear = 0.f;
	float Panic = 0.f;
	bool bCareerExposure = false;
	bool bRunoutMastery = false;
	int32 Technique = 1;
	float Exertion = 0.f;
	void SetBoldness(float Multiplier);
	float EdgeWarning = 0.f;
	// Downward cm/s. Retain the impact speed through the landing fade.
	double FallSpeed = 0.;
	double FallStartZ = 0.;
	float UnheldTime = 0.f;
	bool bOnTop = false;
	bool bOnLedge = false;
	bool bWalked = false;
	bool bRebaseGrips = false;

	// A climbing rest never grants a standing state.
	bool IsResting() const { return Rest != EClimbRest::None; }
	bool IsFalling() const { return FallSpeed > 0.; }
	bool IsMantling() const { return MantleTime >= 0.; }
	bool HasFooting() const { return !IsFalling() && !IsMantling() && (bOnTop || bOnLedge || Origin.Z <= GroundZ + .01); }
	bool CanWalk() const { return HasFooting() && !Hands[0].IsHolding() && !Hands[1].IsHolding(); }
	void Walk(const AClimbingCrag& Wall, const FVector& Head, const FVector& Travel);
	void FollowHead(const FQuat& Heading, double Pitch, float Dt);
	EClimbTransition Step(const AClimbingCrag& Wall, const FClimbInput (&Input)[2], const FVector& Head, float Dt,
		struct FClimbRope* Rope = nullptr);
	void Stand();
	void Place(bool bSummit);
	void BeginMantle(bool bSummit);

private:
	friend struct FClimbRope;
	FVector MantleStart = FVector::ZeroVector;
	TOptional<FTransform> Planted[2];
	double MantleTime = -1.;
	bool bMantleToSummit = false;
	EClimbTransition FindMantle(const AClimbingCrag& Wall, const FVector& Head);
	void Mantle(const FClimbInput (&Input)[2], float Dt);
	float MaxStamina = Stamina;
	float Boldness = 1.f;
	float PanicTarget = 0.f;
	EClimbRest Rest = EClimbRest::None;
	float RestRate = 0.f;
	float StillTime = 0.f;
	bool bMissedStep = false;
	FVector RestFeet = FVector::ZeroVector;
	struct FRestStance;
	void CheckRest(const AClimbingCrag& Wall, const FVector& Head, float Dt, const FRestStance& Stance);
	void UpdateFear(const FClimbRope* Rope, const FVector& Head, float Dt);
	void UpdateEffort(const AClimbingCrag& Wall, const FClimbInput (&Input)[2], const FVector& Head,
		float PullSpeed, float Dt, float Rise = 0.f);
	void UpdateEdgeWarning(float Target, float Dt);
	void ClearFlake(const AClimbingCrag& Wall, const FVector& Head, FVector* Velocity = nullptr);
	EClimbTransition Fall(const AClimbingCrag& Wall, const FClimbInput (&Input)[2], const FVector& Head, double Dt);
};
