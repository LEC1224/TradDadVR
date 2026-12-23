#pragma once

#include "ClimbCrack.h"

class UWidgetComponent;

// Two actions followed by the other two climbs. A destination means
// return to its base, including when it is the current level.
struct FClimbMenu
{
	bool bOpen = false;
	int32 Selection = 0;

	TOptional<EClimbLevel> Update(EClimbLevel Current, bool bToggle, float Axis, bool bAccept);
	void Draw(UWidgetComponent& Panel, EClimbLevel Current, bool bVR) const;

private:
	bool bWasToggling = false;
	bool bWasAccepting = false;
	bool bStickCentered = false;
};
