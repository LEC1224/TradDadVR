#pragma once

#include "ClimbCrack.h"

struct FCragWalk;
struct FProcMeshSection;
namespace Crag { struct FSurface; }

namespace Yosemite
{
// Shared height of the joints where the central strip meets both wings.
// A straight edge in cm lets the wings use a coarser longitudinal grid.
inline constexpr float SummitEdge(float X)
{
	return 90000.f + (X - 735.f) * (3000.f / 39265.f);
}

void Summit(Crag::FSurface& Rock, FProcMeshSection& Plants, FCragWalk& WalkMap, EClimbLevel Level);
}
