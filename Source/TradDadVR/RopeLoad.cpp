#include "ClimbRope.h"

#include "ClimbLedges.h"
#include "RopeTime.h"

namespace
{
// Shortest loaded path round projecting rock. When the line is straight
// the constraint acts toward the basket. Behind a lip it acts toward the
// first bend, with the remaining rope committed to the other side.
using FLoadPath = FVector[10];
int32 LoadPath(const FVector& Tie, const FVector& Basket, const AClimbingCrag& Wall, FLoadPath& Bends)
{
	// A taut line bridges hollows. Split only at a projecting edge, then
	// check each new leg. Bound the work even on a long irregular pitch.
	Bends[0] = Tie;
	Bends[1] = Basket;
	int32 Last = 1;
	for (int32 I = 0; I < Last && Last + 1 < UE_ARRAY_COUNT(Bends);)
	{
		double T;
		const double Push = Wall.RopeIntrusion(Bends[I], Bends[I + 1], T);
		if (Push < .05 || T <= .001 || T >= .999)
		{
			++I;
			continue;
		}
		const FVector Point = FMath::Lerp(Bends[I], Bends[I + 1], T) - FVector(Push, 0., 0.);
		for (int32 J = ++Last; J > I + 1; --J) Bends[J] = Bends[J - 1];
		Bends[I + 1] = Point;
	}
	return Last;
}

FVector LoadContact(const FVector& Tie, const FVector& Basket, const AClimbingCrag& Wall, double& Distance)
{
	FLoadPath Bends;
	const int32 Last = LoadPath(Tie, Basket, Wall, Bends);
	Distance = 0.;
	for (int32 J = 1; J <= Last; ++J) Distance += FVector::Dist(Bends[J - 1], Bends[J]);
	return Bends[1];
}

// Extend the legs against reachable rock. Once it recedes behind a lip,
// the outlet settles directly below the last support instead. Damping
// keeps small changes in the rock from moving the headset abruptly.
void RappelStance(const FVector& Outlet, const FVector& Contact, const AClimbingCrag& Wall,
	FVector& Velocity, double H)
{
	constexpr double Reach = 87.; // The ATC is another 13 cm in front of the eyes.
	const double WallX = Wall.RockFront(Outlet);
	const double TargetX = FMath::Min(WallX - Reach, Contact.X);
	auto Settle = [H](double Speed, double Offset)
	{
		constexpr double Rate = 7.;
		const double Accel = Rate * (Rate * Offset - 2. * Speed);
		return FMath::Clamp(Speed + H * FMath::Clamp(Accel, -600., 600.), -145., 145.);
	};
	Velocity.X = Settle(Velocity.X, TargetX - Outlet.X);
	Velocity.Y = Settle(Velocity.Y, Contact.Y - Outlet.Y);
}
}

void FClimbRope::RouteTopRope(const FVector& Lead, const AClimbingCrag& Wall, double Dt)
{
	// Fit the loaded rope around the actual summit lip. Zero spare length
	// means every pull takes in its own slack, even on a fast mantle.
	Spans.SetNum(2);
	FLoadPath Bends;
	int32 Last = LoadPath(Lead, Anchor + FVector(-2., -.5, .15), Wall, Bends);
	TArray<FVector, TInlineAllocator<16>> Guides;
	Guides.Append(Bends, Last + 1);
	Guides.Add(Anchor);
	Spans[0].Simulate(Guides, 0., Wall, Dt);
	// The rendered span stretches during a catch. Its unstretched length
	// stays fixed until a hand takes the load or the climber descends.
	if (!bLoaded || Device.bMounted || LeadLength == 0.) LeadLength = Spans[0].Rest;

	// The other side bears on the same lower bar and runs back to the
	// mat. Both endpoints and all contacts stay fixed for this pitch.
	if (!Spans[1].Nodes.IsEmpty()) return;
	Guides.Reset();
	Guides.Append({Anchor + FVector(.84, .1, -.36), Anchor + FVector(1.13, .2, -1.12),
		Anchor + FVector(.78, .35, -1.92), Anchor + FVector(0., .5, -2.37)});
	FVector Feed = GroundFeed;
	Feed.Z = Wall.GroundHeight(Feed) + .6;
	Last = LoadPath(Anchor + FVector(-2., .9, -3.2), Feed, Wall, Bends);
	Guides.Append(Bends, Last + 1);
	Spans[1].Simulate(Guides, 0., Wall, Dt);
}

void FClimbRope::AdvanceTopRope(FClimbMotion& Motion, const AClimbingCrag& Wall, const FVector& Head, double Dt)
{
	// Take in diagonal reach as well as slack. A step sideways, head turn
	// or a change of bend at the rim must not pay out a vertical drop.
	const double Paid = LeadLength + (Spans.Num() == 2 ? Spans[1].Rest : 0.);
	const double Sag = FMath::Clamp(.01 * Paid, 4., 16.);
	constexpr double Gravity = 981.;
	const double Omega = FMath::Sqrt(Gravity / Sag);
	if (!bLoaded)
	{
		bLoaded = bHanging = true;
		SupportedZ = Motion.Origin.Z + (Device.bMounted ? Sag : 0.);
		Velocity = FVector::ZeroVector;
	}
	Motion.FallSpeed = 0.;
	Motion.UnheldTime = 0.f;
	const int32 Steps = RopeTime::Substeps(Dt, RopeTime::LoadHz);
	for (int32 I = 0; I < Steps; ++I)
	{
		const double H = Dt / Steps;
		SupportedZ -= Device.Payout(H);
		const double Stretch = SupportedZ - Motion.Origin.Z;
		const double Tension = Omega * Omega * Stretch - 1.65 * Omega * (Velocity.Z + Device.Speed);
		Velocity.Z += (FMath::Max(0., Tension) - Gravity) * H;
		if (Device.bMounted)
		{
			// Until the device passes the lip the rock grid contains only
			// air at waist height. Use the face below it to start backing out.
			const FVector Outlet = LeadStart(Motion.Origin + Head, Motion.BodyRotation);
			const FVector Support(Wall.FaceDepth(Outlet) - 87., Anchor.Y, Anchor.Z);
			RappelStance(Outlet, Support, Wall, Velocity, H);
		}
		else
		{
			// Keep the lost hold within reach. Only draw the harness
			// back in when an outward push left it beyond arm's length.
			const FVector Eye = Motion.Origin + Head;
			Velocity.X = FMath::Clamp((Wall.FaceDepth(Eye) - Eye.X - 49.) * 3., 0., 55.);
			Velocity.Y = 0.;
		}
		Motion.Origin += Velocity * H;
		if (IsElCap(Wall.GetClimbLevel())) Motion.ClearFlake(Wall, Head, &Velocity);
		const FVector Eye = Motion.Origin + Head;
		Motion.Origin.X = FMath::Min(Motion.Origin.X, Wall.FaceDepth(Eye) - Head.X - 21.);
		const double Ground = Wall.GroundHeight(Motion.Origin);
		if (Motion.Origin.Z > Ground) continue;
		// A slip at ankle height simply sets the player on their feet.
		// Only a controlled descent ends the pitch and unties the rope.
		Motion.Origin.Z = Motion.GroundZ = Ground;
		bRappelLanded = Device.bMounted;
		Unload();
		break;
	}
}

// At an active belay the panel steps back 90 cm at the lip. Sampling
// across that discontinuity makes the loaded length jump each time a
// sample changes sides. Solve the sliding bend on the lip explicitly.
TOptional<FVector> FClimbRope::BelayBend(const FVector& From, const FVector& Basket, const FVector& Shelf)
{
	const FVector2D Edge(Shelf.X - ClimbLedges::Inset - .55, Shelf.Z + .55);
	const FVector2D Lower = Edge - FVector2D(From.X, From.Z);
	const FVector2D Upper = FVector2D(Basket.X, Basket.Z) - Edge;
	if (Lower.Y <= 0. || Lower.X * Upper.Y >= Lower.Y * Upper.X) return {};
	const double Below = Lower.Size();
	const double Across = Below + Upper.Size();
	return FVector(Edge.X, FMath::Lerp(From.Y, Basket.Y, Below / Across), Edge.Y);
}

void FClimbRope::Unload()
{
	bTested = false;
	RappelBend.Reset();
	RappelReach.Reset();
	bLoaded = bHanging = false;
	SwingTime = 0.;
	Device.Speed = 0.;
	Velocity = FVector::ZeroVector;
}

bool FClimbRope::TakeLoad()
{
	// One trial at first positive tension, never one per spring substep.
	bTested = true;
	const int32 Index = Ripped.Num();
	if (!LoadChain.IsValidIndex(Index)) return true;
	const FLoadPoint& Point = LoadChain[Index];
	if (Point.Clip != AnchorClip || Point.Chance >= 1. || FMath::FRand() < Point.Chance) return true;

	Ripped.Add(AnchorClip);
	bTested = bHanging = false;
	Device = {};
	for (FHand& Hand : Hands) Hand = {};
	RappelBend.Reset();
	RappelReach.Reset();
	SwingTime = 0.;
	if (LoadChain.IsValidIndex(Index + 1))
	{
		const FLoadPoint& Backup = LoadChain[Index + 1];
		// The rope between the two pieces joins the live lead. Resetting
		// length to the new straight-line distance would arrest too soon.
		const double Gap = FVector::Dist(Anchor, Backup.Pin);
		LeadLength += FMath::Max(Gap, Spans[AnchorClip + 1].Rest);
		Anchor = Backup.Pin;
		AnchorClip = Backup.Clip;
	}
	else
	{
		AnchorClip = INDEX_NONE;
		Anchor = FVector::ZeroVector;
	}
	return false;
}

EClimbTransition FClimbRope::Advance(FClimbMotion& Motion, const AClimbingCrag& Wall,
	const FClimbInput (&Input)[2], const FVector& Head, double Dt)
{
	if (IsTopRope())
	{
		AdvanceTopRope(Motion, Wall, Head, Dt);
		for (int32 I : {0, 1})
			if (Motion.Hands[I].Preview == EClimbGrip::Free)
				Motion.Hands[I].PalmWorld = FTransform(Input[I].Rotation, Motion.Origin + Input[I].Palm);
		return EClimbTransition::None;
	}
	constexpr double Gravity = 981.;
	constexpr double MinOmega = 7.;
	bool bDirect = OnBelayDraw();
	const FVector ShelfBase = Belay != INDEX_NONE ? Wall.StandingBase(Belay) : FVector::ZeroVector;
	const double ClearX = ShelfBase.X - ClimbLedges::Inset - 21. - Head.X;
	// Freeze payout at loss of support, including any loop still in hand.
	// While the tie passes the draw, the extra length stays in the chain.
	if (!bLoaded)
	{
		bLoaded = true;
		bHanging = Device.bMounted && ((bDirect && Motion.Origin.Z == ShelfBase.Z) ||
			Anchor.Z > LeadStart(Motion.Origin + Head, Motion.BodyRotation).Z);
		Velocity = bHanging ? FVector::ZeroVector : FVector(-36., 0., -Motion.FallSpeed);
		if (bDirect && !bHanging && Motion.Origin.Z >= ShelfBase.Z)
		{
			// A leader falling directly onto the belay clears the stance.
			// Travel out to the nose during the drop, before the rope loads.
			const double Drop = FMath::Max(20., Motion.Origin.Z - ShelfBase.Z);
			const double Out = Motion.Origin.X - ClearX + 17.;
			Velocity.X = -FMath::Clamp(Out / FMath::Sqrt(2. * Drop / Gravity), 36., 210.);
			// A short slip still needs enough rope to clear the wide tread.
			const FVector Clear(ClearX, Motion.Origin.Y, ShelfBase.Z - 20.);
			LeadLength = FMath::Max(LeadLength, FVector::Dist(Anchor, Tie(Clear + Head, Motion.BodyRotation)));
		}
		if (!bHanging)
		{
			Device.Hand = INDEX_NONE;
			Device.bReady = false;
		}
		for (FHand& Hand : Hands) Hand = {};
	}
	Motion.UnheldTime = 0.f;
	const EClimbLevel Level = Wall.GetClimbLevel();
	const auto Ledges = ClimbLedges::For(Level);
	EClimbTransition Result = EClimbTransition::None;
	RappelBend.Reset();
	// Reuse a rappel's rock contacts for all 180 Hz steps of this frame.
	// Only the short leg from the last contact to the device changes.
	FVector Support = FVector::ZeroVector;
	double AboveSupport = 0.;
	bool bRouted = false;
	const int32 Steps = RopeTime::Substeps(Dt, RopeTime::LoadHz);
	for (int32 Step = 0; Step < Steps; ++Step)
	{
		// Keep the fixed catch step and integrate any partial frame left
		// after the loss-of-grip grace period in the last step.
		const double H = Step + 1 == Steps ? Dt : 1. / RopeTime::LoadHz;
		Dt -= H;
		// Lower off a station without a jump or a free-fall impulse. Until
		// the feet clear the lip, pay out only the extra horizontal reach.
		if (bDirect && bHanging && Motion.Origin.Z == ShelfBase.Z && Motion.Origin.X > ClearX)
		{
			const double Speed = Device.bMounted ? 70. * Device.Feed : 70.;
			Motion.Origin.X = FMath::Max(ClearX, Motion.Origin.X - Speed * H);
			LeadLength = FVector::Dist(LeadStart(Motion.Origin + Head, Motion.BodyRotation), Anchor);
			Velocity = FVector::ZeroVector;
			continue;
		}
		const FVector Eye = Motion.Origin + Head;
		if (bHanging) LeadLength += Device.Payout(H);
		const FVector KnotEnd = LeadStart(Eye, Motion.BodyRotation);
		if (bDirect && KnotEnd.Z < Anchor.Z && !bHanging)
		{
			// A runout longer than the entire first pitch would deck even
			// on bolts. Take in only that excess as the leader passes the
			// draw, leaving room for the spring to arrest above the valley.
			const double FloorZ = Wall.GroundHeight(Eye);
			const double ToGround = Anchor.Z - FloorZ - (KnotEnd.Z - Motion.Origin.Z);
			double Reserve = 200.;
			if (IsElCap(Level))
			{
				// A full P2 runout can reach 42 m/s. At the long-rope
				// damping ratio (.73), peak stretch is ~.45 * speed / omega.
				// Allow for gravity and the first partially damped substep.
				const double Height = FMath::Max(0., Motion.Origin.Z - FloorZ);
				const double Speed = FMath::Sqrt(Velocity.SizeSquared() + 2. * Gravity * Height);
				Reserve = FMath::Max(Reserve, .5 * Speed / MinOmega + 30.);
			}
			LeadLength = FMath::Min(LeadLength, FMath::Max(12., ToGround - Reserve));
		}
		double Distance = 0.;
		const bool bRappel = Device.bMounted && bHanging && Anchor.Z > KnotEnd.Z;
		const bool bAssist = bRappel && !Hands[0].IsHolding() && !Hands[1].IsHolding() && SwingTime <= 0.;
		FVector Inward;
		if (bRappel)
		{
			if (!bRouted)
			{
				const FVector Upper = bDirect ? BelayBend(KnotEnd, Anchor, ShelfBase).Get(Anchor) : Anchor;
				Support = LoadContact(KnotEnd, Upper, Wall, Distance);
				AboveSupport = Distance - FVector::Dist(KnotEnd, Support) + FVector::Dist(Upper, Anchor);
				if (Support != Upper) RappelBend = Support;
				bRouted = true;
			}
			Distance = AboveSupport + FVector::Dist(KnotEnd, Support);
			Inward = (Support - KnotEnd).GetSafeNormal();
		}
		else if (bDirect)
		{
			const FVector Pivot = BelayBend(KnotEnd, Anchor, ShelfBase).Get(Anchor);
			Distance = FVector::Dist(KnotEnd, Pivot) + FVector::Dist(Pivot, Anchor);
			Inward = (Pivot - KnotEnd).GetSafeNormal();
		}
		else Inward = (LoadContact(KnotEnd, Anchor, Wall, Distance) - KnotEnd).GetSafeNormal();
		if (bAssist)
		{
			// Balance lateral tension and feed only the change in diagonal
			// reach. Extending the legs or turning while braked must not
			// lift or drop the player. Keep vertical stretch on the spring.
			const double Reach = Distance - (Anchor.Z - KnotEnd.Z);
			LeadLength = FMath::Max(12., LeadLength + (Reach - RappelReach.Get(Reach)));
			RappelReach = Reach;
			Inward = FVector::UpVector;
		}
		else RappelReach.Reset();
		// Treat the climber as the massive end of the chain. Solve its
		// series compliance once for the whole loaded length so retessellating
		// a long run doesn't change arrest distance. Never push on slack.
		Velocity.Z -= Gravity * H;
		const double Stretch = Distance - LeadLength;
		const double OutSpeed = -(Velocity | Inward);
		if (Stretch > 0.)
		{
			const double Omega = FMath::Clamp(245. / FMath::Sqrt(LeadLength + 36.), MinOmega, 23.);
			const double Damping = FMath::SmoothStep(0., 8., Stretch) * 1.46 * Omega;
			const double ExtensionRate = bRappel ? OutSpeed - Device.Speed : OutSpeed;
			const double Tension = FMath::Max(0., Omega * Omega * Stretch + Damping * ExtensionRate);
			if (Tension > 0. && !bTested && !TakeLoad())
			{
				// Retry this time interval on the surviving chain, with no
				// impulse from the failed placement and no second gravity step.
				Velocity.Z += Gravity * H;
				Dt += H;
				if (AnchorClip == INDEX_NONE)
				{
					Motion.FallSpeed = FMath::Max(.01, -Velocity.Z);
					Unload();
					return Motion.Fall(Wall, Input, Head, Dt);
				}
				bDirect = OnBelayDraw();
				--Step;
				continue;
			}
			const FVector Tangent = Velocity + OutSpeed * Inward;
			// Keep the normal arrest damping. After a deliberate sideways
			// push let only the lateral tangent carry through the swing.
			FVector Drag = bAssist ? FVector::ZeroVector : 3.2 * Tangent;
			if (SwingTime > 0.)
			{
				const FVector Side = FVector::VectorPlaneProject(FVector::RightVector, Inward).GetSafeNormal();
				Drag -= Side * ((Side | Tangent) * 2.88 * FMath::SmoothStep(0., .6, SwingTime));
			}
			Velocity += H * (Tension * Inward - Drag);
			if (KnotEnd.Z < Anchor.Z && Velocity.Z > -55.) bHanging = true;
		}
		if (bAssist) RappelStance(KnotEnd, Support, Wall, Velocity, H);
		SwingTime = FMath::Max(0., SwingTime - H);
		const FVector Before = Motion.Origin;
		Motion.Origin += Velocity * H;
		if (IsElCap(Wall.GetClimbLevel())) Motion.ClearFlake(Wall, Head, &Velocity);
		// At a roof a nearby crack can be on a different panel. Keep
		// headset clearance on the same rock grid as the loaded strand.
		const FVector NewEye = Motion.Origin + Head;
		double Limit = (bRappel ? Wall.RockFront(NewEye) : Wall.FaceDepth(NewEye)) - Head.X - 21.;
		if (bDirect && Motion.Origin.Z < ShelfBase.Z)
		{
			// Slide over the tread on short slips. Once over the edge the
			// loaded rope must not pull the lower body back into granite.
			if (!bHanging && Before.Z >= ShelfBase.Z && Motion.Origin.X > ClearX)
			{
				Motion.Origin.Z = ShelfBase.Z;
				Velocity.Z = 0.;
			}
			else if (!bRappel || Motion.Origin.Z + Head.Z >= ShelfBase.Z)
				Limit = FMath::Min(Limit, ClearX);
		}
		if (Motion.Origin.X > Limit)
		{
			Motion.Origin.X = Limit;
			Velocity.X = FMath::Min(Velocity.X, 0.);
		}
		const double Ground = Wall.GroundHeight(Motion.Origin + Head);
		if (Motion.Origin.Z <= Ground)
		{
			Motion.Origin.Z = Ground;
			// The first pull from the ground tensions the rope before it
			// lifts the feet. Keep taking in rope without a second landing.
			if (IsLifting())
			{
				Velocity = FVector::ZeroVector;
				break;
			}
			if (Device.bMounted && bHanging)
			{
				Motion.FallSpeed = 0.;
				Motion.GroundZ = Ground;
				Unload();
				Device = {};
				bRappelLanded = true;
				return EClimbTransition::None;
			}
			Result = EClimbTransition::ReturnToBase;
			break;
		}
		for (int32 I = 0; I < Ledges.Num(); ++I)
		{
			if (bDirect && I == Belay) continue;
			const double Z = Ledges[I];
			if (Before.Z <= Z || Motion.Origin.Z > Z) continue;
			const FVector Shelf = Wall.StandingBase(I);
			const FVector Foot = Motion.Origin + Head;
			if (Foot.X > Shelf.X - ClimbLedges::Inset + ClimbLedges::Depth ||
				Wall.LedgeOverhang(Shelf, Foot) > 0.) continue;
			Motion.Landing = Shelf;
			Motion.Origin.Z = Z;
			Result = EClimbTransition::Stand;
			break;
		}
		if (Result != EClimbTransition::None) break;
	}
	Motion.FallSpeed = bHanging ? 0. : FMath::Max(.01, -Velocity.Z);
	for (int32 I = 0; I < 2; ++I)
	{
		FClimbAnchor& Hand = Motion.Hands[I];
		if (!bHanging)
		{
			Hand.Preview = EClimbGrip::Free;
			Hand.Contact = {};
			Hand.bSqueezing = Input[I].bTracked && Input[I].Squeeze >= .26f;
			Hand.bNeedsRelease = Hand.bSqueezing;
		}
		if (Hand.Preview == EClimbGrip::Free)
			Hand.PalmWorld = FTransform(Input[I].Rotation, Motion.Origin + Input[I].Palm);
	}
	return Result;
}
