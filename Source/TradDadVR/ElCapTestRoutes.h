#pragma once

#include "ClimbCrack.h"

namespace ElCap
{
inline void TestRoutes(TArray<FString>& Names, TArray<FString>& Commands)
{
	Names.Add(TEXT("Nose"));
	Names.Add(TEXT("FreeRider"));
	Commands = Names;
}

inline EClimbLevel TestRoute(const FString& Name)
{
	return Name == TEXT("FreeRider") ? EClimbLevel::Freerider : EClimbLevel::ElCapitan;
}
}
