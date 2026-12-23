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
	};

	float X, Y, Height;
	EProfile Profile;
	TConstArrayView<FStation> Path;
	float Bottom = 0.f;
	float End = 0.f;

	static TConstArrayView<FClimbCrack> All(EClimbLevel Level = EClimbLevel::Hallinden);
	static const FClimbCrack& Nearest(double WorldY, EClimbLevel Level = EClimbLevel::Hallinden);
	static const FClimbCrack& NearestAt(const FVector& P, EClimbLevel Level = EClimbLevel::Hallinden);
	bool IsOpen(double Z) const { return Profile != EProfile::Branch || (Z > Bottom && Z < End); }
	float Exposure(double Z) const;
	double MouthX(double Z) const;
	double Inset(const FVector& P) const { return P.X - MouthX(P.Z); }
	FVector Point(double Z) const;
	FVector2D Section(double WorldX, double Z) const;
};
