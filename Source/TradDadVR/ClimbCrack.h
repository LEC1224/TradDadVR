#pragma once

#include "CoreMinimal.h"

// Each seam has a fixed mouth depth but can wander, pinch and flare with
// height. The mesh, hands and contact checks all use the same cross-section.
struct FClimbCrack
{
	static constexpr float Depth = 26.f;
	enum class EProfile { Splitter, Fingers, Mixed, Flare, Stepped };

	float X, Y, Height;
	EProfile Profile;

	static TConstArrayView<FClimbCrack> All();
	static const FClimbCrack& Nearest(double WorldY);
	FVector Point(double Z) const;
	FVector2D Section(double WorldX, double Z) const;
};
