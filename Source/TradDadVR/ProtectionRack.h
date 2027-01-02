#pragma once

#include "ClimbMotion.h"
#include "Protection.h"
#include "CampLabel.h"

class UMaterialInstanceDynamic;
class UProceduralMeshComponent;

namespace Protection
{
// The rope, the hands and the meshes all refer to the same stable copy
// number. A change to the order on a loop must never renumber a clip.
struct FLoadout
{
	static constexpr int32 Limit = 13;
	static constexpr int32 Capacity = 2 * Limit;
	struct FItem
	{
		int32 Size = INDEX_NONE;
		int32 Side = INDEX_NONE;
	};

	int32 LoopLimit = Limit;
	static FLoadout Starter();
	int32 Count(int32 Side) const;
	int32 Add(int32 Size, int32 Side);
	bool Move(int32 J, int32 Side);
	void Remove(int32 J) { Items[J] = {}; }
	const FItem& operator[](int32 J) const { return Items[J]; }

private:
	FItem Items[Capacity];
};

enum class ELocation : uint8 { Rack, InHand, Sliding, Placed, OnRope, Dropped, Lost };
enum class EGearSound : uint8 { NutContact, CamContact, Retract, Clip, RopeClip, Rip, RackClip };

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
	bool HangFromBolt(const AClimbingCrag& Wall);
	// Each carabiner pivots in its own sewn eye. All three links stay
	// rigid, including when only the top one rests on a shelf.
	static constexpr double Bar = 7.45;
	static constexpr double Web = Length - 2. * Bar;
	FVector UpperEye() const { return Top - Bar * Upper.GetAxisZ(); }
	FVector LowerEye() const { return UpperEye() - Web * Sling.GetAxisZ(); }
	FVector Gate() const { return LowerEye() + Rotation.RotateVector(-1.4 * Side + FVector::DownVector * (Bar - 3.3)); }
	static constexpr double ToBasket = Bar - 1.15;
	FVector Basket() const { return LowerEye() - ToBasket * Rotation.GetAxisZ(); }
	FVector Pin(double Sign) const { return Basket() + (.85 * Sign) * Rotation.RotateVector(Front); }
	FVector Top;
	FQuat Upper = FQuat::Identity, Sling = FQuat::Identity, Rotation = FQuat::Identity;
};

struct FPiece
{
	ELocation Location = ELocation::Rack;
	int32 Hand = INDEX_NONE;
	FTransform Head = FTransform::Identity;
	FFit Fit;
	// Only a fresh grip on a seated cam can initiate a grip-only bump.
	// While withdrawing, hold the wires until the head clears or the
	// player takes over with the trigger.
	TOptional<FVector> CamGrab;
	float Trigger = 0.f;
	float FlashTime = 0.f;
	double Drop = 0.;
	double Speed = 0.;
	double FromKnot = 0.; // Arc length along the lead, in cm, for pulled protection.
	int32 HangSlot = INDEX_NONE; // Keep each piece on its side when another is removed.
	bool bRetracted = false;
	bool bTouching = false;
	bool bTriggerDown = false;
	bool bClipped = false;
	float ContactCooldown = 0.f;
	TOptional<FQuickdraw> Hanging;

	FQuickdraw Draw() const
	{
		return Hanging.IsSet() && (Location == ELocation::Placed || Location == ELocation::OnRope)
			? *Hanging : FQuickdraw(Head);
	}
	void ResolveDraw(const AClimbingCrag& Wall);
	void Release(const FSize& Size, const FClimbCrack& Crack, bool bDropOnMiss = false);
	void KnockLoose();
	void PullFree(double LeadCm);
	void FallToGround(const AClimbingCrag& Wall, float Dt);
	void Fall(const FSize& Size, const FClimbCrack& Crack, float Dt);
	void Seat();
};

struct FModel
{
	TWeakObjectPtr<UProceduralMeshComponent> Mesh;
	TWeakObjectPtr<UMaterialInstanceDynamic> Material;
	FQuickdraw LastDraw{FQuickdraw::Eye};
	double Pull[4] = {};
	FLinearColor Glow = FLinearColor::Transparent;
	int32 PreviewIndex = INDEX_NONE;
	double LastWidth = 0.;
	bool bWasCam = false;

	void Initialize(AActor* Owner, UMaterialInterface* Surface);
	void BuildBelt(int32 Left, int32 Right);
	void BuildBolt(const FVector& Stud, const FQuickdraw& Pose);
	// Returns true when the local hardware required a vertex upload.
	bool Draw(const FSize& Size, const FPiece& Piece, bool bHighlight, bool bVisible,
		FLinearColor LoopGlow = FLinearColor::Transparent);
	static FLinearColor LoopColor(bool bFull)
	{
		return bFull ? FLinearColor(.64f, .04f, .025f, .5f) : FLinearColor(.06f, .43f, .21f, .3f);
	}
	void Preview(int32 Index, const FTransform& Pose, float Opacity, double Trigger = .22);
	void Highlight(FLinearColor Color);
};

struct FGearMat
{
	inline static const FTransform Approach = FTransform(FRotator(0., -90., 0.), FVector(-152., -153., 78.));
	FTransform Frame = FTransform::Identity;
	TArray<FTransform> Samples;
	TArray<FModel> Stock;
	TArray<int32> Owned, Available;
	FModel Cloth, Table, Lifted[2];
	FCampLabel Label;
	FString Status;
	bool bVisible = false;
	bool bOnTable = false;
	int32 FullSide = INDEX_NONE;
	float FullTime = 0.f;

	void Initialize(AActor* Owner, UMaterialInterface* Surface, UMaterialInterface* Camper);
	void Place(const FTransform& Location, bool bUseTable = false);
	static double StoneZ(const FTransform& Stone, double X, double Y);
	void MoveTo(const FTransform& Location);
	void Hide();
	static bool BoulderBlocks(const FVector& Feet);
	bool Blocks(const FVector& Feet) const;
	static bool BlocksAt(const FTransform& Location, const FVector& Feet, bool bTable = false);
	bool Over(const FVector& Grip) const;
	// The first copy of each size keeps its catalogue index so the
	// tutorial can always find its demonstration pieces.
	struct FLoose
	{
		int32 Size = INDEX_NONE;
		FVector2D Head = FVector2D::ZeroVector, Along = FVector2D::ZeroVector;
		FTransform Rest = FTransform::Identity, From = FTransform::Identity;
		double Elapsed = 0., Duration = 0.;
	};
	TArray<FLoose> Loose;
	TArray<int32> Layers; // bottom to top, containing only pieces on the cloth
	int32 Nearest(const FVector& Grip) const;
	int32 Take(int32 Slot);
	void Drop(int32 Size, const FVector* Grip = nullptr);
	void Scatter();
	void Settle(bool bInstant);
	void Animate(float Dt);
	double SurfaceZ(double X, double Y) const;
	void MakeCloth();
private:
	void SetSurface(const FTransform& Location, bool bUseTable);
	FRandomStream Toss;
	bool bMoving = false;
	void TossPiece(int32 Slot, const FVector* Grip);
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
	int32 Supply = INDEX_NONE;
	int32 NearSupply = INDEX_NONE;
	bool IsCarrying() const { return Held != INDEX_NONE || Supply != INDEX_NONE; }
	bool bGripping = false;
	bool bPressed = false;
	bool bWaitForRelease = false;
	bool bRebasePickup = false;
	float Pulse = 0.f;
	FSizePicker Picker;
	// The controller can change tracking spaces while the fingers stay
	// planted on a piece. Only the controller offset needs to change.
	FTransform Offset = FTransform::Identity;
	FTransform PalmOnPiece = FTransform::Identity;
};

// Outside openings, use the actual rock under the nut or cam.
FVector FaceCorrection(const AClimbingCrag& Wall, const FSize& Size, const FTransform& Head, double Trigger);

struct FRack
{
	explicit FRack(const FLoadout& Kit = FLoadout::Starter());
	FLoadout Loadout;
	FClimbDifficulty Rules = FClimbDifficulty::Preset(FClimbDifficulty::EMode::BoulderBro);
	TArray<FPiece> Pieces;
	TArray<FModel> Models;
	FModel Previews[2][4]; // two smaller and two larger per hand
	FModel Belt;
	FGearMat Mat;
	int32 LoopSizes[2] = {};
	FHand Hands[2];
	// Contact and placement edges for this frame, including free-sliding nuts.
	TArray<FGearSound, TInlineAllocator<6>> Sounds;

	void Initialize(AActor* Owner, UMaterialInterface* Surface, UMaterialInterface* PreviewMaterial,
		UMaterialInterface* Camper);
	void Reset(bool bKeepPlaced, bool bKeepDropped = false);
	void HideHeld();
	void Read(const FClimbMotion& Motion, const FVector& Head, FClimbInput (&Input)[2], int32 Shortcut = INDEX_NONE);
	void Update(FClimbMotion& Motion, const FVector& Head, const FClimbInput (&Input)[2], const AClimbingCrag& Wall, float Dt);
	void SlideOnRope(TConstArrayView<FVector> Lead, const FQuat& Body, float Dt);

	const FSize& Size(int32 J) const { return Catalogue()[Loadout[J].Size]; }
	int32 OnLoop(int32 Side) const;
	static FVector LoopPoint(int32 Side, int32 Count, double T);
	int32 LoopAt(const FVector& LocalGrip) const;
	FTransform Slot(int32 Index, const FVector& Eye, const FQuat& Body = FQuat::Identity) const;
	static double RackScale(const FSize& Size) { return Size.bCam ? .55 : .74; }
	static FTransform Tool(const FTransform& Palm, int32 I);

	int32 Neighbour(int32 Index, int32 Direction) const;
	void Browse(int32 I, const FClimbInput& Sample, const AClimbingCrag& Wall, float Dt);
	void DrawPicker(int32 I, const FVector& Eye);
	void RackAtMat(const FClimbMotion& Motion, const FVector& Eye, const FClimbInput (&Input)[2], float Dt);
};
}
