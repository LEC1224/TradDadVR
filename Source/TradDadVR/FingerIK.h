#pragma once

#include "CoreMinimal.h"

namespace FingerIK
{
// All positions are relative to the finger base in unmirrored hand space.
// The finger extends along +X and curls toward -Z. Back is the nail normal.
void Solve(const FVector& Lengths, const FVector& Target, const FVector& PadDirection,
	FVector& First, FVector& Second, FVector& Tip, FVector& Back);
}
