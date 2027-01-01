#include "Protection.h"

namespace Protection
{
TConstArrayView<FSize> Catalogue()
{
	// Saved racks refer to these IDs. Append new sizes here and sort by
	// physical width where displayed, independently of catalogue order.
	static const FSize Sizes[] = {
		{.74,  {164, 87, 152}, false},  {.89, {93, 185, 138}, false},
		{1.05, {187, 188, 195}, false}, {1.23, {223, 186, 121}, false},
		{1.45, {54, 100, 177}, false},  {1.68, {191, 51, 60}, false},
		{1.95, {88, 91, 115}, false},   {2.19, {7, 173, 206}, false},
		{2.45, {232, 167, 57}, false},  {2.78, {210, 206, 204}, false},
		{3.15, {116, 208, 164}, false},

		{2.05, {38, 133, 217}, true},   {2.43, {167, 173, 192}, true},
		{2.86, {119, 72, 196}, true},
		{3.98, {55, 182, 109}, true},   {5.62, {225, 58, 46}, true},
		{7.98, {248, 177, 27}, true},   {11.1, {49, 171, 209}, true},
		{12.35, {154, 164, 186}, true}, {13.65, {110, 75, 189}, true},
		{15., {53, 146, 96}, true},
		{1.47, {228, 119, 43}, true},   {1.74, {76, 195, 164}, true}
	};
	return Sizes;
}

namespace
{
	// A logarithmic spiral has a constant angle between its radius and
	// surface normal. Rotate a rigid sector around the opposite axle.
	constexpr double CamAngle = 13.75 * UE_DOUBLE_PI / 180.;
	const double SpiralRate = FMath::Tan(CamAngle);
	const FSize Unit{1., FColor::White, true};
	const double Base = .5 * Unit.Closed() + Unit.Pivot();
	const double Stroke = .5 * (1. - Unit.Closed());
	const auto Profile = []
	{
		TStaticArray<FVector2D, FSize::ArcSteps + 1> Points;
		const double Sweep = FMath::Loge(1. + Stroke / Base) / SpiralRate;
		for (int32 J = 0; J <= FSize::ArcSteps; ++J)
		{
			const double Arc = Sweep * J / FSize::ArcSteps;
			const double R = Base * FMath::Exp(SpiralRate * Arc) / FMath::Cos(CamAngle);
			Points[J] = FVector2D(R * FMath::Cos(CamAngle + Arc), R * FMath::Sin(CamAngle + Arc));
		}
		return Points;
	}();
}

FLobe::FLobe(const FSize& Size, int32 I, double Pull)
{
	const double Side = Size.Side(I);
	const double Turn = FMath::Loge(1. + (1. - Pull) * Stroke / Base) / SpiralRate;
	double S, C;
	FMath::SinCos(&S, &C, Turn);
	Pivot = FVector(Size.LobeX(I), -Side * Size.Pivot(), 0.);
	Radial = FVector(0., Side * C, S) * Size.Width;
	Tangent = FVector(0., Side * S, -C) * Size.Width;
}

FVector FLobe::Point(int32 Step) const
{
	return Pivot + Profile[Step].X * Radial + Profile[Step].Y * Tangent;
}

TConstArrayView<FVector2D> FSize::NutRim()
{
	static const FVector2D Rim[] = {{-1., -.8}, {-.82, -1.}, {.82, -1.}, {1., -.8},
		{1., .8}, {.82, 1.}, {-.82, 1.}, {-1., .8}};
	return Rim;
}

FVector FSize::NutPoint(double U, double V, double Height) const
{
	const double Taper = Width * (.79 + .21 * Height);
	return {.65 * Taper * U, .5 * Taper * V, (Height - .5) * (Width + .55)};
}

double FFit::Score() const
{
	// A deep placement cannot compensate for a missing contact or a stem
	// pointing across the fall line. Share this measure with the flash.
	return FMath::Clamp(FMath::Min(FMath::Min(Size, Depth), FMath::Min(Contact, Alignment)), 0., 1.);
}

double FFit::HoldChance(const FClimbDifficulty& Rules) const
{
	if (!bSeated) return 0.;
	const double Fit = Score();
	if (!Rules.bRip || Fit >= GreenStart) return 1.;
	const double Yellow = Rules.Yellow / 100.;
	if (Fit < YellowStart) return FMath::Lerp(Rules.Worst / 100., Yellow, Fit / YellowStart);
	return FMath::Lerp(Yellow, 1., (Fit - YellowStart) / (GreenStart - YellowStart));
}

EGrade FFit::Grade() const
{
	if (!bSeated) return EGrade::Bad;
	const double Weakest = Score();
	if (Weakest >= .85) return EGrade::Perfect;
	if (Weakest >= GreenStart) return EGrade::Good;
	if (Weakest >= YellowStart) return EGrade::Okay;
	return EGrade::Bad;
}

FLinearColor Flash(EGrade Grade, float SecondsLeft)
{
	const float T = FMath::SmoothStep(0.f, FlashSeconds, SecondsLeft);
	switch (Grade)
	{
	case EGrade::Perfect: return {T, T, T, T};
	case EGrade::Good: return {.02f * T, T, .07f * T, T};
	case EGrade::Okay: return {T, .8f * T, .01f * T, T};
	default: return {T, .015f * T, .008f * T, T};
	}
}

namespace
{
// Exterior air imposes no lateral constraint. Each point inside the
// opening contributes a range of legal translations across the seam.
struct FClearance
{
	double Left = -1.e6;
	double Right = 1.e6;
	double Depth = 1.e6;
	double Deepest = -1.e6;
	double FarEdge = 0.;
	bool bBlocked = false;

	double Space() const { return Right - Left; }
	bool Fits() const { return !bBlocked && Left <= .0001 && Right >= -.0001; }
	void Intersect(const FClearance& Other)
	{
		Left = FMath::Max(Left, Other.Left);
		Right = FMath::Min(Right, Other.Right);
		Depth = FMath::Min(Depth, Other.Depth);
		Deepest = FMath::Max(Deepest, Other.Deepest);
		bBlocked |= Other.bBlocked;
	}

	// Return whether this point is inside the slot. Nut coverage uses
	// the same wall sample as the clearance test.
	bool Include(const FClimbCrack& Crack, const FVector& P, FVector2D* Walls = nullptr)
	{
		const double D = Crack.Inset(P);
		Depth = FMath::Min(Depth, D);
		Deepest = FMath::Max(Deepest, D);
		if (D < 0.) return false;
		if (P.Z <= 0. || P.Z >= Crack.Height || D > Crack.DepthAt(P.Z))
		{
			bBlocked = true;
			return false;
		}
		const FVector2D Edges = Crack.Section(P.X, P.Z);
		Left = FMath::Max(Left, Edges.X - P.Y);
		Right = FMath::Min(Right, Edges.Y - P.Y);
		if (Walls) *Walls = Edges;
		return D > 0.;
	}
};

FClearance Plate(const FClimbCrack& Crack, const FSize& Size,
	const FTransform& Head, int32 I, double Pull, bool bRejectEarly = false)
{
	const FLobe Lobe(Size, I, Pull);
	FClearance A, B;
	const FVector Edge = Head.GetUnitAxis(EAxis::X) * Size.HalfPlate();
	for (int32 J = 0; J <= FSize::ArcSteps; ++J)
	{
		const FVector P = Head.TransformPosition(Lobe.Point(J));
		A.Include(Crack, P - Edge);
		B.Include(Crack, P + Edge);
		// Additional bearing points only narrow the clearance. A rejected
		// trial needs no contact score, unlike the physical end stops.
		if (bRejectEarly && !A.Fits()) return A;
		if (bRejectEarly && !B.Fits()) return B;
	}
	// Penalise plates resting on a single corner.
	const FVector Transverse = FVector::UpVector ^ Crack.InsertionAxis(Head.GetLocation().Z);
	const bool bRight = (Head.GetUnitAxis(EAxis::Y) | Transverse) * Size.Side(I) > 0.;
	A.FarEdge = bRight ? FMath::Max(A.Right, B.Right) : -FMath::Min(A.Left, B.Left);
	A.Intersect(B);
	return A;
}

FClearance Nut(const FClimbCrack& Crack, const FSize& Size, const FTransform& Head, double* Coverage = nullptr)
{
	FClearance Room;
	const auto Rim = FSize::NutRim();
	// Each pair forms a real bearing face. Sample both ends and the
	// middle, leaving out the four corners cut away by the bevels.
	const double Band = .06 + Size.Width * .065;
	for (int32 H = 0; H <= 4; ++H)
	{
		for (int32 Face = 1; Face < Rim.Num(); Face += 2)
		{
			for (double Fraction : {0., .5, 1.})
			{
				const FVector2D UV = FMath::Lerp(Rim[Face], Rim[(Face + 1) % Rim.Num()], Fraction);
				const FVector P = Head.TransformPosition(Size.NutPoint(UV.X, UV.Y, H * .25));
				FVector2D Walls;
				if (!Room.Include(Crack, P, &Walls) || !Coverage) continue;
				// Count near-bearing patches, separately on each side so one
				// corner against the rock can't masquerade as two flat faces.
				Coverage[0] += 1. - FMath::SmoothStep(.015, Band, P.Y - Walls.X);
				Coverage[1] += 1. - FMath::SmoothStep(.015, Band, Walls.Y - P.Y);
			}
		}
	}
	return Room;
}

FClearance Clearance(const FClimbCrack& Crack, const FSize& Size, const FTransform& Head, const FFit& Fit)
{
	if (!Size.bCam) return Nut(Crack, Size, Head);
	FClearance Room;
	for (int32 I = 0; I < 4; ++I) Room.Intersect(Plate(Crack, Size, Head, I, Fit.Pull[I]));
	return Room;
}

double DepthScore(double Shallowest, double Center, double FullDepth = 3.)
{
	// Clear the chipped bevel, with some rock in front of the outside
	// plate. Very deep placements bury the trigger or wire loop.
	return FMath::Min(FMath::SmoothStep(0., FullDepth, Shallowest), 1. - .65 * FMath::SmoothStep(9., 16., Center));
}

void EvaluateNut(FFit& Fit, const FClimbCrack& Crack, const FSize& Size, const FTransform& Head,
	const FVector& Load)
{
	double Coverage[2] = {};
	const FClearance Here = Nut(Crack, Size, Head, Coverage);
	Fit.bTouching = Here.bBlocked || Here.Left >= -.015 || Here.Right <= .015;
	// Wait for the end of the sweep, not just two nearby faces. On a
	// gentle taper even a small gap can mean centimetres of travel.
	if (!Here.Fits() || Here.Left < -.001 || Here.Right > .001) return;

	// In a smooth through-slot a twisted nut can touch on opposite
	// corners while held. If even its wider pair of faces clears the
	// throat, that contact slips on release and cannot support the wire.
	if (Crack.ClearSpan > 2. * Size.NutPoint(1., 0., 1.).X) return;

	// Test the *remaining* clearance after a short pull. A sideways
	// meander in a parallel crack should not count as a constriction.
	double Neck = 0.;
	for (double Distance : {.6, 1.5, 3.})
	{
		FTransform Next = Head;
		Next.AddToTranslation(Load * Distance);
		const FClearance Below = Nut(Crack, Size, Next);
		if (Below.bBlocked) break;
		Neck = FMath::Max(Neck, -Below.Space());
	}
	Fit.bSeated = Neck > .012 && Here.Depth > -.15;
	Fit.Size = FMath::Clamp(Neck / (.04 * Size.Width), 0., 1.);
	Fit.Contact = FMath::Clamp(FMath::Min(Coverage[0], Coverage[1]) / 5., 0., 1.);
	// Either taper may carry the load. Do not award the same area to a
	// placement resting diagonally on the narrow chamfers between them.
	const FVector Into = Crack.InsertionAxis(Head.GetLocation().Z);
	const FVector Across = Head.InverseTransformVectorNoScale(FVector::UpVector ^ Into);
	Fit.Contact *= FMath::SmoothStep(.73, .94, FMath::Max(FMath::Abs(Across.X), FMath::Abs(Across.Y)));
	// A fully inserted small nut needs less rock in front of its
	// outer face than a wide cam does. Still require clearing the lip.
	Fit.Depth = DepthScore(Here.Depth / Into.X, Crack.Inset(Head.GetLocation()) / Into.X, FMath::Clamp(Size.Width, 1.5, 3.));
}

void EvaluateCam(FFit& Fit, const FClimbCrack& Crack, const FSize& Size, const FTransform& Head, double Trigger)
{
	const FVector Across = Head.GetUnitAxis(EAxis::Y);
	const FVector Into = Crack.InsertionAxis(Head.GetLocation().Z);
	double Least = 1., Most = 0., Depth = 1.e6, Coverage = 1.;
	const double Projection = Across | (FVector::UpVector ^ Into);
	bool bAll = FMath::Abs(Projection) > .52;
	for (int32 I = 0; I < 4; ++I)
	{
		// Each independent spring opens only as far as the wire or the
		// first rock contact permits. The axle never translates to equalise.
		double Lo = Trigger, Hi = 1.;
		FClearance Room = Plate(Crack, Size, Head, I, Lo, Lo < Hi);
		if (!Room.Fits() && Lo < Hi)
		{
			Room = Plate(Crack, Size, Head, I, Hi);
			if (!Room.Fits()) bAll = false;
			else for (int32 Step = 0; Step < 9; ++Step)
			{
				const double Mid = .5 * (Lo + Hi);
				const FClearance Trial = Plate(Crack, Size, Head, I, Mid, true);
				if (Trial.Fits())
				{
					Hi = Mid;
					Room = Trial;
				}
				else Lo = Mid;
			}
		}
		else Hi = Lo;
		Fit.Pull[I] = Hi;
		Least = FMath::Min(Least, Hi);
		Most = FMath::Max(Most, Hi);
		Depth = FMath::Min(Depth, Room.Depth);
		const bool bRight = Projection * Size.Side(I) > 0.;
		const double Gap = bRight ? Room.Right : -Room.Left;
		Fit.bTouching |= Room.bBlocked || Gap < .015;
		bAll &= Gap < .012 && Hi > Trigger + .002;

		Coverage = FMath::Min(Coverage, 1. - FMath::SmoothStep(.025, .24, Room.FarEdge * Into.X));
	}
	Fit.bSeated = bAll;
	// Tipped out leaves no expansion reserve. A very tightly closed
	// cam loses removal clearance, not its ability to hold contact.
	Fit.Size = FMath::Min(FMath::SmoothStep(.06, .53, Least),
		1. - .52 * FMath::SmoothStep(.87, 1., Most));
	Fit.Contact = FMath::Min(Coverage, 1. - FMath::SmoothStep(.10, .64, Most - Least));
	Fit.Depth = DepthScore(Depth / Into.X, Crack.Inset(Head.GetLocation()) / Into.X);
}
}

bool NearOpening(const FClimbCrack& Crack, const FVector& P)
{
	return Crack.IsOpen(P.Z) && FMath::Abs(Crack.OffsetFromSlot(P)) <= 12.;
}

FFit Evaluate(const FClimbCrack& Crack, const FSize& Size, const FTransform& WorldHead, double Trigger)
{
	FFit Fit;
	const FTransform Head = WorldHead.GetRelativeTransform(Crack.Frame());
	const FVector P = Head.GetLocation();
	const double D = Crack.Inset(P);
	Trigger = FMath::Clamp(Trigger, 0., 1.);
	if (Size.bCam) for (double& Pull : Fit.Pull) Pull = Trigger;
	if (D < -Size.Width - 2. || D > Crack.DepthAt(P.Z) || P.Z <= 0. || P.Z >= Crack.Height ||
		!NearOpening(Crack, P)) return Fit;

	// The climber faces +X. Follow the local pitch of the wall when
	// estimating a downward load slightly away from the face.
	const double Slope = FMath::Clamp(Crack.MouthX(P.Z + .5) - Crack.MouthX(P.Z - .5), -.3, .3);
	// At a horizontal lip the cable bends down over the shelf. The part
	// inside the slot pulls outwards, not sideways along the joint.
	const FVector Load = Crack.LoadsOverLip() ? -FVector::ForwardVector : FVector(-.4 - Slope, 0., -1.).GetSafeNormal();
	Fit.Alignment = FMath::SmoothStep(.47, .98, -Head.GetUnitAxis(EAxis::Z) | Load);
	if (Size.bCam) EvaluateCam(Fit, Crack, Size, Head, Trigger);
	else EvaluateNut(Fit, Crack, Size, Head, Load);
	return Fit;
}

void OpenCam(const FClimbCrack& Crack, const FSize& Size, FTransform& WorldHead, double From, double To)
{
	const FTransform Frame = Crack.Frame();
	const FTransform Head = WorldHead.GetRelativeTransform(Frame);
	const FVector Center = Head.GetLocation();
	if (!Size.bCam || To >= From || Crack.Inset(Center) <= 0. || !NearOpening(Crack, Center) ||
		FMath::Abs(Head.GetUnitAxis(EAxis::Y) | (FVector::UpVector ^ Crack.InsertionAxis(Center.Z))) <= .52) return;

	// Expand the opposing springs together until the second wall starts
	// resisting. Only a lobe bearing on rock can displace the axle. Once
	// opposed, the four lobes finish opening independently in Evaluate.
	auto RoomAt = [&](double Pull)
	{
		FFit Envelope;
		for (double& Stop : Envelope.Pull) Stop = Pull;
		return Clearance(Crack, Size, Head, Envelope);
	};
	FClearance Room = RoomAt(To);
	if (Room.Fits() || Room.bBlocked || Room.Depth < 0.) return;
	if (Room.Space() < 0.)
	{
		// A fast release may cross both contacts in a single frame.
		// Bisect wire travel, never the pose or location of the crack.
		Room = RoomAt(From);
		if (!Room.Fits()) return;
		double Low = To, High = From;
		for (int32 Step = 0; Step < 10; ++Step)
		{
			const double Mid = (Low + High) * .5;
			const FClearance Next = RoomAt(Mid);
			if (Next.bBlocked || Next.Space() < 0.) Low = Mid;
			else
			{
				High = Mid;
				Room = Next;
			}
		}
	}
	const double MaxTravel = .5 * (Size.Width - Size.Closed()) * (From - To);
	const double Push = FMath::Clamp(0., Room.Left, Room.Right);
	WorldHead.AddToTranslation(Frame.GetUnitAxis(EAxis::Y) * FMath::Clamp(Push, -MaxTravel, MaxTravel));
}

bool FitsInHand(const FClimbCrack& Crack, const FSize& Size, const FTransform& WorldHead, double Trigger)
{
	const FTransform Head = WorldHead.GetRelativeTransform(Crack.Frame());
	if (Crack.Inset(Head.GetLocation()) < -Size.Width - 2.) return true;
	FFit Shape;
	for (double& Pull : Shape.Pull) Pull = Trigger;
	return Clearance(Crack, Size, Head, Shape).Fits();
}

static bool SlideLocal(const FClimbCrack& Crack, const FSize& Size, const FFit& Fit, FTransform& Head, const FTransform& Goal)
{
	const FTransform Start = Head;
	const double Travel = FVector::Dist(Start.GetLocation(), Goal.GetLocation()) +
		Size.Width * Start.GetRotation().AngularDistance(Goal.GetRotation());
	if (Travel < .00001) return true;
	// Substep controller motion as well as falling nuts. A fast hand can't
	// jump a narrow lip and emerge in a wider pocket behind it.
	const int32 Steps = FMath::Clamp(FMath::CeilToInt(Travel / .45), 1, 64);
	auto Advance = [&](double T)
	{
		FTransform Next;
		Next.Blend(Start, Goal, T);
		if (Crack.Inset(Next.GetLocation()) > -Size.Width - 2.)
		{
			const FClearance Room = Clearance(Crack, Size, Next, Fit);
			if (Room.bBlocked || Room.Space() < 0.) return false;
			// Only displace a colliding surface by its penetration. Never
			// centre a loose piece or move it across the mouth to a slot.
			const double Shift = FMath::Clamp(0., Room.Left, Room.Right);
			const FVector Delta = Next.GetLocation() - Head.GetLocation();
			const double Limit = FMath::Abs(Delta.Y) + .95 * FMath::Sqrt(Delta.X * Delta.X + Delta.Z * Delta.Z);
			if (FMath::Abs(Shift) > Limit + .001) return false;
			Next.AddToTranslation(FVector(0., Shift, 0.));
		}
		Head = Next;
		return true;
	};
	for (int32 I = 1; I <= Steps; ++I)
	{
		double Hi = double(I) / Steps;
		if (Advance(Hi)) continue;
		double Lo = double(I - 1) / Steps;
		for (int32 J = 0; J < 8; ++J)
		{
			const double Mid = .5 * (Lo + Hi);
			if (Advance(Mid)) Lo = Mid;
			else Hi = Mid;
		}
		return false;
	}
	return true;
}

bool Slide(const FClimbCrack& Crack, const FSize& Size, const FFit& Fit, FTransform& Head, const FTransform& Goal)
{
	if (!Crack.IsCross()) return SlideLocal(Crack, Size, Fit, Head, Goal);
	const FTransform Frame = Crack.Frame();
	FTransform Local = Head.GetRelativeTransform(Frame);
	const bool bClear = SlideLocal(Crack, Size, Fit, Local, Goal.GetRelativeTransform(Frame));
	Head = Local * Frame;
	return bClear;
}

bool MoveHeld(const FClimbCrack& Crack, const FSize& Size, const FFit& Fit, FTransform& Head,
	const FTransform& Goal, bool bFromRack)
{
	const FTransform Frame = Crack.Frame();
	FTransform Local = Head.GetRelativeTransform(Frame);
	const FTransform Aim = Goal.GetRelativeTransform(Frame);
	const double Inset = Crack.Inset(Local.GetLocation());
	// A full-size head may start inside the face when lifted off the hip.
	// An adjacent horizontal lip can also overhang the last valid pose.
	// In either case sweep in from air, keeping the height and angle.
	const FVector Retreat(1., Crack.CornerSlope(Local.GetLocation().Z), 0.);
	const double BackOff = Inset + Size.Width + 2.;
	if (BackOff > 0. && (bFromRack || !Clearance(Crack, Size, Local, Fit).Fits()))
		Local.AddToTranslation(-BackOff * Retreat);

	bool bClear = SlideLocal(Crack, Size, Fit, Local, Aim);
	if (!bClear && Size.bCam && Aim.GetLocation().X < Local.GetLocation().X - .001)
	{
		// The wrist can turn faster than the axle can leave a narrow slot.
		// Slide outward at the last legal angle, then finish the turn once
		// there is room. Both legs still sweep all four plates against rock.
		FTransform Out = Local;
		Out.AddToTranslation((Aim.GetLocation().X - Local.GetLocation().X) * Retreat);
		if (SlideLocal(Crack, Size, Fit, Local, Out))
			bClear = SlideLocal(Crack, Size, Fit, Local, Aim);
	}
	// With the stem pointing out of a roof the axle can cross the mouth
	// before any part of the retracted lobes enters it.
	if (!bClear && (Crack.Inset(Local.GetLocation()) < 0. || Clearance(Crack, Size, Local, Fit).Deepest <= .001))
	{
		// The head is still outside. Slide over the mouth with the hand's
		// lateral travel and angle. Even a small wrist turn changes which
		// corner or lobe meets the rock first, so recompute the stand-off.
		const double Push = Clearance(Crack, Size, Aim, Fit).Deepest;
		Local = Aim;
		Local.AddToTranslation(-FMath::Max(0., Push + .001) * FVector(1., Crack.CornerSlope(Aim.GetLocation().Z), 0.));
		// Try the remaining inward stroke now. Sweep the entire throat so
		// a fast slide can't skip a narrow lip and lodge behind it.
		bClear = SlideLocal(Crack, Size, Fit, Local, Aim);
	}
	Head = Local * Frame;
	return bClear;
}
}
