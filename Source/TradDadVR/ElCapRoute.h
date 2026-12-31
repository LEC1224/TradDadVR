#pragma once

#include "ElCap.h"
#include "ClimbCrack.h"

namespace Crag { struct FJoint; }

namespace ElCap
{
// Reference positions on the unwarped wall. At each elevation all the
// columns follow the same lateral drift as the rock between the joints.
inline constexpr float Seams[] = {-1190, -690, -385, -177, 0, 187, 502, 1020};
inline constexpr int32 Main = 4;
inline constexpr int32 Interval = 4;
inline constexpr int32 Samples = int32(Height) / Interval + 1;
TConstArrayView<FClimbCrack> Survey(EClimbLevel Level = EClimbLevel::ElCapitan);

// The line disappears at the foot of a traverse and resumes on the
// other side. Z marks a horizontal joint, rather than a diagonal crack.
struct FTraverse
{
	float Z, FromY, ToY, X, RoofDepth;
};
inline constexpr FTraverse GreatRoof{69346, -846, -454, 68, 296};
TConstArrayView<FTraverse> Traverses(EClimbLevel Level);

enum class EMove : uint8 { Crack, Slab, Edges, Scars, Wide, Jugs };
EMove MoveAt(EClimbLevel Level, float Z, float Margin = 0.f);

// Exfoliation sheets turn back across the wall in plan. The signed
// bank gives the side carrying the sheet. All dimensions are in cm.
struct FFlake
{
	float Base, Crown, Bank, Clearance, Thickness;

	float Cover(float Z) const
	{
		return FMath::SmoothStep(Base, Base + 217.f, Z) * (1.f - FMath::SmoothStep(Crown - 147.f, Crown, Z));
	}
};
const FFlake* FlakeAt(EClimbLevel Level, float Z);

// A broad dihedral and a deep, narrow cleft have different sections.
// Bias is the difference of the two plane inclinations across the seam.
struct FCorner
{
	float Amount = 0.f, Bias = 0.f;
	bool bCleft = false;
};
FCorner CornerAt(EClimbLevel Level, float Z);
void Rake(float Y, const Crag::FJoint& Bed, int32 Step, float& Z, float& Projection);

// Uniform stations keep a cam trial or rope contact independent of pitch
// number. A stance has two mouths at the same Z. Recess holds the step from
// the lip to the rear wall, which belongs only to the outgoing interval.
inline FClimbCrack::FStation Read(const FClimbCrack& Crack, double Z)
{
	const double H = FMath::Clamp(Z, 0., double(Height)) / Interval;
	const int32 I = FMath::Min(int32(H), Samples - 2);
	const auto& A = Crack.Path[I];
	const auto& B = Crack.Path[I + 1];
	const float T = float(H - I);
	return {float(Z), FMath::Lerp(A.Offset, B.Offset, T), FMath::Lerp(A.Width, B.Width, T),
		FMath::Lerp(A.Relief + (T > 0.f ? A.Recess : 0.f), B.Relief, T), 0.f,
		FMath::Lerp(A.Rise, B.Rise, T), FMath::Lerp(A.Widen, B.Widen, T)};
}

// Measure the fracture between its two walls at the actual insertion
// depth. Rise carries exposure, Widen the change in width towards the back.
inline FVector2D Opening(const FClimbCrack& Crack, const FClimbCrack::FStation& S, double WorldX)
{
	const float Depth = FMath::Max(0.f, float(WorldX - S.Relief));
	const float Bevel = 1.18f * FMath::Max(0.f, 1.f - Depth / 1.5f);
	const float T = FMath::Clamp((Depth - 1.5f) / (FClimbCrack::Depth - 1.5f), 0.f, 1.f);
	const float Pocket = T * (1.f - T) * S.Widen;
	const float Width = FMath::Max(.36f, S.Width + Bevel + T * S.Widen + .58f * Pocket);
	const double Half = .5 * S.Rise * Width;
	const double C = Crack.Y + S.Offset + .52f * Pocket * S.Rise;
	return {C - Half, C + Half};
}
}
