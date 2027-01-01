#include "Greggered.h"
#include "CragWall.h"

namespace Greggered
{
// A game interpretation of Hyllan. Each change of direction is surveyed
// independently of the small pinches within the crack. All units are cm.
TConstArrayView<FClimbCrack> Survey()
{
	using F = FClimbCrack;
	using S = F::FStation;
	// Each route threads between separate slabs. The runs of closed
	// stone are as important as the openings. A cross joint can bury a
	// seam and move its next exposed section well out to one side.
	static constexpr S House[] = {
		{0,0,2}, {135,-8,2.4f,4}, {255,-56,1.3f,28}, {310,-56,2,31},
		{386,-21,2.6f,36}, {475,-15,2.3f,45}, {566,43,1.5f,40}, {642,47,2,40},
		{728,91,2.3f,34}, {804,86,1.9f,35}, {894,64,1.3f,47}, {963,60,2.7f,49},
		{1050,9,1.8f,71}, {1113,7,2,83}, {1200,12,2,107}
	};
	static constexpr S Duck[] = {
		{0,0,1.7f}, {144,9,2.1f,4}, {251,53,1.5f,15}, {306,58,1.9f,22},
		{407,7,2,23}, {469,3,1.4f,23}, {561,-39,2.3f,12}, {641,-43,1.7f,9},
		{732,-93,2,13}, {808,-99,1.7f,14}, {890,-132,2,24}, {947,-136,1.8f,29},
		{1051,-96,2.3f,44}, {1113,-94,1.3f,47}, {1203,-117,2,53},
		{1253,-112,2,60}, {1400,-78,2,84}
	};
	static constexpr S Mormor[] = {
		{0,0,2.4f}, {143,-4,1.7f,4}, {252,-58,2,27}, {316,-57,2.5f,37},
		{420,-74,1.4f,58}, {473,-73,1.4f,69}, {563,-22,2.7f,88}, {631,-19,2.1f,93},
		{734,28,1.7f,96}, {796,30,1.6f,97}, {891,79,1.3f,124}, {948,81,2,138},
		{1051,121,2.6f,157}, {1113,122,2.6f,161}, {1200,87,1.7f,169}, {1250,85,1.7f,171},
		{1361,45,2.1f,177}, {1427,41,2.3f,181}, {1515,10,1.6f,199}, {1582,13,1.6f,201}, {1700,28,2,216}
	};
	static constexpr S Hans[] = {
		{0,0,1.6f}, {158,-17,1.4f,8}, {266,-62,2.3f,21}, {327,-64,2,22},
		{449,-108,1.5f,16}, {490,-110,1.5f,17}, {622,-51,2.5f,43}, {694,-48,2,46},
		{818,14,1.6f,52}, {862,15,2.8f,52}, {977,26,1.7f,48}, {1027,27,1.3f,47},
		{1136,88,1.3f,59}, {1195,91,2.2f,67}, {1271,115,1.6f,79}, {1332,110,1.6f,83}, {1500,62,2,96}
	};
	static constexpr S Pigs[] = {
		{0,0,2.3f}, {135,11,1.4f,7}, {264,26,2,17}, {313,25,2.3f,21},
		{403,-34,2.9f,19}, {461,-37,2.9f,18}, {574,-79,1.3f,27}, {647,-78,1.8f,28},
		{714,-77,2.3f,37}, {770,-75,2.3f,38}, {886,-4,1.5f,42}, {949,0,2.6f,49},
		{1050,53,1.6f,65}, {1110,55,1.6f,70}, {1211,5,2,86}, {1255,3,2,90}, {1300,2,2,97}
	};
	// Unlisted splits between the routes let the climber move laterally.
	static constexpr S Flake[] = {
		{0,0,1.3f}, {150,-58,1,4}, {262,-37,2.4f,-12}, {342,61,3.8f,-8},
		{405,57,2,2}, {657,7,1,24}, {741,5,2.3f,31},
		{810,-49,3.3f,38}, {937,-90,2.1f,59}, {1005,-79,1,62}, {1290,0,1.8f,90}
	};
	static constexpr S Rib[] = {
		{0,0,1}, {404,10,2,41}, {477,8,2.4f,54}, {522,-24,1.3f,59},
		{576,-19,2.7f,68}, {616,-47,2,72}, {760,-50,2.3f,80},
		{964,-41,1.5f,90}, {1300,15,2.3f,121}, {1409,9,1.6f,138}, {1455,39,2.5f,151}, {1550,0,1,158}
	};
	static constexpr S Corner[] = {
		{0,0,1.6f}, {303,-20,2,14}, {475,-31,1.2f,29}, {926,48,1.7f,65},
		{1072,50,2.2f,74}, {1340,0,1.2f,96}
	};
	static constexpr F::FOpening A[] = {{45,469},{701,1012}}, B[] = {{312,843},{1192,1470}}, C[] = {{0,510},{817,1165}};
	static constexpr F::FOpening Steps[] = {{44,330},{387,505},{546,824},{856,1174}};
	static constexpr F::FOpening Scarp[] = {{0,354},{411,657},{702,967},{1040,1401}};
	static constexpr F::FOpening Plates[] = {{71,329},{394,642},{700,993},{1025,1275},{1344,1596}};
	static constexpr F::FOpening Return[] = {{0,510},{583,885},{951,1068},{1123,1510}};
	static constexpr F::FOpening Rails[] = {{21,330},{391,683},{710,960},{1027,1310}};
	using P = F::EProfile;
	static const F Lines[] = {
		{84,-1100,1200,P::Greggered,House,0,0,Steps,{},true},
		{-51,-780,1290,P::Fingers,Flake,0,0,A,{},true},
		{8,-500,1400,P::Greggered,Duck,0,0,Scarp,{},true},
		{-53,-280,1550,P::Fingers,Rib,0,0,B,{},true},
		{0,0,HighPoint,P::Greggered,Mormor,0,0,Plates,{},true},
		{123,490,1500,P::Greggered,Hans,0,0,Return,{},true},
		{-37,800,1340,P::Fingers,Corner,0,0,C,{},true},
		{38,1100,1300,P::Greggered,Pigs,0,0,Rails,{},true}
	};
	return Lines;
}

float Rim(float Y)
{
	// Preserve a level landing around each exit, with broken shoulders
	// dropping to the woodland at the two ends of the wall.
	static const FVector2f Crest[] = {
		{-1740,280},{-1590,325},{-1510,749},{-1322,831},{-1263,1200},{-989,1200},
		{-898,1090},{-839,1280},{-780,1290},{-670,1400},{-408,1400},{-350,1380},
		{-280,1550},{-234,1558},{-174,1700},{142,1700},{229,1622},{293,1425},
		{362,1500},{640,1500},{707,1454},{800,1340},{852,1140},{938,1300},{1227,1300},
		{1310,1192},{1390,709},{1550,548},{1600,530},{1740,280}
	};
	for (int32 I = 1; I < UE_ARRAY_COUNT(Crest); ++I)
	{
		const auto& L = Crest[I - 1];
		const auto& R = Crest[I];
		if (Y <= R.X) return FMath::Lerp(L.Y, R.Y, FMath::SmoothStep(L.X, R.X, Y));
	}
	return Crest[UE_ARRAY_COUNT(Crest) - 1].Y;
}

void Beds(TArray<float>& Joints)
{
	FRandomStream Random(775);
	Joints.Reset();
	Joints.Add(0.f);
	while (HighPoint - Joints.Last() > 45.f) Joints.Add(Joints.Last() + Random.FRandRange(21.f, 29.f));
	if (HighPoint - Joints.Last() > 30.f) Joints.Add(.5f * (Joints.Last() + HighPoint));
	Joints.Add(HighPoint);
}

Crag::FJoint Joint(const Crag::FColumn& C, TConstArrayView<float> Joints, int32 Layer)
{
	using namespace Crag;
	if (!Layer || Layer == Joints.Num() - 1) return {Layer ? C.Rim : 0.f, 0, 0, 0};
	const float Y = C.Y;
	// Keep the low joints roughly level across the face. Let the cut
	// at the rim take up most of the height difference between pillars.
	const float T = Joints[Layer] / HighPoint;
	const float H = C.Rim * T + FMath::Min(HighPoint - C.Rim, .48f * C.Rim) * T * (1.f - T);
	const float D = FMath::Abs(Y - C.Crack->Y);
	const float Bank = FMath::SmoothStep(3.f, 13.f, D);
	// Each row is a real bed of rock. Long cross joints terminate
	// independently on either side of the flake. West of the corner
	// they alternate with blank faces and do not echo the three breaks
	// at the right end of the crag.
	const float Cut = Noise(Y * .006f, H * .007f);
	const float Fleck = Noise(Y * .023f, Layer * .604f);
	float Split = 0.f;
	switch (Layer)
	{
	case 9:  Split = Span(Y, -215, 48, 62); break;
	case 13: Split = Span(Y, -1331, -864, 48); break;
	case 16: Split = Span(Y, 915, 1330, 68); break;
	case 18: Split = Span(Y, -708, -339, 43); break;
	case 22: Split = Span(Y, 332, 691, 73); break;
	case 25: Split = Span(Y, -931, -764, 75); break;
	case 29: Split = Span(Y, -72, 196, 81); break;
	case 34: Split = Span(Y, 612, 1253, 83); break;
	case 37: Split = Span(Y, -1140, -578, 90); break;
	case 43: Split = Span(Y, 211, 552, 68); break;
	case 46: Split = Span(Y, -448, -105, 50); break;
	case 51: Split = Span(Y, 826, 1410, 72); break;
	case 54: Split = Span(Y, -87, 407, 56); break;
	case 57: Split = Span(Y, -852, -617, 68); break;
	default: break;
	}
	const bool bBreak = Split > 0.f;
	const float Chip = Noise(.0081f * Y, Layer * 1.137f);
	const float Course = bBreak ? 11.f * FMath::SmoothStep(.04f, .44f, Cut + .55f * Fleck) :
		4.2f * FMath::SmoothStep(.17f, .53f, Chip + .33f * Fleck);
	const float Wing = 1.f - FMath::SmoothStep(1260.f, 1480.f, FMath::Abs(Y));
	// Opposed shear sets break the three main cross joints into rising
	// and descending ramps between the routes. Fade before the nut seats.
	const float Slip = FMath::Clamp(.47f * (Y + 657.f), -31.f, 31.f) * Span(H, 227, 522, 133)
		- FMath::Clamp(.38f * (Y - 187.f), -27.f, 27.f) * Span(H, 571, 934, 142)
		+ FMath::Clamp(.57f * (Y - 847.f), -35.f, 35.f) * Span(H, 892, 1104, 187);
	const float Warp = 12.f * Noise(.0028f * Y, .0031f * H) + 4.f * Cut + 1.5f * Fleck
		+ Slip * FMath::SmoothStep(26.f, 143.f, D);
	const float Z = H + Wing * Bank * Warp * FMath::SmoothStep(0.f, 54.f, FMath::Min(H, C.Rim - H));

	// Spalls expose a short ledge on one or both banks. Bias the deeper
	// flake toward different hands and leave the entrance clear for gear.
	const float Bias = Noise(.013f * C.Crack->Y + .61f, Layer * .593f);
	const float Side = C.Offset < 0 ? -1.f : 1.f;
	const float Radius = 29.f + 23.f * Noise(.005f * Y, .337f * Layer);
	const float Edge = 1.f - FMath::SmoothStep(7.f, 24.f, FMath::Abs(D - Radius));
	const float Broken = Side * Bias + .24f * Fleck;
	const float Jug = FMath::SmoothStep(-.04f, .24f, Broken);
	const float Depth = FMath::SmoothStep(-.34f, -.06f, Broken) * (2.9f + 5.7f * Jug + 1.6f * Fleck);
	const float Hold = C.Crack->Profile == FClimbCrack::EProfile::Greggered ? Edge * Depth : 0.f;
	const float Strength = Wing * Bank;
	// Set back the lower face under the longer overlapping blocks.
	// Keep the slot in reach and give each protruding lip a solid root.
	const float Outer = FMath::SmoothStep(27.f, 85.f, D);
	const float Lip = Split * (11.f + 7.f * Outer);
	const float Roof = Outer * Strength * (bBreak ? Split * (25.f + 10.f * Cut) :
		6.f * FMath::SmoothStep(.33f, .6f, Chip - .19f * Fleck));
	return {Z, FMath::Max3(Course, Hold, Lip) * Strength, Roof, Split * Strength, (2.9f + 1.6f * Cut) * Split};
}

static FLinearColor Gneiss(float Y, float Z)
{
	using Crag::Noise;
	const float Vein = Z + .15f * Y + 32.f * Noise(.002f * Y, .004f * Z);
	const float Band = Noise(.005f * Y, .041f * Vein);
	const float Iron = Noise(.003f * Y, .006f * Z);
	const float Quartz = 1.f - FMath::SmoothStep(.012f, .085f, FMath::Abs(Band + .26f));
	const float Stain = FMath::SmoothStep(.19f,.6f,Noise(.009f * Y, .0014f * Z) + .21f * Iron);
	const auto Rock = FMath::Lerp(FLinearColor(.094f,.108f,.117f), FLinearColor(.224f,.213f,.206f),
		FMath::SmoothStep(-.46f, .65f, Iron));
	const float Bloom = Noise(.035f * Y, .032f * Z) + .36f * Noise(.086f * Y, .076f * Z);
	const float Lichen = FMath::SmoothStep(.36f, .53f, Bloom + .49f * Iron - .24f * Stain);
	return FMath::Lerp(Rock * (1.f + .13f * Band + .19f * Quartz - .33f * Stain),
		FLinearColor(.297f,.341f,.319f), .7f * Lichen);
}

// Sloping fracture planes bound the larger blocks. Signed distances
// give one broad planar face with three or four much steeper returns.
// The banks follow the surveyed ledges as they turn across the wall.
static float Mass(float Y, float Z, float Grain, float& Shade)
{
	struct FBlock
	{
		float Centre, Height, HalfWidth, HalfHeight, Skew, Dip, Throw;
	};
	static constexpr FBlock Stone[] = {
		{-1410,496,225,370,.12f,-.35f,113}, {-1090,200,371,101,.27f,.10f,53},
		{-931,553,172,297,-.28f,-.12f,81}, {-1153,909,324,169,.29f,-.22f,-59},
		{-826,1029,197,261,.21f,.31f,98}, {-598,335,200,267,.36f,.18f,-57},
		{-521,824,166,337,-.36f,.28f,64}, {-398,1237,209,204,.12f,.29f,106},
		{-180,532,152,383,-.21f,-.15f,84}, {118,388,196,226,-.34f,.23f,55},
		{118,1056,293,363,.29f,.19f,-56}, {165,1448,335,161,-.37f,.12f,93},
		{392,704,165,596,.05f,-.22f,118}, {683,867,184,461,-.11f,-.21f,-87},
		{757,313,196,182,.31f,.14f,76}, {987,1021,328,234,.27f,.17f,106},
		{1240,500,165,369,-.13f,-.31f,-55}, {1407,476,198,312,-.14f,.22f,94}
	};
	float Ridge = 0.f, Basin = 0.f, Edge = 128.f;
	for (const FBlock& B : Stone)
	{
		const float U = Y - B.Centre, V = Z - B.Height;
		if (FMath::Abs(U) > B.HalfWidth + 245.f || FMath::Abs(V) > B.HalfHeight + 159.f) continue;
		const float S = U - V * B.Skew + 4.f * Grain;
		const float T = V - U * B.Dip - 7.f * Grain;
		const float Dist = FMath::Min(B.HalfWidth - FMath::Abs(S), B.HalfHeight - FMath::Abs(T));
		Edge = FMath::Min(Edge, FMath::Abs(Dist));
		if (Dist <= 0.f) continue;
		const float Face = FMath::Abs(B.Throw) + .082f * S - .032f * T;
		const float Rise = FMath::Min(Face, Dist * (T > 0.f ? 1.28f : .89f));
		if (B.Throw > 0.f) Ridge = FMath::Max(Ridge, Rise);
		else Basin = FMath::Max(Basin, Rise);
	}
	Shade = 1.f - .39f * (1.f - FMath::SmoothStep(0.f, 12.f, Edge)) - .003f * Basin;
	return Basin - Ridge;
}

void SetPoint(const Crag::FSurface& Mesh, FProcMeshVertex& Vertex, const Crag::FColumn& C,
	float Z, float Projection, float Recess)
{
	using namespace Crag;
	const auto& S = *C.Crack;
	const int32 K = FMath::Abs(C.Offset);
	const auto P = S.Point(Z);
	if (K <= MouthColumn)
	{
		const float Open = S.Exposure(Z);
		const double X = P.X + Open * Inset[K];
		const auto Edges = S.Section(X, Z);
		const double Y = !K ? P.Y : C.Offset < 0 ? Edges.X : Edges.Y;
		const float Light = K == MouthColumn ? .81f : .05f + .46f * FMath::Square(1.f - Inset[K] / FClimbCrack::Depth);
		Mesh.SetPoint(Vertex, {X,Y,Z}, Gneiss(Y,Z) * FMath::Lerp(1.f, Light, Open));
		return;
	}

	const float D = FMath::Abs(C.Y - S.Y);
	FVector Face = P + FVector(0., C.Y - S.Y, 0.);
	const auto Lines = Survey();
	const int32 Next = int32(&S - Lines.GetData()) + (C.Offset < 0 ? -1 : 1);
	if (D > 52.f && Lines.IsValidIndex(Next))
	{
		const auto& Other = Lines[Next];
		const FVector Q = Other.Point(Z) + FVector(0., C.Y - Other.Y, 0.);
		// Avoid pinching the panel to a line where two routes converge.
		const float U = FMath::Clamp((D - 52.f) / (FMath::Abs(Other.Y - S.Y) - 104.f), 0.f, 1.f);
		Face = FMath::Lerp(Face, Q, FMath::Lerp(U, FMath::SmoothStep(0.f, 1.f, U), .42f));
	}
	if (K < FirstColumn)
	{
		const auto Gap = S.Section(P.X, Z);
		Face.Y += FMath::Sign(C.Offset) * .5 * (Gap.Y - Gap.X) * (FirstColumn - K) / (FirstColumn - MouthColumn);
	}

	// Long shallow-dipping sheets and short block corners between seams.
	// Keep the ledges and their roots on the same stone as the crack lips.
	const float Y = Face.Y;
	const float Grain = Noise(.008f * Y, .008f * Z);
	const float Free = FMath::SmoothStep(30.f, 109.f, D);
	const float Return = FMath::SmoothStep(1210.f, 1740.f, FMath::Abs(C.Y));
	float Weather = 1.f;
	const float Fold = Free * Mass(C.Y, Z, Grain, Weather);
	// The left cheek of Hänsel rises out of the apron in two steps.
	const float Flank = -FMath::Clamp(490.f - C.Y - 14.f, 0.f, 112.f) *
		Span(C.Y, 333, 490, 92) * (.46f + .47f * Span(Z, 532, 1031, 84));
	// The dark host retreats around hard irregular knots. Clip the
	// protruding grains with each other instead of rounding the knuckles.
	const float Vein = Noise(.028f * Y + .019f * Z, .047f * Z);
	const float Rib = Noise(.021f * Z - .038f * Y, .012f * Y);
	const float Knot = FMath::Clamp(FMath::Min(Vein + .25f * Grain, .32f - Rib) - .18f, 0.f, .61f);
	const float Knuckles = 12.5f * Knot * (1.f - Return) * FMath::SmoothStep(38.f, 120.f, C.Rim - Z);
	Face.X += Fold + Flank + 290.f * Return + (2.8f * Grain - Knuckles) * FMath::SmoothStep(7.f, 38.f, D) - Projection;
	const float Shade = (1.f - .69f * Recess) * (FMath::Lerp(1.f, Weather, Free) + .11f * Grain);
	Mesh.SetPoint(Vertex, Face, Gneiss(Y,Z) * Shade);
	Vertex.Color.A = FMath::RoundToInt(255.f * (1.f - FMath::SmoothStep(44.f, 128.f, D)));
}
}
