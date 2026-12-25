#pragma once

#include "ClimbMotion.h"
#include "Protection.h"

class UMaterialInstanceDynamic;
class UProceduralMeshComponent;

namespace Protection
{
enum class ELocation : uint8 { Rack, InHand, Sliding, Placed, Dropped };
enum class EGearSound : uint8 { NutContact, CamContact, Retract, Clip };

struct FGearSound
{
	EGearSound Type;
	FVector Position;
};

// Shared by the hanging metalwork, the hand test and the running rope.
struct FQuickdraw
{
	inline static const FVector Side = FVector(.26, .966, 0.).GetSafeNormal();
	inline static const FVector Front = Side ^ FVector::DownVector;
	inline static const FVector Eye = FVector(0., 0., -14.15);
	static constexpr double Length = 26.;

	explicit FQuickdraw(const FTransform& Head) : Top(Head.TransformPosition(Eye)) {}
	explicit FQuickdraw(const FVector& Hanger) : Top(Hanger) {}
	FVector Gate() const { return Top - 1.4 * Side + FVector::DownVector * (Length - 3.3); }
	FVector Basket() const { return Top + FVector::DownVector * (Length - 1.15); }
	FVector Top;
};

struct FPiece
{
	ELocation Location = ELocation::Rack;
	int32 Hand = INDEX_NONE;
	FTransform Head = FTransform::Identity;
	FFit Fit;
	float Trigger = 0.f;
	float FlashTime = 0.f;
	double Drop = 0.;
	double Speed = 0.;
	bool bRetracted = false;
	bool bTouching = false;
	bool bTriggerDown = false;
	bool bClipped = false;
	float ContactCooldown = 0.f;

	void Release(const FSize& Size, const FClimbCrack& Crack);
	void Fall(const FSize& Size, const FClimbCrack& Crack, float Dt);
	void Seat();
};

struct FModel
{
	TWeakObjectPtr<UProceduralMeshComponent> Mesh;
	TWeakObjectPtr<UMaterialInstanceDynamic> Material;
	FQuat LastRotation = FQuat::Identity;
	double Pull[4] = {};
	FLinearColor Glow = FLinearColor::Transparent;
	int32 PreviewIndex = INDEX_NONE;

	void Initialize(AActor* Owner, UMaterialInterface* Surface);
	void BuildBelt();
	void Draw(const FSize& Size, const FPiece& Piece, bool bHighlight, bool bVisible);
	void Preview(int32 Index, const FTransform& Pose, float Opacity);
};

struct FSizePicker
{
	int32 Direction = 0;
	float Repeat = 0.f;
	float VisibleTime = 0.f;
	float Scroll = 0.f;

	int32 Step(float Axis, float Dt);
};

struct FHand
{
	int32 Held = INDEX_NONE;
	int32 Near = INDEX_NONE;
	bool bGripping = false;
	bool bPressed = false;
	bool bWaitForRelease = false;
	float Pulse = 0.f;
	FSizePicker Picker;
	// When taking out a piece use motion relative to the pickup pose.
	FTransform Offset = FTransform::Identity;
};

struct FRack
{
	FRack();
	TArray<FPiece> Pieces;
	TArray<FModel> Models;
	FModel Previews[2][4]; // two smaller and two larger per hand
	FModel Belt;
	FHand Hands[2];
	// Contact and placement edges for this frame, including free-sliding nuts.
	TArray<FGearSound, TInlineAllocator<6>> Sounds;

	void Initialize(AActor* Owner, UMaterialInterface* Surface, UMaterialInterface* PreviewMaterial);
	void Reset(bool bKeepPlaced);
	void HideHeld();
	void Read(const FClimbMotion& Motion, const FVector& Head, FClimbInput (&Input)[2], int32 Shortcut = INDEX_NONE);
	void Update(FClimbMotion& Motion, const FVector& Head, const FClimbInput (&Input)[2], const AClimbingCrag& Wall, float Dt);

	static FTransform Slot(int32 Index, const FVector& Eye, const FQuat& Body = FQuat::Identity);
	static double RackScale(const FSize& Size) { return Size.bCam ? .55 : .74; }
	static FTransform Tool(const FTransform& Palm, int32 I);

	int32 Neighbour(int32 Index, int32 Direction) const;
	void Browse(int32 I, const FClimbInput& Sample, const AClimbingCrag& Wall, float Dt);
	void DrawPicker(int32 I, const FVector& Eye);
};
}
