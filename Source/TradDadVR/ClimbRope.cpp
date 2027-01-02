#include "ClimbRope.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"

#include "ClimbCrack.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"

namespace
{
FVector RopeGrip(const FClimbInput& Sample)
{
	return Sample.Palm + Sample.Rotation.RotateVector(FClimbingHand::RopeCentre);
}

using FGuides = TArray<FVector, TInlineAllocator<14>>;

void GuideThroughPalm(FGuides& Path, TArray<int32, TInlineAllocator<2>>& Palms, const FVector& Grip,
	const FQuat& Wrist, bool bReverse, const FVector& Next)
{
	const FVector Across = Wrist.GetAxisY() * (bReverse ? -1. : 1.);
	const FVector Previous = Path.Last();
	for (double Side : {-1., 1.})
	{
		const FVector Out = Side * Across;
		const FVector Exit = Grip + FClimbingHand::RopeHalfGrip * Out;
		const FVector Outside = (Side < 0. ? Previous : Next) - Exit;
		const FVector Direction = Outside.GetSafeNormal();
		// When lifting a bight the strand on the thumb side can double
		// back down. Lead it around the closed fist before it hangs free.
		const double Turn = FMath::SmoothStep(.0, .68, -(Direction | Out));
		const FVector Round = (-Wrist.GetAxisZ() + Wrist.GetAxisX() *
			FMath::Clamp(Direction | Wrist.GetAxisX(), -.45, 1.)).GetSafeNormal();
		const FVector Shoulder = Exit + Out * 1.62 + Round * 2.45 * Turn;
		const FVector Clear = Exit + Round * 5.2 * Turn;
		if (Side < 0.)
		{
			if (Turn > .02) Path.Add(Clear);
			Path.Add(Shoulder);
			Palms.Add(Path.Num());
			Path.Add(Exit);
		}
		else
		{
			Path.Add(Exit);
			Path.Add(Shoulder);
			if (Turn > .02) Path.Add(Clear);
		}
	}
}

double PathLength(TConstArrayView<FVector> Path)
{
	double Length = 0.;
	for (int32 J = 1; J < Path.Num(); ++J) Length += FVector::Distance(Path[J - 1], Path[J]);
	return Length;
}
}

void FClimbRope::Reset(bool bKeepPlaced)
{
	Unload();
	bRappelLanded = false;
	LoadChain.Reset();
	Ripped.Reset();
	Device = {};
	FinishIndex = INDEX_NONE;
	if (!bKeepPlaced)
	{
		Mode = EMode::Lead;
		RequiredFinish = INDEX_NONE;
		bReachedSummit = false;
		GroundFeed = BaseFeed;
		Clips.Reset();
		Belay = INDEX_NONE;
		FixedGear.Hide();
	}
	if (!IsTopRope()) Anchor = FVector::ZeroVector;
	AnchorClip = INDEX_NONE;
	Confidence = IsTopRope() ? 1.f : 0.f;
	for (FHand& Hand : Hands) Hand = {};
	Spans.Reset();
	LeadLength = 0.;
	if (Line.Mesh.IsValid()) Line.Mesh->SetVisibility(false);
	Mat.Hide();
}

void FClimbRope::Untie()
{
	Reset(false);
	Mode = EMode::Untied;
	if (Knot.Mesh.IsValid()) Knot.Mesh->SetVisibility(false);
}

bool FClimbRope::StartTopRope(const AClimbingCrag& Wall, int32 Finish)
{
	const auto Gates = Wall.FinishClips();
	const auto Starts = Wall.RouteStarts();
	if (!Gates.IsValidIndex(Finish) || !Starts.IsValidIndex(Finish)) return false;
	UseStations(Wall.GetClimbLevel());
	Reset(false);
	Mode = EMode::TopRope;
	// This is a pre-threaded master, never a summit clip or a saved station.
	Anchor = Gates[Finish];
	Confidence = 1.f;
	GroundFeed = Starts[Finish].Feed;
	return true;
}

void FClimbRope::UseStations(EClimbLevel Level)
{
	if (StationLevel.IsSet())
	{
		if (*StationLevel == Level) return;
		// Fixed draw numbers are local to one crag. Also invalidate the
		// cached mesh or the old bolts will appear on the next wall.
		Reset(false);
		for (auto& Station : Stations)
		{
			Station.Bolts[0] = Station.Bolts[1] = FVector::ZeroVector;
			if (Station.Model.Mesh.IsValid()) Station.Model.Mesh->ClearAllMeshSections();
		}
	}
	StationLevel = Level;
	FixedGear.Use(Level);
}

bool FClimbRope::StartPitch(const AClimbingCrag& Wall, int32 Ledge)
{
	const EClimbLevel Level = Wall.GetClimbLevel();
	if (!ClimbLedges::For(Level).IsValidIndex(Ledge)) return false;
	UseStations(Level);
	auto& Station = Stations[Ledge];
	if (!Station.Place(Wall, Ledge)) return false;
	// Start at the outgoing draw, even before the next simulation tick.
	Reset(false);
	Belay = Ledge;
	AnchorClip = FixedDraw(Belay, 0);
	Clips.Add(AnchorClip);
	Anchor = Station.Draw(0).Basket() + Protection::FQuickdraw::Front * .85;
	Confidence = 1.f;
	return true;
}

bool FClimbRope::Accessible(const Protection::FQuickdraw& Draw, const AClimbingCrag& Wall)
{
	// A bight only needs a rope-width path through the lower carabiner.
	// Try the gate, its inside edge and the basket. A draw can sit against
	// one wall while leaving room to feed rope through the other side.
	for (const FVector& Point : {Draw.Gate(), (Draw.Gate() + Draw.Basket()) * .5, Draw.Basket()})
	{
		// The hanging carabiner can land in a different joint from the head.
		const FClimbCrack& Crack = Wall.CrackAt(Point);
		const FVector P = Crack.Frame().InverseTransformPosition(Point);
		if (!Crack.IsCross() && FMath::Abs(Crack.OffsetFromSlot(P)) > 10.)
		{
			if (P.X <= Wall.FaceDepth(Point) + .75) return true;
			continue;
		}
		const double Inset = Crack.Inset(P);
		if (Inset <= .75) return true;
		const FVector Into = Crack.InsertionAxis(P.Z);
		if (Inset > Crack.DepthAt(P.Z) || Inset > 14. * Into.X) continue;
		// Fingers can reach behind the lip. Require a clear channel to the
		// opening, with more reach when the hand itself can enter.
		double Left = -UE_DOUBLE_BIG_NUMBER, Right = UE_DOUBLE_BIG_NUMBER;
		for (double D = Inset; ; D = FMath::Max(0., D - .75))
		{
			const FVector2D Gap = Crack.Section(Crack.MouthX(P.Z) + D, P.Z);
			// Compare every section on the same axis through the biner.
			const double Shift = (Inset - D) * Into.Y / Into.X;
			Left = FMath::Max(Left, Gap.X + Shift);
			Right = FMath::Min(Right, Gap.Y + Shift);
			if (D == 0.) break;
		}
		const double Reach = 9. + 5. * FMath::SmoothStep(3., 6., (Right - Left) * Into.X);
		if (Inset <= Reach * Into.X && P.Y >= Left + .52 / Into.X && P.Y <= Right - .52 / Into.X) return true;
	}
	return false;
}

int32 FClimbRope::Find(const FVector& Grip, double& Along) const
{
	int32 Found = INDEX_NONE;
	double Best = 6.5;
	// Most clip IDs are empty. Only search the threaded strands.
	if (Spans.IsEmpty()) return INDEX_NONE;
	for (int32 K = 0; K <= Clips.Num(); ++K)
	{
		const int32 J = K ? Clips[K - 1] + 1 : 0;
		const double Last = Best;
		const double U = Spans[J].Nearest(Grip, Best);
		if (Best < Last)
		{
			Found = J;
			Along = U;
		}
	}
	return Found;
}

void FClimbRope::Read(const FClimbMotion& Motion, Protection::FRack& Rack, const FVector& Head,
	FClimbInput (&Input)[2], float RightStickY)
{
	if (IsUntied()) return;
	// Keep the device available after a step over the rim, even before mounting.
	if (IsTopRope() && Motion.bOnTop) bReachedSummit = true;
	double TakeIn = 0.;
	const FTransform Belt(Motion.BodyRotation, Motion.Origin + Head);
	const bool bWasMounted = Device.bMounted;
	const FVector Start = LeadStart(Belt.GetLocation(), Motion.BodyRotation);
	for (int32 I = 0; I < 2; ++I)
	{
		FHand& Hand = Hands[I];
		FClimbInput& Sample = Input[I];
		Protection::FHand& Control = Rack.Hands[I];
		if (!Sample.bTracked || Motion.IsMantling() || Motion.Hands[I].IsHolding() ||
			Control.IsCarrying() || Control.bWaitForRelease)
		{
			// A lost rope or brake grip must not catch rock when tracking resumes.
			if (!Sample.bTracked && (Hand.IsHolding() || Device.Hand == I)) Control.bWaitForRelease = true;
			Hand = {};
			if (Device.Hand == I)
			{
				Device.Hand = INDEX_NONE;
				Device.bReady = false;
			}
			Device.bNear[I] = false;
			continue;
		}
		Hand.Grip = RopeGrip(Sample);
		const FVector Grip = Motion.Origin + Hand.Grip;
		if (IsTopRope())
		{
			// The belayer takes every bight. A hand reaching through the
			// taut strand to a hold must never catch the rope instead.
			if (bReachedSummit) Device.Read(I, Grip, Belt, Sample, Control, FRappelDevice::Hip);
			continue;
		}
		if (!Hand.IsHolding())
		{
			if (!Motion.bOnTop && Device.Read(I, Grip, Belt, Sample, Control)) continue;
			double U = 0.;
			const int32 Near = FVector::Dist(Grip, Start) < 7. ? 0 : Find(Grip, U);
			if (Near != INDEX_NONE && !Hand.bNear) Control.Pulse = .11f;
			Hand.bNear = Near != INDEX_NONE;
			if (!Hand.bNear || !Control.bPressed) continue;
			Hand.Span = Near;
			Hand.Along = U;
			// A fresh grip above the tie-in can lift off again after a
			// rappel. A bight taken at the knot stays free for clipping.
			Hand.bLiftFromGround = Near == 0 && !bLoaded && Motion.CanWalk() &&
				!Motion.bOnTop && !Motion.bOnLedge && AnchorClip != INDEX_NONE &&
				Grip.Z > Start.Z + 12. && Anchor.Z > Grip.Z;
			// Select entry and exit once. A wrist roll must turn the
			// strand with the hand instead of swapping the two ends.
			FVector Direction = FVector::DownVector;
			if (Spans.IsValidIndex(Near) && Spans[Near].Nodes.Num() > 1)
			{
				const auto& Nodes = Spans[Near].Nodes;
				const int32 J = FMath::Min(FMath::FloorToInt(U * (Nodes.Num() - 1)), Nodes.Num() - 2);
				Direction = Nodes[J + 1].P - Nodes[J].P;
			}
			Hand.bReverse = (Direction | Sample.Rotation.GetAxisY()) < 0.;
			Hand.PullFrom = Hand.Grip.Z;
			Control.Pulse = .26f;
		}
		if (!Motion.CanWalk() || AnchorClip == INDEX_NONE) Hand.bLiftFromGround = false;
		if ((bHanging || Hand.bLiftFromGround) && Control.bGripping && !Motion.bRebaseGrips)
		{
			// A downward stroke takes rope in. Sliding a hand back up
			// resets its stroke. Ignore grip jitter and tracking jumps.
			const double Travel = Hand.PullFrom - Hand.Grip.Z;
			const double Threshold = bHanging ? .4 : 3.;
			if (Travel > Threshold && Travel < 30.)
				TakeIn = FMath::Max(TakeIn, Travel);
			if (Travel > Threshold || Travel < -2.) Hand.PullFrom = Hand.Grip.Z;
		}
		else Hand.PullFrom = Hand.Grip.Z;
		Sample.bUsingGear = true;
		Sample.Squeeze = 0.f;
	}
	if (!IsTopRope() && bWasMounted != Device.bMounted && bLoaded)
	{
		// Moving the load point from knot to tube must not drop the player.
		const FVector Exit = LeadStart(Belt.GetLocation(), Motion.BodyRotation);
		LeadLength = FMath::Max(12., LeadLength + FVector::Dist(Exit, Anchor) - FVector::Dist(Start, Anchor));
	}
	Device.Drive(RightStickY, Input[1].bTracked && !Motion.bRebaseGrips && !Motion.IsFalling() &&
		Device.Hand == INDEX_NONE && !Hands[0].IsHolding() && !Hands[1].IsHolding() && bWasMounted);
	if (TakeIn > 0. && AnchorClip != INDEX_NONE)
	{
		if (!bHanging)
		{
			bLoaded = bHanging = true;
			LeadLength = FVector::Dist(LeadStart(Belt.GetLocation(), Motion.BodyRotation), Anchor);
		}
		LeadLength = FMath::Max(12., LeadLength - TakeIn);
	}
}

void FClimbRope::Update(FClimbMotion& Motion, Protection::FRack& Rack, const AClimbingCrag& Wall,
	const FVector& Head, const FClimbInput (&Input)[2], float Dt)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(Climb_Rope);
	for (int32 J : Ripped)
	{
		auto& Piece = Rack.Pieces[J];
		Rack.Sounds.Add({Protection::EGearSound::Rip, Piece.Head.GetLocation()});
		// Release the pinned basket, preserving the loop of slack between
		// it and the backup. TakeLoad already paid that length out once.
		auto& LeadNodes = Spans[0].Nodes;
		double Along = 0.;
		for (int32 K = 1; K < LeadNodes.Num(); ++K)
			Along += FVector::Distance(LeadNodes[K - 1].P, LeadNodes[K].P);
		Piece.PullFree(Along);
		LeadNodes.Append(Spans[J + 1].Nodes);
		for (auto& Hand : Rack.Hands)
		{
			if (Hand.Near == J) Hand.Near = INDEX_NONE;
			if (Hand.Held != J) continue;
			Hand.Held = INDEX_NONE;
			Hand.bWaitForRelease = true;
		}
	}
	Ripped.Reset();
	if (bRappelLanded)
	{
		// Recover the entire pitch at the actual touchdown position. Keep
		// the feed at this route's base and do not trigger a fall or teleport.
		if (IsTopRope()) Untie();
		else
		{
			const FVector Feed = GroundFeed;
			const int32 Finish = RequiredFinish;
			Reset(false);
			GroundFeed = Feed;
			RequiredFinish = Finish;
		}
		Rack.Reset(false);
		for (auto& GripHand : Rack.Hands) GripHand.bWaitForRelease = true;
		Rack.Update(Motion, Head, Input, Wall, 0.f);
	}
	const FVector Eye = Motion.Origin + Head;
	const FTransform Belt(Motion.BodyRotation, Eye);
	if (IsUntied())
	{
		Device.Render(Belt, Tube, FRappelDevice::Hip);
		return;
	}
	int32 Ledge = INDEX_NONE;
	const EClimbLevel Level = Wall.GetClimbLevel();
	UseStations(Level);
	FixedGear.Update(Wall, Eye.Z, Dt);
	const auto Ledges = ClimbLedges::For(Level);
	constexpr double SurveyRange = 475.;
	for (int32 J = 0; J < Ledges.Num(); ++J)
	{
		// Survey only in the detailed part of the wall. Keep the exact
		// position when the climber leaves and the rock is simplified.
		if (IsElCap(Level) && FMath::Abs(Eye.Z - Ledges[J] - 150.) > SurveyRange) continue;
		if (!Stations[J].Place(Wall, J)) continue;
		if (Motion.bOnLedge && J > Belay && Motion.Landing.Z == Ledges[J]) Ledge = J;
	}
	const FVector Lead = LeadStart(Eye, Motion.BodyRotation);
	auto DrawAt = [&](int32 J)
	{
		if (J >= BoltDraw(0)) return FixedGear.Bolts[J - BoltDraw(0)].Draw;
		const int32 Fixed = J - Rack.Pieces.Num();
		return Fixed < 0 ? Rack.Pieces[J].Draw() : Stations[Fixed / 2].Draw(Fixed % 2);
	};
	auto ReleaseStrand = [&](int32 I)
	{
		Hands[I] = {};
		auto& Control = Rack.Hands[I];
		Control.bWaitForRelease |= Control.bGripping || Input[I].Trigger >= .26f;
	};
	for (int32 I = 0; I < 2; ++I)
	{
		FHand& Hand = Hands[I];
		if (!Hand.IsHolding()) continue;
		Protection::FHand& Control = Rack.Hands[I];
		const FVector Grip = Motion.Origin + Hand.Grip;
		if (Motion.bOnTop)
		{
			// A single bight in the master locker finishes the descent.
			// Keep it out of the pitch chain and the saved belay indices.
			const auto Gates = Wall.FinishClips();
			for (int32 J = 0; J < Gates.Num() && FinishIndex == INDEX_NONE; ++J)
			{
				if (RequiredFinish != INDEX_NONE && RequiredFinish != J) continue;
				const FVector& Seat = Gates[J];
				if (FMath::PointDistToSegment(Grip, Seat, Seat + FVector(0., 2.6, 6.)) > 6.5) continue;
				FinishIndex = J;
				Rack.Sounds.Add({Protection::EGearSound::RopeClip, Seat});
				Control.Pulse = .85f;
			}
			if (FinishIndex != INDEX_NONE || !Control.bGripping) ReleaseStrand(I);
			continue;
		}
		int32 Target = INDEX_NONE;
		double Best = 6.5;
		auto CheckGate = [&](int32 J)
		{
			const auto Draw = DrawAt(J);
			const double Distance = FMath::PointDistToSegment(Grip, Draw.Gate(), Draw.Basket());
			if (Distance >= Best || !Accessible(Draw, Wall)) return;
			Best = Distance;
			Target = J;
		};
		for (int32 J = 0; J < Rack.Pieces.Num(); ++J)
		{
			const auto& Piece = Rack.Pieces[J];
			if (Piece.Location == Protection::ELocation::Placed && Piece.Hand == INDEX_NONE && !Piece.bClipped)
				CheckGate(J);
		}
		for (const auto& Slot : FixedGear.Slots)
		{
			if (Slot.Index == INDEX_NONE) continue;
			const int32 J = BoltDraw(Slot.Index);
			if (!Clips.Contains(J)) CheckGate(J);
		}
		if (Ledge != INDEX_NONE)
		{
			for (int32 Side : {0, 1})
			{
				const int32 J = FixedDraw(Ledge, Side);
				if (!Clips.Contains(J)) CheckGate(J);
			}
		}
		if (Target != INDEX_NONE)
		{
			if (Rack.Pieces.IsValidIndex(Target)) Rack.Pieces[Target].bClipped = true;
			else if (Target >= BoltDraw(0)) FixedGear.Clip(Target - BoltDraw(0));
			// Split the strand in this hand. A bight from the knot leads
			// straight to the new draw, even on a traverse or a low roof.
			const int32 At = Hand.Span == 0 ? 0 : Clips.IndexOfByKey(Hand.Span - 1) + 1;
			Clips.Insert(Target, At);
			auto& Other = Hands[1 - I];
			if (Other.Span == Hand.Span && Other.Along > Hand.Along) Other.Span = Target + 1;
			const bool bComplete = Ledge != INDEX_NONE && Clips.Contains(FixedDraw(Ledge, 0)) &&
				Clips.Contains(FixedDraw(Ledge, 1));
			if (bComplete)
			{
				const bool bMounted = Device.bMounted;
				StartPitch(Wall, Ledge);
				Device.bMounted = bMounted;
				Rack.Reset(false, true);
				for (auto& GripHand : Rack.Hands) GripHand.bWaitForRelease = true;
				Rack.Update(Motion, Head, Input, Wall, 0.f);
			}
			Rack.Sounds.Add({Protection::EGearSound::RopeClip, DrawAt(Target).Basket()});
			Control.Pulse = bComplete ? .85f : .56f;
		}
		if (Target != INDEX_NONE || !Control.bGripping) ReleaseStrand(I);
	}

	for (int32 J = 0; J < Ledges.Num(); ++J)
	{
		auto& Station = Stations[J];
		if (!Station.IsPlaced()) continue;
		// Keep geometry for nearby stations and those carrying rope. Use a
		// wider exit range so head motion cannot repeatedly rebuild a mesh.
		auto* Mesh = Station.Model.Mesh.Get();
		const bool bBuilt = Mesh && Mesh->GetNumSections() > 0;
		const double Range = bBuilt ? 1000. : SurveyRange;
		const bool bVisible = !IsElCap(Level) || FMath::Abs(Eye.Z - Ledges[J] - 150.) <= Range ||
			Clips.Contains(FixedDraw(J, 0)) || Clips.Contains(FixedDraw(J, 1));
		if (bVisible)
		{
			if (!Mesh && StationOwner.IsValid())
				Station.Model.Initialize(StationOwner.Get(), StationMaterial.Get());
			Station.Render(true, J == Belay);
		}
		else if (bBuilt) Mesh->ClearAllMeshSections();
	}
	if (Device.bClicked)
	{
		Rack.Sounds.Add({Protection::EGearSound::Clip, Belt.TransformPosition(FRappelDevice::Front)});
		Device.bClicked = false;
	}
	Device.Render(Belt, Tube, IsTopRope() ? FRappelDevice::Hip : FRappelDevice::Rear);
	if (IsTopRope())
	{
		bReachedSummit |= Motion.bOnTop;
		RouteTopRope(Lead, Wall, Dt);
		Draw(Belt, Wall, Rack, Dt);
		return;
	}
	if (Spans.IsEmpty())
	{
		const int32 Draws = FixedGear.Bolts.IsEmpty() ? FixedDraw(Ledges.Num(), 0) : BoltDraw(FixedGear.Bolts.Num());
		Spans.SetNum(1 + Draws);
	}

	// A moving draw still guides both strands. Only a seated piece can
	// catch a fall. Clean up the outgoing strand if a piece is dropped,
	// re-racked or cleared by the start of a fall.
	Clips.RemoveAll([&](int32 J)
	{
		if (!Rack.Pieces.IsValidIndex(J)) return false;
		const auto& Piece = Rack.Pieces[J];
		if (Piece.bClipped && Piece.Location != Protection::ELocation::OnRope) return false;
		Spans[J + 1] = {};
		for (int32 I : {0, 1}) if (Hands[I].Span == J + 1) ReleaseStrand(I);
		return true;
	});
	auto Seated = [&](int32 J)
	{
		return !Rack.Pieces.IsValidIndex(J) || Rack.Pieces[J].Location == Protection::ELocation::Placed;
	};
	// Follow the strand from the knot. A hanging basket can be higher
	// than a later clip, and bumping a piece never rethreads the rope.
	const int32 Previous = AnchorClip;
	AnchorClip = INDEX_NONE;
	int32 Backup = INDEX_NONE;
	for (int32 J : Clips)
	{
		if (!Seated(J)) continue;
		if (AnchorClip == INDEX_NONE) AnchorClip = J;
		else
		{
			Backup = J;
			break;
		}
	}
	Anchor = AnchorClip == INDEX_NONE ? FVector::ZeroVector : DrawAt(AnchorClip).Pin(1.);
	LoadChain.Reset();
	if (Rack.Rules.bRip && Rack.Pieces.IsValidIndex(AnchorClip) &&
		Rack.Pieces[AnchorClip].Fit.HoldChance(Rack.Rules) < 1.)
	{
		for (int32 J : Clips)
		{
			if (!Seated(J)) continue;
			const double Chance = Rack.Pieces.IsValidIndex(J) ? Rack.Pieces[J].Fit.HoldChance(Rack.Rules) : 1.;
			LoadChain.Add({J, DrawAt(J).Pin(1.), Chance});
			if (Chance >= 1.) break;
		}
	}
	// Use the same fit grades as the placement flash. A nearby sound
	// backup matters most when the lead piece is marginal. These weights
	// describe the climber's response and never change what catches a fall.
	auto Trust = [&](int32 J)
	{
		if (J == INDEX_NONE) return 0.f;
		if (!Rack.Pieces.IsValidIndex(J)) return 1.f; // fixed draw
		switch (Rack.Pieces[J].Fit.Grade())
		{
		case Protection::EGrade::Perfect: return .94f;
		case Protection::EGrade::Good: return .73f;
		case Protection::EGrade::Okay: return .43f;
		default: return .10f;
		}
	};
	Confidence = Trust(AnchorClip);
	if (Backup != INDEX_NONE)
	{
		const double Gap = FVector::Dist(DrawAt(AnchorClip).Basket(), DrawAt(Backup).Basket());
		const float Near = 1.f - float(FMath::SmoothStep(40., 380., Gap));
		Confidence += (1.f - Confidence) * .75f * Near * Trust(Backup);
	}
	if (AnchorClip != Previous)
	{
		bTested = false;
		RappelBend.Reset();
		RappelReach.Reset();
		if (AnchorClip == INDEX_NONE) Unload();
		LeadLength = bLoaded ? FVector::Dist(Lead, Anchor) : 0.;
	}
	const bool bLooseLead = !Clips.IsEmpty() && Clips[0] != AnchorClip;
	if (bLooseLead && !bLoaded && AnchorClip != INDEX_NONE)
		LeadLength = FVector::Dist(Lead, Anchor) + 6.;

	// Start at the harness, cross the inside of each basket, then feed
	// to the pitch's master point or the ground. Grip order survives crossed hands.
	FVector From = Lead;
	for (int32 K = 0; K <= Clips.Num(); ++K)
	{
		const int32 Index = K == 0 ? 0 : Clips[K - 1] + 1;
		FRopeSpan& Span = Spans[Index];
		FGuides Guides;
		TArray<int32, TInlineAllocator<2>> Palms;
		Guides.Add(From);
		if (K == 0 && FinishIndex != INDEX_NONE) Guides.Add(Wall.FinishClips()[FinishIndex]);
		const bool bLast = K == Clips.Num();
		if (K > 0)
		{
			// Inserting a backup splits the old span. Its former length to
			// the belayer must not also pay out between the two pieces.
			const int32 End = bLast ? INDEX_NONE : Clips[K];
			if (Span.EndClip != End) Span.Rest = 0.;
			Span.EndClip = End;
		}
		FVector NextFrom = FVector::ZeroVector;
		FVector To;
		if (bLast && Belay != INDEX_NONE)
		{
			To = Stations[Belay].Master();
		}
		else if (bLast)
		{
			To = GroundFeed;
			To.Z = Wall.GroundHeight(To) + .6;
		}
		else
		{
			const auto Draw = DrawAt(Clips[K]);
			To = Draw.Pin(1.);
			NextFrom = Draw.Pin(-1.);
		}
		const int32 First = Hands[0].Along <= Hands[1].Along ? 0 : 1;
		for (int32 I : {First, 1 - First})
		{
			if (Hands[I].Span != Index) continue;
			const FHand& Other = Hands[1 - I];
			const FVector Next = I == First && Other.Span == Index ? Motion.Origin + Other.Grip : To;
			GuideThroughPalm(Guides, Palms, Motion.Origin + Hands[I].Grip, Input[I].Rotation, Hands[I].bReverse, Next);
		}
		if (K == 0 && !bLooseLead && bLoaded && Device.bMounted && RappelBend && Guides.Num() == 1 &&
			RappelBend->Z > From.Z && RappelBend->Z < To.Z)
			Guides.Add(*RappelBend);
		if (K == 0 && !bLooseLead && bLoaded && OnBelayDraw())
		{
			if (const auto Bend = BelayBend(Guides.Last(), To, Wall.StandingBase(Belay))) Guides.Add(*Bend);
		}
		// Enter the master carabiner from behind the spine. The reserve
		// strand continues over its lower bar onto the ledge.
		if (bLast && Belay != INDEX_NONE)
		{
			Guides.Add(To + FVector(1.55, -1.9, 1.5));
			Guides.Add(To + FVector(.96, -.35, .29));
		}
		Guides.Add(To);
		const double Path = PathLength(Guides);
		const bool bRappel = K == 0 && Device.bMounted && AnchorClip != INDEX_NONE && !bLooseLead && Anchor.Z > Lead.Z;
		const double Desired = bRappel ? FVector::Dist(Lead, Anchor) : Path + (K ? 1.5 : 6.);
		double& Length = K || bLooseLead ? Span.Rest : LeadLength;
		// Pay out freely but let released slack fall before taking it in.
		if (K || bLooseLead || !bLoaded) Length = FMath::Max(Desired, Length - 155. * Dt);
		Span.Simulate(Guides, Length, Wall, Dt, Palms);
		From = NextFrom;
	}
	Draw(Belt, Wall, Rack, Dt);
}
