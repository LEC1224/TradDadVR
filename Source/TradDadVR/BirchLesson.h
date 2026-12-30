#pragma once

#include "ClimbRoutes.h"

namespace BirchLesson
{
// The joint heights on Birch are fractions of the local rim, in thousandths.
// The starter ledges alternate across the crack. The same survey positions
// the treads cut into the mesh and the palms of the demonstration hands.
constexpr float Steps[] = {265, 320, 411, 480, 552, 635, 707, 795, 892};
constexpr bool Crimp(int32 Move) { return Move == 2 || Move == 3; }
constexpr double Side(int32 Move) { return Move % 2 ? 1. : -1.; }

// Survey heights at the wide entries, before pulling a nut down.
constexpr int32 SideSeam = 6;
constexpr int32 SmallBlue = 4, BigBlue = 7, Gold = 8, Grey = 9;
constexpr double NutEntries[] = {187., 247., 309., 367., 431.};
constexpr int32 SideEntry = 3;

inline const FClimbCrack& NutSlot(int32 Index)
{
	return Index == SideEntry ? FClimbCrack::All(EClimbLevel::BirchTutorial)[SideSeam] :
		ClimbRoutes::For(EClimbLevel::BirchTutorial)[2].Crack();
}

// First Step runs straight up from the tie-in. Move the master and the
// return strand together so the rope clears the climber's head.
inline double MasterY(const ClimbRoutes::FRoute& Line)
{
	const double Offset = Line.Level == EClimbLevel::BirchTutorial && Line.Seam == 0 ? 44. : 0.;
	return Line.Point(Line.Height()).Y + Offset;
}

inline FVector Palm(int32 Move)
{
	const auto& First = ClimbRoutes::For(EClimbLevel::BirchTutorial)[0];
	return First.Point(First.Height() * Steps[Move] * .001) +
		FVector(Crimp(Move) ? -5. : -6., Side(Move) * 24., -4.);
}
}
