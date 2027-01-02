#include "ProtectionRack.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"

#include "ProceduralMeshComponent.h"

namespace Protection
{
FVector FaceCorrection(const AClimbingCrag& Wall, const FSize& Size, const FTransform& Head, double Trigger)
{
	// Use the same cached rock surface as the rope and quickdraws. Check
	// the turned head, so a wrist roll or a size change can touch the wall.
	double Push = 0.;
	FVector Into = FVector::ForwardVector;
	FPlane Ceiling;
	const bool bRoof = Wall.CeilingAt(Head.GetLocation(), Into, Ceiling);
	auto Check = [&](const FVector& P)
	{
		Push = FMath::Max(Push, bRoof ? Ceiling.PlaneDot(P) : P.X - Wall.RockFront(P));
	};
	if (Size.bCam)
	{
		const FVector Edge = Head.GetUnitAxis(EAxis::X) * Size.HalfPlate();
		for (int32 I = 0; I < 4; ++I)
		{
			const FLobe Lobe(Size, I, Trigger);
			for (int32 J = 0; J <= FSize::ArcSteps; ++J)
			{
				const FVector P = Head.TransformPosition(Lobe.Point(J));
				Check(P - Edge);
				Check(P + Edge);
			}
		}
	}
	else
	{
		for (const FVector2D& UV : FSize::NutRim())
			for (double H : {0., 1.}) Check(Head.TransformPosition(Size.NutPoint(UV.X, UV.Y, H)));
	}
	return -Push * Into;
}

void FPiece::Seat()
{
	Location = ELocation::Placed;
	Hanging.Reset();
	CamGrab.Reset();
	bTriggerDown = false;
	FlashTime = FlashSeconds;
}

void FPiece::KnockLoose()
{
	const FTransform From = Head;
	*this = {};
	Head = From;
	Location = ELocation::Lost;
}

void FPiece::PullFree(double LeadCm)
{
	const FTransform From = Head;
	const FQuickdraw DrawAtRip = Draw();
	*this = {};
	Head = From;
	Hanging = DrawAtRip;
	Location = ELocation::OnRope;
	bClipped = true;
	FromKnot = LeadCm;
}

void FPiece::FallToGround(const AClimbingCrag& Wall, float Dt)
{
	if (Speed < 0.) return; // settled, unavailable until recovery
	FVector P = Head.GetLocation();
	P += FVector(-48., 0., -Speed - 490. * Dt) * Dt;
	Speed += 980. * Dt;
	const double Ground = Wall.GroundHeight(P) + 2.;
	if (P.Z <= Ground)
	{
		P.Z = Ground;
		Head.SetRotation(FRotator(90., Head.Rotator().Yaw, 0.).Quaternion());
		Speed = -1.;
	}
	else Head.SetRotation(FQuat(FVector::RightVector, Dt * 4.) * Head.GetRotation());
	Head.SetLocation(P);
}

static bool InsideSlot(const FClimbCrack& Crack, const FVector& Head)
{
	const FVector P = Crack.Frame().InverseTransformPosition(Head);
	const double D = Crack.Inset(P);
	return D > 0. && D <= Crack.DepthAt(P.Z) && P.Z > 0. && P.Z < Crack.Height &&
		Crack.IsOpen(P.Z) && FMath::Abs(Crack.OffsetFromSlot(P)) <= 10.;
}

void FPiece::Release(const FSize& Size, const FClimbCrack& Crack, bool bDropOnMiss)
{
	Hand = INDEX_NONE;
	CamGrab.Reset();
	if (Location == ELocation::Placed) return;
	if (!InsideSlot(Crack, Head.GetLocation()))
	{
		if (bDropOnMiss) KnockLoose();
		else *this = {};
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
		const FVector Out = Crack.LoadsOverLip() ? -Crack.Frame().GetUnitAxis(EAxis::X) : -FVector::UpVector;
		Goal.AddToTranslation(Out * Travel);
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

FLoadout FLoadout::Starter()
{
	FLoadout Kit;
	for (int32 Id : {2, 4, 8, 11, 14, 16}) Kit.Add(Id, 0);
	for (int32 Id : {5, 6, 10, 13, 15, 17}) Kit.Add(Id, 1);
	return Kit;
}

int32 FLoadout::Count(int32 Side) const
{
	int32 N = 0;
	for (const FItem& Item : Items) N += Item.Side == Side;
	return N;
}

int32 FLoadout::Add(int32 Size, int32 Side)
{
	if (!Catalogue().IsValidIndex(Size) || (Side != 0 && Side != 1) || Count(Side) >= LoopLimit) return INDEX_NONE;
	for (int32 J = 0; J < Capacity; ++J)
	{
		if (Items[J].Size != INDEX_NONE) continue;
		Items[J] = {Size, Side};
		return J;
	}
	return INDEX_NONE;
}

bool FLoadout::Move(int32 J, int32 Side)
{
	if (J < 0 || J >= Capacity || Items[J].Size == INDEX_NONE || (Side != 0 && Side != 1)) return false;
	if (Items[J].Side != Side && Count(Side) >= LoopLimit) return false;
	Items[J].Side = Side;
	return true;
}

FRack::FRack(const FLoadout& Kit) : Loadout(Kit)
{
	Pieces.SetNum(FLoadout::Capacity);
}

void FRack::Initialize(AActor* Owner, UMaterialInterface* Surface, UMaterialInterface* PreviewMaterial,
	UMaterialInterface* Camper)
{
	Mat.Initialize(Owner, Surface, Camper);
	Models.SetNum(Pieces.Num());
	for (FModel& Model : Models) Model.Initialize(Owner, Surface);
	Belt.Initialize(Owner, Surface);
	for (auto& Row : Previews)
	for (FModel& Ghost : Row)
	{
		Ghost.Initialize(Owner, PreviewMaterial);
		Ghost.Mesh->SetVisibility(false);
	}
}

void FRack::Reset(bool bKeepPlaced, bool bKeepDropped)
{
	Sounds.Reset();
	HideHeld();
	for (FPiece& Piece : Pieces)
	{
		// A catch or the start of the next pitch cannot restore a lost copy.
		if (bKeepDropped && Piece.Location == ELocation::Lost) continue;
		if (bKeepDropped && Rules.bDrop && (Piece.Location == ELocation::InHand ||
			Piece.Location == ELocation::Sliding || Piece.Location == ELocation::Dropped))
		{
			Piece.KnockLoose();
			continue;
		}
		if (bKeepPlaced && (Piece.Location == ELocation::Placed || Piece.Location == ELocation::OnRope))
		{
			Piece.Hand = INDEX_NONE;
			Piece.CamGrab.Reset();
		}
		else Piece = {};
	}
	for (FHand& Hand : Hands)
	{
		if (Mat.bVisible && Hand.Supply != INDEX_NONE) Mat.Drop(Hand.Supply);
		Hand = {};
	}
}

void FRack::HideHeld()
{
	for (const FHand& Hand : Hands)
		if (Models.IsValidIndex(Hand.Held)) Models[Hand.Held].Mesh->SetVisibility(false);
	for (FModel& Copy : Mat.Lifted)
		if (Copy.Mesh.IsValid()) Copy.Mesh->SetVisibility(false);
	Mat.Label.Hide();
	for (auto& Row : Previews)
	for (FModel& Ghost : Row)
		if (Ghost.Mesh.IsValid()) Ghost.Mesh->SetVisibility(false);
}

int32 FRack::OnLoop(int32 Side) const
{
	int32 N = 0;
	for (int32 J = 0; J < Pieces.Num(); ++J)
		if (Loadout[J].Side == Side && Pieces[J].Location == ELocation::Rack) ++N;
	return N;
}

FVector FRack::LoopPoint(int32 Side, int32 Count, double T)
{
	const double Length = 3.45 * (FMath::Max(4, Count) - 1);
	const double Curve = 4. * T * (1. - T);
	return {14. - Length * T, (Side ? 1. : -1.) * (23. + 4. * Curve), -55.5 - 2. * Curve};
}

int32 FRack::LoopAt(const FVector& LocalGrip) const
{
	// Follow the belt as it turns and the loop shortens. Measure the fingers,
	// since the head of a long cam can still be pointing away from the hip.
	const int32 Side = LocalGrip.Y > 0. ? 1 : 0;
	const int32 Count = OnLoop(Side);
	const double Front = LoopPoint(Side, Count, 0.).X;
	const double Back = LoopPoint(Side, Count, 1.).X;
	const double T = FMath::Clamp((Front - LocalGrip.X) / (Front - Back), 0., 1.);
	const FVector Delta = LocalGrip - LoopPoint(Side, Count, T);
	return Delta.SizeSquared2D() <= 13. * 13. && FMath::Abs(Delta.Z) <= 17. ? Side : INDEX_NONE;
}

FTransform FRack::Slot(int32 Index, const FVector& Eye, const FQuat& Body) const
{
	const int32 Side = Loadout[Index].Side;
	int32 Rank = 0, Count = 0;
	const FSize& Here = Size(Index);
	for (int32 J = 0; J < Pieces.Num(); ++J)
	{
		if (Loadout[J].Side != Side || Pieces[J].Location != ELocation::Rack) continue;
		const double Width = Size(J).Width;
		if (Width < Here.Width || (Width == Here.Width && J < Index)) ++Rank;
		++Count;
	}
	const double T = Count > 1 ? double(Rank) / (Count - 1) : .5;
	const FVector Local = LoopPoint(Side, Count, T) + FVector::UpVector * (12.6 * RackScale(Here));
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
		const int32 LastSupply = Hand.NearSupply;
		Hand.NearSupply = INDEX_NONE;
		if (!Sample.bTracked) continue;
		// Motion.Step consumes these flags before the final world pose is known.
		Hand.bRebasePickup = Motion.bRebaseGrips || Motion.Hands[I].MissingTime > 0.f;
		Hand.bPressed = !Hand.bGripping && Sample.Squeeze >= .56f;
		Hand.bGripping = Hand.bPressed || (Hand.bGripping && Sample.Squeeze >= .26f);
		if (Sample.Trigger < .26f && !Hand.bGripping) Hand.bWaitForRelease = false;
		const FTransform Palm(Sample.Rotation, Motion.Origin + Sample.Palm);
		const FVector Grip = Palm.TransformPosition(FVector(2.4, 0., -3.1));
		int32 Near = INDEX_NONE;
		bool bOccupied = false;
		if (!Motion.bOnTop && !Motion.Hands[I].IsHolding() && !Hand.bWaitForRelease && !Hand.IsCarrying())
		{
			if (Motion.CanWalk() && Mat.bVisible) Hand.NearSupply = Mat.Nearest(Grip);
			if (Hand.NearSupply != INDEX_NONE)
			{
				if (LastSupply != Hand.NearSupply) Hand.Pulse = .12f;
				if (Hand.bPressed)
				{
					// Reserve owned copies immediately. Both hands may take
					// the same sandbox size on this frame.
					Hand.Supply = Mat.Owned.IsEmpty() ? Hand.NearSupply : Mat.Take(Hand.NearSupply);
					Hand.Pulse = .28f;
				}
			}
			double Closest = 6.;
			for (int32 J = 0; Hand.NearSupply == INDEX_NONE && J < Pieces.Num(); ++J)
			{
				const FPiece& Piece = Pieces[J];
				if (Loadout[J].Size == INDEX_NONE) continue;
				const bool bRack = Piece.Location == ELocation::Rack;
				if (Piece.Location == ELocation::OnRope)
				{
					// Leave the knot and the rope-side carabiner free for taking
					// a bight. The stem, wire and hanging draw are grab targets.
					const FQuickdraw Draw = Piece.Draw();
					if (FVector::DistSquared(Grip, Draw.Basket()) < FMath::Square(9.)) continue;
					const double Gap = FMath::Min(FMath::PointDistToSegment(Grip, Piece.Head.GetLocation(), Draw.Top),
						FMath::PointDistToSegment(Grip, Draw.Top, (Draw.UpperEye() + Draw.LowerEye()) * .5));
					if (!bOccupied && Gap < Closest) { Closest = Gap; Near = J; }
					continue;
				}
				if (!bRack && Piece.Location != ELocation::Placed) continue;
				const FTransform Frame = bRack ? Slot(J, Motion.Origin + Head, Motion.BodyRotation) : Piece.Head;
				const FVector End = bRack ? Frame.TransformPosition(FQuickdraw::Eye * RackScale(Size(J))) : Piece.Draw().Top;
				double Distance = FMath::PointDistToSegment(Grip, Frame.GetLocation(), End);
				if (!bRack)
				{
					// Open fingers enter a crack ahead of the closed grip centre.
					// Include their reach and the width of the actual head, even
					// while the other hand is still holding the placed piece.
					const FVector P = Palm.GetLocation();
					const double Radius = .5 * Size(J).Width;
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
			if (Shortcut != INDEX_NONE && Hand.NearSupply == INDEX_NONE)
				for (int32 J = 0; J < Pieces.Num(); ++J)
					if (Loadout[J].Size == Shortcut && Pieces[J].Location == ELocation::Rack) { Near = J; break; }
			if (Near != INDEX_NONE && Near != Hand.Near) Hand.Pulse = .12f;
			if (Near != INDEX_NONE && Hand.bPressed)
			{
				FPiece& Piece = Pieces[Near];
				const FTransform Aim = Tool(Palm, I);
				Hand.Held = Near;
				Hand.Pulse = .28f;
				if (Piece.Location == ELocation::Rack || Piece.Location == ELocation::OnRope)
				{
					// Take the actual copy off its loop or strand. Use the same
					// full-size tool pose in either case, clear of the old draw.
					Piece = {};
					Piece.Head = Aim;
					Piece.Location = ELocation::InHand;
					Hand.Offset = FTransform::Identity;
				}
				else
				{
					Hand.Offset = Piece.Head.GetRelativeTransform(Aim);
					if (Size(Near).bCam) Piece.CamGrab = Motion.Origin + Sample.Palm + Sample.GripOffset;
				}
				Piece.Hand = I;
				Hand.PalmOnPiece = Palm.GetRelativeTransform(Piece.Head);
			}
		}
		Hand.Near = Near;
		Sample.bUsingGear = Hand.IsCarrying() || bOccupied;
		// The grip alone takes and releases rock. Leave the index trigger
		// independent for the technique or tool already in this hand.
		if (Sample.bUsingGear || Hand.bWaitForRelease) Sample.Squeeze = 0.f;
	}

	if (Mat.bVisible && Mat.Owned.IsEmpty())
		for (const auto& Hand : Hands)
			if (Hand.bPressed && Hand.Supply != INDEX_NONE && Hand.NearSupply != INDEX_NONE)
				Mat.Take(Hand.NearSupply);
}

void FRack::Update(FClimbMotion& Motion, const FVector& Head, const FClimbInput (&Input)[2], const AClimbingCrag& Wall, float Dt)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(Climb_Gear);
	Sounds.Reset();
	if (Belt.Mesh.IsValid()) Belt.Mesh->SetWorldLocationAndRotation(Motion.Origin + Head, Motion.BodyRotation);
	if (Mat.bVisible)
	{
		const FVector Eye = Motion.Origin + Head;
		RackAtMat(Motion, Eye, Input, Dt);
		// Climbing 101 includes this line in its instruction card.
		if (Mat.Status.IsEmpty() || (!Mat.bOnTable && Wall.GetClimbLevel() == EClimbLevel::BirchTutorial))
			Mat.Label.Hide();
		else Mat.Label.Show(Mat.Status, Mat.Frame.TransformPosition(FVector(28., 0., 10.)), Eye, 5.);
	}
	const bool bDropOnMiss = Rules.bDrop && Motion.Origin.Z > Motion.GroundZ + .01;
	FLinearColor LoopGlow[2] = {FLinearColor::Transparent, FLinearColor::Transparent};
	// Complete both exchanges before updating any mesh or contact state.
	for (int32 I = 0; I < 2; ++I) Browse(I, Input[I], Wall, Dt);
	for (int32 J = 0; J < Pieces.Num(); ++J)
	{
		if (Loadout[J].Size == INDEX_NONE) continue;
		const FSize& Size = this->Size(J);
		FPiece& Piece = Pieces[J];
		const bool bWasPlaced = Piece.Location == ELocation::Placed;
		bool bHitRock = false;
		Piece.ContactCooldown = FMath::Max(0.f, Piece.ContactCooldown - Dt);
		Piece.FlashTime = FMath::Max(0.f, Piece.FlashTime - Dt);
		if (Piece.Location == ELocation::Lost) Piece.FallToGround(Wall, Dt);
		else if (Piece.Location == ELocation::Sliding || Piece.Location == ELocation::Dropped)
		{
			Piece.Fall(Size, Wall.CrackAt(Piece.Head.GetLocation()), Dt);
		}
		const int32 I = Piece.Hand;
		if (I != INDEX_NONE && Input[I].bTracked)
		{
			FHand& Hand = Hands[I];
			FTransform& Palm = Motion.Hands[I].PalmWorld;
			const FTransform Aim = Tool(Palm, I);
			const FVector Controller = Motion.Origin + Input[I].Palm + Input[I].GripOffset;
			if (Hand.bRebasePickup && Piece.Location == ELocation::Placed)
			{
				// A restored pose starts a new stroke. A cam still held from
				// placement must not gain the grip-only pull of a fresh grab.
				Hand.Offset = Piece.Head.GetRelativeTransform(Aim);
				if (Piece.CamGrab.IsSet()) Piece.CamGrab = Controller;
			}
			const FTransform Goal = Hand.Offset * Aim;
			const double Trigger = Size.bCam ? FMath::Clamp(double(Input[I].Trigger), 0., 1.) : 0.;
			const FClimbCrack& Start = Wall.CrackAt(Piece.Head.GetLocation());
			const bool bFromRack = Hand.bPressed && Piece.Location == ELocation::InHand;
			// An inserted head must sweep out of its own slot. A loose one
			// approaches the opening at the controller, even after a pose gap.
			const FVector Previous = Start.Frame().InverseTransformPosition(Piece.Head.GetLocation());
			const bool bEngaged = bWasPlaced || (!bFromRack && NearOpening(Start, Previous) &&
				(Start.Inset(Previous) >= 0. || Piece.Fit.bTouching));
			const FClimbCrack& Crack = bEngaged ? Start : Wall.CrackAt(Goal.GetLocation());
			const bool bWasAssisted = Piece.CamGrab.IsSet() && Piece.Location == ELocation::InHand;
			if (Piece.Location == ELocation::Placed)
			{
				// Measure the controller, not the end of the stem. A wrist roll
				// or grip jitter alone shouldn't unseat a clipped cam.
				const bool bDrag = Piece.CamGrab.IsSet() &&
					FVector::DistSquared(Controller, *Piece.CamGrab) >= FMath::Square(1.5);
				double Tightest = 0.;
				for (double Pull : Piece.Fit.Pull) Tightest = FMath::Max(Tightest, Pull);
				const bool bRemove = Size.bCam ? Trigger >= FMath::Min(.99, Tightest + .015)
					: (Crack.LoadsOverLip() ? ((Goal.GetLocation() - Piece.Head.GetLocation()) | Crack.Frame().GetUnitAxis(EAxis::X)) > .25
						: Goal.GetLocation().Z > Piece.Head.GetLocation().Z + .25);
				if (Hand.bGripping && (bRemove || bDrag))
				{
					if (bRemove) Piece.CamGrab.Reset();
					Piece.Location = ELocation::InHand;
					Piece.FlashTime = 0.f;
					Hand.Pulse = .22f;
				}
			}
			if (Piece.Location == ELocation::InHand)
			{
				// A pull on a re-grabbed stem also pulls its wire bar. A fresh
				// squeeze or easing off the trigger restores analogue control.
				if (!Hand.bGripping || Trigger >= .9 || (bWasAssisted && Piece.Trigger >= .18f && Trigger < .18))
					Piece.CamGrab.Reset();
				const double WirePull = Piece.CamGrab.IsSet() ? 1. : Trigger;
				if (Size.bCam && WirePull > .24 && !Piece.bTriggerDown)
				{
					Piece.bTriggerDown = true;
					Sounds.Add({EGearSound::Retract, Piece.Head.GetLocation()});
				}
				if (WirePull < .08) Piece.bTriggerDown = false;
				Piece.bRetracted |= WirePull > .08;
				const bool bTouch = Piece.Fit.bSeated;
				if (!bEngaged && !NearOpening(Crack, Crack.Frame().InverseTransformPosition(Goal.GetLocation())))
				{
					// The nearest open seam may be metres away on another buttress.
					// Never push a free hand back to that seam's depth.
					Piece.CamGrab.Reset();
					const FVector Correction = FaceCorrection(Wall, Size, Goal, Trigger);
					Piece.Head = Goal;
					Piece.Head.AddToTranslation(Correction);
					bHitRock = !Correction.IsNearlyZero();
				}
				else
				{
					// Close first when squeezing. When releasing, move the existing
					// envelope to the tracked pose before letting the springs open.
					FFit Envelope = Piece.Fit;
					for (double& Pull : Envelope.Pull) Pull = FMath::Max(Pull, WirePull);
					bHitRock = !MoveHeld(Crack, Size, Envelope, Piece.Head, Goal, bFromRack);
					if (Piece.CamGrab.IsSet() &&
						Crack.Inset(Crack.Frame().InverseTransformPosition(Piece.Head.GetLocation())) < -Size.Width - 2.)
						Piece.CamGrab.Reset();
					OpenCam(Crack, Size, Piece.Head, bWasAssisted ? 1. : Piece.Trigger, Piece.CamGrab.IsSet() ? 1. : Trigger);
				}
				Piece.Fit = Evaluate(Crack, Size, Piece.Head, Piece.CamGrab.IsSet() ? 1. : Trigger);
				if (Piece.Fit.bSeated && !bTouch) Hand.Pulse = .35f;
				if (Size.bCam && Piece.bRetracted && Piece.Fit.bSeated) Piece.Seat();
			}
			// A crack at waist height still takes the placement. Once the head
			// is clear, the same loop gesture works anywhere on the climb.
			const FVector Grip = Palm.TransformPosition(FVector(2.4, 0., -3.1));
			int32 Side = Piece.Location == ELocation::InHand ?
				LoopAt(Motion.BodyRotation.UnrotateVector(Grip - (Motion.Origin + Head))) : INDEX_NONE;
			if (Side != INDEX_NONE && InsideSlot(Crack, Piece.Head.GetLocation())) Side = INDEX_NONE;
			if (!Hand.bGripping)
			{
				if (Side == INDEX_NONE) Piece.Release(Size, Crack, bDropOnMiss);
				else
				{
					// The original slot stays reserved even if the other loop is full.
					const bool bMoved = Loadout.Move(J, Side);
					Piece = {};
					Hand.Near = INDEX_NONE;
					Hand.Pulse = bMoved ? .45f : .14f;
					if (bMoved) Sounds.Add({EGearSound::RackClip, Grip});
				}
				Hand.Held = INDEX_NONE;
				Hand.bWaitForRelease = Input[I].Trigger >= .26f;
			}
			else
			{
				// The rendered hand stops with the hardware on contact.
				if (Side != INDEX_NONE)
					LoopGlow[I] = FModel::LoopColor(Loadout[J].Side != Side && Loadout.Count(Side) >= Loadout.LoopLimit);
				Palm = Hand.PalmOnPiece * Piece.Head;
			}
		}
		if (Piece.Location == ELocation::Dropped)
		{
			Piece.bClipped = false;
			if (bDropOnMiss) Piece.KnockLoose();
		}
		const bool bPlaced = Piece.Location == ELocation::Placed;
		if (bPlaced && !Piece.Hanging.IsSet()) Piece.ResolveDraw(Wall);
		const bool bContact = Piece.Location != ELocation::Rack && (bPlaced || bHitRock || Piece.Fit.bTouching);
		if (bContact && !Piece.bTouching && Piece.ContactCooldown <= 0.f)
		{
			Sounds.Add({Size.bCam ? EGearSound::CamContact : EGearSound::NutContact, Piece.Head.GetLocation()});
			Piece.ContactCooldown = .18f;
		}
		Piece.bTouching = bContact;
		if (bPlaced && !bWasPlaced)
			Sounds.Add({EGearSound::Clip, Piece.Draw().Top});
		Piece.Trigger = Piece.Hand != INDEX_NONE ? Input[Piece.Hand].Trigger : 0.f;
	}
	// Resolve both releases before sizing the loops or drawing any slots.
	const int32 Left = FMath::Max(4, OnLoop(0)), Right = FMath::Max(4, OnLoop(1));
	if (Belt.Mesh.IsValid() && (LoopSizes[0] != Left || LoopSizes[1] != Right))
	{
		Belt.BuildBelt(Left, Right);
		LoopSizes[0] = Left;
		LoopSizes[1] = Right;
	}
	for (int32 J = 0; J < Pieces.Num(); ++J)
	{
		if (Loadout[J].Size == INDEX_NONE)
		{
			if (Models.IsValidIndex(J)) Models[J].Mesh->SetVisibility(false);
			continue;
		}
		FPiece& Piece = Pieces[J];
		if (Piece.Location == ELocation::Rack) Piece.Head = Slot(J, Motion.Origin + Head, Motion.BodyRotation);
		// The updated lead determines this pose later in the same frame.
		if (Piece.Location == ELocation::OnRope) continue;
		if (!Models.IsValidIndex(J)) continue;
		const bool bHighlight = Piece.Location == ELocation::Rack && (Hands[0].Near == J || Hands[1].Near == J);
		Models[J].Draw(Size(J), Piece, bHighlight, Piece.Hand == INDEX_NONE || Input[Piece.Hand].bTracked,
			Piece.Hand == INDEX_NONE ? FLinearColor::Transparent : LoopGlow[Piece.Hand]);
	}
	for (int32 I = 0; I < 2; ++I) DrawPicker(I, Motion.Origin + Head);
}
}
