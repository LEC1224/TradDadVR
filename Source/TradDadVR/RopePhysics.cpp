#include "ClimbRope.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"

#include "RopeTime.h"
#include "Hallinden.h"

namespace
{
// Keep long loaded runs from stretching progressively with particle count.
// These bounds exert no force on a slack bight.
void Tether(FVector& P, const FVector& Pin, double Length)
{
	const FVector D = P - Pin;
	if (D.SizeSquared() > Length * Length) P = Pin + D.GetSafeNormal() * Length;
}

// A strand settling onto a shelf can cross a step in the front-depth
// grid. Let it land on top if that's nearer than sliding to the outer lip.
void SeatOnRock(FVector& Point, const AClimbingCrag& Wall)
{
	const double Depth = Point.X + .55 - Wall.RockFront(Point);
	if (Depth <= 0.) return;
	FVector Best(Depth, 0., 0.);
	double Cost = Depth * Depth;
	for (double Up = FMath::FloorToDouble(Point.Z) + 1.02 - Point.Z; Up < 6. && Up * Up < Cost; ++Up)
	{
		const double Clear = Wall.RockFront(Point + FVector(0., 0., Up)) - .55;
		const double Back = FMath::Max(0., Point.X - Clear);
		if (Back * Back + Up * Up >= Cost) continue;
		Best = {Back, 0., -Up};
		Cost = Best.SizeSquared();
	}
	Point -= Best;
}

struct FRun
{
	int32 Begin, End;
	double Step;
};
}

void FRopeSpan::Simulate(TConstArrayView<FVector> Guides, double Length, const AClimbingCrag& Wall, double Dt,
	TConstArrayView<int32> Palms)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(Climb_RopeSpan);
	// A hand is a guide, not a particular particle. Split the paid-out
	// length in proportion to the current path through both palms.
	double Path = 0.;
	for (int32 I = 1; I < Guides.Num(); ++I) Path += FVector::Distance(Guides[I - 1], Guides[I]);
	const double LastRest = Rest;
	Rest = FMath::Max(Path, Length);
	PalmLinks.Reset();
	double Free = Path;
	for (int32 J : Palms) Free -= FVector::Dist(Guides[J], Guides[J + 1]);
	TArray<FRun, TInlineAllocator<13>> Runs;
	int32 Last = 0;
	for (int32 I = 1; I < Guides.Num(); ++I)
	{
		const double D = FVector::Distance(Guides[I - 1], Guides[I]);
		const bool bInPalm = Palms.Contains(I - 1);
		if (bInPalm) PalmLinks.Add(Last);
		const double Paid = bInPalm ? D : D + D * (Rest - Path) / FMath::Max(.01, Free);
		int32 N = bInPalm ? 1 : FMath::Clamp(FMath::RoundToInt(Paid / 7.), 1, 84);
		// Even a very short chord can straddle a sharp lip. Give it a
		// movable particle only if a bend is needed, never inside a fist.
		if (!bInPalm && N == 1)
		{
			double T;
			if (Wall.RopeIntrusion(Guides[I - 1], Guides[I], T) > .05 && T > .01 && T < .99) N = 2;
		}
		Runs.Add({Last, Last + N, Paid / N});
		Last += N;
	}

	// Preserve momentum across payout, hand-offs and changes in resolution.
	// A newly routed end (e.g. moving from the ground to a draw) starts fresh.
	const bool bNew = Nodes.IsEmpty() || FVector::DistSquared(Nodes[0].P, Guides[0]) > 120. * 120.
		|| FVector::DistSquared(Nodes.Last().P, Guides.Last()) > 120. * 120.;
	if (bNew)
	{
		Nodes.SetNumUninitialized(Last + 1);
		for (int32 R = 0; R < Runs.Num(); ++R)
		{
			const FRun& Run = Runs[R];
			for (int32 J = Run.Begin; J <= Run.End; ++J)
			{
				const double T = double(J - Run.Begin) / (Run.End - Run.Begin);
				Nodes[J] = {FMath::Lerp(Guides[R], Guides[R + 1], T), FVector::ZeroVector};
			}
		}
	}
	else if (Nodes.Num() != Last + 1)
	{
		const auto Old = MoveTemp(Nodes);
		Nodes.SetNumUninitialized(Last + 1);
		for (int32 J = 0; J <= Last; ++J)
		{
			const double U = double(J * (Old.Num() - 1)) / Last;
			const int32 A = FMath::Min(FMath::FloorToInt(U), Old.Num() - 2);
			Nodes[J] = {FMath::Lerp(Old[A].P, Old[A + 1].P, U - A),
				FMath::Lerp(Old[A].Velocity, Old[A + 1].Velocity, U - A)};
		}
	}

	// As the pull on a draped span stops changing, static friction at
	// the bend holds it in place. Wake on payout, a hand, or motion of
	// either end. Airborne bights still swing under their own inertia.
	const bool bStill = !bNew && Runs.Num() == 1 && Palms.IsEmpty() &&
		FMath::Abs(LastRest - Rest) < .01 && Nodes[0].P.Equals(Guides[0], .01) &&
		Nodes.Last().P.Equals(Guides.Last(), .01);
	if (!bStill) SettledTime = 0.;
	const double Stick = FMath::SmoothStep(.25, .75, SettledTime);
	bool bTouched = false;
	const double Time = FMath::Clamp(Dt, .001, .1);
	const int32 Steps = RopeTime::Substeps(Time, RopeTime::ParticleHz);
	const double H = Time / Steps;
	const double Damping = FMath::Exp(-1.85 * H);
	const double Friction = FMath::Exp(-34. * H);
	const double ContactDamping = FMath::Exp(-14. * H);
	const double BendDamping = .5 * (1. - FMath::Exp(-88. * H));
	const double Compliance = 1.e-7 / (H * H);
	for (int32 R = 0; R < Runs.Num(); ++R)
	{
		const FRun& Run = Runs[R];
		const int32 N = Run.End - Run.Begin;
		FParticle* P = Nodes.GetData() + Run.Begin;
		// A single link between guides has no free particles to integrate.
		if (N == 1)
		{
			P[0] = {Guides[R], FVector::ZeroVector};
			P[1] = {Guides[R + 1], FVector::ZeroVector};
			continue;
		}
		const FVector A = P[0].P, B = P[N].P;
		FVector Previous[85];
		FVector Predicted[85];
		for (int32 S = 1; S <= Steps; ++S)
		{
			P[0] = {FMath::Lerp(A, Guides[R], double(S) / Steps), FVector::ZeroVector};
			P[N] = {FMath::Lerp(B, Guides[R + 1], double(S) / Steps), FVector::ZeroVector};
			for (int32 J = 1; J < N; ++J)
			{
				Previous[J] = P[J].P;
				P[J].P += P[J].Velocity * (H * Damping) + FVector(0., 0., -981. * H * H);
			}
			double Lambda[84] = {};
			for (int32 Pass = 0; Pass < 6; ++Pass)
			{
				// Compliant distance constraints. Iterate from alternate
				// ends so neither the knot nor the brake end gets priority.
				for (int32 K = 0; K < N; ++K)
				{
					const int32 J = Pass % 2 ? N - 1 - K : K;
					const FVector D = P[J + 1].P - P[J].P;
					const double Size = D.Size();
					if (Size < .0001) continue;
					// Rope resists extension strongly. Let a slack link
					// shorten a little instead of buckling off the rock.
					const double Error = Run.Step - Size;
					const double Change = (FMath::Min(Error, .35 * Error) - Compliance * Lambda[J]) /
						((J > 0) + (J + 1 < N) + Compliance);
					Lambda[J] += Change;
					const FVector Push = D * (Change / Size);
					if (J > 0) P[J].P -= Push;
					if (J + 1 < N) P[J + 1].P += Push;
				}
				for (int32 J = 1; J < N; ++J)
				{
					// Weak bending resistance rounds the fold at a loose loop.
					P[J].P += .014 * (P[J - 1].P + P[J + 1].P - 2. * P[J].P);
					Tether(P[J].P, P[0].P, J * Run.Step * 1.002);
					Tether(P[J].P, P[N].P, (N - J) * Run.Step * 1.002);
				}
			}
			bool Contact[85] = {};
			for (int32 J = 1; J < N; ++J)
			{
				FVector& Point = P[J].P;
				// Interpolation can cut a corner on the centimetre grid.
				// Recheck the final position and its links against the rock.
				if (Stick > 0.) Point = FMath::Lerp(Point, Previous[J], Stick);
				Predicted[J] = Point;
				if (Point.Z < 450. || (Wall.GetClimbLevel() == EClimbLevel::Hallinden &&
					Point.Y > 0. && Point.Z < Hallinden::CornerBase + 12.))
					Point.Z = FMath::Max(Point.Z, Wall.GroundHeight(Point) + .55);
				SeatOnRock(Point, Wall);
			}
			// A ridge can pass between particles. Check links once after
			// relaxation, never within the six distance iterations. Moving
			// both ends out by the same amount clears the whole chord.
			for (int32 J = 0; S == Steps && J < N; ++J)
			{
				double T;
				const double Push = Wall.RopeIntrusion(P[J].P, P[J + 1].P, T);
				if (Push <= .001) continue;
				if (J && J + 1 < N)
				{
					P[J].P.X -= Push;
					P[J + 1].P.X -= Push;
				}
				else
				{
					// A basket may itself overlap the conservative grid. No
					// movement of its neighbour can clear that pin. Fade this
					// residual correction with the free motion so it cannot
					// accumulate after the line has settled. Still resolve
					// any excess intrusion along the link.
					const double Weight = J ? 1. - T : T;
					const FVector& Pin = P[J ? N : 0].P;
					const double Residual = Stick > 0. ? FMath::Clamp(Pin.X + .55 - Wall.RockFront(Pin), 0., Push) : 0.;
					const double Correction = Push - Stick * Residual;
					P[J ? J : 1].P.X -= Correction / FMath::Max(.5, Weight);
				}
			}
			bool bDraped = false;
			for (int32 J = 1; J < N; ++J)
			{
				// Neither pushing a particle clear nor lifting it out of
				// the floor is a physical impulse. Keep its free tangential
				// motion with contact friction and no normal restitution.
				FVector Velocity = (Predicted[J] - Previous[J]) / H;
				const bool bWall = P[J].P.X < Predicted[J].X - .0001;
				const bool bFloor = P[J].P.Z > Predicted[J].Z + .0001;
				if (bWall) Velocity.X = FMath::Min(Velocity.X, 0.);
				if (bFloor) Velocity.Z = FMath::Max(Velocity.Z, 0.);
				Contact[J] = bWall || bFloor;
				if (Contact[J]) { Velocity *= Friction; bDraped = true; }
				P[J].Velocity = Velocity.GetClampedToMaxSize(2500.);
			}
			// A newly threaded strand starts straight. Fitting it around a
			// block must not fling the adjacent links on the next substep.
			// Dissipate short waves near the bend, preserving free swings.
			if (!bDraped) continue;
			bTouched = true;
			for (int32 J = 1; J < N; ++J) Predicted[J] = P[J].Velocity;
			for (int32 J = 1; J < N; ++J)
			{
				P[J].Velocity *= ContactDamping;
				if (bNew) P[J].Velocity = FVector::ZeroVector;
				else if (!Contact[J])
				{
					const FVector Left = J == 1 ? Predicted[J] : Predicted[J - 1];
					const FVector Right = J == N - 1 ? Predicted[J] : Predicted[J + 1];
					P[J].Velocity += ContactDamping * BendDamping * (Left + Right - 2. * Predicted[J]);
				}
			}
		}
	}
	SettledTime = bStill && (bTouched || Stick > .95) ? FMath::Min(.75, SettledTime + Time) : 0.;
}

double FRopeSpan::Nearest(const FVector& Point, double& Distance) const
{
	double Along = 0.;
	for (int32 I = 1; I < Nodes.Num(); ++I)
	{
		const FVector A = Nodes[I - 1].P;
		const FVector D = Nodes[I].P - A;
		const double T = FMath::Clamp(((Point - A) | D) / FMath::Max(.0001, D.SizeSquared()), 0., 1.);
		const double Gap = FVector::Dist(Point, A + D * T);
		if (Gap >= Distance) continue;
		Distance = Gap;
		Along = (I - 1 + T) / (Nodes.Num() - 1);
	}
	return Along;
}
