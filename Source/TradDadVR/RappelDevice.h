#pragma once

#include "ProtectionRack.h"

struct FClimbRope;

struct FRappelDevice
{
	inline static const FVector Rear{-20., 0., -60.};
	inline static const FVector Front{16., 5., -47.};
	// Local to the tube. The lead runs out through the forward opening.
	inline static const FVector Outlet{1., -.96, 1.5};

	int32 Hand = INDEX_NONE;
	FTransform Carry = FTransform::Identity;
	bool bMounted = false;
	bool bReady = false;
	bool bNear[2] = {};
	bool bClicked = false;
	bool bFeeding = false;
	double Feed = 0.;
	double Speed = 0.;

	bool Read(int32 I, const FVector& Grip, const FTransform& Belt, FClimbInput& Sample,
		Protection::FHand& Control, const FClimbRope& Rope);
	double Payout(double Dt);
	void Render(const FTransform& Belt, Protection::FModel& Model) const;
	static void Build(Protection::FModel& Model);
};
