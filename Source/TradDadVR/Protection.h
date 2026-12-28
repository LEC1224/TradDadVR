#pragma once

#include "ClimbCrack.h"
#include "ClimbDifficulty.h"

namespace Protection
{
// Gear coordinates in cm. The head is the origin, the axle runs along
// local X, the lobes open along Y and the cable points down local -Z.
struct FSize
{
	double Width; // Fully expanded cam or the broad face spacing of the nut.
	FColor Color;
	bool bCam;

	double HalfAxle() const { return .97 + .125 * Width; }
	double Closed() const { return .61 * Width; }
	double Pivot() const { return .13 * Width; }
	static constexpr int32 ArcSteps = 12;
	double LobeX(int32 I) const { return (I - 1.5) * .5 * HalfAxle(); }
	double HalfPlate() const { return .1 * HalfAxle(); }
	static double Side(int32 I) { return I == 0 || I == 3 ? -1. : 1.; }
	static TConstArrayView<FVector2D> NutRim();
	FVector NutPoint(double U, double V, double Height) const;
};

// Rotate a rigid, precomputed profile once per lobe, then use the same
// points for both the mesh and the collision sweep.
struct FLobe
{
	FVector Pivot, Radial, Tangent;
	FLobe(const FSize& Size, int32 I, double Pull);
	FVector Point(int32 Step) const;
};

constexpr int32 NutCount = 11;
TConstArrayView<FSize> Catalogue();

enum class EGrade : uint8 { Bad, Okay, Good, Perfect };

struct FFit
{
	double Pull[4] = {}; // 0 fully extended, 1 fully retracted
	double Size = 0.;
	double Depth = 0.;
	double Contact = 0.;
	double Alignment = 0.;
	bool bTouching = false; // Any bearing surface, including one-sided contact.
	bool bSeated = false;
	static constexpr double YellowStart = .30, GreenStart = .58;
	double Score() const;
	double HoldChance(const FClimbDifficulty& Rules) const;
	EGrade Grade() const;
};

constexpr float FlashSeconds = .5f;
FLinearColor Flash(EGrade Grade, float SecondsLeft);

// Slot coordinates. Beyond the lips a nearby panel can have a very
// different face depth from the nearest open crack.
bool NearOpening(const FClimbCrack& Crack, const FVector& P);

// The fit solver never selects a placement or changes the head pose.
FFit Evaluate(const FClimbCrack& Crack, const FSize& Size, const FTransform& Head, double Trigger);

// A one-sided spring reaction can move the axle across the opening
// while the wire pays out. Other axes remain under hand control.
void OpenCam(const FClimbCrack& Crack, const FSize& Size, FTransform& Head, double From, double To);

bool FitsInHand(const FClimbCrack& Crack, const FSize& Size, const FTransform& Head, double Trigger);

// Sweep from the previous head pose toward the hand or along gravity.
// Return false on a hard stop, leaving the last non-penetrating pose.
bool Slide(const FClimbCrack& Crack, const FSize& Size, const FFit& Fit, FTransform& Head,
	const FTransform& Goal);

// A tracked hand can approach from an overlapping loop or move between
// different lip profiles. Keep its sweep separate from a falling nut.
bool MoveHeld(const FClimbCrack& Crack, const FSize& Size, const FFit& Fit, FTransform& Head,
	const FTransform& Goal, bool bFromRack);
}
