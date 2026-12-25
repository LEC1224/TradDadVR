#include "ClimbRope.h"

#include "ClimbMesh.h"

namespace
{
constexpr int32 Sides = 8;
constexpr double Radius = .53;
const FLinearColor Sheath(.98f, .20f, .025f, 0.f);
const FColor Tracer = FLinearColor(.085f, .038f, .048f, 0.f).QuantizeRound();
const FColor Gold = FLinearColor(1.f, .68f, .17f, 0.f).QuantizeRound();

void Weave(FClimbMesh& Mesh, int32 Ring, double Cm)
{
	// Two spiral tracers and a repeating gold dash follow material distance
	// from the knot, so a moving guide shows rope sliding through the hand.
	const int32 Phase = FMath::FloorToInt(Cm * 1.9);
	Mesh.Colors[Ring + (Phase % Sides)] = Tracer;
	Mesh.Colors[Ring + ((Phase + 4) % Sides)] = Phase % 12 < 8 ? Gold : Tracer;
}

FVector RopeTangent(const TArray<FRopeSpan::FParticle>& Nodes, int32 I)
{
	const FVector Before = Nodes[I].P - Nodes[FMath::Max(0, I - 1)].P;
	const FVector After = Nodes[FMath::Min(I + 1, Nodes.Num() - 1)].P - Nodes[I].P;
	const FVector In = Before.GetSafeNormal(), Out = After.GetSafeNormal();
	if ((In | Out) > -.55)
	{
		// A short bend at the edge of the palm can border a much longer
		// link. Limit its handles so it cannot double back on itself.
		const FVector Handle = (Before + After) * .5;
		if (I == 0 || I == Nodes.Num() - 1) return Handle;
		return Handle.GetClampedToMaxSize(1.45 * FMath::Min(Before.Size(), After.Size()));
	}
	// A bight reverses direction on the rounded fingers. Keep a finite
	// bend even when the two tension directions nearly cancel.
	FVector Turn = (In + Out).GetSafeNormal();
	if (Turn.IsNearlyZero())
	{
		FVector Other;
		In.FindBestAxisVectors(Turn, Other);
	}
	return Turn * FMath::Min3(5., Before.Size(), After.Size());
}

void BuildKnot(FClimbMesh& Mesh)
{
	const FLinearColor Webbing(.044f, .084f, .102f, 0.f);
	const FLinearColor Binding(.16f, .32f, .35f, 0.f);
	const FVector Wide = FVector::RightVector;
	// Rear loop, stitched to two tabs on the back of the waist belt.
	const FVector Rear = FRappelDevice::Rear + FVector(0., 0., 8.);
	Mesh.Sweep({Rear + FVector(6., -10., 2.), Rear + FVector(2., -9., .4),
		Rear + FVector(2., -3., 0.), Rear + FVector(2., 0., 0.), Rear - FVector(2., 0., 0.),
		Rear + FVector(-2., 4., 0.), Rear + FVector(1., 9., .4), Rear + FVector(6., 10., 2.)}, .43, Binding, 10);
	for (double Side : {-1., 1.})
	{
		const FVector Tip = Rear + FVector(6., Side * 10., 2.);
		Mesh.Sweep({Tip - FVector::UpVector, Tip + 3. * FVector::UpVector}, .55, Webbing, 10, Wide, 1.3);
	}
	Mesh.Sweep({{4., -13., -52.}, {6., -8., -52.}, {7., 0., -52.},
		{6., 8., -52.}, {4., 13., -52.}}, .42, Webbing, 10, FVector::UpVector, 2.);
	Mesh.Sweep({{6., 0., -52.}, {8.4, 0., -51.6}, {9.4, 0., -52.5}, {9.7, 0., -55.6},
		{9., 0., -58.6}, {7., 0., -59.}, {6., 0., -56.}, {6., 0., -52.}}, .36, Binding, 10, Wide, 1.1);
	for (double Z : {-52.4, -52.8, -53.2})
		Mesh.Rod({9.72, -.83, Z}, {9.72, .83, Z}, .065, FLinearColor(.82f, .74f, .48f, 0.f));

	// An open four-crossing figure eight. Follow the three columns of
	// the braid from the standing part to the tie-in, alternating which
	// pair is above the other at each crossing.
	const FVector Braid[] = {
		{18.3, 0., -.4}, {17.6, -.95, -1.32}, {16.45, -1.93, -.95}, {15.27, -2.02, .45},
		{13.67, -1., 1.35}, {12.72, .1, 0.}, {11.6, 1., -1.36}, {10.83, 2.26, -.94},
		{11.35, 3.42, 0.}, {13.5, 3.95, .15}, {16.45, 3.86, -.4}, {18.25, 3.15, -.64},
		{18.5, 1.95, 0.}, {17.4, 1.84, 1.18}, {15.66, .97, 1.42}, {14.65, 0., 0.},
		{13.67, -1., -1.35}, {12.4, -1.95, -1.04}, {11.1, -2.37, .1}, {11.48, -3.64, .77},
		{13.5, -4.1, .32}, {16.3, -3.91, -.25}, {18.43, -3.47, 0.}, {18.9, -2.27, .88},
		{17.6, -.95, 1.32}, {16.69, .08, 0.}, {15.66, .97, -1.42}, {14.32, 1.92, -.59},
		{13.1, 1.96, .65}, {11.6, 1., 1.36}, {10.76, 0., .3}
	};
	for (double Side : {-1., 1.})
	{
		TArray<FVector> Controls;
		if (Side < 0.) Controls.Add(FClimbRope::Tie(FVector::ZeroVector));
		else
		{
			Controls.Add({14., -4.8, -61.});
			Controls.Add({17.6, -4.3, -59.});
			Controls.Add({19.48, -2.31, -57.6});
			Controls.Add({19.51, -.81, -56.2});
		}
		for (int32 J = 0; J < UE_ARRAY_COUNT(Braid); ++J)
		{
			const FVector Tangent = (Braid[FMath::Min(J + 1, int32(UE_ARRAY_COUNT(Braid)) - 1)]
				- Braid[FMath::Max(J - 1, 0)]).GetSafeNormal();
			const FVector Across = (Tangent ^ FVector::UpVector).GetSafeNormal();
			const FVector Offset = .47 * Across + .29 * (Across ^ Tangent);
			Controls.Add(FVector(0., 0., -54.6) + Braid[J] + Side * Offset);
		}
		Controls.Add({10.3, Side * 1.64, -55.4});
		Controls.Add({9.12, Side * 2.05, -56.1});
		Controls.Add({8.1, Side * 1.43, -56.25});
		Controls.Add({8., 0., -56.25});
		TArray<FVector> Path;
		Path.Add(Controls[0]);
		for (int32 J = 1; J < Controls.Num(); ++J)
		{
			const FVector A = Controls[J - 1], B = Controls[J];
			const FVector TA = (B - Controls[FMath::Max(0, J - 2)]) * .5;
			const FVector TB = (Controls[FMath::Min(J + 1, Controls.Num() - 1)] - A) * .5;
			for (int32 L = 1; L <= 5; ++L) Path.Add(FMath::CubicInterp(A, TA, B, TB, L * .2));
		}
		const int32 Start = Mesh.P.Num();
		Mesh.Tube(Path, Radius, Sheath, Sides);
		double D = 0.;
		for (int32 J = 0; J < Path.Num(); ++J)
		{
			if (J) D += FVector::Distance(Path[J], Path[J - 1]);
			Weave(Mesh, Start + J * Sides, D);
		}
	}
	Mesh.Rod({14., -4.8, -61.}, {14.67, -4.75, -60.63}, .545, Webbing);
}
}

void FClimbRope::Initialize(AActor* Owner, UMaterialInterface* Surface)
{
	Line.Initialize(Owner, Surface);
	Knot.Initialize(Owner, Surface);
	Tube.Initialize(Owner, Surface);
	FRappelDevice::Build(Tube);
	FClimbMesh Mesh;
	BuildKnot(Mesh);
	Mesh.Upload(*Knot.Mesh.Get());
}

void FClimbRope::Draw(const FTransform& Belt)
{
	if (!Line.Mesh.IsValid()) return;
	const FVector Eye = Belt.GetLocation();
	Knot.Mesh->SetWorldTransform(Belt);
	TArray<FVector> Path;
	TArray<double> Distance;
	if (Device.bMounted)
	{
		Path.Add(Tie(Eye, Belt.GetRotation()));
		Distance.Add(0.);
		// In through one lip, under the locking bar and back up the
		// other lip. The incoming loaded span starts at the outlet.
		const FVector Thread[] = {{2.8, -2.7, -4.}, {1.8, -2.8, .8}, {0., -2.6, 2.4},
			{-1.1, -1.7, 2.5}, {-1.1, -.96, 1.5}, {-1.12, -.96, -2.6},
			{-.77, -.96, -3.4}, {0., -.96, -3.68}, {.77, -.96, -3.4}, {1.1, -.96, -2.6}};
		for (const FVector& Local : Thread)
		{
			const FVector P = Belt.TransformPosition(FRappelDevice::Front + Local);
			Distance.Add(Distance.Last() + FVector::Dist(Path.Last(), P));
			Path.Add(P);
		}
	}
	const double Prefix = Distance.IsEmpty() ? 0. : Distance.Last() + 4.1;
	for (int32 K = 0; K <= Clips.Num(); ++K)
	{
		const FRopeSpan& Span = Spans[K == 0 ? 0 : Clips[K - 1] + 1];
		const auto& Nodes = Span.Nodes;
		if (K && FVector::DistSquared(Nodes[0].P, Eye) < 165. * 165.)
		{
			// Finish the wrap around the lower bar between the pinned
			// ends. Keep the centre of the passage inside the carabiner.
			const FVector A = Path.Last();
			for (int32 J = 1; J < 4; ++J)
			{
				const double T = J * .25;
				Path.Add(FMath::Lerp(A, Nodes[0].P, T) + FVector::UpVector * (.23 * FMath::Sin(UE_DOUBLE_PI * T)));
				Distance.Add(Prefix + Span.Start - (1. - T) * 1.7);
			}
		}
		Path.Add(Nodes[0].P);
		Distance.Add(Prefix + Span.Start);
		for (int32 J = 1; J < Nodes.Num(); ++J)
		{
			const FVector A = Nodes[J - 1].P, B = Nodes[J].P;
			const int32 Detail = FVector::DistSquared(Eye, A) < 165. * 165. ? 9 : 1;
			// Interpolation must not bow the rope through a finger when
			// both ends of a lifted loop hang on the same side of the hand.
			const bool bInPalm = Span.PalmLinks.Contains(J - 1);
			const FVector TA = bInPalm ? B - A : Detail == 1 ? FVector::ZeroVector : RopeTangent(Nodes, J - 1);
			const FVector TB = bInPalm ? B - A : Detail == 1 ? FVector::ZeroVector : RopeTangent(Nodes, J);
			for (int32 L = 1; L <= Detail; ++L)
			{
				const double T = double(L) / Detail;
				Path.Add(Detail == 1 ? B : FMath::CubicInterp(A, TA, B, TB, T));
				Distance.Add(Prefix + Span.Start + Span.Rest * (J - 1 + T) / (Nodes.Num() - 1));
			}
		}
	}
	FClimbMesh Mesh(Path.Num() * Sides);
	Mesh.Tube(Path, Radius, Sheath, Sides);
	for (int32 J = 0; J < Path.Num(); ++J) Weave(Mesh, J * Sides, Distance[J]);
	auto& Component = *Line.Mesh.Get();
	if (const auto* Section = Component.GetProcMeshSection(0))
	{
		if (Section->ProcVertexBuffer.Num() != Mesh.P.Num()) Component.ClearAllMeshSections();
	}
	Mesh.Upload(Component);
	Component.SetVisibility(true);
}
