#pragma once

#include "ClimbRoutes.h"

class UWidgetComponent;

// Snapshot the current OpenXR bindings when preparing a menu or guide.
struct FClimbControls
{
	bool bVR = false;
	bool bTrackpad = false;
	bool bClickToSelect = false;
	bool bIndex = false;
	const TCHAR* MenuKey() const { return bIndex ? TEXT("Left stick click") : TEXT("Menu"); }

	static FClimbControls Detect(bool bInVR);
};

// In-climb pause only. The van owns destination selection.
struct FClimbMenu
{
	enum class EAction { None, Van, DesktopReset };
	bool bOpen = false;
	int32 Selection = 0;

	static int32 PointAt(FVector2D Pixel, bool bProgress);
	EAction Update(bool bToggle, float Axis, bool bAccept, TOptional<int32> Point = {});
	void Observe(bool bToggle, bool bAccept) { bWasToggling = bToggle; bWasAccepting = bAccept; }
	void Draw(UWidgetComponent& Panel, EClimbLevel Current, bool bVR,
		double AltitudeCm, const ClimbRoutes::FAttempt& Attempt, const FVector& Eye) const;

private:
	bool bWasToggling = false;
	bool bWasAccepting = false;
	bool bStickCentered = false;
};
