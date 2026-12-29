#include "Josemity.h"

#include "ClimbingCrag.h"
#include "CragWall.h"

namespace Josemity
{
using namespace Crag;
using Station = FClimbCrack::FStation;

const FClimbCrack& RoofSlot()
{
	// Local +X goes into the ceiling, +Z goes out over the canyon. The
	// inside of the slot bells a little behind the last good hand lock.
	static const FTransform AtHeel(FRotator(FMath::RadiansToDegrees(FMath::Atan2(Run, Lip - Heel)), 0., 0.),
		FVector(0., 0., Heel));
	static const float Length = FVector(-Run, 0., Lip - Heel).Size();
	static const Station Path[] = {
		{0,0,5.6f,0,26}, {32,.8f,5.2f,0,26}, {66,.6f,5.45f,0,26},
		{104,1,4.95f,0,26}, {148,2,4.5f,0,26}, {189,1.7f,4.85f,0,26},
		{237,1.5f,4.36f,0,26}, {269,.7f,4.72f,0,26}, {313,1,4.5f,0,26},
		{361,-.3f,4.06f,0,26}, {406,-1,4.25f,0,26}, {452,-1.3f,3.8f,0,26},
		{492,-1,3.55f,0,26}, {523,-.6f,3.81f,0,26,0,.32f},
		{546,0,3.48f,0,26}, {564,.4f,3.16f,0,26}, {584,.4f,2.4f,0,26}, {Length,0,2.15f,0,26}
	};
	static const FClimbCrack Slot{0,0,Length,FClimbCrack::EProfile::Cross,Path,0,0,{},{},false,false,0,&AtHeel};
	return Slot;
}

TConstArrayView<FClimbCrack> Survey()
{
	// The upright part is one open corner, with a flake standing proud
	// on the left. The two turns share their endpoints with the roof.
	static constexpr Station Path[] = {
		{0,-12,6.1f,12}, {105,-7,7.4f,3}, {164,-3,7.8f,0}, {235,6,7.15f,-7},
		{288,11,6.45f,-12}, {331,15,7.2f,-16}, {404,14,5.7f,-21},
		{466,8,5.1f,-18}, {541,4,4.62f,-23}, {605,-3,5.3f,-24},
		{643,-6,5.6f,-19}, {697,-5,4.83f,-9}, {761,-2,5.3f,-6},
		{Heel,0,5.6f,0}, {Lip,0,2.15f,-Run}, {Jug,0,2.5f,-Run-4},
		{Jug+2,0,2.38f,-Run+8}, {867,2,2.9f,-Run+12}, {887,2,3.2f,-Run+10}, {Rim,1,3,-Run+14}
	};
	static constexpr FClimbCrack Wall[] = {{0,0,Rim,FClimbCrack::EProfile::Visor,Path,0,0,{},{},true}};
	return Wall;
}

// The projecting sheet breaks off on two oblique joints. The cheeks
// recede into much thicker country rock at different distances.
double Front(double Y)
{
	const float D = FMath::Abs(Y);
	const float Break = Y < 0. ? 219.f : 284.f;
	const float Side = FMath::SmoothStep(Break, Break + 82.f, D);
	const float Tip = FMath::Max(0.f, D - 31.f) * (Y < 0. ? .83f : .34f)
		+ 46.f * FMath::SmoothStep(87.f, 96.f, D) + 38.f * FMath::SmoothStep(193.f, 208.f, D)
		+ 17.f * Noise(Y * .022f,.76f) * FMath::SmoothStep(32.f,108.f,D);
	return FMath::Lerp(-Run + Tip, 42.f + 130.f * Noise(.0037f * Y, .81f), Side);
}

double Skyline(double Y)
{
	const float D = FMath::Abs(Y);
	return Rim - 30.f * Span(D, 86.f, 201.f, 47.f)
		+ FMath::SmoothStep(150.f, 312.f, D) * (56.f + 58.f * Noise(.009f * Y, .38f))
		+ FMath::SmoothStep(316.f, 915.f, D) * (174.f + 104.f * Noise(.0027f * Y, .7f));
}

// Breaks in the flake, including the last stance just below the ceiling.
// Keep the bearing surfaces in the mesh so hands and feet find them
// through the same contact probes as the rest of the game.
static float Flake(float Y, float Z)
{
	const float Bank = FMath::SmoothStep(0.f, 39.f, FMath::Abs(Y));
	const float Edge = -13.f - .055f * Z + 4.f * Noise(.019f * Z, 2.71f);
	const float Left = Span(Y, -143, Edge, 7);
	const float Corner = FMath::Min(155.f, FMath::Abs(Y)) * (Y < 0 ? -.67f : .21f);
	const float Step = Span(Z, 341, 601, 15) * Span(Y, 18, 123, 14);
	const float Stance = Span(Z, 565, 621, 3) * Span(Y, -70, 53, 14)
		* FMath::SmoothStep(4.f, 14.f, FMath::Abs(Y));
	const float Face = Bank * (Corner - 32.f * Left * Span(Z + .14f * Y, 49, 368, 18) - 16.f * Step
		- 34.f * Span(Z, 449, 623, 9) * Span(Y, -167, -22, 24)
		+ 39.f * Noise(.006f * Y, .0028f * Z) + 6.f * Noise(.025f * Y, .017f * Z));
	// The shelf crosses the corner. Without that common back edge the
	// left tread ends behind the climber while the right is still in reach.
	const float TerraceFace = Span(Y, -44, 37, 28) * Span(Z, 613, 640, 45);
	return FMath::Lerp(Face, Bank * (.12f * Y - 9.f), TerraceFace) - 18.f * Stance;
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
	auto& V = Rock.Section.ProcVertexBuffer;
	V.Reserve(Cap + (ShelfRows + 1) * Stride);
	// Shared nose positions, separate normals at the top. Only the
	// middle cell at the very back of the slot can be absent.
	auto Cell = [&](int32 U, bool bOpen)
	{
		if (U == -HalfColumns || (bOpen && (U == 0 || U == 1))) return;
		Rock.GridCell(V.Num() - 1, Stride - 1, false);
	};
	for (int32 Row = 0; Row <= Band.Rows; ++Row)
	{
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
		const float Along = bRoof ? Heel + Run * T : bTurn ? Z + Run : Z;
		for (int32 U = -HalfColumns; U <= HalfColumns; ++U)
		{
			const int32 K = FMath::Abs(U);
			const int32 Side = U < 0 ? -1 : 1;
			const float D = FMath::Max(0, K - MouthColumn);
			const float Y = Side * (D * 1.53f + FMath::Square(FMath::Max(0.f, D - 69.f)) * .042f);
			const float Free = FMath::SmoothStep(0.f, 21.f, D);
			const float Wing = FMath::SmoothStep(112.f, 405.f, FMath::Abs(Y));
			const float In = K <= MouthColumn ? Inset[K] : 0.f;
			// A mitred return gives full opposing walls at both right
			// angles, including the last gear placements before the lip.
			const float Lift = In * Span(Z, Heel, Lip, 76.f) * Run / (Slot.Height + Lip - Heel);
			FVector P = Centre + FVector(In, Y, Lift);
			const auto Local = Frame.InverseTransformPosition(P);
			const auto Banks = bRoof ? Slot.Section(Local.X, Local.Z) : Wall.Section(P.X, Z);
			const double Edge = K == 0 ? Centre.Y : Side < 0 ? Banks.X : Banks.Y;
			P.Y += (Edge - Centre.Y) * (1.f - Free);
			const float Cut = Noise(.008f * Y, .006f * Along);
			const float Grain = Noise(.058f * Y, .067f * Along);
			const float Plane = Noise(.0034f * Y + .001f * Along, .003f * Along);
			const float Joint = FMath::Abs(Y + 126.f - .36f * (Along - Heel) + 8.f * Cut + 2.6f * Grain);
			const float Hairline = (1.f - FMath::SmoothStep(.3f, 3.2f, Joint)) * Span(Along, 512.f, 1010.f, 112.f);
			const float Vein = 1.f - FMath::SmoothStep(.006f, .034f, FMath::Abs(Plane + .22f * Cut + .045f * Grain));
			const float Weather = 2.1f * Cut + .51f * Grain + 1.15f * Vein + 1.32f * Hairline;
			const float Back = Flake(Y, FMath::Min(Z, Heel));
			P.X += (1.f - T) * Back + T * (Front(Y) + Run);
			const float Roll = FMath::Clamp((Z - Lip) / (Rim - Lip), 0.f, 1.f);
			const float Fold = FMath::SmoothStep(Heel - 94.f, Heel, Z);
			const float Cant = FMath::Clamp(.069f * Y, -25.f, 25.f);
			P.Z += (1.f - Roll) * Fold * Free * (Weather + Cant + 10.f * Plane + 17.f * Wing * Cut);
			if (bTurn)
			{
				// The incut near the crack dies into tilted facets on either side.
				const float PlaneCut = 14.f * FMath::Abs(Roll - .61f) + 11.f * Cut - 7.f;
				P.X += Free * Weather + FMath::SmoothStep(35.f,100.f, FMath::Abs(Y)) * (PlaneCut + 15.f * Wing * Cut);
				P.Z += (Skyline(Y) - Rim) * Roll;
			}
			else if (!bRoof) P.X += Free * Weather * (1.f - Fold);
			// Warm oxidised recesses and a cool, paler exfoliation sheet.
			const float Rust = FMath::Clamp(.38f + .86f * Plane + .36f * Cut + .22f * (1.f - T), 0.f, 1.f);
			const auto Hue = FMath::Lerp(FLinearColor(.45f,.46f,.48f), FLinearColor(.39f,.245f,.168f), Rust);
			const float Chalk = Span(D, 0, 1, 4) * FMath::SmoothStep(.15f,.48f,Noise(.75f * Side, .04f * Along));
			const float Occlusion = 1.f - .92f * FMath::SmoothStep(0.f, 3.2f, In);
			const float Shade = Occlusion * (1.f - .48f * Span(D, 0, .1f, 1.15f))
				* (1.f + .18f * Grain + .23f * Cut - .27f * Vein + .63f * Chalk - .52f * Hairline);
			Rock.Point(P, Hue * Shade);
			if (Row) Cell(U, Row > Up + OpenFirst && Row <= Up + OpenLast);
		}
	}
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
