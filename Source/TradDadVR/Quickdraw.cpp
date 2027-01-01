#include "ProtectionRack.h"

namespace Protection
{
namespace
{
// The end of the cable must reach the mouth before a full-width carabiner
// can hang there. Test across the basket, not just down its centreline.
bool ClearsRock(const AClimbingCrag& Wall, const FVector& P, double Margin, int32 HalfWidth)
{
	for (int32 J = -HalfWidth; J <= HalfWidth; ++J)
		if (P.X + Margin > Wall.RockFront(P + double(J) * FVector::RightVector)) return false;
	return true;
}

FVector CableEye(const AClimbingCrag& Wall, const FTransform& Head, const FClimbCrack& Crack)
{
	const FVector CableStart = Head.GetLocation();
	const FVector Free = Head.TransformVectorNoScale(FQuickdraw::Eye);
	const FTransform Frame = Crack.Frame();
	const FVector Into = Crack.InsertionAxis(Frame.InverseTransformPosition(CableStart).Z);
	const FVector Out = -Frame.TransformVectorNoScale(Into) * FQuickdraw::Eye.Size();
	auto Clear = [&](const FVector& Cable)
	{
		if (!ClearsRock(Wall, CableStart + Cable, 1.25, 2)) return false;
		// The cable can cross the outside depth field while it is still
		// between the actual banks. Test the narrow slot in its own frame.
		for (double T : {.25, .5, .75})
		{
			const FVector P = Frame.InverseTransformPosition(CableStart + Cable * T);
			if (Crack.Inset(P) <= 0.) continue;
			const FVector2D Gap = Crack.Section(P.X, P.Z);
			if (P.Y < Gap.X + .2 || P.Y > Gap.Y - .2) return false;
		}
		return true;
	};
	if (Clear(Free)) return CableStart + Free;
	if (!Clear(Out)) return CableStart + Out;
	// Keep the axle or nut fixed. Only flex the cable as far as necessary,
	// without stretching it or moving a lobe off its contact patch.
	double Low = 0., High = 1.;
	FVector Best = Out;
	for (int32 I = 0; I < 6; ++I)
	{
		const double Mid = .5 * (Low + High);
		const FVector Trial = FMath::Lerp(Free, Out, Mid).GetSafeNormal(UE_SMALL_NUMBER, -Frame.GetUnitAxis(EAxis::X)) * Out.Size();
		if (Clear(Trial))
		{
			High = Mid;
			Best = Trial;
		}
		else Low = Mid;
	}
	return CableStart + Best;
}

// Find the lowest clear angle at a sewn eye. Sweep parallel rails across
// the hardware with the same .55 cm radius as the rope. A sharp shelf
// between pivots must stop the link even when both pivots are in air.
FQuat HangLink(const AClimbingCrag& Wall, const FVector& Start, double Length, bool bWeb, bool bLast)
{
	const int32 HalfWidth = bWeb ? 1 : 2;
	auto Clear = [&](const FQuat& Turn)
	{
		const FVector End = Start - Turn.GetAxisZ() * Length;
		// With the gate rotated slightly out of the wall plane the spine
		// projects another half centimetre. Cover the sewn loops too.
		const FVector A = Start + .55 * FVector::ForwardVector;
		const FVector B = End + .65 * FVector::ForwardVector;
		double Along = 0.;
		for (int32 J = -HalfWidth; J <= HalfWidth; ++J)
		{
			const FVector Side = double(J) * FVector::RightVector;
			if (Wall.RopeIntrusion(A + Side, B + Side, Along) > 0.) return false;
		}
		if (bWeb) return ClearsRock(Wall, End, 1.15, 2);
		if (bLast)
		{
			// Keep both rope pins outside, including the back strand when
			// the lower carabiner is lying on a ledge instead of upright.
			const FVector Basket = End + Turn.GetAxisZ() * 1.15;
			const FVector Offset = Turn.RotateVector(FQuickdraw::Front) * .85;
			return Wall.RopeIntrusion(Basket - Offset, Basket + Offset, Along) <= 0.
				&& ClearsRock(Wall, Basket - Offset, .55, 0) && ClearsRock(Wall, Basket + Offset, .55, 0);
		}
		return true;
	};
	if (Clear(FQuat::Identity)) return FQuat::Identity;
	double Low = 0., High = UE_DOUBLE_HALF_PI;
	for (int32 I = 0; I < 7; ++I)
	{
		const double Mid = .5 * (Low + High);
		if (Clear(FQuat(FVector::RightVector, Mid))) High = Mid;
		else Low = Mid;
	}
	return FQuat(FVector::RightVector, High);
}
}

void FPiece::ResolveDraw(const AClimbingCrag& Wall)
{
	if (Location != ELocation::Placed || Hanging.IsSet()) return;
	const FClimbCrack& Crack = Wall.CrackAt(Head.GetLocation());
	FQuickdraw& Pose = Hanging.Emplace(CableEye(Wall, Head, Crack));
	// When even a straight cable cannot clear the slot, feed the upper
	// carabiner out edge-on, with its narrow dimension across the crack.
	if (!ClearsRock(Wall, Pose.Top, 1.1, 2))
	{
		const FVector Across = Crack.LoadsOverLip() ? FVector::RightVector : FVector::UpVector;
		Pose.Upper = FRotationMatrix::MakeFromZY(FVector::ForwardVector, Across).ToQuat()
			* FQuat(FVector::UpVector, FMath::Atan2(FQuickdraw::Side.X, FQuickdraw::Side.Y));
	}
	else Pose.Upper = HangLink(Wall, Pose.Top, FQuickdraw::Bar, false, false);
	Pose.Sling = HangLink(Wall, Pose.UpperEye(), FQuickdraw::Web, true, false);
	Pose.Rotation = HangLink(Wall, Pose.LowerEye(), FQuickdraw::Bar, false, true);
}

bool FQuickdraw::HangFromBolt(const AClimbingCrag& Wall)
{
	// A stiff sewn draw rests against a slab as a unit. Pivot at the
	// hanger so a crimp under the lower eye cannot fold the gate flat.
	// If there isn't room for a hanging draw, try another stud position.
	for (int32 Degrees = 0; Degrees <= 30; Degrees += 3)
	{
		const FQuat Tilt(FVector::RightVector, FMath::DegreesToRadians(double(Degrees)));
		const FVector Up = Tilt.GetAxisZ();
		// Seven one-centimetre rails cover the forged spines, gate hinge,
		// sewn eyes and both rope pins. RopeIntrusion adds .55 cm radius.
		bool bClear = true;
		for (int32 Y = -3; Y <= 3; ++Y)
		{
			double T;
			const FVector Rail = Top + FVector(.85, Y, 0.);
			if (Wall.RopeIntrusion(Rail + .8 * Up, Rail - (Length + .8) * Up, T) <= 0.) continue;
			bClear = false;
			break;
		}
		if (!bClear) continue;
		Upper = Sling = Rotation = Tilt;
		double T;
		if (Wall.RopeIntrusion(Pin(-1.), Pin(1.), T) <= 0.) return true;
	}
	return false;
}
}
