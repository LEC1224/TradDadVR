#pragma once

#include "CragWall.h"

namespace Crag
{
void SmoothFolds(TArray<FProcMeshVertex>& V, int32 Rows, const FColumn* Columns, int32 BridgeRow);
}
