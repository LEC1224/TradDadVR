#pragma once

#include "ProtectionRack.h"

class UWidgetComponent;

// Use the same filtered OpenXR aim for the cursor and the selected control.
// All geometry is in world centimetres except Pixel, in Slate coordinates.
struct FMenuLaser
{
	struct FRay
	{
		FVector Base = FVector::ZeroVector, Origin = FVector::ZeroVector, Aim = FVector::ForwardVector;
		bool bValid = false;
		bool bDown = true, bClicked = false, bGripped = true, bGrabbed = false;
		void Sample(const FTransform& Grip, const FTransform& Point, bool bTracked, float Pull, float Dt, float Squeeze = 0.f);
	};
	struct FHit
	{
		int32 Hand = INDEX_NONE;
		FVector World = FVector::ZeroVector;
		FVector2D Pixel = {-1.,-1.};
		bool bClick = false;
		bool IsValid() const { return Hand!=INDEX_NONE; }
	};
	FRay Rays[2];
	void Initialize(AActor* Owner, UMaterialInterface* Material);
	void Hide();
	void Reset();
	static bool Intersect(const FRay& Ray, const FTransform& Panel, FVector2D Size, FHit& Out);
	FHit Point(const UWidgetComponent* Panel, bool bAllowGrip = false);
	// A world target may be much farther away than the menu panels.
	FHit PointBox(const FTransform& Frame, const FBox& Bounds, const bool (&Free)[2],
		const FVector& Eye, const FVector& Forward, double MinHalfAngle = 0.,
		TFunctionRef<bool(const FVector&)> Visible = [](const FVector&) { return true; });
	// Feed a page contact to the existing physical reach tests without
	// moving the actual tracked hands or forwarding a held trigger.
	static void Project(FClimbInput (&Hands)[2], const FHit& Hit, const FVector& Origin);
	void Draw(const FVector& Grip, const FVector& Tip, const FVector& Normal);

private:
	friend class FClimbMenuTest;
	Protection::FModel Beam, Dot;
	int32 Active = 1;
};
