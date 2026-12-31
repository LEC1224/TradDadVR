#include "IndianCreek.h"
#include "CragWall.h"

namespace IndianCreek
{
// A compact group of Wingate sandstone buttresses. These are game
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
		{0,0,2.38f}, {300,-3,2.28f,2}, {722,-18,2.46f,5}, {814,-26,2.71f,7},
		{927,-37,4.35f,3}, {1450,-49,4.77f,-12}, {1610,-47,5.08f,-19},
		{1960,23,7.23f,-46}, {2090,26,7.34f,-50}, {2200,26,7.33f,-50},
		{2202,26,2.42f,40}, {2450,26,2.42f,40}, {2930,14,2.57f,44},
		{3110,3,4.67f,39}, {3280,5,4.56f,38}, {3380,2,4.75f,-7},
		{4080,-61,4.43f,-10}, {4470,-81,4.69f,-14}, {4800,-86,4.58f,-3}
	};
	static constexpr S Digits[] = {
		{0,0,2.26f}, {312,1,2.31f}, {880,6,2.21f,-3}, {1090,7,2.26f,-4},
		{1230,10,2.35f,-16}, {1630,19,2.31f,-35}, {1800,24,2.25f,-36}
	};
	static constexpr S Coins[] = {
		{0,0,2.59f}, {250,3,2.54f}, {810,18,2.51f,-12}, {895,20,2.65f,-14},
		{956,21,3.79f,-13}, {1675,56,3.91f,-19}, {2140,81,3.85f,-15}, {2400,90,4.05f,-9}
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
		{0,0,4.57f}, {210,0,4.62f}, {1070,-13,4.55f,8}, {1310,-18,4.43f,9},
		{1400,-19,4.44f,-4}, {1510,-20,4.5f,-70}, {1570,-18,4.66f,-91},
		{1680,-15,5.05f,-83}, {2090,2,4.68f,-70}, {2860,29,4.59f,-54}, {3000,30,4.64f,-52}
	};
	static constexpr S Liner[] = {
		{0,0,4.19f}, {283,-6,4.33f,-6}, {406,-2,4.39f,-12},
		{502,33,4.8f,5}, {584,39,5.48f,12}, {1540,43,5.54f,14},
		{1860,49,5.63f,12}, {1980,51,5.61f,-23}, {2660,62,5.46f,-20}, {3000,63,5.51f,-19}
	};
	static constexpr S Wide[] = {
		{0,0,5.65f}, {390,0,5.82f}, {447,2,6.83f,-1}, {516,3,7.3f,-31},
		{1010,8,7.76f,-33}, {1390,11,8.35f,-28}, {1630,14,8.8f,-23},
		{2260,13,9.2f,-19}, {3150,24,9.55f,-20}, {3300,26,9.61f,-18}
	};
	static constexpr S East[] = {
		{0,0,3.86f}, {390,7,3.78f,15}, {675,-35,3.71f,20}, {875,-43,2.44f,36},
		{1280,9,2.46f,42}, {1536,23,3.81f,40}, {1930,48,3.79f,30}, {2075,51,3.83f,1},
		{2175,53,3.92f,-51}, {2260,54,3.84f,-53}, {2400,54,3.78f,-53},
		{2402,54,2.56f,37}, {2700,54,2.55f,37}, {2900,50,3.56f,35},
		{3790,32,3.72f,17}, {4740,9,3.67f,-4}, {5050,4,3.56f,-5},
		{5230,2,2.72f,-5}, {5400,0,2.55f,-3}
	};
	static const F Lines[] = {
		{52,-1620,4800,P::Wingate,West}, {14,-1080,1800,P::Wingate,Digits},
		{-27,-540,2400,P::Wingate,Coins}, {-71,-274,2640,P::Wingate,Spur,0,0,Open},
		{0,0,3000,P::Wingate,Corner}, {-19,540,3000,P::Wingate,Liner},
		{23,1080,3300,P::Wingate,Wide}, {68,1620,5400,P::Wingate,East}
	};
	return Lines;
}

// Sloping benches between towers. Preserve a level summit behind each crack.
float Rim(float Y)
{
	struct FCorner { float Y, Top; };
	static constexpr FCorner Profile[] = {
		{-Wing,1510}, {-2560,2010}, {-2390,1780}, {-2100,1910}, {-1920,4710}, {-1840,4800},
		{-1410,4800}, {-1320,1740}, {-1270,1800}, {-926,1800}, {-856,1695}, {-754,2400},
		{-365,2400}, {-315,2640}, {-218,2640}, {-149,3000}, {237,3000}, {286,2890}, {356,3000},
		{727,3000}, {832,3300}, {1265,3300}, {1320,3070}, {1410,5400},
		{1810,5400}, {1960,5260}, {2070,2560}, {2390,2640}, {2610,2290}, {Wing,2390}
	};
	for (int32 I = 1; I < UE_ARRAY_COUNT(Profile); ++I)
	{
		const auto& A = Profile[I - 1];
		const auto& B = Profile[I];
		if (Y <= B.Y) return FMath::Lerp(A.Top, B.Top, FMath::Clamp((Y - A.Y) / (B.Y - A.Y), 0.f, 1.f));
	}
	return Profile[UE_ARRAY_COUNT(Profile) - 1].Top;
}

// With very little face relief, leave long spans between the bedding
// planes. Ten rows per interval still sample the lips at most 6 cm apart.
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
	// Rare sandy ledges where a softer bed has worn back. Most of the
	// splitter walls are continuous planes with no nearby interruptions.
	const float Seam = C.Crack->Y;
	const float Bed = Noise(C.Y * .002f, Z * .031f);
	const float Stripe = Span(Z, 1740, 1740, 55) + Span(Z, 3840, 3840, 55);
	float Lip = Stripe * (1.7f + 2.4f * Bed) * Span(FMath::Abs(D), 76, 182, 38);
	if (Seam == Survey()[Freight].Y && Z == 900.f)
		Lip += (9.f + 2.f * Bed) * Span(D, -120, -18, 19);
	if (Seam == Survey()[Star].Y && H > 750.f && H < 1570.f)
	{
		// The first pitch is broken below the high splitter.
		const float Rib = (Layer & 1 ? D : -D) + 10.f * Bed;
		Lip += Span(Rib, 19, 51, 22) * (4.4f + 2.f * Bed);
	}
	const float Weight = FMath::SmoothStep(5.f, 18.f, FMath::Abs(D));
	return {H + Bed * FMath::Min(1.f, Lip) * 2.f, FMath::Max(0.f, Lip) * Weight, 0, 0};
}

// Desert varnish runs down the panels, crossing shallow beds of different
// grain. The bright scoured lower wall is interrupted by dark runoff paths.
FLinearColor Sandstone(float Y, float Z)
{
	using namespace Crag;
	const float Seam = Noise(Y * .006f + .0007f * Z, .0007f * Z);
	const float Cross = Noise(Y * .0014f + 2.2f, .0057f * Z);
	const float Rain = Noise(.018f * Y + .8f * Seam, .00046f * Z + 1.1f);
	const float Dune = Z + 88.f * Seam + .14f * Y;
	const float Lamina = Noise(.0011f * Y, Dune * .067f);
	const float Varnish = FMath::SmoothStep(.04f, .56f, .72f * Seam + Rain + .19f * Cross)
		* FMath::SmoothStep(180.f, 1460.f, Z + 411.f * Rain);
	const float Oxide = FMath::SmoothStep(-.43f, .45f, Cross - .23f * Seam);
	const FLinearColor Red = FMath::Lerp(FLinearColor(.401f,.088f,.043f), FLinearColor(.613f,.216f,.093f), Oxide);
	return FMath::Lerp(Red, FLinearColor(.154f,.056f,.048f), .91f * Varnish) * (1.f + .095f * Lamina + .11f * Cross);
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
		// Thin Change and the side seam converge by 139 cm. Distribute
		// that movement across the whole panel to prevent folded triangles
		// and to keep the summit lip ordered for walking and rope contact.
		P.Y = FMath::Lerp(P.Y, Q.Y, FMath::SmoothStep(13.f, Width - 13.f, D));
		// Angular returns on the two tower sides with a narrow, dark
		// recess in the middle. Between singles the faces almost meet.
		const bool bTower = FMath::Min(I, Next) == Lightning || FMath::Max(I, Next) == Star;
		Gorge = FMath::Clamp((D - Width * .31f) / (.19f * Width), 0.f, 1.f);
		Relief += Gorge * (bTower ? 225.f : 39.f);
	}
	else Relief += FMath::Min(320.f, D * .2f);
	if (K < FirstColumn)
	{
		const FVector2D Edges = S.Section(S.MouthX(Z), Z);
		P.Y += Side * .5f * (Edges.Y - Edges.X) * (FirstColumn - K) / (FirstColumn - MouthColumn);
	}

	const float Plane = FMath::SmoothStep(6.f, 70.f, D);
	const float Cap = FMath::SmoothStep(23.f, 97.f, C.Rim - Z);
	const float Grain = Noise(.018f * C.Y + .0021f * Z, .015f * Z);
	Relief += (2.1f * Grain + 6.f * Noise(.006f * C.Y, .0024f * Z)) * Plane * Cap;
	if (I == Sundial && Side < 0.f)
		Relief -= Span(Z, 300, 2250, 160) * FMath::Clamp((D - 5.f) * .72f, 0.f, 73.f)
			* (1.f - FMath::SmoothStep(92.f, 137.f, D));
	if (I == Freight && Side < 0.f)
		Relief -= Span(D, 22, 107, 22) * Span(Z + 8.f * Grain, 50, 440, 46) * 18.f;
	if (I == Star && Z < 1860.f)
		Relief += Span(Z, 710, 1550, 180) * 9.f * Grain * Plane;
	const float Stance = Shelf(S);
	if (Stance)
		Relief *= 1.f - Span(Z, Stance - 10.f, Stance + 183.f, 39) * (1.f - FMath::SmoothStep(82.f, 126.f, D));
	P.X += Relief - Projection;
	const float Light = (1.f - .63f * Gorge) * (1.f - .65f * Recess) * (1.f + .04f * Grain);
	Mesh.SetPoint(Vertex, P, Sandstone(P.Y, Z) * Light);
}
}
