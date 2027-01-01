#pragma once

#include "ProtectionRack.h"

namespace GearTestPlacement
{
using namespace Protection;

constexpr double Depth = 6.;

// The gap across a leaning joint is smaller than the horizontal distance
// between its lips. These estimates only choose trials, never the grade.
inline FVector Bearing(const FClimbCrack& Crack, double Z)
{
	return Crack.Point(Z + 2.) - Crack.Point(Z - 2.);
}

inline double Width(const FClimbCrack& Crack, double Z)
{
	const FVector Rise = Bearing(Crack, Z);
	const FVector2D Edges = Crack.Section(Crack.MouthX(Z) + Depth, Z);
	const FVector Into = Crack.InsertionAxis(Z);
	const double Drift = Rise | (FVector::UpVector ^ Into);
	return (Edges.Y - Edges.X) * Into.X * Rise.Z / FVector2D(Drift, Rise.Z).Size();
}

// Start outside the lip. Sweep the entire retracted head or nut through
// the bevel using the same clearance checks as a tracked hand.
inline bool Place(const FClimbCrack& Crack, const FSize& Size, double Z, bool bWide, FPiece& Piece,
	FTransform* Insertion = nullptr)
{
	const double Entry = Size.bCam ? Z : Z + 7.;
	if (!Crack.IsOpen(Entry)) return false;
	// A big cam has a longer axle and a taller lobe that sweeps
	// back toward the lip. Give the outer plate room to clear it.
	const double Inset = FMath::Max(Depth, .58 * Size.Width);
	FVector P = Crack.Point(Entry);
	P.X += Inset;
	const FVector2D Gap = Crack.Section(P.X, Entry);
	P.Y = .5 * (Gap.X + Gap.Y);
	const FVector Into = Crack.InsertionAxis(Entry);
	const FQuat Along = FRotationMatrix::MakeFromXZ(Into, Bearing(Crack, Z)).ToQuat();
	FQuat Rotation = Along * FRotator(Size.bCam ? -22. : -15., 0., 0.).Quaternion();
	if (bWide) Rotation *= FQuat(FVector::UpVector, UE_DOUBLE_HALF_PI);
	if (Insertion) *Insertion = FTransform(Rotation, P);
	Piece.Location = ELocation::InHand;
	Piece.Head = FTransform(Rotation, P - Into * ((Inset + Size.Width + 2.5) / Into.X));
	if (Size.bCam)
		for (double& Pull : Piece.Fit.Pull) Pull = 1.;
	if (!MoveHeld(Crack, Size, Piece.Fit, Piece.Head, FTransform(Rotation, P), false)) return false;

	if (Size.bCam) OpenCam(Crack, Size, Piece.Head, 1., 0.);
	Piece.Fit = Evaluate(Crack, Size, Piece.Head, 0.);
	if (Size.bCam)
	{
		if (!Piece.Fit.bSeated) return false;
		Piece.Seat();
	}
	else
	{
		// A nut must enter loose and move under gravity before it bears.
		// Evaluate checks opposed contacts and narrowing below the seat.
		Piece.Release(Size, Crack);
		if (Piece.Location != ELocation::Sliding) return false;
		for (int32 Frame = 0; Frame < 30 && Piece.Location == ELocation::Sliding; ++Frame)
			Piece.Fall(Size, Crack, 1.f / 90.f);
		if (Entry - Piece.Head.GetLocation().Z < .1) return false;
	}
	return Piece.Location == ELocation::Placed && Piece.Fit.Grade() >= EGrade::Okay;
}
}
