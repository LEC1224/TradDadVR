#pragma once

#include "CoreMinimal.h"

enum class EClimbLevel : uint8 { Hallinden, BirchSlab, RavensEdge };

// The mesh, hands and contact checks use the same meandering 3D seam.
struct FClimbCrack
{
	static constexpr float Depth = 26.f;
	enum class EProfile { Splitter, Fingers, Mixed, Flare, Stepped, Branch, Slab, Arete };

	struct FStation
	{
		float Z, Offset, Width;
		float Relief = 0.f;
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

	static TConstArrayView<FClimbCrack> All(EClimbLevel Level = EClimbLevel::Hallinden);
	static const FClimbCrack& Nearest(double WorldY, EClimbLevel Level = EClimbLevel::Hallinden);
	static const FClimbCrack& NearestAt(const FVector& P, EClimbLevel Level = EClimbLevel::Hallinden);
	bool IsOpen(double Z) const { return Exposure(Z) > 0.f; }
	float Exposure(double Z) const;
	double MouthX(double Z) const;
	double Inset(const FVector& P) const { return P.X - MouthX(P.Z); }
	FVector Point(double Z) const;
	FVector2D Section(double WorldX, double Z) const;
};
