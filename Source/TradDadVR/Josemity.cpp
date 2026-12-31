#include "Josemity.h"

#include "ClimbingCrag.h"
#include "CragWall.h"
#include "RockGaps.h"

namespace Josemity
{
using namespace Crag;
using Station = FClimbCrack::FStation;

const FClimbCrack& RoofSlot()
{
	// Local +X goes into the ceiling, +Z goes out over the canyon. The
	// last finger pocket pinches shut 55 cm short of the nose.
	static const FTransform AtHeel(FRotator(FMath::RadiansToDegrees(FMath::Atan2(Run, Lip - Heel)), 0., 0.),
		FVector(0., 0., Heel));
	static const float Length = FVector(-Run, 0., Lip - Heel).Size();
	static const Station Path[] = {
		{0,0,5.6f,0,26}, {32,.8f,5.2f,0,26}, {66,.6f,5.45f,0,26},
		{104,1,4.95f,0,26}, {148,2,4.5f,0,26}, {189,1.7f,4.85f,0,26},
		{237,1.5f,4.36f,0,26}, {269,.7f,4.72f,0,26}, {313,1,4.5f,0,26},
		{361,-.3f,4.06f,0,26}, {406,-1,4.25f,0,26}, {442,-1.3f,3.74f,0,26},
		{465,-1,3.37f,0,26}, {484,-.6f,2.84f,0,26}, {507,-.4f,2.66f,0,26},
		{522,.2f,2.18f,0,26}, {532,.3f,2.03f,0,26}, {540,.4f,2.1f,0,26},
		{545,.6f,.87f,0,26}, {561,.7f,.63f,0,26}, {582,-.4f,.42f,0,26}, {Length,0,.35f,0,26}
	};
	static const FClimbCrack Slot{0,0,Length,FClimbCrack::EProfile::Cross,Path,0,0,{},{},false,false,0,&AtHeel};
	return Slot;
}

TConstArrayView<FClimbCrack> Survey()
{
	// The lower line lies in a corner between a return and a rising
	// flake. The two turns share their endpoints with the roof.
	static constexpr Station Path[] = {
		{0,-12,6.1f,12}, {105,-7,7.4f,3}, {164,-3,7.8f,0}, {235,6,7.15f,-7},
		{288,11,6.45f,-12}, {331,15,7.2f,-16}, {404,14,5.7f,-21},
		{466,8,5.1f,-18}, {541,4,4.62f,-23}, {605,-3,5.3f,-24},
		{643,-6,5.6f,-19}, {697,-5,4.83f,-9}, {761,-2,5.3f,-6},
		{Heel,0,5.6f,0}, {Lip,0,.35f,-Run}, {Jug,-2,.44f,-Run-4},
		{854,-4,.56f,-Run+1}, {867,-4,.36f,-Run-3}, {887,1,.62f,-Run+5}, {Rim,1,.55f,-Run+14}
	};
	static constexpr FClimbCrack Wall[] = {{0,0,Rim,FClimbCrack::EProfile::Visor,Path,0,0,{},{},true}};
	return Wall;
}

// Section cuts across the edge of each block. Interpolate between
// the breaks so a wide plane ends at a distinct joint.
struct FCut { float Y, Nose, Crown; };
static FCut Outline(float Y)
{
	static constexpr FCut Cuts[] = {
		{-750,-300,176}, {-477,-527,103}, {-368,-584,83}, {-319,-615,65},
		{-205,-633,14}, {-167,-629,3}, {-151,-612,9}, {-127,-577,-13},
		{-114,-543,-19}, {-88,-537,-25}, {-78,-558,-16}, {-75,-574,-3},
		{-42,-598,4}, {-34,-600,0}, {0,-600,0}, {18,-596,0},
		{29,-578,-10}, {48,-571,-12}, {59,-579,8}, {166,-551,18},
		{216,-495,11}, {231,-397,-10}, {246,-378,-11}, {275,-298,-5},
		{308,-131,4}, {330,-88,15}, {365,-31,22}, {391,-7,34},
		{569,-19,141}, {776,71,180}
	};
	for (int32 I = 1; I < UE_ARRAY_COUNT(Cuts); ++I)
	{
		const auto& B = Cuts[I];
		if (Y > B.Y) continue;
		const auto& A = Cuts[I-1];
		const float W = FMath::Clamp((Y - A.Y) / (B.Y - A.Y), 0.f, 1.f);
		const float Free = FMath::SmoothStep(32.f, 95.f, FMath::Abs(Y));
		return {Y, FMath::Lerp(A.Nose, B.Nose, W) + 4.f * Free * Noise(.042f * Y, .19f),
			FMath::Lerp(A.Crown, B.Crown, W) + 4.f * Free * Noise(.035f * Y, .93f)};
	}
	return {Y, 71.f, 180.f};
}

double Front(double Y) { return Outline(Y).Nose; }
double Skyline(double Y) { return Rim + Outline(Y).Crown; }

// Sample the back of the alcove as a single folded face. The narrow
// return is part of the grip, line-of-sight and head clearance mesh.
static float Corner(float Y, float Z, float Tip)
{
	const float D = FMath::Abs(Y);
	const float Free = FMath::SmoothStep(0.f, 33.f, D);
	const float Grain = Noise(.025f * Y, .017f * Z);
	const float Block = Noise(.006f * Y, .0028f * Z);
	const float Band = FMath::SmoothStep(185.f, 735.f, Z);
	float X = 24.f * Block + 5.f * Grain;
	if (Y < 0.f)
	{
		const float Root = 227.f - 121.f * Band + 7.f * Noise(Z * .008f, .73f);
		const float Bend = FMath::Clamp((D - Root) / 61.f, 0.f, 1.f);
		const float Reach = 423.f + .232f * Z - 17.f * Span(Z - .16f * Y, 491.f, 540.f, 13.f);
		const float Return = Bend * Span(D, 0, 345, 837);
		X -= FMath::Min(81.f, .54f * D) + 20.f * Span(Y, -97, -27, 8) * Span(Z + Y * .4f, 18, 351, 27);
		X = FMath::Lerp(X, -Reach + 7.f * Grain + 24.f * Block, Return);
		X += 15.f * Span(D, 337, 352, 19) * Band;
	}
	else
	{
		// Rising detached flake, with a triangular recess at its root.
		const float Edge = 23.f + .22f * FMath::Max(0.f, 276.f - Z) + Grain * 4.f;
		const float Crown = 553.f + .69f * Y + Block * 14.f;
		const float Rib = FMath::Clamp((Y - Edge) / 32.f, 0.f, 1.f) * Span(Y, 0, 207, 61);
		const float Ramp = FMath::SmoothStep(147.f, 394.f, Z);
		const float Slice = FMath::Clamp((Z - Crown) / 113.f, 0.f, 1.f);
		X -= Rib * Ramp * (55.f + .31f * FMath::Min(Z, 492.f) - .37f * FMath::Abs(Y - 126.f))
			* (1.f - Slice);
		X -= 44.f * Span(Y, 71, 209, 49) * Span(Z - .35f * Y, 403, 528, 13);
		X += 17.f * Span(Z - .6f * Y, 500, 512, 8) * Span(Y, 50, 203, 31);
		X += 27.f * Span(Y, 44, 135, 29) * Span(Z + .47f * Y, 722, 777, 29);
	}
	const float Tread = Span(Z, 565, 621, 3) * Span(Y, -70, 53, 14)
		* FMath::SmoothStep(4.f, 14.f, D);
	const float Back = FMath::Lerp(X, .12f * Y - 9.f, Span(Y, -44, 37, 28) * Span(Z, 613, 640, 45));
	const float HeelFace = FMath::Max(Back, Tip + 35.f);
	return Free * FMath::Lerp(Back, HeelFace, FMath::SmoothStep(395.f, Heel, Z)) - 18.f * Tread;
}

// Short, oblique breaks in the entry corner. Bend consecutive rows of
// the granite into a tilted tip and an asymmetric root. Keep the stance,
// jam banks, broad clean roof and blind reach at the lip intact.
static void CornerPlates(FVector& P, int32 Row, float Y)
{
	struct FPlate
	{
		int32 Ridge;
		float Centre, Left, Right, Incline, Depth, Rake;
	};
	static constexpr FPlate Plates[] = {
		{18,-65, 36, 20, .31f, 4.9f, .29f}, {26, 51, 20, 42, -.28f, 6.7f, -.06f},
		{34,-49, 39, 18, -.4f, 7.8f, .11f}, {47,-87, 24, 53, .25f, 5.3f, .39f},
		{52, 33, 12, 27, -.38f, 4.1f, .18f}, {64,-35, 29, 13, .32f, 6.8f, .04f}
	};
	for (const auto& Plate : Plates)
	{
		const int32 N = Row - Plate.Ridge;
		if (N < -3 || N > 4) continue;
		const float D = Y - Plate.Centre;
		const float W = Span(D, -Plate.Left * .61f, Plate.Right * .52f, 14.f);
		if (!W) continue;
		const float Wear = Noise(.066f * Y, .27f * Plate.Ridge);
		const float Dip = FMath::Clamp(D * Plate.Incline + 1.4f * Wear, -8.f, 8.f);
		const float Depth = Plate.Depth * (1.f + .43f * Wear);
		const float Step = 621.f / 80.f;
		// The loading edge occupies a slanted section of the original
		// sheet, fading to nothing before the flake meets the slot.
		const float Tip = N <= 0 ? (N + 4.f) * .25f : (5.f - N) * .25f;
		const float Return = N > 0 ? Depth * Plate.Rake - Step : 0.f;
		P.Z += W * Tip * (Dip + Return);
		P.X -= W * Depth * Tip * (N <= 0 ? .9f - .15f * N : -.1f);
	}
}

// Shape the underside, the broken lip and the two different heights
// of the exit blocks. The last few cm beside the split stay on the
// slot frame so the visible banks and finger contacts agree.
static void Fold(FVector& P, const FCut& Edge, float Z, float T, float Roll)
{
	const float Y = Edge.Y;
	const float D = FMath::Abs(Y);
	const float Wide = FMath::SmoothStep(4.f, 40.f, D);
	const float Rear = Corner(Y, FMath::Min(Z, Heel), Edge.Nose);
	P.X += FMath::Lerp(Rear, Edge.Nose + Run, T);

	const float Abrasion = Noise(.016f * P.X, .018f * Y) + .4f * Noise(.039f * P.X, .051f * Y);
	const float Outer = Y < 0.f ? FMath::SmoothStep(167.f, 279.f, D) : FMath::SmoothStep(235.f, 343.f, D);
	const float Slant = Y - P.X * .072f + 2.4f * Abrasion;
	const float Fault = Span(Slant, 95.f, 113.f, 5.f);
	const float Over = FMath::SmoothStep(Heel - 26.f, Heel, Z);
	const float Rise = Z - Jug;
	const float RoofPlane = Y < 0.f ? FMath::Max(-9.f,.076f * Y) :
		-.084f * FMath::Min(Y, 181.f) - 5.f * Fault + 10.f * FMath::SmoothStep(178.f, 207.f, Y);
	const float Return = FMath::SmoothStep(105.f, 148.f, -Y);
	const float Underside = Wide * (1.f - Outer) * (RoofPlane + 2.3f * Abrasion
		- 6.f * Span(-Y, 109, 119, 8) + .016f * P.X * Return);
	// A shallow broken V branches off the corner, below the adjoining sheet.
	const float SeamZ = Z + .49f * Y - .16f * P.X + 3.f * Abrasion;
	const float Diagonal = Span(SeamZ, 514.f, 517.f, 9.f) * Span(Y, -241, -61, 43);
	P.X += Diagonal * 8.f;
	// Off the sides of the alcove the beds stand upright again.
	const float WallRise = -132.f * (1.f - T) * FMath::SmoothStep(274.f, Heel, Z);
	P.Z += FMath::Lerp(Over * Underside + Outer * WallRise, Edge.Crown, Roll);
	if (Roll <= 0.f) return;

	// Bevel the front corners. The bottom of one block is missing a
	// diagonal wedge and the edge above the scar casts a dark line.
	const float Seam = FMath::SmoothStep(1.f, 8.f, D);
	const float Right = FMath::SmoothStep(0.f, 21.f, Y);
	const float Tooth = Span(Y, -24, -10, 9);
	const float Oblique = Rise + .39f * (Y + 16.f);
	const float Exit = FMath::SmoothStep(1.f, 13.f, -Y);
	// A strip of intact granite separates the short pad return from
	// the diagonal recess above it, including at the low end of the scar.
	const float Shoulder = 1.f - Tooth * (1.f - FMath::SmoothStep(2.f, 6.f, Rise));
	const float Scar = 11.f * Span(Oblique, 7, 11, 6) * Shoulder;
	const float Bevel = 19.f * FMath::Max(0.f, (Roll - .75f) * 4.f)
		- 9.f * FMath::Min(1.f, Roll * 3.f) + 4.f * Abrasion;
	const float Notch = 10.f * Span(Y + Roll * 14.f, -67, -57, 6);
	// The underside meets the bevel flush. The slab gets thicker
	// above it, without a second projecting shelf at the bottom.
	P.X += Wide * (Bevel + Notch - Right * FMath::Min(17.f, 1.28f * (Z - Lip))) *
		FMath::SmoothStep(0.f, .065f, Roll);
	P.X += Seam * Exit * (Scar * (1.f - FMath::SmoothStep(40.f, 81.f, D)) -
		12.f * Span(Oblique, 22, 38, 17)) * FMath::SmoothStep(0.f, .14f, Roll);

	// Only the short chalked crown has a positive return for the pads.
	const float Neck = FMath::Clamp(Rise / .86f, 0.f, 1.f);
	const float Worn = 2.32f + .34f * Noise(.081f * Y, 7.4f);
	P.X += Tooth * Span(Rise, 0, 2, 15) * (-7.f + Worn * Neck);
	// A separate chipped arris slopes away on the right slab.
	P.X += Right * Span(Y, 50, 204, 32) * Span(Rise + .19f * Y, 28, 33, 6) * 7.f;
}

// The rear joint and underside retain dark rain streaks. The side
// wall is pale, with a damp seam where it meets the ceiling.
static FLinearColor Patina(const FVector& P, float Y, float Z, float Roll, float In, float D)
{
	// Use distance on the rock, including the return. Several hundred
	// cm of wall can occupy a very narrow interval across the pitch.
	const float X = P.X;
	const float U = Y + .62f * X;
	const float V = P.Z - .57f * X;
	const float Cut = Noise(.010f * U, .008f * V);
	const float Grain = Noise(.068f * U, .062f * V);
	const float Vein = Noise(.027f * U + .008f * V, .011f * V + .21f * Cut);
	const float Layers = Noise(.004f * X, Y * .014f - X * .002f + Cut * .29f);
	const float Wall = FMath::Max(FMath::SmoothStep(200.f, 370.f, FMath::Abs(Y)),
		1.f - FMath::SmoothStep(Heel - 11.f, Heel, Z));
	const float Nose = FMath::SmoothStep(.01f, .22f, Roll);
	const float Stripe = Noise(.017f * (Y + .31f * X) + .0021f * Z, .003f * Z + .24f * Cut);
	const float Rain = FMath::SmoothStep(-.2f,.45f, Stripe + Grain * .19f);
	const float Streak = FMath::SmoothStep(-.52f,.61f, Layers + .23f * Vein + .13f * Grain);
	const float Pale = FMath::SmoothStep(-5.f, 13.f, -Y) * .68f;
	const FLinearColor Grey(.383f,.385f,.39f);
	const FLinearColor Smoke(.07f,.058f,.054f);
	const FLinearColor Ochre(.292f,.219f,.158f);
	const auto Sides = FMath::Lerp(FMath::Lerp(Grey, Ochre, .18f + .3f * Cut), Smoke,
		FMath::Clamp(Rain * .57f + .23f * Vein, 0.f, 1.f));
	const auto Ceiling = FMath::Lerp(FMath::Lerp(Smoke, Ochre, Streak), Grey, Pale);
	FLinearColor Hue = FMath::Lerp(FMath::Lerp(Ceiling, Sides, Wall),
		FMath::Lerp(Grey, Ochre, Rain * .65f), Nose);
	const float Joint = Span(-Y + Grain * 3, 106, 121, 13) * (1.f - Wall) * (1.f - Nose);
	const float Shadow = Span(Y,-50,37,97) * Span(Z, 42, 822, 38) *
		FMath::SmoothStep(-222.f, -16.f, X);
	const float Scuff = Span(D, 0, 1, 3) * FMath::SmoothStep(.08f,.53f, Noise(Y * .51f,.024f * X + Z * .031f));
	const float Oblique = Z - Jug + .39f * (Y + 16.f) + 1.7f * Grain;
	const float Scar = Span(Y,-58,-4,9) * Span(Oblique, 7, 11, 6);
	const float Chalk = Span(Y + Grain * 4.f, -22.f, -11.f, 7.f) *
		Span(Z + Grain * 3.f, Jug - 4.5f, Jug + .5f, 4.5f);
	const float Suture = Z + .49f * Y - .16f * X + 3.f * Vein;
	const float Crease = FMath::Max(Span(Suture, 514, 517, 8) * Span(Y, -241, -61, 43),
		Span(Z - .6f * Y + 3.f * Grain, 501, 513, 10) * Span(Y, 50, 204, 31));
	const float Apron = Span(Y, -54, -3, 10) * Span(Z, Lip + 1, Jug + 14, 11);
	const float Flecks = FMath::SmoothStep(.38f, .73f, Grain + .24f * Vein);
	const float Light = (1.f - .73f * Shadow) * (1.f - .78f * Joint) * (1.f - .93f * Scar)
		* (1.f - .8f * Crease) * (1.f - .63f * Apron)
		* (1.f + .34f * Grain + .23f * Cut + .22f * Vein + .63f * Flecks);
	Hue = FMath::Lerp(Hue * Light, FLinearColor(.99f,.98f,.97f), FMath::Max(Chalk, .21f * Scuff));
	return Hue * ((1.f - .95f * FMath::SmoothStep(0.f, 3.2f, In)) * (1.f - .52f * Span(D, 0, .1f, 1.15f)));
}

constexpr int32 Up = 110, Out = 80, Turn = 20;
constexpr int32 OpenFirst = 20, OpenLast = 60;

// Split the visor right through to daylight across the middle three
// metres. The summit and underside have matching pairs of long edges.
static void Window(FSurface& Mesh, int32 First, int32 Cap)
{
	const auto& V = Mesh.Section.ProcVertexBuffer;
	auto Line = [&](int32 I, int32 Side, int32 Row)
	{
		const FVector Low = V[First + I * Stride + HalfColumns + Side].Position;
		const FVector High = V[Cap + (OpenLast - I) / 2 * Stride + HalfColumns + Side].Position;
		return FMath::Lerp(Low, High, Row * .25);
	};
	for (int32 Side : {-1,1})
		Mesh.Grid((OpenLast - OpenFirst) / 2, 4, [&](int32 U, int32 R)
		{
			Mesh.Point(Line(OpenFirst + 2 * U, Side, R), Granite * (.16f + .029f * R * R));
		}, Side < 0);
	for (int32 I : {OpenFirst, OpenLast})
		Mesh.Grid(1, 4, [&](int32 U, int32 R)
		{
			Mesh.Point(Line(I, U * 2 - 1, R), Granite * .25f);
		}, I == OpenLast);
}

void Carve(FSurface& Rock, FClimbBand& Band, FCragWalk& Walk)
{
	const FClimbCrack& Wall = Survey()[0];
	const FClimbCrack& Slot = RoofSlot();
	const FTransform Frame = Slot.Frame();
	Band.Rows = Up + Out + Turn;
	Band.LipStride = Stride;
	Band.Top = Rim;
	Band.Bottom = 0.;
	const int32 Cap = (Band.Rows + 1) * Stride;
	const int32 Roof = Up * Stride;
	// Each row follows the same plan. Interpolate the profile only
	// once per column, including the side walls of the hairline.
	FCut Columns[Stride];
	for (int32 U = -HalfColumns; U <= HalfColumns; ++U)
	{
		const float D = FMath::Max(0, FMath::Abs(U) - MouthColumn);
		const float Y = 1.53f * D + FMath::Square(FMath::Max(0.f, D - 123.f)) * .089f;
		Columns[U + HalfColumns] = Outline(U < 0 ? -Y : Y);
	}
	auto& V = Rock.Section.ProcVertexBuffer;
	V.Reserve(Cap + (ShelfRows + 1) * Stride);
	// The window behind the roof omits two cells on some rows. Collect
	// the two exterior ranges as they are built instead of assuming
	// fixed offsets in the index buffer across that opening.
	FClimbBand Skin;
	Skin.Parts.Reserve(2 * Band.Rows);
	Skin.Splits = Band.Splits;
	// Shared nose positions, separate normals at the top. Only the
	// middle cell at the very back of the slot can be absent.
	auto Cell = [&](int32 U, bool bOpen)
	{
		if (U == -HalfColumns || (bOpen && (U == 0 || U == 1))) return;
		Rock.GridCell(V.Num() - 1, Stride - 1, false);
	};
	for (int32 Row = 0; Row <= Band.Rows; ++Row)
	{
		const int32 StartRow = Rock.Section.ProcIndexBuffer.Num();
		const bool bRoof = Row >= Up && Row <= Up + Out;
		const bool bTurn = Row > Up + Out;
		const float T = FMath::Clamp(float(Row - Up) / Out, 0.f, 1.f);
		// Densely sample the positive break just around the nose.
		static constexpr float Rise[] = {0,3,7,10,13,15,16,16.3f,16.7f,17,17.4f,18,21,26,33,42,52,61,69,75,78};
		// FootSupport probes rows 0..3 of each bed. Fold those rows
		// over the exposed tread 1.89 m below the heel.
		const float Lower = Row < 80 ? 621.f * Row / 80 : Row < 84 ? 621.f + (Row - 80) :
			FMath::Lerp(624.f, Heel, float(Row - 83) / (Up - 83));
		const float Z = bTurn ? Lip + Rise[Row - Up - Out] : bRoof ? Heel + T * (Lip - Heel) : Lower;
		const FVector Centre = bRoof ? Frame.TransformPosition(Slot.Point(Slot.Height * T)) : Wall.Point(Z);
		for (int32 U = -HalfColumns; U <= HalfColumns; ++U)
		{
			const int32 K = FMath::Abs(U);
			const int32 Side = U < 0 ? -1 : 1;
			const float D = FMath::Max(0, K - MouthColumn);
			const FCut& OutlineAtY = Columns[U + HalfColumns];
			const float Y = OutlineAtY.Y;
			const float Free = FMath::SmoothStep(0.f, 21.f, D);
			const float In = K <= MouthColumn ? Inset[K] : 0.f;
			// A mitred return gives full opposing walls at both right
			// angles, including the last gear placements before the lip.
			const float Lift = In * Span(Z, Heel, Lip, 76.f) * Run / (Slot.Height + Lip - Heel);
			FVector P = Centre + FVector(In, Y, Lift);
			const auto Local = Frame.InverseTransformPosition(P);
			const auto Banks = bRoof ? Slot.Section(Local.X, Local.Z) : Wall.Section(P.X, Z);
			const double Edge = K == 0 ? Centre.Y : Side < 0 ? Banks.X : Banks.Y;
			P.Y += (Edge - Centre.Y) * (1.f - Free);
			const float Roll = FMath::Clamp((Z - Lip) / (Rim - Lip), 0.f, 1.f);
			Fold(P, OutlineAtY, Z, T, Roll);
			if (Row < 70 && K > MouthColumn) CornerPlates(P, Row, Y);
			Rock.Point(P, Patina(P, Y, Z, Roll, In, D));
			if (Row) Cell(U, Row > Up + OpenFirst && Row <= Up + OpenLast);
		}
		if (Row)
		{
			const int32 EndRow = Rock.Section.ProcIndexBuffer.Num();
			constexpr int32 BankIndices = 6 * (HalfColumns - MouthColumn);
			Skin.Parts.Add({FBox(ForceInit), StartRow, StartRow + BankIndices});
			Skin.Parts.Add({FBox(ForceInit), EndRow - BankIndices, EndRow});
		}
	}
	Skin.Bounds = Rock.Section.SectionLocalBox;
	IndexGaps(Rock.Section, Skin);
	const int32 Start = Rock.Section.ProcIndexBuffer.Num();
	// The top slab rises gently back to the headwall. Match the opening
	// to the same buried vertices that form the roof, including its lean.
	constexpr int32 First = 8, Last = First + (OpenLast - OpenFirst) / 2;
	for (int32 R = 0; R <= ShelfRows; ++R)
	{
		constexpr float Nose[] = {0, 1.5f, 4, 9, 25, 55, 96, 129};
		const int32 Under = OpenLast - 2 * (FMath::Clamp(R, First, Last) - First);
		const double RunBack = R < First ? Nose[R] : Run - Under * Run / Out + FClimbCrack::Depth - 14.;
		for (int32 U = -HalfColumns; U <= HalfColumns; ++U)
		{
			const int32 K = FMath::Abs(U);
			const int32 I = HalfColumns + U;
			const int32 Bank = K >= MouthColumn ? I : HalfColumns + (U < 0 ? -MouthColumn : MouthColumn);
			FVector P = V[Band.Rows * Stride + Bank].Position;
			const float Smooth = FMath::SmoothStep(0.f, 65.f, float(RunBack));
			const float Split = 1.f - FMath::SmoothStep(0.f, 32.f, float(K - MouthColumn));
			const auto& Below = V[Roof + Under * Stride + HalfColumns + (U < 0 ? -1 : 1)].Position;
			const float Distance = FMath::Max(0, K - MouthColumn) * 1.53f;
			P.Y = FMath::Lerp(P.Y, Below.Y + (U < 0 ? -Distance : Distance), Smooth * Split);
			if (U == 0) P.Y = .5 * (V.Last().Position.Y + P.Y);
			P.X += RunBack;
			if (R > Last) P.X = FMath::Lerp(P.X, 820., double(R - Last) / (ShelfRows - Last));
			P.Z = FMath::Lerp(P.Z, Rim + .19 * (P.Z - Rim) + 10. * Noise(P.Y * .012, P.X * .013),
				FMath::SmoothStep(18., 258., RunBack));
			P.Z += FMath::Max(0., P.X + 440.) * (.089 + .047 * Noise(P.Y * .007, P.X * .004));
			Rock.Point(P, FLinearColor(.495f,.446f,.385f) * (1.f + .21f * Noise(P.Y * .03, P.X * .025)));
			if (R) Cell(U, R > First && R <= Last);
		}
	}
	Walk.Index(Rock.Section, FCragWalk::Summit, Start);
	Window(Rock, Roof, Cap + First * Stride);
	IndexFace(Rock.Section, Band, EClimbLevel::Josemity);
	RackBoulder(Rock);
}
}
