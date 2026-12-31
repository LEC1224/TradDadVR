#pragma once

#include "CragWall.h"

namespace BirchSlab
{
Crag::FJoint Joint(const Crag::FColumn& Column, float Z, int32 Layer);
void Section(const Crag::FColumn& Column, const Crag::FJoint& Lower, const Crag::FJoint& Upper,
	int32 Step, float& Z, float& Projection, float& Recess);
void Weather(const Crag::FColumn& Column, float Z, float Y, float Weather, float& Relief, float& Shade);
}
