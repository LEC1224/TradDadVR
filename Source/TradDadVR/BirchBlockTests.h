#pragma once

#include "ProtectionRack.h"

// Use the same tracked grip and insertion path in the interactive route
// captures and the headless placement test. All distances are in cm.
struct FBirchBlockSample
{
	const FClimbCrack& Slot;
	double U;

	FVector Lip() const { return Slot.Frame().TransformPosition(Slot.Point(U)); }

	// Two approaches to exactly the same plate beside Silver Birch.
	static FVector SilverPlate(bool bShallow)
	{
		const FVector Deep(2.411, -45.658, 384.501);
		return bShallow ? Deep - FVector(2., 0., 2.) : Deep;
	}

	// Look in from air, just as a player reaching towards the upright
	// split would. There is no authored route or slot ID on either rock.
	static const FClimbCrack* BetweenPlates(const AClimbingCrag& Wall, double Z, double& Along)
	{
		const double Y = -417. + .24 * (Z - 184.);
		for (double X = -100.; X < 105.; X += 4.)
		{
			const FVector Approach(X, Y, Z);
			const auto* S = Wall.CrossCrack(Approach);
			if (!S || S->LoadsOverLip()) continue;
			Along = S->Frame().InverseTransformPosition(Approach).Z;
			return S;
		}
		return nullptr;
	}

	static bool TakeFace(const AClimbingCrag& Wall, const FVector& Head, const FTransform& Pose, FClimbMotion& Motion)
	{
		Motion.Origin = Pose.GetLocation() - Head - FVector(44., 15., 3.);
		FClimbInput Input[2] = {};
		Input[1] = {Pose.GetLocation() - Motion.Origin, 1.f, true, Pose.GetRotation()};
		Motion.Step(Wall, Input, Head, 1.f / 90.f);
		return Motion.Hands[1].IsHolding();
	}

	bool Jam(const AClimbingCrag& Wall, const FVector& Head, FClimbMotion& Motion) const
	{
		const FVector Along = Slot.Point(U + 3.) - Slot.Point(U - 3.);
		const FQuat Tilt = FRotationMatrix::MakeFromXZ(FVector::ForwardVector, Along).ToQuat();
		const FQuat Q = Slot.Frame().GetRotation() * Tilt * FRotator(0., 0., 90.).Quaternion();
		Motion.Origin = Lip() - Head - FVector(44., 18., 0.);
		FClimbInput Input[2] = {};
		Input[1] = {Lip() + FVector(3., 0., 0.) - Motion.Origin, 1.f, true, Q};
		Motion.Step(Wall, Input, Head, 1.f / 90.f);
		const auto& Hand = Motion.Hands[1];
		return Hand.Grip == EClimbGrip::HandJam && Hand.Contact.Cross == &Slot;
	}

	FTransform CamTarget() const
	{
		// Centre the axle on the two banks 7 cm inside the mouth. The
		// lips and the interior may run at different angles.
		const double X = Slot.MouthX(U) + 7.;
		auto CentreAt = [&](double At)
		{
			const FVector2D Gap = Slot.Section(X, At);
			return FVector(X, .5 * (Gap.X + Gap.Y), At);
		};
		const FVector Axle = CentreAt(U - 1.5) - CentreAt(U + 1.5);
		const FQuat Direction = FRotationMatrix::MakeFromZX(FVector::ForwardVector, Axle).ToQuat();
		return FTransform(Direction, CentreAt(U)) * Slot.Frame();
	}

	bool PlaceRed(const AClimbingCrag& Wall, Protection::FPiece& Piece) const
	{
		using namespace Protection;
		const FTransform Aim = CamTarget();
		FFit Folded;
		for (double& Pull : Folded.Pull) Pull = 1.;
		Piece.Head = Aim;
		Piece.Head.AddToTranslation(FVector(-15., 0., 0.));
		const auto& Cam = Catalogue()[15];
		if (!MoveHeld(Slot, Cam, Folded, Piece.Head, Aim, false)) return false;
		OpenCam(Slot, Cam, Piece.Head, 1., 0.);
		Piece.Fit = Evaluate(Slot, Cam, Piece.Head, 0.);
		if (!Piece.Fit.bSeated) return false;
		Piece.Seat();
		Piece.ResolveDraw(Wall);
		return true;
	}
};
