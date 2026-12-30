#pragma once

#include "ProtectionRack.h"

struct FRappelDevice
{
	inline static const FVector Rear{-20., 0., -60.};
	// The empty training harness leaves the right hip free and in view.
	inline static const FVector Hip{8., 21., -60.};
	// Lower basket threads the opening between waist webbing and the
	// upright tie-in. The loaded end tips out and up in front of it.
	inline static const FVector Loop{8., 0., -56.6};
	inline static const FQuat Tilt = FRotator(-32., 0., 0.).Quaternion();
	inline static const FVector Basket{0., 0., -9.31};
	inline static const FVector Front = Loop - Tilt.RotateVector(Basket);
	static FTransform Mount() { return FTransform(Tilt, Front); }
	// Local to the tube. The lead runs out through the forward opening.
	inline static const FVector Outlet{1., -.96, 1.5};

	int32 Hand = INDEX_NONE;
	FTransform Carry = FTransform::Identity;
	bool bMounted = false;
	bool bReady = false;
	bool bNear[2] = {};
	bool bClicked = false;
	bool bCenterStick = true;
	double Feed = 0.;
	double Speed = 0.;

	bool Read(int32 I, const FVector& Grip, const FTransform& Belt, FClimbInput& Sample, Protection::FHand& Control,
		const FVector& Stow = Rear);
	void Drive(float Axis, bool bEnabled);
	double Payout(double Dt);
	void Render(const FTransform& Belt, Protection::FModel& Model, const FVector& Stow = Rear) const;
	static void Build(Protection::FModel& Model);
};
