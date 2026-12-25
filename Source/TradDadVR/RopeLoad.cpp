#include "ClimbRope.h"

#include "ClimbLedges.h"

namespace
{
// Shortest loaded path round projecting rock. When the line is straight
// the constraint acts toward the basket. Behind a lip it acts toward the
// first bend, with the remaining rope committed to the other side.
FVector LoadDirection(const FVector& Tie, const FVector& Basket, EClimbLevel Level, double& Distance)
{
	const int32 N = FMath::Clamp(FMath::CeilToInt(FVector::Dist(Tie, Basket) / 18.), 1, 128);
	FVector First = Basket;
	FVector Previous = Tie;
	Distance = 0.;
	double Slope = 0.;
	for (int32 J = 1; J <= N; ++J)
	{
		const double T = double(J) / N;
		FVector P = FMath::Lerp(Tie, Basket, T);
		if (J < N)
		{
			const auto& Panel = FClimbCrack::Nearest(P.Y, Level);
			if (P.Z < Panel.Height) P.X = FMath::Min(P.X, Panel.MouthX(P.Z) - .55);
			if ((P.X - Tie.X) / T < Slope)
			{
				Slope = (P.X - Tie.X) / T;
				First = P;
			}
		}
		Distance += FVector::Distance(P, Previous);
		Previous = P;
	}
	return (First - Tie).GetSafeNormal();
}
}

void FClimbRope::Unload()
{
	bLoaded = bHanging = false;
	Device.Speed = 0.;
	Velocity = FVector::ZeroVector;
}

EClimbTransition FClimbRope::Advance(FClimbMotion& Motion, const AClimbingCrag& Wall,
	const FClimbInput (&Input)[2], const FVector& Head, double Dt)
{
	// Freeze payout at loss of support, including any loop still in hand.
	// While the tie passes the draw, the extra length stays in the chain.
	if (!bLoaded)
	{
		bLoaded = true;
		bHanging = Device.bMounted && Anchor.Z > Tie(Motion.Origin + Head, Motion.BodyRotation).Z;
		Velocity = bHanging ? FVector::ZeroVector : FVector(-36., 0., -Motion.FallSpeed);
		if (!bHanging)
		{
			Device.Hand = INDEX_NONE;
			Device.bReady = false;
		}
		for (FHand& Hand : Hands) Hand = {};
	}
	Motion.UnheldTime = 0.f;
	const EClimbLevel Level = Wall.GetClimbLevel();
	EClimbTransition Result = EClimbTransition::None;
	while (Dt > 0.)
	{
		const double H = FMath::Min(Dt, 1. / 180.);
		Dt -= H;
		const FVector Eye = Motion.Origin + Head;
		if (bHanging) LeadLength += Device.Payout(H);
		const FVector KnotEnd = Tie(Eye, Motion.BodyRotation);
		double Distance = 0.;
		const FVector Inward = LoadDirection(KnotEnd, Anchor, Level, Distance);
		// Treat the climber as the massive end of the chain. Solve its
		// series compliance once for the whole loaded length so retessellating
		// a long run doesn't change arrest distance. Never push on slack.
		Velocity.Z -= 981. * H;
		const double Stretch = Distance - LeadLength;
		const double OutSpeed = -(Velocity | Inward);
		if (Stretch > 0.)
		{
			const double Omega = FMath::Clamp(245. / FMath::Sqrt(LeadLength + 36.), 7., 23.);
			const double Damping = FMath::SmoothStep(0., 8., Stretch) * 1.46 * Omega;
			const double Tension = FMath::Max(0., Omega * Omega * Stretch + Damping * OutSpeed);
			const FVector Tangent = Velocity + OutSpeed * Inward;
			Velocity += H * (Tension * Inward - 3.2 * Tangent);
			if (KnotEnd.Z < Anchor.Z && Velocity.Z > -55.) bHanging = true;
		}
		const FVector Before = Motion.Origin;
		Motion.Origin += Velocity * H;
		const double Limit = Wall.FaceDepth(Motion.Origin + Head) - Head.X - 21.;
		if (Motion.Origin.X > Limit)
		{
			Motion.Origin.X = Limit;
			Velocity.X = FMath::Min(Velocity.X, 0.);
		}
		const double Ground = Wall.GroundHeight(Motion.Origin + Head);
		if (Motion.Origin.Z <= Ground)
		{
			Motion.Origin.Z = Ground;
			if (Device.bMounted && bHanging)
			{
				Motion.FallSpeed = 0.;
				Motion.GroundZ = Ground;
				Unload();
				Device = {};
				return EClimbTransition::None;
			}
			Result = EClimbTransition::ReturnToBase;
			break;
		}
		if (Level == EClimbLevel::Hallinden)
		{
			for (int32 I = 0; I < UE_ARRAY_COUNT(ClimbLedges::Heights); ++I)
			{
				const double Z = ClimbLedges::Heights[I];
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
