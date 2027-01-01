#include "IndianCreek.h"
#include "CragWall.h"

namespace IndianCreek
{
// A dry amphitheatre cut into three Wingate buttresses. These are game
// adaptations of seven lines on separate formations. See Docs/IndianCreek.md.
// Each station gives rise, lateral drift, width and change in wall depth (cm).
TConstArrayView<FClimbCrack> Survey()
{
	using F = FClimbCrack;
	using S = F::FStation;
	using P = F::EProfile;
	// Follow the right-hand line on the west tower. The slot leans
	// towards the skyline at the end of the lower pitch. Above each
	// stance the crack begins again on the rear wall, 90 cm farther in.
	static constexpr S West[] = {
		{0,0,2.38f}, {300,-18,2.28f,13}, {722,-42,2.46f,26}, {814,-49,2.71f,28},
		{927,-55,4.35f,23}, {1450,-70,4.77f,-16}, {1610,-63,5.08f,-39},
		{1960,14,7.23f,-83}, {2090,26,7.34f,-92}, {2200,26,7.33f,-92},
		{2202,26,2.42f,-2}, {2450,26,2.42f,-2}, {2930,17,2.57f,24},
		{3110,3,4.67f,17}, {3280,5,4.56f,14}, {3380,2,4.75f,-31},
		{4080,-61,4.43f,13}, {4470,-81,4.69f,43}, {4800,-86,4.58f,53}
	};
	static constexpr S Digits[] = {
		{0,0,2.26f}, {312,-6,2.31f,8}, {880,-24,2.21f,19}, {1090,-33,2.26f,15},
		{1230,-48,2.35f,-9}, {1630,-97,2.31f,-67}, {1800,-108,2.25f,-74}
	};
	static constexpr S Coins[] = {
		{0,0,2.59f}, {250,19,2.54f,-6}, {810,65,2.51f,-39}, {895,69,2.65f,-44},
		{956,71,3.79f,-45}, {1675,92,3.91f,-41}, {2140,125,3.85f,-20}, {2400,136,4.05f,-9}
	};
	// A short seam beside a detached corner. Two constrictions in its
	// lower section can catch wires away from the straight main splitters.
	static constexpr S Spur[] = {
		{0,0,1.52f}, {126,1,1.31f}, {146,1,1.31f}, {158,1,2.21f}, {515,10,1.9f,2},
		{552,8,1.67f,2}, {568,8,1.67f,2}, {581,8,2.48f,2}, {810,12,2.41f,3},
		{980,6,1.32f,7}, {1620,-12,1.58f,19}, {2350,-45,1.76f,42}, {2640,-49,1.81f,42}
	};
	static constexpr F::FOpening Open[] = {{52,951},{1810,2270}};
	// A shallow dihedral steepens through a projecting band. Keep the
	// opening hand-sized around the bulge and the rest above the lip.
	static constexpr S Corner[] = {
		{0,0,4.57f}, {210,-6,4.62f,4}, {1070,-48,4.55f,36}, {1310,-58,4.43f,40},
		{1400,-59,4.44f,14}, {1510,-57,4.5f,-52}, {1570,-54,4.66f,-77},
		{1680,-45,5.05f,-72}, {2090,2,4.68f,-65}, {2860,72,4.59f,-42}, {3000,78,4.64f,-34}
	};
	static constexpr S Liner[] = {
		{0,0,4.19f}, {283,-15,4.33f,-9}, {406,-18,4.39f,-18},
		{502,23,4.8f,1}, {584,38,5.48f,8}, {1540,64,5.54f,2},
		{1860,72,5.63f,1}, {1980,74,5.61f,-54}, {2660,91,5.46f,-62}, {3000,99,5.51f,-59}
	};
	static constexpr S Wide[] = {
		{0,0,5.65f}, {390,23,5.82f,4}, {447,25,6.83f,-1}, {516,26,7.3f,-35},
		{1010,18,7.76f,-42}, {1390,10,8.35f,-48}, {1630,4,8.8f,-56},
		{2260,-16,9.2f,-65}, {3150,-45,9.55f,-74}, {3300,-47,9.61f,-71}
	};
	static constexpr S East[] = {
		{0,0,3.86f}, {390,-13,3.78f,23}, {675,-50,3.71f,42}, {875,-56,2.44f,67},
		{1280,9,2.46f,73}, {1536,34,3.81f,66}, {1930,48,3.79f,36}, {2075,51,3.83f,1},
		{2175,53,3.92f,-51}, {2260,54,3.84f,-53}, {2400,54,3.78f,-53},
		{2402,54,2.56f,37}, {2700,54,2.55f,37}, {2900,46,3.56f,34},
		{3790,8,3.72f,-11}, {4740,-37,3.67f,-52}, {5050,-56,3.56f,-63},
		{5230,-67,2.72f,-67}, {5400,-72,2.55f,-65}
	};
	static const F Lines[] = {
		{-236,-2510,4800,P::Wingate,West}, {158,-1580,1800,P::Wingate,Digits},
		{-73,-870,2400,P::Wingate,Coins}, {-183,-395,2640,P::Wingate,Spur,0,0,Open},
		{0,0,3000,P::Wingate,Corner}, {-149,735,3000,P::Wingate,Liner},
		{90,1610,3300,P::Wingate,Wide}, {-219,2520,5400,P::Wingate,East}
	};
	return Lines;
}

// The west fin breaks off a descending spur. A narrow, deep notch
// separates the east prow from the back of the wide crack.
float Rim(float Y)
{
	struct FCorner { float Y, Top; };
	static constexpr FCorner Profile[] = {
		{-Wing,3120}, {-4070,3420}, {-3900,3960}, {-3500,4030}, {-3300,4250}, {-3050,4230},
		{-2920,4720}, {-2770,4800}, {-2230,4800}, {-2140,4330}, {-2020,1560}, {-1940,1520},
		{-1870,1800}, {-1280,1800}, {-1160,1950}, {-1090,2400}, {-643,2400}, {-602,2190},
		{-534,2640}, {-303,2640}, {-205,3090}, {-159,3000}, {270,3000}, {427,2890},
		{505,3000}, {1015,3000}, {1130,2780}, {1220,3270}, {1360,3300}, {1860,3300},
		{1950,3170}, {2060,1680}, {2130,1730}, {2260,5340}, {2320,5400}, {2900,5400},
		{3170,5150}, {3460,5130}, {3620,4180}, {4030,4110}, {4220,3480}, {Wing,3410}
	};
	for (int32 I = 1; I < UE_ARRAY_COUNT(Profile); ++I)
	{
		const auto& A = Profile[I - 1];
		const auto& B = Profile[I];
		if (Y <= B.Y) return FMath::Lerp(A.Top, B.Top, FMath::Clamp((Y - A.Y) / (B.Y - A.Y), 0.f, 1.f));
	}
	return Profile[UE_ARRAY_COUNT(Profile) - 1].Top;
}

// Ten rows per interval sample the lips at most 6 cm apart. The tower
// ledges share one parametric row, with separate physical heights below.
void Beds(TArray<float>& Joints, float Start, float End)
{
	Joints.Reset();
	Joints.Add(Start);
	auto FillTo = [&](float Finish)
	{
		const float Base = Joints.Last();
		const int32 N = FMath::CeilToInt((Finish - Base) / 60.f);
		for (int32 I = 1; I < N; ++I) Joints.Add(FMath::Lerp(Base, Finish, float(I) / N));
		Joints.Add(Finish);
	};
	if (Start < Belays[1] && End > Belays[1]) FillTo(Belays[1]);
	FillTo(End);
}

static float Shelf(const FClimbCrack& S)
{
	if (&S == &Survey()[Lightning]) return Belays[0];
	if (&S == &Survey()[Star]) return Belays[1];
	return 0.f;
}

Crag::FJoint Joint(const Crag::FColumn& C, TConstArrayView<float> Joints, int32 Layer)
{
	using namespace Crag;
	const float Z = Joints[Layer], D = C.Y - C.Crack->Y;
	const float Stance = Shelf(*C.Crack);
	float H = C.Rim * (Z / HighPoint);
	if (Stance && FMath::Abs(D) < 225.f)
	{
		const float At = Z <= Belays[1] ? Z * Stance / Belays[1] :
			FMath::Lerp(Stance, C.Rim, (Z - Belays[1]) / (HighPoint - Belays[1]));
		H = FMath::Lerp(At, H, FMath::SmoothStep(142.f, 225.f, FMath::Abs(D)));
		if (Z == Belays[1] && FMath::Abs(D) < 142.f) return {Stance, 3.f, 0, 0};
	}
	if (!Layer || Layer == Joints.Num() - 1) return {H, 0, 0, 0};
	// Plates peeling away from the foot of the cliff. Only the broken
	// start of the eastern tower has a sustained section of face moves.
	const float Seam = C.Crack->Y;
	const float Bed = Noise(C.Y * .002f, Z * .031f);
	float Lip = 0.f;
	if (Seam == Survey()[Lightning].Y && (Z == 300.f || Z == 1020.f))
		Lip = Span(D, 44.f, 139.f, 38.f) * (8.5f + 4.f * Bed);
	if (Seam == Survey()[Change].Y && Z == 420.f)
		Lip = Span(D, -104.f, -35.f, 23.f) * (6.2f + 2.f * Bed);
	if (Seam == Survey()[Freight].Y && (Z == 300.f || Z == 780.f))
		Lip = Span(D, -144.f, -18.f, 19.f) * (12.f + 4.f * Bed);
	if (Seam == Survey()[Cradle].Y && Z == 660.f)
		Lip = Span(D, 63.f, 183.f, 36.f) * (7.f + 5.f * Bed);
	if (Seam == Survey()[Star].Y && H > 750.f && H < 1570.f)
	{
		const float Rib = (Layer & 1 ? D : -D) + 10.f * Bed;
		Lip = Span(Rib, 19, 65, 22) * (4.4f + 2.f * Bed);
	}
	const float Weight = FMath::SmoothStep(5.f, 18.f, FMath::Abs(D));
	return {H + (Bed * 4.f + .041f * D) * FMath::Min(1.f, Lip) * Weight, Lip * Weight, 0, 0};
}

// Iron-rich orange on the recent spalls. Dark varnish collects on the
// older faces. Runoff streaks continue through the inclined sandstone beds.
FLinearColor Sandstone(float Y, float Z)
{
	using namespace Crag;
	const float Block = Noise(Y * .0031f + 8.82f, Z * .00048f + 1.47f);
	const float Rain = Noise(Y * .013f + .23f * Block, Z * .00071f + .78f);
	const float Threads = Noise(Y * .056f + .23f * Rain, Z * .0019f);
	const float Bed = Z - .055f * Y + 27.f * Block + 8.f * Rain;
	const float Lamina = Noise(Y * .0027f, Bed * .057f);
	// Most of the contrast follows runoff over a full panel. Keep the
	// cross bedding subdued so it doesn't cut each streak into spots
	// when viewed from the approach.
	const float Weather = Noise(Y * .004f + .48f * Rain, Bed * .0021f + .31f * Block);
	const float Varnish = FMath::SmoothStep(-.15f, .33f, Block + .51f * Rain + .19f * Threads + .08f * Weather)
		* FMath::SmoothStep(-80.f, 640.f, Z + 350.f * Rain);
	const float Scar = FMath::SmoothStep(.15f, .55f, Weather + .29f * Rain - .23f * Block);
	const auto Red = FMath::Lerp(FLinearColor(.365f,.091f,.047f), FLinearColor(.515f,.169f,.083f), Scar);
	const auto Dark = FMath::Lerp(FLinearColor(.095f,.035f,.033f), FLinearColor(.192f,.057f,.038f), .5f + .68f * Rain);
	return FMath::Lerp(Red, Dark, Varnish) * (1.f + .073f * Lamina + .13f * Weather + .095f * Threads);
}

// Plan view of the breaks between neighbouring buttresses. The four
// fractions locate the two outer shoulders and the two edges of the
// recessed wall. The two sides need not be the same length or inclination.
struct FReentrant
{
	float Left, LeftRoot, RightRoot, Right, Depth, Lean;

	float Section(float T, float Z) const
	{
		const float U = T + Lean * Z;
		const float L = (U - Left) / (LeftRoot - Left);
		const float R = (Right - U) / (Right - RightRoot);
		return FMath::Clamp(FMath::Min(L, R), 0.f, 1.f);
	}
};

static constexpr FReentrant Bays[] = {
	{.237f, .418f, .557f, .710f, 355.f, .000009f}, // west tower to alcove
	{.352f, .515f, .601f, .747f, 106.f,-.000013f},
	{.426f, .554f, .636f, .758f,  92.f, .000014f},
	{.235f, .357f, .466f, .616f, 105.f,-.000006f}, // back of the detached corner
	{.301f, .518f, .592f, .758f, 171.f, .000011f},
	{.316f, .441f, .571f, .728f, 188.f,-.000016f},
	{.217f, .347f, .470f, .731f, 369.f, .000008f}  // slot below the prow
};
static_assert(UE_ARRAY_COUNT(Bays) == Star);

// The tilt of each bank starts just outside the sandstone lip. A wall
// can run forward on one side while the other bank continues as a slab.
static float OffsetFace(int32 I, float Side, float D, float Z, float Grain)
{
	using namespace Crag;
	const float Edge = FMath::Max(D - 5.f, 0.f);
	const float Rise = Z + Grain * 9.f;
	const float Plane = FMath::Min(Edge, 124.f);
	const float WingFade = 1.f - FMath::SmoothStep(125.f, 201.f, D);
	if (I == Lightning && Side > 0.f)
		return -WingFade * (.41f * Plane * Span(Rise, 73, 1760, 261)
			+ Span(D, 45, 122, 34) * Span(Rise, 32, 259, 42) * 14.f);
	if (I == Wire)
		return WingFade * Plane * Side * .105f * Span(Rise, 0, 1450, 380);
	if (I == Change && Side < 0.f)
		return -WingFade * Plane * .37f * Span(Rise, 51, 966, 253);
	if (I == SpurSeam && Side > 0.f)
		return .56f * FMath::Min(Edge, 71.f) * (1.f - FMath::SmoothStep(77.f, 128.f, D));
	if (I == Sundial && Side < 0.f)
	{
		const float Return = FMath::Min(.88f * Edge, 95.f);
		return -Return * (1.f - FMath::SmoothStep(109.f, 178.f, D)) * Span(Rise, 130, 2060, 417);
	}
	if (I == Freight && Side < 0.f)
	{
		const float Flake = Span(D + .085f * Z, 56, 149, 35) * FMath::SmoothStep(10.f, 31.f, D);
		return -Flake * Span(Rise, 23, 418, 40) * (27.f + .023f * Z);
	}
	if (I == Cradle && Side > 0.f)
		return -WingFade * (.24f * Plane + 10.4f * FMath::SmoothStep(8.f, 29.f, D)) * Span(Rise, 100, 3040, 286);
	if (I == Star && Z < 1860.f)
		return Span(Rise, 710, 1550, 180) * 11.f * Grain * FMath::SmoothStep(11.f, 70.f, D) * WingFade;
	return 0.f;
}

// Keep the rear wall of the belay confined to the column above the
// stance. Its setback fans out gradually above the bolt panel.
static FVector Bank(const FClimbCrack& S, float Z, float Y, float RimHeight)
{
	FVector P = S.Point(Z);
	// Match the lateral drift at the same fraction of each column's rise.
	// On the flanks a single mesh row can drop 30 m to the next buttress.
	if (S.Height != RimHeight) P.Y = S.Point(Z * S.Height / RimHeight).Y;
	const float Stance = Shelf(S);
	if (Stance)
	{
		// Stop the splitter's lateral drift before the skyline drops
		// away. Otherwise the lean of Dry Lightning carries the short
		// neighbouring columns back across one another at the same Z.
		// The narrower inside flank falls away sooner than the outer one.
		const bool bInner = (Y - S.Y) * S.Y < 0.f;
		const float Fade = bInner ? FMath::SmoothStep(89.f, 196.f, FMath::Abs(Y - S.Y))
			: FMath::SmoothStep(132.f, 295.f, FMath::Abs(Y - S.Y));
		P.Y = FMath::Lerp(P.Y, double(S.Y), Fade);
	}
	if (Stance && Z > Stance)
		P.X -= 90.f * FMath::Min((Z - Stance) * .5f, 1.f) * FMath::SmoothStep(92.f, 155.f, FMath::Abs(Y - S.Y))
			* (1.f - FMath::SmoothStep(190.f, 565.f, Z - Stance));
	P.Y += Y - S.Y;
	return P;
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
		const double Y = !K ? S.Point(Z).Y : Side < 0 ? Edges.X : Edges.Y;
		const float Occlusion = K == MouthColumn ? .86f : .024f + .53f * FMath::Square(1.f - Inset[K] / FClimbCrack::Depth);
		Mesh.SetPoint(Vertex, {X,Y,Z}, Sandstone(Y,Z) * FMath::Lerp(1.f, Occlusion, Open));
		return;
	}

	const auto Lines = Survey();
	const int32 I = int32(&S - Lines.GetData());
	const int32 Next = I + (C.Offset < 0 ? -1 : 1);
	const float D = FMath::Abs(C.Y - S.Y);
	FVector P = Bank(S, Z, C.Y, C.Rim);
	float Gorge = 0.f, Relief = 0.f;
	if (Lines.IsValidIndex(Next))
	{
		const auto& Other = Lines[Next];
		const float Width = FMath::Abs(Other.Y - S.Y);
		const float Blend = FMath::SmoothStep(73.f, Width - 73.f, D);
		const FVector Q = Bank(Other, Z, C.Y, C.Rim);
		P.X = FMath::Lerp(P.X, Q.X, Blend);
		// Thin Change and the side seam converge by 185 cm. Distribute
		// that movement across the whole panel to prevent folded triangles
		// and to keep the summit lip ordered for walking and rope contact.
		P.Y = FMath::Lerp(P.Y, Q.Y, FMath::SmoothStep(13.f, Width - 13.f, D));
		const int32 Left = FMath::Min(I, Next);
		const FReentrant& Bay = Bays[Left];
		Gorge = Bay.Section((C.Y - Lines[Left].Y) / Width, Z);
		Relief = Gorge * Bay.Depth;
	}
	else
	{
		// Stagger the outer wings. A detached spur screens the lower
		// west wall. On the east the buttress retreats into the mesa.
		const float U = D + .017f * Z;
		Gorge = Span(U, 727, 849, 294);
		const float Back = FMath::Clamp((U - 1040.f) * .49f, 0.f, 552.f);
		Relief = 439.f * Gorge + Back - (I == Lightning ? 189.f : 81.f) * Span(U, 1196, 1496, 365);
	}
	if (K < FirstColumn)
	{
		const FVector2D Edges = S.Section(S.MouthX(Z), Z);
		P.Y += Side * .5f * (Edges.Y - Edges.X) * (FirstColumn - K) / (FirstColumn - MouthColumn);
	}

	const float Plane = FMath::SmoothStep(6.f, 70.f, D);
	const float Cap = FMath::SmoothStep(23.f, 97.f, C.Rim - Z);
	const float Grain = Noise(.018f * C.Y + .0021f * Z, .015f * Z);
	const float Slab = Noise(.0045f * C.Y + .0007f * Z, .0022f * Z);
	const float Bedding = Z - .055f * C.Y + 26.f * Slab;
	// Two eroded soft beds die away at the prominent cracks. At the top
	// the hard cap projects beyond a darker band of recessive sandstone.
	const float JointLine = Span(Bedding, 418, 445, 42) + Span(Bedding, 2490, 2570, 75);
	const float Cornice = Span(C.Rim - Z, 101, 140, 62);
	const float Weathering = FMath::SmoothStep(59.f, 201.f, D);
	Relief += (2.7f * Grain + 12.f * Slab) * Plane * Cap + Weathering *
		(24.f * JointLine + 29.f * Cornice - 30.f * Span(Z, 33.f, 267.f, 128.f));
	Relief += OffsetFace(I, Side, D, Z, Grain) * Cap;
	const float Stance = Shelf(S);
	if (Stance)
		Relief *= 1.f - Span(Z, Stance - 10.f, Stance + 183.f, 39) * (1.f - FMath::SmoothStep(82.f, 126.f, D));
	P.X += Relief - Projection;
	const float Light = (1.f - .67f * Gorge) * (1.f - .65f * Recess) * (1.f + .095f * Grain)
		* (1.f - Weathering * (.38f * JointLine + .42f * Cornice));
	const float Clean = (1.f - FMath::SmoothStep(6.f, 26.f, D)) * Span(Z, 66, 950, 210)
		* FMath::SmoothStep(-.2f, .31f, Grain + .35f * Slab);
	const auto Color = FMath::Lerp(Sandstone(P.Y, Z), FLinearColor(.57f,.228f,.123f), Clean * .44f);
	Mesh.SetPoint(Vertex, P, Color * Light);
}
}
