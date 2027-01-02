#include "Haller.h"

#include "CragWall.h"
#include "BohusFractures.h"
#include "Algo/BinarySearch.h"

namespace Haller
{
using Crag::Noise;
using Crag::Span;

// Looking up Offline, the outside edge falls to the right. Trace the
// same two intersections across the face and through the survey so
// neither corner disappears where the climber steps onto the slab.
static constexpr float AboveEdge(float Y, float Z) { return Z - OnlineEdge + .29f * (Y - 56.f); }
static constexpr float AboveFold(float Y, float Z) { return Z - OnlineFold + .17f * (Y + 243.f); }

static constexpr float OnlinePlane(float Y, float Z)
{
	const float Edge = AboveEdge(Y, Z);
	const float Fold = AboveFold(Y, Z);
	return -.012f * Z + .70f * (Edge > 0 ? Edge : 0) - 1.195f * (Fold > 0 ? Fold : 0);
}

static constexpr FClimbCrack::FStation OnlinePoint(float Z, float Y, float Width, float Flare = 0.f)
{
	return {Z, Y, Width, OnlinePlane(Y, Z), 0, 0, Flare};
}

// Modelled from approach and climbing footage. Distances are
// game dimensions, not a measured topo. Each section gives rise from the
// start, traverse, jaw width and setback in cm. A negative setback leans out.
TConstArrayView<FClimbCrack> Survey()
{
	using F = FClimbCrack;
	using P = F::EProfile;
	// Step right off the shelf, follow the leaning edge and turn back
	// left onto the broken crown above the last break.
	static constexpr F::FStation Fin[] = {
		{0,0,1}, {150,0,1}, {219,34,1,-18}, {390,76,1,-42}, {510,93,1,-67}, {765,157,1,-102},
		{936,180,1.9f,-132}, {995,191,2.4f,-139}, {1180,235,1.1f,-178},
		{1330,257,1.8f,-199}, {1450,284,2.8f,-211}, {1630,327,1.4f,-222},
		{1800,359,2.1f,-239}, {1905,370,2.6f,-230}, {1960,355,2,-222}, {2000,341,2,-202}
	};
	static constexpr F::FOpening FinRuns[] = {{900,1020},{1300,1490},{1780,1940}};
	static constexpr F::FStation Groove[] = {
		{0,0,2}, {160,0,2.1f}, {300,-12,1.4f,-36}, {505,15,1,-102}, {640,77,1,-126},
		{880,71,2.4f,-156}, {1020,121,3,-178}, {1210,193,1.6f,-208},
		{1470,124,2.1f,-269}, {1580,149,2.3f,-270}, {1710,226,2,-308},
		{1980,253,2.8f,-334}, {2160,266,3.8f,-341}, {2420,302,2,-319}, {2500,300,3,-318}
	};
	static constexpr F::FOpening GrooveRuns[] = {{72,247},{820,1090},{1320,1570},{1825,2240},{2310,2500}};
	static constexpr F::FStation Spring[] = {
		{0,0,3}, {175,0,2.8f}, {376,-23,3.2f,58}, {530,56,3.4f,88}, {710,112,4,125}, {795,120,4.7f,196},
		{981,99,2.1f,178}, {1200,164,2.4f,92}, {1320,180,3.1f,45}, {1466,146,2.6f,17},
		{1714,46,2.2f,-62}, {1880,18,3.6f,-109}, {2180,85,2.1f,-91},
		{2365,216,2.6f,-96}, {2490,303,3.7f,-118}, {2750,259,3.2f,-174},
		{2920,192,2.8f,-203}, {3150,96,4,-189}, {3400,36,3.4f,-151}, {3500,30,3,-151}
	};
	static constexpr F::FOpening SpringRuns[] = {{55,597},{813,2230},{2430,3500}};
	static constexpr F::FStation Rib[] = {
		{0,0,7}, {650,-140,3,-75}, {1000,-60,2,-105}, {1440,-36,10,-196}, {1610,-110,7,-245},
		{1850,-98,1,-381}, {2860,145,5,-322}, {3330,18,4,-407}, {4550,-259,3,-466}, {5200,-312,6,-433}
	};
	static constexpr F::FOpening RibRuns[] = {{0,1090},{1280,1930},{2410,2920},{3210,3560},{4130,4830}};
	// Odin Line. The crack follows the underside of the overhang, through
	// the lip and up to a recessed stance. The top corner breaks left.
	static constexpr F::FStation Roof[] = {
		{0,0,4}, {173,0,4}, {399,-15,3.1f,-23}, {558,-8,2.7f,-39}, {650,14,4.4f,-81},
		{800,72,3.8f,-110}, {989,99,4.8f,-144}, {1140,48,4.3f,-124}, {1270,38,3.4f,-138}, {1400,65,4.9f,-153},
		{1460,61,5.1f,-171}, {RoofHeel,63,5.1f,-175}, {1500,64,5.2f,-239}, {RoofLip,65,4.8f,-303},
		{1580,71,5.3f,-313}, {1695,62,4.3f,-333}, {1855,34,2.9f,-339}, {2090,31,4.4f,-356},
		{2200,30,4,-353}, {2202,30,4,-257}, {2370,30,4,-257}, {2520,23,3.2f,-238},
		{2700,-12,5.4f,-238}, {3020,-118,3.5f,-268}, {3230,-168,3.9f,-279},
		{3510,-97,5,-233}, {3660,-103,4.2f,-225}, {3850,-165,4.6f,-229}, {3990,-216,3.6f,-254},
		{4260,-269,5.8f,-253}, {4620,-309,4.3f,-241}, {4800,-293,3.6f,-262},
		{5110,-371,3.3f,-248}, {5410,-399,5,-214}, {5500,-400,4.6f,-214}
	};
	static constexpr F::FOpening RoofRuns[] = {{-30,2200},{2204,5500}};
	// Offline, Häller. The climber moves left over the edge and up
	// the grey slab. The upper joint kicks right across a short step
	// before turning upright again. Its mouths flare over the throats.
	static constexpr F::FStation Wide[] = {
		OnlinePoint(0,0,3.2f), OnlinePoint(152,0,3.8f), OnlinePoint(237,-9,4.2f),
		OnlinePoint(361,25,2.1f), OnlinePoint(412,21,2.8f), OnlinePoint(558,49,3.8f),
		OnlinePoint(652,64,5.2f), OnlinePoint(OnlineEdge,56,3.5f),
		OnlinePoint(838,15,2), OnlinePoint(960,-71,2), OnlinePoint(1105,-164,2),
		OnlinePoint(OnlineFold,-243,9.8f,2.3f), OnlinePoint(1365,-218,10.f,2.1f),
		OnlinePoint(1440,-213,9.7f,2.4f), OnlinePoint(1455,-208,10.8f,2.7f),
		OnlinePoint(1461,-202,14.1f,3.2f), OnlinePoint(1525,-133,14.2f,3.2f),
		OnlinePoint(1535,-123,13.7f,3.f), OnlinePoint(1541,-117,11.1f,2.3f),
		OnlinePoint(1630,-112,9.8f,1.9f), OnlinePoint(1735,-94,10.f,2.3f),
		OnlinePoint(1890,-47,10.1f,2.2f), OnlinePoint(2000,0,10.3f,2.4f)
	};
	static constexpr F::FOpening WideRuns[] = {{93,257},{334,457},{538,732},{OnlineFold,2040}};
	// Alvedon's opening slab, a long flake above a shelf, then the
	// leftward sidestep round the overlap before the last rising diagonal.
	static constexpr F::FStation Flake[] = {
		{0,0,3.5f}, {175,0,3.6f}, {440,-64,2.4f,70}, {670,-70,3.7f,101}, {865,-43,5.2f,144},
		{1110,-93,4.6f,169}, {1350,-131,3.3f,207}, {1460,-112,5,221}, {1550,-84,4.8f,320},
		{1814,-107,3.6f,339}, {1970,-61,4.7f,330}, {2090,-49,5,311}, {2400,97,4,287},
		{2570,153,4.5f,243}, {2780,184,3.3f,238}, {2880,139,3.8f,229}, {2998,56,4.1f,213},
		{3070,53,4.9f,194}, {3166,94,3.4f,201}, {3338,162,4,188}, {3570,302,3,226},
		{3700,342,3.8f,218}, {3870,446,4.8f,254}, {3970,488,3.8f,271}, {4000,490,4,271}
	};
	static constexpr F::FOpening FlakeRuns[] = {{-40,763},{880,1410},{1580,2610},{2710,4000}};
	static constexpr F::FStation Couch[] = {
		{0,0,2}, {156,0,1.8f}, {350,18,2,17}, {515,10,1.8f,21}, {874,73,1.6f,51},
		{1095,121,2.4f,64}, {1280,141,2.3f,61}, {1500,198,2.7f,22}, {1780,222,3.5f,-12},
		{1950,191,4.2f,4}, {2000,190,4.2f,4}, {2002,190,3,110}, {2170,190,3,110},
		{2400,107,4.8f,106}, {2690,6,3.4f,72}, {2940,44,3.9f,109}, {3100,107,4.6f,117},
		{3300,147,3.5f,107}, {3610,218,3,121}, {3875,230,4.4f,155}, {4000,235,4.6f,156}
	};
	static constexpr F::FOpening CouchRuns[] = {{65,242},{992,1190},{1430,2000},{2004,4000}};
	// The dark left plane above the stance and the pale right plane
	// at the foot of the east wall continue into their respective gaps.
	static constexpr F::FCorner UpperCorner[] = {{2450,3970,.8f}};
	static constexpr F::FCorner LowerCorner[] = {{220,1440,-.77f}};
	static const F Wall[] = {
		{40,-5800,3200,P::Arete,Fin,0,0,FinRuns,{},true,false,Terrace},
		{88,-4670,2500,P::Fingers,Groove,0,0,GrooveRuns,{},true},
		{-80,-3190,3500,P::Stepped,Spring,0,0,SpringRuns,{},true},
		{-103,-1680,5200,P::Flare,Rib,0,0,RibRuns,{},true},
		{0,0,HighPoint,P::Splitter,Roof,0,0,RoofRuns,{},true,false,0,nullptr,0,UpperCorner},
		{72,1190,2000,P::Offwidth,Wide,0,0,WideRuns,{},true},
		{10,2190,4000,P::Stepped,Flake,0,0,FlakeRuns,{},true,false,0,nullptr,0,LowerCorner},
		{140,4370,4000,P::Fingers,Couch,0,0,CouchRuns,{},true}
	};
	return Wall;
}

// Use the very same crack in a second coordinate system under the
// roof. Local X points up into the stone and local Z runs out to the lip.
// A world-X recess alone leaves barely 2 cm of usable depth at this angle.
const FClimbCrack& RoofSlot()
{
	const auto& S = Survey()[Tor];
	static const FVector Heel = S.Point(RoofHeel);
	static const double Run = Heel.X - S.MouthX(RoofLip);
	constexpr double Rise = RoofLip - RoofHeel;
	static const double Length = FMath::Sqrt(Run * Run + Rise * Rise);
	static const FTransform Frame(FRotator(FMath::RadiansToDegrees(FMath::Atan2(Run, Rise)), 0., 0.), Heel);
	static const TArray<FClimbCrack::FStation> Path = [&S]()
	{
		TArray<FClimbCrack::FStation> Stations;
		for (int32 I = 0; I <= 32; ++I)
		{
			const double T = I / 32.;
			const double Z = RoofHeel + T * (RoofLip - RoofHeel);
			const FVector2D Edges = S.Section(S.MouthX(Z) + 1.5, Z);
			// The upright face intersects the back of the slot just before
			// the outer edge. Don't put a palm through that last thin lip.
			const double Depth = FMath::Clamp((1. - T) * Length * (Length + Rise) / Run,
				.1, double(FClimbCrack::Depth));
			Stations.Add({float(T * Length), float(.5 * (Edges.X + Edges.Y) - Heel.Y),
				float(Edges.Y - Edges.X), 0.f, float(Depth)});
		}
		return Stations;
	}();
	static const FClimbCrack Slot{0,0,float(Length),FClimbCrack::EProfile::Cross,Path,
		0,0,{},{},false,false,0,&Frame};
	return Slot;
}

// Preserve flat starts and mantles while letting the skyline drop into
// gullies between the buttresses. Y here is before the horizontal lean.
float Foot(float Y)
{
	return Terrace * FMath::SmoothStep(-6600.f, -6350.f, Y) *
		(1.f - FMath::SmoothStep(60.f, 140.f, Y - Survey()[Minaret].Y));
}

float Rim(float Y)
{
	struct FPoint { float X, Y; };
	static constexpr FPoint Profile[] = {
		{WestEnd,1260}, {-7460,1670}, {-7140,1800}, {-6770,2360}, {-6510,2400}, {-6290,2920},
		{-6030,3200}, {-5600,3200}, {-5440,3080}, {-5210,2610}, {-5020,2560},
		{-4840,2500}, {-4520,2500}, {-4290,3290}, {-4010,4010}, {-3820,4000}, {-3440,3500},
		{-3000,3500}, {-2660,4400}, {-2440,4570}, {-2100,4970}, {-1830,5200}, {-1460,5200},
		{-1190,4910}, {-963,4850}, {-790,5120}, {-512,5280}, {-270,5500}, {201,5500},
		{510,4260}, {781,3160}, {1045,2000}, {1340,2000}, {1720,3200}, {2000,4000},
		{2380,4000}, {2610,4410}, {2830,4470}, {3100,4290}, {3410,3930}, {3820,3790},
		{4120,4000}, {4600,4000}, {4880,3550}, {5010,3140}, {5250,3020}, {EastEnd,2020}
	};
	for (int32 I = 1; I < UE_ARRAY_COUNT(Profile); ++I)
	{
		const auto& A = Profile[I - 1];
		const auto& B = Profile[I];
		if (Y <= B.X) return FMath::Lerp(A.Y, B.Y, FMath::Clamp((Y - A.X) / (B.X - A.X), 0.f, 1.f));
	}
	return Profile[UE_ARRAY_COUNT(Profile) - 1].Y;
}

static float Stance(const FClimbCrack& S)
{
	if (&S == &Survey()[Tor]) return TorBelay;
	if (&S == &Survey()[Canape]) return CanapeBelay;
	return 0.f;
}

static TConstArrayView<Bohus::FBreak> Fractures(int32 Line)
{
	// Heights in the individual pitches, including both tiers above
	// their starts. Keep the two western runouts free of casual slots.
	static constexpr Bohus::FBreak Traverse[] = {
		{364,159,.14f,3}, {519,-211,-.13f,2}, {1153,-186,.18f,2}, {1394,222,-.21f,3},
		{2011,-136,.24f,1}, {2510,139,-.16f,1}, {2860,-159,.18f,2}, {3167,192,-.18f,2}
	};
	static constexpr Bohus::FBreak Roof[] = {
		{324,181,-.15f,3}, {548,-207,.23f,1}, {862,112,.18f,2}, {1125,-199,-.21f,3},
		{1280,165,.26f,2}, {1625,-187,.18f,3}, {1880,153,-.17f,1}, {2600,-141,-.26f,2},
		{2947,189,.21f,2}, {3420,-147,.29f,2}, {4035,211,.13f,1}, {4711,172,-.21f,3},
		{5087,-167,.2f,2}
	};
	static constexpr Bohus::FBreak Flake[] = {
		{191,110,.14f,2}, {664,-203,.19f,3}, {964,122,-.31f,1}, {1270,-164,-.16f,3},
		{1704,182,.24f,2}, {2069,-151,.17f,3}, {2545,219,-.19f,1}, {2817,-138,.17f,2},
		{3045,189,-.16f,2}, {3392,-167,.17f,1}, {3741,214,-.18f,3}
	};
	static constexpr Bohus::FBreak Upper[] = {
		{2316,143,.18f,2}, {2750,-164,-.14f,1}, {3169,204,.16f,3}, {3582,-137,-.21f,1}
	};
	switch (Line)
	{
	case Trampoline: return Traverse;
	case Tor: return Roof;
	case Mallorol: return Flake;
	case Canape: return Upper;
	default: return {};
	}
}

// The cliff is built from vertical returns between the surveyed seams.
// Read each bay looking up from the field: the first two numbers locate
// an edge at the foot and crown (fraction of the bay), the last three
// are its setback at the foot, halfway up, and at the skyline, in cm.
// Keep the inside arrises paired. They bound the short rear wall of
// each recess. A single rounded ridge loses the view behind the blocks.
struct FReturn
{
	float Toe, Head, Low, Mid, High;
};

static TConstArrayView<FReturn> Bay(int32 Index)
{
	static constexpr FReturn West[] = {
		{0,0,411,363,383},{.24f,.18f,264,251,148},{.31f,.29f,62,47,51},
		{.5f,.54f,37,57,-119},{.6f,.63f,286,234,159},{.79f,.76f,137,156,22}
	};
	static constexpr FReturn Fin[] = {
		{.28f,.24f,477,345,240},{.43f,.38f,503,412,287},{.52f,.54f,113,15,-69},
		{.72f,.71f,174,11,-29},{.81f,.81f,76,-76,-192}
	};
	static constexpr FReturn Steps[] = {
		{.19f,.15f,186,-66,-156},{.26f,.24f,-80,-254,-315},{.41f,.47f,-126,-288,-414},
		{.56f,.59f,155,40,-23},{.7f,.73f,228,107,117},{.83f,.84f,-73,12,-131}
	};
	static constexpr FReturn Pillar[] = {
		{.17f,.19f,94,-84,-124},{.24f,.27f,322,118,25},{.35f,.34f,295,178,53},
		{.47f,.44f,-109,-265,-416},{.7f,.67f,-229,-445,-609},{.82f,.83f,24,-207,-276}
	};
	static constexpr FReturn Nose[] = {
		{.14f,.12f,-19,-308,-391},{.27f,.26f,-85,-367,-495},{.38f,.34f,241,-118,-144},
		{.53f,.44f,256,-92,-79},{.68f,.61f,-121,-366,-516},{.78f,.85f,-206,-469,-406}
	};
	static constexpr FReturn Roof[] = {
		{.2f,.19f,-107,-426,-310},{.38f,.37f,-149,-491,-396},{.48f,.5f,-26,-204,-128},
		{.66f,.71f,144,36,-46},{.79f,.8f,81,-68,-208}
	};
	static constexpr FReturn Recess[] = {
		{.2f,.19f,128,-87,-267},{.33f,.34f,197,91,-182},{.55f,.52f,368,384,215},
		{.68f,.72f,302,411,327},{.81f,.85f,38,195,102}
	};
	static constexpr FReturn EastWall[] = {
		{.12f,.09f,-96,82,197},{.24f,.18f,-124,54,102},{.28f,.26f,104,219,292},
		{.46f,.48f,159,153,254},{.58f,.52f,-75,18,-41},{.71f,.64f,-136,-41,21},
		{.77f,.73f,173,217,243},{.89f,.92f,231,324,367}
	};
	static constexpr FReturn Tail[] = {
		{.17f,.21f,89,44,154},{.38f,.33f,25,-105,18},{.49f,.5f,292,191,258},
		{.63f,.65f,278,198,233},{.78f,.8f,42,71,99},{1,1,346,363,281}
	};
	switch (Index)
	{
	case -1: return West;
	case Minaret: return Fin;
	case Ratt: return Steps;
	case Trampoline: return Pillar;
	case 3: return Nose;
	case Tor: return Roof;
	case Offline: return Recess;
	case Mallorol: return EastWall;
	default: return Tail;
	}
}

// At a toe or a stance only the two adjoining planes follow the rock
// under the hand. A 128 cm step at the roof must never echo across a
// gully, or down the bank of the neighbouring offwidth.
static float Plan(int32 Index, float U, float Height, float SeamX, float& Shade)
{
	const float Mid = 1.f - FMath::Abs(2.f * Height - 1.f);
	float Last = 0.f, X = SeamX;
	for (const FReturn& Edge : Bay(Index))
	{
		const float Next = FMath::Lerp(Edge.Toe, Edge.Head, Height);
		const float Back = FMath::Lerp(Edge.Low, Edge.High, Height) +
			Mid * (Edge.Mid - .5f * (Edge.Low + Edge.High));
		if (U <= Next && Next > Last)
		{
			const float F = (U - Last) / (Next - Last);
			Shade *= FMath::Clamp(1.f + .00048f * (X - Back), .76f, 1.16f);
			return FMath::Lerp(X, Back, F);
		}
		Last = Next;
		X = Back;
	}
	return FMath::Lerp(X, SeamX, (U - Last) / (1.f - Last));
}

// Intersect straight joints with inclined cleavage planes. Each scar
// steps into one bank, terminates against another joint and only breaks
// open if the outer skin has detached. This is measured in world cm.
struct FSpur
{
	float Y, Z, HalfWidth, HalfHeight, Lean, Dip, Throw;
};

static float Plates(int32 Index, float Y, float Z, float& Shade)
{
	static constexpr FSpur Blocks[][5] = {
		{{-7070,1330,375,513,.14f,-.21f,-98},{-6910,2240,419,359,-.24f,.37f,81},
		 {-6310,1830,178,547,-.17f,.18f,58},{-6110,2480,198,388,.04f,-.17f,-84}},
		{{-5310,920,325,604,-.27f,-.22f,-88},{-5150,1580,430,330,.3f,.21f,67},
		 {-4980,2190,210,442,.19f,.34f,-131},{-5400,2670,220,220,.25f,-.24f,-53}},
		{{-4160,604,229,409,-.09f,.48f,55},{-4400,1330,354,535,.17f,-.26f,-82},
		 {-3830,1580,387,719,-.26f,.46f,80},{-3750,2740,538,381,-.2f,-.38f,-67},
		 {-4100,3530,302,221,.09f,-.15f,-124}},
		{{-2770,540,313,699,-.21f,-.29f,-61},{-2360,1380,368,550,.14f,-.21f,69},
		 {-2510,2330,474,486,-.16f,.48f,-108},{-2110,3150,210,1180,-.23f,-.29f,90},
		 {-2130,4180,413,420,.15f,-.37f,-115}},
		{{-1120,955,410,577,.13f,.19f,-90},{-604,1808,383,846,-.23f,-.4f,81},
		 {-1000,2530,499,381,.27f,-.41f,-132},{-689,3530,522,1034,-.17f,.13f,-113},
		 {-1120,4690,454,569,-.32f,-.31f,82}},
		{{521,585,192,644,.26f,.36f,-57},{399,1520,311,548,-.21f,.33f,-92},
		 {636,2020,255,624,.18f,-.21f,92},{420,3304,389,329,-.17f,.08f,-118},
		 {318,4430,238,467,-.09f,-.49f,-62}},
		{{1710,455,319,405,-.23f,-.47f,-71},{1590,1130,231,647,.04f,.31f,76},
		 {1910,1990,301,357,.17f,.29f,-106},{1740,2640,228,418,-.19f,-.4f,44}},
		{{2840,609,532,358,-.15f,.46f,-102},{3370,1438,698,478,.31f,-.18f,-96},
		 {2860,2480,587,704,.2f,.42f,117},{3330,3270,744,342,.11f,.38f,-142},
		 {3940,2850,408,633,-.29f,-.16f,-106}},
		{{5110,817,533,478,.32f,-.17f,-119},{4790,1800,189,467,-.24f,-.28f,-44},
		 {5090,2600,375,282,.17f,-.16f,-97},{4790,3111,229,446,.21f,.36f,92}}
	};
	float Recess = 0.f, Proud = 0.f;
	for (const FSpur& B : Blocks[Index + 1])
	{
		if (!B.HalfWidth) break;
		const float U = Y - B.Y - B.Lean * (Z - B.Z);
		const float V = Z - B.Z - B.Dip * (Y - B.Y);
		const float Flank = FMath::Min(1.46f * (U + B.HalfWidth), .59f * (B.HalfWidth - U));
		const float End = FMath::Min(1.13f * (V + B.HalfHeight), .39f * (B.HalfHeight - V));
		const float Lip = FMath::Min(Flank, End);
		if (Lip < -35.f) continue;
		const float Throw = FMath::Clamp(Lip, 0.f, FMath::Max(0.f, FMath::Abs(B.Throw) + .082f * U - .044f * V));
		Shade *= 1.f - .39f * FMath::Max(0.f, 1.f - FMath::Abs(Lip) / 35.f);
		if (B.Throw < 0.f) Proud = FMath::Max(Proud, Throw);
		else Recess = FMath::Max(Recess, Throw);
	}
	return Recess - Proud;
}

// Subdivide the larger slabs at oblique joints. Linear interpolation
// over a triangle keeps the broken outlines straight between kinks.
static float Cleave(float U, float V)
{
	const float X = FMath::FloorToFloat(U), Y = FMath::FloorToFloat(V);
	const float A = U - X, B = V - Y;
	auto Sample = [](float I, float J) { return Noise(.71f * I + .37f, .83f * J - .22f); };
	const float Corner = A > B ? Sample(X + 1.f, Y) : Sample(X, Y + 1.f);
	return (1.f - FMath::Max(A, B)) * Sample(X, Y) + FMath::Abs(A - B) * Corner +
		FMath::Min(A, B) * Sample(X + 1.f, Y + 1.f);
}

static float Splinter(float Y, float Z, float Weight, float& Light)
{
	if (Weight <= 0.f) return 0.f;
	const float Long = Cleave((Y + .11f * Z) / 173.f, (Z - .26f * Y) / 942.f);
	const float Short = Cleave((Y - .23f * Z) / 298.f, (Z + .42f * Y) / 529.f);
	const float Edge = FMath::Min(Long + .08f, .14f - Short);
	const float Cut = FMath::Max(0.f, 1.f - 5.f * FMath::Abs(Edge));
	const float Throw = FMath::Clamp(Edge * 4.f, 0.f, 1.f) * (31.f + 29.f * Short);
	Light *= 1.f + Weight * (.24f * Long - .13f * Short - .19f * Cut);
	return Weight * (8.f * Cut - Throw);
}

// On this short buttress each bed on the shared wall grid is only
// about 12 cm high. Cut individual edges on the nearest interior rows.
static Crag::FJoint FinJoint(float Across, float H, TConstArrayView<float> Joints, int32 Layer)
{
	const float D = FMath::Abs(Across);
	const float Rise = H - Terrace;
	const float Scale = (Survey()[Minaret].Height - Terrace) / HighPoint;
	const float Low = Layer == 1 ? Joints[0] : .5f * (Joints[Layer - 1] + Joints[Layer]);
	const float High = Layer == Joints.Num() - 2 ? Joints.Last() : .5f * (Joints[Layer] + Joints[Layer + 1]);
	// One deep horizontal split on the broad face. The two lips and
	// their root feed IndexSplits just like the natural cross joints.
	if (Low * Scale <= 130.f && 130.f < High * Scale && Across < 0.f)
	{
		const float Open = Span(D, 9.f, 69.f, 9.f);
		return {H + .45f * Noise(.024f * D, .7f), 15.f * Open, 0, Open,
			.96f + 1.18f * FMath::SmoothStep(21.f, 42.f, D)};
	}

	struct FEdge { float Rise, Side, Depth; };
	static constexpr FEdge Edges[] = {
		{177,-17,2.6f}, {213,-31,2.4f}, {252,10,2.5f}, {289,-14,2.2f}, {328,-24,2.4f},
		{353,-11,2.1f}, {391,-32,2.6f}, {431,-17,2.2f}, {469,12,2.4f}, {506,-15,2.3f},
		{544,-27,2.6f}, {586,-14,2.1f}, {624,10,2.4f}, {658,-22,2.5f}, {694,-12,2.2f},
		{734,-31,2.4f}, {777,-18,2.2f}, {815,11,2.5f}, {851,-13,2.3f}, {890,-23,2.5f},
		{928,-14,2.2f}, {973,-26,2.4f}, {1019,-16,2.5f}, {1053,11,2.3f}, {1093,-14,2.1f},
		{1133,-28,2.4f}, {1170,-12,2.2f}, {1211,11,2.4f}, {1250,-21,2.6f}, {1287,-12,2.1f},
		{1327,-28,2.4f}, {1378,-16,2.2f}, {1425,-30,2.5f}, {1475,-12,2.3f}, {1514,11,2.6f},
		{1553,-19,2.2f}, {1590,-31,2.4f}, {1629,-15,2.1f}, {1672,10,2.5f}, {1710,-16,2.4f},
		{1750,-29,2.4f}, {1792,-13,2.6f}, {1836,-20,2.3f}, {1884,-31,2.6f}, {1925,-15,2.4f},
		{1965,-24,3.8f}
	};
	const int32 I = Algo::LowerBoundBy(Edges, Low * Scale, &FEdge::Rise);
	float Lip = 0.f;
	if (I < UE_ARRAY_COUNT(Edges) && Edges[I].Rise < High * Scale)
	{
		const auto& Edge = Edges[I];
		const float Width = Rise > 1950.f ? 19.f : 6.f + 2.4f * Noise(.07f * Rise, 3.2f);
		Lip = Edge.Depth * (1.f - FMath::SmoothStep(Width, Width + 8.f, FMath::Abs(Across - Edge.Side)));
	}
	const float Dip = 2.1f * Noise(.024f * Across, .013f * Rise) * FMath::SmoothStep(0.f, 22.f, D);
	return {H + Dip, Lip, 0, 0};
}

// Short fractures on the toe block and the slab. One picked row per
// fracture, tilted into the bank, with both ends tapering into the rock.
// The two broad faces above the inside corner stay intact.
static Crag::FJoint OnlineJoint(const Crag::FColumn& C, TConstArrayView<float> Joints, int32 Layer, float H)
{
	struct FScar { float Z, Across, Half, Throw, Dip; };
	static constexpr FScar Scars[] = {
		{97,31,34,8,-.13f}, {174,-35,16,6,.22f}, {223,22,17,5,.12f},
		{263,21,24,8,-.09f}, {303,-16,20,6,.17f}, {344,-28,18,8,-.14f},
		{390,39,26,4,.21f}, {448,-18,18,7,.16f}, {486,19,21,9,-.08f},
		{524,-21,23,5,-.21f}, {572,25,26,7,.09f}, {682,-31,30,6,-.13f},
		{725,24,23,9,-.17f}, {759,-15,29,6,-.22f},
		{802,18,16,2.4f,.13f}, {843,-21,18,2.7f,-.2f}, {885,23,15,2.3f,-.17f},
		{931,-14,11,2.6f,.11f}, {964,17,12,2.4f,-.09f}, {1008,-23,18,2.6f,-.16f},
		{1041,25,13,2.3f,.21f}, {1082,-16,15,2.6f,-.19f}, {1113,18,12,2.5f,-.14f},
		{1151,-14,17,2.7f,.18f}, {1195,16,11,2.4f,.18f}, {1231,-24,22,3.8f,-.16f}
	};
	const float Y = C.Y - C.Crack->Y;
	if (H >= OnlineFold || FMath::Abs(Y) > 85.f) return {H, 0, 0, 0};
	const float Scale = C.Rim / HighPoint;
	const float Before = Scale * (Joints[Layer] - Joints[Layer - 1]);
	const float After = Scale * (Joints[Layer + 1] - Joints[Layer]);
	const int32 I = Algo::LowerBoundBy(Scars, H - .5f * Before, &FScar::Z);
	if (I >= UE_ARRAY_COUNT(Scars) || Scars[I].Z >= H + .5f * After) return {H, 0, 0, 0};
	const auto& Cut = Scars[I];
	const float Along = Y - Cut.Across;
	const float Ends = 1.f - FMath::SmoothStep(.54f * Cut.Half, Cut.Half + 5.f, FMath::Abs(Along));
	const float Strength = Ends * FMath::SmoothStep(2.f, 12.f, FMath::Abs(Y));
	const float MaxDip = .26f * FMath::Min(Before, After);
	const float Chip = Noise(.05f * Y, .023f * H);
	const float Dip = FMath::Clamp(Cut.Dip * Along + 1.4f * Chip, -MaxDip, MaxDip);
	return {H + Strength * Dip, Strength * Cut.Throw * (1.f + .19f * Chip), 0, 0};
}

Crag::FJoint Joint(const Crag::FColumn& C, TConstArrayView<float> Joints, int32 Layer)
{
	const float Z = Joints[Layer];
	const bool bBoundary = Layer == 0 || Layer == Joints.Num() - 1;
	const float Y = C.Y, Floor = Foot(Y);
	const float Break = Stance(*C.Crack);
	const float D = FMath::Abs(Y - C.Crack->Y);
	float H = FMath::Lerp(Floor, C.Rim, Z / HighPoint);
	// A single row visits both stances at different world elevations.
	if (Break && D < 240.f)
	{
		const float Bed = Z <= TorBelay ? Z * Break / TorBelay :
			FMath::Lerp(Break, C.Rim, (Z - TorBelay) / (HighPoint - TorBelay));
		H = FMath::Lerp(Bed, H, FMath::SmoothStep(142.f, 240.f, D));
		if (Z == TorBelay && D < 142.f) return {Break, 4.f, 0, 0};
	}
	if (bBoundary) return {H, 0, 0, 0};
	if (C.Crack == &Survey()[Offline]) return OnlineJoint(C, Joints, Layer, H);
	if (C.Crack == &Survey()[Minaret] && D <= 160.f)
		return FinJoint(Y - C.Crack->Y, H, Joints, Layer);

	// Redistribute the existing rows locally. Keep a complete row on
	// both corners even at a distance, without reseeding the other climbs.
	if (C.Crack == &Survey()[Tor] && D < 360.f && Z >= 1430.f && Z <= 1565.f)
	{
		const float T = Joints[Layer - 1] < 1430.f ? 0.f :
			Joints[Layer + 1] > 1565.f ? 1.f : (Z - 1430.f) / 135.f;
		const float Roof = FMath::Lerp(RoofHeel, RoofLip, T);
		return {FMath::Lerp(Roof, H, FMath::SmoothStep(185.f, 360.f, D)), 0, 0, 0};
	}

	const float Local = H - C.Crack->BaseZ;
	const int32 Line = int32(C.Crack - Survey().GetData());
	// Don't put the same little shelf on every mesh row. A sealed
	// interval can expose chips on either bank. On an open seam the
	// only ledges are the ends of actual cross joints and broken plates.
	const float Covered = 1.f - C.Crack->Exposure(H);
	const float Skew = (C.Rim - Floor) / HighPoint;
	const float Below = Z - Joints[Layer-1], Above = Joints[Layer+1] - Z;
	const float Room = .29f * Skew * FMath::Min(Below, Above);
	const float Along = Y - C.Crack->Y;
	const float Grain = Noise(.016f * Y, .026f * H);
	const float Plane = Noise(.004f * Y, .006f * H);
	const float Scatter = Noise(.021f * Y, .023f * H);
	const float Reach = FMath::SmoothStep(2.f, 13.f, D) * (1.f - FMath::SmoothStep(58.f, 109.f, D));
	const float Panel = Break ? Span(H, Break - 10.f, Break + 175.f, 36.f) : 0.f;
	const float Amount = Reach * FMath::SmoothStep(0.f, 34.f, Local) * (1.f - Panel);
	const float Bias = Noise(.0037f * C.Crack->Y, Z * .031f);
	const float Chip = FMath::Abs(D - 24.f - 18.f * Bias);
	const float Broken = FMath::SmoothStep(-.16f, .24f, FMath::Sign(Along) * Bias + .5f * Scatter + .24f * Grain)
		* (1.f - FMath::SmoothStep(5.f, 20.f, Chip));
	const float Overlap = Line == Ratt ? Span(H, 686.f, 724.f, 18.f) : 0.f;
	// A blunt end can leave a scar on one side of the break. Avoid a
	// pair of horizontal treads on each row of the closed seam.
	const bool bRemnants = Line == Ratt || Line == Canape;
	const float Scar = Bias * Along <= 0.f ? 0.f : Broken * (bRemnants ?
		FMath::SmoothStep(.075f, .29f, FMath::Abs(Bias)) : 1.f);
	const float Edge = Covered * Scar + 1.14f * Overlap * (1.f - FMath::SmoothStep(37.f, 65.f, D));
	const float Size = Line == Ratt ? 3.8f : 5.2f;
	float Lip = Size * Edge * (1.f + .38f * Scatter);
	// Remnants on the broken slab and the return above Right Lite.
	// The long axes dip into the wall. Only part of a remnant exposes
	// enough of its upper edge to curl the fingertips around it.
	struct FChip { float Rise, Centre, Half, Depth; };
	static constexpr FChip Slab[] = {
		{274,23,17,4.7f}, {310,-14,11,3.8f}, {357,21,15,4.f}, {389,16,11,3.4f},
		{421,-22,16,3.2f}, {468,18,16,5.3f}, {507,-14,12,4.f}, {550,24,17,3.6f},
		{578,-27,13,4.7f}, {619,-14,11,3.2f}, {652,-23,18,4.4f}, {694,18,14,4.3f},
		{740,-18,15,3.7f}, {772,23,14,4.1f}, {814,-16,11,4.3f}, {855,15,12,4.7f},
		{898,32,14,4.f}, {933,19,15,4.5f}, {974,-17,13,4.1f},
		{1205,-24,14,3.8f}, {1246,17,16,4.3f}, {1284,-19,12,4.f},
		{1323,-26,14,3.7f}, {1362,21,12,3.6f}, {1408,-17,13,4.4f}
	};
	static constexpr FChip Return[] = {
		{258,22,14,3.8f}, {300,-17,12,3.4f}, {337,-30,17,3.2f}, {375,16,10,3.7f},
		{417,-16,11,3.2f}, {447,23,17,4.1f}, {491,14,12,3.3f}, {532,-18,12,3.4f},
		{560,-28,16,3.5f}, {611,15,12,3.9f}, {647,-19,10,3.4f}, {679,20,11,3.6f},
		{746,-17,15,3.8f}, {784,20,11,3.4f}, {813,-23,14,3.7f},
		{1097,-14,12,3.1f}, {1127,23,15,3.8f}, {1163,-24,14,3.4f},
		{1201,18,13,3.4f}, {1240,-16,15,4.2f}, {1276,23,12,3.4f}, {1314,-18,12,3.6f},
		{1582,20,13,3.3f}, {1625,-16,12,3.4f}, {1668,24,16,3.6f},
		{1700,-13,11,3.2f}, {1732,-30,14,4.f}, {1778,17,12,3.7f}, {1811,-26,16,4.f},
		{2256,16,14,3.8f}, {2294,-21,10,3.5f}
	};
	float Tilt = 0.f;
	if (bRemnants && Covered > 0.f && D < 58.f)
	{
		const auto Chips = Line == Ratt ? MakeConstArrayView(Return) : MakeConstArrayView(Slab);
		const int32 I = Algo::LowerBoundBy(Chips, Local - .5f * Skew * Below, &FChip::Rise);
		if (I < Chips.Num() && Chips[I].Rise < Local + .5f * Skew * Above)
		{
			const auto& Tip = Chips[I];
			const float Ends = 1.f - FMath::SmoothStep(.54f * Tip.Half, Tip.Half + 4.f, FMath::Abs(Along - Tip.Centre));
			Lip = FMath::Max(Lip, Tip.Depth * Ends * Covered * (1.19f + .29f * Plane));
			Tilt = Ends * (Along - Tip.Centre) * (.44f * Bias + .13f * FMath::Sign(Tip.Centre));
		}
	}
	const float Dip = FMath::Clamp(.14f * Along * Plane + 3.3f * Grain + Tilt, -Room, Room);
	Crag::FJoint Shape{H + Dip * Amount * Covered, Lip * Amount, 0, 0};
	if (!Panel && D <= 218.f && C.Crack->CornerSlope(H) == 0.)
		Bohus::CrossCut(Shape, Fractures(Line), Along, Local, H, Below, Above, Skew);
	return Shape;
}

FLinearColor Granite(float Y, float Z)
{
	// Pale, newly broken faces on the two western ribs. The central
	// recess is cooler and carries dark runoff from the upper tier.
	const float Block = Noise(.00158f * (Y + .136f * Z), .00093f * Z + .43f);
	const float Rain = Noise(.0071f * Y + .00019f * Z + .22f * Block, .00052f * Z);
	const float Vein = Noise(.021f * Y - .00081f * Z, .0014f * Z + .17f * Rain);
	const float Fresh = FMath::SmoothStep(-.32f, .36f, Block + .26f * Vein + .16f * Rain);
	const float Wet = FMath::SmoothStep(.055f, .41f, Rain + .52f * Vein - .21f * Block);
	const float Shade = Span(Y + .093f * Z, 690.f, 1710.f, 692.f);
	const float Ground = FMath::SmoothStep(35.f, 890.f, Z);
	const auto Pink = FMath::Lerp(FLinearColor(.146f,.136f,.147f), FLinearColor(.413f,.262f,.232f), Fresh);
	const auto Stone = FMath::Lerp(Pink, FLinearColor(.056f,.053f,.067f), .72f * Wet + .25f * Shade);
	return Stone * ((.79f + .21f * Ground) * (1.f + .11f * Vein));
}

// Keep the setback local to the stance. Interpolating the step along the
// whole cliff would cut a horizontal shelf across neighbouring routes.
static FVector BankAt(const FClimbCrack& S, float Z, float Y)
{
	FVector P = S.Point(Z);
	const float Break = Stance(S);
	if (Break && Z > Break)
	{
		const float Step = S.MouthX(Break + 2.f) - S.MouthX(Break);
		P.X -= Step * FMath::Clamp((Z - Break) * .5f, 0.f, 1.f) *
			FMath::SmoothStep(95.f, 164.f, FMath::Abs(Y - S.Y)) * (1.f - FMath::SmoothStep(Break, Break + 620.f, Z));
	}
	return P;
}

// On Tor Line a dark wedge drops below the pale, square right bank.
// The point of the wedge projects farther than either outer shoulder.
// Keep the mitred entrance and both bearing surfaces of the jam intact.
static void RoofBanks(float Across, float Z, float Weather, FVector& P, float& Relief, FLinearColor& Rock)
{
	const float D = FMath::Abs(Across);
	const float Wing = Span(D, 27.f, 106.f, 20.f);
	const float Outer = FMath::SmoothStep(RoofHeel, RoofLip, Z);
	const float Lip = Span(Z, RoofHeel, RoofLip + 88.f, 43.f);
	const float Cover = Wing * Lip;
	const float Rise = Z - RoofLip;
	const float Fresh = FMath::SmoothStep(0.f, 9.f, D) * Span(D, 0.f, 97.f, 40.f) * Lip;
	if (Across < 0.f)
	{
		const float Ridge = FMath::Max(0.f, 23.f - .36f * FMath::Abs(D - 22.f + .18f * Rise));
		const float Beak = FMath::Max(0.f, Ridge - .23f * FMath::Abs(Rise));
		Relief = FMath::Lerp(Relief, .15f * D - Beak * Outer + 2.7f * Weather, Cover);
		P.Z -= Cover * Beak * (.18f + .31f * Outer);
		const float Damp = Noise(.053f * D, .071f * Rise) + .34f * Noise(.14f * D, .19f * Rise);
		const float Patch = FMath::SmoothStep(.11f, .43f, Damp) * Span(D + .24f * Rise, 8.f, 63.f, 15.f);
		const FLinearColor Cheek = FMath::Lerp(FLinearColor(.108f, .088f, .081f),
			FLinearColor(.274f, .316f, .266f), .89f * Patch * Outer);
		Rock = FMath::Lerp(Rock, Cheek, Fresh * .89f);
	}
	else
	{
		const float Fracture = Rise + .47f * D - 37.f + 2.9f * Weather;
		const float Line = (1.f - FMath::SmoothStep(.3f, 4.f, FMath::Abs(Fracture))) *
			FMath::SmoothStep(27.f, 52.f, D);
		const float Corner = FMath::Max(0.f, D - 78.f - .24f * Rise);
		Relief = FMath::Lerp(Relief, 2.f + .38f * Corner + 2.6f * Line + 1.1f * Weather, Cover);
		P.Z += Cover * (.072f * D - 4.3f + .9f * Weather);
		Rock = FMath::Lerp(Rock, FLinearColor(.308f, .259f, .216f), Fresh * .77f) * (1.f - .63f * Line * Cover);
	}
}

void SetPoint(const Crag::FSurface& Mesh, FProcMeshVertex& Vertex, const Crag::FColumn& C,
	float Z, float Projection, float Recess)
{
	using namespace Crag;
	const FClimbCrack& S = *C.Crack;
	const int32 K = FMath::Abs(C.Offset);
	const float Side = C.Offset < 0 ? -1.f : 1.f;
	if (K <= MouthColumn)
	{
		const float Open = S.Exposure(Z);
		const double X = S.MouthX(Z) + Open * Inset[K];
		const FVector2D Edges = S.Section(X, Z);
		double Y = !K ? .5 * (Edges.X + Edges.Y) : Side < 0 ? Edges.X : Edges.Y;
		if (&S == &Survey()[Tor] && Z > RoofHeel - 75.f && Z < RoofLip + 75.f)
		{
			// Miter the two turns. Offsetting a buried row along X and
			// lifting it by d*tan(angle/2) gives depth d in both planes.
			const auto& Slot = RoofSlot();
			const FTransform Frame = Slot.Frame();
			const FVector Normal = Frame.GetUnitAxis(EAxis::X);
			const double Lift = Inset[K] * Normal.Z / (1. + Normal.X);
			if (Z >= RoofHeel && Z <= RoofLip)
			{
				const FVector Local = Frame.InverseTransformPosition({X, Y, Z + Lift});
				const FVector2D Opening = Slot.Section(Local.X, Local.Z);
				Y = Frame.GetLocation().Y + (!K ? Slot.Point(Local.Z).Y : Side < 0 ? Opening.X : Opening.Y);
			}
			Z += Lift * Span(Z, RoofHeel, RoofLip, 75.f);
		}
		const float Light = K == MouthColumn ? .86f : .042f + .47f * FMath::Square(1.f - Inset[K] / FClimbCrack::Depth);
		Mesh.SetPoint(Vertex, {X,Y,Z}, Haller::Granite(Y,Z) * FMath::Lerp(.93f, Light, Open));
		return;
	}

	const auto Lines = Survey();
	const int32 Line = int32(&S - Lines.GetData());
	const int32 Left = Side < 0.f ? Line - 1 : Line;
	const int32 Next = Line + int32(Side);
	const float Across = C.Y - S.Y;
	const float D = FMath::Abs(Across);
	const float A = Left < 0 ? WestEnd : Lines[Left].Y;
	const float B = Left == Canape ? EastEnd : Lines[Left + 1].Y;
	const float U = (C.Y - A) / (B - A);
	const float Floor = Foot(C.Y);
	const float T = FMath::Clamp((Z - Floor) / (C.Rim - Floor), 0.f, 1.f);
	const float Break = Stance(S);
	const float StanceMask = Break ? Span(Z, Break - 8.f, Break + 175.f, 20.f) *
		(1.f - FMath::SmoothStep(85.f, 122.f, D)) : 0.f;

	// The phase of a seam's drift follows a row of granite, including
	// across the large difference in height between Tor and Online.
	// Keep the full movement of the lip in the tightly sampled columns.
	FVector P = BankAt(S, Z, C.Y);
	auto Drift = [&](const FClimbCrack& Trace)
	{
		const float H = FMath::Lerp(Trace.BaseZ, Trace.Height, T);
		return double(Trace.PathOffset(H));
	};
	// Keep centimetre-scale chips local. Extruding each deviation of
	// the lip across the slab corrugates even a perfectly planar face.
	const float LipWeight = 1.f - FMath::SmoothStep(15.f, 54.f, D);
	const double Centre = P.Y;
	const double Broad = FMath::Lerp(double(S.PathOffset(Z)), Drift(S), FMath::SmoothStep(100.f, 240.f, D));
	const double Here = FMath::Lerp(Broad, Centre - S.Y, LipWeight);
	const double There = Lines.IsValidIndex(Next) ? Drift(Lines[Next]) : 0.;
	const float Mix = Lines.IsValidIndex(Next) ? FMath::SmoothStep(132.f, B - A - 132.f, D) :
		FMath::SmoothStep(150.f, B - A, D);
	P.Y = C.Y + FMath::Lerp(Here, There, Mix);

	float ToEdge = D;
	if (LipWeight > 0.f)
	{
		const FVector2D Edges = S.Section(S.MouthX(Z), Z);
		const double Lip = Side < 0.f ? Edges.X : Edges.Y;
		P.Y += (Lip - Centre) * FMath::Max(0, FirstColumn - K) / (FirstColumn - MouthColumn);
		ToEdge = FMath::Lerp(D, float(FMath::Abs(P.Y - Lip)), LipWeight);
	}
	const float Weather = Noise(.0083f * C.Y - .0015f * Z, .0071f * Z);
	float Light = 1.f;
	const float Panel = Plan(Left, U, T, P.X, Light);
	const float Step = Plates(Left, C.Y, Z, Light);
	const float Apron = FMath::SmoothStep(60.f, 221.f, Z - Floor);
	const float FarX = Panel + Step * (.59f + .41f * Apron);
	// Long bedding planes terminate in shorter, pitched blocks at the
	// crack. Assign a different strike to each of the two faces.
	struct FBank { float Negative, Positive, Width, Return; };
	static constexpr FBank Strike[] = {
		{.16f,2.28f,160,.12f}, {-.34f,.25f,88,-.39f}, {.36f,-.21f,79,.19f},
		{.54f,-.37f,117,.13f}, {-.22f,.33f,112,-.21f}, {.11f,-.035f,134,.06f},
		{.29f,-.23f,101,-.46f}, {.035f,.065f,83,.26f}
	};
	const auto& Bank = Strike[Line];
	const float Angle = Side < 0 ? Bank.Negative : Bank.Positive;
	const float Width = Bank.Width + 19.f * Noise(Z * .002f, S.Y * .005f);
	const float Exposed = FMath::SmoothStep(9.f, 104.f, D);
	float Relief = Angle * FMath::Min(Width, ToEdge) + Bank.Return * FMath::Max(0.f, D - Width);
	const float Face = Noise(.0049f * C.Y + .001f * Z, .0027f * Z);
	const float Grain = Noise(.047f * C.Y, .031f * Z);
	Relief += Exposed * (13.f * Face + 4.f * Weather + 1.6f * Grain);
	float Near = 63.f, Far = 223.f;
	if (Line == Offline)
	{
		// Measure across the wall in the fixed frame. Moving the two
		// breaks with the drifting seam would turn the slab into a tube.
		const float Y = P.Y - S.Y;
		const float Slab = Span(Z, OnlineEdge, OnlineFold - 66.f, 59.f);
		const float EdgeHeight = AboveEdge(Y, Z);
		const float FootBlock = FMath::Clamp(-EdgeHeight / 57.f, 0.f, 1.f);
		const float Split = FMath::Abs(Y + 182.f - .094f * Z);
		const float Beak = FMath::Max(0.f, FMath::Min(77.f - .52f * Split, .8f * (Z - 295.f) - .16f * Y));
		const float Rib = FMath::Max(0.f, FMath::Min(42.f - .21f * Split, 21.f - .53f * FMath::Abs(EdgeHeight + 192.f)));
		const float Inward = FMath::Max(0.f, AboveFold(Y, Z));
		const float Turn = FMath::Clamp(Inward / 44.f, 0.f, 1.f);
		Relief = OnlinePlane(Y, Z) - OnlinePlane(S.PathOffset(Z), Z);
		Relief += Exposed * (5.f * Face + 2.3f * Weather - FootBlock * (Beak + Rib));
		Relief += Turn * Angle * D;
		// Shallow, oblique spalls on the ramp present sloping facets
		// between the narrow exposed edges of the sheet.
		Relief += Slab * FMath::SmoothStep(2.f, 17.f, D) *
			(2.4f * Grain + 4.5f * Noise(.021f * Y, .009f * Z));
		Light *= 1.f - .1f * Slab - .16f * (1.f - FMath::SmoothStep(0.f, 26.f, Inward)) *
			FMath::SmoothStep(OnlineFold - 45.f, OnlineFold, Z);
		Near = 182.f;
		Far = 394.f;
	}
	else if (Line == Minaret)
	{
		const float Crown = FMath::SmoothStep(3060.f, 3200.f, Z);
		const float Flank = Side > 0.f ? 2.28f - .98f * Crown : .16f;
		const float Shoulder = FMath::Clamp(D - 39.f, 0.f, 33.f) * FMath::SmoothStep(1350.f, 1500.f, Z);
		Relief = Flank * (FMath::Min(195.f, D) - .8f * FMath::Min(18.f, D))
			+ Shoulder * (Side > 0.f ? .72f : .32f)
			+ FMath::SmoothStep(44.f, 154.f, D) * (19.f * Face + 8.f * Weather);
		// The starting split runs through the inside of a taper on the
		// left. Its two constrictions must both be in reach from the mat.
		if (Side < 0.f && Z < Terrace + 189.f)
		{
			const float Block = Noise(.0032f * C.Y + .0008f * Z, .0021f * Z);
			const float Dip = C.Y + .21f * Z + 63.f * Block;
			const float Cut = Noise(.008f * Dip, .0043f * Z);
			const float Cross = Noise(C.Y * .011f + .004f * Z, .009f * Z);
			const float Taper = Flank * (D - .8f * FMath::Min(18.f, D)) +
				FMath::SmoothStep(8.f, 190.f, D) * (32.f * Block + 12.f * Cut + 7.f * Cross);
			Relief = FMath::Lerp(Relief, Taper, Span(Z - Terrace, 112.f, 160.f, 29.f));
		}
		const float Notch = Span(D, 67.f, 77.f, 24.f);
		const float Rise = Side < 0.f ? 14.f : -42.f;
		P.Z += Crown * (1.f - FMath::SmoothStep(122.f, 192.f, D)) *
			(Rise * FMath::Clamp((D - 5.f) / 58.f, 0.f, 1.f) - 27.f * Notch);
		Relief += Crown * Notch * 32.f;
		Light *= 1.f - .39f * Crown * Notch;
		Near = 142.f;
		Far = 320.f;
	}
	else
	{
		const float Slope = S.CornerSlope(Z);
		if (Slope != 0.f)
		{
			// The returning face meets the *lip*, not the centre of
			// the opening. Beyond this lip the same plane is a jaw.
			const float Full = FMath::Abs(S.Corners[0].Slope);
			const bool bThrough = Slope * Side < 0.f;
			const float Gradient = bThrough ? -1.f / Full : -Full * .73f;
			const float Length = bThrough ? 155.f : 113.f;
			const float Plane = Gradient * FMath::Min(ToEdge, Length) + .09f * FMath::Max(0.f, D - Length);
			const float Turn = FMath::Abs(Slope) / Full;
			Relief = FMath::Lerp(Relief, Plane + FMath::SmoothStep(25.f, 96.f, D) *
				(4.6f * Weather + .8f * Grain), Turn);
			Near = FMath::Lerp(Near, 131.f, Turn);
			Far = FMath::Lerp(Far, 311.f, Turn);
		}
		else if (Line == Mallorol && Side > 0.f)
		{
			// Outside of the overlap. Its left edge rises into the
			// diagonal under the cap rather than rounding into the slab.
			const float Vein = Z - .37f * Across;
			Relief -= FMath::Min(77.f, .75f * ToEdge) * Span(Vein, 2000, 2940, 140);
			Near = 114.f;
			Far = 287.f;
		}
		if (Line == Tor && Z > RoofHeel - 81.f && Z < RoofLip + 184.f)
		{
			const float Ceiling = Span(Z, RoofHeel, RoofLip, 75.f);
			Relief *= 1.f - Ceiling * (1.f - FMath::SmoothStep(46.f, 129.f, D));
		}
	}

	const float Open = FMath::Clamp((D - Near) / (Far - Near), 0.f, 1.f);
	Relief = FMath::Lerp(Relief, FarX - float(P.X), Open);
	Light = FMath::Lerp(1.f, Light, Open);
	const float Shoulder = Line == Offline ? 169.f : 71.f;
	Relief += Splinter(C.Y, Z, FMath::SmoothStep(Shoulder, Shoulder + 102.f, D) * Apron, Light);
	FLinearColor Rock = Haller::Granite(P.Y,Z);
	if (Line == Offline)
	{
		// The dark grey ramp runs under a freshly split, paler wall.
		// The right jaw is cleanest above the fold in the footage.
		const float Y = P.Y - S.Y;
		const float High = FMath::SmoothStep(-6.f, 10.f, AboveFold(Y, Z));
		const float Ramp = FMath::SmoothStep(-5.f, 8.f, AboveEdge(Y, Z));
		const float Jaw = Side > 0.f ? 1.f : .53f;
		const float Fresh = (.16f + .22f * Ramp + .39f * High * Jaw) *
			(1.f - FMath::SmoothStep(154.f, 335.f, D)) * FMath::SmoothStep(0.f, 14.f, D);
		const FLinearColor GrainTint = FMath::Lerp(FLinearColor(.29f,.274f,.26f),
			FLinearColor(.526f,.458f,.384f), High);
		Rock = FMath::Lerp(Rock, GrainTint * (1.f + .29f * Face + .15f * Grain), Fresh);
	}
	if (Line == Tor && D < 140.f && Z > RoofHeel - 43.f && Z < RoofLip + 131.f)
		RoofBanks(Across, Z, Weather, P, Relief, Rock);
	P.X += (Relief - Projection) * (1.f - StanceMask);
	const float Shadow = FMath::SmoothStep(50.f, 487.f, float(P.X)) * .39f;
	Mesh.SetPoint(Vertex, P, Rock * ((1.f - Shadow) * Light * (1.f - .33f * Recess)));
	Vertex.Color.A = FMath::RoundToInt(255.f * (1.f - FMath::SmoothStep(44.f, 128.f, D)));
}

void BuildTerrace(Crag::FSurface& Terrain, FCragWalk& Walk)
{
	constexpr int32 Columns = 108, Rows = 38;
	const int32 Start = Terrain.Section.ProcIndexBuffer.Num();
	// The skirt and the walk surface meet at a single lip, wide enough
	// to move the gear mat and belay on the Dinaret shelf.
	Terrain.Grid(Columns, Rows + 12, [&](int32 I, int32 J)
	{
		const float Y = FMath::Lerp(-6600.f, Survey()[Minaret].Y + 140.f, float(I) / Columns);
		const float Top = Foot(Y);
		const float Across = Y - Survey()[Minaret].Y;
		// Turn the exposed skirt back into the cliff immediately to the
		// right of the stance. The walking lip follows the same corner.
		const float Front = -487.f + 96.f * Noise(.004f * Y, 1.3f) + 35.f * Noise(.012f * Y, .3f);
		const float Lip = FMath::Lerp(Front, FMath::Min(1.6f * Across - 12.f, -118.f + 6.f * Across),
			FMath::SmoothStep(-91.f, -2.f, Across));
		const float T = FMath::Min(1.f, float(J) / Rows);
		const float Z = FMath::Lerp(-60.f, Top, T);
		const float Joint = Y + 6170.f + .18f * (Z - Top);
		const float Split = FMath::Min(FMath::Abs(Joint), FMath::Abs(Joint - 287.f + .32f * Z));
		const float Edge = FMath::Max(0.f, 1.f - Split / 58.f);
		const float Block = FMath::Clamp((Z + .42f * Joint - 571.f) * 1.21f, 0.f, 129.f);
		const float Footing = FMath::Clamp(1.f - T, 0.f, 1.f);
		const float X = J < Rows ? Lip - 178.f * Footing
			+ FMath::Min(1.f, 6.f * Footing) * (87.f * Edge + Block - 104.f + 14.f * Noise(.006f * Y, .005f * Z))
			: FMath::Lerp(Lip, 480.f, float(J - Rows) / 12.f);
		const FVector Point(X,Y,Z);
		if (J == Rows) Walk.TerraceLip.Add(Point);
		Terrain.Point(Point, Granite(Y, Z) * (.66f + .27f * T - .4f * Edge));
	});
	Walk.Index(Terrain.Section, FCragWalk::Terrace, Start + Rows * Columns * 6);
}
}
