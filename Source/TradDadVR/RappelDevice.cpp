#include "RappelDevice.h"

#include "ClimbRope.h"
#include "ClimbMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"

bool FRappelDevice::Read(int32 I, const FVector& Grip, const FTransform& Belt, FClimbInput& Sample,
	Protection::FHand& Control, const FClimbRope& Rope)
{
	const FVector Local = Belt.InverseTransformPosition(Grip);
	if (Hand != I)
	{
		const bool bClose = Hand == INDEX_NONE && FVector::Dist(Local, bMounted ? Front : Rear) < (bMounted ? 6. : 10.);
		if (bClose && !bNear[I]) Control.Pulse = .15f;
		bNear[I] = bClose;
		if (!bClose || !Control.bPressed) return false;
		Hand = I;
		Control.Pulse = .3f;
		bFeeding = false;
	}

	Sample.bUsingGear = true;
	Sample.Squeeze = 0.f;
	if (!bMounted)
	{
		Carry = FTransform(Sample.Rotation, Grip);
		double Gap = 7.;
		if (!Rope.Spans.IsEmpty()) Rope.Spans[0].Nearest(Grip, Gap);
		const bool bFits = Rope.AnchorClip != INDEX_NONE && Rope.Anchor.Z > Belt.GetLocation().Z + Front.Z + 2. && Gap < 7.;
		if (bFits && !bReady) Control.Pulse = .22f;
		bReady = bFits;
		if (!Control.bGripping)
		{
			bMounted = bFits;
			bClicked = bFits;
			Control.Pulse = bFits ? .54f : .12f;
			bReady = false;
		}
	}
	else
	{
		Feed = Control.bGripping ? FMath::SmoothStep(.08, .98, double(Sample.Trigger)) : 0.;
		bFeeding |= Feed > 0.;
		// Once the player starts feeding rope, allow free hand movement
		// until the grip is released. Stowing takes a separate side pull.
		if (!bFeeding && FMath::Abs(Local.Y - Front.Y) > 18.)
		{
			bMounted = false;
			bClicked = true;
			Hand = INDEX_NONE;
			Control.bWaitForRelease = true;
			Control.Pulse = .34f;
			return true;
		}
	}
	if (!Control.bGripping)
	{
		Hand = INDEX_NONE;
		Control.bWaitForRelease = Sample.Trigger >= .26f;
	}
	return true;
}

double FRappelDevice::Payout(double Dt)
{
	// An assisted brake for play. Letting go or losing tracking always
	// stops the feed even if the last trigger sample was fully squeezed.
	const double Target = bMounted && Hand != INDEX_NONE ? 135. * Feed : 0.;
	Speed = FMath::FInterpConstantTo(Speed, Target, Dt, Target < Speed ? 780. : 260.);
	return Speed * Dt;
}

void FRappelDevice::Render(const FTransform& Belt, Protection::FModel& Model) const
{
	if (!Model.Mesh.IsValid()) return;
	const FTransform RearPose(FRotator(0., 0., 180.), Rear);
	const FTransform Pose = bMounted ? FTransform(Front) * Belt : Hand == INDEX_NONE ? RearPose * Belt : Carry;
	Model.Mesh->SetWorldTransform(Pose);
	const FLinearColor Highlight = bReady ? FLinearColor(.07f, .52f, .22f, .28f) :
		Hand == INDEX_NONE && (bNear[0] || bNear[1]) ? FLinearColor(.18f, .25f, .18f, .16f) :
		FLinearColor::Transparent;
	if (Model.Glow != Highlight)
	{
		Model.Glow = Highlight;
		Model.Material->SetVectorParameterValue(TEXT("Flash"), Highlight);
	}
}

void FRappelDevice::Build(Protection::FModel& Model)
{
	FClimbMesh Mesh;
	const FLinearColor Body(.015f, .4f, .51f, .36f);
	const FLinearColor Rim(.13f, .77f, .81f, .36f);
	const FLinearColor Inside(.012f, .095f, .14f, .3f);
	const FLinearColor Steel(.65f, .71f, .74f, .5f);
	const FLinearColor Cable(.025f, .035f, .042f, .1f);
	const FLinearColor Lock(.92f, .45f, .042f, .34f);
	// Twin flared channels, open through the bottom to the keeper and
	// locking carabiner. The bight passes through the left channel.
	for (double Y : {-.96, .96})
	{
		constexpr int32 Count = 20;
		auto Point = [Y](int32 J, bool bTop, bool bOuter)
		{
			const double A = (J + .5) * 2. * UE_DOUBLE_PI / Count;
			const double C = FMath::Cos(A), S = FMath::Sin(A);
			const double Radius = bOuter ? .94 : .68;
			const double X = (C > 0. ? 1.08 : -1.08) + C * Radius;
			return FVector(X * (bTop ? 1.14 : 1.), Y + S * Radius, bTop ? 1.11 + .16 * X : -1.08);
		};
		for (int32 J = 0; J < Count; ++J)
		{
			const FVector A = Point(J, false, true), B = Point(J + 1, false, true);
			const FVector C = Point(J + 1, true, true), D = Point(J, true, true);
			const FVector U = Point(J, false, false), V = Point(J + 1, false, false);
			const FVector W = Point(J + 1, true, false), X = Point(J, true, false);
			Mesh.Face(A, B, C, D, A - U, Body);
			Mesh.Face(U, V, W, X, U - A, Inside);
			Mesh.Face(D, C, W, X, FVector::UpVector, Rim);
			Mesh.Face(A, B, V, U, FVector::DownVector, Body);
			Mesh.Rod(C, D, .09, Rim, 6);
		}
		for (double Height : {-.65, -.26, .13, .52, .91})
			Mesh.Rod({2.05 + Height * .14, Y - .42, Height}, {2.05 + Height * .14, Y + .42, Height}, .115, Rim);
	}
	Mesh.Sweep({{-1.6, 0., -.6}, {-1.65, 0., -3.4}, {-1.1, 0., -5.3}, {0., 0., -5.7},
		{1.1, 0., -5.3}, {1.65, 0., -3.4}, {1.6, 0., -.6}}, .19, Cable);
	Mesh.Sweep({{0., 2.48, -4.1}, {0., 2.54, -3.25}, {0., 1.85, -2.54}, {0., .3, -2.38},
		{0., -1.86, -2.58}, {0., -2.38, -3.13}, {0., -2.51, -4.32}, {0., -1.68, -8.16},
		{0., -.94, -9.05}, {0., .27, -9.31}, {0., 1.27, -8.76}, {0., 1.6, -7.65}}, .49, Steel, 10);
	Mesh.Rod({0., 1.6, -7.88}, {0., 2.48, -3.85}, .44, Cable);
	Mesh.Rod({0., 1.99, -6.1}, {0., 2.4, -4.18}, .69, Lock, 12);
	for (double T : {.14, .3, .46, .62, .78})
	{
		const FVector P(0., 1.99 + .41 * T, -6.1 + 1.92 * T);
		Mesh.Rod(P, P + FVector(0., .02, .09), .705, Steel, 12);
	}
	Mesh.Upload(*Model.Mesh.Get());
}
