#include "ClimbBelay.h"
#include "ClimbMesh.h"

namespace Protection
{
// The upper panels on Sideways to Hell lean left. A stud straight above
// the stance can land in the slot, or leave the lower gate behind a lip.
// Survey once, favouring the nominal pair and moving away from the seam.
static bool SurveyHallinden(const AClimbingCrag& Wall, const FVector& Base, int32 Side, FVector& Stud)
{
	const double Sign = Side ? 1. : -1.;
	const FVector Shoulder = Base + FVector(0., Sign * 18., 143.);
	for (double Rise : {0., 6., 12., -6., 18., -12.})
	for (double Across : {0., 5., 10., 15., 20., 25., -5., -10., -15.})
	{
		const FVector P = Stud + FVector(0., Sign * Across, Rise);
		if ((P.Y - Base.Y) * Sign < 12.) continue;
		FClimbContact Surface;
		if (!Wall.FindSloper(P, Surface, true)) continue;
		const FQuickdraw Draw(HangerEye(Surface.Point));
		if (FVector::Distance(Shoulder, Draw.Gate()) >= 60.) continue;
		double T;
		if (Wall.RopeIntrusion(Draw.Pin(-1.), Draw.Pin(1.), T) > 0.) continue;
		bool bClear = true;
		for (double Offset : {-1.5, 0., 1.5})
		{
			const FVector Rail = Draw.Top + Offset * FQuickdraw::Side;
			if (Wall.RopeIntrusion(Rail, Rail - FQuickdraw::Length * FVector::UpVector, T) > 0.) bClear = false;
		}
		if (!bClear) continue;
		Stud = Surface.Point;
		return true;
	}
	return false;
}

bool FBelayStation::Place(const AClimbingCrag& Wall, int32 Ledge)
{
	if (IsPlaced()) return true;
	// Lindhallen has irregular panels. Captain Rock and Håller have a setback with a smooth
	// panel on each side of the crack. The eye hangs 3.5 cm left of the
	// stud and the rope gate is a further 25 cm below the stud.
	static constexpr double Sites[][2][2] = {
		{{-28., 139.5}, {34., 144.}},
		{{-27., 153.}, {31., 146.}},
		{{-14., 158.}, {20., 164.}},
		{{-26., 150.}, {30., 154.}},
		{{-24., 150.}, {35., 154.}}
	};
	static constexpr double RecessedSites[][2] = {{-21., 152.}, {28., 156.}};
	static_assert(UE_ARRAY_COUNT(Sites) == UE_ARRAY_COUNT(ClimbLedges::MainWall));
	const bool bRecessed = IsElCap(Wall.GetClimbLevel()) || Wall.GetClimbLevel() == EClimbLevel::Haller ||
		Wall.GetClimbLevel() == EClimbLevel::IndianCreek;
	const FVector Base = Wall.StandingBase(Ledge);
	FVector Survey[2];
	for (int32 Side : {0, 1})
	{
		const double* Site = bRecessed ? RecessedSites[Side] : Sites[Ledge][Side];
		FVector& Bolt = Survey[Side];
		Bolt = Base + FVector(0., Site[0], Site[1]);
		if (!bRecessed && Ledge > 0)
		{
			if (!SurveyHallinden(Wall, Base, Side, Bolt)) return false;
		}
		else
		{
			// A fast fall may reach a station before its detailed face.
			// Never cache a coarse estimate or half of a station.
			FClimbContact Surface;
			if (!Wall.FindSloper(Bolt, Surface, true)) return false;
			Bolt.X = Surface.Point.X;
		}
	}
	Bolts[0] = Survey[0];
	Bolts[1] = Survey[1];
	MasterClearance = 2.;
	if (!bRecessed && Ledge > 0)
	{
		// The panel below the slings can project beyond both studs. Leave
		// room behind the locker for the strand passing around its spine.
		const FVector Seat = Master();
		for (int32 Y = -3; Y <= 3; ++Y)
		{
			double T;
			const FVector Back = Seat + FVector(1.6, Y, -1.5);
			MasterClearance = FMath::Max(MasterClearance, 2. + Wall.RopeIntrusion(Back, Back + FVector(0., 0., 11.), T));
		}
	}
	return true;
}

FVector FBelayStation::Master() const
{
	// Rope centre inside the lower basket of the master carabiner.
	FVector Point = (Draw(0).Top + Draw(1).Top) * .5;
	Point.X = FMath::Min(Draw(0).Top.X, Draw(1).Top.X) - MasterClearance;
	Point.Z -= 52.;
	return Point;
}

namespace
{
const FLinearColor Steel(.42f, .49f, .57f, .5f);
const FLinearColor Brushed(.23f, .27f, .31f, .39f);
const FLinearColor Sleeve(.85f, .18f, .012f, .34f);

// Unfolded sheet coordinates, in centimetres. The pressing turns through
// 58 degrees just clear of the washer, carrying the eye away from the rock.
FVector Plate(double S, double Z, double Thickness = 0.)
{
	constexpr double Bend = 1.34, Angle = FMath::DegreesToRadians(58.); // 1 cm bend radius
	const double A = FMath::Clamp(S - Bend, 0., Angle);
	const double Straight = FMath::Max(0., S - Bend - Angle);
	double Sin, Cos;
	FMath::SinCos(&Sin, &Cos, A);
	return FVector(-.2 - (1. - Cos) - Straight * Sin - Thickness * Cos,
		-FMath::Min(S, Bend) - Sin - Straight * Cos + Thickness * Sin, Z);
}

}

void BuildHanger(FClimbMesh& M, const FVector& Bolt)
{
	const int32 Start = M.P.Num();
	// Outline and punched window of a single 3.6 mm stainless plate.
	// Roll both exposed edges so the hole has a lip from either side.
	struct FSlice { double S, Top, Base, High = 0., Low = 0.; };
	constexpr FSlice Profile[] = {
		{-1.86, .23, -.28}, {-1.74, .74, -.78}, {-1.39, 1.32, -1.32},
		{-.85, 1.7, -1.78}, {-.23, 1.88, -2.17}, {.62, 1.9, -2.62},
		{1.34, 1.86, -2.98}, {1.6, 1.84, -3.1}, {1.85, 1.81, -3.21},
		{2.1, 1.77, -3.33}, {2.36, 1.72, -3.44, -1., -1.55},
		{2.54, 1.68, -3.52, -.5, -2.03}, {2.97, 1.57, -3.71, -.05, -2.47},
		{3.52, 1.42, -3.93, .24, -2.78}, {4.12, 1.23, -4.13, .31, -3.},
		{4.75, .99, -4.24, .2, -3.12}, {5.28, .71, -4.21, -.05, -3.02},
		{5.73, .4, -4.11, -.45, -2.72}, {6.03, .14, -3.96, -.95, -2.31},
		{6.16, 0., -3.89, -1.42, -1.9}, {6.53, -.48, -3.56},
		{6.83, -1.13, -3.07}, {7., -1.94, -2.43}
	};
	TArray<FVector> Outline, Window;
	for (const FSlice& Slice : Profile)
	{
		Outline.Add(Bolt + Plate(Slice.S, Slice.Top));
		if (Slice.High > Slice.Low) Window.Add(Bolt + Plate(Slice.S, Slice.High));
	}
	for (int32 J = UE_ARRAY_COUNT(Profile) - 1; J >= 0; --J)
	{
		const auto& B = Profile[J];
		Outline.Add(Bolt + Plate(B.S, B.Base));
		if (B.High > B.Low) Window.Add(Bolt + Plate(B.S, B.Low));
		if (!J) break;
		const auto& A = Profile[J - 1];
		for (double D : {-.18, .18})
		{
			auto Band = [&](double TopA, double TopB, double BottomA, double BottomB)
			{
				M.Face(Bolt + Plate(A.S, TopA, D), Bolt + Plate(B.S, TopB, D),
					Bolt + Plate(B.S, BottomB, D), Bolt + Plate(A.S, BottomA, D),
					FVector(-D, D, 0.), D > 0. ? Steel : Brushed);
			};
			if (A.High > A.Low && B.High > B.Low)
			{
				Band(A.Top, B.Top, A.High, B.High);
				Band(A.Low, B.Low, A.Base, B.Base);
			}
			else Band(A.Top, B.Top, A.Base, B.Base);
		}
	}
	for (auto* Edge : {&Outline, &Window})
	{
		const FVector Seam = ((*Edge)[0] + Edge->Last()) * .5;
		Edge->Insert(Seam, 0);
		Edge->Add(Seam);
		// Repeated clipping polishes the inside of the eye.
		const FLinearColor Finish = Edge == &Window ? FLinearColor(.61f, .66f, .72f, .68f) : Steel;
		M.Tube(*Edge, .184, Finish, 8, FVector::ZeroVector, 0., 0., FClimbMesh::ECaps::None);
	}

	// The expansion end is inside the wall. Only the washer, chamfered
	// six-flat nut and a few turns of the stud stand proud of the plate.
	const FVector Out = -FVector::ForwardVector;
	auto Stud = [&](double Depth) { return Bolt + Out * Depth; };
	M.Rod(Stud(-2.5), Stud(2.26), .535, Brushed, 16);
	M.Rod(Stud(.36), Stud(.59), 1.34, Brushed, 24);
	M.Rod(Stud(.57), Stud(.64), 1.26, Steel, 24);
	M.Rod(Stud(.62), Stud(.66), 1.15, FLinearColor(.079f, .09f, .1f, .25f), 24);
	for (int32 J = 0; J < 6; ++J)
	{
		auto Corner = [&](int32 K, double Depth, double R)
		{
			const double A = K * UE_DOUBLE_PI / 3. + .21;
			return Stud(Depth) + FVector(0., R * FMath::Cos(A), R * FMath::Sin(A));
		};
		const FVector A = Corner(J, .66, 1.13), B = Corner(J + 1, .66, 1.13);
		const FVector C = Corner(J + 1, 1.51, 1.13), D = Corner(J, 1.51, 1.13);
		const FVector E = Corner(J, 1.66, .97), F = Corner(J + 1, 1.66, .97);
		M.Face(A, B, C, D, A - Stud(.66), Brushed);
		M.Face(D, C, F, E, Out, Steel);
		M.Face(E, F, Corner(J + 1, 1.66, .49), Corner(J, 1.66, .49), Out, Brushed);
	}
	for (double D : {1.71, 1.87, 2.03})
		M.Rod(Stud(D), Stud(D + .076), .596, Steel, 16);
	M.Rod(Stud(2.23), Stud(2.31), .49, Steel, 16);
	M.Rod(Stud(2.29), Stud(2.32), .27, Brushed, 16);

	// A 16 cm tile centred on the stud. Oblique projection wraps over
	// the fold, with a different patch of grain for each installation.
	const double Tile = FMath::Abs(FMath::RoundToInt(Bolt.Z)) % 11;
	M.UV.SetNumZeroed(M.P.Num());
	for (int32 J = Start; J < M.P.Num(); ++J)
	{
		const FVector P = M.P[J] - Bolt;
		M.UV[J] = FVector2D(.75 + (P.Y + .6 * P.X) / 16., Tile + .5 + (P.Z + .2 * P.X) / 16.);
	}
}

namespace
{
// Flat, doubled tape with woven edges. The stripe follows each turn
// around the metal and through the knot instead of facing the camera.
const FColor RedEdge(146, 6, 3, 0), GreenEdge(1, 67, 39, 0);

void Tape(FClimbMesh& M, TConstArrayView<FVector> Path, FVector Wide, double Width, FColor Edge)
{
	const int32 Start = M.P.Num();
	M.Tube(Path, .145, FLinearColor(.74f, .73f, .66f, 0.f), 16, Wide, Width);
	for (int32 J = Start; J < M.P.Num(); ++J)
	{
		const int32 K = (J - Start) % 8;
		if (FMath::Abs(K - 4) > (Edge == GreenEdge ? 0 : 1)) M.Colors[J] = Edge;
	}
}

void Sling(FClimbMesh& M, std::initializer_list<FVector> Path, FVector Wide, double Width = .72, FColor Edge = RedEdge)
{
	Tape(M, MakeArrayView(Path.begin(), int32(Path.size())), Wide, Width, Edge);
}

void Locker(FClimbMesh& M, const FVector& Master)
{
	auto P = [&](double Y, double Z) { return Master + FVector(0., Y, Z); };
	M.Sweep({P(2.94, 6.56), P(2.88, 7.72), P(2.37, 8.47), P(1.23, 8.98),
		P(-.64, 9.18), P(-1.91, 8.96), P(-2.75, 8.16), P(-3.04, 7.03),
		P(-2.4, .94), P(-1.91, -.33), P(-1.05, -.98), P(.05, -1.12),
		P(1.08, -.81), P(1.74, -.14), P(1.99, .66), P(2.08, 1.6)}, .55, Steel, 14);
	const FVector Gate = P(2.04, 1.);
	const FVector Axis = (P(2.92, 7.42) - Gate).GetSafeNormal();
	M.Rod(Gate, Gate + 6.3 * Axis, .47, Brushed, 12);
	M.Rod(Gate - .6 * FVector::ForwardVector, Gate + .6 * FVector::ForwardVector, .19, Steel);
	M.Rod(Gate + 2.35 * Axis, Gate + 6.09 * Axis, .76, Sleeve, 16);
	for (int32 J = 0; J <= 9; ++J)
	{
		const double D = 2.4 + J * .39;
		M.Rod(Gate + D * Axis, Gate + (D + .13) * Axis, .81,
			J == 1 ? Brushed : FLinearColor(.56f, .09f, .008f, .3f), 16);
	}
}

void TieMaster(FClimbMesh& Mesh, const FVector& Basket, FColor Edge)
{
	const FVector Knot = Basket + FVector(0., 0., 16.);
	const FVector Up = FVector::UpVector;
	const FVector Out = -FVector::ForwardVector;
	for (double Sign : {-1., 1.})
	{
		// Two eyes through the top of the locker.
		const FVector Eye = Basket + FVector(0., Sign * .61, 9.1);
		Sling(Mesh, {Knot + FVector(.22, Sign * .62, -.75), Eye - .81 * Out,
			Eye - .56 * Out - .56 * Up, Eye - .78 * Up, Eye + .56 * Out - .56 * Up,
			Eye + .81 * Out, Knot + FVector(-.22, Sign * .62, -.75)}, FVector::RightVector, .61, Edge);
	}
	// Cross the doubled legs around a compact overhand at the master point.
	auto K = [&](double X, double Y, double Z) { return Knot + FVector(X, Y, Z); };
	Sling(Mesh, {K(0., -.6, 1.55), K(.2, .5, 0.), K(0., .6, -1.6)}, FVector::RightVector, 1.04, Edge);
	Sling(Mesh, {K(0., -1.1, 1.9), K(-.88, -.5, 1.14), K(-1.04, .63, .46),
		K(-.45, 1.42, -.14), K(.42, 1.32, -.38), K(.93, .26, -.78),
		K(.44, -.87, -1.23), K(-.55, -.74, -1.57)}, FVector(0., .6, .8), .94, Edge);
	Sling(Mesh, {K(.1, 1.23, 1.92), K(.83, -.23, 1.23), K(.57, -1.26, .64),
		K(-.29, -1.53, -.12), K(-1.12, -.87, -.69), K(-1.27, .32, -1.01),
		K(-.76, 1.03, -1.08), K(0., .92, -1.96)}, Up, .9, Edge);
	Locker(Mesh, Basket);
}
}

FVector HangerEye(const FVector& Stud)
{
	// Rest the upper carabiner in the low point of the punched opening.
	static const FVector Eye = Plate(4.75, -2.57);
	return Stud + Eye;
}

FQuickdraw FBelayStation::Draw(int32 Side) const
{
	return FQuickdraw(HangerEye(Bolts[Side]));
}

void FBelayStation::BuildAnchor(FClimbMesh& Mesh, bool bRigged) const
{
	const FVector Basket = Master();
	const FVector Knot = Basket + FVector(0., 0., 16.);
	const FVector Up = FVector::UpVector;
	const FVector Out = -FVector::ForwardVector;
	for (int32 Side : {0, 1})
	{
		const FVector Top = Draw(Side).Top;
		BuildHanger(Mesh, Bolts[Side]);
		if (!bRigged) continue;
		const double Sign = Side ? 1. : -1.;
		const FVector Loop = Top - Up * 7.36 - Sign * FQuickdraw::Side * (Side ? .2 : .91);
		const FVector End = Knot + FVector(0., Sign * .64, .75);
		const FVector N = FQuickdraw::Front;
		const FVector Run = (End - Loop).GetSafeNormal();
		Sling(Mesh, {End - .17 * Out, Loop - .72 * N + 1.7 * Run, Loop - .74 * N,
			Loop - .52 * N + .52 * Up, Loop + .71 * Up, Loop + .52 * N + .52 * Up,
			Loop + .74 * N, Loop + .72 * N + 1.7 * Run, End + .17 * Out}, FQuickdraw::Side);
	}
	if (bRigged) TieMaster(Mesh, Basket, RedEdge);
}

void FTreeAnchor::Build(FClimbMesh& Mesh) const
{
	// Split the tape at the back of the trunk. One leg makes an extra
	// turn, rising one tape width so both edges lie against the bark.
	const double R = Radius + .32;
	const double Contact = FMath::Acos(-R / (Radius + 7.));
	for (double Side : {-1., 1.})
	{
		const double Turn = Contact + (Side > 0. ? UE_TWO_PI : 0.);
		const int32 Steps = FMath::CeilToInt(Turn * 8.);
		TArray<FVector, TInlineAllocator<80>> Path;
		for (int32 I = 0; I <= Steps; ++I)
		{
			const double A = Side * Turn * I / Steps;
			Path.Add(Wrap + FVector(R * FMath::Cos(A), R * FMath::Sin(A), .35 * A - 1.));
		}
		const FVector End = Master() + FVector(0., Side * .65, 16.9);
		Path.Add(FMath::Lerp(Path.Last(), End, .065));
		Path.Add(End);
		Tape(Mesh, Path, FVector::UpVector, 1.03, GreenEdge);
	}
	TieMaster(Mesh, Master(), GreenEdge);
}
}
