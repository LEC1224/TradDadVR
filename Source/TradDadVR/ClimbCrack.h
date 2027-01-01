#pragma once

#include "CoreMinimal.h"

enum class EClimbLevel : uint8 { Hallinden, BirchSlab, RavensEdge, BirchTutorial, ElCapitan, Freerider, Haller, Greggered, Josemity, IndianCreek };

// The route selects an entire streamed face. Carry it on each job instead
// of swapping a shared survey while earlier tiles are still being carved.
constexpr bool IsElCap(EClimbLevel Level)
{
	return Level == EClimbLevel::ElCapitan || Level == EClimbLevel::Freerider;
}

// The practice lines have their own seams, but share Birch's rock,
// approach, skyline and scenery seeds.
constexpr EClimbLevel CragOf(EClimbLevel Level)
{
	return Level == EClimbLevel::BirchTutorial ? EClimbLevel::BirchSlab : Level;
}

// The mesh, hands and contact checks use the same meandering 3D seam.
struct FClimbCrack
{
	static constexpr float Depth = 26.f;
	enum class EProfile { Splitter, Fingers, Mixed, Flare, Stepped, Branch, Slab, Arete, Cross, Practice, Yosemite, Greggered, Visor, Parallel, Wingate, Offwidth };

	struct FStation
	{
		float Z, Offset, Width;
		float Relief = 0.f;
		// In a cross joint, Relief is the mouth X. The other end of the
		// section is the measured back of the fold in the generated mesh.
		// In an offwidth, Width is the inner gap and Widen is the
		// extra opening at the lip, before the weathered bevel.
		float Recess = 0.f, Rise = 0.f, Widen = 0.f;
	};

	struct FOpening
	{
		float Start, Finish;
	};

	float X, Y, Height;
	EProfile Profile;
	TConstArrayView<FStation> Path;
	float Bottom = 0.f;
	float End = 0.f;
	// A branch keeps its original Bottom..End segment. Separate openings
	// higher on that panel can lean in entirely different directions.
	TConstArrayView<FOpening> Openings = {};
	TConstArrayView<FOpening> Hairlines = {};
	// In a surveyed course every station gives X relative to the toe.
	bool bSurveyRelief = false;
	// The fine split and the through-crack on the central rib travel
	// together as the whole panel inclines across the upper wall.
	bool bHighwayRib = false;
	// World Z of the surveyed toe. Height is the world Z of the rim.
	// Path, openings and hairlines use distances above this toe.
	float BaseZ = 0.f;
	// A slot on a roof opens up into the stone. Its frame follows
	// the underside instead of the usual horizontal face break.
	const FTransform* SlotFrame = nullptr;
	// Minimum distance between smooth banks through the full depth
	// of a vertical slot. Zero leaves the surveyed surface alone.
	float ClearSpan = 0.f;
	// A corner continues one of its faces into the wall. Slope is the
	// change in Y per cm of inset in X. Start and End are above the toe.
	struct FCorner
	{
		float Start, End, Slope;
	};
	TConstArrayView<FCorner> Corners = {};

	static TConstArrayView<FClimbCrack> All(EClimbLevel Level = EClimbLevel::Hallinden);
	static const FClimbCrack& Nearest(double WorldY, EClimbLevel Level = EClimbLevel::Hallinden);
	static const FClimbCrack& NearestAt(const FVector& P, EClimbLevel Level = EClimbLevel::Hallinden);
	// All contact solvers work in slot coordinates. X goes into the face,
	// Y crosses the opening and Z follows it. Upright slots use world axes.
	bool IsCross() const { return Profile == EProfile::Cross; }
	// Only a transverse lip redirects a downward load out of the
	// opening. A measured upright gap still loads its banks downwards.
	bool LoadsOverLip() const
	{
		return IsCross() && (!SlotFrame || FMath::Abs(SlotFrame->GetUnitAxis(EAxis::Z).Z) < .7);
	}
	FTransform Frame() const
	{
		if (SlotFrame) return *SlotFrame;
		return IsCross() ? FTransform(FQuat(FVector::ForwardVector, -UE_DOUBLE_HALF_PI), FVector(0., Y, 0.))
			: FTransform::Identity;
	}
	double DepthAt(double Z) const;
	bool IsOpen(double Z) const { return Exposure(Z) > 0.f; }
	float Exposure(double Z) const;
	double MouthX(double Z) const;
	double CornerSlope(double Z) const
	{
		if (Corners.IsEmpty()) return 0.;
		const double H = Z - BaseZ;
		for (const FCorner& Corner : Corners)
		{
			const double Run = FMath::Min(H - Corner.Start, Corner.End - H);
			if (Run > 0.) return Corner.Slope * FMath::SmoothStep(0., 100., Run);
		}
		return 0.;
	}
	// Section samples at constant X. Project its width onto the normal
	// by multiplying by the X component of the unit insertion axis.
	FVector InsertionAxis(double Z) const
	{
		const double Slope = CornerSlope(Z);
		return Slope == 0. ? FVector::ForwardVector : FVector(1., Slope, 0.).GetSafeNormal();
	}
	double OffsetFromSlot(const FVector& P) const
	{
		const FVector Mouth = Point(P.Z);
		const FVector Axis = InsertionAxis(P.Z);
		return (P.Y - Mouth.Y) * Axis.X - (P.X - Mouth.X) * Axis.Y;
	}
	double Inset(const FVector& P) const { return P.X - MouthX(P.Z); }
	FVector Point(double Z) const;
	// Lateral movement between survey stations, before lip-scale detail.
	float PathOffset(float Z) const;
	FVector2D Section(double WorldX, double Z) const;

private:
	double CenterY(float H, float Offset) const;
};
