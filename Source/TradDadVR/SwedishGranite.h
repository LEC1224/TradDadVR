#pragma once

#include "CragWall.h"

namespace SwedishGranite
{
// A short, irregular bevel between intersecting planes.
void Bevel(const Crag::FColumn& C, const Crag::FJoint& Lower, const Crag::FJoint& Upper,
	int32 Step, float& Z, float& Projection, float& Recess);
void Outcrops(Crag::FSurface& Mesh, FClimbBand& Band, EClimbLevel Level);
}
