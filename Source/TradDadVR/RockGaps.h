#pragma once

struct FClimbBand;
struct FProcMeshSection;

namespace Crag
{
void IndexGaps(const FProcMeshSection& Surface, FClimbBand& Band);
}
