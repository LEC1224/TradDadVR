#pragma once

#include "ClimbRope.h"

struct FRouteBook;
struct FVanMenu;
class UWidgetComponent;

// The lesson advances from real holds, placements, clips and touchdowns.
// Its route numbers are local to the Birch Slab practice guide.
struct FClimbTutorial
{
	enum class EStep { Off, Choose, Climb, Mount, Rappel, Walk, Cuffs, Rack, Place, Clip, Lead, Anchor, Graduate, ReturnToVan };
	EStep Step = EStep::Off;

	void Arrive(AActor* Owner, UMaterialInterface* Preview, FClimbMotion& Motion, Protection::FRack& Gear,
		FClimbRope& Rope, const AClimbingCrag& Wall, const FVanMenu& Camp, FRouteBook& Guide,
		int32 Choice, int32 Finish, bool bVR);
	void Stop();
	void Hide();
	bool AtMat() const { return Step == EStep::Rack; }
	bool Choosing() const { return Step == EStep::Choose; }
	void Filter(FClimbInput (&Input)[2], const FClimbMotion& Motion, Protection::FRack& Gear, const FVector& Head);
	void Update(FClimbMotion& Motion, const Protection::FRack& Gear, FClimbRope& Rope,
		const AClimbingCrag& Wall, FRouteBook& Guide, const FVector& Head, const FQuat& Look,
		float Dt, bool bVR, bool bLanded);
	bool Returning() const { return Step == EStep::ReturnToVan; }
	bool Graduating() const { return Step == EStep::Graduate; }
	bool Celebrate(const FVector& Eye, const FQuat& Look, float Dt);

private:
	friend class FClimbTutorialTest;
	friend class FClimbMenuTest;
	static constexpr int32 First = 0, Jams = 1, Nuts = 2, Cams = 3;
	static constexpr int32 RedCam = 15, GoldCam = 16;
	FVector VanCentre = FVector::ZeroVector;
	int32 Line = INDEX_NONE;
	int32 Move = INDEX_NONE;
	int32 Piece = INDEX_NONE;
	int32 Wanted = INDEX_NONE;
	int32 CamSide = INDEX_NONE;
	int32 CamPiece = INDEX_NONE;
	float Time = 0.f;
	float ClosedTime = 0.f;
	float NutReminder = 0.f;
	bool bTriggerLearned = false;
	bool bBelowCam = false;
	bool bTracked[2] = {};
	bool bReleased = false;
	FClimbingHand Ghosts[2];
	Protection::FModel SampleCopy, Tool, Strand, Target, OtherWrist, Twist, Confetti;
	FCampLabel Prompt;
	enum class EHint { None, Message, FirstTopo, NutTopo, CamTopo, Walk, Cuffs, Lower, LeftTrigger, RightTrigger };
	TWeakObjectPtr<UWidgetComponent> Panel;
	EHint Hint = EHint::None;
	bool bLastVR = false, bInVR = false;
	FTransform View = FTransform::Identity;
	FString Message, Status;
	void Initialize(AActor* Owner, UMaterialInterface* Preview);
	void ShowHint(EHint Control, const TCHAR* Text = TEXT(""), const TCHAR* Detail = TEXT(""));
	bool TeachTrigger(const Protection::FRack& Gear, float Dt);
	void HideHint();
	void Enter(EStep Next);
	void Choose(int32 Route, const AClimbingCrag& Wall, FRouteBook& Guide, bool bVR);
	void CheckGear(const Protection::FRack& Gear, const AClimbingCrag& Wall);
	void HideAnimatedParts();
	void ShowTarget(const FVector& Point, const FVector& Eye, double Radius);
	void ShowGear(const FClimbMotion& Motion, const Protection::FRack& Gear, const FClimbRope& Rope,
		const AClimbingCrag& Wall, const FVector& Eye, float Dt, bool bVR);
	bool TeachNutFit(const Protection::FRack& Gear, const FVector& Eye, float Dt);
	void GuideNuts(const Protection::FRack& Gear, const FVector& Eye);
	void ShowClimb(const FClimbMotion& Motion, const AClimbingCrag& Wall, const FVector& Eye, float Dt, bool bVR);
};
