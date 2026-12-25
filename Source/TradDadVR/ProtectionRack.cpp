#include "ProtectionRack.h"

#include "ProceduralMeshComponent.h"

namespace Protection
{
void FPiece::Seat()
{
	Location = ELocation::Placed;
	bTriggerDown = false;
	FlashTime = FlashSeconds;
}

void FPiece::Release(const FSize& Size, const FClimbCrack& Crack)
{
	Hand = INDEX_NONE;
	if (Location == ELocation::Placed) return;
	const FVector P = Crack.Frame().InverseTransformPosition(Head.GetLocation());
	const double D = Crack.Inset(P);
	if (D <= 0. || D > Crack.DepthAt(P.Z) || P.Z <= 0. || P.Z >= Crack.Height ||
		!Crack.IsOpen(P.Z) || FMath::Abs(P.Y - Crack.Point(P.Z).Y) > 10.)
	{
		*this = {};
		return;
	}
	Drop = Speed = 0.;
	if (Size.bCam)
	{
		// Dropping the grip while still squeezing the trigger is not a set.
		Location = ELocation::Dropped;
		Fit.bSeated = false;
		FlashTime = FlashSeconds;
	}
	else if (Fit.bSeated) Seat();
	else Location = ELocation::Sliding;
}

void FPiece::Fall(const FSize& Size, const FClimbCrack& Crack, float Dt)
{
	// A released nut runs down the walls continuously until it bears or
	// runs out of slot. Keep misses visible briefly before re-racking.
	const double Travel = (Speed + 490. * Dt) * Dt;
	Speed += 980. * Dt;
	Drop += Travel;
	if (Location == ELocation::Sliding)
	{
		FTransform Goal = Head;
		// In a horizontal seam the hanging draw pulls the wire over the lip.
		Goal.AddToTranslation(Crack.IsCross() ? FVector(-Travel, 0., 0.) : FVector(0., 0., -Travel));
		const bool bMoving = Slide(Crack, Size, Fit, Head, Goal);
		Fit = Evaluate(Crack, Size, Head, 0.);
		if (Fit.bSeated) Seat();
		else if (!bMoving || Drop > 18. || Crack.Inset(Crack.Frame().InverseTransformPosition(Head.GetLocation())) < 0.)
		{
			Location = ELocation::Dropped;
			FlashTime = FlashSeconds;
			Speed = 0.;
		}
	}
	else if (Location == ELocation::Dropped)
	{
		if (FlashTime <= 0.f) *this = {};
		else Head.AddToTranslation(FVector(-36. * Dt, 0., -.35 * Travel));
	}
}

FRack::FRack()
{
	Pieces.SetNum(Rack().Num());
}

void FRack::Initialize(AActor* Owner, UMaterialInterface* Surface, UMaterialInterface* PreviewMaterial)
{
	Models.SetNum(Pieces.Num());
	for (FModel& Model : Models) Model.Initialize(Owner, Surface);
	Belt.Initialize(Owner, Surface);
	Belt.BuildBelt();
	for (auto& Row : Previews)
	for (FModel& Ghost : Row)
	{
		Ghost.Initialize(Owner, PreviewMaterial);
		Ghost.Mesh->SetVisibility(false);
	}
}

void FRack::Reset(bool bKeepPlaced)
{
	Sounds.Reset();
	HideHeld();
	for (FPiece& Piece : Pieces)
	{
		if (bKeepPlaced && Piece.Location == ELocation::Placed) Piece.Hand = INDEX_NONE;
		else Piece = {};
	}
	for (FHand& Hand : Hands) Hand = {};
}

void FRack::HideHeld()
{
	for (const FHand& Hand : Hands)
		if (Models.IsValidIndex(Hand.Held)) Models[Hand.Held].Mesh->SetVisibility(false);
	for (auto& Row : Previews)
	for (FModel& Ghost : Row)
		if (Ghost.Mesh.IsValid()) Ghost.Mesh->SetVisibility(false);
}

FTransform FRack::Slot(int32 Index, const FVector& Eye, const FQuat& Body)
{
	// Two short loops following the hips, with extra spacing towards
	// the large cams at the back. Turning your gaze keeps them in reach.
	const bool bCam = Rack()[Index].bCam;
	const double T = bCam ? double(Index - NutCount) / (Rack().Num() - NutCount - 1)
		: double(Index) / (NutCount - 1);
	const double Curve = 4. * T * (1. - T);
	const double X = 15. - (bCam ? 21. * T + 6. * T * T : 19. * T + 5. * T * T);
	const FVector Local(X, (bCam ? 1. : -1.) * (23. + 4. * Curve), -48. - 2. * Curve);
	return FTransform(Body, Eye + Body.RotateVector(Local));
}

FTransform FRack::Tool(const FTransform& Palm, int32 I)
{
	// Thumb up, fingers toward the wall. Tilt the cable back into the
	// crook of the hand. All further roll and tilt come from the wrist.
	const FQuat Fingers = Palm.GetRotation();
	const FQuat Basis = FRotationMatrix::MakeFromXY(Fingers.GetAxisX(), Fingers.GetAxisZ() * (I ? 1. : -1.)).ToQuat();
	const FQuat Axis = Basis * FRotator(-25., 0., 0.).Quaternion();
	const FVector Grip = Palm.TransformPosition(FVector(2.4, 0., -3.1));
	return FTransform(Axis, Grip + Axis.GetAxisZ() * 10.5);
}

void FRack::Read(const FClimbMotion& Motion, const FVector& Head, FClimbInput (&Input)[2], int32 Shortcut)
{
	for (int32 I = 0; I < 2; ++I)
	{
		FHand& Hand = Hands[I];
		FClimbInput& Sample = Input[I];
		Hand.Pulse = 0.f;
		Hand.bPressed = false;
		if (!Sample.bTracked) continue;
		Hand.bPressed = !Hand.bGripping && Sample.Squeeze >= .56f;
		Hand.bGripping = Hand.bPressed || (Hand.bGripping && Sample.Squeeze >= .26f);
		if (Sample.Trigger < .26f && !Hand.bGripping) Hand.bWaitForRelease = false;
		const FTransform Palm(Sample.Rotation, Motion.Origin + Sample.Palm);
		const FTransform Aim = Tool(Palm, I);
		const FVector Grip = Palm.TransformPosition(FVector(2.4, 0., -3.1));
		int32 Near = INDEX_NONE;
		bool bOccupied = false;
		if (!Motion.bOnTop && !Motion.Hands[I].IsHolding() && !Hand.bWaitForRelease && Hand.Held == INDEX_NONE)
		{
			double Closest = 6.;
			for (int32 J = 0; J < Pieces.Num(); ++J)
			{
				const FPiece& Piece = Pieces[J];
				const bool bRack = Piece.Location == ELocation::Rack;
				if (!bRack && Piece.Location != ELocation::Placed) continue;
				const FTransform Frame = bRack ? Slot(J, Motion.Origin + Head, Motion.BodyRotation) : Piece.Head;
				const FVector Local = Frame.InverseTransformPosition(Grip);
				const double Length = 14. * (bRack ? RackScale(Rack()[J]) : 1.);
				double Distance = FVector::Dist(Local, FVector(0., 0., FMath::Clamp(Local.Z, -Length, 0.)));
				if (!bRack)
				{
					// Open fingers enter a crack ahead of the closed grip centre.
					// Include their reach and the width of the actual head, even
					// while the other hand is still holding the placed piece.
					const FVector P = Palm.GetLocation();
					const double Radius = .5 * Rack()[J].Width;
					const double Gap = FMath::PointDistToSegment(Frame.GetLocation(), P,
						P + 11. * Sample.Rotation.GetAxisX()) - Radius;
					Distance = FMath::Min(Distance, Gap + 2.);
					if (Distance >= 6.) continue;
					if (!bOccupied) { Closest = 6.; Near = INDEX_NONE; }
					bOccupied = true;
					if (Piece.Hand != INDEX_NONE) continue;
				}
				else if (bOccupied) continue;
				if (Distance < Closest)
				{
					Closest = Distance;
					Near = J;
				}
			}
			if (Pieces.IsValidIndex(Shortcut) && Pieces[Shortcut].Location == ELocation::Rack) Near = Shortcut;
			if (Near != INDEX_NONE && Near != Hand.Near) Hand.Pulse = .12f;
			if (Near != INDEX_NONE && Hand.bPressed)
			{
				FPiece& Piece = Pieces[Near];
				Hand.Held = Near;
				Piece.Hand = I;
				Hand.Pulse = .28f;
				if (Piece.Location == ELocation::Rack)
				{
					Piece.Location = ELocation::InHand;
					Piece.Head = Slot(Near, Motion.Origin + Head, Motion.BodyRotation);
					Hand.Offset = FTransform::Identity;
				}
				else Hand.Offset = Piece.Head.GetRelativeTransform(Aim);
			}
		}
		Hand.Near = Near;
		Sample.bUsingGear = Hand.Held != INDEX_NONE || bOccupied;
		// Empty hands retain both ways to climb. A lingering trigger after
		// letting go of a piece must not immediately catch the rock.
		Sample.Squeeze = Sample.bUsingGear || Hand.bWaitForRelease ? 0.f : FMath::Max(Sample.Squeeze, Sample.Trigger);
	}
}

void FRack::Update(FClimbMotion& Motion, const FVector& Head, const FClimbInput (&Input)[2], const AClimbingCrag& Wall, float Dt)
{
	Sounds.Reset();
	if (Belt.Mesh.IsValid()) Belt.Mesh->SetWorldLocationAndRotation(Motion.Origin + Head, Motion.BodyRotation);
	// Complete both exchanges before updating any mesh or contact state.
	for (int32 I = 0; I < 2; ++I) Browse(I, Input[I], Wall, Dt);
	for (int32 J = 0; J < Pieces.Num(); ++J)
	{
		const FSize& Size = Rack()[J];
		FPiece& Piece = Pieces[J];
		const bool bWasPlaced = Piece.Location == ELocation::Placed;
		bool bHitRock = false;
		Piece.ContactCooldown = FMath::Max(0.f, Piece.ContactCooldown - Dt);
		Piece.FlashTime = FMath::Max(0.f, Piece.FlashTime - Dt);
		if (Piece.Location == ELocation::Sliding || Piece.Location == ELocation::Dropped)
		{
			Piece.Fall(Size, Wall.CrackAt(Piece.Head.GetLocation()), Dt);
		}
		const int32 I = Piece.Hand;
		if (I != INDEX_NONE && Input[I].bTracked)
		{
			FHand& Hand = Hands[I];
			FTransform& Palm = Motion.Hands[I].PalmWorld;
			const FTransform Goal = Hand.Offset * Tool(Palm, I);
			const double Trigger = Size.bCam ? FMath::Clamp(double(Input[I].Trigger), 0., 1.) : 0.;
			const FClimbCrack& Start = Wall.CrackAt(Piece.Head.GetLocation());
			// A cross joint can be well proud of the nearest vertical seam.
			// Use its own lip on approach. Stay in the same slot until clear.
			const FClimbCrack* Arrival = !Start.IsCross() && Piece.Location == ELocation::InHand
				? Wall.CrossCrack(Goal.GetLocation()) : nullptr;
			const FClimbCrack& Crack = Arrival ? *Arrival : Start;
			const FTransform Frame = Crack.Frame();
			if (Piece.Location == ELocation::Placed)
			{
				// Re-squeeze past the rock stops to remove a cam. A nut
				// lifts back the way it slid in, without teleporting to the palm.
				double Tightest = 0.;
				for (double Pull : Piece.Fit.Pull) Tightest = FMath::Max(Tightest, Pull);
				const bool bRemove = Size.bCam ? Trigger >= FMath::Min(.99, Tightest + .015)
					: (Crack.IsCross() ? Goal.GetLocation().X > Piece.Head.GetLocation().X + .25
						: Goal.GetLocation().Z > Piece.Head.GetLocation().Z + .25);
				if (Hand.bGripping && bRemove)
				{
					Piece.Location = ELocation::InHand;
					Piece.FlashTime = 0.f;
					Hand.Pulse = .22f;
				}
			}
			if (Piece.Location == ELocation::InHand)
			{
				if (Size.bCam && Trigger > .24 && !Piece.bTriggerDown)
				{
					Piece.bTriggerDown = true;
					Sounds.Add({EGearSound::Retract, Piece.Head.GetLocation()});
				}
				if (Trigger < .08) Piece.bTriggerDown = false;
				Piece.bRetracted |= Trigger > .08;
				// Close first when squeezing. When releasing, move the existing
				// envelope to the tracked pose before letting the springs open.
				FFit Envelope = Piece.Fit;
				for (double& Pull : Envelope.Pull) Pull = FMath::Max(Pull, Trigger);
				const bool bClear = Slide(Crack, Size, Envelope, Piece.Head, Goal);
				bHitRock = !bClear;
				const FVector P = Frame.InverseTransformPosition(Piece.Head.GetLocation());
				if (!bClear && Crack.Inset(P) < 0.)
				{
					// When pressing against the lip the player can still feel
					// along the face for the opening without first backing up.
					FTransform Along = Goal;
					FVector Point = Frame.InverseTransformPosition(Goal.GetLocation());
					Point.X = Crack.MouthX(Point.Z) + Crack.Inset(P);
					Along.SetLocation(Frame.TransformPosition(Point));
					Slide(Crack, Size, Envelope, Piece.Head, Along);
				}
				const bool bTouch = Piece.Fit.bSeated;
				OpenCam(Crack, Size, Piece.Head, Piece.Trigger, Trigger);
				Piece.Fit = Evaluate(Crack, Size, Piece.Head, Trigger);
				if (Piece.Fit.bSeated && !bTouch) Hand.Pulse = .35f;
				if (Size.bCam && Piece.bRetracted && Piece.Fit.bSeated) Piece.Seat();
			}
			if (!Hand.bGripping)
			{
				Piece.Release(Size, Crack);
				Hand.Held = INDEX_NONE;
				Hand.bWaitForRelease = Input[I].Trigger >= .26f;
			}
			else
			{
				// The rendered hand stops with the hardware on contact.
				const FTransform HandToHead = Goal.GetRelativeTransform(Palm);
				Palm = HandToHead.Inverse() * Piece.Head;
			}
		}
		const bool bPlaced = Piece.Location == ELocation::Placed;
		const bool bContact = Piece.Location != ELocation::Rack && (bPlaced || bHitRock || Piece.Fit.bTouching);
		if (bContact && !Piece.bTouching && Piece.ContactCooldown <= 0.f)
		{
			Sounds.Add({Size.bCam ? EGearSound::CamContact : EGearSound::NutContact, Piece.Head.GetLocation()});
			Piece.ContactCooldown = .18f;
		}
		Piece.bTouching = bContact;
		if (bPlaced && !bWasPlaced)
			Sounds.Add({EGearSound::Clip, Piece.Head.TransformPosition(FVector(0., 0., -17.))});
		Piece.Trigger = Piece.Hand != INDEX_NONE ? Input[Piece.Hand].Trigger : 0.f;
		if (Piece.Location == ELocation::Rack) Piece.Head = Slot(J, Motion.Origin + Head, Motion.BodyRotation);
		if (!Models.IsValidIndex(J)) continue;
		const bool bHighlight = Piece.Location == ELocation::Rack && (Hands[0].Near == J || Hands[1].Near == J);
		Models[J].Draw(Size, Piece, bHighlight, Piece.Hand == INDEX_NONE || Input[Piece.Hand].bTracked);
	}
	for (int32 I = 0; I < 2; ++I) DrawPicker(I, Motion.Origin + Head);
}
}
