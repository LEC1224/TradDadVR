#include "ClimbingHand.h"

#include "ClimbingCrag.h"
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

struct FHandSurface
{
	TArray<FVector> Positions;
	TArray<FColor> Colors;
	TArray<int32> Indices;
	// Start of each digit in anatomical order, from index through pinky, then thumb.
	int32 DigitStart[5] = {};
	bool bFirstRing = true;

	FHandSurface()
	{
		Positions.Reserve(2600);
		Colors.Reserve(2600);
		Indices.Reserve(15600);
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

	void Mirror()
	{
		for (FVector& P : Positions)
		{
			P.Y = -P.Y;
		}
		for (int32 I = 0; I < Indices.Num(); I += 3)
		{
			Swap(Indices[I + 1], Indices[I + 2]);
		}
	}

	void SeatJam(const FTransform& PalmWorld, double Pressure, bool bFist, bool bPinkyOnLeft)
	{
		// Measure how much room is left on each side inside the slot. Exclude
		// the flared mouth and the wrist when finding the two pressure points.
		struct FContact
		{
			int32 Index;
			FVector P;
			FVector2D Edges;
		};
		TArray<FContact> Contacts;
		Contacts.Reserve(Positions.Num());
		double LeftGap = UE_DOUBLE_BIG_NUMBER, RightGap = UE_DOUBLE_BIG_NUMBER;
		for (int32 I = 0; I < Positions.Num(); ++I)
		{
			const FVector P = PalmWorld.TransformPosition(Positions[I]);
			if (P.X < -2.) continue;
			const FVector2D Edges = AClimbingCrag::CrackSection(float(P.X), float(P.Z));
			Contacts.Add({I, P, Edges});
			if (P.X >= 1.5)
			{
				// A fist bears across the little finger and the thumb/index loop.
				// Neither the heel nor the sleeve should drive the fit.
				const bool Pinky = I >= DigitStart[3] && I < DigitStart[4];
				const bool ThumbIndex = (I >= DigitStart[0] && I < DigitStart[1]) || I >= DigitStart[4];
				if (!bFist || (bPinkyOnLeft ? Pinky : ThumbIndex))
					LeftGap = FMath::Min(LeftGap, P.Y - Edges.X);
				if (!bFist || (bPinkyOnLeft ? ThumbIndex : Pinky))
					RightGap = FMath::Min(RightGap, Edges.Y - P.Y);
			}
		}
		if (LeftGap == UE_DOUBLE_BIG_NUMBER || RightGap == UE_DOUBLE_BIG_NUMBER) return;

		// Centre the loaded hand, then compress a few millimetres of soft
		// tissue against the actual rock profile. Leave the sleeve untouched.
		const double Shift = FMath::Clamp(.5 * (RightGap - LeftGap), -.7, .7);
		const double Squeeze = FMath::Clamp(.5 * (RightGap + LeftGap) + .18, -.35, .45);
		for (const FContact& Sample : Contacts)
		{
			const FVector2D E = Sample.Edges;
			const FVector& P = Sample.P;
			const double Across = FMath::Clamp((2. * P.Y - E.X - E.Y) / (E.Y - E.X), -1., 1.);
			const double Loaded = P.Y + Shift + Squeeze * Across;
			const double ContactY = FMath::Clamp(Loaded, E.X + .015, E.Y - .015);
			// A fast release can move the controller well outside the crack
			// during the blend. Limit deformation to nearby skin in that case.
			const double Amount = Pressure * FMath::SmoothStep(-2., 0., P.X);
			// Leave room for rounding when transforming back to the hand frame.
			const double Compression = FMath::Clamp(ContactY - P.Y, -.4999, .4999);
			Positions[Sample.Index] += PalmWorld.InverseTransformVectorNoScale(FVector(0., Compression * Amount, 0.));
		}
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
	float TipClearance;
};

// The shorter fingers leave more space between the fingertip and the wall.
const FDigit Fingers[] = {
	{{4.00, -2.83, .08}, {3.65, 2.35, 2.05}, .98f, -7, {7, 23, 33}, .25f},
	{{4.25,  -.87, .18}, {3.97, 2.55, 2.17}, 1.0f, -2, {12, 32, 46}, .18f},
	{{3.97,  1.04, .10}, {3.66, 2.38, 2.08}, .95f,  4, {17, 43, 61}, .27f},
	{{3.42,  2.75,-.08}, {2.95, 1.93, 1.81}, .82f, 10, {21, 53, 72}, .39f}
};

void Palm(FHandSurface& Surface, float Curl, const FQuat& WristBend, float Stamina)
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
			const int32 Bars = FMath::CeilToInt(Stamina * 5.f);
			const FLinearColor Ink = Bars <= 1 ? FLinearColor(.98f, .075f, .012f)
				: Bars == 2 ? FLinearColor(.95f, .39f, .08f) : FLinearColor(.52f, .81f, .72f);
			for (int32 Mark = 0; Mark < 5; ++Mark)
			{
				for (float Edge : {0.f, .18f, .72f, .9f})
				{
					const float T = (Mark + Edge) / 5.f;
					Surface.Ring<32>([&](float Y, float Z)
					{
						const FVector Point(-13.2f + T * 2.4f, (3.27f - T * .07f) * Y + .15f - T * .1f,
							(2.40f - T * .06f) * Z - .3f + T * .1f);
						const bool bStripe = (FMath::Abs(Y) <= .57f || FMath::Abs(Z) < .38f)
							&& Edge > 0.f && Edge < .9f;
						Surface.Vertex(Wrist + Bend.RotateVector(Point - Wrist),
							bStripe ? (Mark < Bars ? Ink : Rib) : Sleeve * .55f);
					});
				}
			}
		}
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

// In a crimp the palm hangs below the edge and only the pads land on it.
// As the ledge deepens the palm rises and the fingers wrap over the lip.
double LedgeReach(double Depth)
{
	return FMath::Clamp((Depth - 1.) / 6., 0., 1.);
}

FTransform GripTransform(EClimbGrip Grip, bool bLeft, double Width, double Depth,
	bool bThumbDown = false, double FingerLock = 1.)
{
	if (Grip == EClimbGrip::Ledge)
	{
		const double Reach = LedgeReach(Depth);
		return FTransform(FRotator(82. - 8. * Reach, 0., 0.),
			FVector(-4.8 + 2.35 * Reach, 0., -5.5 + 2.72 * Reach));
	}
	const double Side = bLeft ? -1. : 1.;
	if (Grip == EClimbGrip::FingerJam)
	{
		// Centre the index and middle fingers in the mouth, then turn their
		// knuckles across the slot as the wrist drops below the contact.
		const double Sign = bThumbDown ? -1. : 1.;
		const double Across = FMath::Clamp((Width - 1.82) / 1.96, .06, .82);
		const double Roll = Sign * 90. + FingerLock * FMath::RadiansToDegrees(FMath::Asin(Across));
		const FVector Entry(-8., 0., -Sign * 1.85);
		const FVector Seated(-6.85, -Sign * Side * (1.85 * Across + .12), bThumbDown ? -2.6 : -4.3);
		return FTransform(FRotator((bThumbDown ? 34. : 15.) * FingerLock, 0., Side * Roll),
			FMath::Lerp(Entry, Seated, FingerLock));
	}
	if (Grip == EClimbGrip::HandJam)
	{
		// Seat the heel just inside the slot, then torque across the gap.
		const double Cup = FMath::Clamp((Width - 3.5) / 2.5, 0., 1.6);
		const double Across = bThumbDown ? -Side : Side;
		return FTransform(FRotator(35., -Across * (.7 + 1.6 * Cup), Side * ((bThumbDown ? -88. : 92.) - 5. * Cup)),
			FVector(.85, Across * (Width * .5 - (bThumbDown ? 1.24 : 1.34)), bThumbDown ? -.5 : -1.4));
	}
	// Knuckles above the wrist, palm toward the rock for a thumbs-up fist.
	return FTransform(FRotator(66., 0., bThumbDown ? Side * 180. : 0.), FVector(bThumbDown ? 2.65 : 1.55, 0., -.65));
}

FVector LedgeAngles(const FDigit& Finger, double Depth)
{
	const double Reach = LedgeReach(Depth);
	const FTransform PalmFrame = GripTransform(EClimbGrip::Ledge, false, 0., Depth);
	const FVector Base = PalmFrame.TransformPosition(Finger.Base);
	const double Proximal = Finger.Lengths.X, Middle = Finger.Lengths.Y, Distal = Finger.Lengths.Z;
	const double TipAngle = FMath::DegreesToRadians(-8. - 6. * Reach);
	const double S = FMath::Sin(TipAngle), C = FMath::Cos(TipAngle);

	// Find the lowest pad position clear of the rounded crown. Resample
	// after limiting reach, since the shorter fingers contact closer in.
	double TipX = Depth - Finger.TipClearance;
	double TipZ = 0.;
	for (int32 Pass = 0; Pass < 3; ++Pass)
	{
		TipZ = 0.;
		constexpr double Pads[][2] = {{.17, .74}, {.26, .77}, {.55, .76}, {.76, .67}, {.83, .59}, {.94, .39}};
		for (const auto& Pad : Pads)
		{
			const double Back = (1. - Pad[0]) * Distal;
			const double Radius = Finger.Radius * Pad[1];
			const double U = (TipX - Back * C + Radius * S) / Depth;
			if (U < 0.) continue;
			const double SurfaceZ = Depth >= 14. ? 0. : .4 * FMath::Min(1., U * 5.) +
				FMath::Max(0., (U - .2) / .8) * (.4 - .65 * Reach);
			TipZ = FMath::Max(TipZ, SurfaceZ + Back * S + Radius * C);
		}
		const double Rise = TipZ - Distal * S - Base.Z;
		const double Run = FMath::Sqrt(FMath::Max(.05, FMath::Square(Proximal + Middle - .08) - Rise * Rise));
		TipX = FMath::Min(TipX, Base.X + Run + Distal * C);
	}

	// The two longer bones solve to the last joint. With a small edge this
	// produces a sharply flexed middle joint and a slightly extended tip.
	const double X = TipX - Distal * C - Base.X, Z = TipZ - Distal * S - Base.Z;
	const double CosBend = (X * X + Z * Z - Proximal * Proximal - Middle * Middle) / (2. * Proximal * Middle);
	const double Bend = FMath::Acos(FMath::Clamp(CosBend, -1., 1.));
	const double Lift = FMath::Atan2(Z, X) + FMath::Atan2(Middle * FMath::Sin(Bend), Proximal + Middle * FMath::Cos(Bend));
	const double Pitch = PalmFrame.Rotator().Pitch;
	return FVector(Pitch - FMath::RadiansToDegrees(Lift), Pitch - FMath::RadiansToDegrees(Lift - Bend),
		Pitch - FMath::RadiansToDegrees(TipAngle));
}

void Shape(FHandSurface& Surface, bool bLeft, const FVector4& Weights, float Gap, float Depth,
	float Stamina = 1.f, bool bThumbDown = false, float Flat = 0.f, double FingerLock = 1.)
{
	const double Free = 1. - Flat - Weights.X - Weights.Y - Weights.Z - Weights.W;
	const double Wedge = FMath::Clamp((Gap - 3.5) / 2.5, 0., 1.6);
	const double Reach = LedgeReach(Depth);
	auto Blend = [&](FVector Rest, FVector Jug, FVector Jam, FVector Fist, FVector Lock, FVector Press)
	{
		return Rest * Free + Jug * Weights.X + Jam * Weights.Y + Fist * Weights.Z + Lock * Weights.W + Press * Flat;
	};
	// Elbows hang below and outside the grip. Compute in right-palm space
	// before mirroring so both wrists follow the same anatomical constraint.
	auto Forearm = [Gap, Depth, bThumbDown, FingerLock](EClimbGrip Grip)
	{
		const FVector ToWrist = Grip == EClimbGrip::FingerJam
			? FMath::Lerp(FVector::ForwardVector, FVector(.13, -.15, .98), FingerLock)
			: Grip == EClimbGrip::FistJam ? FVector(.47, -.11, .876) : FVector(.423, -.326, .845);
		return GripTransform(Grip, false, Gap, Depth, bThumbDown, FingerLock).InverseTransformVectorNoScale(ToWrist);
	};
	const FVector Axis = Blend(FVector::ForwardVector, Forearm(EClimbGrip::Ledge),
		Forearm(EClimbGrip::HandJam), Forearm(EClimbGrip::FistJam),
		Forearm(EClimbGrip::FingerJam), {.85, 0., -.53}).GetSafeNormal();
	const float Curl = float(.12 * Free + (.1 + .58 * Reach) * Weights.X + .25 * Weights.Y + .92 * Weights.Z + .18 * Weights.W);
	Palm(Surface, Curl, FQuat::FindBetweenNormals(FVector::ForwardVector, Axis), Stamina);
	// Roll carries the outside digits toward the face. Flex them farther
	// at the wider end of the range to keep their pads against the rock.
	const double Torque = FMath::Clamp((Gap - 2.) / (FClimbContact::HandWidthCm - 2.), 0., 1.);
	const double Ring = FMath::Lerp(60., bThumbDown ? 30. + 36. * Torque : 62. - 12. * Torque, FingerLock);
	const double Pinky = FMath::Lerp(50., bThumbDown ? FMath::Max(0., 62. * Torque - 5.) : 55. - 14. * Torque, FingerLock)
		+ 32. * FingerLock * (1. - FingerLock);
	const FVector Lock[] = {{0, 3, 5}, {0, 2, 4}, {Ring, Ring + 47., Ring + 63.}, {Pinky, Pinky + 21., Pinky + 34.}};
	for (int32 I = 0; I < 4; ++I)
	{
		const FDigit& Finger = Fingers[I];
		const FVector Jam = FMath::Lerp(FVector(3, 20, 19), FVector(15, 50, 33), Wedge);
		const FVector Fist(81 + 2 * I, 169 + 2 * I, 237 + 2 * I);
		const FVector Ledge = Weights.X > 0. ? LedgeAngles(Finger, Depth) : FVector::ZeroVector;
		// Index and middle lock at the knuckles. The ring finger folds
		// back beside them and the little finger braces outside the slot.
		const FVector Angles = Blend(Finger.RestAngles, Ledge, Jam, Fist, Lock[I], {4., 7., 8.});
		const double Splay = Finger.Spread * (Free + Flat + .11 * Weights.Y) + (I == 2 ? 2. : I == 3 ? 1. : 0.) * Weights.W;
		auto Direction = [Splay](double Angle) { return FRotator(-Angle, Splay, 0.).Vector(); };
		// Tuck the fingers together as the pads flatten against each other.
		FVector Base = Finger.Base;
		Base.Y *= 1. - .05 * Weights.Z;
		const FVector First = Base + Direction(Angles.X) * Finger.Lengths.X;
		const FVector Second = First + Direction(Angles.Y) * Finger.Lengths.Y;
		const FVector Tip = Second + Direction(Angles.Z) * Finger.Lengths.Z;
		// Use a stable reference in the finger's flexion plane even when curled past 180 degrees.
		const FVector Back = FRotator(90. - Angles.Z, Splay, 0.).Vector();
		Surface.DigitStart[I] = Surface.Positions.Num();
		Digit(Surface, Base, First, Second, Tip, Back, Finger.Radius * float(1. + .14 * Weights.Z), false);
	}

	// A hand jam tucks the thumb into the palm. A fist brings it across the curled fingers.
	const FVector ThumbBase(-3.3, -2.18, -.56);
	const FVector ThumbMCP = Blend({.1, -4.63, -1.39}, {.25, -4.56, -1.12},
		{-.21, -3.4, -1.44}, {-.3, -2.46, -2.12}, {-.56, -4.46, -1.86}, {.1, -4.63, -.56});
	const FVector ThumbIP = Blend({2.28, -5.78, -2.02}, {2.32, -4.7 - .84 * Reach, -.52},
		{1.46, -1.88, -1.54 - 1.42 * Wedge}, {1.62, -2.43, -5.38}, {.84, -5.02, -3.84}, {2.28, -5.78, -.64});
	const FVector ThumbTip = Blend({4.48, -6.06, -2.51}, {4.43, -3.82 - 1.08 * Reach, .37 - .74 * Reach},
		{2.62, .19, -1.57 - 1.44 * Wedge}, {3.69, .18, -5.12}, {2.30, -4.88, -5.49}, {4.48, -6.06, -.87});
	const FVector Thumbnail = Blend({0, -1, .34}, {0, -1, .42}, {0, -.4, -1}, {0, -.4, -1}, {0, -1, .2}, {0, -1, .34});
	Surface.DigitStart[4] = Surface.Positions.Num();
	Digit(Surface, ThumbBase, ThumbMCP, ThumbIP, ThumbTip, Thumbnail, 1.18f, true);
	if (Weights.Z > 0.)
	{
		// Draw the knuckles together in a tight fist. Fade out at the wrist
		// so the cuff retains its diameter. SeatJam handles the last few mm.
		const double Scale = (Gap + .2) / 7.65;
		for (FVector& P : Surface.Positions)
		{
			const double Across = (P.Y + .12) * Scale * (.94 + .06 * FMath::SmoothStep(1., 4., P.X));
			P.Y = FMath::Lerp(P.Y, Across, Weights.Z * FMath::SmoothStep(-6., -3., P.X));
		}
	}
	if (bLeft) Surface.Mirror();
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
	ClimbingHands::FHandSurface Rest;
	ClimbingHands::Shape(Rest, bLeft, GripWeights, Gap, Depth);
	Rest.Upload(*Surface);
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

void FClimbingHand::Update(const FTransform& FreePalmWorld, const FClimbContact& Contact,
	EClimbGrip Grip, float DeltaSeconds, float Stamina)
{
	using namespace ClimbingHands;
	if (!Mesh.IsValid())
	{
		return;
	}
	const bool bFree = Grip == EClimbGrip::Free;
	const bool bFlat = Grip == EClimbGrip::Sloper;
	const bool bJam = !bFree && !bFlat && Grip != EClimbGrip::Ledge;
	const bool bFlip = bJam && bThumbDown != Contact.bThumbDown;
	if (bJam) bThumbDown = Contact.bThumbDown;
	const float Amount = bJam ? Contact.Insertion : 1.f;
	const float NewLock = Grip == EClimbGrip::FingerJam ? Contact.FingerLock : FingerLock;
	const float NewDepth = Grip == EClimbGrip::Ledge ? FMath::Max(1.f, Contact.DepthCm) : Depth;
	const float NewGap = bJam ? Contact.Width : Gap;
	const float NewTilt = bFree ? Tilt : Contact.TiltDegrees;
	const int32 Bars = FMath::CeilToInt(Stamina * 5.f);
	const bool bResize = Bars != ChargeBars || !FMath::IsNearlyEqual(Insertion, Amount, .001f)
		|| !FMath::IsNearlyEqual(NewLock, FingerLock, .001f)
		|| !FMath::IsNearlyEqual(Depth, NewDepth, .01f)
		|| !FMath::IsNearlyEqual(Gap, NewGap, .01f) || !FMath::IsNearlyEqual(Tilt, NewTilt, .01f);
	if (ActiveGrip != Grip || bFlip || !bPlaced || (Amount == 1.f && Insertion < .95f))
	{
		StartWorld = DisplayedWorld;
		StartWeights = GripWeights;
		StartFlat = FlatWeight;
		ActiveGrip = Grip;
		Transition = bPlaced ? 0.f : 1.f;
	}
	const FTransform Slope(FQuat(FVector::ForwardVector, FMath::DegreesToRadians(NewTilt)), Contact.Point);
	FTransform Target = bFree ? FreePalmWorld : bFlat
		? FTransform(FRotationMatrix::MakeFromZX(Contact.Normal, Contact.Tangent).ToQuat(), Contact.Point + 1.65 * Contact.Normal)
		: GripTransform(Grip, bLeft, NewGap, NewDepth, bThumbDown, NewLock) * Slope;
	if (Amount < 1.f)
	{
		const FTransform Seated = Target;
		Target.Blend(FreePalmWorld, Seated, Amount);
	}
	if (!bPlaced || Transition < 1.f || bResize)
	{
		// Compare against the last uploaded shape, so even a very slow
		// slide through a taper eventually resizes the hand.
		ChargeBars = Bars;
		Gap = NewGap;
		Depth = NewDepth;
		Tilt = NewTilt;
		Insertion = Amount;
		FingerLock = NewLock;
		Transition = FMath::Min(1.f, Transition + DeltaSeconds / (bFree ? .085f : .12f));
		const float T = FMath::SmoothStep(0.f, 1.f, Transition);
		const FVector4 Goal(Grip == EClimbGrip::Ledge, Grip == EClimbGrip::HandJam,
			Grip == EClimbGrip::FistJam, Grip == EClimbGrip::FingerJam);
		GripWeights = FMath::Lerp(StartWeights, Goal * Insertion, T);
		FlatWeight = FMath::Lerp(StartFlat, bFlat ? 1.f : 0.f, T);
		DisplayedWorld.Blend(StartWorld, Target, T);
		FHandSurface Surface;
		Shape(Surface, bLeft, GripWeights, Gap, Depth, Stamina, bThumbDown, FlatWeight, FingerLock);
		const double Load = FMath::SmoothStep(.55, 1., GripWeights.Y + GripWeights.Z + GripWeights.W);
		if (Load > 0.) Surface.SeatJam(DisplayedWorld, Load, GripWeights.Z > .5, bLeft != bThumbDown);
		Surface.Upload(*Mesh.Get());
	}
	else
	{
		DisplayedWorld = Target;
	}
	bPlaced = true;
	Mesh->SetWorldTransform(DisplayedWorld);
}

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClimbHandFitTest, "TradDadVR.Climbing.HandFit",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FClimbHandFitTest::RunTest(const FString& Parameters)
{
	using namespace ClimbingHands;
	for (const bool bLeft : {false, true})
	{
		for (float Z = 20.f; Z <= 980.f; Z += 1.f)
		{
			auto Center = [](float Height)
			{
				const FVector2D Edges = AClimbingCrag::CrackSection(1.5f, Height);
				return .5 * (Edges.X + Edges.Y);
			};
			const FVector2D Faces = AClimbingCrag::CrackSection(1.5f, Z);
			const float Width = float(Faces.Y - Faces.X);
			const bool bFinger = Width < FClimbContact::HandWidthCm;
			const int32 Poses = Width < FClimbContact::FistWidthCm ? 2 : 4;
			for (int32 Pose = 0; Pose < Poses; ++Pose)
			{
				const bool bFist = Pose >= 2;
				const bool bDown = (Pose % 2) == 0;
				const EClimbGrip Grip = bFinger ? EClimbGrip::FingerJam : bFist ? EClimbGrip::FistJam : EClimbGrip::HandJam;
				const double Incline = FMath::Atan((Center(Z - 4.f) - Center(Z + 4.f)) / 8.);
				const FTransform Frame(FQuat(FVector::ForwardVector, Incline), FVector(0., Center(Z), Z));
				const FTransform PalmWorld = GripTransform(Grip, bLeft, Width, 9., bDown) * Frame;
				if (bFinger)
				{
					const FVector Wrist(-FClimbingHand::WristToPalmCm, 0., 0.);
					const FTransform Entry = GripTransform(Grip, bLeft, Width, 9., bDown, 0.) * Frame;
					const FVector LockedWrist = PalmWorld.TransformPosition(Wrist);
					const double AlongSlot = (Frame.GetLocation() - LockedWrist) | Frame.GetUnitAxis(EAxis::Z);
					if (!TestTrue(FString::Printf(TEXT("Wrist enters straight and drops below the fingers at %.1f cm"), Z),
						Entry.GetUnitAxis(EAxis::X).X > .99 && AlongSlot > 5. && LockedWrist.Z < Z - 4. &&
						LockedWrist.Z < Entry.TransformPosition(Wrist).Z - 3.)) return false;
					for (double Turn : {0., .25, .5, .75})
					{
						const FTransform Partial = GripTransform(Grip, bLeft, Width, 9., bDown, Turn) * Frame;
						FHandSurface Turning;
						Shape(Turning, bLeft, FVector4(0., 0., 0., 1.), Width, 9.f, 1.f, bDown, 0.f, Turn);
						Turning.SeatJam(Partial, 1., false, false);
						for (int32 I = 0; I < Turning.Positions.Num(); ++I)
						{
							const FVector P = Partial.TransformPosition(Turning.Positions[I]);
							if (P.X < 0.) continue;
							const FVector2D Edges = AClimbingCrag::CrackSection(float(P.X), float(P.Z));
							if (I < Turning.DigitStart[0] || I >= Turning.DigitStart[2] || P.Y < Edges.X || P.Y > Edges.Y)
							{
								AddError(FString::Printf(TEXT("Finger entry clips rock at %.1f, left %d down %d turn %.2f vertex %d depth %.3f"),
									Z, bLeft, bDown, Turn, I, P.X));
								return false;
							}
						}
					}
				}
				FHandSurface Hand;
				Shape(Hand, bLeft, FVector4(0., !bFist && !bFinger, bFist, bFinger), Width, 9.f, 1.f, bDown);
				const TArray<FVector> Unloaded = Hand.Positions;
				Hand.SeatJam(PalmWorld, 1., bFist, bLeft != bDown);
				if (bFist)
				{
					TestTrue(TEXT("Knuckles above wrist"), PalmWorld.GetUnitAxis(EAxis::X).Z > .85);
					TestTrue(TEXT("Fist palm faces rock when up and climber when down"), PalmWorld.GetUnitAxis(EAxis::Z).X * (bDown ? 1. : -1.) > .85);
				}
				else if (!bFinger)
				{
					const FVector Thumb = PalmWorld.GetUnitAxis(EAxis::Y) * (bLeft ? 1. : -1.);
					TestTrue(TEXT("Thumb matches selected hand orientation"), Thumb.Z * (bDown ? -1. : 1.) > .7);
				}
				double Left = 100., Right = 100., MaxCompression = 0.;
				double IndexDepth = 0., MiddleDepth = 0., PinkyDepth = -100.;
				for (int32 I = 0; I < Hand.Positions.Num(); ++I)
				{
					const FVector P = PalmWorld.TransformPosition(Hand.Positions[I]);
					MaxCompression = FMath::Max(MaxCompression, FVector::Dist(Hand.Positions[I], Unloaded[I]));
					if (bFinger && I >= Hand.DigitStart[3] && I < Hand.DigitStart[4])
						PinkyDepth = FMath::Max(PinkyDepth, P.X);
					if (P.X < 0.) continue;
					if (bFinger && (I < Hand.DigitStart[0] || I >= Hand.DigitStart[2]))
					{
						AddError(FString::Printf(TEXT("Non-locking vertex %d entered finger crack at %.1f (depth %.2f)"), I, Z, P.X));
						return false;
					}
					if (bFinger)
					{
						double& Depth = I < Hand.DigitStart[1] ? IndexDepth : MiddleDepth;
						Depth = FMath::Max(Depth, P.X);
					}
					const FVector2D Edges = AClimbingCrag::CrackSection(float(P.X), float(P.Z));
					if (P.Y < Edges.X || P.Y > Edges.Y || P.ContainsNaN())
					{
						AddError(FString::Printf(TEXT("Hand intersects crack at %.1f cm, left %d down %d vertex %d depth %.2f Y %.2f (%.2f to %.2f)"), Z, bLeft, bDown, I, P.X, P.Y, Edges.X, Edges.Y));
						return false;
					}
					if (P.X >= 1.5)
					{
						const bool Pinky = I >= Hand.DigitStart[3] && I < Hand.DigitStart[4];
						const bool Index = I >= Hand.DigitStart[0] && I < Hand.DigitStart[1];
						const bool IndexOnLeft = bLeft == bDown;
						if (!bFist || (IndexOnLeft ? Index : Pinky)) Left = FMath::Min(Left, P.Y - Edges.X);
						if (!bFist || (IndexOnLeft ? Pinky : Index)) Right = FMath::Min(Right, Edges.Y - P.Y);
					}
				}
				if (bFinger && !TestTrue(TEXT("Little finger braces outside the slot"), PinkyDepth > -.35)) return false;
				if (bFinger && !TestTrue(TEXT("Index and middle enter beyond the first joint"),
					IndexDepth > 3. && MiddleDepth > 3.)) return false;
				if (Left > .05 || Right > .05 || MaxCompression > .5)
				{
					AddError(FString::Printf(TEXT("Jam at %.1f cm has gaps %.3f, %.3f and compression %.3f cm"),
						Z, Left, Right, MaxCompression));
					return false;
				}
			}
		}

		for (float D = 1.f; D <= 14.f; D += .5f)
		{
			FHandSurface Hand;
			Shape(Hand, bLeft, FVector4(1., 0., 0., 0.), 0.f, D);
			const FTransform Frame = GripTransform(EClimbGrip::Ledge, bLeft, 0., D);
			double Purchase = 0.;
			for (const FVector& P : Hand.Positions)
			{
				Purchase = FMath::Max(Purchase, Frame.TransformPosition(P).X);
			}
			TestTrue(FString::Printf(TEXT("Fingers on %.1f cm shelf"), D),
				Purchase > FMath::Min(6., double(D) - .4) && Purchase < D);
		}
	}
	return true;
}
#endif
