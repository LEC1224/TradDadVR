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

	const double Time = FMath::Clamp(Dt, .001, .1);
	const int32 Steps = RopeTime::Substeps(Time, RopeTime::ParticleHz);
	const double H = Time / Steps;
	const double Damping = FMath::Exp(-1.85 * H);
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
					const double Change = (Run.Step - Size - Compliance * Lambda[J]) /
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
			for (int32 J = 1; J < N; ++J)
			{
				FVector& Point = P[J].P;
				if (Point.Z < 450. || (Wall.GetClimbLevel() == EClimbLevel::Hallinden &&
					Point.Y > 0. && Point.Z < Hallinden::CornerBase + 12.))
					Point.Z = FMath::Max(Point.Z, Wall.GroundHeight(Point) + .55);
				Point.X = FMath::Min(Point.X, Wall.RockFront(Point) - .55);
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
					// Never move a hand, knot or carabiner, or amplify an
					// obstruction right at a pin into a large impulse.
					const double Weight = J ? 1. - T : T;
					P[J ? J : 1].P.X -= Push / FMath::Max(.5, Weight);
				}
			}
			for (int32 J = 1; J < N; ++J)
				P[J].Velocity = ((P[J].P - Previous[J]) / H).GetClampedToMaxSize(2500.);
		}
	}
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
