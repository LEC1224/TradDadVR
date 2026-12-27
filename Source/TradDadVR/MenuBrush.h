#pragma once

#include "ProtectionRack.h"

class UWidgetComponent;

// Use OpenXR aim for selection, and the grip for the base of the pole.
// All geometry is in world centimetres except Pixel, in Slate coordinates.
struct FMenuBrush
{
	struct FRay
	{
		FVector Base = FVector::ZeroVector, Origin = FVector::ZeroVector, Aim = FVector::ForwardVector;
		bool bValid = false;
		bool bDown = true, bClicked = false;
		void Sample(const FTransform& Grip, const FTransform& Point, bool bTracked, float Pull);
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
	FHit Point(TConstArrayView<UWidgetComponent*> Pages);
	FHit Point(UWidgetComponent* Page) { return Point(MakeArrayView(&Page, 1)); }
	// Feed a page contact to the existing physical reach tests without
	// moving the actual tracked hands or forwarding a held trigger.
	static void Project(FClimbInput (&Hands)[2], const FHit& Hit, const FVector& Origin);
	void Draw(const FVector& Grip, const FVector& Tip);

private:
	friend class FClimbMenuTest;
	Protection::FModel Handle, Shaft, Head;
	int32 Active = 1;
	double Reach[2] = {40.,40.};
};
