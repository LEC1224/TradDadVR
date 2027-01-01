#include "Haller.h"

#include "CragWall.h"
#include "BohusFractures.h"
#include "Algo/BinarySearch.h"

namespace Haller
{
using Crag::Noise;
using Crag::Span;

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
	// Online leans out continuously. The two broad mouths pinch in
	// behind the lips, so the way through is a deeper thumb-fist stack.
	static constexpr F::FStation Wide[] = {
		{0,0,8.8f,0}, {183,0,9.f,-19}, {332,-23,9.4f,-40,0,0,1.4f},
		{481,-36,8.8f,-78,0,0,.7f}, {598,-19,9.1f,-94,0,0,1.6f},
		{785,32,8.9f,-129,0,0,.5f}, {871,44,9.2f,-151,0,0,1.9f},
		{938,45,9.5f,-170,0,0,3.2f}, {1040,54,9.1f,-194,0,0,1.2f},
		{1198,91,8.8f,-217}, {1344,102,9.3f,-248,0,0,1.7f},
		{1470,89,9.6f,-281,0,0,3.f}, {1625,67,9.1f,-312,0,0,.9f},
		{1740,58,8.8f,-327}, {1900,66,9.3f,-344,0,0,1.3f}, {2000,70,8.9f,-350}
	};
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
	static const F Wall[] = {
		{40,-5800,3200,P::Arete,Fin,0,0,FinRuns,{},true,false,Terrace},
		{88,-4670,2500,P::Fingers,Groove,0,0,GrooveRuns,{},true},
		{-80,-3190,3500,P::Stepped,Spring,0,0,SpringRuns,{},true},
		{-103,-1680,5200,P::Flare,Rib,0,0,RibRuns,{},true},
		{0,0,HighPoint,P::Splitter,Roof,0,0,RoofRuns,{},true},
		{72,1190,2000,P::Offwidth,Wide,0,0,{},{},true},
		{10,2190,4000,P::Stepped,Flake,0,0,FlakeRuns,{},true},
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
		{WestEnd,980}, {-7120,1520}, {-6610,1840}, {-6360,2910}, {-6200,2930}, {-6010,3200}, {-5610,3200},
		{-5380,2830}, {-5230,2050}, {-5080,2060}, {-4890,2500}, {-4260,2500}, {-4060,3620}, {-3700,3450},
		{-3520,3500}, {-2990,3500}, {-2700,2950}, {-2480,4660}, {-2130,4720}, {-1840,5200}, {-1380,5200},
		{-1150,4970}, {-920,4380}, {-760,4400}, {-562,5500}, {278,5500}, {570,5070}, {801,4980},
		{995,2000}, {1380,2000}, {1640,3580}, {1890,4000}, {2530,4000}, {2840,4340},
		{3180,4410}, {3410,3820}, {3670,3490}, {4140,4000}, {4680,4000}, {5020,3270}, {5350,3160}, {EastEnd,2120}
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

// Different strikes on the two sides of the nose. Most outcrops
// overlap only at a pointed toe or at the head of a broken return.
static TConstArrayView<Bohus::FSlab> Blocks(int32 Line)
{
	static constexpr Bohus::FSlab Fin[] = {
		{1132,1754,28,-329,.25f,-.29f,75}, {1510,2000,53,362,-.12f,.29f,-106},
		{1820,2400,39,-234,-.14f,-.34f,-45}, {2090,2660,31,309,.21f,.31f,83},
		{2280,2956,40,-366,.25f,-.19f,86}, {2809,3190,45,282,-.31f,-.24f,-62}
	};
	static constexpr Bohus::FSlab Groove[] = {
		{114,574,8,309,-.19f,-.26f,65}, {424,821,13,-234,.32f,-.4f,56},
		{587,1220,21,254,.18f,.31f,-89}, {951,1698,6,-338,.2f,-.14f,76},
		{1224,1883,13,312,-.19f,.32f,59}, {1760,2420,24,-321,-.26f,.18f,-57},
		{1965,2310,17,245,.33f,.24f,63}
	};
	static constexpr Bohus::FSlab Spring[] = {
		{153,737,14,-279,.21f,-.26f,78}, {499,964,17,326,-.19f,.31f,-82},
		{870,1364,26,-234,-.19f,.36f,-54}, {1310,1844,3,378,-.29f,.19f,99},
		{1472,1992,4,-361,.24f,-.21f,72}, {1820,2410,29,387,.14f,.38f,-87},
		{2160,2860,16,-238,-.25f,.31f,59}, {2561,3184,8,312,.31f,-.31f,89},
		{2954,3350,12,-319,.21f,.24f,-66}
	};
	static constexpr Bohus::FSlab Roof[] = {
		{120,618,5,-310,.17f,-.29f,53}, {372,884,9,382,.24f,.27f,72},
		{671,1350,21,-363,-.19f,.14f,-81}, {874,1500,8,318,-.21f,-.19f,81},
		{1477,1940,9,-394,.19f,.24f,86}, {1490,1721,33,331,.34f,.29f,-64},
		{1734,2093,18,376,-.21f,-.24f,69}, {2394,3055,18,-302,.14f,-.16f,71},
		{2649,3402,33,393,.19f,-.25f,-67}, {3020,3654,19,-354,-.22f,-.37f,105},
		{3420,4349,3,335,-.12f,.29f,69}, {4016,4765,9,-363,.26f,-.19f,-74},
		{4530,5203,7,315,.17f,.27f,83}, {4819,5374,8,-287,-.23f,.22f,49}
	};
	static constexpr Bohus::FSlab Flake[] = {
		{80,573,14,-227,.18f,.26f,49}, {398,935,17,312,-.32f,.21f,-91},
		{792,1470,10,-315,-.22f,-.3f,57}, {1322,1700,28,315,.14f,.27f,68},
		{1624,2429,2,357,-.12f,.19f,102}, {2046,2860,11,-271,.23f,-.34f,-62},
		{2240,3014,1,397,.17f,-.15f,118}, {2823,3289,4,-329,.24f,.28f,77},
		{3020,3710,8,308,-.17f,.29f,-63}, {3460,3835,13,-282,.17f,-.26f,70}
	};
	static constexpr Bohus::FSlab Couch[] = {
		{122,918,58,287,.11f,.2f,38}, {526,1318,56,-360,-.19f,.29f,-49},
		{1166,1752,31,329,-.23f,-.18f,52}, {1590,1911,16,-323,.25f,-.27f,69},
		{2210,2922,17,349,.19f,-.23f,101}, {2515,3194,9,-303,.23f,.37f,70},
		{2962,3600,12,329,-.19f,.25f,-93}, {3352,3950,8,-301,.29f,-.22f,84}
	};
	switch (Line)
	{
	case Minaret: return Fin;
	case Ratt: return Groove;
	case Trampoline: return Spring;
	case Tor: return Roof;
	case Mallorol: return Flake;
	case Canape: return Couch;
	default: return {};
	}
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
	// The two unbroken faces of Online have no transverse bedding.
	if (bBoundary || C.Crack == &Survey()[Offline]) return {H, 0, 0, 0};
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

	const float Bank = Noise(Y * .0061f, H * .016f);
	const float Bed = Noise(.0029f * Y, H * .007f);
	const float Scatter = Noise(.021f * Y, .023f * H);
	const float Exposed = FMath::SmoothStep(2.f, 13.f, D);
	const float Panel = Break ? Span(H, Break - 10.f, Break + 175.f, 18.f) * (1.f - FMath::SmoothStep(85.f, 123.f, D)) : 0.f;
	const float Local = H - C.Crack->BaseZ;
	const bool bThin = C.Crack == &Survey()[Minaret] || C.Crack == &Survey()[Ratt];
	// Move short edges from bank to bank with the grain. The sealed
	// fin should have individual crimps rather than full-width steps.
	const float Bias = Noise(.0037f * C.Crack->Y, Z * .031f);
	const float Chip = FMath::Abs(D - 24.f - 18.f * Bias);
	const float BankSide = C.Offset < 0 ? -1.f : 1.f;
	const float Broken = FMath::SmoothStep(-.16f, .24f, BankSide * Bias + .5f * Scatter + .24f * Bank)
		* (1.f - FMath::SmoothStep(5.f, 20.f, Chip));
	// A small overlap on Right Lite lets the climber change hands
	// above the low crux before reaching the first sustained seam.
	const float Overlap = C.Crack == &Survey()[Ratt] ? Span(H, 686.f, 724.f, 18.f) : 0.f;
	const float Edge = (1.f - C.Crack->Exposure(H)) * Broken
		+ 1.14f * Overlap * (1.f - FMath::SmoothStep(37.f, 65.f, D));
	// Short edges on either bank of the sealed sections.
	const float Cut = FMath::SmoothStep(.23f, .53f, Bank + .54f * Scatter + .26f * Bed);
	const float Flake = FMath::SmoothStep(.39f, .6f, -Bank + .22f * Bed);
	const float Lip = FMath::Max(Cut * (5.f + 4.f * Bed), Edge * (bThin ? 3.8f : 5.2f) * (1.f + .38f * Scatter));
	const float Amount = Exposed * (1.f - Panel) * FMath::SmoothStep(0.f, 34.f, Local);
	// Where a cross joint meets a dipping flake one side can continue
	// across the slab, the other dives into a short oblique recess.
	const float Outward = FMath::SmoothStep(39.f, 106.f, D);
	const float Strike = FMath::Clamp((Y - C.Crack->Y) * (.44f + .19f * Bed), -43.f, 43.f);
	const float Tilt = Strike * FMath::Clamp(2.4f * Noise(.0029f * Y, .0024f * H), -1.f, 1.f);
	const float Fork = Outward * FMath::SmoothStep(.26f, .57f, FMath::Abs(Noise(.013f * Y + .004f * H, .0031f * H)));
	const float Split = bThin ? 0.f : FMath::SmoothStep(.46f, .61f, Bank + .26f * Bed + .19f * Fork) * Amount;
	const float Grain = Noise(.011f * Y, .0052f * H);
	const float Skew = (C.Rim - Floor) / HighPoint;
	const float Warp = 1.f - FMath::SmoothStep(.52f, 1.f, FMath::Abs(Bed));
	// Where the skyline drops away a bed can be only a few cm tall.
	// Limit its shift to the space between neighbouring beds. Otherwise
	// a dipping joint can cross its neighbour and leave a paper edge.
	const float Shift = (4.f * Bank + 16.f * Grain + 11.f * Bed + Tilt * Outward) * Skew + 2.2f * Scatter;
	const float Room = .33f * Skew * FMath::Min(Z - Joints[Layer-1], Joints[Layer+1] - Z);
	const float Dip = FMath::Lerp(Shift, FMath::Clamp(Shift, -Room, Room), FMath::SmoothStep(126.f, 235.f, D));
	// Leave areas of unbroken stone between the crossing joints. A
	// 10 cm chip must not stretch into a ledge over the whole buttress.
	const float Fine = 1.f - FMath::SmoothStep(33.f, 96.f, D);
	Crag::FJoint Shape{H + Dip * Amount,
		Fine * (Lip * Amount + Split * (7.f + 5.f * Fork)), Fine * Flake * Amount * 6.f * Warp, Fine * Split,
		2.f * FMath::Max(0.f, Scatter) + Fork * (1.8f + Bank)};
	const int32 Line = int32(C.Crack - Survey().GetData());
	Bohus::CrossCut(Shape, Fractures(Line), Y - C.Crack->Y, Local, H, Z - Joints[Layer-1],
		Joints[Layer+1] - Z, Skew);
	return Shape;
}

FLinearColor Granite(float Y, float Z)
{
	// Broad charcoal water tracks, pale pink fresh fractures and dark
	// orange feldspar on the nose. M_Hallinden supplies the mineral grain.
	const float Dip = Y + .19f * Z;
	const float Block = Noise(.0024f * Dip, .0019f * Z);
	const float Rain = Noise(.0074f * Y + .00025f * Z, .00067f * Z);
	const float Stripe = Noise(.022f * Y + .00061f * Z, .0014f * Z);
	const float Rust = FMath::SmoothStep(-.2f, .32f, Block + .14f * Stripe);
	const float Wet = FMath::SmoothStep(.15f, .56f, Rain + .33f * Stripe - .27f * Block);
	const float Scar = Span(Z + Y * .39f + 84.f * Block, 2750.f, 2791.f, 23.f);
	const FLinearColor Rock = FMath::Lerp(FLinearColor(.129f,.119f,.118f), FLinearColor(.315f,.205f,.161f), Rust);
	return Rock * (.85f + .1f * Stripe + .24f * Scar - .43f * Wet + .14f * FMath::SmoothStep(1500.f, 3000.f, Y));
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
		double Y = !K ? S.Point(Z).Y : Side < 0 ? Edges.X : Edges.Y;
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

	const float D = FMath::Abs(C.Y - S.Y);
	FVector P = BankAt(S, Z, C.Y);
	P.Y += C.Y - S.Y;
	const auto Lines = Survey();
	const int32 Line = int32(&S - Lines.GetData());
	const int32 Next = Line + (C.Offset < 0 ? -1 : 1);
	if (D > 92.f && Lines.IsValidIndex(Next))
	{
		const auto& Other = Lines[Next];
		FVector Q = BankAt(Other, Z, C.Y);
		Q.Y += C.Y - Other.Y;
		P = FMath::Lerp(P, Q, FMath::SmoothStep(92.f, FMath::Abs(Other.Y - S.Y) - 92.f, D));
	}
	if (K < FirstColumn)
	{
		const FVector2D Edges = S.Section(S.MouthX(Z), Z);
		P.Y += Side * .5f * (Edges.Y - Edges.X) * (FirstColumn - K) / (FirstColumn - MouthColumn);
	}

	const float Break = Stance(S);
	const float Panel = Break ? Span(Z, Break - 8.f, Break + 175.f, 20.f) * (1.f - FMath::SmoothStep(85.f, 122.f, D)) : 0.f;
	const float Block = Noise(.0032f * C.Y + .0008f * Z, .0021f * Z);
	const float Dip = C.Y + .21f * Z + 63.f * Block;
	const float Flute = FMath::Abs(Noise(.002f * Dip, .0007f * Z));
	const float Fracture = Noise(.008f * Dip, .0043f * Z);
	const float Cleavage = FMath::SmoothStep(.42f, .53f, Fracture);
	const float Turn = FMath::SmoothStep(27.f, 240.f, D);
	const float Far = FMath::SmoothStep(195.f, 600.f, D);
	// Intersect steeply dipping joints and transverse sheeting. Ramp
	// to one side of each break and bevel the exposed edge on the other.
	// Use different scales and shear along the cliff to avoid a grid.
	const float Cross = Noise(C.Y * .011f + .004f * Z, .009f * Z);
	const float Joint = Dip + 104.f * Block + 11.f * Cross;
	const float Sheet = Z - .49f * C.Y + 95.f * Block + 13.f * Fracture;
	auto Cycle = [](float A, float Size)
	{
		return A - Size * FMath::FloorToFloat(A / Size) - .5f * Size;
	};
	const float J = Cycle(Joint, 805.f), B = Cycle(Sheet, 594.f);
	const float Slant = Cycle(C.Y - .295f * Z + 64.f * Block + 13.f * Cross, 421.f);
	const float Split = 1.f - FMath::SmoothStep(0.f, 52.f, FMath::Abs(J));
	const float Scar = FMath::Max(0.f, 1.f - FMath::Abs(B) / 10.f) *
		FMath::SmoothStep(-.3f,.24f, Fracture + .28f * Block);
	const float Fold = FMath::Max(0.f, 1.f - FMath::Abs(Slant) / 18.f) *
		FMath::SmoothStep(-.24f,.2f, .25f - Fracture);
	const float Ridge = FMath::Min(1.f, FMath::Max(0.f, 1.f - FMath::Abs(J - 153.f) / 154.f));
	const float Slab = FMath::Clamp(.013f * B, 0.f, 1.f) * FMath::Clamp(1.f - B / 282.f, 0.f, 1.f);
	const float Free = FMath::SmoothStep(12.f, 102.f, D);
	// Fragment the interlocking blocks at the boundaries of each
	// buttress. The surfaces between them are flat enough to smear on.
	const float Broken = .21f + .79f * Far;
	float Relief = Broken * ((96.f * Flute + 58.f * Block - 38.f + 135.f * Split - 121.f * Ridge
		- 43.f * Slab + 23.f * Cleavage) * Turn
		+ (9.f * Fracture + 12.f * Scar + 23.f * Fold + 3.f * Cross) * Free);
	// Carve the main pillars as several planar flanks falling away
	// either side of the nose, with deep shade in the gullies.
	const float Gully = Span(C.Y + .08f * Z, -1160.f, -946.f, 293.f)
		+ Span(C.Y - .09f * Z, 378.f, 560.f, 197.f);
	Relief += Turn * (372.f * Gully - 214.f * Span(C.Y + .13f * Z, -2260.f, -1940.f, 295.f));
	// Throw the central nose out between the two gullies. A long
	// chipped shoulder runs down to the toe of the west buttress.
	Relief += 198.f * Span(C.Y, -6460.f, -6030.f, 215.f) - 151.f * Span(Dip, 690.f, 920.f, 190.f) * Turn;
	Relief += 255.f * Far * FMath::SmoothStep(4200.f, 6300.f, FMath::Abs(C.Y));
	// The arête separates a broad sunlit slab from a much steeper
	// return. Keep both planes tied to the surveyed lip at every height.
	float Light = 1.f;
	if (Line == Offline)
	{
		// Let one bank stand slightly proud of the other. Keep broad
		// changes of plane and mineral streaks, with no incut edges.
		const float Shoulder = FMath::SmoothStep(0.f, 135.f, D);
		const float Plane = (Side < 0.f ? .11f : -.035f) * D + Shoulder * (9.f * Block + 3.f * Fracture);
		Relief = FMath::Lerp(Plane, Relief, FMath::SmoothStep(135.f, 310.f, D));
	}
	if (&S == &Survey()[Minaret])
	{
		const float Crest = 1.f - FMath::SmoothStep(170.f, 460.f, D);
		const float Crown = FMath::SmoothStep(3060.f, 3200.f, Z);
		const float Flank = Side > 0.f ? 2.28f - .98f * Crown : .16f;
		const float Bevel = FMath::SmoothStep(0.f, 12.f, D);
		// The slabs recede beyond the hand-width crest. Keep the thin
		// rim itself unchanged so the starting horizontal, small edges
		// and isolated placements remain on the same line.
		const float Shoulder = FMath::Clamp(D - 39.f, 0.f, 33.f) * FMath::SmoothStep(1350.f, 1500.f, Z);
		const float Plane = Flank * (FMath::Min(237.f, D) - .8f * FMath::Min(18.f, D))
			+ Shoulder * (Side > 0.f ? .72f : .32f)
			+ FMath::SmoothStep(8.f, 190.f, D) * (32.f * Block + 12.f * Fracture + 7.f * Cross);
		Relief = FMath::Lerp(Relief, Plane, Crest);
		Light += Crest * Bevel * (Side > 0.f ? -.39f : .17f);
		// The mantle crosses the slanting edge of the last block. Its
		// outside shoulder falls away into a notch beside a lower block.
		const float Notch = Span(D, 67.f, 77.f, 24.f);
		const float Rise = Side < 0.f ? 14.f : -42.f;
		P.Z += Crown * Crest * (Rise * FMath::Clamp((D - 5.f) / 58.f, 0.f, 1.f) - 27.f * Notch);
		Relief += Crown * Notch * 32.f;
		Light *= 1.f - .39f * Crown * Notch;
	}
	if (D < 490.f)
	{
		// Follow the plane of the underside through the heel and lip.
		// Set the main block back beside the crack, then let its wings
		// step forward at different heights on either side of the roof.
		const float Ceiling = Line == Tor ? Span(Z, RoofHeel, RoofLip, 77.f) : 0.f;
		const float Clear = Line == Minaret ? FMath::SmoothStep(89.f, 159.f, D) :
			FMath::SmoothStep(9.f + 43.f * Ceiling, 48.f + 56.f * Ceiling, D);
		const float Weight = Clear * (1.f - FMath::SmoothStep(362.f, 490.f, D));
		float Local = 0.f, Shade = 1.f;
		Bohus::Outcrops(Blocks(Line), C.Y - S.Y, Z, Cross, Local, Shade);
		Relief += Weight * Local;
		Light *= FMath::Lerp(1.f, Shade, Weight);
	}
	FLinearColor Rock = Haller::Granite(P.Y,Z);
	if (Line == Tor && D < 140.f && Z > RoofHeel - 43.f && Z < RoofLip + 131.f)
		RoofBanks(C.Y - S.Y, Z, Cross, P, Relief, Rock);
	P.X += (Relief - Projection) * (1.f - Panel);
	const float Shadow = FMath::Min(.88f, Turn * (.58f * Gully + .72f * Split + .12f * Cleavage)
		+ Free * Broken * (.68f * Fold + .72f * Scar));
	const float Shade = (1.f - .33f * Recess) * (1.f - Shadow + .11f * Block + .14f * Ridge);
	Mesh.SetPoint(Vertex, P, Rock * (Shade * Light));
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
		const float Cut = Noise(.005f * Y + .0021f * Z, .002f * Z);
		const float Edge = FMath::SmoothStep(.15f,.23f,Cut);
		const float X = J < Rows ? Lip + (1.f - T) * (231.f * Cut - 246.f)
			+ FMath::SmoothStep(0.f, .14f, 1.f - T) * (106.f * Edge + 55.f * Noise(.006f * Y, .005f * Z))
			: FMath::Lerp(Lip, 480.f, float(J - Rows) / 12.f);
		const FVector Point(X,Y,Z);
		if (J == Rows) Walk.TerraceLip.Add(Point);
		Terrain.Point(Point, Granite(Y, Z) * (.66f + .27f * T - .4f * Edge));
	});
	Walk.Index(Terrain.Section, FCragWalk::Terrace, Start + Rows * Columns * 6);
}
}
