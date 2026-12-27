#pragma once

#include "CoreMinimal.h"

namespace Greggered
{
// Both banks, in world Y. Height is measured from the toe of this seam.
FVector2D NutSection(double Center, float Height, float SeamY, float Recess, float Width, float Exposure);
}
