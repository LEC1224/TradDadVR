#pragma once

#include "ClimbCrack.h"

class UWidgetComponent;

// In-climb pause only. The van owns destination selection.
struct FClimbMenu
{
	enum class EAction { None, Respawn, Van };
	bool bOpen = false;
	int32 Selection = 0;

	EAction Update(bool bToggle, float Axis, bool bAccept);
	void Draw(UWidgetComponent& Panel, EClimbLevel Current, bool bVR,
		double AltitudeCm = 0., int32 Belay = INDEX_NONE) const;

private:
	bool bWasToggling = false;
	bool bWasAccepting = false;
	bool bStickCentered = false;
};
