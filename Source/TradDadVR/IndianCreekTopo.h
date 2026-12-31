#pragma once

#include "CoreMinimal.h"

struct FBookPrint;

namespace IndianCreek
{
// The shelf book, the field guide and the selected line share a projection.
// The middle five pitches sit below the shoulders of the two outer towers.
struct FTopoPlate
{
	float Left, Top, Width, Height;
	enum class EDetail { Rock, Cover, Numbered };
	FVector2f At(double Y, double Z) const;
	void Draw(FBookPrint& Page, EDetail Detail) const;
};
}
