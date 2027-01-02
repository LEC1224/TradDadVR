#include "ClimbCrack.h"

#include "Algo/BinarySearch.h"
#include "ClimbLedges.h"
#include "ElCapRoute.h"
#include "Hallinden.h"
#include "Greggered.h"
#include "Josemity.h"
#include "GreggeredNuts.h"
#include "IndianCreek.h"

TConstArrayView<FClimbCrack> FClimbCrack::All(EClimbLevel Level)
{
	if (Level == EClimbLevel::Haller) return Haller::Survey();
	if (Level == EClimbLevel::Josemity) return Josemity::Survey();
	if (Level == EClimbLevel::Greggered) return Greggered::Survey();
	if (Level == EClimbLevel::IndianCreek) return IndianCreek::Survey();
	if (IsElCap(Level)) return ElCap::Survey(Level);

	// Survey stations in cm give height, lateral offset and aperture just
	// behind the mouth. Closely spaced changes put necks between wider pods.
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
	// Main Wall courses. Z, lateral offset, opening behind the bevel,
	// and relief from the toe, all in cm. Width changes and undercuts
	// are shared by the two visible banks, placements and hand contacts.
	// 5. Foxtrot Tutor steps right onto the slab, then straightens out.
	static constexpr FStation Tango[] = {
		{0, 0, 4, 0}, {133, 8, 4.7f, 9}, {197, 15, 2.2f, 16}, {242, 19, 5, 23},
		{287, 28, 4.7f, 25}, {394, 46, 7.8f, 32}, {489, 59, 5, 28},
		{555, 64, 4.3f, 25}, {706, 56, 5, 51}, {830, 116, 7, 62}, {946, 174, 4.3f, 57},
		{1095, 197, 4.6f, 45}, {1224, 163, 2.5f, 27}, {1345, 157, 4.5f, 24},
		{1511, 202, 5.2f, 34}, {1680, 218, 7.8f, 25}, {1810, 226, 4.6f, 38},
		{1982, 241, 4.2f, 54}, {2130, 269, 4.9f, 67}, {2235, 301, 2.2f, 70},
		{2372, 340, 5, 86}, {2565, 380, 4.3f, 115}, {2688, 407, 4.8f, 128},
		{2821, 425, 7.9f, 124}, {3030, 479, 4.6f, 99}, {3210, 484, 4.4f, 71},
		{3465, 401, 4.9f, 121}, {3552, 399, 7.8f, 154}, {3776, 449, 4.5f, 178},
		{3850, 451, 2.2f, 150}, {3972, 454, 4.6f, 142}, {4189, 467, 4.2f, 138},
		{4374, 480, 4.9f, 160}, {4463, 493, 7.7f, 168}, {4519, 500, 4.7f, 177},
		{4684, 508, 4.2f, 206}, {4789, 521, 4.8f, 221}, {4962, 553, 4.3f, 234},
		{5120, 584, 7.6f, 247}, {5314, 620, 4.4f, 277}, {5500, 640, 4.9f, 281}
	};
	// 7. Left from the toe flake to a sloping shelf, a short reversal,
	// then shallow corners trending left past a roof. Small constrictions
	// occur below the lips of the rising flakes.
	static constexpr FStation Prismaster[] = {
		{0,0,3.8f,0}, {100,-6,4.7f,5}, {164,-13,4.5f,10}, {256,-25,2.1f,16},
		{368,-60,4.7f,25}, {458,-97,4.1f,35}, {542,-141,2.4f,40}, {662,-211,4.5f,49},
		{817,-306,4.7f,51}, {948,-385,4.2f,58}, {1035,-422,1.8f,62},
		{1110,-448,2.8f,60}, {1250,-472,4.3f,66}, {1380,-495,4.6f,71},
		{1494,-549,2.4f,62}, {1582,-546,2.3f,75}, {1672,-511,4.4f,109},
		{1786,-481,4.9f,113}, {1900,-478,2.1f,121}, {1956,-478,1.6f,128},
		{2078,-461,4.5f,136}, {2190,-449,5.1f,125}, {2288,-438,4.4f,117},
		{2456,-400,1.8f,88}, {2535,-413,2.1f,84}, {2694,-493,4.2f,125},
		{2827,-565,4.6f,143}, {2998,-636,7.5f,163}, {3116,-647,4.3f,161},
		{3290,-640,4.6f,154}, {3422,-700,2.4f,147}, {3544,-763,4.9f,117},
		{3680,-817,4.6f,106}, {3800,-822,2.4f,137}, {3874,-842,2.1f,152},
		{3984,-900,4.5f,149}, {4160,-938,4.2f,169}, {4349,-964,4.6f,192},
		{4465,-977,2.3f,205}, {4580,-985,3.9f,198}, {4704,-988,4.4f,185},
		{4828,-1002,4.1f,173}, {4960,-1020,2.4f,177}, {5076,-1041,1.9f,190},
		{5200,-1048,4.6f,211}, {5330,-1053,4.5f,232}, {5500,-1060,4.7f,247}
	};
	// 15. Tvåan turns right through a stack of blocks. Stagger the
	// offwidths so a hand or fist still fits on the far side of the
	// block. The biggest flare opens left below the 22 m chockstone.
	static constexpr FStation Ettan[] = {
		{0,0,4.2f,0}, {111,12,4.7f,-3}, {163,18,4.5f,-5}, {248,31,7.6f,-9},
		{365,37,8.1f,-12}, {452,44,7.8f,-26}, {526,67,4.7f,-27}, {633,105,7.9f,1},
		{766,163,8.2f,27}, {850,177,7.5f,18}, {947,165,9.8f,1}, {1005,160,9.3f,0},
		{1050,158,12.7f,-2}, {1096,155,14.4f,1}, {1124,157,11.8f,3},
		{1170,156,7.6f,4}, {1280,146,8.1f,6}, {1378,137,7.7f,13},
		{1455,127,4.8f,24}, {1570,108,7.7f,38}, {1700,96,7.9f,46},
		{1780,93,10.8f,51}, {1810,92,11.2f,52}, {1855,89,14.8f,54},
		{1890,87,12.4f,56}, {1942,80,7.6f,55}, {2060,69,8.1f,63},
		{2100,67,11.5f,68}, {2142,63,16.8f,71}, {2190,60,19.8f,73},
		{2245,62,16.5f,76}, {2275,63,11.4f,74},
		{2320,60,8.1f,71}, {2394,54,7.7f,65}, {2457,53,4.7f,68},
		{2540,46,7.7f,76}, {2660,32,8.2f,86}, {2791,18,7.6f,103},
		{2894,15,4.5f,109}, {2990,5,4.3f,110}, {3060,-6,1.9f,114},
		{3200,-16,1.6f,121}, {3360,-23,2.1f,127}, {3420,-28,4.4f,130},
		{3547,-35,7.6f,134}, {3670,-44,7.9f,137}, {3750,-48,9.9f,129},
		{3860,-48,9.9f,122}, {3970,-51,7.8f,112}, {4040,-53,7.6f,107},
		{4084,-55,10.6f,102}, {4110,-58,15.2f,99}, {4155,-60,17.1f,93},
		{4180,-57,12.3f,94}, {4242,-55,8.1f,98},
		{4344,-63,4.3f,114}, {4462,-68,4.7f,123}, {4580,-69,7.7f,130},
		{4711,-71,8.2f,148}, {4830,-75,7.6f,154}, {4920,-76,4.3f,151},
		{5030,-75,4.8f,146}, {5192,-79,7.9f,156}, {5314,-82,7.8f,172},
		{5400,-84,4.7f,181}, {5500,-85,4.6f,187}
	};
	// The right split flares instead at the first block and again
	// above the large left opening. It rejoins the left at the headwall.
	static constexpr FStation Twin[] = {
		{0,0,2,2}, {170,18,4.2f,-1}, {348,32,5,4}, {399,41,7.9f,1},
		{448,52,11.7f,-9}, {502,63,14.2f,-11}, {541,86,12.8f,-5},
		{582,102,7.6f,6}, {615,112,4.4f,8},
		{730,157,5.4f,29}, {842,174,4.8f,25}, {902,168,4.6f,11}, {1080,152,2.3f,4},
		{1270,135,4.1f,11}, {1430,118,5.4f,29}, {1610,111,4.3f,45},
		{1790,104,4.6f,51}, {1940,90,7.2f,58}, {2090,66,4.2f,60},
		{2210,60,4.4f,72}, {2400,47,3.7f,70}, {2485,45,6.7f,79},
		{2520,46,12.4f,82}, {2562,49,15.7f,88}, {2615,45,14.1f,92},
		{2660,39,10.2f,94}, {2700,36,7.6f,97}, {2800,28,5.1f,104}, {2970,11,2.8f,115},
		{3400,-19,4.9f,130}, {3540,-31,5.4f,136}, {3780,-43,4.3f,128},
		{3980,-60,2.1f,109}, {4220,-60,4.6f,101}, {4390,-69,7.4f,117},
		{4580,-74,4.3f,140}, {4800,-66,4.7f,162}, {5120,-76,2.1f,158},
		{5250,-85,4.1f,177}, {5500,-90,4.3f,181}
	};
	// 19. Step left beneath the chockstone, follow a narrow hand
	// crack to the broad break around twenty metres, then continue
	// through the left groove around the blocks at the top.
	static constexpr FStation Corner[] = {
		{0,0,5,0}, {102,-9,4.7f,5}, {163,-16,4.5f,7}, {247,-36,7.7f,12},
		{319,-72,8,15}, {410,-120,4.4f,17}, {515,-172,2.2f,28},
		{637,-236,4.5f,46}, {762,-285,4.8f,58}, {865,-303,4.3f,62},
		{985,-304,4.7f,66}, {1150,-354,2.4f,53}, {1230,-362,3.8f,67},
		{1340,-329,4.3f,93}, {1455,-280,4.7f,126}, {1600,-269,4.5f,137},
		{1730,-304,4.8f,137}, {1830,-299,4.2f,151}, {1930,-304,4.7f,171},
		{2000,-323,4.4f,181}, {2090,-332,3.9f,190}, {2245,-326,4.5f,188},
		{2410,-312,5,172}, {2600,-290,4.7f,158}, {2810,-283,4.3f,163},
		{2990,-285,4.1f,177}, {3110,-239,4.8f,188}, {3240,-190,7.7f,158},
		{3410,-164,4.9f,122}, {3550,-192,4.3f,131}, {3700,-247,2.4f,170},
		{3820,-223,4,185}, {3970,-234,4.7f,202}, {4150,-255,4.3f,221},
		{4390,-284,4.9f,238}, {4560,-309,4.5f,247}, {4735,-342,7.8f,232},
		{4890,-364,4.4f,233}, {5030,-377,4.3f,251}, {5175,-398,4.7f,272},
		{5280,-407,4.1f,287}, {5370,-412,4.5f,296}, {5500,-414,4.7f,304}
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
		{5048, -52, 1, 6}, {5164, -5, 3, 22}, {5275, 4, 5, 14}, {5350, 4, 1}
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
		{5160, 15, 1, -12}, {5250, 19, 4.7f, -18}, {5314, 0, 4, -11}, {5398, 0, 1}
	};

	// Where a through-joint disappears behind a plate, short broken
	// shelves transfer the load. Leave the slot open at all five exits.
	static constexpr FOpening WestRuns[] = {
		{-100, 1730}, {1810, 2480}, {2610, 3510}, {3600, 4485}, {4600, 5620}
	};
	static constexpr FOpening LowRuns[] = {{1330, 1885}, {2695, 3010}, {3958, 4550}, {5048, 5350}};
	static constexpr FOpening ThinRuns[] = {
		{-100, 1496}, {1560, 1870}, {1990, 3815}, {3910, 4940}, {5060, 5620}
	};
	// Keep the full constriction and its flared entry above the tread.
	static constexpr FOpening PrismNuts[] = {{1910, 1988}, {4960, 5042}};
	static constexpr FOpening HighRuns[] = {
		{1180, 1560}, {1890, 2260}, {2775, 3210}, {3546, 3921}, {4770, 5045}, {5160, 5398}
	};
	static constexpr FOpening CentreRuns[] = {
		{-100, 1420}, {1580, 2050}, {2260, 3000}, {3350, 4030}, {4170, 4930}, {5170, 5530}, {5720, 6200}
	};
	static constexpr FOpening HandRuns[] = {
		{-100, Hallinden::CruxBottom}, {Hallinden::CruxTop, 5620}
	};
	static constexpr FOpening TwinRuns[] = {
		{48, 638}, {695, 1320}, {1360, 2360}, {2450, 2980}, {3440, 3940}, {4020, 5030}, {5150, 5460}
	};
	static constexpr FOpening EastRuns[] = {{-100, 230}, {310, 1910}, {2010, 5620}};
	// Small, isolated seams in the solid stretches between larger flakes.
	static constexpr FOpening LeftThin[] = {{805, 890}, {2225, 2310}, {4740, 4814}};
	static constexpr FOpening NearThin[] = {{114, 206}, {896, 972}, {2510, 2590}, {4180, 4260}};
	static constexpr FOpening RightThin[] = {{127, 209}};
	static constexpr FOpening TwinNuts[] = {{3145, 3225}};
	static const FClimbCrack Cracks[] = {
		{-121, Hallinden::Tango, 5500, EProfile::Stepped, Tango, 0, 0, WestRuns, {}, true},
		{ -66, Hallinden::Flake, 5500, EProfile::Branch, LowFlake, 139, 437, LowRuns, LeftThin},
		{  12, Hallinden::Prismaster, 5500, EProfile::Fingers, Prismaster, 0, 0, ThinRuns, PrismNuts, true},
		{ -11, -158, 5500, EProfile::Branch, HighFlake, 490, 777, HighRuns, NearThin, false, true},
		{   0,    0, Hallinden::HighPoint, EProfile::Mixed, Centre, 0, 0, CentreRuns, {}, false, true},
		{ -97, Hallinden::Ettan, 5500 + Hallinden::EttanBase, EProfile::Splitter, Ettan, 0, 0, HandRuns, {}, true, false, Hallinden::EttanBase},
		{ -99, Hallinden::Twin, 5500 + Hallinden::EttanBase, EProfile::Splitter, Twin, 0, 0, TwinRuns, TwinNuts, true, false, Hallinden::EttanBase},
		{-128, Hallinden::Corner, 5500 + Hallinden::CornerBase, EProfile::Flare, Corner, 0, 0, EastRuns, {}, true, false, Hallinden::CornerBase}
	};

	// First Step wanders left of a tapering plate, crosses its broken
	// top and comes back along a sloping row of short, wide pods. The
	// fourth ordinate follows the rim of that plate into the slab.
	static constexpr FStation Pods[] = {
		{0,29,4,0}, {78,3,5,8}, {112,6,6,12}, {124,9,3,13}, {146,12,6,15},
		{168,11,6.7f,17}, {204,-17,8,17}, {239,-49,5,13}, {257,-51,2,15},
		{296,-65,5,19}, {324,-63,4.7f,23}, {345,-40,3.8f,27}, {365,-10,3.2f,30},
		{390,19,4.9f,34}, {419,33,7.6f,32}, {441,32,5,31}, {478,17,5.3f,36}, {518,14,7,41}
	};
	static constexpr FStation Leaf[] = {
		{171,-83,1}, {192,-80,3.5f}, {204,-72,2}, {220,-68,3.8f},
		{253,-19,4.6f}, {266,11,3.5f}, {285,18,1.9f}, {335,-17,4.5f},
		{365,-20,4.1f}, {399,-37,2.4f}, {428,-65,1.3f}
	};
	// Silver Birch keeps the walk-up and the continuous hand jam. The
	// upper tongue bends sharply out to the right, with a second channel
	// returning towards the bolted slab below the blunt top corner.
	static constexpr FStation Birch[] = {
		{0,-21,3}, {91,-6,4.4f}, {152,0,4.8f}, {204,2,4.1f},
		{242,4,4.6f}, {271,17,5.2f}, {324,21,4.3f}, {376,43,4.7f},
		{408,42,4.8f}, {456,59,4.6f}, {530,90,4.9f}, {564,89,4.7f},
		{612,78,4.7f}, {665,54,4.9f}, {700,46,4.5f}
	};
	// Switchback follows the thin wire slot, breaks across the bolted
	// slab, then cuts back left over the split cap of the lower block.
	static constexpr FStation Ramp[] = {
		{0,26,6}, {91,10,3.5f}, {113,8,.69f}, {128,8,1.29f}, {143,8,1.5f},
		{175,-1,4.4f}, {211,-8,3.8f}, {257,-6,2}, {333,23,3.6f},
		{368,51,4.9f}, {388,48,4.6f}, {416,16,2.7f}, {457,-37,2.1f},
		{486,-40,4.6f}, {506,-28,4.3f}, {566,36,3.8f}, {589,47,2.3f}, {637,42,4.5f}
	};
	static constexpr FOpening Switchback[] = {{-100,261}, {335,750}};
	static constexpr FStation Spur[] = {
		{262,49,1}, {307,30,3.8f}, {347,-18,5}, {385,-17,2},
		{428,32,4.1f}, {477,54,5.4f}, {513,57,3.4f}, {555,29,2.1f}, {596,-25,.9f}
	};
	// Double Take follows the left side of a wedged block. Step around
	// its heel, negotiate the short constriction and take the offset
	// continuation beyond the falling diagonal at the top of the block.
	static constexpr FStation Stair[] = {
		{0,-26,3}, {84,6,4.3f}, {140,6,5.1f}, {169,-6,4.3f},
		{213,-7,4.8f}, {252,39,4.1f}, {270,47,2.1f}, {283,47,4.7f},
		{335,52,4.7f}, {359,39,5.2f}, {397,-10,4.1f}, {423,-19,4.7f},
		{462,-18,4.3f}, {505,24,4.8f}, {529,47,2.4f}, {574,54,4.7f},
		{616,25,4.3f}, {656,-9,4.7f}, {676,-11,5}
	};
	static constexpr FStation Return[] = {
		{242,-83,1}, {294,-69,4.2f}, {312,-71,2.3f}, {353,-52,5.4f},
		{388,2,4.8f}, {434,13,3.3f}, {451,7,2}, {483,-36,4.4f}, {551,-63,1}
	};
	// The first flare still admits the three big cams. Above the toe
	// swing back under the tilted brow, then around its outside edge.
	static constexpr FStation Bell[] = {
		{0,99,3,0}, {91,62,6,8}, {113,48,9.5f,10}, {131,47,11.9f,11.66f},
		{153,47,11.8f,13.62f}, {170,47,8,15.13f}, {205,57,4,18.25f}, {225,57,7,20},
		{296,6,7.8f,34}, {324,-22,4.4f,37}, {363,-24,8.4f,32}, {397,-22,7.6f,26},
		{426,1,7.5f,29}, {460,35,4.6f,34}, {489,37,2.2f,41}, {541,19,8.2f,48},
		{571,-5,7.5f,51}, {595,-18,6.4f,53}
	};
	// The cracks die against the bevel of the next overlapping plate.
	// Carry the line across the plate, then pick up the staggered slot.
	static constexpr FOpening PodRuns[] = {{-100,310}, {368,610}};
	static constexpr FOpening StairRuns[] = {{-100,338}, {392,740}};
	static const FClimbCrack Slab[] = {
		{ 52, -640, 518, EProfile::Stepped, Pods, 0, 0, PodRuns, {}, true},
		{ 31, -474, 556, EProfile::Branch, Leaf, 171, 428},
		{-24, -285, 637, EProfile::Slab, Ramp, 0, 0, Switchback},
		{-11, -142, 663, EProfile::Branch, Spur, 262, 596, {}, {NearThin, 1}},
		{  0,    0, 700, EProfile::Slab, Birch},
		{ 49,  228, 676, EProfile::Stepped, Stair, 0, 0, StairRuns},
		{ 61,  411, 642, EProfile::Branch, Return, 242, 551, {}, {RightThin, 1}},
		{-15,  570, 595, EProfile::Flare, Bell, 0, 0, {}, {}, true}
	};

	// Birch Slab, Climbing 101. Open hand widths accompany the First Step
	// flakes. On Silver Birch the slot widens to fists and narrows again
	// to fingers, with room for a handoff between techniques.
	static constexpr FStation Starter[] = {
		{0, -8, 4.2f}, {123, 0, 4.6f}, {187, 0, 4.5f}, {295, 8, 4.8f},
		{341, 7, 4.3f}, {410, -2, 4.7f}, {490, -3, 4.6f}, {518, 0, 4.5f}
	};
	static constexpr FStation Practice[] = {
		{0, -21, 3}, {91, -6, 4.4f}, {111, -4, 4.6f}, {147, -4, 4.6f},
		{178, 2, 4.7f}, {204, 2, 4.5f},
		{271, 17, 4.6f}, {294, 19, 7.8f}, {354, 24, 7.8f}, {374, 32, 4.5f},
		{400, 42, 4.5f}, {422, 49, 2.3f}, {454, 49, 2.3f}, {475, 52, 4.6f},
		{493, 52, 5.2f}, {556, 39, 4.3f}, {632, 41, 5}, {700, 46, 4.5f}
	};
	// Double Take. The second pinch follows the first by just 60 cm.
	// Keep the main slot parallel opposite the small wire on the right.
	static constexpr FStation Wires[] = {
		{0, -8, 4.2f}, {105, 0, 4.5f}, {147, 0, 4.6f},
		{165, 2, 1.7f}, {174, 2, 1.7f}, {185, 2, 3.8f}, {204, 2, 4.5f},
		{211, -2, 4.5f}, {225, -2, 1.7f}, {234, -2, 1.7f}, {249, -2, 4.5f},
		{262, -8, 4.6f}, {269, -8, 4.6f},
		{287, -8, 1.7f}, {296, -8, 1.7f}, {307, -8, 3.8f}, {313, -8, 4.5f},
		{326, 0, 4.5f}, {391, 0, 4.5f},
		{409, 3, 1.7f}, {418, 3, 1.7f}, {429, 3, 3.8f}, {448, 3, 4.5f}, {480, 0, 4.5f}
	};
	static constexpr FOpening SideRun[] = {{319, 403}};
	static constexpr FStation SideWire[] = {
		{319, 0, 1.1f}, {347, 0, 1.1f}, {354, 0, 1.1f}, {360, 0, 1.9f},
		{381, 0, 1.9f}, {403, 0, 1.2f}
	};
	// Only the camming range changes, with no wire-sized neck between
	// the hand and fist sections. Keep both banks parallel at depth.
	static constexpr FStation Cams[] = {
		{0, 0, 4.5f}, {224, 0, 4.5f}, {255, -4, 6.6f}, {355, -4, 6.6f},
		{387, 2, 4.5f}, {495, 2, 4.5f}, {595, 0, 4.5f}
	};
	static const TArray<FClimbCrack> Lesson = [] {
		TArray<FClimbCrack> Line(Slab, UE_ARRAY_COUNT(Slab));
		Line[0] = {52, -640, 518, EProfile::Practice, Starter};
		Line[4] = {0, 0, 700, EProfile::Practice, Practice};
		Line[5] = {49, 228, 480, EProfile::Practice, Wires};
		// Even the back of each pinch passes the 18.85 mm wide face
		// of small blue, but catches the 21.9 mm face of large blue.
		Line[5].ClearSpan = 1.96f;
		Line[6] = {49, 286, 480, EProfile::Practice, SideWire, 0, 0, SideRun};
		Line[7] = {-15, 570, 595, EProfile::Parallel, Cams};
		return Line;
	}();

	// Split Feather diverges from Bell Mouth above the first flare.
	// An outward rib pushes the crack nearly two metres to the left.
	// The long seam on the inside of that rib stops below the second pod.
	static constexpr FStation WestWing[] = {
		{0,99,3,0}, {91,62,6,8}, {113,48,9.5f,10}, {131,47,11.9f,12},
		{153,47,11.8f,14}, {170,47,8,15}, {205,57,4,18}, {225,57,7,20},
		{269,29,7.8f,28}, {335,-21,6,35}, {371,-26,9.4f,34}, {418,-24,8.2f,29},
		{480,-70,4.7f,25}, {534,-88,7.8f,23}, {584,-83,7.6f,27}, {665,-25,4.6f,37},
		{704,-9,7.8f,41}, {752,-11,7.4f,49}, {801,-15,4.7f,56}, {896,-90,8,64},
		{950,-127,7.4f,61}, {1034,-131,4.4f,53}, {1091,-116,7.7f,59},
		{1140,-81,10.2f,63}, {1182,-78,11.6f,69}, {1216,-78,12.3f,74}, {1263,-58,7.6f,81},
		{1344,-7,7.8f,98}, {1410,2,4.6f,111}, {1472,-22,2.1f,118},
		{1527,-19,7.4f,116}, {1586,5,8,108}, {1654,28,4.6f,118}
	};
	static constexpr FStation Shield[] = {
		{301,-130,1.3f}, {360,-116,4.6f}, {403,-76,5.1f}, {462,-69,2},
		{567,-82,4.3f}, {614,-56,2.7f}, {646,-55,4}, {695,-84,1.7f}, {722,-99,1},
		{1000,0,0}, {1153,-63,1,7}, {1224,-39,4,8}, {1240,-41,2,9},
		{1327,-70,5.2f,-1}, {1378,-111,3,-8}, {1455,-125,1,-9}, {1580,0,0,0}
	};
	static constexpr FOpening ShieldRuns[] = {{1153,1455}};
	// Keep the first bolt above the bare face. The crack follows a
	// leftward staircase into a long rising right-hand flake, crosses
	// its top and reverses beneath a split cap on the upper wall.
	static constexpr FStation Crest[] = {
		{0,-17,2}, {195,4,4.2f}, {256,21,4.8f}, {318,7,2}, {381,-36,4.6f},
		{451,-43,5}, {517,-81,7.5f}, {575,-89,7}, {643,-62,4.7f}, {684,-31,3},
		{780,16,4.5f}, {844,23,4.4f}, {890,4,1.8f}, {941,-36,4.8f}, {988,-43,4.6f},
		{1055,-40,4}, {1141,-61,4.6f}, {1220,-57,4.7f}, {1298,-6,5}, {1360,32,3},
		{1410,37,4.4f}, {1481,33,4.8f}, {1580,4,4.7f}, {1660,-39,4.4f},
		{1710,-41,2.1f}, {1790,-27,4.1f}, {1838,-12,5}
	};
	static constexpr FStation Feather[] = {
		{708,-40,1}, {758,-24,3.2f}, {799,-11,4}, {834,-10,2}, {870,11,4.7f},
		{936,9,4.2f}, {991,39,1.8f}, {1041,34,3.5f}, {1090,42,2.7f}, {1128,46,2},
		{1279,50,2,-25}, {1322,40,4.3f,-19}, {1425,-23,5,-12},
		{1468,-27,3.8f,-8}, {1503,-14,2,-4}, {1586,62,1,-10}
	};
	static constexpr FOpening FeatherRuns[] = {{1280,1586}};
	// Black Wing. Follow the undercut prow left past the first fist
	// section and back right around its projecting nose. The third fist
	// section turns over the upper prow before the last wall eases off.
	static constexpr FStation Raven[] = {
		{0,20,7,0}, {94,3,5,0}, {191,0,4.3f,0}, {248,-10,4.9f,-3},
		{298,-24,7.7f,-10}, {411,-44,8.4f,-32}, {464,-62,4.6f,-38},
		{523,-80,4.2f,-44}, {606,-85,5.1f,-44}, {669,-67,4.5f,-41},
		{722,-55,7.8f,-37}, {813,-21,8.6f,-26}, {901,10,7.6f,-14},
		{954,9,4.4f,-6}, {1027,-13,4.8f,3}, {1109,-30,4.2f,18},
		{1170,-26,5.1f,23}, {1246,-6,4.4f,21}, {1300,0,5,18},
		{1390,31,4.4f,10}, {1470,50,5,2}, {1545,64,7.8f,-12},
		{1630,60,8.2f,-19}, {1705,45,7.5f,-10}, {1780,25,4.9f,4},
		{1870,3,4.4f,19}, {1930,1,5,23}, {2000,0,4.6f,23}
	};
	// Pinion rises up the recess behind Black Wing. A loose stack
	// turns it right at the first waist and back left below the crown.
	static constexpr FStation Pinion[] = {
		{0,-12,2,0}, {144,6,3.8f,15}, {195,3,4.2f,20}, {231,-18,4.7f,24},
		{256,-19,4.8f,27}, {318,-5,2,32}, {362,26,3.8f,36}, {425,29,5,30},
		{491,21,4.6f,24}, {537,29,4.4f,22}, {588,70,7.4f,17}, {638,92,4.3f,12},
		{684,89,3,21}, {747,47,3.7f,33}, {780,27,4.5f,40}, {843,24,3.9f,52},
		{890,38,1.8f,61}, {956,17,4.1f,77}, {1010,-17,4.8f,82}, {1052,-37,4,84},
		{1111,-35,3.9f,81}, {1195,6,4.6f,72}, {1267,41,4.2f,63}, {1360,39,3,62},
		{1410,48,4.4f,70}, {1481,83,4.3f,81}, {1536,81,4.7f,87}, {1610,31,4.8f,96},
		{1660,21,3.2f,102}, {1710,34,2.1f,110}, {1790,21,4.1f,117}, {1895,16,5,134}
	};
	static constexpr FStation PinionFlake[] = {
		{139,-65,1}, {195,-39,3.2f}, {211,-39,1.3f}, {232,-34,3.7f}, {290,21,4.3f},
		{325,29,2.2f}, {359,24,4}, {437,64,1.5f}, {1000,0,0},
		{1072,66,1,2}, {1170,29,4.7f,9}, {1220,-5,5,14}, {1306,-58,3.9f,22},
		{1362,-62,1,27}, {1436,0,0,22}
	};
	static constexpr FOpening PinionRuns[] = {{1072,1362}};
	// Needlepoint follows an oblique line of small slots into the
	// thin bolted section. The brittle upper edge hooks back left.
	static constexpr FStation Thin[] = {
		{0,-67,1}, {126,-59,2.4f}, {138,-54,1.4f}, {163,-40,2.8f},
		{217,-43,2}, {236,-39,4.8f}, {258,-36,4}, {271,-26,1.7f},
		{354,18,2.6f}, {383,16,2}, {408,29,4}, {461,56,2},
		{508,58,1}, {566,18,2.4f}, {621,13,4}, {663,28,1.6f},
		{715,38,2}, {798,17,.9f}, {901,37,1}, {982,42,.8f},
		{1085,65,2.1f}, {1146,66,2.4f}, {1231,28,4.7f}, {1308,-39,2.4f},
		{1368,-46,2.2f}, {1433,-18,4.5f}, {1487,-14,4.1f}, {1557,-29,1.8f}, {1591,-24,3}
	};
	// Follow the oblique breaks over three overlapping plates. The
	// upper capstones on the right interrupt both of the fine seams.
	static constexpr FOpening CrestRuns[] = {{-100,647}, {744,1930}};
	static constexpr FOpening WedgeRuns[] = {{-100,732}, {819,1306}, {1388,1970}};
	static constexpr FOpening NeedleRuns[] = {{-100,550}, {630,1280}, {1358,1670}};
	static const FClimbCrack Edge[] = {
		{-84, -668, 1654, EProfile::Flare, WestWing, 0, 0, {}, {}, true},
		{-23, -450, 1760, EProfile::Branch, Shield, 301, 722, ShieldRuns},
		{ 37, -318, 1838, EProfile::Splitter, Crest, 0, 0, CrestRuns},
		{ 55, -184, 1914, EProfile::Branch, Feather, 708, 1128, FeatherRuns, {NearThin, 1}},
		{  0,    0, 2000, EProfile::Arete, Raven, 0, 0, {}, {}, true},
		{ 82,  154, 1895, EProfile::Stepped, Pinion, 0, 0, WedgeRuns, {}, true},
		{ 34,  324, 1731, EProfile::Branch, PinionFlake, 139, 437, PinionRuns, {LeftThin, 1}},
		{-36,  502, 1591, EProfile::Fingers, Thin, 0, 0, NeedleRuns}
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
		// Follow an oblique entry through the rock. An approach from far
		// out on the ground still selects the nearest visible mouth.
		const FVector Mouth = Crack.Point(P.Z);
		const double Shift = Crack.CornerSlope(P.Z) * FMath::Clamp(P.X - Mouth.X, 0., double(Depth));
		const double Distance = FMath::Abs(P.Y - Mouth.Y - Shift);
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
	// The horizontal part has its own slot frame. Never catch it as an upright jam.
	if (Profile == EProfile::Visor && Z > Josemity::Heel && Z < Josemity::Lip) return 0.f;
	if ((bSurveyRelief || Profile == EProfile::Wingate) && (Z < BaseZ || Z > Height)) return 0.f;
	Z -= BaseZ;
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
	if (Profile == EProfile::Wingate) return X + Interpolate(Path, float(Z)).Relief;
	if (IsCross()) return Interpolate(Path, float(Z)).Relief;
	const double H = FMath::Clamp(Z, 0., double(Height));
	if (bSurveyRelief)
	{
		const float Local = float(H) - BaseZ;
		// The two open corners are on the outside of the buttresses.
		// Ease forward over the first twenty metres so a climber can
		// look back along the wall past the intervening spurs.
		const float Bow = Y == Hallinden::Prismaster ? 119.f : Y == Hallinden::Corner ? 94.f : 0.f;
		const auto* Shelf = Hallinden::ShelfAt(Y);
		return X + Interpolate(Path, Local).Relief - Bow * FMath::SmoothStep(230.f, 2210.f, Local)
			+ (Shelf ? Shelf->Apron(float(H)) : 0.f);
	}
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

	// Keep the original slopes below the extensions. Higher up the side
	// panels share a gentle incline so neighboring seams don't drift apart.
	const double Lower = FMath::Min(1220., H);
	const double Base = X + .05 * (H - Lower);
	switch (Profile)
	{
	case EProfile::Practice:
	case EProfile::Parallel:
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
		if (Y == Hallinden::Flake && H > 675.)
		{
			// The flake joins the same sheet as the left-leaning corner.
			const double Original = Base + .027 * Lower + Interpolate(Path, float(H)).Relief;
			const double Panel = All(EClimbLevel::Hallinden)[2].MouthX(H) - Hallinden::PrismasterShelf.Apron(float(H))
				- 13. + 5. * FMath::Sin(H / 91.);
			return FMath::Lerp(Original, Panel, FMath::SmoothStep(675., 2550., H));
		}
		if (!Openings.IsEmpty() && H > ClimbLedges::Heights[0])
			return Base + .027 * Lower + Interpolate(Path, float(H)).Relief;
		return Base + .027 * Lower - 12. * Exposure(H);
	default: return X;
	}
}

float FClimbCrack::PathOffset(float Z) const
{
	return Interpolate(Path, Z - BaseZ).Offset;
}

FVector FClimbCrack::Point(double Z) const
{
	if (Profile == EProfile::Yosemite)
	{
		const FStation Station = ElCap::Read(*this, Z);
		return {Station.Relief, Y + Station.Offset, Z};
	}
	const float H = float(Z) - BaseZ;
	const FStation S = Interpolate(Path, H);
	if (IsCross()) return {S.Relief, S.Offset, Z};
	return {MouthX(Z), CenterY(H, S.Offset), Z};
}

double FClimbCrack::CenterY(float H, float Offset) const
{
	if (Profile == EProfile::Wingate) return Y + Offset;
	if (Profile == EProfile::Mixed)
	{
		const float Wiggle = 4.f * FMath::Sin(H / 89.f) + 2.3f * FMath::Sin(H / 36.f) + .6f * FMath::Sin(H / 15.f);
		Offset += Wiggle * (1.f - .55f * FMath::SmoothStep(1000.f, 1140.f, H));
	}
	else if (Profile != EProfile::Practice && Profile != EProfile::Visor && Profile != EProfile::Parallel)
	{
		// On the upper prow the crack sweeps sideways. Keep its smaller
		// bends gentle enough for a fist to bear against both faces.
		const float T = Profile == EProfile::Arete && H > 1300.f ? 1300.f + .3f * (H - 1300.f) : H;
		const float Grain = Profile == EProfile::Greggered ? .3f : 1.f;
		Offset += Grain * (2.4f * FMath::PerlinNoise1D(T * .029f + Y) + .73f * FMath::PerlinNoise1D(T * .102f));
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
	return Y + Offset + (bHighwayRib ? Hallinden::HighwayShift(H) : 0.f);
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
	const FStation S = Interpolate(Path, float(Z) - BaseZ);
	if (IsCross())
	{
		const double T = FMath::Clamp((WorldX - S.Relief) / S.Recess, 0., 1.);
		const double Middle = S.Offset + T * S.Rise;
		const double Half = .5 * (S.Width + T * S.Widen);
		return {Middle - Half, Middle + Half};
	}
	const float Recess = float(WorldX - MouthX(Z));
	const float Bevel = .6f * FMath::Clamp(1.f - Recess / 1.5f, 0.f, 1.f);
	const double Center = CenterY(float(Z) - BaseZ, S.Offset);
	const float Exposed = Exposure(Z);
	Z -= BaseZ;
	if (Profile == EProfile::Offwidth)
	{
		// The mesh has rows at 1.5 and 10 cm. Taper between them so
		// cams and knuckles bear on the same banks the climber sees.
		const float Flare = FMath::Clamp((10.f - Recess) / 8.5f, 0.f, 1.f);
		const float Half = Exposed * (.5f * (S.Width + S.Widen * Flare) + Bevel);
		return {Center - Half, Center + Half};
	}
	if (Profile == EProfile::Wingate)
	{
		// Near-parallel banks and a narrow weathered bevel. Carry every
		// change of aperture from the exposed lip right through the slot.
		const float Half = .5f * Exposed * (S.Width + .65f * Bevel);
		return {Center - Half, Center + Half};
	}
	if (Profile == EProfile::Visor || Profile == EProfile::Parallel)
	{
		const float Half = .5f * (S.Width + Bevel);
		return {Center - Half, Center + Half};
	}
	if (Profile == EProfile::Greggered) return Greggered::NutSection(Center, float(Z), Y, Recess, S.Width, Exposed);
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
	const float Lip = FMath::SmoothStep(Height - 22.f, Height, float(Z) + BaseZ);
	const float Taper = FMath::Lerp(Back, .2f, Lip) * FMath::Clamp((Recess - 1.5f) / (Depth - 1.5f), 0.f, 1.f);
	// Some joints die out into a hairline or first open above a cross break.
	const float Open = bSurveyRelief ? 1.f : Profile == EProfile::Fingers ? 1.f - FMath::SmoothStep(694.f, 835.f, float(Z))
			+ FMath::SmoothStep(1020.f, 1140.f, float(Z))
		: Profile == EProfile::Splitter ? FMath::SmoothStep(118.f, 228.f, float(Z)) : 1.f;
	const float Width = Profile == EProfile::Mixed && Z <= ClimbLedges::Heights[0]
		? TrainingWidth(float(Z)) : S.Width;
	// Fracture chips vary independently down the slot. Keep the original
	// training widths behind the bevel for the existing hand techniques.
	const float Wear = Profile == EProfile::Mixed || Profile == EProfile::Practice ? .55f * Bevel : .35f;
	const float Chip = Wear == 0.f ? 0.f : FMath::PerlinNoise2D({Z * .137, Recess * .071 + Y});
	const float Half = FMath::Max(.5f * ClearSpan, Exposed * FMath::Max(.11f,
		FMath::Lerp(.36f, .5f * Width, Open) + Bevel - Taper + Chip * Wear * (1.f - Lip)));
	// A lip can overhang just one wall. Behind that tooth the slot
	// broadens into a pocket, then pinches again towards the back.
	const float Neck = Profile == EProfile::Branch ? .8f : Profile == EProfile::Stepped ? .53f : 0.f;
	const float Pocket = Neck == 0.f ? 0.f : Neck * Exposed * (1.f - Lip)
		* FMath::SmoothStep(4.f, 10.f, Recess) * (1.f - FMath::SmoothStep(10.f, Depth, Recess))
		* FMath::SmoothStep(-.14f, .43f, FMath::PerlinNoise1D(float(Z) * .026f + Y));
	const double Left = Half + (Y < 0.f ? double(Pocket) : 0.);
	const double Right = Half + (Y > 0.f ? double(Pocket) : 0.);
	const double Slope = CornerSlope(Z + BaseZ);
	if (Slope == 0.) return {Center - Left, Center + Right};
	const double Middle = Center + Slope * Recess;
	// Width in the survey is measured square to the two banks. A cut at
	// constant X spans a longer distance across a slanting joint.
	const double Scale = FMath::Sqrt(1. + Slope * Slope);
	return {Middle - Scale * Left, Middle + Scale * Right};
}
