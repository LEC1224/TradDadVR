#include "ClimbCrack.h"

#include "Algo/BinarySearch.h"
#include "ClimbLedges.h"
#include "ElCapRoute.h"

TConstArrayView<FClimbCrack> FClimbCrack::All(EClimbLevel Level)
{
	if (Level == EClimbLevel::ElCapitan) return ElCap::Survey();

	// Survey stations in cm give height, lateral offset and aperture just
	// behind the mouth. Closely spaced changes put necks between wider pods.
	static constexpr FStation West[] = {
		{0, 29, 4}, {112, 6, 6}, {124, 9, 3}, {146, 12, 6}, {213, -14, 8},
		{237, -36, 5}, {253, -37, 2}, {296, -41, 5}, {372, 23, 3},
		{398, 20, 6}, {521, 14, 7}, {539, 5, 3}, {548, -5, 6}, {596, -8, 4},
		{716, -58, 2}, {756, -54, 7}, {802, -66, 4}, {844, -46, 6}, {905, -50, 5},
		{1165, 5, 4}, {1378, 24, 7}, {1455, 11, 3}, {1639, 8, 6}, {1968, -50, 8},
		{2114, -39, 4}, {2456, 25, 5}, {2607, 17, 7}, {2659, 7, 4}, {2973, -64, 8},
		{3225, -55, 5}, {3498, -1, 3}, {3767, 22, 7}, {4020, -21, 4}, {4153, -44, 5},
		{4411, -30, 2}, {4623, 12, 4}, {4878, 26, 7}, {5236, -55, 4}, {5469, -38, 6},
		{5701, 9, 5}, {5905, -14, 8}
	};
	static constexpr FStation Thin[] = {
		{0, -67, 1}, {126, -59, 2.4f}, {138, -54, 1.4f}, {163, -40, 2.8f},
		{217, -43, 2}, {236, -39, 4.8f}, {258, -36, 4}, {271, -26, 1.7f},
		{354, 10, 2.6f}, {383, 6, 2}, {408, 19, 4}, {448, 24, 2},
		{482, 7, 1}, {566, -3, 2.4f}, {643, 40, 4}, {663, 43, 1.6f},
		{715, 38, 2}, {798, 17, .9f}, {901, 37, 1}, {982, 42, .8f},
		{1151, 19, 2}, {1345, -15, 2.4f}, {1487, -34, 4.5f}, {1557, -29, 1.8f},
		{1853, 7, 3}, {2074, 25, 1.6f}, {2241, 6, 4}, {2497, -38, 2.4f},
		{2718, -8, 4}, {3106, -12, 2}, {3326, 16, 1.5f}, {3450, 7, 4.5f},
		{3658, -29, 2.6f}, {3886, -15, 1}, {4199, 29, 2}, {4351, 25, 4},
		{4565, -13, 3}, {4761, -32, 1.6f}, {4991, 1, 2.4f}, {5045, 4, 4.6f},
		{5358, 29, 1.9f}, {5540, 1, 3}, {5811, -36, 4}, {5982, -25, 2}
	};
	static constexpr FStation Centre[] = {
		{0, 17, 0}, {52, 4, 0}, {66, 6, 0}, {96, 0, 0}, {277, 0, 0},
		{290, -11, 0}, {334, -11, 0}, {345, -18, 0}, {362, -18, 0},
		{376, -5, 0}, {397, -5, 0}, {405, 0, 0}, {490, 0, 0},
		{501, 10, 0}, {518, 10, 0}, {529, 17, 0}, {573, 17, 0},
		{588, 6, 0}, {604, 6, 0}, {615, 0, 0}, {659, 0, 0},
		{673, -12, 0}, {715, -12, 0}, {728, 0, 0}, {825, 0, 0},
		{838, 9, 0}, {882, 9, 0}, {896, 17, 0}, {913, 17, 0}, {925, 0, 0},
		// After the right arch pinches out, trend left along the flake.
		// The stations through solid rock guide the cross joints, so the
		// next opening can begin off to the side of the previous one.
		{1000, 0, 5.284f}, {1090, 0, 4.2f}, {1195, 1, 4.7f}, {1320, 20, 7.7f},
		{1400, 32, 5.2f}, {1475, 9, 0}, {1580, -30, 4.8f}, {1672, -40, 4.9f},
		{1750, -36, 4.3f}, {1900, -9, 7.9f}, {1996, -25, 4.4f}, {2050, -29, 4.1f},
		{2160, -3, 0}, {2260, 29, 4.6f}, {2385, 2, 5}, {2500, 0, 4.4f},
		// Cross the shield to the right. A short roof leads back left.
		{2610, 1, 4.8f}, {2700, -2, 4.3f}, {2811, -19, 4.9f}, {2888, -30, 7.8f},
		{2995, -46, 8.2f}, {3060, -37, 0}, {3150, -12, 0}, {3265, 28, 0},
		{3350, 48, 4.8f}, {3460, 29, 5.1f}, {3545, 12, 4.3f}, {3700, 6, 4.7f},
		{3795, 22, 4.4f}, {3887, 38, 7.5f}, {3998, 43, 8.2f}, {4030, 37, 6.9f},
		{4170, -17, 5}, {4260, -23, 4.3f}, {4395, 0, 4.8f}, {4500, 0, 4.4f},
		// Two isolated ribs separated by shorter sections of face climbing.
		{4590, 0, 5.1f}, {4685, 1, 4.6f}, {4800, 20, 4.2f}, {4915, 32, 5},
		{4985, 14, 0}, {5070, -11, 0}, {5170, -41, 4.8f}, {5250, -28, 4.3f},
		{5340, -18, 5.2f}, {5450, -35, 7.6f}, {5530, -43, 7.8f}, {5660, -2, 0},
		{5720, 15, 4.9f}, {5880, 0, 4.3f}, {6000, 0, 4.8f}
	};
	static constexpr FStation Hands[] = {
		{0, -38, 1}, {113, -38, 2}, {151, -17, 4}, {252, -24, 4.7f}, {266, -20, 2.6f},
		{292, -1, 5.2f}, {328, 6, 4}, {356, 4, 2.2f}, {384, 10, 4.6f},
		{463, -24, 4.4f}, {484, -26, 2.3f}, {503, -22, 5}, {614, -14, 4},
		{713, 31, 4.6f}, {746, 28, 2}, {771, 12, 5}, {835, 13, 4}, {956, -12, 4.6f},
		{1150, -38, 4}, {1348, -17, 5}, {1497, 16, 2.5f}, {1630, 38, 4.2f},
		{1875, 10, 5}, {2110, -30, 4.4f}, {2377, -19, 2.2f}, {2450, -13, 4.5f},
		{2710, 36, 5}, {2875, 21, 4}, {3080, -24, 4.6f}, {3182, -29, 2},
		{3420, 6, 4.1f}, {3620, 25, 4.9f}, {3867, -17, 4.5f}, {4000, -30, 3},
		{4280, 9, 5}, {4480, 40, 4.4f}, {4680, 15, 4}, {4740, 12, 2.6f},
		{4935, -18, 5.2f}, {5175, -31, 4.2f}, {5314, -2, 2}, {5428, 20, 4.5f},
		{5635, 41, 5}, {5900, -3, 4.3f}, {5956, -5, 4.8f}
	};
	static constexpr FStation East[] = {
		{0, 99, 3}, {91, 62, 6}, {108, 48, 4}, {134, 46, 9}, {167, 47, 8},
		{205, 57, 4}, {225, 57, 7}, {309, 11, 6}, {378, 6, 9}, {431, 14, 5},
		{469, -17, 2}, {493, -8, 7}, {542, 3, 9}, {638, -36, 4}, {707, -31, 7},
		{745, -10, 3}, {762, -12, 8}, {836, -51, 6}, {891, -59, 8}, {1034, -95, 4},
		{1330, -29, 7}, {1570, 18, 8}, {1845, 54, 4}, {1950, 44, 9}, {2100, 13, 7},
		{2350, -35, 5}, {2589, -58, 9}, {2690, -37, 8}, {2870, -14, 4}, {3100, 30, 6},
		{3350, 62, 9}, {3482, 44, 4}, {3741, -7, 7}, {3950, 13, 8}, {4185, -34, 4},
		{4310, -57, 8}, {4510, -29, 6}, {4850, 36, 4}, {5095, 7, 8}, {5370, 52, 9},
		{5585, 25, 5}, {5815, -8, 8}, {6034, -45, 6}
	};
	// Several short flakes share a vertical panel. The fourth coordinate
	// measures setback in X, so a flake can wrap onto the face of a rib.
	// Hold the original endpoint until the lower branch fades into the rock.
	static constexpr FStation LowFlake[] = {
		{139, -65, 1}, {195, -39, 3.2f}, {211, -39, 1.3f}, {232, -34, 3.7f},
		{290, 21, 4.3f}, {325, 29, 2.2f}, {359, 24, 4}, {437, 64, 1.5f}, {572, 64, 1.5f},
		{1000, 0, 0}, {1330, -49, 1, -8}, {1466, -32, 4.7f, -21}, {1570, -4, 5, -24},
		{1613, 10, 2, -24}, {1718, 21, 4, -15}, {1885, 48, 1, 8},
		{2695, 57, 2, 15}, {2809, 14, 3.5f, 4}, {2873, 10, 2, 7}, {3010, -33, 1, 12},
		{3958, 50, 1, -14}, {4150, 7, 5, -32}, {4178, 7, 2.4f, -33},
		{4222, -2, 4, -31}, {4415, -45, 7, -22}, {4550, -48, 1, -6},
		{5175, -52, 1, 6}, {5320, -5, 3, 22}, {5469, 16, 5, 14}, {5570, 56, 1}
	};
	static constexpr FStation HighFlake[] = {
		{490, -43, 1.8f}, {529, -34, 2.1f}, {558, -3, 4.5f}, {594, 11, 4},
		{605, 6, 1.5f}, {651, 17, 2.6f}, {692, 55, 1.7f}, {777, 68, 1}, {912, 68, 1},
		{1000, 0, 0}, {1180, -26, 1, 13}, {1322, 27, 4.6f, 26}, {1387, 28, 2, 23},
		{1442, 46, 3.9f, 18}, {1560, 68, 1, 2}, {1890, 4, 1, -24},
		{1995, 46, 4, -18}, {2132, 53, 5, -14}, {2200, 36, 2, -17}, {2260, 30, 1, -21},
		{2775, -17, 1, 17}, {2934, 17, 4, 8}, {3037, 44, 5, 3}, {3140, 46, 4, -12},
		{3210, 23, 1, -15}, {3546, 51, 1, -34}, {3632, 29, 5, -29},
		{3800, -15, 7.3f, -17}, {3886, -15, 4, -7}, {3921, -24, 1.4f, -6},
		{4770, 43, 1, 7}, {4867, 15, 2.3f, 15}, {4972, -4, 4.1f, 23}, {5045, -30, 1, 15},
		{5410, 15, 1, -12}, {5540, 48, 4.7f, -18}, {5660, 31, 4, -11}, {5735, 11, 1}
	};
	static constexpr FStation Shield[] = {
		{301, -84, 1.3f}, {433, -66, 4.6f}, {494, -31, 2}, {508, -17, 3},
		{549, -7, 4.3f}, {614, -15, 2.7f}, {646, 5, 4}, {722, 62, 1.7f}, {857, 62, 1.7f},
		{1000, 0, 0}, {1575, 59, 1, 18}, {1678, 16, 4, 3}, {1803, -9, 5.2f, -14},
		{1965, -55, 1, -24}, {2220, -51, 1, -11}, {2394, -13, 2, 8}, {2490, 36, 1, 17},
		{2790, 56, 1, 21}, {2920, 32, 4.5f, 10}, {2978, 12, 2, -1}, {3044, 9, 4, -9},
		{3210, -27, 5.1f, -28}, {3352, -62, 3.8f, -23}, {3478, -49, 1, -5},
		{4090, -73, 1, 17}, {4260, -40, 4.6f, 31}, {4352, 4, 1, 25},
		{4820, -43, 1, -18}, {4985, 14, 4.5f, -37}, {5149, 38, 4.3f, -31},
		{5200, 33, 2, -30}, {5270, 48, 7, -20}, {5390, 70, 1, -5}
	};

	// Stagger the tips across panels. The left arch breaks into flakes,
	// the right splitter disappears behind the shield, and only a few
	// joints reach the crest. Heights beyond each rim keep its slot open.
	static constexpr FOpening WestRuns[] = {
		{-100, 1590}, {1938, 2230}, {3150, 4202}, {4330, 4980}, {5440, 6005}
	};
	static constexpr FOpening LowRuns[] = {{1330, 1885}, {2695, 3010}, {3958, 4550}, {5175, 5570}};
	static constexpr FOpening ThinRuns[] = {
		{-100, 1282}, {1420, 2120}, {2290, 3280}, {3604, 3760}, {4055, 4444}, {4875, 5220}, {5532, 5830}
	};
	static constexpr FOpening HighRuns[] = {
		{1180, 1560}, {1890, 2260}, {2775, 3210}, {3546, 3921}, {4770, 5045}, {5410, 5735}
	};
	static constexpr FOpening CentreRuns[] = {
		{-100, 1420}, {1580, 2050}, {2260, 3000}, {3350, 4030}, {4170, 4930}, {5170, 5530}, {5720, 6200}
	};
	static constexpr FOpening HandRuns[] = {
		{-100, 1770}, {1930, 2235}, {2670, 3550}, {3750, 4410}, {4720, 5180}, {5650, 6040}
	};
	static constexpr FOpening ShieldRuns[] = {{1575, 1965}, {2220, 2490}, {2790, 3478}, {4090, 4352}, {4820, 5390}};
	static constexpr FOpening EastRuns[] = {{-100, 1160}, {1760, 2680}, {3290, 3850}, {4400, 4670}, {5300, 5910}};
	// Small, isolated seams in the solid stretches between larger flakes.
	static constexpr FOpening LeftThin[] = {{805, 890}, {2225, 2310}, {4740, 4814}};
	static constexpr FOpening NearThin[] = {{114, 206}, {896, 972}, {2510, 2590}, {4180, 4260}};
	static constexpr FOpening RightThin[] = {{127, 209}, {836, 913}, {2560, 2630}, {5560, 5650}};
	static const FClimbCrack Cracks[] = {
		{-76.f, -561.f, 5905.f, EProfile::Stepped, West, 0, 0, WestRuns},
		{-81.f, -414.f, 5957.f, EProfile::Branch, LowFlake, 139, 437, LowRuns, LeftThin},
		{ 24.f, -258.f, 5982.f, EProfile::Fingers, Thin, 0, 0, ThinRuns},
		{-11.f, -158.f, 5999.f, EProfile::Branch, HighFlake, 490, 777, HighRuns, NearThin},
		{  0.f,    0.f, 6000.f, EProfile::Mixed, Centre, 0, 0, CentreRuns},
		{-32.f,  189.f, 5956.f, EProfile::Splitter, Hands, 0, 0, HandRuns},
		{-66.f,  352.f, 5983.f, EProfile::Branch, Shield, 301, 722, ShieldRuns, RightThin},
		{-38.f,  524.f, 6034.f, EProfile::Flare, East, 0, 0, EastRuns}
	};

	// Birch Slab. An open hand crack arcs right past the low steps.
	// The narrower left line and a flake above it offer a shorter exit.
	static constexpr FStation Birch[] = {
		{0, -21, 3}, {91, -6, 4.4f}, {152, 0, 4.8f}, {204, 2, 4.1f},
		{271, 17, 5.2f}, {324, 21, 4.3f}, {389, 40, 4.7f}, {442, 52, 4.1f},
		{493, 52, 5.2f}, {556, 39, 4.3f}, {632, 41, 5}, {700, 46, 4.5f}
	};
	static constexpr FStation Ramp[] = {
		{0, 26, 6}, {112, 9, 4.4f}, {211, -8, 3.8f}, {257, -6, 2},
		{333, 19, 3.6f}, {391, 24, 4.8f}, {445, 14, 2}, {519, 38, 4}, {663, 42, 4.5f}
	};
	static constexpr FStation Spur[] = {
		{262, -34, 1}, {313, -22, 3.8f}, {377, -16, 5}, {417, 3, 2},
		{428, 7, 4.1f}, {505, 13, 4}, {578, 31, 1}
	};
	static const FClimbCrack Slab[] = {
		{ 52, -640, 518, EProfile::Stepped, West},
		{ 31, -474, 556, EProfile::Branch, LowFlake, 139, 437},
		{-24, -285, 637, EProfile::Slab, Ramp},
		{-11, -142, 663, EProfile::Branch, Spur, 262, 578, {}, {NearThin, 1}},
		{  0,    0, 700, EProfile::Slab, Birch},
		{ 49,  228, 676, EProfile::Stepped, West},
		{ 61,  411, 642, EProfile::Branch, Spur, 262, 578, {}, {RightThin, 1}},
		{-15,  570, 595, EProfile::Flare, East}
	};

	// A parallel cam slot and a nut taper within reach of the ground,
	// then hand, fist and finger widths with room for a handoff between.
	static constexpr FStation Practice[] = {
		{0, -21, 3}, {91, -6, 4.4f}, {111, -4, 4.6f}, {147, -4, 4.6f},
		{165, 2, 1.7f}, {174, 2, 1.7f}, {185, 2, 3.8f}, {204, 2, 4.5f},
		{271, 17, 4.6f}, {294, 19, 7.8f}, {354, 24, 7.8f}, {374, 32, 4.5f},
		{400, 42, 4.5f}, {422, 49, 2.3f}, {454, 49, 2.3f}, {475, 52, 4.6f},
		{493, 52, 5.2f}, {556, 39, 4.3f}, {632, 41, 5}, {700, 46, 4.5f}
	};
	static const TArray<FClimbCrack> Lesson = [] {
		TArray<FClimbCrack> Line(Slab, UE_ARRAY_COUNT(Slab));
		Line[4].Profile = EProfile::Practice;
		Line[4].Path = Practice;
		return Line;
	}();

	// Raven's Edge. Follow a shallow overhang left onto the projecting
	// rib, then work back right. A third fist band guards the upper prow.
	static constexpr FStation Raven[] = {
		{0, 20, 7}, {94, 3, 5}, {191, 0, 4.3f}, {248, -10, 4.9f},
		{298, -24, 7.7f}, {411, -29, 8.4f}, {464, -41, 4.6f}, {523, -57, 4.2f},
		{606, -61, 5.1f}, {669, -45, 4.5f}, {722, -43, 7.8f}, {813, -18, 8.6f},
		{901, -9, 7.6f}, {954, -12, 4.4f}, {1027, -32, 4.8f}, {1109, -33, 4.2f},
		{1170, -17, 5.1f}, {1246, -6, 4.4f}, {1300, -6, 5},
		{1390, 7, 4.4f}, {1470, 18, 5}, {1545, 31, 7.8f}, {1630, 35, 8.2f},
		{1705, 29, 7.5f}, {1780, 17, 4.9f}, {1870, 3, 4.4f}, {1930, 1, 5}, {2000, 0, 4.6f}
	};
	static constexpr FStation Crest[] = {
		{0, -17, 2}, {195, 4, 4.2f}, {256, 21, 4.8f}, {318, 7, 2},
		{425, -34, 5}, {575, -35, 7}, {684, -9, 3}, {780, 16, 4.5f},
		{890, 4, 1.8f}, {975, -30, 4.8f}, {1032, -37, 4}, {1195, -12, 4.6f},
		{1360, -18, 3}, {1410, -12, 4.4f}, {1580, 21, 4.8f},
		{1710, 12, 2.1f}, {1790, 5, 4.1f}, {1895, -12, 5}
	};
	static constexpr FStation Feather[] = {
		{708, -48, 1}, {799, -22, 4}, {834, -16, 2}, {870, 1, 4.7f},
		{936, -5, 4.2f}, {991, 21, 1.8f}, {1128, 43, 2}
	};
	static const FClimbCrack Edge[] = {
		{-84, -668, 1654, EProfile::Flare, East},
		{-23, -450, 1760, EProfile::Branch, Shield, 301, 722},
		{ 37, -318, 1838, EProfile::Splitter, Crest},
		{ 55, -184, 1914, EProfile::Branch, Feather, 708, 1128, {}, {NearThin, 1}},
		{  0,    0, 2000, EProfile::Arete, Raven},
		{ 82,  154, 1895, EProfile::Stepped, Crest},
		{ 34,  324, 1731, EProfile::Branch, LowFlake, 139, 437, {}, {LeftThin, 1}},
		{-36,  502, 1591, EProfile::Fingers, Thin}
	};
	switch (Level)
	{
	case EClimbLevel::BirchSlab: return Slab;
	case EClimbLevel::BirchTutorial: return Lesson;
	case EClimbLevel::RavensEdge: return Edge;
	default: return Cracks;
	}
}

const FClimbCrack& FClimbCrack::Nearest(double WorldY, EClimbLevel Level)
{
	const auto Cracks = All(Level);
	const FClimbCrack* Best = &Cracks[0];
	for (const FClimbCrack& Crack : Cracks)
	{
		if (FMath::Abs(WorldY - Crack.Y) < FMath::Abs(WorldY - Best->Y)) Best = &Crack;
	}
	return *Best;
}

const FClimbCrack& FClimbCrack::NearestAt(const FVector& P, EClimbLevel Level)
{
	const FClimbCrack* Best = nullptr;
	double Closest = UE_DOUBLE_BIG_NUMBER;
	for (const FClimbCrack& Crack : All(Level))
	{
		if (!Crack.IsOpen(P.Z)) continue;
		const double Distance = FMath::Abs(P.Y - Crack.Point(P.Z).Y);
		if (Distance < Closest)
		{
			Best = &Crack;
			Closest = Distance;
		}
	}
	return Best ? *Best : Nearest(P.Y, Level);
}

float FClimbCrack::Exposure(double Z) const
{
	if (Profile == EProfile::Yosemite) return Z < 0. || Z > Height ? 0.f : ElCap::Read(*this, Z).Rise;
	if (IsCross()) return Z >= 0. && Z <= Height ? 1.f : 0.f;
	auto Taper = [Z](float Start, float Finish)
	{
		return FMath::SmoothStep(Start, Start + 22.f, float(Z)) *
			(1.f - FMath::SmoothStep(Finish - 29.f, Finish, float(Z)));
	};
	for (const FOpening& Run : Hairlines)
		if (Z >= Run.Start && Z <= Run.Finish) return Taper(Run.Start, Run.Finish);
	if (Profile == EProfile::Branch && Z <= End) return Taper(Bottom, End);
	if (Openings.IsEmpty()) return Profile == EProfile::Branch ? 0.f : 1.f;
	for (const FOpening& Run : Openings)
	{
		if (Z <= Run.Start) break;
		if (Z < Run.Finish) return Taper(Run.Start, Run.Finish);
	}
	return 0.f;
}

static FClimbCrack::FStation Interpolate(TConstArrayView<FClimbCrack::FStation> Path, float Z)
{
	const int32 I = Algo::LowerBoundBy(Path, Z, &FClimbCrack::FStation::Z);
	if (I == 0) return Path[0];
	if (I == Path.Num()) return Path.Last();
	const auto& A = Path[I - 1];
	const auto& B = Path[I];
	const float T = (Z - A.Z) / (B.Z - A.Z);
	return {Z, FMath::Lerp(A.Offset, B.Offset, T), FMath::Lerp(A.Width, B.Width, T),
		FMath::Lerp(A.Relief, B.Relief, T), FMath::Lerp(A.Recess, B.Recess, T),
		FMath::Lerp(A.Rise, B.Rise, T), FMath::Lerp(A.Widen, B.Widen, T)};
}

double FClimbCrack::DepthAt(double Z) const
{
	return IsCross() ? Interpolate(Path, float(Z)).Recess : Depth * Exposure(Z);
}

double FClimbCrack::MouthX(double Z) const
{
	if (Profile == EProfile::Yosemite) return ElCap::Read(*this, Z).Relief;
	if (IsCross()) return Interpolate(Path, float(Z)).Relief;
	const double H = FMath::Clamp(Z, 0., double(Height));
	// Shallow changes of angle leave the wall upright for the first
	// placements from each landing and for the final pull over the rim.
	auto Bend = [H](double Start, double Apex, double End)
	{
		if (H <= Start || H >= End) return 0.;
		return H < Apex ? FMath::SmoothStep(Start, Apex, H) : 1. - FMath::SmoothStep(Apex, End, H);
	};
	if (Profile == EProfile::Mixed)
	{
		if (H <= ClimbLedges::Heights[0]) return X;
		const double Back = X + ClimbLedges::Setback(H);
		if (H <= ClimbLedges::Heights[1])
			return Back + 23. * Bend(1200., 1540., 1820.) - 15. * Bend(1820., 2110., 2380.);
		if (H <= ClimbLedges::Heights[2])
			return Back - 14. * Bend(2690., 2940., 3190.) + 19. * Bend(3190., 3490., 3790.)
				- 20. * Bend(3790., 4070., 4390.);
		return Back + 14. * Bend(4690., 4930., 5160.) - 25. * Bend(5160., 5500., 5870.);
	}
	if (Profile == EProfile::Arete)
		return X - 29. * FMath::SmoothStep(175., 535., H) + 52. * FMath::SmoothStep(675., 1140., H)
			- 25. * Bend(1300., 1590., 1890.);

	// Keep the original slopes below the extensions. Higher up the side
	// panels share a gentle incline so neighboring seams don't drift apart.
	const double Lower = FMath::Min(1220., H);
	const double Base = X + .05 * (H - Lower);
	switch (Profile)
	{
	case EProfile::Practice:
	case EProfile::Slab: return X + .105 * FMath::Max(0., H - 185.);
	case EProfile::Stepped: return Base + .105 * Lower - 18. * FMath::SmoothStep(348., 459., H)
		- 13. * Bend(1290., 1590., 1890.) + 17. * Bend(3560., 3880., 4210.);
	case EProfile::Fingers: return Base + .061 * Lower + 17. * FMath::SmoothStep(710., 922., H)
		- 21. * Bend(1870., 2360., 2750.) - 12. * Bend(4750., 5030., 5310.);
	case EProfile::Splitter: return Base - .035 * Lower + 29. * FMath::SmoothStep(425., 682., H)
		+ 22. * Bend(1230., 1640., 2270.) + 29. * Bend(3860., 4420., 5260.);
	case EProfile::Flare: return Base + .089 * Lower - 12. * FMath::SmoothStep(620., 762., H)
		+ 15. * Bend(2300., 2590., 2920.) - 18. * Bend(4110., 4480., 4840.);
	case EProfile::Branch:
		if (!Openings.IsEmpty() && H > ClimbLedges::Heights[0])
			return Base + .027 * Lower + Interpolate(Path, float(H)).Relief;
		return Base + .027 * Lower - 12. * Exposure(H);
	default: return X;
	}
}

FVector FClimbCrack::Point(double Z) const
{
	if (Profile == EProfile::Yosemite)
	{
		const FStation Station = ElCap::Read(*this, Z);
		return {Station.Relief, Y + Station.Offset, Z};
	}
	const float H = float(Z);
	const FStation S = Interpolate(Path, H);
	if (IsCross()) return {S.Relief, S.Offset, Z};
	return {MouthX(Z), CenterY(H, S.Offset), Z};
}

double FClimbCrack::CenterY(float H, float Offset) const
{
	if (Profile == EProfile::Mixed)
	{
		const float Wiggle = 4.f * FMath::Sin(H / 89.f) + 2.3f * FMath::Sin(H / 36.f) + .6f * FMath::Sin(H / 15.f);
		Offset += Wiggle * (1.f - .55f * FMath::SmoothStep(1000.f, 1140.f, H));
	}
	else if (Profile != EProfile::Practice)
	{
		// On the upper prow the crack sweeps sideways. Keep its smaller
		// bends gentle enough for a fist to bear against both faces.
		const float T = Profile == EProfile::Arete && H > 1300.f ? 1300.f + .3f * (H - 1300.f) : H;
		Offset += 2.4f * FMath::PerlinNoise1D(T * .029f + Y) + .73f * FMath::PerlinNoise1D(T * .102f);
	}
	if (Profile == EProfile::Branch)
	{
		const float Lower = FMath::SmoothStep(Bottom - 135.f, Bottom, H) * (1.f - FMath::SmoothStep(End, End + 135.f, H));
		const float Upper = Openings.IsEmpty() ? 0.f : FMath::SmoothStep(1000.f, 1140.f, H);
		Offset *= Lower + Upper;
		// Don't inherit a neighbouring flake's sharp turn across the
		// tiny neck. Blend the gentler trace back into the closed panel.
		for (const FOpening& Run : Hairlines)
		{
			if (H < Run.Start - 30.f || H > Run.Finish + 30.f) continue;
			const float Weight = FMath::SmoothStep(Run.Start - 30.f, Run.Start, H) *
				(1.f - FMath::SmoothStep(Run.Finish, Run.Finish + 30.f, H));
			const float T = H - .5f * (Run.Start + Run.Finish);
			Offset = FMath::Lerp(Offset, 1.8f * FMath::Sin(T * .024f + Y) + .0007f * T * T, Weight);
		}
	}
	return Y + Offset;
}

static float TrainingWidth(float Z)
{
	// Preserve the original training seam, including its two-finger pinch.
	const float Wave = .5f + .5f * FMath::Sin((Z - 198.f) / 51.f);
	const float Normal = 3.65f + 3.7f * Wave + 2.05f * FMath::SmoothStep(.72f, 1.f, Wave)
		+ .2f * FMath::Sin(Z / 28.f);
	const float Distance = FMath::Min3(FMath::Abs(Z - 115.f), FMath::Abs(Z - 440.f), FMath::Abs(Z - 765.f));
	const float Finger = 2.04f - .56f * (1.f - FMath::SmoothStep(3.f, 19.f, FMath::Abs(Z - 440.f)));
	return FMath::Lerp(Finger, Normal, FMath::SmoothStep(4.f, 52.f, Distance));
}

FVector2D FClimbCrack::Section(double WorldX, double Z) const
{
	if (Profile == EProfile::Yosemite) return ElCap::Opening(*this, ElCap::Read(*this, Z), WorldX);
	const FStation S = Interpolate(Path, float(Z));
	if (IsCross())
	{
		const double T = FMath::Clamp((WorldX - S.Relief) / S.Recess, 0., 1.);
		const double Middle = S.Offset + T * S.Rise;
		const double Half = .5 * (S.Width + T * S.Widen);
		return {Middle - Half, Middle + Half};
	}
	const float Recess = float(WorldX - MouthX(Z));
	const float Bevel = .6f * FMath::Clamp(1.f - Recess / 1.5f, 0.f, 1.f);
	const double Center = CenterY(float(Z), S.Offset);
	const float Exposed = Exposure(Z);
	for (const FOpening& Run : Hairlines)
	{
		if (Z < Run.Start || Z > Run.Finish) continue;
		// Widen to a small pod above a neck, still too narrow to admit
		// a finger behind the bevel. The ordinary nut sweep finds the stop.
		const double Mid = .5 * (Run.Start + Run.Finish);
		const double Half = Exposed * (.28 + .30 * FMath::SmoothStep(Mid - 8., Mid + 9., Z) + .32 * Bevel);
		return {Center - Half, Center + Half};
	}
	// Parallel walls, a funnel and a pocket behind a narrow throat give
	// different cross-sections even at the same opening width.
	const float Back = Profile == EProfile::Splitter ? 0.f : Profile == EProfile::Flare ? .65f :
		Profile == EProfile::Stepped ? -.32f : .2f;
	// Weather the last few centimetres into an outward taper. Each wall
	// then meets the summit in a single lip, even above a recessed pocket.
	const float Lip = FMath::SmoothStep(Height - 22.f, Height, float(Z));
	const float Taper = FMath::Lerp(Back, .2f, Lip) * FMath::Clamp((Recess - 1.5f) / (Depth - 1.5f), 0.f, 1.f);
	// Some joints die out into a hairline or first open above a cross break.
	const float Open = Profile == EProfile::Fingers ? 1.f - FMath::SmoothStep(694.f, 835.f, float(Z))
			+ FMath::SmoothStep(1020.f, 1140.f, float(Z))
		: Profile == EProfile::Splitter ? FMath::SmoothStep(118.f, 228.f, float(Z)) : 1.f;
	const float Width = Profile == EProfile::Mixed && Z <= ClimbLedges::Heights[0]
		? TrainingWidth(float(Z)) : S.Width;
	// Fracture chips vary independently down the slot. Keep the original
	// training widths behind the bevel for the existing hand techniques.
	const float Wear = Profile == EProfile::Mixed || Profile == EProfile::Practice ? .55f * Bevel : .35f;
	const float Chip = Wear == 0.f ? 0.f : FMath::PerlinNoise2D({Z * .137, Recess * .071 + Y});
	const float Half = Exposed * FMath::Max(.11f,
		FMath::Lerp(.36f, .5f * Width, Open) + Bevel - Taper + Chip * Wear * (1.f - Lip));
	// A lip can overhang just one wall. Behind that tooth the slot
	// broadens into a pocket, then pinches again towards the back.
	const float Neck = Profile == EProfile::Branch ? .8f : Profile == EProfile::Stepped ? .53f : 0.f;
	const float Pocket = Neck == 0.f ? 0.f : Neck * Exposed * (1.f - Lip)
		* FMath::SmoothStep(4.f, 10.f, Recess) * (1.f - FMath::SmoothStep(10.f, Depth, Recess))
		* FMath::SmoothStep(-.14f, .43f, FMath::PerlinNoise1D(float(Z) * .026f + Y));
	return {Center - Half - (Y < 0.f ? Pocket : 0.f), Center + Half + (Y > 0.f ? Pocket : 0.f)};
}
