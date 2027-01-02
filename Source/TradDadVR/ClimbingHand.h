#pragma once

#include "CoreMinimal.h"
#include "ClimbCrack.h"
#include "Templates/PimplPtr.h"

class AActor;
class UMaterialInterface;
class UProceduralMeshComponent;
class USceneComponent;
struct FClimbContact;
namespace ClimbingHands { struct FHandSurface; }

enum class EClimbGrip : uint8
{
	Free,
	Ledge,
	Undercling,
	Sidepull,
	Gaston,
	Sloper,
	FingerJam,
	HandJam,
	FistJam,
	ThumbFistStack,
	Gear,
	Rope,
	Point
};

inline bool IsFist(EClimbGrip Grip)
{
	return Grip == EClimbGrip::FistJam || Grip == EClimbGrip::ThumbFistStack;
}

inline bool IsJam(EClimbGrip Grip)
{
	return Grip == EClimbGrip::FingerJam || Grip == EClimbGrip::HandJam || IsFist(Grip);
}

struct FClimbDigit
{
	FVector First, Second, Tip, Back;
};

/** One skinned surface per controller. Local X runs towards the fingers, Z towards the knuckles. */
class FClimbingHand
{
public:
	static constexpr double WristToPalmCm = 4.75;
	// Centre of the rope between the palm and the curled fingers. The
	// strand crosses the hand along local Y, past all four finger pads.
	inline static const FVector RopeCentre{2.52, 0., -2.05};
	static constexpr double RopeHalfGrip = 4.6;
	static FVector FingerBase(int32 I, bool bLeft);
	static double FingerLength(int32 I);
	static FVector PointingTip(bool bLeft);
	// The bearing surface is on the pad, partway along the last bone.
	static constexpr double PadFraction = .76;
	static double PadRadius(int32 I);
	static double PadReach(int32 I);
	static FClimbDigit CurlToPad(int32 I, const FVector& Goal, const FVector& Direction);
	static EClimbGrip MeasureJam(FTransform& Palm, bool bLeft, EClimbGrip Previous, FClimbContact& Out,
		EClimbLevel Level = EClimbLevel::Hallinden, const FClimbCrack* Cross = nullptr);
	static float JamQuality(EClimbGrip Grip, const FClimbContact& Hit);
	static bool HasOpposition(const FTransform& Palm, bool bLeft, EClimbGrip Grip, const FClimbContact& Hit,
		EClimbLevel Level);
	void Initialize(AActor* Owner, USceneComponent* Parent, UMaterialInterface* Material, bool bIsLeft, bool bGhost = false);
	// Returns true when the local skin changed and required a vertex upload.
	bool Update(const FTransform& PalmWorld, const FClimbContact& Contact, EClimbGrip Grip,
		float DeltaSeconds, float GripStrength = 1.f, float Stamina = 1.f, EClimbLevel Level = EClimbLevel::Hallinden, bool bResting = false);
	void SetVisible(bool bVisible);
	void SetMaterial(UMaterialInterface* Material, const FVector& OverlayView);

private:
	static EClimbGrip MeasureSlot(FTransform& Palm, bool bLeft, EClimbGrip Previous, FClimbContact& Out,
		const FClimbCrack& Crack);
	TWeakObjectPtr<UProceduralMeshComponent> Mesh;
	TPimplPtr<ClimbingHands::FHandSurface> SkinBuffer;
	FTransform LastPose = FTransform::Identity;
	FVector LastWristAxis = FVector::ZeroVector;
	FVector OverlayDirection = FVector::ZeroVector;
	float LastFingerLock = 0.f;
	FClimbDigit Digits[5];
	EClimbGrip ActiveGrip = EClimbGrip::Free;
	EClimbLevel ActiveLevel = EClimbLevel::Hallinden;
	float BlendTime = 0.f;
	float ThumbWrap = 0.f;
	int32 GripBars = 5;
	int32 StaminaPercent = 100;
	bool bLeft = false;
	bool bGuide = false;
	bool bPlaced = false;
	bool bTouching = false;
	bool bLoaded = false;
	bool bMatching = false;
};
