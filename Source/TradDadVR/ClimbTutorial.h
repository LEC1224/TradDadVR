#pragma once

#include "ClimbRope.h"

// Reads the same finished contacts, gear and rope that drive player feedback.
// Only the practice loadout and arrival stance are set by the lesson.
struct FClimbTutorial
{
	enum class EStep { Off, RackCam, RackNut, PlaceCam, ClipCam, PlaceNut, ClipNut, Jugs, Hands, Fists, Fingers, Summit, Complete };
	EStep Step = EStep::Off;

	void Start(AActor* Owner, UMaterialInterface* Preview, FClimbMotion& Motion, Protection::FRack& Gear);
	void Stop();
	void Hide();
	bool AtMat() const { return Step == EStep::RackCam || Step == EStep::RackNut; }
	void Update(const FClimbMotion& Motion, const Protection::FRack& Gear, const FClimbRope& Rope,
		const AClimbingCrag& Wall, const FVector& Head, float Dt, bool bVR);

private:
	friend class FClimbTutorialTest;
	static constexpr int32 RedCam = 15, GoldNut = 8;
	FClimbingHand Ghosts[2];
	Protection::FModel SampleCopy, Tool, Strand, Target, Twist;
	FCampLabel Prompt, Direction;
	float Time = 0.f;
	int32 Move = INDEX_NONE;
	int32 Piece = INDEX_NONE;
	void Advance(const FClimbMotion& Motion, const Protection::FRack& Gear);
	void HideAnimatedParts();
	void ShowTarget(const FVector& Point, const FVector& Eye, double Radius);
	void ShowGear(const FClimbMotion& Motion, const Protection::FRack& Gear, const FClimbRope& Rope,
		const AClimbingCrag& Wall, const FVector& Eye, float Dt, bool bVR);
	void ShowClimb(const FClimbMotion& Motion, const AClimbingCrag& Wall, const FVector& Eye, float Dt, bool bVR);
};
