#pragma once

#include "ClimbRoutes.h"

class UWidgetComponent;

// In-climb pause only. The van owns destination selection.
struct FClimbMenu
{
	enum class EAction { None, Respawn, Van };
	bool bOpen = false;
	int32 Selection = 0;

	EAction Update(bool bToggle, float Axis, bool bAccept);
	void Observe(bool bToggle, bool bAccept) { bWasToggling = bToggle; bWasAccepting = bAccept; }
	void Draw(UWidgetComponent& Panel, EClimbLevel Current, bool bVR,
		double AltitudeCm, const ClimbRoutes::FAttempt& Attempt, const FVector& Eye) const;

private:
	bool bWasToggling = false;
	bool bWasAccepting = false;
	bool bStickCentered = false;
};
