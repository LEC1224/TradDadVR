#pragma once

#include "ProtectionRack.h"

// Give the contact and rope fixtures known copy numbers, independent of
// the player's saved gear and the starter rack.
inline Protection::FLoadout TestRackKit()
{
	Protection::FLoadout Kit;
	for (int32 J = 0; J < Protection::FLoadout::Capacity; ++J) Kit.Add(J % 20, J % 2);
	return Kit;
}
