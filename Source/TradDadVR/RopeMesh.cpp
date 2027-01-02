#include "ClimbRope.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"

#include "ClimbMesh.h"
#include "ElCapRoute.h"
#include "Materials/MaterialInterface.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#endif

namespace
{
constexpr int32 RopeSides = 8;
constexpr double RopeRadius = FClimbRope::RopeRadius;
// A 256 x 512 braid tile wraps the circumference once and follows the
// length of the rope. Its mip chain filters out the yarns at a distance.
constexpr double RepeatCm = FClimbRope::RepeatCm;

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

// One retraced figure eight. Paired stations in belt space (cm) from
// tightening a four-crossing path with strand clearance. The standing
// part goes down the first column and returns up the second after the eye.
const FVector TailOffset(0., -1.11, 0.);

TArray<FVector> TiePath(bool bRetrace = true)
{
	struct FTurn { FVector Standing, Retraced; };
	static const FTurn Turns[] = {
		// Enter beside the free end. Go under, over and under again.
		{{19.000, 0.000, -55.000}, {19.000, -1.110, -55.000}},
		{{18.653, 0.123, -55.056}, {18.634, -0.987, -55.140}},
		{{18.177, 0.211, -55.065}, {18.145, -0.820, -55.380}},
		{{17.563, 0.253, -55.038}, {17.544, -0.623, -55.643}},
		{{16.904, 0.241, -54.912}, {16.888, -0.502, -55.686}},
		{{16.235, 0.158, -54.698}, {16.300, -0.625, -55.436}},
		{{15.589, -0.021, -54.414}, {15.797, -0.896, -55.013}},
		{{14.943, -0.301, -54.192}, {15.288, -1.204, -54.658}},
		{{14.320, -0.614, -54.171}, {14.683, -1.564, -54.584}},
		{{13.790, -0.797, -54.489}, {13.988, -1.855, -54.688}},
		{{13.515, -0.875, -55.085}, {13.249, -1.896, -54.928}},
		{{13.334, -0.894, -55.736}, {12.621, -1.598, -55.296}},
		// Curve around the harness-side lobe and back over the centre.
		{{12.999, -0.655, -56.210}, {12.166, -1.084, -55.707}},
		{{12.672, -0.171, -56.412}, {11.764, -0.457, -55.935}},
		{{12.477, 0.380, -56.302}, {11.432, 0.237, -56.027}},
		{{12.377, 0.800, -55.901}, {11.328, 0.969, -56.100}},
		{{12.201, 1.050, -55.376}, {11.529, 1.639, -55.971}},
		{{12.100, 1.360, -54.886}, {12.018, 2.091, -55.700}},
		{{12.317, 1.632, -54.432}, {12.626, 2.249, -55.298}},
		{{12.795, 1.685, -54.046}, {13.238, 2.237, -54.889}},
		{{13.361, 1.442, -53.860}, {13.838, 2.048, -54.617}},
		{{13.815, 0.992, -53.983}, {14.371, 1.658, -54.604}},
		{{14.045, 0.526, -54.402}, {14.784, 1.166, -54.830}},
		{{14.186, 0.109, -54.939}, {15.080, 0.627, -55.189}},
		// Pass below the entering pair and turn around the free ends.
		{{14.444, -0.392, -55.332}, {15.321, 0.117, -55.656}},
		{{14.734, -0.969, -55.584}, {15.482, -0.421, -56.117}},
		{{15.105, -1.527, -55.660}, {15.792, -1.001, -56.296}},
		{{15.570, -1.926, -55.415}, {16.256, -1.452, -56.108}},
		{{16.077, -2.073, -54.897}, {16.714, -1.599, -55.660}},
		{{16.614, -2.027, -54.311}, {16.988, -1.419, -55.142}},
		{{17.178, -1.718, -53.873}, {16.952, -1.034, -54.675}},
		{{17.579, -1.116, -53.691}, {16.725, -0.684, -54.194}},
		// Fold over the standing part, crossing the centre on the underside.
		{{17.690, -0.361, -53.749}, {16.598, -0.254, -53.782}},
		{{17.577, 0.391, -53.929}, {16.486, 0.313, -53.668}},
		{{17.347, 1.062, -54.247}, {16.303, 0.845, -53.883}},
		{{17.026, 1.643, -54.675}, {16.095, 1.160, -54.362}},
		{{16.547, 2.100, -55.082}, {15.999, 1.189, -54.992}},
		{{15.886, 2.253, -55.395}, {15.888, 1.184, -55.627}},
		{{15.180, 2.100, -55.588}, {15.476, 1.156, -56.086}},
		{{14.530, 1.848, -55.682}, {14.888, 0.970, -56.251}},
		{{13.978, 1.548, -55.593}, {14.279, 0.671, -56.153}},
		// Emerge through the other lobe and open out toward the webbing.
		{{13.539, 1.251, -55.280}, {13.706, 0.393, -55.913}},
		{{13.158, 0.968, -54.846}, {13.212, 0.166, -55.557}},
		{{12.782, 0.667, -54.440}, {12.750, -0.066, -55.217}},
		{{12.271, 0.508, -54.241}, {12.318, -0.331, -54.899}},
		{{11.683, 0.499, -54.411}, {11.764, -0.603, -54.785}},
		{{11.070, 0.715, -54.939}, {11.104, -0.993, -55.142}},
	};
	TArray<FVector> Controls;
	// Centre a single strand in the paired turns. This keeps both lobes
	// of the stopper even once the space for the return strand is gone.
	for (const FTurn& Turn : Turns)
		Controls.Add(bRetrace ? Turn.Standing : (Turn.Standing + Turn.Retraced)*.5);
	if (bRetrace)
	{
		// Only the harness knot wraps the webbing and doubles back.
		Controls.Append({{10.432, 1.174, -55.468}, {9.740, 1.490, -55.900}, {8.940, 1.490, -56.130},
			{8.180, 0.990, -56.300}, {7.950, 0.000, -56.300}, {8.180, -0.990, -56.300},
			{8.940, -1.510, -56.130}, {9.870, -1.480, -55.740}, {10.520, -1.300, -55.477}});
		for (int32 J = UE_ARRAY_COUNT(Turns) - 1; J >= 0; --J) Controls.Add(Turns[J].Retraced);
	}

	TArray<FVector> Path;
	Path.Reserve(4 * Controls.Num());
	Path.Add(Controls[0]);
	for (int32 J = 1; J < Controls.Num(); ++J)
	{
		const FVector A = Controls[J - 1], B = Controls[J];
		const FVector TA = (B - Controls[FMath::Max(0, J - 2)]) * .5;
		const FVector TB = (Controls[FMath::Min(J + 1, Controls.Num() - 1)] - A) * .5;
		for (int32 L = 1; L <= 4; ++L) Path.Add(FMath::CubicInterp(A, TA, B, TB, L * .25));
	}
	return Path;
}

// The untied end leaves the knot alongside the lead. Give it a little
// stiffness at the exit and let gravity turn it down earlier at a wall.
constexpr int32 TailLinks = 14;
using FTailPath = TArray<FVector, TInlineAllocator<TailLinks + 1>>;

FTailPath FreeTail(const FTransform& Belt, double Clearance)
{
	const FVector Forward = Belt.GetUnitAxis(EAxis::X);
	const FVector Drop = Belt.TransformVector(FVector(0., -.22, -.9755));
	const FVector Root = Belt.TransformPosition(FClimbRope::Tie(FVector::ZeroVector) + TailOffset);
	constexpr double Step = .55;
	FTailPath Path;
	Path.Add(Root);
	double Out = 0.;
	for (int32 I = 1; I <= TailLinks; ++I)
	{
		const double T = double(I) / TailLinks;
		const double Feed = FMath::Clamp((Clearance - Out) / 1.65, 0., 1.);
		const double X = FMath::Min(1. - .82 * FMath::Square(T), Feed);
		Out += Step * X;
		Path.Add(Path.Last() + Step * (X * Forward + FMath::Sqrt(1. - X * X) * Drop));
	}
	return Path;
}

// The centimetre tile cache covers a pitch, not 900 m. Beyond the near
// face use a conservative outline of the surveyed panels. Fold all the
// seam stations into four-metre bands once per route, allowing for relief
// between the seams. Distant rope never requests a streamed rock tile.
struct FBrakeOutline
{
	static constexpr int32 Step = 400;
	float Front[int32(ElCap::Height) / Step];

	explicit FBrakeOutline(EClimbLevel Level)
	{
		for (float& X : Front) X = MAX_flt;
		for (const auto& Seam : ElCap::Survey(Level))
		for (const auto& Sample : Seam.Path)
		{
			const int32 I = FMath::Min(int32(Sample.Z) / Step, int32(UE_ARRAY_COUNT(Front)) - 1);
			Front[I] = FMath::Min(Front[I], Sample.Relief - 40.f);
		}
	}

	static const FBrakeOutline& For(EClimbLevel Level)
	{
		if (Level == EClimbLevel::Freerider)
		{
			static const FBrakeOutline West(EClimbLevel::Freerider);
			return West;
		}
		static const FBrakeOutline Nose(EClimbLevel::ElCapitan);
		return Nose;
	}
};

// Work down from the brake side, then emit rings in the opposite order
// so the loaded strand can continue seamlessly from the device outlet.
// The extra rope has no particles, grip links or effect on paid-out length.
void BrakeStrand(TArray<FVector>& Path, const FTransform& Belt, const AClimbingCrag& Wall)
{
	FVector Top = Belt.TransformPosition(FRappelDevice::Front + FVector(3.2, -11., -35.));
	Top.X = FMath::Min(Top.X, Wall.RockFront(Top) - .55);
	const EClimbLevel Level = Wall.GetClimbLevel();
	const double Ground = Wall.GroundHeight(Top);
	const double NearZ = IsElCap(Level) ? FMath::Max(Ground, Top.Z - 2000.) : Ground;
	TArray<FVector, TInlineAllocator<20>> Bends;
	Bends.Add(Top);
	// Each protruding edge can hide earlier contacts. Keep just the
	// outside bends, with a plumb drop below the last one.
	auto Support = [&](const FVector& P)
	{
		if (P.X >= Bends.Last().X) return;
		while (Bends.Num() > 1)
		{
			const FVector A = Bends.Last() - Bends.Last(1);
			const FVector B = P - Bends.Last();
			if (A.X * B.Z > A.Z * B.X) break;
			Bends.Pop(EAllowShrinking::No);
		}
		Bends.Add(P);
	};
	const FVector Base(Top.X, Top.Y, NearZ);
	double Along;
	const double Push = Wall.RopeIntrusion(Top, Base, Along);
	const FVector Contact = FMath::Lerp(Top, Base, Along);
	if (Push > 0.) Support(Contact - FVector(Push + .6, 0., 0.));
	if (NearZ > Ground)
	{
		const auto& Outline = FBrakeOutline::For(Level);
		// Double the depth of each successive group. Even the summit
		// needs only six distant guides, regardless of inventory length.
		int32 I = FMath::Min(int32(NearZ) / Outline.Step, int32(UE_ARRAY_COUNT(Outline.Front)) - 1);
		for (int32 Count = 5; I >= 0; Count *= 2)
		{
			const double Z = FMath::Min(NearZ, double((I + 1) * Outline.Step));
			float Front = MAX_flt;
			for (int32 J = 0; J < Count && I >= 0; ++J, --I)
				Front = FMath::Min(Front, Outline.Front[I]);
			Support(FVector(Front, Top.Y, Z));
		}
	}
	FVector Foot = Bends.Last();
	Foot.Z = Wall.GroundHeight(Foot);
	while (Bends.Num() > 1 && Bends.Last().Z <= Foot.Z + 2.) Bends.Pop(EAllowShrinking::No);
	Bends.Add(Foot);
	// A straight chord to the largest projection can still cut through
	// a smaller lip above it. Everything below the outermost contact is
	// already clear, including the entire drop on an unobstructed face.
	for (int32 I = 1; I < Bends.Num() && Bends.Num() < 18; )
	{
		const FVector A = Bends[I - 1], B = Bends[I];
		if (A.Z <= Contact.Z) break;
		const FVector End = B.Z < Contact.Z ? FMath::Lerp(A, B, (A.Z - Contact.Z) / (A.Z - B.Z)) : B;
		const double Hit = Wall.RopeIntrusion(A, End, Along);
		if (Hit > .01 && Along > .00001 && Along < .99999)
			Bends.Insert(FMath::Lerp(A, End, Along) - FVector(Hit + .6, 0., 0.), I);
		else ++I;
	}
	// Only the first two rings carry end tape. Round the supported bends
	// within the extra clearance left around each contact.
	Path.Add(Foot);
	Path.Add(Foot + 2. * (Bends.Last(1) - Foot).GetSafeNormal());
	for (int32 I = Bends.Num() - 2; I > 0; --I)
	{
		const FVector P = Bends[I];
		const FVector A = (Path.Last() - P).GetClampedToMaxSize(3.) * .5;
		const FVector B = (Bends[I - 1] - P).GetClampedToMaxSize(3.) * .5;
		Path.Add(P + A);
		Path.Add(P + (A + B) * .25);
		Path.Add(P + B);
	}
	Path.Add(Top);
	for (const FVector& Offset : {FVector(3.4, -10., -23.), FVector(3., -8., -12.), FVector(2.4, -5., -4.)})
	{
		FVector P = Belt.TransformPosition(FRappelDevice::Front + Offset);
		P.X = FMath::Min(P.X, Wall.RockFront(P) - .55);
		Path.Add(P);
	}
	const FTransform TubeFrame = FRappelDevice::Mount() * Belt;
	// In through one lip, under the locking bar and back up the
	// other lip. The incoming loaded span starts at the outlet.
	const FVector Thread[] = {{3.1, -3.2, -.25}, {1.8, -2.8, .8}, {0., -2.6, 2.4},
		{-1.1, -1.7, 2.5}, {-1.1, -.96, 1.5}, {-1.12, -.96, -2.6},
		{-.77, -.96, -3.4}, {0., -.96, -3.68}, {.77, -.96, -3.4}, {1.1, -.96, -2.6}};
	for (const FVector& Local : Thread) Path.Add(TubeFrame.TransformPosition(Local));
}

void RappelTube(FClimbMesh& Mesh, TConstArrayView<FVector> Path, const FTransform& Belt, int32 LeadRing)
{
	Mesh.Tube(Path, RopeRadius, FLinearColor::White, RopeSides, Belt.GetUnitAxis(EAxis::Y), 0., RepeatCm);
	// Keep the braid at the hands precise even with 13,500 repeats
	// between the valley and the ATC on a mobile half-precision UV.
	const double Phase = Mesh.UV[LeadRing * (RopeSides + 1)].Y;
	for (FVector2D& UV : Mesh.UV) UV.Y -= Phase;
}

void BuildKnot(FClimbMesh& Mesh)
{
	const TArray<FVector> Path = TiePath();
	Mesh.Tube(Path, RopeRadius, FLinearColor::White, RopeSides, FVector::RightVector, 0., -RepeatCm,
		FClimbMesh::ECaps::None);
	// Shade contact between wraps once at creation. The mobile renderer
	// uses no self-shadow passes for the player's gear.
	for (int32 I = 0; I < Mesh.P.Num(); ++I)
	{
		Mesh.UV[I].X = 1. - Mesh.UV[I].X;
		const int32 Ring = I / (RopeSides + 1);
		double Occlusion = 0.;
		for (int32 J = 0; J < Path.Num(); J += 2)
		{
			if (FMath::Abs(J - Ring) < 4) continue;
			const FVector D = Path[J] - Mesh.P[I];
			const double D2 = D.SizeSquared();
			if (D2 >= 4.) continue;
			const double Facing = FMath::Max(0., D | Mesh.N[I]);
			Occlusion += Facing * (4. - D2) / FMath::Max(.2, D2);
		}
		const float Shade = float(1. / (1. + .135 * Occlusion));
		Mesh.Colors[I] = FLinearColor(Shade, Shade, Shade).QuantizeRound();
	}
}

// Keep the expensive knot geometry static. Start each moving strand on
// its exact exit ring, carrying the braid across the join without a cap.
void JoinStrand(FClimbMesh& Mesh, TConstArrayView<FVector> Path, const FTransform& Belt,
	const FProcMeshSection& Knot, bool bTail)
{
	const auto& Rings = Knot.ProcVertexBuffer;
	const int32 Root = bTail ? Rings.Num() - RopeSides - 1 : 0;
	const int32 First = Mesh.P.Num();
	Mesh.Tube(Path, RopeRadius, FLinearColor::White, RopeSides, Belt.TransformVector(Rings[Root].Normal),
		0., RepeatCm, FClimbMesh::ECaps::EndOnly, true);
	if (bTail)
	{
		// The retraced strand continues in the same direction as the knot.
		for (int32 J = First; J < Mesh.P.Num(); ++J)
		{
			Mesh.UV[J].X = 1. - Mesh.UV[J].X;
			Mesh.UV[J].Y += Rings[Root].UV0.Y;
		}
	}
	for (int32 J = 0; J <= RopeSides; ++J)
	{
		const auto& Seam = Rings[Root + (bTail ? J : RopeSides - J)];
		Mesh.P[First + J] = Belt.TransformPosition(Seam.Position);
		Mesh.N[First + J] = Belt.TransformVector(Seam.Normal);
		Mesh.Colors[First + J] = Seam.Color;
	}
}
}

TArray<FVector> FRopeMat::Stopper()
{
	// Close the lobes in plan, preserving clearance at the four crossings.
	auto Path = TiePath(false);
	for (FVector& P : Path) P = FVector(.85*P.Y, .85*(15. - P.X), P.Z + 55.);
	return Path;
}

// Upload copies the arrays into the component. Refill the same storage on
// the next frame, keeping it private to the rendered rope.
struct FClimbRope::FDrawBuffers
{
	TArray<FVector> Path;
	FClimbMesh Mesh;
};

void FClimbRope::Initialize(AActor* Owner, UMaterialInterface* Hardware, UMaterialInterface* Sheath, UMaterialInterface* BelaySurface)
{
	Line.Initialize(Owner, Sheath);
	Knot.Initialize(Owner, Sheath);
	Tube.Initialize(Owner, Hardware);
	FixedGear.Initialize(Owner, BelaySurface);
	StationOwner = Owner;
	StationMaterial = BelaySurface;
	FRappelDevice::Build(Tube);
	DrawBuffers = MakePimpl<FDrawBuffers>();
	BuildKnot(DrawBuffers->Mesh);
	DrawBuffers->Mesh.Upload(*Knot.Mesh.Get());
}

void FClimbRope::Draw(const FTransform& Belt, const AClimbingCrag& Wall, Protection::FRack& Rack, float Dt)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(Climb_RopeMesh);
	const bool bRender = Line.Mesh.IsValid();
	const bool bPulled = !IsTopRope() && Rack.Pieces.ContainsByPredicate([](const auto& Piece)
	{
		return Piece.Location == Protection::ELocation::OnRope;
	});
	if (!bRender && !bPulled) return;
	const FVector Eye = Belt.GetLocation();
	if (bRender)
	{
		Knot.Mesh->SetVisibility(!Device.bMounted);
		if (!Device.bMounted) Knot.Mesh->SetWorldTransform(Belt);
	}
	const FVector Exit = Belt.TransformPosition(Tie(FVector::ZeroVector) + TailOffset);
	const double Clearance = Device.bMounted ? 0. : FMath::Clamp((Wall.RockFront(Exit) - Exit.X - RopeRadius - .1)
		/ FMath::Max(.1, Belt.GetUnitAxis(EAxis::X).X), 0., 10.);
	TArray<FVector> Scratch;
	auto& Path = bRender ? DrawBuffers->Path : Scratch;
	Path.Reset();
	// Only the extra rings introduced by smoothing need a second check.
	// The solver has already cleared the links and owns all the pins.
	auto ClearRing = [&](FVector P)
	{
		P.X = FMath::Min(P.X, Wall.RockFront(P) - .55);
		Path.Add(P);
	};
	if (Device.bMounted && bRender) BrakeStrand(Path, Belt, Wall);
	const int32 LeadRing = Path.Num();
	double PaidCm = 0.;
	const int32 Passes = IsTopRope() ? 1 : Clips.Num();
	for (int32 K = 0; K <= Passes; ++K)
	{
		const FRopeSpan& Span = Spans[IsTopRope() || K == 0 ? K : Clips[K - 1] + 1];
		PaidCm += Span.Rest;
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
			}
		}
		Path.Add(Nodes[0].P);
		for (int32 J = 1; J < Nodes.Num(); ++J)
		{
			const FVector A = Nodes[J - 1].P, B = Nodes[J].P;
			const bool bAtKnot = K == 0 && J == 1 && !Device.bMounted;
			const int32 Detail = bAtKnot ? 12 : FVector::DistSquared(Eye, A) < 165. * 165. ? 6 : 1;
			// Interpolation must not bow the rope through a finger when
			// both ends of a lifted loop hang on the same side of the hand.
			const bool bInPalm = Span.PalmLinks.Contains(J - 1);
			FVector TA = bInPalm ? B - A : Detail == 1 ? FVector::ZeroVector : RopeTangent(Nodes, J - 1);
			if (bAtKnot && !bInPalm)
			{
				// Leave the knot alongside its tail before bending under load.
				const double Run = FMath::Clamp(Clearance * 5., 5., 16.);
				TA = Belt.GetUnitAxis(EAxis::X) * FMath::Min(Run, 2. * (B - A).Size());
			}
			const FVector TB = bInPalm ? B - A : Detail == 1 ? FVector::ZeroVector : RopeTangent(Nodes, J);
			for (int32 L = 1; L < Detail; ++L)
			{
				const double T = double(L) / Detail;
				if (bInPalm) Path.Add(FMath::Lerp(A, B, T));
				else ClearRing(FMath::CubicInterp(A, TA, B, TB, T));
			}
			Path.Add(B);
		}
		// The first span includes the rounded exit from the knot and any
		// hand-held bight. Loose draws follow it without pinning the rope.
		if (K == 0 && bPulled)
		{
			Rack.SlideOnRope(MakeConstArrayView(Path).RightChop(LeadRing), Belt.GetRotation(), Dt);
			if (!bRender) return;
		}
	}
	if (Belay == INDEX_NONE)
	{
		Mat.Update(Wall, Path.Last(), PaidCm);
		Mat.Join(Path);
	}
	else
	{
		Mat.Hide();
		// Finish the wrap and flake the reserve beside the stance. This
		// unloaded end is outside the simulated, grippable lead.
		const FVector Bar = Path.Last();
		Path.Add(Bar + FVector(-.58, .12, -.12));
		Path.Add(Bar + FVector(-1.02, .22, -.6));
		Path.Add(Bar + FVector(-1.32, .4, -1.36));
		const FVector Foot = Wall.StandingBase(Belay) + FVector(17., 25., 4.8);
		const FVector Start = Path.Last();
		for (int32 J = 1; J <= 10; ++J)
			ClearRing(FMath::CubicInterp(Start, FVector(-6., 14., -105.), Foot, FVector(-6., 36., -4.), J * .1));
		for (int32 J = 1; J <= 72; ++J)
		{
			const double A = J * UE_DOUBLE_PI / 12.;
			const double T = J / 72.;
			ClearRing(Foot + FVector((10. + 2. * T) * (FMath::Cos(A) - 1.) - 3. * T,
				(15. + 2. * T) * FMath::Sin(A) + 2. * T, -3.4 * T));
		}
	}
	// The textured seam adds one vertex per ring. Six near samples
	// replace nine since tracer detail no longer needs extra geometry.
	auto& Mesh = DrawBuffers->Mesh;
	Mesh.Reset();
	if (Device.bMounted)
	{
		RappelTube(Mesh, Path, Belt, LeadRing);
	}
	else
	{
		auto Tail = FreeTail(Belt, Clearance);
		for (int32 I = 1; I < Tail.Num(); ++I)
			Tail[I].X = FMath::Min(Tail[I].X, Wall.RockFront(Tail[I]) - .55);
		const FProcMeshSection& TieIn = *Knot.Mesh->GetProcMeshSection(0);
		JoinStrand(Mesh, Path, Belt, TieIn, false);
		JoinStrand(Mesh, Tail, Belt, TieIn, true);
	}
	const int32 Tape = 2 * (RopeSides + 1);
	const int32 First = Device.bMounted ? 0 : Mesh.P.Num() - Tape;
	for (int32 I = First; I < First + Tape; ++I)
		Mesh.Colors[I] = FColor(26, 34, 45);
	Mesh.Upload(*Line.Mesh.Get());
	Line.Mesh->SetVisibility(true);
}

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClimbBrakeStrandTest, "TradDadVR.Climbing.Rope.BrakeStrand",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FClimbBrakeStrandTest::RunTest(const FString& Parameters)
{
	AClimbingCrag* Wall = nullptr;
	for (const auto& Context : GEngine->GetWorldContexts())
	{
		if (Context.WorldType != EWorldType::Game || !Context.World()) continue;
		TActorIterator<AClimbingCrag> It(Context.World());
		if (It) { Wall = *It; break; }
	}
	if (!TestNotNull(TEXT("In game wall"), Wall)) return false;
	const EClimbLevel Original = Wall->GetClimbLevel();
	ON_SCOPE_EXIT { Wall->SetClimbLevel(Original); };
	FClimbRope Rope;
	Rope.Device.bMounted = true;
	auto Check = [&](const FTransform& Belt, bool bShelf)
	{
		Wall->UpdateDetail(Belt.GetLocation().Z);
		TArray<FVector> Path;
		BrakeStrand(Path, Belt, *Wall);
		const int32 Lead = Path.Num();
		Path.Add(Rope.LeadStart(Belt.GetLocation(), Belt.GetRotation()));
		Path.Add(Path.Last() + FVector::UpVector * 10.);
		FClimbMesh Mesh;
		RappelTube(Mesh, Path, Belt, Lead);
		TestTrue(TEXT("At most 64 brake rings even at the summit"),
			Mesh.P.Num() <= 66 * (RopeSides + 1));
		auto Centre = [&](int32 Ring)
		{
			const int32 I = Ring * (RopeSides + 1);
			return .5 * (Mesh.P[I] + Mesh.P[I + RopeSides / 2]);
		};
		const FVector Foot = Centre(0);
		TestTrue(TEXT("The taped end meets the local ground and stays short"),
			FMath::Abs(Foot.Z - Wall->GroundHeight(Foot)) < .01 &&
			FMath::IsNearlyEqual(FVector::Dist(Foot, Centre(1)), 2., .01));
		const FTransform Frame = FRappelDevice::Mount() * Belt;
		TestTrue(TEXT("The sheath follows both ports and the tilted locking bar"),
			Centre(Lead - 6).Equals(Frame.TransformPosition({-1.1, -.96, 1.5}), .001) &&
			Centre(Lead - 3).Equals(Frame.TransformPosition({0., -.96, -3.68}), .001) &&
			Centre(Lead).Equals(Frame.TransformPosition(FRappelDevice::Outlet), .001));
		TestTrue(TEXT("Braid coordinates remain local to the device"), Mesh.UV[Lead * (RopeSides + 1)].Y == 0.);
		if (!bShelf)
		{
			TestTrue(TEXT("The free end spans the entire mountain"), Centre(Lead).Z - Foot.Z > 89000.);
			return;
		}
		const FVector Top = Centre(Lead - 14);
		double At;
		TestTrue(TEXT("A plumb drop would pass through the projecting shelf"),
			Wall->RopeIntrusion(Top, FVector(Top.X, Top.Y, Foot.Z), At) > 5.);
		double Overlap = 0.;
		for (int32 I = 1; I <= Lead - 14; ++I)
		{
			const FVector A = Centre(I - 1), B = Centre(I);
			Overlap = FMath::Max(Overlap, Wall->RopeIntrusion(A, B, At));
			if (I > 1)
			{
				const FVector In = (A - Centre(I - 2)).GetSafeNormal();
				TestTrue(TEXT("The strand rounds the lip without a kink"), (In | (B - A).GetSafeNormal()) > .5);
			}
		}
		TestTrue(FString::Printf(TEXT("Brake strand clears the lip, overlap %.3f cm"), Overlap), Overlap < .1);
	};
	Wall->SetClimbLevel(EClimbLevel::Hallinden);
	const FVector Base = Wall->StandingBase(ClimbLedges::CornerStation);
	Check(FTransform(Base + FVector(-38., 28., 163.)), true);
	Wall->SetClimbLevel(EClimbLevel::ElCapitan);
	Check(FTransform(FRotator(0., 20., 0.), FVector(188., 36., ElCap::Height + 80.)), false);
	return true;
}

// Trace each strand independently from the free ends towards the eye.
// Number crossings by first encounter in the belt's top view. Each is
// seen twice, once from underneath (-) and once from above (+).
static bool HasFigureEightCrossings(TConstArrayView<FVector> Path, bool bRetraced)
{
	const int32 End = Path.Num()-1;
	auto Point = [&](int32 I) { return Path[bRetraced ? Path.Num() - 1 - I : I]; };
	struct FPass { double Along; int32 Crossing; };
	TArray<FPass> Passes;
	for (int32 I = 0; I < End; ++I)
	{
		const FVector A = Point(I), U = Point(I + 1) - A;
		for (int32 J = I + 2; J < End; ++J)
		{
			const FVector B = Point(J), V = Point(J + 1) - B;
			const double Det = (U ^ V).Z;
			if (FMath::IsNearlyZero(Det)) continue;
			const double T = ((B - A) ^ V).Z / Det;
			const double S = ((B - A) ^ U).Z / Det;
			if (T < 0. || T >= 1. || S < 0. || S >= 1.) continue;
			const double Height = A.Z + T * U.Z - B.Z - S * V.Z;
			const int32 Key = (Passes.Num() / 2 + 1) * (Height > 0. ? 1 : -1);
			Passes.Add({I + T, Key});
			Passes.Add({J + S, -Key});
		}
	}
	Passes.Sort([](const FPass& A, const FPass& B) { return A.Along < B.Along; });
	constexpr int32 FigureEight[] = {-1, 2, -3, 4, -2, 1, -4, 3};
	if (Passes.Num() != UE_ARRAY_COUNT(FigureEight)) return false;
	for (int32 I = 0; I < Passes.Num(); ++I)
		if (Passes[I].Crossing != FigureEight[I]) return false;
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClimbTieInTest, "TradDadVR.Climbing.Rope.TieIn",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FClimbTieInTest::RunTest(const FString& Parameters)
{
	const TArray<FVector> Path = TiePath();
	TestTrue(TEXT("No gap to the moving lead"), Path[0].Equals(FClimbRope::Tie(FVector::ZeroVector)));
	const int32 Half = Path.Num()/2 + 1;
	TestTrue(TEXT("Standing part traces a figure eight"), HasFigureEightCrossings(MakeArrayView(Path).Left(Half), false));
	TestTrue(TEXT("Tail retraces all four crossings"), HasFigureEightCrossings(MakeArrayView(Path).Right(Half), true));
	const auto Stopper = FRopeMat::Stopper();
	TestTrue(TEXT("The loose end has a single figure-eight stopper"), HasFigureEightCrossings(Stopper, false));
	for (double Room : {1.25, 4., 10.})
	{
		const auto Tail = FreeTail(FTransform::Identity, Room);
		TestTrue(TEXT("Tail is continuous with the knot"), Tail[0].Equals(Path.Last()));
		for (int32 J = 1; J < Tail.Num(); ++J)
		{
			const FVector Delta = Tail[J] - Tail[J - 1];
			if (Delta.X < 0. || Delta.Z > 0. || Tail[J].X > Tail[0].X + Room + .001)
				return TestTrue(TEXT("Plain tail drapes without looping back or passing through the face"), false);
		}
	}
	int32 Eye = INDEX_NONE;
	double Closest = TNumericLimits<double>::Max();
	for (int32 I = 1; I < Path.Num(); ++I)
	{
		// Count passages through the opening in the upright webbing.
		const FVector& P = Path[I];
		if (P.X > 6.5 && P.X < 9.2 && P.Z < -55. && P.Z > -58. && (P.Y > 0.) != (Path[I - 1].Y > 0.))
		{
			TestEqual(TEXT("Only one pass through the harness"), Eye, INDEX_NONE);
			Eye = I;
		}
	}
	// Allow a little compression where two loaded strands meet.
	for (const auto* Knot : {&Path, &Stopper})
	{
		for (int32 I = 1; I < Knot->Num(); ++I)
		{
			double Arc = 0.;
			for (int32 J = I - 1; J >= 0; --J)
			{
				Arc += FVector::Distance((*Knot)[J], (*Knot)[J+1]);
				if (Arc > 2.8 * RopeRadius) Closest = FMath::Min(Closest, FVector::DistSquared((*Knot)[I], (*Knot)[J]));
			}
		}
	}
	TestTrue(TEXT("Wraps cannot cut through one another"), Closest > FMath::Square(1.9 * RopeRadius));
	if (!TestTrue(TEXT("Single eye between paired strands"), Eye > 0 && 2 * Eye == Path.Num() - 1)) return false;
	for (int32 I = 0; I < Eye && Path[I].X > 11.5; ++I)
	{
		if (FVector::Distance(Path[I], Path[2 * Eye - I]) > 3. * RopeRadius)
			return TestTrue(TEXT("Return strand stays beside the original turns"), false);
	}
	return true;
}
#endif
