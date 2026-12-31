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
	static constexpr S House[] = {
		{0,0,2}, {120,-8,2.4f,3}, {244,0,1.3f,15}, {332,6,2,22},
		{393,26,2.6f,26}, {552,19,1.5f,43}, {675,9,2,49}, {730,14,2.3f,50},
		{825,44,1.3f,64}, {951,36,2.7f,75}, {1075,18,1.8f,85}, {1200,12,2,107}
	};
	static constexpr S Duck[] = {
		{0,0,1.7f}, {149,12,2.1f,6}, {322,-10,1.5f,10}, {389,-34,2,16},
		{465,-26,1.4f,32}, {666,-48,2.3f,36}, {748,-44,1.7f,42}, {863,-74,2,48},
		{990,-69,1.8f,55}, {1082,-83,2.3f,50}, {1195,-68,1.3f,61}, {1400,-78,2,84}
	};
	static constexpr S Mormor[] = {
		{0,0,2.4f}, {130,-4,1.7f,4}, {198,3,2,12}, {316,28,2.5f,26},
		{442,34,1.4f,46}, {546,13,2.7f,55}, {631,21,2.1f,72}, {840,9,1.7f,100},
		{932,-12,1.3f,117}, {1010,-8,2,128}, {1113,16,2.6f,134}, {1243,27,1.7f,156},
		{1328,20,2.1f,161}, {1455,45,2.3f,184}, {1582,39,1.6f,201}, {1700,28,2,216}
	};
	static constexpr S Hans[] = {
		{0,0,1.6f}, {158,-17,1.4f,8}, {266,-14,2.3f,19}, {361,3,2,23},
		{454,9,1.5f,30}, {515,28,2.5f,37}, {670,31,2,56}, {773,12,1.6f,58},
		{924,9,2.8f,55}, {982,30,1.7f,62}, {1131,47,1.3f,66}, {1220,41,2.2f,79},
		{1348,65,1.6f,83}, {1500,62,2,96}
	};
	static constexpr S Pigs[] = {
		{0,0,2.3f}, {135,11,1.4f,7}, {281,6,2,19}, {338,-10,2.3f,21},
		{444,-9,2.9f,34}, {571,7,1.3f,48}, {647,24,1.8f,51}, {715,21,2.3f,47},
		{843,-8,1.5f,58}, {957,-12,2.6f,62}, {1047,-27,1.6f,71}, {1190,-6,2,88}, {1300,2,2,97}
	};
	// Unlisted splits between the routes let the climber move laterally.
	static constexpr S Flake[] = {
		{0,0,1.3f}, {191,10,1,11}, {285,9,1.4f,15}, {342,61,2.8f,22},
		{405,57,2,23}, {657,29,1,47}, {766,16,1.3f,53},
		{810,-22,2.3f,57}, {937,-49,2.1f,66}, {1005,-29,1,72}, {1290,0,1.8f,90}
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
	using P = F::EProfile;
	static const F Lines[] = {
		{59,-1100,1200,P::Greggered,House,0,0,{},{},true},
		{23,-780,1290,P::Fingers,Flake,0,0,A,{},true},
		{8,-500,1400,P::Greggered,Duck,0,0,{},{},true},
		{-11,-280,1550,P::Fingers,Rib,0,0,B,{},true},
		{0,0,HighPoint,P::Greggered,Mormor,0,0,{},{},true},
		{71,490,1500,P::Greggered,Hans,0,0,{},{},true},
		{-8,800,1340,P::Fingers,Corner,0,0,C,{},true},
		{38,1100,1300,P::Greggered,Pigs,0,0,{},{},true}
	};
	return Lines;
}

float Rim(float Y)
{
	// Preserve a level landing around each exit, with broken shoulders
	// dropping to the woodland at the two ends of the wall.
	static const FVector2f Crest[] = {
		{-1740,280},{-1550,525},{-1410,1010},{-1240,1200},{-989,1200},
		{-780,1290},{-670,1400},{-408,1400},{-280,1550},{-131,1700},
		{142,1700},{351,1500},{640,1500},{800,1340},{966,1300},{1227,1300},
		{1330,1180},{1480,675},{1600,601},{1740,280}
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
	// Cross joints carry between the panels. The strongest three stay
	// open right across the last route and form long incut rails.
	const float Cut = Noise(Y * .006f, H * .007f);
	const float Fleck = Noise(Y * .023f, Layer * .604f);
	const bool bBreak = Layer == 16 || Layer == 34 || Layer == 51;
	const float Split = bBreak ? FMath::SmoothStep(-.2f, .22f, Cut + .25f * Fleck +
		FMath::SmoothStep(760.f, 1050.f, Y)) : 0.f;
	const float Chip = Noise(.0081f * Y, Layer * 1.137f);
	const float Course = bBreak ? 11.f * FMath::SmoothStep(.04f, .44f, Cut + .55f * Fleck) :
		4.2f * FMath::SmoothStep(.17f, .53f, Chip + .33f * Fleck);
	const float Wing = 1.f - FMath::SmoothStep(1260.f, 1480.f, FMath::Abs(Y));
	// Opposed shear sets break the three main cross joints into rising
	// and descending ramps between the routes. Fade before the nut seats.
	const float Slip = FMath::Clamp(.47f * (Y + 657.f), -31.f, 31.f) * Span(H, 227, 522, 133)
		- FMath::Clamp(.38f * (Y - 187.f), -27.f, 27.f) * Span(H, 571, 934, 142)
		+ FMath::Clamp(.57f * (Y - 847.f), -35.f, 35.f) * Span(H, 892, 1104, 187);
	const float Warp = 19.f * Noise(.0028f * Y, .0031f * H) + 5.f * Cut + 1.8f * Fleck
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
	const float Lip = Split * (9.f + 8.f * Outer);
	const float Roof = Outer * Strength * (bBreak ? 26.f * FMath::SmoothStep(-.2f, .24f, Cut + .19f * Fleck) :
		7.f * FMath::SmoothStep(.31f, .6f, Chip - .19f * Fleck));
	return {Z, FMath::Max3(Course, Hold, Lip) * Strength, Roof, Split * Strength, 3.4f * Split};
}

static FLinearColor Gneiss(float Y, float Z)
{
	using Crag::Noise;
	const float Vein = Z + .15f * Y + 32.f * Noise(.002f * Y, .004f * Z);
	const float Band = Noise(.005f * Y, .041f * Vein);
	const float Iron = Noise(.003f * Y, .006f * Z);
	const float Quartz = 1.f - FMath::SmoothStep(.012f, .085f, FMath::Abs(Band + .26f));
	const float Stain = FMath::SmoothStep(.19f,.6f,Noise(.009f * Y, .0014f * Z) + .21f * Iron);
	const auto Rock = FMath::Lerp(FLinearColor(.178f,.19f,.203f), FLinearColor(.313f,.297f,.28f),
		FMath::SmoothStep(-.46f, .65f, Iron));
	return Rock * (1.f + .22f * Band + .29f * Quartz - .39f * Stain);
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
		Face = FMath::Lerp(Face, Q, FMath::SmoothStep(52.f, FMath::Abs(Other.Y - S.Y) - 52.f, D));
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
	const float Sheet = Noise(.0017f * Y, .011f * (Z + .11f * Y) + .18f * Grain);
	const float JointLine = Noise(.009f * (Y - .1f * Z), .002f * Z);
	const float Step = FMath::Clamp((Sheet + .064f) * 11.f, 0.f, 1.f);
	const float Scar = FMath::Max(0.f, 1.f - 9.5f * FMath::Abs(JointLine - .185f));
	const float Free = FMath::SmoothStep(30.f, 105.f, D);
	const float Return = FMath::SmoothStep(1210.f, 1740.f, FMath::Abs(C.Y));
	// Intersect a few long shear planes, so broad unbroken blocks
	// separate the narrower, more fractured banks.
	const float Joint = C.Y + .27f * Z + 18.f * Grain;
	const float Block = Z - .124f * C.Y + 17.f * Grain;
	const float Diagonal = Span(Joint, -910.f, -762.f, 22.f) + Span(Joint, 158.f, 362.f, 17.f)
		+ Span(Joint, 1182.f, 1260.f, 14.f);
	const float Panel = Span(Block, 444.f, 563.f, 23.f) + Span(Block, 912.f, 1114.f, 18.f);
	const float Fold = (13.f * JointLine + 10.f * Scar + 6.f * Grain - 9.f * Step
		+ 25.f * Diagonal - 27.f * Panel) * Free;
	const float Flank = (C.Y < 490.f ? -1.f : 1.f) * 32.f * FMath::SmoothStep(13.f, 158.f, D)
		* (1.f - FMath::SmoothStep(64.f, 170.f, FMath::Abs(C.Y - 490.f)));
	// The dark host retreats around hard irregular knots. Clip the
	// protruding grains with each other instead of rounding the knuckles.
	const float Vein = Noise(.028f * Y + .019f * Z, .047f * Z);
	const float Rib = Noise(.021f * Z - .038f * Y, .012f * Y);
	const float Knot = FMath::Clamp(FMath::Min(Vein + .25f * Grain, .32f - Rib) - .18f, 0.f, .61f);
	const float Knuckles = 12.5f * Knot * (1.f - Return) * FMath::SmoothStep(38.f, 120.f, C.Rim - Z);
	Face.X += Fold + Flank + 290.f * Return + (2.8f * Grain - Knuckles) * FMath::SmoothStep(7.f, 38.f, D) - Projection;
	const float Shade = (1.f - .69f * Recess) * (1.f - Free * (.29f * Scar + .16f * Diagonal) + .09f * Grain);
	Mesh.SetPoint(Vertex, Face, Gneiss(Y,Z) * Shade);
	Vertex.Color.A = FMath::RoundToInt(255.f * (1.f - FMath::SmoothStep(44.f, 128.f, D)));
}
}
