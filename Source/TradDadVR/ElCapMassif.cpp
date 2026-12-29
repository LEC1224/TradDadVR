#include "CragWall.h"
#include "ElCapRoute.h"
#include "ElCapSummit.h"
#include "ClimbForest.h"

namespace ElCap
{
namespace Flank
{
using Crag::Noise;

// Long buttresses seen obliquely from The Snout. The west wall carries
// near-vertical water stains, the east wall a branching body of diorite.
// Use metres for the large forms, then return to the game's cm grid.
struct FButtress
{
	float Across, Base, Brow, Crest;
};

constexpr FButtress West[] = {
	{0,0,0,900}, {27,3,7,898}, {72,24,11,891}, {130,36,53,878},
	{169,72,48,876}, {187,42,37,869}, {249,91,66,852}, {293,109,89,838},
	{349,161,143,825}, {403,149,137,798}, {495,182,214,747}, {538,173,201,748},
	{632,261,283,712}, {763,347,432,661}, {881,347,538,584}, {1070,477,801,359}
};
constexpr FButtress East[] = {
	{0,0,0,900}, {21,9,13,901}, {63,37,47,893}, {103,56,74,879},
	{141,63,91,861}, {199,92,114,853}, {221,135,156,832}, {306,161,173,784},
	{351,205,212,757}, {374,188,198,739}, {419,255,262,717}, {477,264,298,686},
	{519,287,323,670}, {664,371,469,643}, {762,387,552,614}, {945,578,701,460}, {1070,629,856,367}
};

static FButtress Outline(float Along, int32 Side)
{
	const TConstArrayView<FButtress> Profile = Side < 0 ? TConstArrayView<FButtress>(West) : TConstArrayView<FButtress>(East);
	int32 I = 1;
	while (I + 1 < Profile.Num() && Profile[I].Across < Along) ++I;
	const auto& A = Profile[I - 1];
	const auto& B = Profile[I];
	const float T = (Along - A.Across) / (B.Across - A.Across);
	return {Along, FMath::Lerp(A.Base, B.Base, T), FMath::Lerp(A.Brow, B.Brow, T), FMath::Lerp(A.Crest, B.Crest, T)};
}

static FLinearColor RockTone(float Y, float Z, float Form, float Fracture)
{
	const float Bands = Noise(.026f * Y + .28f * Form, .003f * Z);
	const float Wash = Noise(.095f * Y + .23f * Bands, .0081f * Z);
	const float Patina = FMath::SmoothStep(.042f, .52f, Bands + .46f * Wash + .15f * Form);
	const float Streak = FMath::SmoothStep(-.2f, .13f, Noise(Y / 135.f, Z / 361.f) + .25f * Wash);
	const float Drain = FMath::SmoothStep(10.f, 520.f, Z) * (1.f - FMath::SmoothStep(735.f, 902.f, Z));
	const float Varnish = Drain * FMath::Lerp(.36f, 1.f, Streak) * FMath::SmoothStep(.09f, .65f, Patina);
	auto Inclusion = [Y, Z](float U, float V, float W, float H, float Rake)
	{
		const float D = Z - V;
		return 1.f - FMath::Square((Y - U - D * Rake) / W) - FMath::Square(D / H);
	};
	const float Vein = FMath::Max3(Inclusion(299, 559, 109, 108, .22f),
		Inclusion(374, 491, 57, 141, -.39f), Inclusion(204, 494, 69, 53, -.85f));
	const float Horn = FMath::Max(Inclusion(455, 598, 97, 52, .56f), Inclusion(235, 646, 72, 54, .06f));
	const float Diorite = FMath::SmoothStep(-.11f, .21f, FMath::Max(Vein, Horn) + .65f * Form + .36f * Fracture + .23f * Bands);
	const float Warm = FMath::SmoothStep(-.28f, .65f, Form - .43f * Bands + .11f * Wash);
	const FLinearColor Granite = FMath::Lerp(FLinearColor(.445f,.431f,.413f), FLinearColor(.398f,.308f,.223f), Warm);
	const FLinearColor Dark = FMath::Lerp(Granite, FLinearColor(.085f,.082f,.08f), Diorite);
	return Dark * ((1.f - .61f * Varnish) * (1.f + .22f * Form + .17f * Fracture + .23f * Wash));
}

// Looking right from the Salathe line, the wall continues to the prow
// before turning towards the southeast face. A pair of rounded roofs
// shelter the broad Heart recess above its narrowing lower corner.
static float Heart(float Y, float Z, float Block)
{
	const float H = Z - 273.f;
	const float Width = FMath::Max(0.f, 4.f + .52f * H);
	const float Mid = 72.f - .11f * H;
	const float Roof = FMath::Max(478.f - .032f * FMath::Square(Y - 37.f),
		452.f - .023f * FMath::Square(Y - 97.f));
	const float Inside = FMath::Min(Width - FMath::Abs(Y - Mid), Roof - Z);
	return FMath::SmoothStep(-6.f, 8.f, Inside + 9.f * Block);
}

static void Wing(Crag::FSurface& Rock, FProcMeshSection& Plants, int32 Side, EClimbLevel Level)
{
	FRandomStream Random(Side < 0 ? 1751 : 2417);
	constexpr int32 Columns = 121, Rows = 1 + 9 * PitchCount;
	FVector Lip[Columns + 1];
	Rock.Grid(Columns, Rows, [&](int32 I, int32 J)
	{
		const float U = float(I) / Columns;
		const int32 Band = FMath::Clamp((J - 1) / 9, 0, PitchCount - 1);
		const float Z = J ? FMath::Lerp(Bottom(Band), Top(Band), float(J - 1 - 9 * Band) / 9.f) / 100.f : -40.f;
		const float V = (Z + 40.f) / 940.f;
		const float Along = U * (130.f + 940.f * U);
		const float Fill = FMath::SmoothStep(0.f, 9.f, Along);
		const float Broad = FMath::SmoothStep(3.f, 126.f, Along);
		const float Y = Side * Along;
		const auto Profile = Outline(Along, Side);
		const FVector EdgePoint = Edge(Side, FMath::Clamp(Z * 100.f, 0.f, Height), Level);
		const float Form = Noise(.0065f * Y + .0013f * Z, .0031f * Z);
		const float Block = Noise(.023f * Y - .0028f * Z, .0082f * Z);
		const float Joints = Noise(.093f * Y + .019f * Z, .049f * Z);
		const float Split = FMath::Abs(Noise(.021f * Y + .0051f * Z, .0045f * Z));
		const float Fold = (9.f * Form + 3.2f * Block + 1.15f * Joints - 9.f * Split) * Fill;
		const float Corner = 35.f * Form * Broad + 16.f * Block * Broad;
		const float Crown = FMath::SmoothStep(.92f, 1.f, V);
		const float Shoulder = FMath::SmoothStep(0.f, 137.f, Along) * (33.f * Crown - 73.f * FMath::Square(1.f - V));
		float X = FMath::Lerp(Profile.Base, Profile.Brow, V) + Fold + Corner + Shoulder;
		const bool bSouthwest = Level == EClimbLevel::Freerider && Side > 0;
		const float Alcove = bSouthwest ? Fill * Heart(Y, Z, Block) : 0.f;
		if (bSouthwest)
		{
			const float Prow = FMath::SmoothStep(54.f, 197.f, Y) * (1.f - FMath::SmoothStep(220.f, 480.f, Y));
			X += Alcove * 19.f - Prow * (87.f + 23.f * V);
		}
		FVector P(EdgePoint.X + X * 100., EdgePoint.Y + Y * 100.,
			100. * (FMath::Lerp(-40.f, Profile.Crest, V) + (9.f * Form + 3.f * Joints) * Broad));
		if (J == Rows) Lip[I] = P;
		const float Easting = bSouthwest ? Y - 204.f : Y;
		auto Color = FMath::Lerp(GraniteColor(EdgePoint.Y, EdgePoint.Z), RockTone(Easting, Z, Form, Joints), Fill);
		Color *= 1.f - .32f * Alcove;
		if (Split < .065f) Color *= 1.f - .34f * Fill;
		Rock.Point(P, Color);
	}, Side < 0);

	// Continue the top behind the rim, matching the walkable strip at the
	// front and the rounded ridge farther back. Trees root on this grid.
	constexpr int32 Steps = 29;
	Rock.Grid(Columns, Steps, [&](int32 I, int32 J)
	{
		const float W = FMath::SmoothStep(0.f, 38.f, float(I));
		const float U = FMath::Max(0.f, float(J - 1) / (Steps - 1));
		const float X = FMath::Lerp(735.f, 40000.f, U);
		const float Rise = Noise(float(I) * .126f, .25f * J) * W;
		const float Slope = Noise(float(I) * .41f, .61f * J);
		FVector P = Lip[I];
		if (J)
		{
			P.X += X - Lip[0].X + W * 32000.f * U;
			P.Z += Yosemite::SummitEdge(X) - Height + (Rise * 3400.f + W * Slope * 753.f) * FMath::Sqrt(U);
		}
		const float Trees = FMath::SmoothStep(.03f, .22f, U + .09f * Slope);
		const FLinearColor Stone(.42f,.398f,.365f), Pine(.054f,.071f,.043f);
		Rock.Point(P, FMath::Lerp(Stone, Pine, Trees) * (1.f + .42f * Rise + .31f * Slope));
		if (I > 2 && J > 1 && Random.FRand() < .31f * Trees)
			ClimbForest::HorizonTree(Plants, Random, P - FVector(0.,0.,47.), Random.FRandRange(450.f, 1640.f), false);
	}, Side < 0);
}
}

void Massif(Crag::FSurface& Rock, FProcMeshSection& Plants, FCragWalk& WalkMap, EClimbLevel Level)
{
	for (int32 Side : {-1,1}) Flank::Wing(Rock, Plants, Side, Level);
	Yosemite::Summit(Rock, Plants, WalkMap, Level);
	// The talus drops below the level start before the end of the face.
	Rock.Grid(Crag::Stride - 1, 1, [&](int32 U, int32 J)
	{
		Point(Rock, Level, Crag::ColumnAt(U - Crag::HalfColumns, Level), 0.f, 0.f, 0.f, false);
		if (J == 0)
		{
			auto& P = Rock.Section.ProcVertexBuffer.Last().Position;
			P.Z -= 1200.;
			Rock.Section.SectionLocalBox += P;
		}
	});
}
}
