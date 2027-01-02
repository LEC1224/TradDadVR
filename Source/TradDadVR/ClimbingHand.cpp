#include "ClimbingHand.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"

#include "ClimbCrack.h"
#include "ClimbingCrag.h"
#include "FingerIK.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#endif

namespace ClimbingHands
{
// All measurements and joint coordinates are in centimetres in the right palm's frame.
const FLinearColor Skin(.416f, .185f, .114f);
const FLinearColor Knuckle(.365f, .118f, .081f);
const FLinearColor Chalk(.79f, .758f, .69f);
const FLinearColor Nail(.69f, .447f, .39f);
const FLinearColor Rib(.065f, .105f, .118f);

// Soft tissue spreads slightly under compression. Use the same envelope
// to test contact and to resolve the rendered skin against the walls.
constexpr double SkinClearance = .01;

double CompressedY(double Y, const FVector2D& Edges, double Spread)
{
	const double Across = FMath::Clamp((2. * Y - Edges.X - Edges.Y) / (Edges.Y - Edges.X), -1., 1.);
	return Y + Spread * Across;
}

// Choose the crack once at the palm. Both the pressure probe and the skin
// use its world-space walls for every joint and vertex of the hand.
struct FHandPlacement
{
	const FTransform& Frame;
	const FClimbCrack& Crack;

	FHandPlacement(const FTransform& Palm, EClimbLevel Level = EClimbLevel::Hallinden, const FClimbCrack* Cross = nullptr)
		: Frame(Palm), Crack(Cross ? *Cross : FClimbCrack::NearestAt(Palm.GetLocation(), Level)) {}
};

struct FHandSurface
{
	static constexpr int32 PalmSides = 32, DigitSides = 16;
	TArray<FVector> Positions;
	TArray<FColor> Colors;
	TArray<int32> Indices;
	FVector SortedView = FVector::ZeroVector;
	// Grip marks and stamina columns use the same vertices in every pose.
	TArray<int32> Marks[5], Columns[5];
	bool bReuseTopology = false;
	bool bResting = false;
	// Start of each digit in anatomical order, from index through pinky, then thumb.
	int32 DigitStart[5] = {};
	bool bFirstRing = true;
	const bool bProbe;

	explicit FHandSurface(bool bProbeOnly = false) : bProbe(bProbeOnly)
	{
		// 20 palm sections, 20 grip stripes and four stamina rings.
		constexpr int32 DigitVertices = 5 * 16 * DigitSides;
		constexpr int32 Vertices = 44 * PalmSides + DigitVertices;
		Positions.Reserve(bProbe ? DigitVertices / 2 : Vertices);
		if (bProbe) return;
		Colors.Reserve(Vertices);
		// Each of the six capped strips has two triangles per vertex minus four.
		Indices.Reserve(6 * Vertices - 12 * 6);
	}

	void Vertex(const FVector& Position, const FLinearColor& Color)
	{
		Positions.Add(Position);
		Colors.Add(Color.QuantizeRound());
	}

	void ResetPose()
	{
		Positions.Reset();
		Colors.Reset();
		bReuseTopology = true;
	}

	void PaintCuff(int32 Bars, float Stamina)
	{
		const FLinearColor StrengthInk = Bars <= 1 ? FLinearColor(.98f, .075f, .012f)
			: Bars == 2 ? FLinearColor(.95f, .39f, .08f) : FLinearColor(.52f, .81f, .72f);
		const FLinearColor StaminaInk = bResting ? FLinearColor(.025f, 1.f, .43f) :
			Stamina <= .2f ? FLinearColor(1.f, .32f, .025f) : FLinearColor(.07f, .52f, 1.f);
		for (int32 I = 0; I < 5; ++I)
		{
			const FColor StrengthColor = (I < Bars ? StrengthInk : Rib).QuantizeRound();
			const float Fill = FMath::Clamp(5.f * Stamina - I, 0.f, 1.f);
			const FColor StaminaColor = FMath::Lerp(Rib, StaminaInk, Fill).QuantizeRound();
			for (int32 Index : Marks[I]) Colors[Index] = StrengthColor;
			for (int32 Index : Columns[I]) Colors[Index] = StaminaColor;
		}
	}

	// The rendered skin and the contact probe share the same ring directions.
	template<int32 Sides>
	static const TStaticArray<FVector2f, Sides>& RingDirections()
	{
		static const auto Directions = []
		{
			TStaticArray<FVector2f, Sides> Result;
			for (int32 I = 0; I < Sides; ++I)
				FMath::SinCos(&Result[I].Y, &Result[I].X, (2.f * UE_PI * I) / Sides);
			return Result;
		}();
		return Directions;
	}

	// Each finger is a single continuous surface through all three joints.
	template<int32 Sides, typename FSample>
	void Ring(FSample Sample)
	{
		const int32 Base = Positions.Num();
		const auto& Directions = RingDirections<Sides>();
		for (int32 I = 0; I < Sides; I += (bProbe ? 2 : 1))
		{
			Sample(Directions[I].X, Directions[I].Y);
			if (bProbe || bReuseTopology) continue;
			const int32 A = Base + I;
			const int32 B = Base + (I + 1) % Sides;
			if (!bFirstRing)
			{
				Indices.Append({A - Sides, A, B, A - Sides, B, B - Sides});
			}
			else if (I > 0 && I < Sides - 1)
			{
				Indices.Append({Base, A, B});
			}
		}
		bFirstRing = false;
	}

	template<int32 Sides>
	void EndStrip()
	{
		if (bProbe || bReuseTopology) return;
		const int32 Base = Positions.Num() - Sides;
		for (int32 I = 1; I < Sides - 1; ++I)
		{
			Indices.Append({Base, Base + I + 1, Base + I});
		}
		bFirstRing = true;
	}

	void Mirror()
	{
		for (FVector& P : Positions)
		{
			P.Y = -P.Y;
		}
		if (bReuseTopology) return;
		for (int32 I = 0; I < Indices.Num(); I += 3)
		{
			Swap(Indices[I + 1], Indices[I + 2]);
		}
	}

	// Resolve skin against the two rock faces in world space. This never
	// translates or rotates the hand, even in an off-centre placement.
	void Conform(const FHandPlacement& Placement, const FClimbContact& Hit, EClimbGrip Grip)
	{
		const FTransform& PalmWorld = Placement.Frame;
		const FClimbCrack& Crack = Placement.Crack;
		const bool bFinger = Grip == EClimbGrip::FingerJam;
		int32 DigitIndex = -1;
		for (int32 I = 0; I < Positions.Num(); ++I)
		{
			if (DigitIndex < 4 && I == DigitStart[DigitIndex + 1]) ++DigitIndex;
			FVector P = PalmWorld.TransformPosition(Positions[I]);
			if (Grip == EClimbGrip::Sloper || Grip == EClimbGrip::Free)
			{
				const double Inside = (Hit.Point - P) | Hit.Normal;
				if (Inside <= 0.) continue;
				P += Inside * Hit.Normal;
			}
			else
			{
				if (P.Z < 0. || P.Z >= Crack.Height) continue;
				const double MouthX = Crack.MouthX(P.Z);
				if (P.X < MouthX) continue;
				const FVector2D Edges = Crack.Section(P.X, P.Z);
				const bool bOutside = bFinger && (DigitIndex < 0 || DigitIndex == 4 || Hit.FingerDepth[DigitIndex] <= 0.f);
				if (bOutside || !Crack.IsOpen(P.Z) || Edges.Y - Edges.X <= 2. * SkinClearance)
				{
					P.X = MouthX - SkinClearance;
				}
				else
				{
					const double Spread = bFinger ? .12 * Hit.FingerLock : .22;
					P.Y = FMath::Clamp(CompressedY(P.Y, Edges, Spread), Edges.X + SkinClearance, Edges.Y - SkinClearance);
					P.X = FMath::Min(P.X, MouthX + Crack.DepthAt(P.Z) - SkinClearance);
				}
			}
			Positions[I] = PalmWorld.InverseTransformPosition(P);
		}
	}

	// The near-wall guide and pointer both bypass depth testing. Draw the
	// far side first so curled fingers don't show through the knuckles.
	void SortOverlay(UProceduralMeshComponent& Component, const FVector& View)
	{
		// The pointing pose is rigid. Reuse this order for small wrist turns.
		if ((SortedView | View) > .96) return;
		SortedView = View;
		struct FFace { double Depth; int32 First; };
		TArray<FFace> Faces;
		Faces.Reserve(Indices.Num() / 3);
		for (int32 I = 0; I < Indices.Num(); I += 3)
		{
			const FVector Sum = Positions[Indices[I]] + Positions[Indices[I+1]] + Positions[Indices[I+2]];
			Faces.Add({Sum | View, I});
		}
		Faces.Sort([](const FFace& A, const FFace& B) { return A.Depth < B.Depth; });
		auto& Order = Component.GetProcMeshSection(0)->ProcIndexBuffer;
		int32 Out = 0;
		for (const auto& Face : Faces)
			for (int32 I = 0; I < 3; ++I) Order[Out++] = Indices[Face.First + I];
		Component.MarkRenderStateDirty();
	}

	void Upload(UProceduralMeshComponent& Component)
	{
		TArray<FVector> Normals;
		Normals.SetNumZeroed(Positions.Num());
		for (int32 I = 0; I < Indices.Num(); I += 3)
		{
			const int32 A = Indices[I], B = Indices[I + 1], C = Indices[I + 2];
			const FVector Normal = ((Positions[C] - Positions[A]) ^ (Positions[B] - Positions[A])).GetSafeNormal();
			Normals[A] += Normal;
			Normals[B] += Normal;
			Normals[C] += Normal;
		}
		TArray<FProcMeshTangent> Tangents;
		Tangents.Reserve(Normals.Num());
		for (FVector& Normal : Normals)
		{
			Normal = Normal.GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector);
			const FVector Reference = FMath::Abs(Normal.Z) < .95 ? FVector::UpVector : FVector::RightVector;
			Tangents.Emplace((Reference ^ Normal).GetSafeNormal(), false);
		}
		if (Component.GetNumSections() == 0)
		{
			// Project in the relaxed pose once so the chalk and fabric move with the fingers.
			TArray<FVector2D> UVs;
			UVs.Reserve(Positions.Num());
			for (const FVector& P : Positions)
			{
				UVs.Emplace((P.X + .31 * P.Z) / 18., (P.Y - .46 * P.Z) / 18.);
			}
			Component.CreateMeshSection(0, Positions, Indices, Normals, UVs, Colors, Tangents, false);
		}
		else
		{
			Component.UpdateMeshSection(0, Positions, Normals, {}, Colors, Tangents);
		}
	}
};

struct FDigit
{
	FVector Base;
	FVector Lengths;
	float Radius;
	float Spread;
	FVector RestAngles;
};

// The shorter fingers leave more space between the fingertip and the wall.
const FDigit Fingers[] = {
	{{4.00, -2.83, .08}, {3.65, 2.35, 2.05}, .98f, -7, {7, 23, 33}},
	{{4.25,  -.87, .18}, {3.97, 2.55, 2.17}, 1.0f, -2, {12, 32, 46}},
	{{3.97,  1.04, .10}, {3.66, 2.38, 2.08}, .95f,  4, {17, 43, 61}},
	{{3.42,  2.75,-.08}, {2.95, 1.93, 1.81}, .82f, 10, {21, 53, 72}}
};

void Palm(FHandSurface& Surface, float Curl, const FQuat& WristBend, float GripStrength, float Stamina)
{
	// Flared forearm, fitted cuff, wrist, heel, metacarpals and finger web.
	struct FSection
	{
		float X, Width, Height, CenterY, CenterZ;
		FLinearColor Color;
	};
	const FLinearColor Sleeve(.036f, .066f, .081f);
	const FSection Sections[] = {
		{-17.5f, 3.11f, 2.37f, .15f, -.3f, Sleeve * .29f},
		{-17.3f, 3.64f, 2.82f, .15f, -.3f, Sleeve * .7f},
		{-14.8f, 3.42f, 2.58f, .15f, -.3f, Sleeve},
		{-13.8f, 3.54f, 2.63f, .15f, -.3f, Rib},
		{-13.2f, 3.27f, 2.40f, .15f, -.3f, Sleeve},
		{-10.8f, 3.20f, 2.34f, .05f, -.2f, Rib},
		{-10.5f, 3.04f, 2.20f, .05f, -.2f, Sleeve},
		{ -8.7f, 2.98f, 2.19f, 0, -.10f, Rib},
		{ -8.5f, 2.91f, 2.16f, 0, -.10f, Sleeve},
		{ -8.4f, 2.72f, 1.94f, 0, -.10f, Skin * .68f},
		{ -6.2f, 2.55f, 1.77f, 0, -.07f, Skin},
		{ -5.3f, 2.70f, 1.83f, 0, -.06f, Skin},
		{ -4.7f, 2.79f, 1.68f, 0, -.09f, Skin * .92f},
		{ -3.1f, 3.29f, 1.71f, -.22f, -.18f, Skin},
		{ -1.4f, 3.72f, 1.64f, -.29f, -.12f, Skin},
		{   .8f, 3.83f, 1.45f, -.16f, 0, Skin},
		{  2.6f, 3.84f, 1.26f, -.08f, .03f, Skin},
		{  3.7f, 3.76f, 1.06f, -.10f, .03f, Knuckle},
		{  4.5f, 3.64f,  .69f, -.12f, 0, Skin},
		{  4.9f, 3.42f,  .32f, -.15f, -.04f, Skin * .82f}
	};
	for (const FSection& S : Sections)
	{
		// Blend the bend across the wrist while keeping the hand and sleeve rigid.
		const FVector Wrist(-FClimbingHand::WristToPalmCm, 0., 0.);
		const FQuat Bend = FQuat::Slerp(FQuat::Identity, WristBend, FMath::SmoothStep(2.5f, 7.5f, -S.X));
		if (S.X == -10.8f)
		{
			// Five woven marks on each cuff show the remaining grip on that side.
			// Keep the spacing fixed so the mesh topology survives a colour change.
			for (int32 Mark = 0; Mark < 5; ++Mark)
			{
				for (float Edge : {0.f, .18f, .72f, .9f})
				{
					const float T = (Mark + Edge) / 5.f;
					Surface.Ring<FHandSurface::PalmSides>([&](float Y, float Z)
					{
						const FVector Point(-13.2f + T * 2.4f, (3.27f - T * .07f) * Y + .15f - T * .1f,
							(2.40f - T * .06f) * Z - .3f + T * .1f);
						const bool bStripe = (FMath::Abs(Y) <= .57f || FMath::Abs(Z) < .38f)
							&& Edge > 0.f && Edge < .9f;
						if (!Surface.bReuseTopology && bStripe) Surface.Marks[Mark].Add(Surface.Positions.Num());
						Surface.Vertex(Wrist + Bend.RotateVector(Point - Wrist), Sleeve * .55f);
					});
				}
			}
		}
		if (S.X == -8.7f)
		{
			// A single blue strip nearer the fingers, repeated on each face
			// of the cuff so it stays visible through a turn into a hand jam.
			for (float T : {.1f, .22f, .73f, .85f})
			{
				int32 Index = 0;
				Surface.Ring<FHandSurface::PalmSides>([&](float Y, float Z)
				{
					const FVector P(-10.5f + 1.8f * T, (3.04f - .06f * T) * Y + .05f * (1.f - T),
						(2.2f - .01f * T) * Z - .2f + .1f * T);
					const int32 Column = (Index++ + 4) % 8 - 2;
					const bool bTrack = T > .1f && T < .85f && Column >= 0 && Column < 5;
					if (!Surface.bReuseTopology && bTrack) Surface.Columns[Column].Add(Surface.Positions.Num());
					Surface.Vertex(Wrist + Bend.RotateVector(P - Wrist), Sleeve * .35f);
				});
			}
		}
		Surface.Ring<FHandSurface::PalmSides>([&](float Y, float Z)
		{
			const float Flat = FMath::Clamp((S.X + 6.f) / 5.f, 0.f, 1.f);
			const float Across = S.Width * Y * (1.f + Flat * .23f * Z * Z) + S.CenterY;
			float Depth = S.CenterZ + S.Height * Z * (1.f + Flat * .35f * Y * Y);
			// A shallow hollow on the palm, four slightly raised dorsal tendons.
			if (Z < 0.f)
			{
				Depth += .35f * Flat * FMath::Max(0.f, 1.f - FMath::Square(Across * .46f));
			}
			else
			{
				for (const FDigit& Finger : Fingers)
				{
					const float Offset = Across - Finger.Base.Y * (.64f + .36f * Flat);
					Depth += .14f * Flat * FMath::Max(0.f, 1.f - FMath::Square(Offset * 1.55f));
				}
			}
			const float Speckle = FMath::PerlinNoise2D({S.X * .47, Across * .62});
			const float Streak = FMath::SmoothStep(.1f, .61f, Speckle);
			const float Dust = Flat * (.025f + .31f * FMath::Max(-Z, 0.f) + .13f * Streak);
			const float Shade = 1.f + .14f * Speckle - .09f * FMath::Square(Y);
			// Pull the web in as the knuckles bend so it stays between the fingers.
			const float WebFold = FMath::Max(0.f, S.X - 3.25f) * Curl;
			const float EndSlope = FMath::Max(0.f, S.X - 2.f) * (.065f * Y + .17f * Y * Y);
			const FVector Position(S.X - EndSlope - .68f * WebFold, Across, Depth - .17f * WebFold);
			Surface.Vertex(Wrist + Bend.RotateVector(Position - Wrist), FMath::Lerp(S.Color, Chalk, Dust) * Shade);
		});
	}
	Surface.EndStrip<FHandSurface::PalmSides>();
	Surface.PaintCuff(FMath::CeilToInt(GripStrength * 5.f), Stamina);
}

constexpr float PadHeight = .67f;

// Sweep a tapered profile along the joint chain. The cross sections bisect
// the bends at each joint, including the thumb's rotated plane of flexion.
void Digit(FHandSurface& Surface, const FVector& Base, const FVector& First, const FVector& Second,
	const FVector& Tip, const FVector& Back, float Radius, bool bThumb)
{
	const FVector A = (First - Base).GetSafeNormal();
	const FVector B = (Second - First).GetSafeNormal();
	const FVector C = (Tip - Second).GetSafeNormal();
	const FVector Side = (Back ^ C).GetSafeNormal();
	auto Slice = [&](FVector Center, FVector Axis, float Width, float Height, FLinearColor Tone,
		float Powder, float NailCoverage = 0.f, bool bNailEdge = false)
	{
		const FVector Top = (Axis ^ Side).GetSafeNormal();
		const FVector Right = (Top ^ Axis).GetSafeNormal();
		Surface.Ring<FHandSurface::DigitSides>([&](float Y, float Z)
		{
			const FVector Cross = Right * (Y * Width) + Top * (Z * Height);
			if (Surface.bProbe)
			{
				Surface.Positions.Add(Center + Cross * Radius);
				return;
			}
			const float Dust = Powder * (.43f + .51f * FMath::Max(0.f, -Z) + .11f * Y);
			FLinearColor Pigment = FMath::Lerp(Tone, Chalk, Dust);
			if (NailCoverage > 0.f && Z > .9f)
			{
				Pigment = bNailEdge ? FMath::Lerp(Nail, Chalk, .7f) : FMath::Lerp(Pigment, Nail, NailCoverage);
			}
			Surface.Vertex(Center + Cross * Radius, Pigment);
		});
	};

	const FVector RootAxis = (A + FVector::ForwardVector).GetSafeNormal();
	const FVector Root = bThumb ? Base + FVector(-1.2, .92, .4) : Base - FVector::ForwardVector * Radius;
	Slice(Root, FVector::ForwardVector, bThumb ? .51f : .85f, bThumb ? .5f : .84f, Skin, .1f);
	Slice(Base, RootAxis, bThumb ? .94f : 1.04f, bThumb ? .91f : 1.18f, Knuckle, .20f);
	Slice(Base + A * (.67f * Radius), (A + .25 * FVector::ForwardVector).GetSafeNormal(),
		bThumb ? 1.12f : .98f, 1.06f, Knuckle, .19f);
	Slice(Base + A * (1.24f * Radius), A, bThumb ? 1.22f : .91f, .94f, Skin, .18f);
	Slice(First - A * (.95f * Radius), A, bThumb ? 1.09f : .88f, .88f, Skin, .24f);
	Slice(First, (A + B).GetSafeNormal(), .98f, .98f, Knuckle, .26f);
	Slice(First + B * (.87f * Radius), B, .84f, .82f, Skin, .31f);
	Slice(Second - B * (.74f * Radius), B, .79f, .77f, Skin, .39f);
	Slice(Second, (B + C).GetSafeNormal(), .84f, .79f, Knuckle, .44f);
	Slice(FMath::Lerp(Second, Tip, .17), C, .78f, .74f, Skin, .48f);
	Slice(FMath::Lerp(Second, Tip, .26), C, .79f, .77f, Skin, .53f, .78f);
	Slice(FMath::Lerp(Second, Tip, .55), C, .76f, .76f, Skin, .59f, 1.f);
	Slice(FMath::Lerp(Second, Tip, FClimbingHand::PadFraction), C, .70f, PadHeight, Skin, .67f, 1.f);
	Slice(FMath::Lerp(Second, Tip, .83), C, .63f, .59f, Skin, .7f, 1.f, true);
	Slice(FMath::Lerp(Second, Tip, .94), C, .44f, .39f, Skin, .74f);
	Slice(Tip, C, .19f, .17f, Skin, .79f);
	Surface.EndStrip<FHandSurface::DigitSides>();
}

// The same digit dimensions are used to find contacts and to render them.
FVector Mirror(FVector P, bool bLeft)
{
	if (bLeft) P.Y *= -1.;
	return P;
}

FClimbDigit Curl(const FDigit& Finger, FVector Angles, double Splay)
{
	auto Axis = [Splay](double Angle) { return FRotator(-Angle, Splay, 0.).Vector(); };
	FClimbDigit D;
	D.First = Axis(Angles.X) * Finger.Lengths.X;
	D.Second = D.First + Axis(Angles.Y) * Finger.Lengths.Y;
	D.Tip = D.Second + Axis(Angles.Z) * Finger.Lengths.Z;
	D.Back = FRotator(90. - Angles.Z, Splay, 0.).Vector();
	return D;
}

// Distance across the slot in the direction of the back of this hand.
double FaceDistance(const FHandPlacement& Placement, const FVector& P, bool bDorsal)
{
	const FVector2D Edges = Placement.Crack.Section(P.X, P.Z);
	const FVector Back = Placement.Frame.GetUnitAxis(EAxis::Z);
	const double Y = (Back.Y - Back.X * Placement.Crack.CornerSlope(P.Z)) * (bDorsal ? 1. : -1.);
	return (Y > 0. ? Edges.Y - P.Y : P.Y - Edges.X) / FMath::Max(.5, FMath::Abs(Y));
}

FClimbDigit PoseDigit(int32 I, bool bLeft, const FHandPlacement& Placement, const FClimbContact& Hit, EClimbGrip Grip, double Arch)
{
	const FTransform& Frame = Placement.Frame;
	const FDigit& Finger = Fingers[I];
	if (Grip == EClimbGrip::Point)
	{
		// Local +X follows the tracked index. Tuck the other fingers into the palm.
		return Curl(Finger, I == 0 ? FVector::ZeroVector : FVector(74. + 3. * I, 161. + 3. * I, 220. + 4. * I), 0.);
	}
	if (Grip == EClimbGrip::Rope)
	{
		// Different phalanx lengths close on the same transverse bore.
		// Keep the little finger tucked instead of leaving a trigger gap.
		static const FVector Angles[] = {{88., 184., 238.}, {94., 192., 236.},
			{89., 184., 238.}, {80., 163., 234.}};
		return Curl(Finger, Angles[I], 0.);
	}
	if (Grip == EClimbGrip::Gear)
	{
		// Curl around the wire or stem with the index and middle fingers
		// hooked over the trigger bar.
		return Curl(Finger, FVector(62. + 5. * I, 139. + 5. * I, 203. + 6. * I), 0.);
	}
	if (IsFist(Grip))
	{
		return Curl(Finger, FVector(81 + 2 * I, 169 + 2 * I, 237 + 2 * I), 0.);
	}
	if (Grip == EClimbGrip::HandJam)
	{
		if (!Hit.bLoaded) return Curl(Finger, FVector(3.), .1 * Finger.Spread);

		// Keep the interphalangeal joints straight. Each extended finger
		// pivots only at its knuckle, up to the limit of an open hand.
		const FVector Base = Mirror(Finger.Base, bLeft) + FVector::UpVector * Arch;
		double Lo = 0., Hi = 1.;
		FClimbDigit D;
		for (int32 Step = 0; Step < 7; ++Step)
		{
			const double T = (Lo + Hi) * .5;
			D = Curl(Finger, FVector(36. * T), 0.);
			const FVector Pad = Frame.TransformPosition(Base + Mirror(FMath::Lerp(D.Second, D.Tip, .66), bLeft));
			if (FaceDistance(Placement, Pad, false) > .85 * Finger.Radius) Lo = T;
			else Hi = T;
		}
		return D;
	}
	if (Hit.FingerDepth[I] > 0.f)
	{
		// Hover just above the rock while exploring, then settle the pad
		// onto its measured contact. Inserted fingers stay pinned throughout.
		const FVector Target = Hit.Pads[I] + (Hit.bLoaded ? 0. : .45) * Hit.Normal;
		const FVector Goal = Mirror(Frame.InverseTransformPosition(Target), bLeft) - Finger.Base;
		FClimbDigit D;
		if (Grip == EClimbGrip::FingerJam)
		{
			// A lock flexes along the crack. Bending across its width would
			// bury whole joints in one wall when the thumb is inverted.
			const FVector Delta = Frame.TransformVectorNoScale(Mirror(Goal, bLeft));
			FingerIK::Solve(Finger.Lengths, Delta, FVector::ForwardVector, D.First, D.Second, D.Tip, D.Back);
			auto Local = [&](FVector V) { return Mirror(Frame.InverseTransformVectorNoScale(V), bLeft); };
			D.First = Local(D.First);
			D.Second = Local(D.Second);
			D.Tip = Local(D.Tip);
			D.Back = FVector::VectorPlaneProject(FVector::UpVector, (D.Tip - D.Second).GetSafeNormal()).GetSafeNormal();
			return D;
		}
		const FVector Pad = Mirror(Frame.InverseTransformVectorNoScale(Hit.Tangent), bLeft);
		return FClimbingHand::CurlToPad(I, Goal, Pad);
	}
	if (Grip == EClimbGrip::FingerJam)
	{
		// Fingers which cannot pass the mouth fold outside it.
		return Curl(Finger, {73., 138., 173.}, 0.);
	}
	if (Grip == EClimbGrip::Sloper)
	{
		// The heel stays planted while the fingers follow rock rolling
		// back up behind the contact. Keep each phalanx its full length.
		return Curl(Finger, FVector(4., 7., 8.) - FVector(Hit.KnuckleLiftDegrees), Finger.Spread);
	}
	// Keep unused fingers above the lip, clear of the other hand's pads.
	if (Hit.bMatching) return Curl(Finger, {-28., -6., 18.}, 0.);
	return Curl(Finger, Finger.RestAngles, Finger.Spread);
}

const FVector ThumbBase(-3.3, -2.18, -.56);

// Work in the unmirrored hand. Turn around the outside of the index
// before closing across it so the thumb never sweeps through the finger.
FClimbDigit CrimpThumb(const FClimbDigit& Index, double Wrap, bool bMatching)
{
	const FVector Along = Index.First.GetSafeNormal();
	const FVector Across = FVector::RightVector;
	const FVector Above = (Along ^ Across).GetSafeNormal();
	const double T = FMath::SmoothStep(0., 1., Wrap);
	const double Angle = FMath::DegreesToRadians(FMath::Lerp(-24., 82., T));
	const FVector Out = FMath::Sin(Angle) * Above - FMath::Cos(Angle) * Across;
	const FVector Over = FMath::Cos(Angle) * Above + FMath::Sin(Angle) * Across;
	const FVector Centre = Fingers[0].Base + Index.First * FMath::Lerp(.15, .64, T);
	// Rest beneath the palm on a close match. Clear the side of the
	// index before wrapping into a full crimp.
	const double Tuck = bMatching ? 1. - FMath::SmoothStep(0., .45, Wrap) : 0.;
	const FVector Pad = FMath::Lerp(Centre + Out * FMath::Lerp(2.35, 1.68, T), FVector(4., -1.35, -2.05), Tuck);
	// Solve back from the pad. Keep both phalanges at their physical
	// lengths as the base of the thumb pivots up out of the palm.
	const FVector Axis = FMath::Lerp(Along + Over * (1.25 * T) - Out * .32, FVector(.58, .81, 0.), Tuck).GetSafeNormal();
	const FVector Tip = Pad + Axis * (2.8 * (1. - FClimbingHand::PadFraction));
	const FVector Second = Tip - Axis * 2.8;
	const FVector Guide = FMath::Lerp(ThumbBase, Second, .55) - Across * FMath::Lerp(1.35, .22, Tuck);
	const FVector First = Second + (Guide - Second).GetSafeNormal() * 3.15;
	return {First, Second, Tip, FMath::Lerp(Out, -FVector::UpVector, Tuck).GetSafeNormal()};
}

FClimbDigit PoseThumb(EClimbGrip Grip, const FClimbContact& Hit)
{
	if (Grip == EClimbGrip::Point)
		return {{-.32, -3.72, -1.78}, {1.86, -3.62, -3.64}, {3.85, -2.05, -4.25}, {0., -.6, -.8}};
	if (Grip == EClimbGrip::Rope)
		return {{-.38, -3.76, -2.14}, {1.24, -4.01, -4.29}, {3.41, -1.58, -5.06}, {0., -.28, -.96}};
	if (Grip == EClimbGrip::Gear)
		return {{-.38, -3.72, -1.32}, {1.86, -3.54, -3.06}, {3.94, -2.04, -3.48}, {0., -.6, -.8}};
	if (IsFist(Grip))
	{
		// The thumb on a stack lies along the outside of the index instead
		// of crossing the curled fingers. The extra span comes from the thumb.
		const double Stack = Grip == EClimbGrip::ThumbFistStack ? 1. : 0.;
		return {{-.3, -2.46 - 1.65 * Stack, -2.12},
			{1.62, -2.43 - 2.25 * Stack, -5.38 + 2.18 * Stack},
			{3.69, .18 - 4.65 * Stack, -5.12 + 1.65 * Stack}, {0., -.4 - .6 * Stack, -1. + Stack}};
	}
	if (Grip == EClimbGrip::HandJam)
	{
		if (Hit.bLoaded)
		{
			// Oppose across the palm toward the little finger.
			const double Press = FMath::Clamp(.5 * Hit.Width, 1.85, 3.25);
			return {{-.87, -2.12, -1.78}, {.72, -.15, -Press}, {1.38, 2.12, -Press}, {0., .18, -1.}};
		}
		const double Cup = FMath::Clamp(double(Hit.Width) - 3.45, 0., 3.5);
		return {{-.21, -3.4, -1.44}, {1.46, -1.88, -1.54 - Cup}, {2.62, .19, -1.57 - Cup}, {0., -.4, -1.}};
	}
	if (Grip == EClimbGrip::FingerJam)
		return {{-.56, -4.46, -1.86}, {.84, -5.02, -3.84}, {2.30, -4.88, -5.49}, {0., -1., .2}};
	if (Grip == EClimbGrip::Free)
		return {{.1, -4.63, -1.39}, {2.28, -5.78, -2.02}, {4.48, -6.06, -2.51}, {0., -1., .34}};
	if (Hit.bLoaded && Grip != EClimbGrip::Sloper)
		return {{-.06, -4.2, -1.08}, {2.1, -4.76, -2.35}, {3.94, -4.24, -3.64}, {0., -1., -.2}};
	return {{.1, -4.63, -.56}, {2.28, -5.78, -.64}, {4.48, -6.06, -.87}, {0., -1., .34}};
}

// Blend only the joints when changing technique. The wrist always follows
// tracking exactly until locked. Sliding within a technique has no easing.
FClimbDigit Bend(const FClimbDigit& A, const FClimbDigit& B, double T)
{
	auto Rotate = [T](const FVector& From, const FVector& To)
	{
		const FQuat Turn = FQuat::FindBetweenVectors(From, To);
		return FQuat::Slerp(FQuat::Identity, Turn, T).RotateVector(From);
	};
	FClimbDigit Result;
	Result.First = Rotate(A.First, B.First);
	Result.Second = Result.First + Rotate(A.Second - A.First, B.Second - B.First);
	Result.Tip = Result.Second + Rotate(A.Tip - A.Second, B.Tip - B.Second);
	Result.Back = Rotate(A.Back, B.Back);
	return Result;
}

void Shape(FHandSurface& Surface, bool bLeft, const FHandPlacement& Placement, const FClimbContact& Hit, EClimbGrip Grip,
	float GripStrength, FClimbDigit (&Digits)[5], double Blend, float Stamina = 1.f, float ThumbWrap = 0.f)
{
	const FTransform& Frame = Placement.Frame;
	const bool bFist = IsFist(Grip);
	const bool bClosed = bFist || Grip == EClimbGrip::Gear || Grip == EClimbGrip::Rope;
	const float Fold = bClosed ? .92f : Grip == EClimbGrip::Point ? .64f : Grip == EClimbGrip::HandJam ? .25f : .12f;
	const FVector Up = Placement.Crack.LoadsOverLip() ? -FVector::RightVector : FVector::UpVector;
	const FVector Upright = Mirror(Frame.InverseTransformVectorNoScale(Up), bLeft);
	const FVector Arm = Hit.WristAxis.IsNearlyZero() ? FVector::ForwardVector
		: Mirror(Frame.InverseTransformVectorNoScale(Hit.WristAxis), bLeft);
	const FVector Axis = Hit.bTwistOnly ? Arm : FMath::Lerp(Arm, Upright, Hit.FingerLock).GetSafeNormal();
	if (!Surface.bProbe) Palm(Surface, Fold, FQuat::FindBetweenNormals(FVector::ForwardVector, Axis), GripStrength, Stamina);
	double Arch = 0.;
	if (Grip == EClimbGrip::HandJam && Hit.bLoaded)
	{
		const FVector Web = Frame.TransformPosition(FVector(4., 0., 0.));
		Arch = FMath::Clamp(FaceDistance(Placement, Web, true) - .88, 0., 1.95);
		for (FVector& P : Surface.Positions)
			P.Z += Arch * FMath::SmoothStep(-3.2, 3.5, P.X);
	}
	for (int32 I = 0; I < 4; ++I)
	{
		const FDigit& F = Fingers[I];
		FClimbDigit& D = Digits[I];
		const FClimbDigit Goal = PoseDigit(I, bLeft, Placement, Hit, Grip, Arch);
		// The index must match the hit test even on the first frame of a press.
		D = Blend >= 1. || (I == 0 && Grip == EClimbGrip::Point) ? Goal : Bend(D, Goal, Blend);
		Surface.DigitStart[I] = Surface.Positions.Num();
		const FVector Base = F.Base + FVector::UpVector * Arch;
		Digit(Surface, Base, Base + D.First, Base + D.Second, Base + D.Tip,
			D.Back, F.Radius * (bFist ? 1.14f : 1.f), false);
	}
	FClimbDigit& Thumb = Digits[4];
	const bool bCrimp = Hit.bLoaded && (Hit.IsCrimp(Grip) || Hit.bMatching);
	const FClimbDigit Goal = bCrimp ? CrimpThumb(Digits[0], ThumbWrap, Hit.bMatching) : PoseThumb(Grip, Hit);
	if (Blend >= 1.) Thumb = Goal;
	else
	{
		Thumb.First = FMath::Lerp(Thumb.First, Goal.First, Blend);
		Thumb.Second = FMath::Lerp(Thumb.Second, Goal.Second, Blend);
		Thumb.Tip = FMath::Lerp(Thumb.Tip, Goal.Tip, Blend);
		Thumb.Back = FMath::Lerp(Thumb.Back, Goal.Back, Blend);
	}
	Surface.DigitStart[4] = Surface.Positions.Num();
	const FVector Root = bCrimp ? Thumb.First + (ThumbBase - Thumb.First).GetSafeNormal() * 4.25 : ThumbBase;
	Digit(Surface, Root, Thumb.First, Thumb.Second, Thumb.Tip, Thumb.Back, 1.18f, true);
	if (bFist)
	{
		// The knuckles may settle by a few millimetres relative to the
		// planted wrist. Measure the flare where they actually enter.
		const FVector Web = Frame.TransformPosition(FVector(3.8, 0., -.65));
		const FClimbCrack& Crack = Placement.Crack;
		const FVector2D Slot = Crack.Section(FMath::Max(Web.X, Crack.MouthX(Web.Z) + 1.5), Web.Z);
		const double Gap = Slot.Y - Slot.X;
		const double Across = Frame.GetUnitAxis(EAxis::Y).Y * (bLeft ? -1. : 1.);
		const double Settle = FMath::Clamp((.5 * (Slot.X + Slot.Y) - Web.Y) * Across, -.48, .48);
		const bool bStack = Grip == EClimbGrip::ThumbFistStack;
		const double Scale = FMath::Clamp((Gap + .4) / 7.65, .8, bStack ? 1.07 : 1.105);
		const double Bias = Hit.bLoaded ? Settle + .14 + (bStack ? FMath::Clamp(.5 * (Gap - 7.9), 0., .85) : 0.) : 0.;
		for (FVector& P : Surface.Positions)
		{
			P.Y = FMath::Lerp(P.Y, Scale * P.Y + Bias, FMath::SmoothStep(-6., -3., P.X));
		}
	}
	if (bLeft) Surface.Mirror();
	if (Surface.bProbe) return;
	if (IsJam(Grip) || Grip == EClimbGrip::Sloper || (Grip == EClimbGrip::Free && !Hit.Normal.IsNearlyZero()))
		Surface.Conform(Placement, Hit, Grip);
}
}

bool FClimbingHand::HasOpposition(const FTransform& WorldPalm, bool bLeft, EClimbGrip Grip, const FClimbContact& Hit,
	EClimbLevel Level)
{
	using namespace ClimbingHands;
	if (Hit.FingerCount < 2 || !IsJam(Grip)) return false;
	const bool bFinger = Grip == EClimbGrip::FingerJam;
	if (bFinger && Hit.FingerLock < .95f) return false;
	const FTransform Palm = Hit.Cross ? WorldPalm.GetRelativeTransform(Hit.Cross->Frame()) : WorldPalm;
	const FVector Back = Palm.GetUnitAxis(EAxis::Z);
	const FHandPlacement Placement(Palm, Level, Hit.Cross);
	const FClimbCrack& Crack = Placement.Crack;
	const double Z = Palm.GetLocation().Z;
	if (Z < 0. || Z >= Crack.Height || !Crack.IsOpen(Z)) return false;
	const FVector Across = FVector::UpVector ^ Crack.InsertionAxis(Z);
	const double BackSide = Back | Across;
	if (Grip == EClimbGrip::HandJam && FMath::Abs(BackSide) < .65) return false;

	// Sample alternate vertices on the very same loaded digit rings as the
	// renderer, before any skin is projected back out of solid stone.
	FClimbContact Loaded = Hit;
	if (Hit.Cross) Loaded.TransformJam(Hit.Cross->Frame().Inverse());
	Loaded.bLoaded = true;
	FClimbDigit D[5];
	FHandSurface Probe(true);
	Shape(Probe, bLeft, Placement, Loaded, Grip, 1.f, D, 1.);
	uint32 Touch[2] = {};
	for (int32 I = 0; I < 5; ++I)
	{
		if (bFinger && (I == 4 || Hit.FingerDepth[I] <= 0.f)) continue;
		const int32 End = I == 4 ? Probe.Positions.Num() : Probe.DigitStart[I + 1];
		int32 Count[2] = {};
		for (int32 J = Probe.DigitStart[I]; J < End; ++J)
		{
			const FVector Local = Probe.Positions[J];
			const FVector P = Palm.TransformPosition(Local);
			// A touch on the outer bevel, wrist or back wall cannot wedge.
			const double Depth = Crack.Inset(P);
			if (Depth < 1. || Depth > Crack.DepthAt(P.Z) || P.Z < 0. || P.Z >= Crack.Height || !Crack.IsOpen(P.Z))
				continue;
			const FVector2D Edges = Crack.Section(P.X, P.Z);
			if (Edges.Y - Edges.X <= 2. * SkinClearance) continue;
			const double Y = CompressedY(P.Y, Edges, bFinger ? .12 * Hit.FingerLock : .22);
			const int32 Side = Y >= Edges.Y ? 1 : 0;
			const double Pressure = Across.Y * (Side ? Y - Edges.Y : Edges.X - Y);
			if (Pressure < 0. || Pressure > 1.) continue;
			if (Grip == EClimbGrip::HandJam)
			{
				const bool bKnuckleSide = Side == int32(BackSide > 0.);
				if (bKnuckleSide ? (I == 4 || Local.X > 5.5) : (I != 4 && Local.X < 7.)) continue;
			}
			++Count[Side];
		}
		for (int32 Side = 0; Side < 2; ++Side)
			if (Count[Side] >= 2) Touch[Side] |= 1u << I;
	}
	if (!Touch[0] || !Touch[1]) return false;
	if (IsFist(Grip))
	{
		// The outer fingers (or the extended thumb) must bear across the slot.
		const int32 Pinky = int32((Palm.GetUnitAxis(EAxis::Y) | Across) * (bLeft ? -1. : 1.) > 0.);
		const uint32 Opposite = Grip == EClimbGrip::ThumbFistStack ? 1u << 4 : 1u;
		return (Touch[Pinky] & (1u << 3)) && (Touch[1 - Pinky] & Opposite);
	}
	const uint32 FingersInContact = (Touch[0] | Touch[1]) & 15u;
	return FMath::CountBits(FingersInContact) >= 2;
}

FVector FClimbingHand::FingerBase(int32 I, bool bLeft)
{
	return ClimbingHands::Mirror(ClimbingHands::Fingers[I].Base, bLeft);
}

double FClimbingHand::FingerLength(int32 I)
{
	const FVector& L = ClimbingHands::Fingers[I].Lengths;
	return L.X + L.Y + L.Z;
}

FVector FClimbingHand::PointingTip(bool bLeft)
{
	return FingerBase(0, bLeft) + FVector::ForwardVector * FingerLength(0);
}

double FClimbingHand::PadRadius(int32 I)
{
	return ClimbingHands::PadHeight * ClimbingHands::Fingers[I].Radius;
}

double FClimbingHand::PadReach(int32 I)
{
	return FingerLength(I) - (1. - PadFraction) * ClimbingHands::Fingers[I].Lengths.Z;
}

FClimbDigit FClimbingHand::CurlToPad(int32 I, const FVector& Goal, const FVector& Direction)
{
	FVector L = ClimbingHands::Fingers[I].Lengths;
	L.Z *= PadFraction;
	FClimbDigit D;
	FingerIK::Solve(L, Goal, Direction, D.First, D.Second, D.Tip, D.Back);
	// The contact is the centre of the pad. Continue to the end of the nail.
	D.Tip = D.Second + (D.Tip - D.Second) / PadFraction;
	return D;
}

void FClimbingHand::Initialize(AActor* Owner, USceneComponent* Parent, UMaterialInterface* Material, bool bIsLeft, bool bGhost)
{
	bLeft = bIsLeft;
	bGuide = bGhost;
	UProceduralMeshComponent* Surface = NewObject<UProceduralMeshComponent>(Owner);
	Owner->AddInstanceComponent(Surface);
	Surface->SetupAttachment(Parent);
	Surface->SetAbsolute(true, true, true);
	Surface->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Surface->SetGenerateOverlapEvents(false);
	Surface->SetCanEverAffectNavigation(false);
	if (bGuide) Surface->SetCastShadow(false);
	SkinBuffer = MakePimpl<ClimbingHands::FHandSurface>();
	ClimbingHands::Shape(*SkinBuffer, bLeft, FTransform::Identity, {}, EClimbGrip::Free, 1.f, Digits, 1.);
	SkinBuffer->Upload(*Surface);
	Surface->SetMaterial(0, Material);
	// When using the menu overlay material, draw after the guide pages.
	if (!bGuide) Surface->SetTranslucentSortPriority(21);
	Surface->RegisterComponent();
	Mesh = Surface;
}

void FClimbingHand::SetMaterial(UMaterialInterface* Material, const FVector& OverlayView)
{
	OverlayDirection = OverlayView;
	if (!Mesh.IsValid() || Mesh->GetMaterial(0) == Material) return;
	Mesh->SetMaterial(0, Material);
	bPlaced = false;
}

void FClimbingHand::SetVisible(bool bVisible)
{
	if (Mesh.IsValid() && Mesh->IsVisible() != bVisible)
	{
		Mesh->SetVisibility(bVisible);
		bPlaced = false;
	}
}

bool FClimbingHand::Update(const FTransform& PalmWorld, const FClimbContact& Contact,
	EClimbGrip Grip, float DeltaSeconds, float GripStrength, float Stamina, EClimbLevel Level, bool bResting)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(Climb_Hand);
	using namespace ClimbingHands;
	if (!Mesh.IsValid()) return false;

	const int32 Bars = FMath::CeilToInt(GripStrength * 5.f);
	const int32 Percent = FMath::RoundToInt(Stamina * 100.f);
	const bool bChanged = Grip != ActiveGrip || Contact.bLoaded != bLoaded || Contact.bMatching != bMatching;
	if (bChanged) BlendTime = Contact.bLoaded ? .045f : .065f;
	if (Level != ActiveLevel) bPlaced = false;
	if (!bPlaced) BlendTime = 0.f;
	// A held tool or strand moves rigidly with the palm after the fingers
	// close. Only rock contact needs skin deformation as the controller moves.
	const bool bContact = Grip == EClimbGrip::Free ? !Contact.Normal.IsNearlyZero()
		: Grip != EClimbGrip::Gear && Grip != EClimbGrip::Rope && Grip != EClimbGrip::Point;
	// A seated palm can remain fixed while the wrist pivots against it.
	const bool bMoved = bContact != bTouching || (bContact && (!LastPose.Equals(PalmWorld, .001) ||
		!LastWristAxis.Equals(Contact.WristAxis, .0001) || LastFingerLock != Contact.FingerLock));
	const float PreviousWrap = ThumbWrap;
	ThumbWrap = Contact.bLoaded && Contact.IsCrimp(Grip) ?
		FMath::FInterpConstantTo(ThumbWrap, Contact.bFullCrimp ? 1.f : 0.f, DeltaSeconds, 8.f) : 0.f;
	const bool bReshape = !bPlaced || bChanged || bMoved || BlendTime > 0.f || ThumbWrap != PreviousWrap;
	auto& Surface = *SkinBuffer;
	const bool bRepaint = Bars != GripBars || Percent != StaminaPercent || bResting != Surface.bResting;
	Surface.bResting = bResting;
	if (!bReshape && bRepaint && !bGuide)
	{
		// UE requires all positions, but an empty normal, UV or tangent
		// array preserves that channel. Leave the settled pose untouched.
		Surface.PaintCuff(Bars, Percent * .01f);
		Mesh->UpdateMeshSection(0, Surface.Positions, {}, {}, Surface.Colors, {});
	}
	else if (bReshape || bRepaint)
	{
		const double Blend = BlendTime > DeltaSeconds ? double(DeltaSeconds / BlendTime) : 1.;
		BlendTime = FMath::Max(0.f, BlendTime - DeltaSeconds);
		Surface.ResetPose();
		if (Contact.Cross && IsJam(Grip))
		{
			const FTransform Frame = Contact.Cross->Frame();
			FClimbContact Local = Contact;
			Local.TransformJam(Frame.Inverse());
			Shape(Surface, bLeft, FHandPlacement(PalmWorld.GetRelativeTransform(Frame), Level, Contact.Cross),
				Local, Grip, GripStrength, Digits, Blend, Percent * .01f);
		}
		else Shape(Surface, bLeft, FHandPlacement(PalmWorld, Level), Contact, Grip, GripStrength, Digits, Blend, Percent * .01f, ThumbWrap);
		if (bGuide)
		{
			// Cool blue chalk with a brighter outline from the preview material.
			for (FColor& C : Surface.Colors)
				C = FColor(18 + C.R / 3, 125 + C.R / 2, 189 + C.R / 4);
		}
		else if (!OverlayDirection.IsZero())
		{
			// Compensate for the unlit overlay's fixed key light.
			for (FColor& C : Surface.Colors) C = FColor(C.R / 2, C.G / 2, C.B / 2);
		}
		Surface.Upload(*Mesh.Get());
		ActiveGrip = Grip;
		ActiveLevel = Level;
		bLoaded = Contact.bLoaded;
		bMatching = Contact.bMatching;
		LastPose = PalmWorld;
		LastWristAxis = Contact.WristAxis;
		LastFingerLock = Contact.FingerLock;
		bTouching = bContact;
	}
	if (!OverlayDirection.IsZero()) Surface.SortOverlay(*Mesh.Get(), OverlayDirection);
	GripBars = Bars;
	StaminaPercent = Percent;
	bPlaced = true;
	Mesh->SetWorldTransform(PalmWorld);
	return bReshape || bRepaint;
}

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBookFingerTest, "TradDadVR.Climbing.Books.PointingHand",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FBookFingerTest::RunTest(const FString& Parameters)
{
	using namespace ClimbingHands;
	for (bool bLeft : {false, true})
	{
		FHandSurface Surface;
		FClimbDigit D[5];
		Shape(Surface, bLeft, FTransform::Identity, {}, EClimbGrip::Free, 1.f, D, 1.);
		for (double Blend : {.15, 1.})
		{
			Surface.ResetPose();
			Shape(Surface, bLeft, FTransform::Identity, {}, EClimbGrip::Point, 1.f, D, Blend);
			// Average the last ring of actual index vertices, including mirroring.
			FVector Centre = FVector::ZeroVector;
			for (int32 J = 1; J <= FHandSurface::DigitSides; ++J)
				Centre += Surface.Positions[Surface.DigitStart[1] - J];
			TestTrue(TEXT("Hit test and visible fingertip agree from the first frame"),
				(Centre / FHandSurface::DigitSides).Equals(FClimbingHand::PointingTip(bLeft), .001));
		}
		for (int32 I : {1, 2, 3})
			TestTrue(TEXT("The other fingers curl under the index"), D[I].Tip.X < 0. && D[I].Tip.Z < -1.);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClimbRopeHandTest, "TradDadVR.Climbing.Rope.FourFingers",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FClimbRopeHandTest::RunTest(const FString& Parameters)
{
	using namespace ClimbingHands;
	for (bool bLeft : {false, true})
	{
		FHandSurface Surface;
		FClimbDigit D[5];
		Shape(Surface, bLeft, FTransform::Identity, {}, EClimbGrip::Rope, 1.f, D, 1.);
		const FVector Centre = FClimbingHand::RopeCentre;
		for (int32 I = 0; I < 4; ++I)
		{
			const FVector Base = Fingers[I].Base;
			TestTrue(TEXT("All fingers wrap back past the rope centre"), Base.X + D[I].First.X > Centre.X &&
				Base.Z + D[I].First.Z < Centre.Z && Base.X + D[I].Tip.X < Centre.X);
			double Clearance = 100.;
			for (int32 J = Surface.DigitStart[I]; J < Surface.DigitStart[I + 1]; ++J)
			{
				const FVector P = Surface.Positions[J] - Centre;
				Clearance = FMath::Min(Clearance, FMath::Sqrt(P.X * P.X + P.Z * P.Z));
			}
			TestTrue(FString::Printf(TEXT("Digit %d closes around the 10.6 mm strand (%.2f cm)"), I, Clearance),
				Clearance > .37 && Clearance < .85);
		}
		TestTrue(TEXT("Thumb crosses over the curled index toward the middle finger"),
			D[4].Tip.Y > Fingers[0].Base.Y && D[4].Tip.Z < Centre.Z && D[4].Tip.X > Centre.X);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClimbHandFitTest, "TradDadVR.Climbing.HandFit",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FClimbHandFitTest::RunTest(const FString& Parameters)
{
	using namespace ClimbingHands;
	// Follow the entire opening on each hand. Check the actual skin after
	// solving, including the fingers left outside a two-finger placement.
	for (const bool bLeft : {false, true})
	{
		const double Side = bLeft ? -1. : 1.;
		// Check the visible pressure points on a seated hand in both directions.
		for (double Roll : {-90., 90.})
		{
			const FVector2D Gap = FClimbCrack::Nearest(0.).Section(1.5f, 180.f);
			FTransform Frame(FRotator(14., 0., Roll), FVector(5., .5 * (Gap.X + Gap.Y), 180.));
			FClimbContact Hit;
			if (!TestTrue(TEXT("Hand fits"), FClimbingHand::MeasureJam(Frame, bLeft, EClimbGrip::Free, Hit)
				== EClimbGrip::HandJam)) return false;
			Hit.bLoaded = true;
			FHandSurface Hand;
			FClimbDigit D[5];
			Shape(Hand, bLeft, Frame, Hit, EClimbGrip::HandJam, 1.f, D, 1.);
			int32 Pressing = 0;
			for (int32 I = 0; I < 4; ++I)
			{
				const FVector Axis = D[I].First.GetSafeNormal();
				TestTrue(TEXT("Loaded hand-jam fingers remain straight beyond the knuckle"),
					(Axis | (D[I].Second - D[I].First).GetSafeNormal()) > .999 &&
					(Axis | (D[I].Tip - D[I].Second).GetSafeNormal()) > .999);
				bool bBack = false, bPad = false;
				for (int32 J = Hand.DigitStart[I]; J < Hand.DigitStart[I+1]; ++J)
				{
					const FVector P = Frame.TransformPosition(Hand.Positions[J]);
					bBack |= FaceDistance(Frame, P, true) < .15;
					bPad |= FaceDistance(Frame, P, false) < .15;
				}
				Pressing += bBack && bPad;
			}
			TestTrue(TEXT("Thumb crosses to the pinky and fingers oppose the knuckles"), D[4].Tip.Y > 2. && Pressing >= 2);
		}
		int32 Placed = 0;
		for (float Z = 20.f; Z <= 980.f; Z += 1.f)
		{
			const FVector2D Edges = FClimbCrack::Nearest(0.).Section(1.5f, Z);
			const double Width = Edges.Y - Edges.X;
			const bool bThin = Width < FClimbContact::HandWidthCm;
			const bool bWide = Width >= FClimbContact::FistWidthCm;
			const FVector P(bThin ? -6.5 : 4., .5 * (Edges.X + Edges.Y), Z);
			for (int32 Pose = 0; Pose < (bWide ? 4 : 2); ++Pose)
			{
				const bool bDown = (Pose & 1) != 0;
				const FRotator Rotation = Pose >= 2 ? FRotator(72., 0., bDown ? 180. : 0.)
					: FRotator(bThin ? 0. : 20., 0., Side * (bDown ? -90. : 90.));
				FTransform Frame(Rotation, P);
				FClimbContact Hit;
				const EClimbGrip Grip = FClimbingHand::MeasureJam(Frame, bLeft, EClimbGrip::Free, Hit);
				if (!IsJam(Grip)) continue;
				++Placed;
				if (!Frame.Equals(FTransform(Rotation, P)) || Hit.bThumbDown != bDown ||
					(Grip == EClimbGrip::FingerJam) != bThin || IsFist(Grip) != (Pose >= 2))
				{
					AddError(FString::Printf(TEXT("Changed hand placement or wrong grip at %.1f cm"), Z));
					return false;
				}
				FHandSurface Hand;
				FClimbDigit Joints[5];
				Hit.bLoaded = true;
				Shape(Hand, bLeft, Frame, Hit, Grip, 1.f, Joints, 1.);
				int32 Index = -1;
				double Deepest[4] = {};
				for (int32 I = 0; I < Hand.Positions.Num(); ++I)
				{
					if (Index < 4 && I == Hand.DigitStart[Index + 1]) ++Index;
					const FVector V = Frame.TransformPosition(Hand.Positions[I]);
					if (V.X <= 0.) continue;
					const FVector2D Slot = FClimbCrack::Nearest(0.).Section(float(V.X), float(V.Z));
					if (V.ContainsNaN() || V.Y < Slot.X || V.Y > Slot.Y || V.X > 26.)
					{
						AddError(FString::Printf(TEXT("Skin crossed the face at %.1f cm, digit %d"), Z, Index));
						return false;
					}
					if (Index >= 0 && Index < 4) Deepest[Index] = FMath::Max(Deepest[Index], V.X);
				}
				if (bThin)
				{
					for (int32 I = 0; I < 4; ++I)
					{
						if (!TestTrue(TEXT("Only supported fingers enter and reach measured depth"),
							FMath::Abs(Deepest[I] - Hit.FingerDepth[I]) < .3)) return false;
					}
				}
			}
		}
		TestTrue(TEXT("Both thumb directions available along the route"), Placed >= 1900);
	}
	return true;
}
#endif
