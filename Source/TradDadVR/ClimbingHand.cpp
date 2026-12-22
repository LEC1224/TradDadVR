#include "ClimbingHand.h"

#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"

namespace ClimbingHands
{
// All measurements and joint coordinates are in centimetres in the right palm's frame.
const FLinearColor Skin(.416f, .185f, .114f);
const FLinearColor Knuckle(.365f, .118f, .081f);
const FLinearColor Chalk(.79f, .758f, .69f);
const FLinearColor Nail(.69f, .447f, .39f);

struct FHandSurface
{
	TArray<FVector> Positions;
	TArray<FColor> Colors;
	TArray<int32> Indices;
	bool bFirstRing = true;

	FHandSurface()
	{
		Positions.Reserve(2000);
		Colors.Reserve(2000);
		Indices.Reserve(12000);
	}

	void Vertex(const FVector& Position, const FLinearColor& Color)
	{
		Positions.Add(Position);
		Colors.Add(Color.QuantizeRound());
	}

	// Each finger is a single continuous surface through all three joints.
	template<int32 Sides, typename FSample>
	void Ring(FSample Sample)
	{
		const int32 Base = Positions.Num();
		for (int32 I = 0; I < Sides; ++I)
		{
			float S, C;
			FMath::SinCos(&S, &C, (2.f * UE_PI * I) / Sides);
			Sample(C, S);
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
		const int32 Base = Positions.Num() - Sides;
		for (int32 I = 1; I < Sides - 1; ++I)
		{
			Indices.Append({Base, Base + I + 1, Base + I});
		}
		bFirstRing = true;
	}

	void Upload(UProceduralMeshComponent& Component, bool bLeft)
	{
		if (bLeft)
		{
			for (FVector& P : Positions)
			{
				P.Y = -P.Y;
			}
		}

		TArray<FVector> Normals;
		Normals.SetNumZeroed(Positions.Num());
		for (int32 I = 0; I < Indices.Num(); I += 3)
		{
			if (bLeft)
			{
				Swap(Indices[I + 1], Indices[I + 2]);
			}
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
	FVector JugAngles;
};

// Absolute flexion of the proximal, middle and distal phalanges. The little
// finger starts lower, so it has farther to reach up and over the jug lip.
const FDigit Fingers[] = {
	{{4.00, -2.83, .08}, {3.65, 2.35, 2.05}, .98f, -7, {7, 23, 33}, {66, 86, 96}},
	{{4.25,  -.87, .18}, {3.97, 2.55, 2.17}, 1.0f, -2, {12, 32, 46}, {71, 85, 95}},
	{{3.97,  1.04, .10}, {3.66, 2.38, 2.08}, .95f,  4, {17, 43, 61}, {66, 86, 96}},
	{{3.42,  2.75,-.08}, {2.95, 1.93, 1.81}, .82f, 10, {21, 53, 72}, {54, 83, 94}}
};

void Palm(FHandSurface& Surface, float Curl, const FQuat& WristBend)
{
	// Flared forearm, fitted cuff, wrist, heel, metacarpals and finger web.
	struct FSection
	{
		float X, Width, Height, CenterY, CenterZ;
		FLinearColor Color;
	};
	const FLinearColor Sleeve(.036f, .066f, .081f);
	const FLinearColor Rib(.065f, .105f, .118f);
	const FSection Sections[] = {
		{-17.5f, 3.11f, 2.37f, .15f, -.3f, Sleeve * .29f},
		{-17.3f, 3.64f, 2.82f, .15f, -.3f, Sleeve * .7f},
		{-14.8f, 3.42f, 2.58f, .15f, -.3f, Sleeve},
		{-13.8f, 3.54f, 2.63f, .15f, -.3f, Rib},
		{-13.2f, 3.27f, 2.40f, .15f, -.3f, Sleeve},
		{-11.4f, 3.17f, 2.29f, .06f, -.2f, Sleeve},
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
		const FVector Wrist(-4.75, 0., 0.);
		const FQuat Bend = FQuat::Slerp(FQuat::Identity, WristBend, FMath::SmoothStep(2.5f, 7.5f, -S.X));
		Surface.Ring<32>([&](float Y, float Z)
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
	Surface.EndStrip<32>();
}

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
		Surface.Ring<16>([&](float Y, float Z)
		{
			const float Dust = Powder * (.43f + .51f * FMath::Max(0.f, -Z) + .11f * Y);
			FLinearColor Pigment = FMath::Lerp(Tone, Chalk, Dust);
			if (NailCoverage > 0.f && Z > .9f)
			{
				Pigment = bNailEdge ? FMath::Lerp(Nail, Chalk, .7f) : FMath::Lerp(Pigment, Nail, NailCoverage);
			}
			const FVector Cross = Right * (Y * Width) + Top * (Z * Height);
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
	Slice(FMath::Lerp(Second, Tip, .76), C, .70f, .67f, Skin, .67f, 1.f);
	Slice(FMath::Lerp(Second, Tip, .83), C, .63f, .59f, Skin, .7f, 1.f, true);
	Slice(FMath::Lerp(Second, Tip, .94), C, .44f, .39f, Skin, .74f);
	Slice(Tip, C, .19f, .17f, Skin, .79f);
	Surface.EndStrip<16>();
}

// At the widest part of the fissure the thumb braces further out against the stone.
double ThumbSpread(double Width)
{
	return FMath::Clamp((Width - 9.2) / 1.5, 0., 1.);
}

FTransform GripTransform(EClimbGrip Grip, bool bLeft, float Width);

void Shape(UProceduralMeshComponent& Mesh, bool bLeft, const FVector& Weights, float Gap)
{
	FHandSurface Surface;
	const double Free = 1. - Weights.X - Weights.Y - Weights.Z;
	const double Wedge = FMath::Clamp((Gap - 5.) / 3., 0., 1.);
	auto Blend = [&](FVector Rest, FVector Jug, FVector Jam, FVector Fist)
	{
		return Rest * Free + Jug * Weights.X + Jam * Weights.Y + Fist * Weights.Z;
	};
	// Elbows hang below and outside the grip. Compute in right-palm space
	// before mirroring so both wrists follow the same anatomical constraint.
	auto Forearm = [Gap](EClimbGrip Grip)
	{
		const FVector ToWrist(.423, -.326, .845);
		return GripTransform(Grip, false, Gap).InverseTransformVectorNoScale(ToWrist);
	};
	const FVector Axis = Blend({.98, -.19, -.08}, Forearm(EClimbGrip::Jug),
		Forearm(EClimbGrip::HandJam), Forearm(EClimbGrip::FistJam)).GetSafeNormal();
	const float Curl = float(.12 * Free + .68 * Weights.X + .25 * Weights.Y + .92 * Weights.Z);
	Palm(Surface, Curl, FQuat::FindBetweenNormals(FVector::ForwardVector, Axis));
	for (int32 I = 0; I < 4; ++I)
	{
		const FDigit& Finger = Fingers[I];
		const FVector Jam = FMath::Lerp(FVector(7, 34, 29), FVector(30, 55, 66), Wedge);
		const FVector Fist(80 + 2 * I, 177 + 2 * I, 241 + 3 * I);
		const FVector Angles = Blend(Finger.RestAngles, Finger.JugAngles, Jam, Fist);
		const double Splay = Finger.Spread * (Free + .47 * Weights.X + .11 * Weights.Y);
		auto Direction = [Splay](double Angle) { return FRotator(-Angle, Splay, 0.).Vector(); };
		const FVector First = Finger.Base + Direction(Angles.X) * Finger.Lengths.X;
		const FVector Second = First + Direction(Angles.Y) * Finger.Lengths.Y;
		const FVector Tip = Second + Direction(Angles.Z) * Finger.Lengths.Z;
		// Use a stable reference in the finger's flexion plane even when curled past 180 degrees.
		const FVector Back = FRotator(90. - Angles.Z, Splay, 0.).Vector();
		Digit(Surface, Finger.Base, First, Second, Tip, Back, Finger.Radius, false);
	}

	// A hand jam tucks the thumb into the palm. A fist brings it across the curled fingers.
	const double Spread = ThumbSpread(Gap);
	const FVector ThumbBase(-3.3, -2.18, -.56);
	const FVector ThumbMCP = Blend({.1, -4.63, -1.39}, {.25, -4.56, -1.12},
		{-.3, -3.05, -1.60}, {-.28, -3.7 - .28 * Spread, -2.35 - .1 * Spread});
	const FVector ThumbIP = Blend({2.28, -5.78, -2.02}, {2.32, -5.54, -.52},
		{1.46, -1.78, -2.27 - Wedge}, {1.86, -2.84 - 1.11 * Spread, -4.65 - .62 * Spread});
	const FVector ThumbTip = Blend({4.48, -6.06, -2.51}, {4.43, -4.9, -.37},
		{2.83, .19, -2.25 - Wedge}, {2.91, -.71 - 1.07 * Spread, -5.03});
	const FVector Thumbnail = Blend({0, -1, .34}, {0, -1, .42}, {0, -.4, -1}, {0, -.4, -1});
	Digit(Surface, ThumbBase, ThumbMCP, ThumbIP, ThumbTip, Thumbnail, 1.18f, true);
	Surface.Upload(Mesh, bLeft);
}

FTransform GripTransform(EClimbGrip Grip, bool bLeft, float Width)
{
	if (Grip == EClimbGrip::Jug)
	{
		return FTransform(FRotator(74., 0., 0.), FVector(-2.33, 0., -3.1));
	}
	const double Side = bLeft ? -1. : 1.;
	if (Grip == EClimbGrip::HandJam)
	{
		// Lead with the little finger, leaving the thumb and heel near the mouth.
		return FTransform(FRotator(40., 0., 90. * Side), FVector(-1.1, Side * (Width * .5 - 1.66), -.9));
	}
	// Roll the closed fist further across the slot as it widens.
	const double Turn = FMath::Clamp((Width - 7.5) / 3.5, 0., 1.);
	return FTransform(FRotator(32., Side * 4. * Turn, Side * (88. - 51. * Turn)),
		FVector(.25, Side * (2.1 - .45 * Turn + .28 * ThumbSpread(Width)), -.65));
}
}

void FClimbingHand::Initialize(AActor* Owner, USceneComponent* Parent, UMaterialInterface* Material, bool bIsLeft)
{
	bLeft = bIsLeft;
	UProceduralMeshComponent* Surface = NewObject<UProceduralMeshComponent>(Owner);
	Owner->AddInstanceComponent(Surface);
	Surface->SetupAttachment(Parent);
	Surface->SetAbsolute(true, true, true);
	Surface->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Surface->SetGenerateOverlapEvents(false);
	Surface->SetCanEverAffectNavigation(false);
	ClimbingHands::Shape(*Surface, bLeft, GripWeights, Gap);
	Surface->SetMaterial(0, Material);
	Surface->RegisterComponent();
	Mesh = Surface;
}

void FClimbingHand::SetVisible(bool bVisible)
{
	if (Mesh.IsValid() && Mesh->IsVisible() != bVisible)
	{
		Mesh->SetVisibility(bVisible);
		bPlaced = false;
	}
}

void FClimbingHand::Update(const FTransform& FreePalmWorld, const FTransform& ContactWorld,
	EClimbGrip Grip, float CrackWidthCm, float DeltaSeconds)
{
	using namespace ClimbingHands;
	if (!Mesh.IsValid())
	{
		return;
	}
	const bool bFree = Grip == EClimbGrip::Free;
	const bool bResize = (Grip == EClimbGrip::HandJam || Grip == EClimbGrip::FistJam)
		&& !FMath::IsNearlyEqual(Gap, CrackWidthCm, .01f);
	if (bResize)
	{
		Gap = CrackWidthCm;
	}
	if (ActiveGrip != Grip || !bPlaced)
	{
		StartWorld = DisplayedWorld;
		StartWeights = GripWeights;
		ActiveGrip = Grip;
		Transition = bPlaced ? 0.f : 1.f;
	}
	const FTransform Target = bFree ? FreePalmWorld : GripTransform(Grip, bLeft, Gap) * ContactWorld;
	if (!bPlaced || Transition < 1.f || bResize)
	{
		Transition = FMath::Min(1.f, Transition + DeltaSeconds / (bFree ? .085f : .12f));
		const float T = FMath::SmoothStep(0.f, 1.f, Transition);
		const FVector Goal(Grip == EClimbGrip::Jug, Grip == EClimbGrip::HandJam, Grip == EClimbGrip::FistJam);
		GripWeights = FMath::Lerp(StartWeights, Goal, T);
		DisplayedWorld.Blend(StartWorld, Target, T);
		Shape(*Mesh.Get(), bLeft, GripWeights, Gap);
	}
	else
	{
		DisplayedWorld = Target;
	}
	bPlaced = true;
	Mesh->SetWorldTransform(DisplayedWorld);
}
