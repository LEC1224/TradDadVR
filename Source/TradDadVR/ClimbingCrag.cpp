#include "ClimbingCrag.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"

#include "ClimbCrack.h"
#include "BirchSlab.h"
#include "BohusFractures.h"
#include "SwedishGranite.h"
#include "StoneFoot.h"
#include "RockGaps.h"
#include "ClimbLedges.h"
#include "Algo/BinarySearch.h"
#include "Async/ParallelFor.h"
#include "CragWall.h"
#include "CragScatter.h"
#include "RockWeather.h"
#include "ElCapRoute.h"
#include "Hallinden.h"
#include "Greggered.h"
#include "IndianCreek.h"
#include "Josemity.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/ScopeExit.h"
#endif

namespace Crag
{
constexpr float Height = 1000.f;
constexpr float Depth = FClimbCrack::Depth;

// Row landmarks in centimetres. Most are just samples of a continuous slab.
// Only the exposed parts of a joint turn back into the cliff to form an edge.
constexpr float Levels[] = {
	0, 42, 75, 107, 136, 162, 200, 234, 265, 299, 320, 357, 382, 411, 435,
	456, 480, 516, 552, 584, 611, 635, 658, 681, 707, 736, 770, 795, 827,
	861, 892, 931, 962, 980, Height
};

constexpr int32 SideDepth = 14;
constexpr int32 CentreRadius = 36;

// Keep Silver Birch's central banks intact. The other three lessons
// have a flat rim and extra ledges around their practice slots.
static bool PracticeBank(const FClimbCrack& Crack)
{
	return Crack.Y != 0.f && (Crack.Profile == FClimbCrack::EProfile::Practice ||
		Crack.Profile == FClimbCrack::EProfile::Parallel);
}

// The slab and the rib have a lower lip at the end of the first band.
FVector SlabAt(float Y, EClimbLevel Level)
{
	if (IsElCap(Level)) return {0.f, Y, Height};
	// Each seam pins the plan and crest at the same station. Extend the
	// central landing across the lip before dropping into the shoulders.
	const auto Cracks = FClimbCrack::All(Level);
	const bool bSlab = CragOf(Level) == EClimbLevel::BirchSlab;
	FVector Left(385., -ExtentY, 119.);
	FVector Right(427., ExtentY, 151.);
	auto SpanTo = [&](const FVector& End)
	{
		return FMath::Lerp(Left, End, (Y - Left.Y) / (End.Y - Left.Y));
	};
	if (Y < Cracks[0].Y)
	{
		// The tilted buttress beside the first route splits away across
		// a deep notch. Its far side runs back down to the valley.
		if (Level == EClimbLevel::BirchSlab || Level == EClimbLevel::RavensEdge)
		{
			const FVector Plinth = bSlab ? FVector(19, -1290, 266) : FVector(74, -1420, 295);
			const FVector Outcrop = bSlab ? FVector(-144, -1099, 541) : FVector(25, -1245, 725);
			if (Y < Plinth.Y) return SpanTo(Plinth);
			Left = Plinth;
			if (Y < Outcrop.Y) return SpanTo(Outcrop);
			Left = Outcrop;
		}
		const FVector Shoulder = bSlab ? FVector(-94, -911, 482) : FVector(161, -1080, 488);
		if (Y < Shoulder.Y) return SpanTo(Shoulder);
		Left = Shoulder;
		if (Level == EClimbLevel::BirchSlab || Level == EClimbLevel::RavensEdge)
		{
			const FVector Corner = bSlab ? FVector(-12, -824, 385) : FVector(-71, -876, 886);
			if (Y < Corner.Y) return SpanTo(Corner);
			Left = Corner;
		}
	}
	for (const FClimbCrack& Joint : Cracks)
	{
		const float Flat = Joint.Y == 0.f ? 66.f : PracticeBank(Joint) ? 40.f : 0.f;
		// The seven new metres sit above the old Raven's Edge skyline.
		const float Top = Joint.Height - (bSlab ? 0.f : 700.f);
		if (Y <= Joint.Y - Flat) return SpanTo({Joint.X, Joint.Y - Flat, Top});
		if (Y <= Joint.Y + Flat) return {Joint.X, Y, Top};
		Left = {Joint.X, Joint.Y + Flat, Top};
	}
	if (Level == EClimbLevel::BirchSlab || Level == EClimbLevel::RavensEdge)
	{
		const FVector Nose = bSlab ? FVector(-84, 776, 539) : FVector(31, 662, 697);
		const FVector Heel = bSlab ? FVector(-48, 857, 371) : FVector(-86, 729, 906);
		if (Y < Nose.Y) return SpanTo(Nose);
		Left = Nose;
		if (Y < Heel.Y) return SpanTo(Heel);
		Left = Heel;
	}
	const FVector Shoulder = bSlab ? FVector(163, 1064, 346) : FVector(-157, 855, 795);
	if (Y < Shoulder.Y) return SpanTo(Shoulder);
	Left = Shoulder;
	return SpanTo(Right);
}

FColumn ColumnAt(int32 Column, EClimbLevel Level)
{
	const auto Cracks = FClimbCrack::All(Level);
	const auto& Layout = SeamColumns(Level);
	check(Cracks.Num() == UE_ARRAY_COUNT(Layout));
	const bool bMainWall = Level == EClimbLevel::Hallinden;
	auto MakeColumn = [Level](const FClimbCrack& Joint, int32 Offset, float Y) -> FColumn
	{
		if (Level == EClimbLevel::IndianCreek)
			return {&Joint, Offset, Y, Joint.X, Height, IndianCreek::Rim(Y)};
		if (Level == EClimbLevel::Greggered)
			return {&Joint, Offset, Y, Joint.X, Height, Greggered::Rim(Y)};
		if (Level == EClimbLevel::Haller)
			return {&Joint, Offset, Y, Joint.X, Height, Haller::Rim(Y)};
		if (Level == EClimbLevel::Hallinden)
		{
			const auto Site = Hallinden::SectionAt(Y);
			return {&Joint, Offset, Y, Site.X, Site.FirstBreak, Site.Rim};
		}
		const FVector Slab = SlabAt(Y, Level);
		return {&Joint, Offset, Y, float(Slab.X), float(Slab.Z)};
	};
	int32 Left = -HalfColumns;
	const bool bHaller = Level == EClimbLevel::Haller;
	const float Edge = Level == EClimbLevel::IndianCreek ? IndianCreek::Wing : ExtentY;
	float LeftY = bHaller ? Haller::WestEnd : bMainWall ? Hallinden::WestEnd : -Edge;
	for (int32 I = 0; I <= Cracks.Num(); ++I)
	{
		const bool bEnd = I == Cracks.Num();
		const bool bCentral = !bEnd && Cracks[I].Y == 0.f;
		const int32 Radius = bCentral ? CentreRadius : FirstColumn;
		const float Fan = bCentral ? StartY : 22.f;
		const float Extent = Fan + Pitch * (Radius - FirstColumn);
		const int32 Right = bEnd ? HalfColumns : Layout[I] - Radius;
		const float RightY = bEnd ? (bHaller ? Haller::EastEnd : bMainWall ? Hallinden::EastEnd : Edge) : Cracks[I].Y - Extent;
		if (bEnd || Column < Right)
		{
			// Sample the twenty-centimetre strips at each lip densely.
			// Ease out across metres of open granite and keep extra
			// resolution on the lower traverse beside the central rib.
			int32 A = Left, B = Right;
			float Low = LeftY, High = RightY;
			auto Pin = [&](int32 C, float Y)
			{
				if (C <= A || C >= B) return;
				if (Column < C) { B = C; High = Y; }
				else { A = C; Low = Y; }
			};
			if (bMainWall)
			{
				Pin(-87, -478.f);
				Pin(47, 157.f);
				Pin(69, 502.f);
			}
			float T = float(Column - A) / (B - A);
			if ((bMainWall || bHaller) && High - Low > 540.f)
				T = FMath::Lerp(T, FMath::SmoothStep(0.f, 1.f, T), .91f);
			const float Y = FMath::Lerp(Low, High, T);
			const FClimbCrack& Crack = FClimbCrack::Nearest(Y, Level);
			return MakeColumn(Crack, Y < Crack.Y ? -FirstColumn : FirstColumn, Y);
		}
		const int32 Offset = Column - Layout[I];
		if (Offset <= Radius)
		{
			const int32 Index = FMath::Abs(Offset);
			const float Near = FMath::Clamp(float(Index - MouthColumn) / (FirstColumn - MouthColumn), 0.f, 1.f);
			const float Y = Cracks[I].Y + FMath::Sign(Offset) * (Near * Fan + Pitch * FMath::Max(0, Index - FirstColumn));
			return MakeColumn(Cracks[I], Offset, Y);
		}
		Left = Layout[I] + Radius;
		LeftY = Cracks[I].Y + Extent;
	}
	checkNoEntry();
	return {};
}

// A cross break can carry a climber past the end of one jam slot to
// the start of the next. Heights are absolute, widths measured laterally
// from the path through the solid panel. The pitch changes at each rest.
struct FEdge
{
	float Z, Left, Right, Depth;
};

constexpr FEdge Crossings[] = {
	// Traverse left under a long, pale diagonal flake.
	{1371,-54,28,8}, {1402,-22,64,7}, {1437,-104,-11,11}, {1466,-47,33,6},
	{1502,-71,62,10}, {1534,-55,74,9}, {1560,9,47,7}, {1597,-36,38,10}, {1631,-30,63,6},
	// A corner opens onto a pair of overlapping shelves.
	{Hallinden::PrismasterShelf.Bed,-72,40,7}, {2032,12,93,9}, {2061,-41,62,7}, {Hallinden::CornerShelf.Bed,10,57,11},
	{2129,-39,37,8}, {2166,-48,107,6}, {2194,-68,-9,10}, {2226,-47,32,8},
	{2260,9,72,9}, {2288,-85,41,7}, {2322,-34,36,6},
	// Broken staircase across the central shield.
	{2947,-67,58,8}, {2978,-58,-9,7}, {3015,-51,35,10}, {3044,-42,17,7},
	{3077,-33,81,8}, {3116,9,47,11}, {3144,-32,41,8}, {3173,-55,63,7},
	{3208,-52,-2,10}, {3239,-63,46,9}, {3275,8,121,7}, {3309,-36,53,9},
	{3335,-62,-8,9}, {3367,-42,45,11}, {3402,-65,38,7},
	// Short roof and the ledges on its right.
	{3976,-53,48,7}, {4010,-28,112,12}, {4040,10,63,8}, {4077,-36,41,10},
	{4106,-61,34,10}, {4137,-76,-8,9}, {4171,-36,61,7}, {4208,-34,47,8},
	// Wind-scoured blocks above the last landing.
	{4881,-71,45,6}, {4913,-44,74,8}, {4947,12,60,8}, {4983,-39,38,7},
	{5012,-110,-8,10}, {5041,-45,52,7}, {5079,-48,24,9}, {5109,-33,68,6},
	{5136,8,44,8}, {5175,-67,32,9}, {5206,-49,55,7},
	// Short flakes across the crown, then a final open crack.
	{5479,-38,76,7}, {5514,-96,-9,10}, {5548,-46,45,6}, {5577,-27,62,8},
	{5613,11,45,9}, {5642,-49,36,7}, {5674,-72,-10,8}, {5712,-35,106,10},
	{5741,10,46,7}, {5778,-48,33,7}
};

void UpperJoints(TArray<float>& Joints, EClimbLevel Level, float Start, float End, FRandomStream& Random)
{
	Joints.Reset();
	Joints.Add(Start);
	auto FillTo = [&](float Target)
	{
		while (Target - Joints.Last() > 69.f)
			Joints.Add(Joints.Last() + Random.FRandRange(28.f, 41.f));
		if (Target - Joints.Last() > 48.f) Joints.Add(.5f * (Joints.Last() + Target));
		Joints.Add(Target);
	};
	if (Level == EClimbLevel::Hallinden)
	{
		for (const FEdge& Edge : Crossings)
			if (Edge.Z > Start && Edge.Z < End) FillTo(Edge.Z);
	}
	if (Level == EClimbLevel::Haller && Start < Haller::TorBelay && End > Haller::TorBelay)
		FillTo(Haller::TorBelay);
	FillTo(End);
}

FJoint HighJoint(float Y, float Z, float Exposed, float Dip, float Bank)
{
	// Broad exfoliating sheets in the lower corner, staggered blocks
	// across the middle, sparse seams on the weathered headwall.
	const float Angle = Z < 2500.f ? -.20f : Z < 4500.f ? .31f : -.09f;
	const float Wave = Noise(Y * .0024f, Z * .0032f);
	const float Drift = FMath::Clamp(Angle * Y, -46.f, 46.f) * Wave;
	const float Rough = Z < 2500.f ? .26f : Z < 4500.f ? .13f : .32f;
	const float Split = FMath::SmoothStep(Rough + .08f, Rough + .23f, Bank);
	const float Roof = FMath::SmoothStep(.33f, .52f, -Bank - Wave * .21f);
	const float Seam = FMath::SmoothStep(Rough, Rough + .13f, Bank);
	const float Offset = FMath::Clamp(Dip + Drift, -10.f, 10.f);
	FJoint Joint{Z + Offset, Exposed * (5.f * Seam + 8.f * Split), Exposed * Roof * 11.f, Exposed * Split};
	if (FMath::Abs(Y) > 160.f) return Joint;
	const int32 I = Algo::LowerBoundBy(Crossings, Z, &FEdge::Z);
	if (I < UE_ARRAY_COUNT(Crossings) && Crossings[I].Z == Z)
	{
		const auto& Edge = Crossings[I];
		const float Cover = Span(Y, Edge.Left, Edge.Right, 18);
		const float Tilt = FMath::Clamp(Angle * Y * .45f, -7.f, 7.f);
		Joint.Z = FMath::Lerp(Joint.Z, Z + Tilt + .2f * Dip, Cover);
		Joint.Shelf = FMath::Lerp(Joint.Shelf, Exposed * Edge.Depth, Cover);
		Joint.Split *= 1.f - Cover;
		Joint.Roof *= 1.f - Cover;
	}
	return Joint;
}

float HallindenHeight(const FColumn& Column, float Z)
{
	const float Foot = Hallinden::Foot(Column.Y);
	float H = Foot + (Z < Height ? Z * Column.Top / Height :
		FMath::Lerp(Column.Top, Column.Rim - Foot, (Z - Height) / (Hallinden::HighPoint - Height)));
	// Ease the local joint onto the stance over several adjacent beds.
	const auto* Stance = Hallinden::ShelfAt(Column.Crack->Y);
	if (Stance && FMath::Abs(Z - Stance->Bed) < 154.f)
	{
		const float Break = Foot + FMath::Lerp(Column.Top, Column.Rim - Foot, (Stance->Bed - Height) / (Hallinden::HighPoint - Height));
		H += (Stance->Z - Break) * Span(Z, Stance->Bed, Stance->Bed, 154.f)
			* Span(Column.Y - Stance->Y, -230.f, 230.f, 114.f);
	}
	return H;
}

// On the open slabs the sampling strips spread metres apart. Do not
// stretch a hand-sized notch on one column into a long horizontal rail.
// The low traverse has its own dense columns across the whole rib.
float OpenSlab(const FColumn& Column, float Z)
{
	return FMath::SmoothStep(62.f, 141.f, FMath::Abs(Column.Y - Column.Crack->Y)) *
		FMath::Max(FMath::SmoothStep(520.f, 720.f, FMath::Abs(Column.Y)), FMath::SmoothStep(975.f, 1210.f, Z));
}

// Where a through-joint closes behind a block, expose the horizontal
// edges on that block. Keep the two banks level near the seam so the
// bearing area is wide enough for a real set of fingertips.
void TransferEdges(FJoint& Joint, const FColumn& Column, float Z, float Exposed, int32 Layer)
{
	const FClimbCrack& Slot = *Column.Crack;
	const float Across = Column.Y - Slot.Y;
	if (!Slot.bSurveyRelief) return;
	const float H = HallindenHeight(Column, Z);
	const bool bPair = Slot.Y == Hallinden::Ettan || Slot.Y == Hallinden::Twin;
	const bool bCrux = bPair && H - Slot.BaseZ >= Hallinden::CruxBottom - 50.f &&
		H - Slot.BaseZ <= Hallinden::CruxTop + 50.f;
	const bool bFacet = (Slot.Y == Hallinden::Prismaster && H > 2160.f) ||
		(bPair && H - Slot.BaseZ > 1270.f && !bCrux);
	if (bFacet)
	{
		// On the flanks, individual beds end against oblique fractures.
		// Leave the long, clean faces of the larger blocks between them.
		const float Ridge = Noise(Column.Y * .012f - Z * .0049f, Z * .0083f);
		const float Break = FMath::SmoothStep(.04f, .34f, Ridge);
		Joint.Shelf *= .14f + .86f * Break;
		Joint.Split *= Break;
		Joint.Roof *= .14f + .86f * Break;
	}
	// Reserve the inner bank for small chips. Smooth granite separates
	// the cross breaks on the wider slabs, where the survey columns
	// spread to several times their spacing along the main seam.
	const float Slab = FMath::SmoothStep(23.f, 63.f, FMath::Abs(Across));
	Joint.Shelf *= 1.f - .92f * Slab;
	Joint.Roof *= 1.f - .93f * Slab;
	Joint.Split *= 1.f - Slab;
	if (FMath::Abs(Across) > 68.f) return;
	const bool bBridge = Slot.Exposure(H) < .99f || !Slot.IsOpen(H - 58.f) || !Slot.IsOpen(H + 58.f);
	const FVector2D Opening = Slot.Section(Slot.MouthX(H) + 1.5, H);
	const double Width = Opening.Y - Opening.X;
	if (!bBridge && Width >= 3.9 && Width < 8.65) return;
	// On Tvåan keep the aids for crossing an offwidth on the block
	// between the cracks. Leave the outer lip to the natural bedding.
	if (!bBridge && Width > 10.5 && ((Slot.Y == Hallinden::Ettan && Across < 0.f) ||
		(Slot.Y == Hallinden::Twin && Across > 0.f))) return;
	// Taper each end of a bridge back into its own bank. Otherwise the
	// thin extremities of a succession of shelves line up in a saw edge.
	const float Break = Noise(.023f * Across, .0087f * Z + Slot.Y);
	const float Slant = Noise(.0037f * Slot.Y + .015f * Z, 2.27f);
	const float Fracture = Noise(.053f * Across + .0091f * Z, .59f * Layer);
	const float Reach = (((Layer & 1) != 0) == (Across > 0.f) ? 43.f : 26.f) + 16.f * Break;
	float Cover = Span(FMath::Abs(Across), 7.f, Reach, 18.f + 8.f * Slant);
	if (bFacet)
	{
		// A thin, open finger crack needs only isolated lips. At each
		// interruption preserve purchase next to the mouth but carry the
		// fracture farther across just one bank. On the wide bays that
		// bank is the chockstone between the two openings.
		const float Side = FMath::Sign(Across);
		const float Fault = Noise(.0187f * Z, .003f * Slot.Y);
		const float LongBank = Width > 8.65 && bPair ? (Slot.Y == Hallinden::Ettan ? 1.f : -1.f)
			: Fault < 0.f ? -1.f : 1.f;
		const float Inside = bBridge || Width < 2.05 ? 13.f : 4.f;
		const float Extent = Side == LongBank ? 35.f + 24.f * Slant : Inside;
		Cover *= 1.f - FMath::SmoothStep(Extent, Extent + 11.f, FMath::Abs(Across));
		if (!bBridge && Width >= 2.05 && Width < 8.65)
			Cover *= FMath::SmoothStep(.09f, .31f, Fracture + .36f * Break);
	}
	const float Angle = bCrux ? -.047f : .31f * Slant - .039f;
	Joint.Z = FMath::Lerp(Joint.Z, Z + Angle * Across + 2.6f * Break, Cover);
	const float DepthCm = bCrux ? 4.7f : 7.7f + 2.4f * Fracture + 1.4f * Slant;
	if (bCrux) Joint.Shelf *= 1.f - Cover;
	Joint.Shelf = FMath::Max(Joint.Shelf, Cover * Exposed * (DepthCm + .7f * Noise(Z * .01f, Slot.Y)));
	Joint.Roof *= 1.f - Cover;
	Joint.Split *= 1.f - Cover;
}

// At the ends of the seams on Raven's Edge, an overlapping plate
// covers the back of the old split. Its edges weather out farther on
// one bank than on the other. The central prow stays continuous.
static void RavenOverlap(FJoint& Joint, const FColumn& Column, float Bed)
{
	const auto& Seam = *Column.Crack;
	if (Seam.Profile == FClimbCrack::EProfile::Branch || Seam.Openings.Num() < 2) return;
	const float Across = Column.Y - Seam.Y;
	if (FMath::Abs(Across) > 85.f) return;
	const float Z = Bed < Height ? Bed * Column.Top / Height : Column.Top + Bed - Height;
	for (int32 I = 1; I < Seam.Openings.Num(); ++I)
	{
		const float Base = Seam.Openings[I - 1].Finish;
		const float Extent = Span(Z, Base, Seam.Openings[I].Start, 45.f);
		if (!Extent) continue;
		const float Grain = Noise(.023f * Across, .015f * Bed);
		const float Slant = Noise(.009f * Seam.Y, .027f * Bed);
		const float Bank = Across * FMath::Sign(Slant);
		const float Cover = Extent * Span(Bank, -30.f + 10.f * Grain, 57.f + 12.f * Grain, 16.f) *
			FMath::SmoothStep(4.f, 15.f, FMath::Abs(Across));
		const float Thickness = Seam.Profile == FClimbCrack::EProfile::Fingers ? 4.7f : 7.3f;
		Joint.Shelf = FMath::Max(Joint.Shelf, Cover * (Thickness + 2.4f * Grain));
		Joint.Roof *= 1.f - Cover;
	}
}

FJoint JointAt(const FColumn& Column, int32 Layer, EClimbLevel Level, TConstArrayView<float> Joints)
{
	const float Y = Column.Y;
	const float Z = Joints[Layer];
	const bool bBoundary = Layer == 0 || Layer == Joints.Num() - 1;
	if (Level == EClimbLevel::BirchSlab) return BirchSlab::Joint(Column, Z, Layer);
	if (Level == EClimbLevel::Greggered) return Greggered::Joint(Column, Joints, Layer);
	if (Level == EClimbLevel::IndianCreek) return IndianCreek::Joint(Column, Joints, Layer);
	if (Level == EClimbLevel::Haller) return Haller::Joint(Column, Joints, Layer);
	if (bBoundary) return {Z, 0, 0, 0};
	float Exposed = FMath::SmoothStep(3.f, 17.f, FMath::Abs(Y - Column.Crack->Y));
	if (Level == EClimbLevel::Hallinden) Exposed *= 1.f - OpenSlab(Column, Z);
	if (IsElCap(Level)) return ElCap::Joint(Level, Y, Z, Exposed, Joints[0], Joints.Last());
	if (Z > Height)
	{
		// Fractures run diagonally across several beds. The offsets are
		// bounded so two neighbouring joints can never trade places.
		const float Dip = 12.f * Noise(.006f * Y, .0027f * Z) + 2.8f * Noise(.035f * Y, .061f * Z);
		const float Bank = Noise(.008f * Y + .004f * Z, .043f * Z + int32(Level));
		if (Level == EClimbLevel::Hallinden)
		{
			FJoint Joint = HighJoint(Y, Z, Exposed, Dip, Bank);
			// A crack that already takes jams only has occasional broken
			// edges at its sides. Feather them into the sheet before adding
			// the bearing edges needed to cross a closed or widened seam.
			const auto* Stance = Hallinden::ShelfAt(Column.Crack->Y);
			if (Stance)
			{
				const float Patch = FMath::SmoothStep(-.09f, .29f, Noise(Y * .006f, Z * .0067f));
				Joint.Shelf *= .08f + .62f * Patch;
				Joint.Roof *= .44f * Patch;
				Joint.Split *= .35f * Patch;
			}
			TransferEdges(Joint, Column, Z, Exposed, Layer);
			Hallinden::CrossJoints(Joint, *Column.Crack, Y, Z, Z - Joints[Layer-1], Joints[Layer+1] - Z);
			// Ease the whole joint out behind the anchor. Cutting the
			// shelf depth alone would leave overlapping rows in the panel.
			if (Stance && Z > Stance->Bed)
			{
				const float Panel = Span(Y - Stance->Y, -92.f, 92.f, 63.f) * Span(Z - Stance->Bed, 2.f, 193.f, 55.f);
				Joint.Shelf *= 1.f - Panel;
				Joint.Split *= 1.f - Panel;
				Joint.Roof *= 1.f - Panel;
			}
			// Use the tread itself for the bearing surface, then break
			// its outer ends into the irregular joints on either side.
			if (Stance && Z == Stance->Bed)
			{
				const float D = Y - Column.Crack->Y;
				const float Ledge = Span(D, -230.f, 284.f, 86.f);
				const float Wing = FMath::SmoothStep(94.f, 230.f, FMath::Abs(D));
				// Keep the tread rows in order through the taper. Dipping a
				// single row across the setback folds it back through its neighbour.
				Joint.Z = FMath::Lerp(Joint.Z, Z, Ledge);
				Joint.Shelf = FMath::Lerp(Joint.Shelf, 1.f + Wing * (D < 0.f ? 30.f : 44.f), Ledge);
				Joint.Split *= 1.f - Ledge;
				Joint.Roof *= 1.f - Ledge;
			}
			return Joint;
		}
		const float Split = FMath::SmoothStep(.33f, .52f, Bank);
		const float Roof = FMath::SmoothStep(.32f, .54f, -Bank);
		const float Flake = Span((Layer % 2 ? Y : -Y), 16, 56, 20) * (Layer % 3 ? .85f : 0.f);
		const float Shelf = 6.f * FMath::Max(Flake, FMath::SmoothStep(.06f, .29f, Bank)) + 6.f * Split;
		FJoint Joint{Z + FMath::Clamp(Dip, -9.f, 9.f), Exposed * Shelf * (1.f - Roof),
			Exposed * Roof * 9.f, Exposed * Split};
		// Split Feather widens past fist size above the bulge. Broken
		// shelves flank the opening without filling in the cam seats.
		if (Column.Crack->Profile == FClimbCrack::EProfile::Flare && Z < 1300.f)
		{
			const float Local = Y - Column.Crack->Y;
			const float Reach = Span((Layer & 1) ? Local : -Local, 14, 46, 17);
			Joint.Shelf = FMath::Max(Joint.Shelf, Reach * Exposed * (6.f + Bank));
		}
		if (Level == EClimbLevel::RavensEdge)
		{
			// Cut across the entire sheet at the top and bottom of the
			// capstones. The nearest grid row continues into the next bank.
			struct FJointEnd { float Root; Bohus::FBreak Cut; };
			static constexpr FJointEnd Cuts[] = {
				{-668,{1101,-188,.08f,2.1f}}, {-318,{1231,-95,-.14f,3.8f}},
				{0,{1394,228,-.10f,1.9f}}, {154,{1492,-156,.02f,1.2f}}, {502,{1577,112,.07f,2.7f}}
			};
			for (const auto& End : Cuts)
				Bohus::CrossCut(Joint, MakeConstArrayView(&End.Cut, 1), Y - End.Root, Z, Z,
					Z - Joints[Layer-1], Joints[Layer+1] - Z, 1.f);
			RavenOverlap(Joint, Column, Z);
		}
		return Joint;
	}

	// Cross joints change dip and terminate against different upright blocks.
	// Carry the dip into adjacent rows so the intervening rock never folds.
	const float East = FMath::Clamp(.21f * (Y - 113.f), -43.f, 51.f);
	const float West = FMath::Clamp(-.32f * (Y + 347.f), -52.f, 44.f);
	const float Crown = FMath::Clamp(.27f * (Y - 520.f), -56.f, 49.f);
	const float Dip = East * Span(Z, 285, 303, 107) + West * Span(Z, 531, 555, 90)
		+ Crown * Span(Z, 812, 851, 104);
	const float Weather = Noise(.016f * Y, .041f * Z + 7.f * int32(Level));
	const float Drift = FMath::Clamp(.053f * Y, -9.f, 9.f) * Noise(.01f * Z, 8.27f);
	const float H = Z + Dip + Drift + 4.1f * Weather + 1.33f * Noise(Y * .097f, Z + .31f);

	const float Fresh = Noise(.012f * Y + .021f * Z, .113f * Z + 14.4f + 3.f * int32(Level));
	float Shelf = 4.7f * FMath::SmoothStep(.28f, .56f, Fresh + .24f * Weather);
	float Split = 0.f;
	float Roof = 0.f;
	if (Level == EClimbLevel::RavensEdge)
	{
		// Most of the rib is bare. Recesses under the lower bands of wide
		// jams and ledges at the reversals provide alternative handoffs.
		Shelf *= .68f;
		// Updraft starts by rocking from a fractured plate on the left
		// to its right bank and back. The top lip gives a stance to clip
		// before moving into the hand crack above the first draw.
		if (Z == 136) Shelf = FMath::Max(Shelf, (6.2f - 2.4f * Weather) * Span(Y, -364, -333, 19));
		if (Z == 162) Shelf = FMath::Max(Shelf, (8.5f + 2.8f * Fresh) * Span(Y, -304, -276, 16));
		if (Z == 200) Shelf = FMath::Max(Shelf, (8.f + 2.f * Weather) * Span(Y, -358, -332, 22));
		if (Z == 200 || Z == 516) Roof = Span(Y, -83, 72, 32);
		if (Z == 357) Split = Span(Y, -224, 46, 26);
		if (Z == 707) Split = Span(Y, -266, 121, 31);
		if (Z == 456 || Z == 861) Shelf = FMath::Max(Shelf, 6.f * Span(Y, -41, 186, 36));
		if (Z == 584 || Z == 931) Roof = Span(Y, 119, 314, 42);
		if (Z == 234) Split = Span(Y, -793, -483, 23);
		if (Z == 299) Split = Span(Y, 147, 394, 17);
		if (Z == 411) Split = Span(Y, -517, -301, 28);
		if (Z == 435) Split = Span(Y, -750, -518, 23);
		if (Z == 480) Split = Span(Y, 321, 513, 25);
		if (Z == 552) Split = Span(Y, -387, -164, 23);
		if (Z == 658) Split = Span(Y, -641, -269, 19);
		if (Z == 795) Split = Span(Y, 144, 322, 20);
		if (Z == 827) Split = Span(Y, -812, -643, 35);
		// Needlepoint's transverse crack pinches out at the blank
		// right bank. Leave space below the bolt for a hanging draw.
		if (Z == 892) Split = FMath::Max(Span(Y, 392, 478, 19), Span(Y, 591, 743, 31));
		if (Z == 931) Split = Span(Y, -366, -161, 17);
		if (Z == 480 || Z == 736)
			Shelf = FMath::Max(Shelf, (4.7f + 2.4f * Fresh) * Span(Y, 417, 541, 24));
	}
	else switch (int32(Z))
	{
	// Broad, offset plates. Recess the crack behind the lower lip.
	case 299: Split = Span(Y, -97, 865, 82); break;
	case 552: Split = Span(Y, -1029, -190, 104); break;
	case 827: Split = Span(Y, 352, 1160, 90); break;
	case 200: Split = FMath::Max(Span(Y, -747, -398, 45), Span(Y, -123, -24, 16)); break;
	case 736: Split = Span(Y, -639, -429, 64); break;
	// Broken edges across the lower, middle and upper face.
	case 707:
		Roof = Span(Y, 569, 753, 39);
		Shelf = FMath::Max3(Shelf, 4.f * Span(Y, 173, 268, 22), 8.f * Span(Y, 322, 447, 29));
		break;
	case 681:
		Shelf = FMath::Max(Shelf, 8.f * Span(Y, -444, -344, 28));
		[[fallthrough]];
	case 136: case 435:
		Shelf = FMath::Max(Shelf, 3.6f + 2.6f * Weather);
		break;
	case 456:
		Shelf = FMath::Max(Shelf, 5.f * Span(Y, -420, -312, 44));
		[[fallthrough]];
	case 162: case 658:
		Shelf = FMath::Max(Shelf, 4.6f * FMath::SmoothStep(-.16f, .23f, Fresh));
		break;
	// Discontinuous undercuts on the underside of individual blocks.
	case 107: Roof = Span(Y, 241, 321, 29); break;
	case 234: Roof = Span(Y, -143, -78, 20); break;
	case 265: Roof = Span(Y, -504, -378, 39); break;
	case 357: Roof = Span(Y, 61, 93, 17); break;
	case 411: Roof = Span(Y, 415, 479, 23); break;
	case 480:
		Roof = Span(Y, -242, -135, 14);
		Shelf = FMath::Max(Shelf, 6.f * Span(Y, -479, -405, 20));
		break;
	case 516: Roof = Span(Y, 223, 284, 28); break;
	case 611: Roof = Span(Y, -93, -20, 33); break;
	case 770: Roof = Span(Y, 42, 89, 15); break;
	case 861: Roof = Span(Y, -412, -306, 30); break;
	case 931: Roof = Span(Y, 294, 338, 21); break;
	}

	// The outer blocks have much larger features and fewer small breaks.
	Shelf *= 1.f - FMath::SmoothStep(465.f, 578.f, FMath::Abs(Y));
	const float Start = Z == 136 ? Span(Y, -39, -23, 18) : Z == 162 ? Span(Y, 22, 43, 16) : 0.f;
	Shelf = FMath::Lerp(Shelf, 6.05f, Start);
	// Some plates open into deeper hand-sized pods along the same joint.
	float Widen = Split * (Z == 200 ? Span(Y, -84, -56, 14) : Span(Y, -72, -36, 16));
	if (Level == EClimbLevel::RavensEdge)
		Widen = FMath::Max(Widen, Split * FMath::SmoothStep(-.2f, .43f, Weather + .46f * Fresh));
	Shelf = FMath::Max(Shelf, Split * (11.f + 4.f * Weather) + Widen * 6.f);
	FJoint Joint{FMath::Lerp(H, Z, Start), Exposed * Shelf * (1.f - Roof),
		Exposed * Roof * (8.5f + 2.f * Weather), Split * Exposed, Widen * 2.28f};
	if (Level == EClimbLevel::RavensEdge) RavenOverlap(Joint, Column, Z);
	if (Level == EClimbLevel::Hallinden)
	{
		TransferEdges(Joint, Column, Z, Exposed, Layer);
		Hallinden::CrossJoints(Joint, *Column.Crack, Y, Z, Z - Joints[Layer-1], Joints[Layer+1] - Z);
	}
	return Joint;
}

// Shear whole panels along with the inclined openings. Attenuate the
// displacement only between seams, never across the inside of a jam.
FVector2D Shear(float Y, float Z, EClimbLevel Level)
{
	auto Displacement = [Z](const FClimbCrack& Joint)
	{
		const FVector Mouth = Joint.Point(Z);
		const auto* Stance = Hallinden::ShelfAt(Joint.Y);
		const float Local = Stance ? Stance->Apron(Z) : 0.f;
		return FVector2D(Mouth.X - Joint.X - Local, Mouth.Y - Joint.Y);
	};
	const auto Joints = FClimbCrack::All(Level);
	for (int32 I = 1; I < Joints.Num(); ++I)
	{
		const auto& A = Joints[I - 1];
		const auto& B = Joints[I];
		if (Y < A.Y || Y > B.Y) continue;
		// Moving corners on Prize Master and Foxtrot Tutor converge high
		// up the face. Keep the two banks of each crack incompressible.
		const float Pin = Level == EClimbLevel::Hallinden && B.Y - A.Y > 260.f ? 34.f : 0.f;
		// Keep the lesson's reach measured from the crack even where
		// the adjacent flake sweeps inwards across the same panel.
		const float LeftBank = Level == EClimbLevel::BirchTutorial &&
			A.Profile == FClimbCrack::EProfile::Practice && A.Y < 0.f ? 30.f : Pin;
		const float T = FMath::Clamp((Y - A.Y - LeftBank) / (B.Y - A.Y - LeftBank - Pin), 0.f, 1.f);
		const FVector2D Left = Displacement(A), Right = Displacement(B);
		// In the first two metres the starting slab stays flush with its crack.
		const float Foot = Span(Y, -60, 60, 41) * (1.f - FMath::SmoothStep(234.f, 318.f, Z));
		FVector2D Shift = FMath::Lerp(Left, Right, T);
		if (Level == EClimbLevel::Hallinden && (A.Y == 0.f || B.Y == 0.f))
		{
			// Confine the step to the level centre; the outer seams run past it.
			const double Centre = A.Y == 0.f ? Left.X : Right.X;
			const double Outer = A.Y == 0.f ? Right.X : Left.X;
			const float Skew = 4.f * Noise(Z * .0027f, 4.7f);
			const double Across = FMath::Lerp(Outer, Centre, Span(Y, -79 + Skew, 79 + Skew, 27));
			// Between stances the wall opens into a broad plane or a corner.
			// Avoid extruding the footprint of each stance up the whole pitch.
			float Step = 0.f;
			for (float Lip : ClimbLedges::Heights)
				Step = FMath::Max(Step, Span(Z, Lip - 33, Lip + 42, 155));
			const double Slab = FMath::Lerp(Shift.X, Centre, Span(Y, -28, 29, 65));
			Shift.X = FMath::Lerp(Shift.X, FMath::Lerp(Slab, Across, Step), FMath::SmoothStep(840.f, 985.f, Z));
		}
		if (Foot <= 0.f) return Shift;
		return FMath::Lerp(Shift, Y < 0.f ? Right : Left, Foot);
	}
	const auto& Edge = Y < 0.f ? Joints[0] : Joints.Last();
	const float Across = Level == EClimbLevel::Hallinden ? Hallinden::Margin(Edge.Y) : 245.f;
	return Displacement(Edge) * (1.f - FMath::SmoothStep(0.f, Across, FMath::Abs(Y - Edge.Y)));
}

// A second family of oblique breaks cuts across the principal cracks.
// Each has a narrow shadowed root and a displaced plate on one side.
// The throw feathers out across that plate and terminates at the next joint.
struct FFracture
{
	float StartY, StartZ, EndY, EndZ, Throw;
};

void FractureRock(float Y, float Z, float Weather, float& Relief, float& Shade)
{
	constexpr FFracture Breaks[] = {
		{-1630, 60, -1162, 915, 71}, {-1352, 0, -1310, 610, -52},
		{-1208, 159, -999, 579, -36}, {-1207, 507, -874, 799, 36},
		{-956, 407, -891, 1040, -82}, {-862, -40, -741, 640, 52},
		{-924, 534, -650, 761, -48}, {-826, 956, -618, 712, 48},
		{-663, 13, -602, 520, -42}, {-581, 435, -459, 1031, 25},
		{-529, 204, -333, 479, -12}, {-489, -58, -413, 234, 11},
		{-429, 570, -355, 918, -11}, {-403, 796, -278, 1019, 15},
		{-382, 517, -260, 774, 19}, {-241, 252, -166, 612, 12},
		{-231, 357, -12, 949, -14}, {-184, 555, -39, 753, 7},
		{-200, 190, -27, 269, 9}, {-123, 14, -52, 200, -9},
		{3, 293, 113, 442, 6}, {4, 475, 74, 769, 6},
		{21, 672, 188, 883, -8}, {86, -15, 151, 338, -11},
		{117, 656, 160, 978, 12}, {228, 683, 278, 1060, -17},
		{278, 823, 461, 1026, 14}, {292, 626, 456, 134, 11},
		{345, 412, 479, 665, -14}, {472, 244, 548, 620, 12},
		{537, 519, 709, 867, -34}, {583, 135, 724, 555, 22},
		{663, -93, 762, 349, -29}, {635, 771, 716, 1064, 16},
		{773, 91, 938, 664, -64}, {822, 601, 1143, 790, 36},
		{970, 215, 1086, 1037, 68}, {1121, 920, 1172, 124, -38},
		{1205, 147, 1512, 790, 75}, {1340, 562, 1581, 932, -52}
	};
	for (const FFracture& F : Breaks)
	{
		if (Y < F.StartY - 140 || Y > F.EndY + 140) continue;
		const float T = (Z - F.StartZ) / (F.EndZ - F.StartZ);
		if (T <= 0.f || T >= 1.f) continue;
		const float D = Y - FMath::Lerp(F.StartY, F.EndY, T) + 4.7f * Weather;
		if (FMath::Abs(D) > 140.f) continue;
		const float Cut = Span(T, .14f, .8f, .14f);
		const float Size = FMath::Abs(F.Throw);
		const float Width = 2.8f + Size * .13f;
		const float Crease = 1.f - FMath::SmoothStep(0.f, 1.9f * Width, FMath::Abs(D));
		const float Plate = FMath::SmoothStep(-Width, Width, D) * (1.f - FMath::SmoothStep(0.f, 140.f, D));
		Relief += Cut * (Crease * (.42f * Size + 2.1f) - Plate * F.Throw);
		Shade *= 1.f - Cut * (.71f * Crease + .079f * Plate);
	}
}

// On Raven's Edge the projecting cheek of one block is often the
// return into the next corner. Lay out the planes in sheet coordinates
// so the two sides follow the same lateral drift as the jam slot.
static void RavenPlates(float Y, float Z, float Weather, float& Relief, float& Shade, FLinearColor& Tint)
{
	// West buttress, the flake between Split Feather and Updraft and
	// the pair of corner blocks above Updraft's first draw.
	static constexpr Bohus::FSlab West[] = {
		{38,236,16,-202,.28f,.22f,46}, {184,451,4,211,-.17f,-.04f,48},
		{254,436,8,-168,-.36f,.25f,-36}, {404,671,29,206,.22f,.13f,-42},
		{436,834,1,-182,.12f,-.17f,51}, {665,875,-6,247,-.22f,-.23f,55},
		{1045,1319,3,-197,-.03f,.25f,-37}, {1092,1459,11,245,.25f,-.07f,64},
		{1362,1630,5,-228,-.21f,-.36f,49}
	};
	static constexpr Bohus::FSlab Corner[] = {
		{292,408,9,-143,.08f,-.32f,26}, {314,529,7,152,-.17f,.22f,-31},
		{407,664,2,-118,-.18f,-.06f,38}, {572,712,23,155,.12f,-.21f,33},
		{726,935,1,122,.14f,-.19f,-36}, {931,1298,0,131,-.07f,.13f,41},
		{873,1248,12,-187,.18f,-.27f,49}, {1263,1569,3,-141,-.09f,.14f,-41}
	};
	// Broad hanging prow with an inclined seam along its heel. The
	// opposing side of the recess is the narrow stack under Pinion.
	static constexpr Bohus::FSlab Prow[] = {
		{214,352,3,-179,.24f,.06f,33}, {300,513,10,153,-.18f,.18f,46},
		{361,673,-10,-166,.03f,.16f,51}, {526,867,9,142,.17f,-.27f,-33},
		{739,1167,21,-185,-.19f,.14f,-39}, {943,1408,7,175,-.06f,-.10f,55},
		{1213,1512,-11,-222,-.21f,.14f,47}, {1432,1625,5,159,.14f,-.12f,34}
	};
	static constexpr Bohus::FSlab Wedges[] = {
		{64,321,4,161,-.15f,-.24f,35}, {301,574,4,178,.21f,.21f,51},
		{582,801,9,197,-.18f,-.03f,47}, {811,937,32,175,.32f,-.07f,-25},
		{948,1348,4,183,.12f,-.18f,39}, {1378,1543,-3,247,-.18f,.24f,57}
	};
	static constexpr Bohus::FSlab Needle[] = {
		{83,494,1,197,.21f,-.13f,-43}, {214,449,7,-158,-.23f,.16f,29},
		{498,722,-7,-142,.13f,.24f,-28}, {486,769,11,257,-.13f,.26f,68},
		{949,1233,13,306,.21f,-.21f,-60}, {1034,1267,37,-153,.25f,-.15f,35},
		{1286,1606,-8,201,-.16f,-.09f,57}
	};
	// A smooth stretch of water-worn granite between successive splits
	// makes the lower lip and the shadowed back of each break legible.
	Relief *= .35f;
	if (Y < -348.f) Bohus::Outcrops(West, Y + 668.f, Z, Weather, Relief, Shade);
	if (Y > -580.f && Y < -90.f) Bohus::Outcrops(Corner, Y + 318.f, Z, Weather, Relief, Shade);
	if (Y > -285.f && Y < 257.f) Bohus::Outcrops(Prow, Y, Z, Weather, Relief, Shade);
	if (Y > 66.f && Y < 460.f) Bohus::Outcrops(Wedges, Y - 154.f, Z, Weather, Relief, Shade);
	if (Y > 267.f) Bohus::Outcrops(Needle, Y - 502.f, Z, Weather, Relief, Shade);
	const float Damp = FMath::SmoothStep(-8.f, 35.f, Relief + 11.f * Weather);
	Tint *= FMath::Lerp(FLinearColor(1.33f, 1.06f, .89f), FLinearColor(.74f, .77f, .79f), Damp);
}

// The central tower changes character above each rest.
void SculptHallinden(float Y, float Z, float Weather, float& Relief, float& Shade, FLinearColor& Tint)
{
	const float Veer = 4.f * Weather;
	const float Side = FMath::SmoothStep(44.f, 142.f, FMath::Abs(Y));
	const float Facet = FMath::Clamp(.21f + Side, 0.f, 1.f);
	if (Z < 2500.f)
	{
		// Rust-coloured books lean left under a long, pale quartz intrusion.
		const float Across = Y + .38f * (Z - 1530.f) + Veer;
		const float Sheets = Span(Across, -318, -137, 13) + .62f * Span(Across, 32, 132, 7);
		const float Block = Span(Z - .16f * Y, 1210, 1935, 57);
		Relief += Facet * (-62.f * Sheets * Block + 41.f * Span(Across, 135, 165, 9) * Block);
		const float Arch = Z - 2135.f + .0013f * FMath::Square(Y + 83.f) + Veer;
		Relief -= Facet * 39.f * Span(Arch, 0, 185, 13) * Span(Y, -495, 286, 65);
		const float Line = Span(Across, -31, -23, 7) * Span(Z, 1200, 2100, 92);
		Tint = FMath::Lerp(FLinearColor(1.13f, .94f, .85f), FLinearColor(1.6f, 1.77f, 1.92f), Line);
		Shade *= 1.f - .63f * Span(Arch, -8, 0, 10) * Span(Y, -495, 286, 65);
	}
	else if (Z < 4500.f)
	{
		// Smooth grey shield cut by a left-facing corner, stepping up
		// into a dark, blocky roof on the opposite side.
		const float Ramp = Z - .54f * Y + Veer;
		const float Edge = Y - .23f * (Z - 3240.f) + Veer;
		const float Shield = Span(Ramp, 2770, 3495, 94) * Span(Edge, -326, 239, 34);
		const float Overhang = Span(Z + .21f * Y + Veer, 3978, 4210, 22) * Span(Y, -187, 458, 59);
		Relief = FMath::Lerp(Relief, .18f * Relief - 36.f * Facet, Shield);
		Relief += Facet * (72.f * Span(Edge, -393, -342, 27) * Span(Z, 2800, 3790, 100) - 28.f * Overhang);
		const float Stripes = Span(Ramp, 3250, 3263, 5) + Span(Ramp, 3298, 3303, 3);
		Tint = FMath::Lerp(FLinearColor(.83f, .96f, 1.08f), FLinearColor(1.48f, 1.54f, 1.64f), Stripes * Shield);
		Shade *= 1.f - .35f * Overhang;
	}
	else
	{
		// Sunlit, rounded ribs break into freestanding flakes near the top.
		const float Rib = Y + .14f * (Z - 4800.f) + Veer;
		const float Foot = Span(Z, 4760, 5740, 160);
		const float Plate = Span(Z - .44f * Y + Veer, 5250, 5360, 13) * Span(Y, -410, 266, 44);
		Relief -= Facet * (Foot * (71.f * Span(Rib, 166, 331, 73) + 52.f * Span(Rib, -381, -204, 40)) + 42.f * Plate);
		Tint = FLinearColor(1.16f, 1.13f, 1.f);
	}
}

// Intersect two families of inclined cleavage planes. A thin dark cut on
// the low side and a projecting tooth on the high side keep the relief
// angular at hand scale. Sample in rock coordinates, including on shelves.
float Cleavage(float Y, float Z, float Grain, float Weather, float& Shade)
{
	const float Slant = Y + .34f * Z + 3.2f * Weather;
	const float Cross = Z - .26f * Y + 1.8f * Grain;
	const float Seam = Noise(.027f * Slant, .011f * Cross) + .16f * Weather;
	const float Edge = Noise(.018f * Y, .053f * Cross) + .13f * Grain;
	const float D = FMath::Min(FMath::Abs(Seam), FMath::Abs(Edge + .22f));
	const float Cut = FMath::Max(0.f, 1.f - D * 13.f);
	const float Plate = FMath::Clamp(Seam * 14.f, 0.f, 1.f) * FMath::Clamp((Edge + .22f) * 11.f, 0.f, 1.f);
	const float Chip = FMath::Abs(Noise(.16f * Slant, .20f * Cross));
	Shade *= (1.f - .32f * Cut) * (1.f + .10f * Plate - .14f * Chip);
	return 1.25f * Cut + 1.35f * Chip - Plate * (2.6f + 1.45f * Weather) + .85f * Grain;
}

// A vertical joint cuts through the front of a sheet and out across its
// upper surface. Mitre the buried part of the slot into that surface. The
// hand still sees the measured cross section at each vertex's true height.
float JointHeight(const FClimbCrack& Crack, float Z, int32 Index)
{
	float Below = Crack.Height - Z;
	if (Crack.Profile == FClimbCrack::EProfile::Mixed)
	{
		for (float Lip : ClimbLedges::Heights)
			if (Z <= Lip) Below = FMath::Min(Below, Lip - Z);
	}
	if (Below >= 42.f || !Crack.IsOpen(Z)) return Z;
	return Z - .63f * Inset[Index] * (1.f - FMath::SmoothStep(0.f, 42.f, Below));
}

// Cross-section of a ledge. Sample the lip finely where fingers can curl
// over it. In blank rock the same rows spread evenly across the slab.
void WallPoint(const FSurface& Mesh, FProcMeshVertex& Vertex, const FColumn& Column, const FJoint& Lower, const FJoint& Upper,
	int32 Step, EClimbLevel Level, float Summit, bool bAboveLip)
{
	const FClimbCrack& Crack = *Column.Crack;
	const float Side = Column.Offset < 0 ? -1.f : 1.f;
	const int32 Index = FMath::Abs(Column.Offset);
	const float BaseY = Column.Y;
	const float Distance = FMath::Abs(BaseY - Crack.Y);
	// Don't pack four rows into a submillimetre lip as a shelf dies
	// away. Keep a little height between each pair on a sloping bank.
	const bool bRoof = Level == EClimbLevel::ElCapitan && FMath::Abs(Lower.Z - ElCap::GreatRoof.Z) < 70.f;
	const float Amount = bRoof ? FMath::SmoothStep(.06f, .85f, Lower.Shelf) : FMath::SmoothStep(.16f, 2.35f, Lower.Shelf);
	const float Fraction = float(Step) / RowsPerBed;
	float Z = FMath::Lerp(Lower.Z, Upper.Z, Fraction);
	float Projection = 0.f;
	float Recess = 0.f;
	const float Nose = .44f * Lower.Shelf + .58f * Lower.Roof;
	if (CragOf(Level) == EClimbLevel::BirchSlab)
		BirchSlab::Section(Column, Lower, Upper, Step, Z, Projection, Recess);
	else if (Step <= 3)
	{
		constexpr float Roll[] = {0, .38f, .52f, .64f};
		constexpr float Undercut[] = {0, .38f, .28f, .19f};
		constexpr float Back[] = {0, .2f, .62f, 1};
		Z = FMath::Lerp(Z, Lower.Z + FMath::Lerp(Roll[Step], Undercut[Step], bRoof ? 1.f : Lower.Split), Amount);
		Projection = Nose - Back[Step] * Lower.Shelf;
		Recess = Amount * Back[Step] * (.39f + .46f * Lower.Split);
	}
	else
	{
		const float T = FMath::Lerp(Fraction, (Step - 3.f) / (RowsPerBed - 3.f), Amount);
		Z = FMath::Lerp(Lower.Z, Upper.Z, T);
		Projection = FMath::Lerp(Nose - Lower.Shelf, .44f * Upper.Shelf, T);
		if (Lower.Split > 0.f)
		{
			const float LipZ = Lower.Z + Lower.Widen + 2.46f;
			const float LipProjection = Nose - 1.9f;
			if (Step <= 5)
			{
				const bool bRoot = Step == 4;
				Z = FMath::Lerp(Z, bRoot ? Lower.Z + Lower.Widen + 2.76f : LipZ, Lower.Split);
				// The outer cam plates bear against the nose of the upper lip.
				Projection = FMath::Lerp(Projection, bRoot ? Nose - (Lower.Shelf + .4f) : LipProjection, Lower.Split);
				Recess = Lower.Split * (bRoot ? .86f : .16f);
			}
			else if (Level == EClimbLevel::Haller && &Crack == &Haller::Survey()[Haller::Minaret])
			{
				// Dinaret's beds are short. Continue from the upper lip so
				// the next row cannot fold back into the starting crack.
				const float Above = float(Step - 5) / (RowsPerBed - 5);
				Z = FMath::Lerp(Z, FMath::Lerp(LipZ, Upper.Z, Above), Lower.Split);
				Projection = FMath::Lerp(Projection, FMath::Lerp(LipProjection, .44f * Upper.Shelf, Above), Lower.Split);
			}
		}
		if (Step >= RowsPerBed - 2 && Upper.Roof > 0.f)
		{
			const float Cut = FMath::SmoothStep(.3f, 3.f, Upper.Roof);
			const bool bBack = Step == RowsPerBed - 2;
			const float Thickness = Level == EClimbLevel::Hallinden && Crack.bSurveyRelief ?
				FMath::Min(4.f + .22f * Upper.Roof, .27f * (Upper.Z - Lower.Z)) :
				FMath::Min(3.8f, .2f * (Upper.Z - Lower.Z));
			Z = FMath::Lerp(Z, Upper.Z - Thickness - (bBack ? 0.f : .24f), Cut);
			Projection = FMath::Lerp(Projection, (bBack ? -.42f : .58f) * Upper.Roof, Cut);
			Recess = bBack ? .67f * Cut : 0.f;
		}
	}

	if (Level == EClimbLevel::Greggered || Level == EClimbLevel::Hallinden ||
		Level == EClimbLevel::Haller || Level == EClimbLevel::RavensEdge)
		SwedishGranite::Bevel(Column, Lower, Upper, Step, Z, Projection, Recess);

	if (Level == EClimbLevel::Greggered)
	{
		Greggered::SetPoint(Mesh, Vertex, Column, Z, Projection, Recess);
		return;
	}

	if (Level == EClimbLevel::IndianCreek)
	{
		if (Step <= 3 && Distance < 142.f &&
			((Lower.Z == IndianCreek::Belays[0] && &Crack == &IndianCreek::Survey()[IndianCreek::Lightning]) ||
			(Lower.Z == IndianCreek::Belays[1] && &Crack == &IndianCreek::Survey()[IndianCreek::Star])))
		{
			constexpr float Rise[] = {0.f, .28f, 1.16f, 2.f};
			Z = Lower.Z + Rise[Step];
		}
		IndianCreek::SetPoint(Mesh, Vertex, Column, Z, Projection, Recess);
		return;
	}

	if (Level == EClimbLevel::Haller)
	{
		// Form the tread and the back of each recess on separate rows.
		if (Step <= 3 && Distance < 142.f &&
			((Lower.Z == Haller::TorBelay && &Crack == &Haller::Survey()[Haller::Tor]) ||
			(Lower.Z == Haller::CanapeBelay && &Crack == &Haller::Survey()[Haller::Canape])))
		{
			constexpr float Rise[] = {0.f, .28f, 1.16f, 2.f};
			Z = Lower.Z + Rise[Step];
		}
		Haller::SetPoint(Mesh, Vertex, Column, Z, Projection, Recess);
		return;
	}

	if (IsElCap(Level))
	{
		ElCap::Rake(BaseY, Lower, Step, Z, Projection);
		// In the sealed panel above the Great Roof, keep the full-width
		// change of seam on two planar rows. Otherwise the column shift
		// stretches the edges of a single flake across the entire traverse.
		if (Level == EClimbLevel::ElCapitan && Upper.Z == ElCap::GreatRoof.Z + 34.f)
		{
			Z = Step < 4 ? FMath::Min(Z, ElCap::GreatRoof.Z + 5.f + Step)
				: ElCap::GreatRoof.Z + (Step * 4.f - 6.f);
			if (Step >= 4 && Step <= 7) Projection = 0.f;
		}
		ElCap::SetPoint(Mesh, Vertex, Level, Column, Z, Projection, Recess, bAboveLip);
		return;
	}

	// At the starts keep the first two holds at the same physical height
	// on every wall. Distribute the height difference above them.
	const float Foot = Level == EClimbLevel::Hallinden ? 0.f : 162.f * Span(BaseY, -61, 55, 60);
	// Tuck the upper buttresses into the surrounding ridge without
	// dragging the joints diagonally down the sides of the tall face.
	const bool bHallinden = Level == EClimbLevel::Hallinden;
	const auto* Stance = bHallinden ? Hallinden::ShelfAt(Crack.Y) : nullptr;
	float WorldZ;
	if (bHallinden)
	{
		WorldZ = HallindenHeight(Column, Z);
		if (Stance && Lower.Z == Stance->Bed && Step <= 3)
		{
			constexpr float Rise[] = {0.f, .28f, 1.16f, 2.f};
			WorldZ = Stance->Z + Rise[Step];
		}
	}
	else if (Z < Height)
		WorldZ = Z <= Foot ? Z : Foot + (Z - Foot) * (Column.Top - Foot) / (Height - Foot);
	else
		WorldZ = Column.Top + (Z - Height) * (1.f - .76f * FMath::SmoothStep(675.f, 1730.f, FMath::Abs(BaseY)));
	// At a ledge the crack has two mouths at the same elevation. Sample
	// the continuation just above it to form the inside corner.
	if (bAboveLip && FMath::Abs(BaseY) < 110.f) WorldZ += .01f;
	if (Index <= MouthColumn)
	{
		WorldZ = JointHeight(Crack, WorldZ, Index);
		const float Open = Crack.Exposure(WorldZ);
		const double X = Crack.MouthX(WorldZ) + Open * Inset[Index];
		const FVector2D Edges = Crack.Section(X, WorldZ);
		const double Y = Index == 0 ? Crack.Point(WorldZ).Y : (Side < 0.f ? Edges.X : Edges.Y);
		const float AO = Index == MouthColumn ? .82f : .038f + .45f * FMath::Square(1.f - Inset[Index] / Depth);
		const FLinearColor Rock = bHallinden ? Hallinden::Granite(Y, WorldZ, .5f) : Granite;
		Mesh.SetPoint(Vertex, {X, Y, WorldZ}, Rock * FMath::Lerp(1.f, AO, Open));
		return;
	}

	FVector2D Shift = Shear(BaseY, WorldZ, Level);
	if (bHallinden && BaseY > Hallinden::Flake && BaseY < Hallinden::Prismaster &&
		Z > Hallinden::HighPoint - 420.f)
	{
		// Near the top, two traces over eleven metres apart at the toe
		// converge to less than a metre. Follow the common exit station
		// across the cap. A deep notch in the skyline must not advance
		// one column several hundred cm farther along the oblique seam.
		const float Exit = Hallinden::HighPoint;
		const float ExitBlend = FMath::SmoothStep(Exit - 420.f, Exit, Z);
		const float Station = WorldZ + (5500.f - Column.Rim) * ExitBlend;
		Shift.Y = Shear(BaseY, Station, Level).Y;
	}
	Level = CragOf(Level);
	float Y = BaseY + float(Shift.Y);
	if (Index < FirstColumn)
	{
		// On the rising side of a surveyed exit the first granite
		// column can already be above the end of the opening. Carry
		// the last mouth width across the bevel so that column stays
		// outside the lip without extending the slot into the summit.
		const float BankZ = !bHallinden && Crack.bSurveyRelief ? FMath::Min(WorldZ, Crack.Height) : WorldZ;
		const FVector2D Edges = Crack.Section(Crack.MouthX(BankZ), BankZ);
		Y += Side * .5f * float(Edges.Y - Edges.X) * (FirstColumn - Index) / (FirstColumn - MouthColumn);
	}

	// Large, angular changes of plane and a few tapering flake edges.
	const float Free = FMath::SmoothStep(0.f, 38.f, Distance);
	const float Slab = bHallinden ? OpenSlab(Column, Z) : 0.f;
	const float Wing = bHallinden ? 1.f - FMath::SmoothStep(138.f, 700.f, Hallinden::Margin(BaseY))
		: FMath::SmoothStep(665.f, 1130.f, FMath::Abs(BaseY));
	const float Core = Span(BaseY, -61, 55, 29) * (1.f - FMath::SmoothStep(240.f, 337.f, Z));
	const float Round = FMath::Square(FMath::SmoothStep(Summit - 121.f, Summit + 40.f, Z));
	const float Block = Noise(Y * .0049f, Z * .0041f + 2.7f * int32(Level));
	const float Grain = Noise(Y * .092f, Z * .105f);
	const float Weather = Noise(Y * .019f, Z * .015f + 8.3f * int32(Level));
	const float Texture = bHallinden && Crack.bSurveyRelief ?
		1.f - .78f * FMath::SmoothStep(13.f, 47.f, Distance) : 1.f;
	const float Rough = Texture * (1.f - .91f * Slab) * (1.14f * Grain + 4.1f * Weather) + 12.8f * Block;
	float Abrasion = 0.f;
	float Shade = 1.f;
	const bool bBirch = Level == EClimbLevel::BirchSlab;
	if (bBirch && FMath::Abs(BaseY) < 805.f)
		BirchSlab::Weather(Column, Z, Y, Weather, Abrasion, Shade);
	else if (Z <= Height) FractureRock(bBirch ? -Y : Y, Z, Weather, Abrasion, Shade);
	else
	{
		// Sharp, broken sides on broad plates, with a dark undercut along the fault.
		const float Fault = Noise(.006f * (Y + .31f * Z), .0023f * Z) + .086f * Weather;
		const float Root = 1.f - FMath::SmoothStep(.008f, .046f, FMath::Abs(Fault));
		const float Plate = FMath::SmoothStep(.008f, .067f, Fault) * (1.f - FMath::SmoothStep(.1f, .52f, Fault));
		Abrasion = (6.f * Root - (14.f + 8.f * Block) * Plate) * FMath::SmoothStep(Height, Height + 55.f, Z);
		Shade *= 1.f - .56f * Root;
	}
	FLinearColor Tint = FLinearColor::White;
	const bool bRaven = Level == EClimbLevel::RavensEdge;
	if (bRaven) RavenPlates(BaseY, Z, Weather, Abrasion, Shade, Tint);
	const float RibY = bHallinden ? Y - Hallinden::HighwayShift(WorldZ) : Y;
	if (bHallinden && Z > Height && FMath::Abs(RibY) < 182.f)
	{
		const float Surface = Abrasion, Light = Shade;
		const float Centre = 1.f - FMath::SmoothStep(94.f, 182.f, FMath::Abs(RibY));
		SculptHallinden(RibY, Z, Weather, Abrasion, Shade, Tint);
		Abrasion = FMath::Lerp(Surface, Abrasion, Centre);
		Shade = FMath::Lerp(Light, Shade, Centre);
		const float Mix = FMath::SmoothStep(0.f, 140.f, FMath::Min3(Z - Height, FMath::Abs(Z - 2500.f), FMath::Abs(Z - 4500.f)));
		Tint = FMath::Lerp(FLinearColor::White, Tint, Mix * Centre);
	}
	if (bHallinden)
	{
		Abrasion *= Texture * (1.f - Slab);
		Hallinden::Plates(RibY, WorldZ, Weather, Abrasion, Shade);
		Hallinden::CornerBlocks(Crack, BaseY, WorldZ - Crack.BaseZ, Weather, Abrasion, Shade, Tint);
		// The traversing edge left of the central rib cuts into a block
		// that otherwise projects beyond arm's reach.
		Abrasion += 23.f * Span(BaseY, -445, -380, 62) * Span(Z, 649, 721, 66);
	}
	const float Flake = Span(Y + .072f * (Z - 220.f), 33, 53, 2) * Span(Z, 197, 250, 32);
	// The secondary slots bound short, offset blocks. Keep their side
	// faces steep and the upper surfaces broken where the joints meet.
	const float BlockEdge = BaseY + .12f * (Z - 283.f) + 3.f * Weather;
	const float Blocks = 12.f * Span(BlockEdge, -504, -429, 9) * Span(Z + .21f * (BaseY + 460.f), 219, 352, 8)
		+ 9.f * Span(BaseY + .21f * (Z - 590.f) - 4.f * Weather, -140, -77, 7) * Span(Z - .11f * BaseY, 554, 647, 6)
		+ 14.f * Span(BaseY - .15f * (Z - 560.f) + 4.f * Weather, 366, 461, 8) * Span(Z + .29f * (BaseY - 356.f), 539, 622, 9);
	const float Relief = ((bRaven ? .57f : 1.f) * Rough + (1.f - .6f * Wing) * Abrasion - (bBirch || bRaven ? 0.f : Blocks)) * (1.f - .98f * Core)
		- 5.4f * Flake + (28.f + 24.f * Block) * Round
		+ Wing * ((bHallinden ? 19.f : 73.f) * Block + 12.f * Weather - 117.f * FMath::Square(1.f - FMath::Min(1.f, Z / Height)));
	float Landing = Span(BaseY, -26, 26, 63) * FMath::SmoothStep(Summit - 125.f, Summit, Z);
	if (Level == EClimbLevel::Hallinden)
	{
		if (Crack.bSurveyRelief)
			Landing = Span(Distance, 0.f, 25.f, 24.f) * FMath::SmoothStep(Summit - 125.f, Summit, Z);
		for (float Lip : ClimbLedges::Heights)
			Landing = FMath::Max(Landing, Span(BaseY, -84, 84, 25) * (1.f - FMath::SmoothStep(0.f, 90.f, FMath::Abs(Z - Lip))));
	}
	// Feather chips into the cross joints, preserving the bearing surface
	// of each edge as well as the measured slots and starting jugs.
	const float Starter = Span(Y, -41, -21, 8) * Span(Z, 130, 141, 9)
		+ Span(Y, 20, 45, 8) * Span(Z, 156, 167, 9);
	const float Sidepull = Span(Y + .072f * (Z - 220.f), 26, 63, 10) * Span(Z, 192, 255, 20);
	const float Bearing = FMath::Max(Amount * (1.f - FMath::SmoothStep(.3f, .6f, Fraction)),
		FMath::SmoothStep(.06f, .85f, Upper.Shelf) * FMath::SmoothStep(.6f, 1.f, Fraction));
	const float Flaking = (bBirch ? .48f * Grain : Cleavage(Y, Z + 317.f * int32(Level), Grain, Weather, Shade))
		* FMath::SmoothStep(4.f, 21.f, Distance) * (1.f - Starter) * (1.f - Sidepull) * (1.f - Bearing);
	float Plane = Column.X + float(Shift.X);
	if (Stance)
	{
		// The far skyline includes entire spurs. Carry the plane through
		// the local corner instead of stacking its return on the spur.
		const bool bInward = FMath::Abs(BaseY) < FMath::Abs(Crack.Y);
		const float SpanCm = bInward ? (Crack.Y == Hallinden::Corner ? 1350.f : 955.f) : 535.f;
		const float Weight = 1.f - FMath::SmoothStep(132.f, SpanCm, Distance);
		const float Slant = .024f * (BaseY - Crack.Y) * Noise(.0024f * Z, 2.71f);
		const float Local = Stance->Apron(WorldZ) * FMath::SmoothStep(94.f, 230.f, Distance);
		Plane = FMath::Lerp(Plane, float(Crack.MouthX(WorldZ)) - Local + Slant, Weight);
	}
	if (bHallinden && BaseY > Hallinden::Flake && BaseY < Hallinden::Prismaster)
	{
		// These two seams converge to within a metre near the exit.
		// Interpolate the actual banks so the spur between their toes
		// cannot turn into a vertical fin as the gap narrows.
		const auto SeamsHere = FClimbCrack::All(Level);
		const auto A = SeamsHere[1].Point(WorldZ);
		auto B = SeamsHere[2].Point(WorldZ);
		// Blend the two banks without stretching the stance to the flake.
		B.X -= Hallinden::PrismasterShelf.Apron(WorldZ) * FMath::SmoothStep(94.f, 230.f, Hallinden::Prismaster - BaseY);
		const double T = FMath::SmoothStep(A.Y, B.Y, double(Y));
		const float Worn = FMath::SmoothStep(675.f, 2190.f, WorldZ);
		Plane = FMath::Lerp(Plane, float(FMath::Lerp(A.X, B.X, T)), Worn);
	}
	float X = Plane + (Free * Relief + Texture * (1.f - Slab) * Flaking * (bHallinden && Crack.bSurveyRelief ? .52f : 1.f)) * (1.f - Landing) - Projection;
	if (Level == EClimbLevel::RavensEdge && Crack.Y == 502.f)
	{
		// Needlepoint's first hanger sits on the square end of the
		// right bank. The face under that end recedes behind the draw.
		const float Bank = Span(BaseY - Crack.Y, 12.f, 42.f, 11.f) * Span(WorldZ, 749.f, 809.f, 31.f);
		const float End = float(Crack.MouthX(WorldZ)) - 6.f - .19f * (WorldZ - 790.f) + .55f * Block;
		X = FMath::Lerp(X, End, Bank);
		Recess *= 1.f - Bank;
	}
	// A smooth diagonal break cuts through the plate at the foot of
	// Sideways to Hell. Keep the two staggered lips and the unbroken
	// return into the neck, where the crack pinches shut at the front.
	if (bHallinden && Lower.Z > 176.f && Lower.Z < 217.f && Lower.Split > 0.f && Step <= 8)
	{
		const float Cover = Span(Y, -104, -29, 17) * Lower.Split;
		const float Bend = FMath::Clamp(.046f * (Y + 53.f), -1.f, 1.f);
		const float Shelf = 194.8f + .065f * FMath::Abs(Y + 58.f) + .28f * Bend;
		const float Flare = 2.1f + 2.86f * FMath::SmoothStep(39.f, 60.f, -Y);
		const float Depths[] = {-5.6f, -3.1f, 4.f, 11.6f, 12.1f, -1.6f, -2.05f, -1.8f, -.7f};
		const float Rises[] = {-.32f, 0.f, -.07f, -.15f, Flare + .54f, Flare, Flare + 3.9f, Flare + 8.6f, Flare + 14.2f};
		// Carry the upper lip up into a broad flank. Otherwise the
		// fold smoother erodes the free end back into a narrow blade.
		const float Bank = Cover * (Step == 8 ? .34f : Step == 7 ? .83f : 1.f);
		X = FMath::Lerp(X, Depths[Step] - 1.3f * Bend, Bank);
		WorldZ = FMath::Lerp(WorldZ, Shelf + Rises[Step], Bank);
	}
	// Keep the ledges within reach of the practice slot. Adjacent banks
	// still carry the large-scale relief and angle of the original slab.
	if (PracticeBank(Crack))
	{
		const float Face = float(Crack.MouthX(WorldZ)) + Free * (1.7f * Block + .5f * Weather) - Projection;
		X = FMath::Lerp(X, Face, 1.f - FMath::SmoothStep(39.f, 74.f, Distance));
	}
	if (bHallinden && Wing > 0.f)
	{
		const float Setback = FMath::Clamp((260.f - Hallinden::Margin(Y)) * .2f, -40.f, 100.f);
		X = FMath::Lerp(X, Hallinden::Shoulder(Y, WorldZ) + Setback,
			1.f - FMath::SmoothStep(335.f, 700.f, Hallinden::Margin(BaseY)));
	}
	if (Landing > 0.f)
	{
		// Preserve the central mantle, but let each broken sheet keep its own
		// plan and dip at the sides. Roll the last few cm back into the crown.
		const float Outside = FMath::SmoothStep(30.f, 81.f, Distance);
		const float Joint = FMath::SmoothStep(0.f, 12.f, Distance);
		const float Ridge = Noise(Y * .028f, Z * .006f + int32(Level));
		const float Wear = Landing * Joint;
		X += Wear * ((1.7f + 13.f * Outside) * Ridge + (1.f + 1.8f * Outside) * Grain
			+ (1.2f + 8.f * Outside) * Weather);
		float Rise = Summit - Z;
		if (Level == EClimbLevel::Hallinden)
		{
			for (float Lip : ClimbLedges::Heights)
				if (FMath::Abs(Lip - Z) < FMath::Abs(Rise)) Rise = Lip - Z;
		}
		const float Radius = 2.4f + 1.5f * Weather + 4.f * Outside;
		const bool bRear = Rise < 0.f || bAboveLip;
		const float Curve = FMath::Square(1.f - FMath::Clamp(FMath::Abs(Rise) / (2.f * Radius), 0.f, 1.f));
		X += Wear * (bRear ? -1.f : 1.f) * Radius * Curve * (.28f + .72f * Outside);
		WorldZ += Wear * (Outside * (5.8f * Ridge + 3.f * Weather) + Curve *
			(bRear ? 1.f + Radius * .6f : -Radius * .71f * Outside));
		if (bRear) Shade *= 1.f - .6f * Wear * Curve;
	}
	if (Stance)
	{
		const float Worn = Span(Distance, 0.f, 92.f, 63.f) *
			Span(WorldZ, Stance->Z - 19.f, Stance->Z + 173.f, 57.f);
		X = FMath::Lerp(X, float(Crack.MouthX(WorldZ)) + Free * (1.3f * Block + .65f * Weather), Worn);
		const float Shoulder = FMath::SmoothStep(92.f, 220.f, Distance) * (1.f - FMath::SmoothStep(222.f, 345.f, Distance));
		WorldZ += Shoulder * Span(Z - Stance->Bed, -13.f, 14.f, 69.f) * (5.f * Block - .034f * (BaseY - Crack.Y));
		Recess *= 1.f - Worn;
	}
	const float Streak = Noise(Y * .029f + .001f * Z, Z * .0028f);
	const float Wash = Noise(.006f * Y, .007f * Z + 3.6f);
	const float Cool = FMath::SmoothStep(-.14f, .51f, Wash + .32f * Weather);
	const FLinearColor Stone = bHallinden ? Hallinden::Granite(Y, WorldZ, Cool)
		: FMath::Lerp(Granite, FLinearColor(.166f, .161f, .16f), Cool);
	// The Lindhallen material carries the fine mineral grain. Keep the
	// larger wet streaks continuous onto the coarser shoulders.
	const float SideBlend = bHallinden ? 1.f - FMath::SmoothStep(370.f, 870.f, Hallinden::Margin(BaseY)) : 0.f;
	Shade = FMath::Lerp(Shade, .89f, FMath::Max(.85f * SideBlend, .86f * Slab));
	const float Contrast = bHallinden ? Texture * (.69f - .51f * FMath::Max(SideBlend, Slab)) : 1.f;
	const float Light = 1.f + Contrast * (.24f * Weather + .19f * Grain - .34f * Streak - .20f * Block);
	const float Ground = .44f + .56f * FMath::SmoothStep(0.f, 33.f, WorldZ);
	Mesh.SetPoint(Vertex, {X, Y, WorldZ}, Stone * Tint * Light * Shade * Ground * (1.f - Recess));
	// Vertex alpha is a material mask. Leave the slot, its holds and
	// the standing ledges unchanged, weather the open granite between.
	Vertex.Color.A = FMath::RoundToInt(255.f * (1.f - FMath::SmoothStep(70.f, 146.f, Distance)));
}

bool IsLedge(EClimbLevel Level, float Z)
{
	if (Level == EClimbLevel::Haller || Level == EClimbLevel::IndianCreek) return false; // Local treads inside a band.
	if (Level == EClimbLevel::Hallinden) return MakeConstArrayView(ClimbLedges::Heights).Contains(Z);
	return ClimbLedges::For(Level).Contains(Z);
}

// Dense samples for finger contact, then a wider spacing over the back
// slope. Use the same stations at the two side returns of the outcrop.
float ShelfProgress(int32 Row, bool bSummit)
{
	constexpr float Nose[] = {0.f, 1.35f, 4.f, 9.f};
	if (!bSummit)
	{
		if (Row <= 3) return Nose[Row] / ClimbLedges::Depth;
		if (Row >= LedgeRows - 3) return 1.f - Nose[LedgeRows - Row] / ClimbLedges::Depth;
		return FMath::Lerp(.1f, .9f, float(Row - 3) / (LedgeRows - 6));
	}
	if (Row <= 3) return Nose[Row] / 600.f;
	const float T = float(Row - 3) / (ShelfRows - 3);
	return .015f + T * (.2f + .785f * T);
}

// The trace of the same joint on the top of the sheet. Opening and
// wandering are in rock coordinates, so the two banks stay paired even
// where the walls lean. A true tip closes gradually. At a cross joint a
// thin bridge of intact rock can separate the two exposed segments.
struct FTrace
{
	float Shift, Aperture;
};

FTrace TraceAt(float Run, float Z, float Y, bool bSummit)
{
	const float Seed = .0037f * Z + .032f * Y;
	const float Jag = Noise(Run * .12f, Seed) + .43f * Noise(Run * .27f, Seed + .6f);
	const float Bend = Noise(Run * .036f, Seed);
	const float Wear = .84f + .29f * Jag + .27f * Bend;
	if (bSummit)
	{
		const float Length = 140.f + 79.f * Noise(Seed, 37.41f);
		const float T = FMath::Clamp(Run / Length, 0.f, 1.f);
		const float Opening = FMath::Sqrt(1.f - T) * (1.f - .8f * T);
		return {(3.9f * Bend + 1.1f * Jag + 7.f * T * Noise(Seed, 1.63f)) * (1.f - T * T), Opening * Wear};
	}
	const float T = FMath::Clamp(Run / float(ClimbLedges::Depth), 0.f, 1.f);
	float Line, Width;
	if (Z < 2000.f)
	{
		// First stance. A continuous joint pinched between two wider pods.
		Line = 3.8f * T - 4.7f * FMath::SmoothStep(.38f, .64f, T);
		Width = .92f - .62f * Span(T, .48f, .6f, .4f);
	}
	else if (Z < 4000.f)
	{
		// Across the shield a diagonal joint arrests the lower segment.
		Line = 2.4f - 5.3f * FMath::SmoothStep(.49f, .65f, T);
		Width = 1.f - Span(T, .51f, .65f, .34f);
	}
	else
	{
		Line = -2.6f + 3.7f * FMath::SmoothStep(.22f, .36f, T);
		Width = .39f + .48f * Span(T, .44f, .62f, .25f);
	}
	return {Line + 1.5f * Bend + .48f * Jag, Width * Wear};
}

void Shelf(FSurface& Mesh, const FColumn* Columns, int32 Rows, float Z, EClimbLevel Level, float Summit)
{
	const bool bSummit = Z == Summit;
	const int32 Count = bSummit ? ShelfRows : LedgeRows;
	const int32 WidthInColumns = bSummit ? Stride : LedgeStride;
	const int32 First = (Stride - WidthInColumns) / 2;
	TArray<FProcMeshVertex> Back;
	if (!bSummit)
	{
		const FJoint Base{Z, 0, 0, 0};
		Back.SetNum(WidthInColumns);
		for (int32 U = First; U < First + WidthInColumns; ++U)
			WallPoint(Mesh, Back[U - First], Columns[U], Base, Base, 0, Level, Summit, true);
	}

	auto& Vertices = Mesh.Section.ProcVertexBuffer;
	Mesh.Grid(WidthInColumns - 1, Count, [&](int32 Local, int32 V)
	{
		const int32 U = Local + First;
		const FProcMeshVertex& A = Vertices[Rows * Stride + U];
		const FProcMeshVertex& B = bSummit ? A : Back[Local];
		const float T = ShelfProgress(V, bSummit);
		const FColumn& Column = Columns[U];
		const FClimbCrack& Joint = *Column.Crack;
		const int32 I = FMath::Abs(Column.Offset);
		const float Side = FMath::Sign(Column.Offset);
		const float Distance = FMath::Abs(Column.Y - Joint.Y);
		const float HeightAtLip = bSummit ? Joint.Height : Z;
		const bool bSplit = (bSummit || Joint.Y == 0.f) && Joint.IsOpen(HeightAtLip);
		const bool bInterior = bSplit && I <= MouthColumn;
		const double StartX = bInterior ? Joint.MouthX(HeightAtLip) : A.Position.X;
		const float Advance = bSummit ? 735.f - StartX : bInterior ? ClimbLedges::Depth : B.Position.X - A.Position.X;
		if (!V || (!bSummit && V == Count) || (!bSummit && Advance < .001f))
		{
			const auto& End = V == 0 ? A : B;
			const FColor Color = End.Color;
			const FVector Position = End.Position;
			Mesh.Point(Position, Granite);
			Vertices.Last().Color = Color;
			return;
		}

		FVector P = FMath::Lerp(A.Position, B.Position, T);
		if (bSummit) P.X = FMath::Lerp(A.Position.X, 735., T);
		const float Along = T * Advance;
		const float ToBack = (1.f - T) * Advance;
		const float Window = FMath::SmoothStep(0.f, 15.f, Along) * (bSummit ? 1.f : FMath::SmoothStep(0.f, 12.f, ToBack));
		const float Fade = bSummit ? 1.f : FMath::SmoothStep(0.f, 40.f, Advance);
		float Exposure = 1.f;
		float Stain = 0.f;
		if (bSplit && Distance < 33.f)
		{
			// Sweep a shadowed groove between the banks. At the convex turn
			// its floor is already below the lip, not a cut across the top.
			const FVector Mouth = Joint.Point(HeightAtLip);
			const FTrace Trace = TraceAt(Along, HeightAtLip, Joint.Y, bSummit);
			const float Width = FMath::Clamp(Trace.Aperture, 0.f, 1.15f);
			const float Fan = 1.f - FMath::SmoothStep(0.f, 33.f, Distance);
			const FVector2D Edges = Joint.Section(Mouth.X, HeightAtLip);
			const float Half = .5f * (Edges.Y - Edges.X);
			if (bInterior)
			{
				// Bring the buried rows into the same transverse plane as
				// the banks before the crack tips meet. Keep X monotone.
				const double Front = (A.Position.X - StartX) * FMath::Max(0.f, 1.f - Along / 44.f);
				const double Rear = bSummit ? 0. : (B.Position.X - StartX - Advance) * FMath::Max(0.f, 1.f - ToBack / 30.f);
				P.X = StartX + Along + Front + Rear;
				const float Inner = Inset[I] / Depth;
				const float Bank = I == MouthColumn ? 1.f : .78f - .29f * Inner;
				P.Y = FMath::Lerp(P.Y, Mouth.Y + Trace.Shift + Side * Half * Width * Bank, Window);
				P.Z = FMath::Lerp(P.Z, HeightAtLip - Inner * (2.f + 14.f * FMath::Sqrt(Width)) *
					FMath::SmoothStep(0.f, .12f, Width), Window);
				Exposure = FMath::Lerp(1.f, I == MouthColumn ? .82f : .03f + .39f * FMath::Square(1.f - Inner),
					FMath::SmoothStep(0.f, .11f, Width));
			}
			else
			{
				P.Y += Window * Fan * (Trace.Shift + Side * Half * (Width - 1.f) *
					FMath::Max(0.f, float(FirstColumn - I) / (FirstColumn - MouthColumn)));
			}
			Stain = Fan * (1.f - FMath::SmoothStep(2.f, 10.f, Distance)) * FMath::Min(1.f, 3.f * Width);
		}

		// Exfoliation cuts obliquely across the flatter landing. Give the
		// weathered rim a convex shoulder and a shaded, concave inside corner.
		const float X = P.X, Y = P.Y;
		const float Grain = Noise(.146f * X, .134f * Y);
		const float Weather = Noise(.036f * X, .039f * Y + .014f * Z);
		// Follow the oblique split between the last two blocks of Dinaret
		// back from the notch in the rim, in the leaning seam's frame.
		const bool bFin = Level == EClimbLevel::Haller && &Joint == &Haller::Survey()[Haller::Minaret] && Distance < 190.f;
		const float JointLine = bFin ? Along - .52f * Side * Distance - 35.f + 2.4f * Weather :
			Along + (Z < 2000.f ? .41f : Z < 4000.f ? -.32f : .18f) * Y
				+ 3.4f * Weather - (bSummit ? 86.f : Z < 2000.f ? 68.f : Z < 4000.f ? 46.f : 29.f);
		const float Cut = 1.f - FMath::SmoothStep(0.f, bFin ? 11.f : 4.6f, FMath::Abs(JointLine));
		const float Plate = Span(JointLine, 3, 10, 5);
		if (bFin)
		{
			const float Split = Cut * Window * (1.f - FMath::SmoothStep(110.f, 190.f, Distance));
			P.Z -= 8.f * Split;
			Exposure *= 1.f - .67f * Split;
		}
		const float Away = FMath::SmoothStep(0.f, 11.f, Distance);
		const float Shoulder = FMath::SmoothStep(24.f, 78.f, Distance);
		const float Roll = FMath::SmoothStep(0.f, 7.f, Along) * FMath::SmoothStep(0.f, 20.f, ToBack);
		const float Rear = bSummit ? 0.f : FMath::Square(1.f - FMath::SmoothStep(0.f, 14.f, ToBack));
		P.Z += Fade * Away * (.56f * Roll + Window * (1.f + Shoulder * 1.8f) *
			(1.45f * Weather + .46f * Grain - .79f * Cut + .55f * Plate) - 1.52f * Rear * FMath::SmoothStep(0.f, 5.f, ToBack));
		if (bSummit)
		{
			P.Z += 12.f * Noise(.022f * X, .032f * Y) * FMath::SmoothStep(150.f, 330.f, Along);
			if (IsElCap(Level))
				P.Z = FMath::Lerp(P.Z, double(Summit), FMath::SmoothStep(640.f, 735.f, X));
			else if (Level != EClimbLevel::IndianCreek) P.Z = MeetRidge(P, Along, CragOf(Level));
		}

		const float Mineral = FMath::SmoothStep(-.2f, .6f, Weather + .26f * Grain);
		const FLinearColor Rock = Level == EClimbLevel::IndianCreek ? IndianCreek::Sandstone(Y, P.Z)
			: Level == EClimbLevel::Hallinden ? Hallinden::Granite(Y, P.Z, Mineral)
			: FMath::Lerp(Granite, FLinearColor(.166f, .161f, .16f), Mineral);
		const FLinearColor Oxide = FMath::Lerp(FLinearColor::White, FLinearColor(1.09f, .8f, .66f), Stain);
		const float Light = (1.f + .31f * Weather + .2f * Grain) * (1.f - .43f * Cut + .1f * Plate);
		const FLinearColor Boundary = FMath::Lerp(A.Color.ReinterpretAsLinear(), B.Color.ReinterpretAsLinear(), T);
		const FLinearColor Stone = (IsElCap(Level) ? ElCap::GraniteColor(Y, Z) : Mesh.Tint * Rock * Oxide) * Exposure * Light * (1.f - .52f * Rear);
		const float Mix = Fade * FMath::SmoothStep(0.f, 6.f, Along) * (bSummit ? 1.f : FMath::SmoothStep(0.f, 5.f, ToBack));
		Mesh.Point(P, Granite);
		Vertices.Last().Color = FMath::Lerp(Boundary, Stone, Mix).CopyWithNewOpacity(1.f).QuantizeRound();
	});

	// Carry some light over worn edges, retaining the hard facets inside
	// the joint. The duplicate row still gives the fingers a definite lip.
	for (int32 U = First; U < First + WidthInColumns; ++U)
	{
		if (FMath::Abs(Columns[U].Offset) <= MouthColumn) continue;
		auto& Face = Vertices[Rows * Stride + U].Normal;
		auto& Top = Vertices[(Rows + 1) * Stride + U - First].Normal;
		const FVector F = Face.GetSafeNormal(), N = Top.GetSafeNormal();
		if ((F | N) < -.3 || N.IsNearlyZero()) continue;
		const double Blend = .28 + .13 * Noise(.035f * Columns[U].Y, Z * .01f);
		Face = FMath::Lerp(F, N, Blend);
		Top = FMath::Lerp(N, F, Blend);
	}
}

// The Great Roof is planar between its outermost closed seams here, but
// the columns above the traverse begin 3.92 m further right. Pair spatial
// neighbours to keep the granite grain local. Both triangulations give
// the same solid face for hand and rope contact.
static void JoinClosedPanel(FSurface& Mesh, int32 First, int32 Last)
{
	const auto& V = Mesh.Section.ProcVertexBuffer;
	auto Mid = [&](int32 I) { return V[I].Position.Y + V[I + 1].Position.Y; };
	int32 Lower = First - Stride, Upper = First;
	while (Lower < Last - Stride || Upper < Last)
	{
		if (Upper == Last || (Lower < Last - Stride && Mid(Lower) <= Mid(Upper)))
		{
			Mesh.Triangle(Lower, Lower + 1, Upper);
			++Lower;
		}
		else
		{
			Mesh.Triangle(Lower, Upper + 1, Upper);
			++Upper;
		}
	}
}

// Weather knife edges where two procedural cuts meet. An isolated
// point can stick far out of the plane of both adjacent faces. Keep
// the tread and the underside of an actual ledge whenever either
// continues into the surrounding block.
double Fin(const FVector& A, const FVector& P, const FVector& B, double Steepness)
{
	const double Left = A.X - P.X, Right = B.X - P.X;
	if (Left * Right <= 0. || FMath::Min(FMath::Abs(Left), FMath::Abs(Right)) <= 1.65) return 0.;
	auto Limit = [&](const FVector& Q)
	{
		return FMath::Max(1.65, Steepness * FMath::Sqrt(FMath::Square(Q.Y - P.Y) + FMath::Square(Q.Z - P.Z)));
	};
	const double Over = FMath::Min(FMath::Abs(Left) - Limit(A), FMath::Abs(Right) - Limit(B));
	return FMath::Sign(Left) * FMath::Max(0., Over);
}

void WeatherRock(TArray<FProcMeshVertex>& V, int32 Rows, const FColumn* Columns)
{
	// Two passes over immutable neighbours. The first dulls exposed
	// spines, the second catches the adjoining point of a narrow fold.
	TArray<float> Offsets;
	Offsets.SetNumUninitialized(Stride * (Rows + 1));
	for (int32 Pass = 0; Pass < 2; ++Pass)
	{
		for (int32 Row = 1; Row < Rows; ++Row)
		for (int32 U = 1; U + 1 < Stride; ++U)
		{
			const int32 D = Row * Stride + U;
			Offsets[D] = 0.f;
			if (FMath::Abs(Columns[U].Offset) <= MouthColumn) continue;
			const FVector& P = V[D].Position;
			const double Across = Fin(V[D - 1].Position, P, V[D + 1].Position, 1.45);
			const double Up = Fin(V[D - Stride].Position, P, V[D + Stride].Position, 1.65);
			Offsets[D] = .86f * float(FMath::Abs(Across) > FMath::Abs(Up) ? Across : Up);
		}
		for (int32 Row = 1; Row < Rows; ++Row)
		for (int32 U = 1; U + 1 < Stride; ++U)
			V[Row * Stride + U].Position.X += Offsets[Row * Stride + U];
	}
}

// The two returns follow the face and optional cap, before the ground cover.
FWallSides Wall(FSurface& Mesh, EClimbLevel Level, TConstArrayView<float> Joints, float Summit)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(Climb_Wall);
	const int32 Beds = Joints.Num() - 1;
	const int32 Rows = Beds * RowsPerBed;
	const bool bStartOnLedge = IsLedge(Level, Joints[0]);
	const bool bSummit = Joints.Last() == Summit;
	FColumn Columns[Stride];
	TArray<FJoint> Planes;
	Planes.Reserve(Stride * Joints.Num());
	for (int32 U = 0; U < Stride; ++U)
	{
		Columns[U] = ColumnAt(U - HalfColumns, Level);
		for (int32 I = 0; I <= Beds; ++I) Planes.Add(JointAt(Columns[U], I, CragOf(Level), Joints));
	}

	const int32 SideRows = bSummit ? ShelfRows : SideDepth;
	const int32 CapSize = bSummit ? Stride * (ShelfRows + 1) : IsLedge(Level, Joints.Last()) ? LedgeStride * (LedgeRows + 1) : 0;
	Mesh.Section.ProcVertexBuffer.Reserve((Stride + 2 * (SideRows + 1)) * (Rows + 1) + CapSize);
	Mesh.Section.ProcIndexBuffer.Reserve(6 * ((Stride - 1 + 2 * SideRows) * Rows + CapSize));
	// Each row writes directly into disjoint storage. Streamed pieces
	// already run on worker threads and need no nested jobs.
	auto& Vertices = Mesh.Section.ProcVertexBuffer;
	check(Vertices.IsEmpty());
	Vertices.SetNum(Stride * (Rows + 1));
	ParallelFor(TEXT("Climb_WallRows"), Rows + 1, 8, [&](int32 V)
	{
		const int32 Layer = FMath::Min(V / RowsPerBed, Beds - 1);
		for (int32 U = 0; U < Stride; ++U)
		{
			const int32 I = U * Joints.Num() + Layer;
			WallPoint(Mesh, Vertices[V * Stride + U], Columns[U], Planes[I], Planes[I + 1],
				V - Layer * RowsPerBed, Level, Summit, bStartOnLedge && V == 0);
		}
	}, IsInGameThread() ? EParallelForFlags::None : EParallelForFlags::ForceSingleThread);

	// Give exposed treads a root. A joint crossing a change of slope
	// can project out on its own with almost no rock under the nose,
	// even when neither of the individual triangles folds. Bring the
	// last few centimetres of the supporting block out to meet it.
	for (int32 U = 1; U + 1 < Stride; ++U)
	{
		if (FMath::Abs(Columns[U].Offset) <= MouthColumn) continue;
		for (int32 I = 1; I < Beds; ++I)
		{
			const auto& Joint = Planes[U * Joints.Num() + I];
			if (Joint.Shelf < 2.35f || Joint.Roof > .01f || Joint.Split > .01f) continue;
			const int32 D = I * RowsPerBed * Stride + U;
			const FVector& Lip = Vertices[D].Position;
			const double TreadDepth = Vertices[D + 3 * Stride].Position.X - Lip.X;
			if (TreadDepth < 2. || TreadDepth > 18.) continue;
			for (int32 K = 1; K <= 3; ++K)
			{
				FVector& P = Vertices[D - K * Stride].Position;
				const double Drop = Lip.Z - P.Z;
				if (Drop <= 0. || Drop > 13.) continue;
				const double Excess = P.X - Lip.X - (.11 + .045 * K * K) * Drop;
				P.X -= FMath::Clamp(Excess, 0., FMath::Min(.8 * TreadDepth, 5.)) * (1. - FMath::SmoothStep(6., 13., Drop));
			}
		}
	}
	if (Level == EClimbLevel::Hallinden) WeatherRock(Vertices, Rows, Columns);
	int32 BridgeRow = INDEX_NONE;
	if (Level == EClimbLevel::ElCapitan)
	{
		const int32 Bed = Joints.IndexOfByKey(ElCap::GreatRoof.Z);
		if (Bed != INDEX_NONE) BridgeRow = Bed * RowsPerBed + 6;
	}
	SmoothFolds(Vertices, Rows, Columns, BridgeRow);

	// Accumulate shared normals in the original order, after every
	// neighbour is present. Only this thread changes the bounds and indices.
	for (int32 V = 0; V <= Rows; ++V)
	{
		const bool bJoin = V == BridgeRow;
		constexpr int32 First = HalfColumns + Seams[0], Last = HalfColumns + Seams[UE_ARRAY_COUNT(Seams) - 1];
		for (int32 U = 0; U < Stride; ++U)
		{
			const int32 D = V * Stride + U;
			Mesh.Section.SectionLocalBox += Vertices[D].Position;
			if (bJoin && U > First && U <= Last)
			{
				if (U == First + 1) JoinClosedPanel(Mesh, D - 1, V * Stride + Last);
				continue;
			}
			if (U && V) Mesh.GridCell(D, Stride - 1, false);
		}
	}

	if (CapSize)
		Shelf(Mesh, Columns, Rows, Joints.Last(), Level, Summit);
	if (IsElCap(Level)) return {};

	const FWallSides Sides{Mesh.Section.ProcVertexBuffer.Num(), Mesh.Section.ProcIndexBuffer.Num(), SideRows};
	for (int32 Side : {-1, 1})
	{
		Mesh.Grid(SideRows, Rows, [&](int32 U, int32 V)
		{
			const int32 Edge = Side < 0 ? 0 : Stride - 1;
			const FVector Face = Mesh.Section.ProcVertexBuffer[V * Stride + Edge].Position;
			const double TopZ = bSummit ? Mesh.Section.ProcVertexBuffer[(Rows + 1 + U) * Stride + Edge].Position.Z
				: Mesh.Section.ProcVertexBuffer[Rows * Stride + Edge].Position.Z;
			const float X = FMath::Lerp(float(Face.X), 735.f, bSummit ? ShelfProgress(U, true) : FMath::Square(float(U) / SideRows));
			const float N = Noise(X * .016f, Face.Z * .012f);
			const float Y = float(Face.Y) + Side * 34.f * N * FMath::SmoothStep(0.f, 5.f, float(U))
				* FMath::SmoothStep(0.f, 20.f, float(FMath::Min(V, Rows - V)));
			const double CornerZ = Mesh.Section.ProcVertexBuffer[Rows * Stride + Edge].Position.Z;
			const auto Color = Level == EClimbLevel::IndianCreek ? IndianCreek::Sandstone(Y, Face.Z) : Granite;
			Mesh.Point({X, Y, Face.Z + (TopZ - CornerZ) * V / Rows}, Color * (.87f + .22f * N));
		}, Side < 0);
	}
	return Sides;
}

// The interior of an open slot descends under the rim. Use the line
// between its two banks for mantle height, never the bottom of the slot.
FVector RimPoint(const TArray<FProcMeshVertex>& Vertices, int32 Start, int32 U, EClimbLevel Level)
{
	for (int32 Seam : SeamColumns(Level))
	{
		const int32 Centre = HalfColumns + Seam;
		if (FMath::Abs(U - Centre) >= MouthColumn) continue;
		const FVector& A = Vertices[Start + Centre - MouthColumn].Position;
		const FVector& B = Vertices[Start + Centre + MouthColumn].Position;
		return FMath::Lerp(A, B, double(U - Centre + MouthColumn) / (2 * MouthColumn));
	}
	return Vertices[Start + U].Position;
}

// Retain each nose, its shaded root and the middle of the slab. Keeping
// only the noses turns the cross joints into continuous vertical streaks.
constexpr int32 DistantSteps[] = {0, 3, 7};
constexpr int32 DistantRows(int32 Rows)
{
	return Rows / RowsPerBed * UE_ARRAY_COUNT(DistantSteps);
}

constexpr int32 SourceRow(int32 Row)
{
	constexpr int32 Steps = UE_ARRAY_COUNT(DistantSteps);
	return Row / Steps * RowsPerBed + DistantSteps[Row % Steps];
}

// Sample the broad slabs more sparsely across the wall, retaining both
// banks and the entire interior of each slot, plus the central route.
struct FDistantColumns
{
	int32 U[Stride]{};
	int32 Count = 0;

	constexpr FDistantColumns(EClimbLevel Level)
	{
		bool Slot[Stride]{};
		for (int32 Seam : SeamColumns(Level))
			for (int32 I = -MouthColumn; I <= MouthColumn; ++I)
				Slot[HalfColumns + Seam + I] = true;
		for (int32 I = 0; I < Stride; ++I)
			if (I % 3 == 0 || Slot[I] || FMath::Abs(I - HalfColumns) <= CentreRadius)
				U[Count++] = I;
	}
};
constexpr FDistantColumns DistantColumns(EClimbLevel::BirchSlab);
constexpr FDistantColumns HallerColumns(EClimbLevel::Haller);
static_assert(HallerColumns.Count == DistantColumns.Count);
constexpr FDistantColumns MainWallColumns(EClimbLevel::Hallinden);
static_assert(MainWallColumns.Count == DistantColumns.Count);
static_assert(DistantColumns.U[0] == 0 && DistantColumns.U[DistantColumns.Count - 1] == Stride - 1);

constexpr int32 DistantTopStart(int32 Rows)
{
	return Stride + (DistantRows(Rows) - 1) * DistantColumns.Count;
}

void DistantWall(FSurface& Far, const FProcMeshSection& Fine, int32 Rows, const FWallSides& Sides, EClimbLevel Level)
{
	const auto& Layout = Level == EClimbLevel::Haller || Level == EClimbLevel::IndianCreek ? HallerColumns :
		Level == EClimbLevel::Hallinden ? MainWallColumns : DistantColumns;
	auto& Coarse = Far.Section;
	Coarse.SectionLocalBox = Fine.SectionLocalBox;
	const int32 FarRows = DistantRows(Rows);
	const int32 Top = DistantTopStart(Rows);
	const int32 SideStride = Sides.Columns + 1;
	const int32 FaceEnd = (Rows + 1) * Stride;
	const int32 FaceIndices = Rows * (Stride - 1) * 6;
	const int32 SkippedRows = Rows - FarRows;
	const int32 Thinned = (FarRows - 1) * (Stride - DistantColumns.Count);
	const int32 RemovedVertices = Thinned + SkippedRows * (Stride + 2 * SideStride);
	const int32 RemovedQuads = Thinned + SkippedRows * (Stride - 1 + 2 * Sides.Columns);
	Coarse.ProcVertexBuffer.Reserve(Fine.ProcVertexBuffer.Num() - RemovedVertices);
	Coarse.ProcIndexBuffer.Reserve(Fine.ProcIndexBuffer.Num() - 6 * RemovedQuads);

	auto Sample = [&](int32 I)
	{
		Coarse.ProcVertexBuffer.Add_GetRef(Fine.ProcVertexBuffer[I]).Normal = FVector::ZeroVector;
	};
	// Either neighbour can be at full detail. Keep every vertex along both
	// joins and fan the extra edges into the first and last interior rows.
	for (int32 U = 0; U < Stride; ++U) Sample(U);
	Far.Grid(DistantColumns.Count - 1, FarRows - 2, [&](int32 U, int32 V)
	{
		Sample(SourceRow(V + 1) * Stride + Layout.U[U]);
	});
	for (int32 U = 0; U < Stride; ++U) Sample(Rows * Stride + U);
	for (int32 I = 0; I < DistantColumns.Count - 1; ++I)
	{
		const int32 A = Layout.U[I], B = Layout.U[I + 1];
		const int32 First = Stride + I, Last = Top - DistantColumns.Count + I;
		for (int32 U = A; U < B; ++U)
		{
			Far.Triangle(U, U + 1, First + 1);
			Far.Triangle(Last, Top + U + 1, Top + U);
		}
		Far.Triangle(A, First + 1, First);
		Far.Triangle(Last, Last + 1, Top + B);
	}

	// Cap and scree keep their original triangles and normals. The returns
	// need the same vertical samples as the face to stay closed at the corners.
	auto CopyPatch = [&](int32 Start, int32 End, int32 FirstIndex, int32 EndIndex)
	{
		const int32 Skipped = Start - Coarse.ProcVertexBuffer.Num();
		Coarse.ProcVertexBuffer.Append(Fine.ProcVertexBuffer.GetData() + Start, End - Start);
		for (int32 I = FirstIndex; I < EndIndex; ++I)
			Coarse.ProcIndexBuffer.Add(Fine.ProcIndexBuffer[I] - Skipped);
	};
	CopyPatch(FaceEnd, Sides.FirstVertex, FaceIndices, Sides.FirstIndex);
	const int32 SideSize = (Rows + 1) * SideStride;
	for (int32 Side : {0, 1})
	{
		const int32 Start = Sides.FirstVertex + Side * SideSize;
		Far.Grid(Sides.Columns, FarRows, [&](int32 U, int32 V)
		{
			Sample(Start + SourceRow(V) * SideStride + U);
		}, Side == 0);
	}
	CopyPatch(Sides.FirstVertex + 2 * SideSize, Fine.ProcVertexBuffer.Num(),
		Sides.FirstIndex + 12 * Rows * Sides.Columns, Fine.ProcIndexBuffer.Num());
	check(Coarse.ProcVertexBuffer.Num() == Fine.ProcVertexBuffer.Num() - RemovedVertices);
	check(Coarse.ProcIndexBuffer.Num() == Fine.ProcIndexBuffer.Num() - 6 * RemovedQuads);
}

int32 LipStart(const FClimbBand& Band, int32 Column)
{
	return (Band.Rows + 1) * Stride + Column - (Stride - Band.LipStride) / 2;
}

// All gaps, including those between independently built parts, are
// measured on the fine triangles after all the exposed pieces are present.
void IndexSplits(const FProcMeshSection& Surface, FClimbBand& Band, EClimbLevel Level)
{
	IndexGaps(Surface, Band);
}

// Index the generated rock once. The wider shoulders skew in all three
// axes, so neither the nearest column nor the bed can be inferred from
// distance to the crack. Leave the slot interior to the jam solver.
void IndexFace(const FProcMeshSection& Surface, FClimbBand& Band, EClimbLevel Level)
{
	const int32 Rows = Band.Rows;
	const int32 Beds = Rows / RowsPerBed;
	Band.Bounds = Surface.SectionLocalBox;
	const auto& V = Surface.ProcVertexBuffer;
	Band.Face.Reserve(FMath::DivideAndRoundUp(Stride - 1, FClimbStripGroup::Capacity));
	for (int32 U = 0; U < Stride - 1; ++U)
	{
		const int32 Offset = Level == EClimbLevel::Josemity ? U - HalfColumns : ColumnAt(U - HalfColumns, Level).Offset;
		if (Offset >= -MouthColumn && Offset < MouthColumn) continue;
		if (Band.Face.IsEmpty() || Band.Face.Last().Strips.Num() == FClimbStripGroup::Capacity)
			Band.Face.AddDefaulted();
		FClimbStripGroup& Group = Band.Face.Last();
		FClimbStrip& Strip = Group.Strips.AddDefaulted_GetRef();
		Strip.Column = U;
		Strip.Beds.Reserve(Beds + 1);
		const int32 First = (Stride - Band.LipStride) / 2;
		const bool bOnLip = U >= First && U + 1 < First + Band.LipStride;
		for (int32 Bed = 0; Bed < Beds + int32(bOnLip); ++Bed)
		{
			const int32 Start = Bed == Beds ? LipStart(Band, U) : Bed * RowsPerBed * Stride + U;
			const int32 PitchU = Bed == Beds ? Band.LipStride : Stride;
			const int32 Count = Bed == Beds ? 3 : RowsPerBed;
			FBox& Box = Strip.Beds.Emplace_GetRef(ForceInit);
			for (int32 Row = 0; Row <= Count; ++Row)
			{
				const int32 A = Start + Row * PitchU;
				Box += V[A].Position;
				Box += V[A + 1].Position;
			}
			Strip.Bounds += Box;
		}
		Group.Bounds += Strip.Bounds;
	}
}

// Visit nearby patches without allocating or scanning the whole mesh.
template <typename Visitor>
void VisitFace(const TArray<FClimbBand>& Bands, const FBox& Search,
	bool bIncludeRim, Visitor Visit)
{
	for (const FClimbBand& Band : Bands)
	{
		if (!Band.Bounds.Intersect(Search)) continue;
		const int32 Beds = Band.Rows / RowsPerBed;
		const auto& V = Band.Surface().ProcVertexBuffer;
		for (const FClimbStripGroup& Group : Band.Face)
		{
			if (!Group.Bounds.Intersect(Search)) continue;
			for (const FClimbStrip& Strip : Group.Strips)
			{
				if (!Strip.Bounds.Intersect(Search)) continue;
				const int32 Count = bIncludeRim ? Strip.Beds.Num() : Beds;
				for (int32 Bed = 0; Bed < Count; ++Bed)
				{
					if (!Strip.Beds[Bed].Intersect(Search)) continue;
					if (Bed == Beds) Visit(V, LipStart(Band, Strip.Column), 3, Band.LipStride);
					else Visit(V, Bed * RowsPerBed * Stride + Strip.Column, RowsPerBed, Stride);
				}
			}
		}
	}
}

bool PalmsOverlap(const FTransform& A, const FTransform& B)
{
	// Rounded cross sections through the heel, palm and knuckles of
	// the hand mesh. Staggering or turning a wrist changes the fit.
	struct FSection { double X, HalfSpan, Radius; };
	static constexpr FSection Sections[] = {{-2.7, 1.7, 1.6}, {.5, 2.4, 1.4}, {3.7, 2.8, 1.}};
	for (const auto& Left : Sections)
	for (const auto& Right : Sections)
	{
		FVector P, Q;
		FMath::SegmentDistToSegmentSafe(
			A.TransformPosition({Left.X, -Left.HalfSpan, 0.}), A.TransformPosition({Left.X, Left.HalfSpan, 0.}),
			B.TransformPosition({Right.X, -Right.HalfSpan, 0.}), B.TransformPosition({Right.X, Right.HalfSpan, 0.}), P, Q);
		if (FVector::DistSquared(P, Q) < FMath::Square(Left.Radius + Right.Radius)) return true;
	}
	return false;
}

// Intersect the actual rock triangles with the flexion plane of each digit.
// The resulting segment is a continuous interval of possible pad centres.
// Clip that interval to the finger's reach without moving the tracked hand.
struct FFaceProbe
{
	FVector Along, Across, Back, Bearing;
	FVector Base[4];
	FVector Normals[4];
	FClimbContact Hit;
	const AClimbingCrag* Wall = nullptr;
	static constexpr double Pad = .45; // Compressed thickness under the distal bone, in cm.

	FFaceProbe(const FTransform& Palm, bool bLeft)
		: Along(Palm.GetUnitAxis(EAxis::X)), Across(Palm.GetUnitAxis(EAxis::Y)),
		  Back(Palm.GetUnitAxis(EAxis::Z))
	{
		const FVector Direction = Along + Back;
		Bearing = FMath::Abs(Direction.Y) > FMath::Abs(Direction.Z)
			? FVector::RightVector * FMath::Sign(Direction.Y)
			: FVector::UpVector * FMath::Sign(Direction.Z);
		for (int32 I = 0; I < 4; ++I)
			Base[I] = Palm.TransformPosition(FClimbingHand::FingerBase(I, bLeft));
	}

	struct FSpan
	{
		FVector Ends[2], Normal, Lip;
	};
	using FSpans = TArray<FSpan, TInlineAllocator<6>>;

	void Curl(int32 I, const FVector* Cut, const FVector& N, const FVector& Lip0, const FVector* Lip1)
	{
		const FVector Origin = Base[I] - Pad * N;
		const FVector Segment = Cut[1] - Cut[0];
		const double Length = Segment.Size();
		if (Segment.X < .001) return;
		const FVector Axis = Segment / Length;
		const double Closest = (Origin - Cut[0]) | Axis;
		const double OffsetSq = (Origin - Cut[0] - Axis * Closest).SizeSquared();
		const double Reach = FClimbingHand::PadReach(I) - .04;
		if (OffsetSq > Reach * Reach) return;
		const double Radius = FMath::Sqrt(Reach * Reach - OffsetSq);
		if (Closest + Radius <= 0. || Closest - Radius >= Length) return;

		// The finger must clear the lip before it can curl over the edge.
		// Spend the length needed to get there before measuring purchase.
		const FVector End = Cut[0] + Axis * FMath::Min(Length, Closest + Radius);
		const FVector Edge = (Lip1 ? *Lip1 : Lip0) - Lip0;
		const double Span = Bearing.Y == 0. ? Edge.Y : Edge.Z;
		FVector Lip = Lip0;
		if (Lip1)
		{
			if (FMath::Abs(Span) < .001) return;
			const double T = (Bearing.Y == 0. ? End.Y - Lip0.Y : End.Z - Lip0.Z) / Span;
			Lip = Lip0 + Edge * FMath::Clamp(T, 0., 1.);
		}
		const double Rise = (Lip - Base[I]) | Bearing;
		if (Base[I].X > Lip.X - .5 && Rise > -.5) return;
		const double ToLip = FMath::Sqrt(FMath::Square(Base[I].X - Lip.X) + FMath::Square(FMath::Max(0., Rise + Pad)));
		const double Limit = Rise < -Pad ? Length : (Lip.X + Reach - ToLip - Cut[0].X) / Axis.X;
		if (Limit < FMath::Max(0., Closest - Radius)) return;
		FVector Touch = Cut[0] + Axis * FMath::Min3(Limit, Length, Closest + Radius);
		if (Touch.X - Lip.X <= FMath::Max(.65f, Hit.FingerDepth[I])) return;
		if (Wall)
		{
			// A projecting plate can taper into another surface. Stop
			// where the pad meets the obstruction, even if the hidden
			// triangle continues behind it. Solve the curl at that depth.
			const FTransform& Frame = Wall->GetActorTransform();
			auto Clear = [&](const FVector& Point)
			{
				const FVector Skin = Point + Pad * N;
				FClimbContact Surface;
				return !Wall->FindSloper(Frame.TransformPosition(Skin), Surface, true) ||
					Frame.InverseTransformPosition(Surface.Point).X >= Skin.X - .05;
			};
			if (!Clear(Touch))
			{
				FVector Blocked = Touch;
				Touch = Cut[0] + Axis * FMath::Max(0., Closest - Radius);
				if (!Clear(Touch)) return;
				for (int32 Step = 0; Step < 6 && Blocked.X - Touch.X > .08; ++Step)
				{
					const FVector Mid = .5 * (Blocked + Touch);
					if (Clear(Mid)) Touch = Mid;
					else Blocked = Mid;
				}
			}
		}
		const FVector Delta = Touch - Origin;
		// A fully curled finger still has a minimum length. Reject targets
		// behind the knuckle or requiring backwards hyperextension.
		if (Delta.SizeSquared() < FMath::Square(2.73) || (Delta | Along) < -1.7 || (Delta | Back) > .85)
			return;
		const float Purchase = float(Touch.X - Lip.X);
		if (Purchase <= FMath::Max(.65f, Hit.FingerDepth[I])) return;
		Hit.FingerDepth[I] = Purchase;
		Hit.Pads[I] = Touch + Pad * N;
		Hit.PadToLip[I] = FVector3f(Lip - Touch);
		Normals[I] = N;
	}

	void Sample(const FVector& A, const FVector& B, const FVector& C, const FVector& Lip0, const FVector& Lip1,
		FSpans* Spans = nullptr)
	{
		const FVector N = ((C - A) ^ (B - A)).GetSafeNormal();
		if ((N | Bearing) < .57 || (N | (Along + Back)) < .16) return;
		const FVector Vertices[] = {A, B, C};
		for (int32 I = 0; I < 4; ++I)
		{
			const FVector Origin = Base[I] - Pad * N;
			const double D[] = {(A - Origin) | Across, (B - Origin) | Across, (C - Origin) | Across};
			if (FMath::Min3(D[0], D[1], D[2]) > 0. || FMath::Max3(D[0], D[1], D[2]) < 0.) continue;
			FVector Cut[2];
			int32 Count = 0;
			for (int32 J = 0; J < 3; ++J)
			{
				const int32 K = (J + 1) % 3;
				if ((D[J] > 0.) != (D[K] > 0.))
					Cut[Count++] = FMath::Lerp(Vertices[J], Vertices[K], D[J] / (D[J] - D[K]));
			}
			if (Count != 2) continue;
			if (Cut[0].X > Cut[1].X) Swap(Cut[0], Cut[1]);
			if (!Spans) Curl(I, Cut, N, Lip0, &Lip1);
			else if (Cut[1].X - Cut[0].X > .001) Spans[I].Add(FSpan{{Cut[0], Cut[1]}, N, Cut[0]});
		}
	}

	// A loose block has no row order. Follow each finger plane across
	// adjoining facets to find the outer rim. A subdivision through the
	// middle of a flat patch must not shorten the measured purchase.
	template<typename TTriangles>
	void Fragment(TTriangles Triangles)
	{
		FSpans Spans[4];
		Triangles([&](const auto& A, const auto& B, const auto& C)
		{
			const FVector N = (C.Position - A.Position) ^ (B.Position - A.Position);
			if ((N | Bearing) <= 1.14 * FMath::Abs(N.X)) return;
			Sample(A.Position, B.Position, C.Position, A.Position, B.Position, Spans);
		});
		for (int32 I = 0; I < 4; ++I)
		{
			auto& Cuts = Spans[I];
			Cuts.Sort([](const FSpan& A, const FSpan& B) { return A.Ends[0].X < B.Ends[0].X; });
			for (int32 J = 0; J < Cuts.Num(); ++J)
			{
				auto& Cut = Cuts[J];
				for (int32 K = J - 1; K >= 0; --K)
				{
					const auto& Outer = Cuts[K];
					if (!Outer.Ends[1].Equals(Cut.Ends[0], .12) || (Outer.Normal | Cut.Normal) < .80) continue;
					Cut.Lip = Outer.Lip;
					break;
				}
				Curl(I, Cut.Ends, Cut.Normal, Cut.Lip, nullptr);
			}
		}
	}

	// Vertical slot interiors are deliberately absent from the outer
	// face index. For a lateral reach, expose just the facing bank to
	// the same finger-plane, clearance and curl tests as a flake.
	void SampleBank(const FClimbCrack& Crack, const FVector& P)
	{
		const double D = Crack.Inset(P);
		if (D < -14. || D > 1. || FMath::Abs(P.Y - Crack.Point(P.Z).Y) > 16.) return;
		auto Bank = [&](double Z, double Recess)
		{
			const double X = Crack.MouthX(Z) + Recess;
			const FVector2D Gap = Crack.Section(X, Z);
			return FVector(X, Bearing.Y > 0. ? Gap.X : Gap.Y, Z);
		};
		for (int32 J = -5; J < 5; ++J)
		{
			const double Z0 = P.Z + Bearing.Y * J * 2.;
			const double Z1 = Z0 + Bearing.Y * 2.;
			const double Mid = .5 * (Z0 + Z1);
			if (Mid <= 0. || Mid >= Crack.Height || !Crack.IsOpen(Mid)) continue;
			const FVector2D Gap = Crack.Section(Crack.MouthX(Mid) + 1.5, Mid);
			if (Gap.Y - Gap.X < 1.3) continue;
			const FVector Lip0 = Bank(Z0, 0.), Lip1 = Bank(Z1, 0.);
			FVector A = Lip0, B = Lip1;
			const double BackLimit = FMath::Min(Crack.DepthAt(Z0), Crack.DepthAt(Z1));
			for (double Step : {1.5, 4., 9.})
			{
				const FVector C = Bank(Z0, FMath::Min(Step, BackLimit));
				const FVector D1 = Bank(Z1, FMath::Min(Step, BackLimit));
				Sample(A, C, D1, Lip0, Lip1);
				Sample(A, D1, B, Lip0, Lip1);
				if (Step >= BackLimit) break;
				A = C;
				B = D1;
			}
		}
	}

	// Each pad occupies the strip from the lip to its seat. Reaching
	// farther back in the same strip still puts one finger through another.
	static bool OccupiedPad(const FClimbContact& Other, int32 I, const FVector& Seat, const FVector& Lip)
	{
		for (int32 J = 0; J < 4; ++J)
		{
			if (Other.FingerDepth[J] <= 0.f) continue;
			const FVector End = Other.Pads[J];
			const FVector Start = End + FVector(Other.PadToLip[J]);
			FVector A, B;
			FMath::SegmentDistToSegmentSafe(Lip, Seat, Start, End, A, B);
			if (FVector::DistSquared(A, B) < FMath::Square(FClimbingHand::PadRadius(I) + FClimbingHand::PadRadius(J)))
				return true;
		}
		return false;
	}

	EClimbGrip Finish(const FTransform& Frame, bool bLeft, FClimbContact& Out, const FPlantedEdge* Occupied = nullptr) const
	{
		// Check the actual curl before accepting a triangle intersection.
		// A tip grazed against the rim, or a nail facing into the surface,
		// cannot support a pull. Use the same joint solve as the visible hand.
		FVector Average = FVector::ZeroVector;
		bool Available[4] = {};
		for (int32 I = 0; I < 4; ++I)
		{
			if (Hit.FingerDepth[I] <= 0.f) continue;
			if (Occupied && OccupiedPad(Occupied->Contact, I, Frame.TransformPosition(Hit.Pads[I]),
				Frame.TransformPosition(Hit.Pads[I] + FVector(Hit.PadToLip[I])))) continue;
			Available[I] = true;
			Average += Normals[I];
		}
		const FVector Tangent = FVector::VectorPlaneProject(FVector::ForwardVector, Average.GetSafeNormal()).GetSafeNormal();
		auto Local = [&](const FVector& V)
		{
			return FVector(V | Along, (V | Across) * (bLeft ? -1. : 1.), V | Back);
		};
		Out = {};
		for (int32 I = 0; I < 4; ++I)
		{
			if (!Available[I]) continue;
			const FVector Goal = Local(Hit.Pads[I] - Base[I]);
			const FClimbDigit D = FClimbingHand::CurlToPad(I, Goal, Local(Tangent));
			const FVector Centre = FMath::Lerp(D.Second, D.Tip, FClimbingHand::PadFraction);
			const double Thickness = FClimbingHand::PadRadius(I) * (D.Back | Local(Normals[I]));
			if (!Centre.Equals(Goal, .01) || Thickness < Pad) continue;
			Out.FingerDepth[I] = Hit.FingerDepth[I];
			Out.Pads[I] = Frame.TransformPosition(Hit.Pads[I]);
			Out.PadToLip[I] = FVector3f(Frame.TransformVector(FVector(Hit.PadToLip[I])));
			Out.Point += Hit.Pads[I] - Pad * Normals[I];
			Out.Normal += Normals[I];
			Out.DepthCm += Hit.FingerDepth[I];
			// A fully buried pad sits about half a centimetre short of the fingertip.
			Out.Quality += .25f * FMath::SmoothStep(0.f, 5.f, Hit.FingerDepth[I]);
			++Out.FingerCount;
		}
		if (Out.FingerCount < 2)
		{
			Out = {};
			return EClimbGrip::Free;
		}
		Out.Point = Frame.TransformPosition(Out.Point / Out.FingerCount);
		Out.Normal = Frame.TransformVectorNoScale(Out.Normal.GetSafeNormal());
		Out.Tangent = Frame.TransformVectorNoScale(Tangent);
		Out.DepthCm /= Out.FingerCount;
		if (Bearing.Z != 0.) return Bearing.Z > 0. ? EClimbGrip::Ledge : EClimbGrip::Undercling;
		return (Bearing.Y < 0.) == bLeft ? EClimbGrip::Sidepull : EClimbGrip::Gaston;
	}
};

void Scree(FSurface& Mesh, const FVector& Origin, float Size, FRandomStream& Random)
{
	const float Lean = Random.FRandRange(-.35f, .35f);
	const float HeightScale = Random.FRandRange(.43f, .86f);
	const FLinearColor Stone = Granite * Random.FRandRange(.59f, 1.17f);
	const float Azimuth = Random.FRandRange(0.f, UE_TWO_PI);
	constexpr int32 Sides = 6;
	FVector Base[Sides], Top[Sides];
	for (int32 I = 0; I < Sides; ++I)
	{
		const float Angle = Azimuth + I * (UE_TWO_PI / Sides) + Random.FRandRange(-.24f, .24f);
		const float R = Size * Random.FRandRange(.78f, 1.16f);
		const FVector Radial(.8f * R * FMath::Cos(Angle), R * FMath::Sin(Angle), 0.);
		Base[I] = Origin + Radial - FVector::UpVector * .32f * Size;
		Top[I] = Origin + Radial * Random.FRandRange(.55f, .89f)
			+ FVector(Size * Lean, 0., Size * HeightScale + Radial.Y * Lean);
	}
	for (int32 I = 0; I < Sides; ++I)
	{
		const int32 J = (I + 1) % Sides;
		const int32 A = Mesh.Section.ProcVertexBuffer.Num();
		Mesh.Point(Base[I], Stone * .32f);
		Mesh.Point(Base[J], Stone * .32f);
		Mesh.Point(Top[I], Stone);
		Mesh.Point(Top[J], Stone);
		Mesh.Triangle(A, A + 3, A + 1);
		Mesh.Triangle(A, A + 2, A + 3);
		Mesh.Point(Top[I], Stone);
		Mesh.Point(Top[J], Stone);
		Mesh.Point(Origin + FVector(Size * Lean, 0., Size * (HeightScale + .07f)), Stone);
		Mesh.Triangle(A + 6, A + 5, A + 4);
	}
}

// Jointed blocks weather off the outside buttresses. Keep the central
// landing open, with only loose fragments close to the starts.
void GroundCover(FSurface& Mesh, EClimbLevel Level, FCragWalk* WalkMap)
{
	if (Level != EClimbLevel::BirchTutorial) RackBoulder(Mesh);
	Level = CragOf(Level);
	if (Level == EClimbLevel::Haller || Level == EClimbLevel::Greggered || Level == EClimbLevel::IndianCreek) return;
	const bool bHallinden = Level == EClimbLevel::Hallinden;
	FRandomStream Random(271 + 103 * int32(Level));
	for (int32 I = 0; I < 295; ++I)
	{
		const float Y = Random.FRandRange(92.f, bHallinden ? 5260.f : 1410.f) * ((I & 1) ? 1.f : -1.f);
		const float X = Random.FRandRange(-421.f, -62.f);
		const bool bTalus = FMath::Abs(Y) > (bHallinden ? 5100.f : 684.f);
		const float Size = 1.4f + (bTalus ? 57.f : bHallinden ? 6.f : 15.f) * FMath::Pow(Random.FRand(), 5.f);
		const FVector P(X, Y, bHallinden && Y > 480.f ? Hallinden::Foot(Y) : Ground(X, Y, Level));
		Scree(Mesh, P, Size, Random);
		if (WalkMap && Size > 30.f) WalkMap->Block(P, Size * .8f + 16.f);
	}
	for (int32 Side : {-1, 1})
	{
		for (int32 I = 0; I < 31; ++I)
		{
			const float Dist = bHallinden ? Random.FRandRange(5190.f, 5710.f) : Random.FRandRange(712.f, 1690.f);
			const float Edge = FMath::SmoothStep(675.f, 1390.f, Dist);
			const float X = Random.FRandRange(-230.f, -52.f) - 93.f * Edge;
			const float Size = Random.FRandRange(43.f, 105.f) * (.38f + Edge);
			const float Floor = bHallinden && Side > 0 ? Hallinden::Foot(Dist) : Ground(X, Dist * Side, Level);
			const FVector P(X, Dist * Side, Floor - Size * .12f);
			Scree(Mesh, P, Size, Random);
			if (WalkMap) WalkMap->Block(P, Size * .8f + 16.f);
		}
	}
}

}

const FProcMeshSection& FClimbBand::Surface() const
{
	check(Tile);
	return *Tile->GetProcMeshSection(0);
}

void AClimbingCrag::SetAtmosphere(bool bYosemite)
{
	if (auto* Sky = FindComponentByClass<UStaticMeshComponent>())
		Sky->SetWorldScale3D(FVector(bYosemite ? 34000. : 3000.));
	if (auto* Haze = FindComponentByClass<UExponentialHeightFogComponent>())
	{
		Haze->SetFogDensity(bYosemite ? .00183f : .00325f);
		Haze->SetFogHeightFalloff(bYosemite ? .005f : .019f);
		Haze->SetFogCutoffDistance(bYosemite ? 1460000.f : 138000.f);
	}
}

AClimbingCrag::AClimbingCrag()
{
	HallindenGranite = ConstructorHelpers::FObjectFinder<UMaterialInterface>(TEXT("/Game/Materials/M_Hallinden")).Object;
	HallerGranite = ConstructorHelpers::FObjectFinder<UMaterialInterface>(TEXT("/Game/Materials/M_Haller")).Object;
	ElCapGranite = ConstructorHelpers::FObjectFinder<UMaterialInterface>(TEXT("/Game/Materials/M_ElCap")).Object;
	Wingate = ConstructorHelpers::FObjectFinder<UMaterialInterface>(TEXT("/Game/Materials/M_Wingate")).Object;
	Rock = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Rock"));
	SetRootComponent(Rock);
	Rock->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Landscape = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Valley"));
	Landscape->SetupAttachment(Rock);
	Landscape->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Landscape->SetCastShadow(false);
	Chalk = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("RouteChalk"));
	Chalk->SetupAttachment(Rock);
	Chalk->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Chalk->SetCastShadow(false);
	Chalk->SetCullDistance(1400.f);
	Chalk->SetMaterial(0, ConstructorHelpers::FObjectFinder<UMaterialInterface>(TEXT("/Game/Materials/M_RouteChalk")).Object);
	SummitHardware = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("SummitBelays"));
	SummitHardware->SetupAttachment(Rock);
	SummitHardware->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SummitHardware->SetCastShadow(false);
	SummitHardware->SetMaterial(0, ConstructorHelpers::FObjectFinder<UMaterialInterface>(TEXT("/Game/Materials/M_Belay")).Object);
	// Only the close trees and understory need to cast dynamic shadows.
	Foliage = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Foliage"));
	Foliage->SetupAttachment(Rock);
	Foliage->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Foliage->SetMaterial(0, ConstructorHelpers::FObjectFinder<UMaterialInterface>(TEXT("/Game/Materials/M_Foliage")).Object);
}

void AClimbingCrag::Build(UMaterialInterface* Material, UMaterialInterface* TerrainMaterial)
{
	LocalGranite = UMaterialInstanceDynamic::Create(Material, this);
	Terrain = UMaterialInstanceDynamic::Create(TerrainMaterial, this);
	BuildLevel(false);
}

void AClimbingCrag::BuildLevel(bool bKeepLandscape)
{
	using namespace Crag;
	// One value for both eyes and every draw. On Frame, reading this from
	// per-primitive data could swap veining and shadow maps as visibility changed.
	const float Phase = float(CragOf(ClimbLevel));
	LocalGranite->SetScalarParameterValue(TEXT("WeatheringPhase"), Phase);
	Terrain->SetScalarParameterValue(TEXT("WeatheringPhase"), Phase);
	Rock->ClearAllMeshSections();
	Starts.Reset();
	Bands.Reset();
	RockTiles.Reset();
	// The lesson replaces four of the slab's seams. Both the forest and
	// the scree use CragOf, but summit triangles point into the new wall.
	if (bKeepLandscape)
	{
		for (auto& Pair : WalkMap.Cells)
		{
			Pair.Value.Triangles[FCragWalk::Summit].Reset();
			Pair.Value.Triangles[FCragWalk::Outcrops].Reset();
		}
	}
	else
	{
		WalkMap.Cells.Reset();
		WalkMap.TerraceLip.Reset();
	}
	Stream.Reset();
	// DestroyComponent defers freeing CPU geometry until GC. Release the
	// retiring wall before allocating the next one, even on quick returns.
	auto RemoveTiles = [](TArray<TObjectPtr<UProceduralMeshComponent>>& Pieces)
	{
		for (auto& Piece : Pieces)
		{
			Piece->ClearAllMeshSections();
			Piece->DestroyComponent();
		}
		Pieces.Reset();
	};
	RemoveTiles(Tiles);
	RemoveTiles(PitchFaces);
	UMaterialInterface* Material = LocalGranite;
	if (ClimbLevel == EClimbLevel::Hallinden) Material = HallindenGranite;
	if (ClimbLevel == EClimbLevel::Haller) Material = HallerGranite;
	const bool bYosemite = IsElCap(ClimbLevel);
	const bool bCreek = ClimbLevel == EClimbLevel::IndianCreek;
	if (bCreek) Material = Wingate;
	// The eastern buttress recedes well behind the back of the summit
	// slab. Keep the whole 24 m of ground behind the base of The Snout.
	WalkMap.Reach = ClimbLevel == EClimbLevel::Haller ? 8200. : FCragWalk::Radius;
	WalkMap.MaxX = bYosemite ? 2400. : 800.;
	SetAtmosphere(bYosemite || bCreek || ClimbLevel == EClimbLevel::Josemity);
	if (ClimbLevel == EClimbLevel::Josemity)
	{
		// One continuous folded surface from the stance to the cap.
		FSurface Cliff;
		auto& Band = Bands.AddDefaulted_GetRef();
		Band.Tile = Rock;
		Josemity::Carve(Cliff, Band, WalkMap);
		Cliff.Upload(Rock, ElCapGranite);
		Josemity::Canyon(Landscape, Foliage, Terrain, ElCapGranite, WalkMap);
		BuildStarts(ElCapGranite);
		BuildChalk();
		BuildFinishes(ElCapGranite);
		return;
	}
	if (bYosemite)
	{
		BuildElCap(Terrain);
		BuildStarts(ElCapGranite);
		BuildChalk();
		BuildFinishes(ElCapGranite);
		return;
	}

	// Keep the original bed heights and add new, irregular intervals above
	// them. Band boundaries include the standing ledges and the final rim.
	TArray<float> Ends{Height};
	if (ClimbLevel == EClimbLevel::Hallinden)
		Ends.Append({1750.f, ClimbLedges::Heights[1], 3490.f, 3850.f, ClimbLedges::Heights[2], 5250.f, Hallinden::HighPoint});
	else if (ClimbLevel == EClimbLevel::Haller)
		Ends.Append({1750.f, 2600.f, 3400.f, 4200.f, 4900.f, Haller::HighPoint});
	else if (bCreek)
		Ends = {1080.f, 2040.f, 3000.f, 3900.f, 4800.f, IndianCreek::HighPoint};
	else if (ClimbLevel == EClimbLevel::RavensEdge)
		Ends.Add(Height + 700.f);

	FRandomStream Random(319 + 93 * int32(ClimbLevel));
	TSet<FIntPoint> Placed;
	TArray<float> Joints(Levels, UE_ARRAY_COUNT(Levels));
	if (ClimbLevel == EClimbLevel::Greggered)
	{
		Ends[0] = Greggered::HighPoint;
		Greggered::Beds(Joints);
	}
	for (int32 I = 0; I < Ends.Num(); ++I)
	{
		if (bCreek) IndianCreek::Beds(Joints, I ? Ends[I - 1] : 0.f, Ends[I]);
		else if (I > 0) UpperJoints(Joints, ClimbLevel, Ends[I - 1], Ends[I], Random);

		FSurface Cliff, Distant;
		if (CragOf(ClimbLevel) == EClimbLevel::BirchSlab) Cliff.Tint = FLinearColor(1.23f, 1.38f, 1.2f);
		if (ClimbLevel == EClimbLevel::RavensEdge) Cliff.Tint = FLinearColor(.57f, .8f, 1.03f);
		const FWallSides Sides = Wall(Cliff, ClimbLevel, Joints, Ends.Last());
		FClimbBand& Band = Bands.AddDefaulted_GetRef();
		Band.Rows = (Joints.Num() - 1) * RowsPerBed;
		Band.LipStride = I == Ends.Num() - 1 ? Stride : IsLedge(ClimbLevel, Ends[I]) ? LedgeStride : 0;
		Band.Bottom = Cliff.Section.ProcVertexBuffer[HalfColumns].Position.Z;
		Band.Top = Cliff.Section.ProcVertexBuffer[Band.Rows * Stride + HalfColumns + MouthColumn].Position.Z;
		IndexFace(Cliff.Section, Band, ClimbLevel);
		SwedishGranite::Outcrops(Cliff, Band, ClimbLevel);
		if (I == 0) GroundCover(Cliff, ClimbLevel, bKeepLandscape ? nullptr : &WalkMap);
		if (I == Ends.Num() - 1)
		{
			const int32 Start = Band.Rows * (Stride - 1) * 6;
			WalkMap.Index(Cliff.Section, FCragWalk::Summit, Start, Start + ShelfRows * (Stride - 1) * 6);
		}
		DistantWall(Distant, Cliff.Section, Band.Rows, Sides, ClimbLevel);
		if (!bCreek) Scatter(Cliff, Band, ClimbLevel, Ends.Num() > 1 ? &Placed : nullptr);
		IndexSplits(Cliff.Section, Band, ClimbLevel);
		// UE culls a whole primitive, not individual sections. Keep the
		// approach on the root and give each upper band its own bounds.
		Band.Tile = Rock;
		if (I > 0)
		{
			Band.Tile = NewObject<UProceduralMeshComponent>(this);
			Tiles.Add(Band.Tile);
			Band.Tile->SetupAttachment(Rock);
			Band.Tile->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		}
		Cliff.Section.bSectionVisible = Band.IsNear(163.);
		Distant.Section.bSectionVisible = !Cliff.Section.bSectionVisible;
		Cliff.Upload(Band.Tile, Material, 0);
		Distant.Upload(Band.Tile, Material, 1);
		if (I > 0) Band.Tile->RegisterComponent();
	}

	if (bCreek && !bKeepLandscape)
	{
		const auto& Top = Bands.Last();
		const auto* Back = Top.Surface().ProcVertexBuffer.GetData() + (Top.Rows + 1 + ShelfRows) * Stride;
		IndianCreek::Canyon(Landscape, Foliage, Material, WalkMap, {Back, Stride});
	}
	else if (!bKeepLandscape)
		BuildLandscape(Landscape, Foliage, Terrain, Material, CragOf(ClimbLevel), WalkMap, Bands);
	BuildStarts(Material);
	BuildChalk();
	BuildFinishes(Material);
}

void AClimbingCrag::UpdateDetail(double EyeZ)
{
	if (ClimbLevel == EClimbLevel::Josemity) return;
	if (Stream)
	{
		StreamElCap(EyeZ);
		return;
	}
	for (const FClimbBand& Band : Bands)
	{
		const bool bNear = Band.IsNear(EyeZ);
		if (Band.Tile->IsMeshSectionVisible(0) != bNear) Band.Tile->SetMeshSectionVisible(0, bNear);
		if (Band.Tile->IsMeshSectionVisible(1) == bNear) Band.Tile->SetMeshSectionVisible(1, !bNear);
	}
}

FVector AClimbingCrag::StandingBase(int32 Index) const
{
	if (ClimbLevel == EClimbLevel::IndianCreek)
	{
		const auto& S = IndianCreek::Survey()[Index ? IndianCreek::Star : IndianCreek::Lightning];
		return GetActorTransform().TransformPosition(S.Point(IndianCreek::Belays[Index]) + FVector(ClimbLedges::Inset, 0., 0.));
	}
	if (ClimbLevel == EClimbLevel::Haller)
	{
		const auto& Slot = Haller::Survey()[Index == ClimbLedges::CanapeStation ? Haller::Canape : Haller::Tor];
		return GetActorTransform().TransformPosition(Slot.Point(ClimbLedges::HallerWall[Index]) + FVector(ClimbLedges::Inset, 0., 0.));
	}
	float Y = 0.f;
	if (ClimbLevel == EClimbLevel::Hallinden)
	{
		if (Index == ClimbLedges::CornerStation) Y = Hallinden::Corner;
		if (Index == ClimbLedges::PrismasterStation) Y = Hallinden::Prismaster;
	}
	const FVector Lip = FClimbCrack::Nearest(Y, ClimbLevel).Point(ClimbLedges::For(ClimbLevel)[Index]);
	return GetActorTransform().TransformPosition(Lip) + FVector(ClimbLedges::Inset, 0., 0.);
}

void AClimbingCrag::SetClimbLevel(EClimbLevel NewLevel)
{
	if (NewLevel == ClimbLevel) return;
	const bool bKeepLandscape = CragOf(NewLevel) == CragOf(ClimbLevel);
	ClimbLevel = NewLevel;
	BuildLevel(bKeepLandscape);
}

FVector AClimbingCrag::CrackPoint(float Z) const
{
	return GetActorTransform().TransformPosition(FClimbCrack::Nearest(0., ClimbLevel).Point(Z));
}

// The guidebooks can sample the planned cliff line without constructing
// two more high-detail walls in the headset.
double AClimbingCrag::Skyline(double Y, EClimbLevel Level)
{
	if (Level == EClimbLevel::Josemity) return Josemity::Skyline(Y);
	if (Level == EClimbLevel::Greggered) return Greggered::Rim(Y);
	if (Level == EClimbLevel::IndianCreek) return IndianCreek::Rim(Y);
	if (Level == EClimbLevel::Haller) return Haller::Rim(Y);
	if (IsElCap(Level)) return ElCap::Height;
	if (Level == EClimbLevel::Hallinden)
	{
		// Invert the horizontal lean of the same columns that form the
		// mantle. The surveyed Y of a start can be ten metres from
		// the exit vertically above that column in the unshifted grid.
		float Low = Hallinden::WestEnd, High = Hallinden::EastEnd;
		for (int32 I = 0; I < 17; ++I)
		{
			const float Mid = .5f * (Low + High);
			const float HeightAtLip = Hallinden::SectionAt(Mid).Rim;
			if (Mid + Crag::Shear(Mid, HeightAtLip, Level).Y < Y) Low = Mid;
			else High = Mid;
		}
		return Hallinden::SectionAt(.5f * (Low + High)).Rim;
	}
	const double Z = Crag::SlabAt(Y, Level).Z;
	const double Extension = FClimbCrack::Nearest(0., Level).Height - Crag::SlabAt(0.f, Level).Z;
	const double Shoulder = FMath::SmoothStep(675., 1730., FMath::Abs(Y));
	return Z + Extension * (1. - .76 * Shoulder);
}

// Interpolate the actual lip, including the lower, irregular shoulders.
FVector AClimbingCrag::RimAt(double Y) const
{
	return RimAt(Y, Bands.Num() - 1);
}

FVector AClimbingCrag::RimAt(double Y, int32 BandIndex) const
{
	using namespace Crag;
	const FClimbBand& Band = Bands[BandIndex];
	const auto& V = Band.Surface().ProcVertexBuffer;
	const int32 Start = Band.Rows * Stride;
	int32 Lo = HalfColumns - Band.LipStride / 2, Hi = HalfColumns + Band.LipStride / 2;
	while (Hi - Lo > 1)
	{
		const int32 Mid = (Lo + Hi) / 2;
		if (RimPoint(V, Start, Mid, ClimbLevel).Y < Y) Lo = Mid;
		else Hi = Mid;
	}
	const FVector A = RimPoint(V, Start, Lo, ClimbLevel);
	const FVector B = RimPoint(V, Start, Hi, ClimbLevel);
	return B.Y > A.Y ? FMath::Lerp(A, B, FMath::Clamp((Y - A.Y) / (B.Y - A.Y), 0., 1.)) : A;
}

// Negative on the tread. Follow the rolled nose across the crack and
// measure diagonally around an end so corners don't grant two allowances.
double AClimbingCrag::LedgeOverhang(const FVector& Landing, const FVector& Position) const
{
	const bool bCorner = ClimbLevel == EClimbLevel::Haller || ClimbLevel == EClimbLevel::IndianCreek ||
		(ClimbLevel == EClimbLevel::Hallinden && (Landing.Z == Hallinden::CornerShelf.Z || Landing.Z == Hallinden::PrismasterShelf.Z));
	const int32 Index = Bands.IndexOfByPredicate([&](const FClimbBand& Band)
	{
		return Band.LipStride && Band.Top == Landing.Z;
	});
	if (!bCorner && Index == INDEX_NONE) return TNumericLimits<double>::Max();
	const double Y = FMath::Clamp(Position.Y, Landing.Y - ClimbLedges::HalfWidth, Landing.Y + ClimbLedges::HalfWidth);
	const double Front = (bCorner ? Landing.X - ClimbLedges::Inset : RimAt(Y, Index).X) - Position.X;
	const double Side = FMath::Abs(Position.Y - Landing.Y) - ClimbLedges::HalfWidth;
	return Front > 0. && Side > 0. ? FVector2D(Front, Side).Size() : FMath::Max(Front, Side);
}

bool AClimbingCrag::CeilingAt(const FVector& Position, FVector& Into, FPlane& Surface) const
{
	// A horizontal trace beneath a roof can hit the far lip metres away.
	// Trace through the nearby underside along the same axis as its slot.
	const bool bVisor = ClimbLevel == EClimbLevel::Josemity;
	if (!bVisor && ClimbLevel != EClimbLevel::Haller) return false;
	const auto& Slot = bVisor ? Josemity::RoofSlot() : Haller::RoofSlot();
	const auto Frame = Slot.Frame();
	const FVector Local = Frame.InverseTransformPosition(Position);
	if (!Slot.IsOpen(Local.Z) || FMath::Abs(Local.X) > 40.) return false;
	const FVector Axis = Frame.GetUnitAxis(EAxis::X);
	const FVector Mouth = Position - Local.X * Axis;
	const FVector Start = Mouth - 35. * Axis;
	FVector End = Mouth + 30. * Axis;
	bool bFound = false;
	VisitStone(FBox(Start.ComponentMin(End), Start.ComponentMax(End)), [&](const FVector& A, const FVector& B, const FVector& C)
	{
		FVector P, N;
		if (!FMath::SegmentTriangleIntersection(Start, End, A, B, C, P, N) || FMath::Abs(N | Axis) < .5) return;
		// Scale the plane so PlaneDot gives the distance along the insertion
		// axis, preserving tangential travel even on a rippled patch.
		Surface = FPlane(P, N / (N | Axis));
		Into = Axis;
		bFound = true;
		End = P;
	});
	return bFound;
}

const FClimbCrack* AClimbingCrag::CrossCrack(const FVector& Position, FCrossStorage* JointOwner) const
{
	const bool bVisor = ClimbLevel == EClimbLevel::Josemity;
	if ((bVisor || ClimbLevel == EClimbLevel::Haller) &&
		Position.Z >= (bVisor ? Josemity::Heel : Haller::RoofHeel) - 22. &&
		Position.Z <= (bVisor ? Josemity::Lip : Haller::RoofLip) + FClimbCrack::Depth)
	{
		const auto& Slot = bVisor ? Josemity::RoofSlot() : Haller::RoofSlot();
		const FVector P = Slot.Frame().InverseTransformPosition(Position);
		if (Slot.IsOpen(P.Z) && P.X >= -22. && P.X <= Slot.DepthAt(P.Z) &&
			FMath::Abs(P.Y - Slot.Point(P.Z).Y) < 10.) return &Slot;
	}
	const FClimbCrack* Best = nullptr;
	double Distance = UE_DOUBLE_BIG_NUMBER;
	for (const FClimbBand& Band : Bands)
	{
		if (Position.Z < Band.Bounds.Min.Z - 8. || Position.Z > Band.Bounds.Max.Z + 8.) continue;
		for (const FCrossJoint& Run : *Band.Splits)
		{
			const FVector Margin = Run.LocalFrame ? FVector(22., 7., .01) : FVector(22., .01, 7.);
			if (!Run.Bounds.ExpandBy(Margin).IsInsideOrOn(Position)) continue;
			const FClimbCrack& Crack = Run.Crack;
			const FVector P = Crack.Frame().InverseTransformPosition(Position);
			const double Along = P.Z;
			if (!Crack.IsOpen(Along)) continue;
			const FVector2D Edges = Crack.Section(P.X, Along);
			const double Offset = FMath::Abs(P.Y - .5 * (Edges.X + Edges.Y));
			if (Offset >= .5 * (Edges.Y - Edges.X) + 6.) continue;
			const double Inset = Crack.Inset(P);
			if (Inset < -22. || Inset > Crack.DepthAt(Along) + .75) continue;
			// A corner can offer several openings. Prefer the one
			// entered already, then the nearest visible mouth.
			const double Score = Offset + .35 * FMath::Max(0., -Inset);
			if (Score < Distance)
			{
				Distance = Score;
				Best = &Crack;
				if (JointOwner && Stream) *JointOwner = Band.Splits;
			}
		}
	}
	if (Best)
	{
		// Prefer a hand or head actually inside the continuous bank over a
		// nearby dimple. A short break may also end right at this bank.
		const auto& Bank = FClimbCrack::NearestAt(Position, ClimbLevel);
		const double Depth = Bank.Inset(Position);
		if (Depth >= -14. && Depth < Bank.DepthAt(Position.Z) && Bank.IsOpen(Position.Z))
		{
			const FVector2D Opening = Bank.Section(Position.X, Position.Z);
			if (Position.Y >= Opening.X && Position.Y <= Opening.Y &&
				FMath::Abs(Position.Y - .5 * (Opening.X + Opening.Y)) + .35 * FMath::Max(0., -Depth) <= Distance)
				return nullptr;
		}
	}
	return Best;
}

const FClimbCrack& AClimbingCrag::CrackAt(const FVector& Position) const
{
	if (const FClimbCrack* Cross = CrossCrack(Position)) return *Cross;
	return FClimbCrack::NearestAt(Position, ClimbLevel);
}

void FRockFrontTile::AddTriangle(const FVector& A, const FVector& B, const FVector& C)
{
	// Conservative rasterization in YZ. Test each expanded pixel against
	// the three triangle edges, then bound X using the plane and vertices.
	constexpr double Radius = .55;
	constexpr double Half = .5 + Radius;
	const int32 Y0 = Key.X * Size, Z0 = Key.Y * Size;
	const int32 Left = FMath::Max(0, FMath::FloorToInt(FMath::Min3(A.Y, B.Y, C.Y) - Radius) - Y0);
	const int32 Right = FMath::Min(Size - 1, FMath::FloorToInt(FMath::Max3(A.Y, B.Y, C.Y) + Radius) - Y0);
	const int32 Low = FMath::Max(0, FMath::FloorToInt(FMath::Min3(A.Z, B.Z, C.Z) - Radius) - Z0);
	const int32 High = FMath::Min(Size - 1, FMath::FloorToInt(FMath::Max3(A.Z, B.Z, C.Z) + Radius) - Z0);
	if (Left > Right || Low > High) return;
	const FVector N = (B - A) ^ (C - A);
	const double MinX = FMath::Min3(A.X, B.X, C.X);
	const double Sign = N.X < 0. ? -1. : 1.;
	const double Inv = FMath::Abs(N.X) > 1.e-9 ? 1. / N.X : 0.;
	const double BaseX = Inv ? A.X - Half * (FMath::Abs(N.Y) + FMath::Abs(N.Z)) * FMath::Abs(Inv) : MinX;
	auto Outside = [Sign](const FVector& U, const FVector& V, double Y, double Z)
	{
		const double DY = V.Y - U.Y, DZ = V.Z - U.Z;
		return Sign * (DY * (Z - U.Z) - DZ * (Y - U.Y)) < -Half * (FMath::Abs(DY) + FMath::Abs(DZ));
	};
	for (int32 J = Low; J <= High; ++J)
	for (int32 I = Left; I <= Right; ++I)
	{
		const double Y = Y0 + I + .5, Z = Z0 + J + .5;
		if (Outside(A, B, Y, Z) || Outside(B, C, Y, Z) || Outside(C, A, Y, Z)) continue;
		const double X = BaseX - ((Y - A.Y) * N.Y + (Z - A.Z) * N.Z) * Inv;
		Front[J][I] = FMath::Min(Front[J][I], float(FMath::Max(MinX, X)));
	}
}

void AClimbingCrag::VisitStone(const FBox& Box,
	TFunctionRef<void(const FVector&, const FVector&, const FVector&)> Triangle) const
{
	using namespace Crag;
	VisitFace(Bands, Box, true, [&](const auto& V, int32 Start, int32 Count, int32 PitchU)
	{
		for (int32 Row = 0; Row < Count; ++Row)
		{
			const int32 A = Start + PitchU * Row;
			Triangle(V[A].Position, V[A + 1].Position, V[A + PitchU + 1].Position);
			Triangle(V[A].Position, V[A + PitchU + 1].Position, V[A + PitchU].Position);
		}
	});
	VisitParts(Bands, Box, [&](const auto& Surface, const FStonePart& Part)
	{
		PartTriangles(Surface, Part, [&](const auto& A, const auto& B, const auto& C)
		{
			Triangle(A.Position, B.Position, C.Position);
		});
	});
	VisitChips(Bands, Box, [&](const auto& V, const FClimbChip& Chip)
	{
		ChipTriangles(V, Chip, [&](const auto& A, const auto& B, const auto& C)
		{
			Triangle(A.Position, B.Position, C.Position);
		});
	});
}

const FRockFrontTile& AClimbingCrag::FrontTile(int32 Y, int32 Z) const
{
	using namespace Crag;
	// A full 1 cm map of Lindhallen would be ~80 MB. Cache only the tiles
	// the rope and hardware visit.
	constexpr int32 Slots = 2048, N = FRockFrontTile::Size;
	if (RockTiles.IsEmpty()) RockTiles.SetNum(Slots);
	const FIntPoint Key(Y >> FRockFrontTile::Shift, Z >> FRockFrontTile::Shift);
	// The single-pitch hash aliases every five tiles across and 103
	// tiles up. On a near-vertical 55 m lead this can evict the entire
	// line each frame. Group four adjacent columns per height on Captain Rock
	// so 81.92 m of rope can share the same 2048 slots without wrapping.
	const uint32 Index = Stream ? 4u * uint32(Key.Y) + (uint32(Key.X) & 3u)
		: uint32(Key.X) * 389u + uint32(Key.Y);
	FRockFrontTile& Tile = RockTiles[Index & (Slots - 1)];
	if (Tile.Key == Key) return Tile;
	Tile.Key = Key;
	Tile.Nearest = MAX_flt;
	for (auto& Row : Tile.Front) for (float& X : Row) X = MAX_flt;
	const int32 Y0 = Key.X * N, Z0 = Key.Y * N;
	const FBox Box = FBox::BuildAABB(FVector(0., Y0 + N / 2, Z0 + N / 2), FVector(UE_BIG_NUMBER, N / 2 + .55, N / 2 + .55));
	VisitStone(Box, [&](const FVector& A, const FVector& B, const FVector& C) { Tile.AddTriangle(A, B, C); });
	if (Stream) AddDistantTriangles(Tile, Box);
	// The face index intentionally omits the internal walls of vertical
	// slots. Bridge only these gaps and leave the air above the rim open.
	for (int32 J = 0; J < N; ++J)
	{
		// Follow the local centre of a meander, not the nominal route Y.
		// Most rows have no gaps and need no crack-profile lookup.
		bool bSampled = false;
		float Bridge = MAX_flt;
		for (int32 I = 0; I < N; ++I)
		{
			float& X = Tile.Front[J][I];
			if (X == MAX_flt && !bSampled)
			{
				const FVector P(0., Y0 + I + .5, Z0 + J + .5);
				const auto& Seam = FClimbCrack::NearestAt(P, ClimbLevel);
				const FVector Mouth = Seam.Point(P.Z);
				if (P.Z >= Seam.BaseZ && P.Z <= Seam.Height && FMath::Abs(P.Y - Mouth.Y) < N) Bridge = Mouth.X;
				bSampled = true;
			}
			if (X == MAX_flt) X = Bridge;
			Tile.Nearest = FMath::Min(Tile.Nearest, X);
		}
	}
	return Tile;
}

// Most columns have just one exterior surface. Under an exfoliation
// sheet a ray crosses the outside, the back of the blade and the main
// wall. Measure those intersections on the currently loaded triangles.
bool AClimbingCrag::FlakeGap(const FVector& Position, FVector2D& Gap) const
{
	if (!Stream) return false;
	const auto* Leaf = ElCap::FlakeAt(ClimbLevel, Position.Z);
	if (!Leaf) return false;
	const FVector Local = GetActorTransform().InverseTransformPosition(Position);
	const auto& Seam = ElCap::Survey(ClimbLevel)[ElCap::Main];
	const double Across = Leaf->Bank * (Local.Y - Seam.Point(Local.Z).Y);
	if (Across < 5. || Across > 160.) return false;
	TArray<double, TInlineAllocator<8>> In, Out;
	const FBox Ray = FBox::BuildAABB(Local, FVector(UE_BIG_NUMBER, .001, .001));
	VisitStone(Ray, [&](const FVector& A, const FVector& B, const FVector& C)
	{
		const FVector PA = A - Local, PB = B - Local, PC = C - Local;
		const double WA = (PB ^ PC).X, WB = (PC ^ PA).X, WC = (PA ^ PB).X;
		const double Area = WA + WB + WC;
		if (FMath::Abs(Area) < UE_DOUBLE_SMALL_NUMBER) return;
		if (Area < 0. ? FMath::Max3(WA, WB, WC) > UE_DOUBLE_SMALL_NUMBER :
			FMath::Min3(WA, WB, WC) < -UE_DOUBLE_SMALL_NUMBER) return;
		(Area > 0. ? In : Out).Add((WA * A.X + WB * B.X + WC * C.X) / Area);
	});
	// A back face in isolation cannot support a climber. Require solid
	// granite in front, and stop at the very next wall behind each exit.
	double Widest = 5.;
	for (double Back : Out)
	{
		bool bFront = false;
		double Rear = UE_DOUBLE_BIG_NUMBER;
		for (double Hit : In)
		{
			if (Hit < Back - 2.) bFront = true;
			if (Hit > Back + .01) Rear = FMath::Min(Rear, Hit);
		}
		if (!bFront || Rear - Back <= Widest || Rear - Back > 85.) continue;
		Widest = Rear - Back;
		Gap = {Back, Rear};
	}
	return Widest > 5.;
}

double AClimbingCrag::RockFront(const FVector& Point) const
{
	const int32 Y = FMath::FloorToInt(Point.Y), Z = FMath::FloorToInt(Point.Z);
	const double Front = FrontTile(Y, Z).Front[Z & FRockFrontTile::Mask][Y & FRockFrontTile::Mask];
	FVector2D Gap;
	if (Point.X > Front && FlakeGap(Point, Gap) && Point.X > Gap.X + .55) return Gap.Y;
	return Front;
}

double AClimbingCrag::RopeIntrusion(const FVector& A, const FVector& B, double& Along) const
{
	// Grid traversal in the wall plane. Reject an entire tile when even
	// the deepest end of the link clears its most projecting rock.
	const FVector D = B - A;
	constexpr double Radius = .55;
	const double MaxX = FMath::Max(A.X, B.X) + Radius;
	int32 Y = FMath::FloorToInt(A.Y), Z = FMath::FloorToInt(A.Z);
	const int32 EndY = FMath::FloorToInt(B.Y), EndZ = FMath::FloorToInt(B.Z);
	const int32 SY = D.Y < 0. ? -1 : 1, SZ = D.Z < 0. ? -1 : 1;
	const double DY = Y == EndY ? 0. : 1. / D.Y, DZ = Z == EndZ ? 0. : 1. / D.Z;
	double T = 0., Push = 0.;
	Along = 0.;
	while (T < 1.)
	{
		const FRockFrontTile& Tile = FrontTile(Y, Z);
		const bool bClear = Tile.Nearest >= MaxX - Push;
		if (bClear && (EndY >> FRockFrontTile::Shift) == Tile.Key.X && (EndZ >> FRockFrontTile::Shift) == Tile.Key.Y) break;
		const int32 Mask = bClear ? FRockFrontTile::Mask : 0;
		const int32 NextY = SY > 0 ? (Y | Mask) + 1 : Y & ~Mask;
		const int32 NextZ = SZ > 0 ? (Z | Mask) + 1 : Z & ~Mask;
		const double TY = Y == EndY ? 1. : (NextY - A.Y) * DY;
		const double TZ = Z == EndZ ? 1. : (NextZ - A.Z) * DZ;
		const double Boundary = FMath::Min(TY, TZ);
		const double Exit = Boundary >= 1. - 1.e-10 ? 1. : Boundary;
		if (!bClear)
		{
			double Deep = D.X > 0. ? Exit : T;
			const double Front = Tile.Front[Z & FRockFrontTile::Mask][Y & FRockFrontTile::Mask];
			double Hit = A.X + Deep * D.X + Radius - Front;
			if (Hit > Push && Stream && ElCap::FlakeAt(ClimbLevel, Z))
			{
				const FVector P = A + D * Deep;
				FVector2D Gap;
				if (FlakeGap(P, Gap) && P.X > Gap.X + Radius)
				{
					// A strand normal to the face may cross the whole
					// blade within one YZ cell. Check the last point in
					// solid rock as well as the end in the air behind it.
					Hit = P.X + Radius - Gap.Y;
					if (FMath::Abs(D.X) > UE_DOUBLE_SMALL_NUMBER && Gap.X + 2. * Radius - Front > Hit)
					{
						const double Back = (Gap.X + Radius - A.X) / D.X;
						if (Back >= T && Back <= Exit)
						{
							Deep = Back;
							Hit = Gap.X + 2. * Radius - Front;
						}
					}
				}
			}
			if (Hit > Push)
			{
				Push = Hit;
				Along = Deep;
			}
		}
		// At a diagonal corner the half-open cell containing the exact
		// crossing may be neither neighbour. Include that point, also
		// when skipping an air tile or ending exactly on a grid line.
		if ((Exit >= 1. && (Y != EndY || Z != EndZ)) ||
			(SY != SZ && (bClear || FMath::Abs(TY - TZ) < 1.e-9)))
		{
			const FVector Cross = Exit >= 1. ? B : A + D * Exit + FVector(0., 1.e-9, 1.e-9);
			const double Hit = Cross.X + Radius - RockFront(Cross);
			if (Hit > Push) { Push = Hit; Along = Exit; }
		}
		if (Exit >= 1.) break;
		// A tile skip can cross cells on both axes. Bias the exact boundary
		// into the next tile even for a run in the negative direction.
		// Treat roundoff at a shared corner as one event. The other
		// coordinate can never go back to a cell already traversed.
		if (TY <= Exit + 1.e-10 && Y != EndY) Y = NextY - (SY < 0);
		else if (bClear && Y != EndY)
		{
			const int32 Cell = FMath::FloorToInt(A.Y + Exit * D.Y + SY * 1.e-9);
			Y = SY > 0 ? FMath::Clamp(Cell, Y, EndY) : FMath::Clamp(Cell, EndY, Y);
		}
		if (TZ <= Exit + 1.e-10 && Z != EndZ) Z = NextZ - (SZ < 0);
		else if (bClear && Z != EndZ)
		{
			const int32 Cell = FMath::FloorToInt(A.Z + Exit * D.Z + SZ * 1.e-9);
			Z = SZ > 0 ? FMath::Clamp(Cell, Z, EndZ) : FMath::Clamp(Cell, EndZ, Z);
		}
		T = Exit;
	}
	return Push;
}

double AClimbingCrag::FaceDepth(const FVector& Position) const
{
	FClimbContact Surface;
	if (FindSloper(Position, Surface, true)) return Surface.Point.X;
	if (Stream)
	{
		// Closed seams still set the depth of the enclosing rock. Nominal
		// start positions can be metres away from the seam above a traverse.
		const auto Slots = ElCap::Survey(ClimbLevel);
		const FClimbCrack* Best = &Slots[ElCap::Main];
		double Closest = UE_DOUBLE_BIG_NUMBER;
		for (const auto& Slot : Slots)
		{
			const double Distance = FMath::Abs(Slot.Point(Position.Z).Y - Position.Y);
			if (Distance < Closest)
			{
				Closest = Distance;
				Best = &Slot;
			}
		}
		return Best->MouthX(Position.Z);
	}
	// Keep the eyes in front of the crack even when the ray goes inside.
	const FClimbCrack& Crack = FClimbCrack::NearestAt(Position, ClimbLevel);
	if (FMath::Abs(Position.Y - Crack.Point(Position.Z).Y) < 14.) return Crack.MouthX(Position.Z);
	return RimAt(Position.Y).X;
}

bool AClimbingCrag::IsSteepOverhang(const FClimbContact& Entry) const
{
	// +X in a roof slot points into the ceiling. Measuring along world Z
	// here could sample the wall behind the player or the far side of the lip.
	const double MinUp = FMath::Sin(FMath::DegreesToRadians(35.)) - UE_DOUBLE_SMALL_NUMBER;
	if (Entry.Cross && Entry.Cross->SlotFrame && !Entry.Cross->SlotFrame->GetRotation().IsIdentity())
		return Entry.Cross->SlotFrame->GetUnitAxis(EAxis::X).Z >= MinUp;

	// Measure across a hand span around the inserted pads. Follow the mouth
	// of a vertical seam, or the rock above and below a horizontal break.
	const FVector& P = Entry.Point;
	constexpr double Radius = 10.;
	double Run;
	if (Entry.Cross && !Entry.Cross->LoadsOverLip())
	{
		// An upright gap has a translated frame. Its mouth can still
		// lean out, and a short run may end within a hand span.
		const auto& Seam = *Entry.Cross;
		const double Mid = Seam.Frame().InverseTransformPosition(P).Z;
		const double Low = FMath::Max(0., Mid - Radius);
		const double High = FMath::Min(double(Seam.Height), Mid + Radius);
		if (High <= Low) return false;
		return FVector(High - Low, 0., Seam.MouthX(Low) - Seam.MouthX(High)).GetSafeNormal().Z >= MinUp;
	}
	if (Entry.Cross)
	{
		const FVector Up(0., 0., Radius);
		Run = FaceDepth(P - Up) - FaceDepth(P + Up);
	}
	else
	{
		const auto& Seam = FClimbCrack::NearestAt(P, ClimbLevel);
		Run = Seam.MouthX(P.Z - Radius) - Seam.MouthX(P.Z + Radius);
	}
	return FVector(2. * Radius, 0., Run).GetSafeNormal().Z >= MinUp;
}

FVector AClimbingCrag::IntoFace(const FVector& Position) const
{
	// Take the horizontal normal across a shoulder-width of rock. A single
	// triangle can be a shelf top, a crack wall or the side of a small chip.
	const FVector Across(0., 22., 0.);
	const double Left = FaceDepth(Position - Across);
	const double Right = FaceDepth(Position + Across);
	return FVector(2. * Across.Y, Left - Right, 0.).GetSafeNormal();
}

EClimbGrip AClimbingCrag::FindFaceGrip(const FTransform& Palm, bool bLeft, FClimbContact& Out) const
{
	return ProbeFace(Palm, bLeft, Out, true);
}

EClimbGrip AClimbingCrag::ProbeFace(const FTransform& Palm, bool bLeft, FClimbContact& Out, bool bAllowSloper,
	const FPlantedEdge* Occupied) const
{
	using namespace Crag;
	Out = {};
	// Discard blocked wrist poses before scoring the remaining candidates.
	if (Occupied && PalmsOverlap(Palm, Occupied->Palm)) return EClimbGrip::Free;
	const FTransform Frame = GetActorTransform();
	const FTransform Local = Palm.GetRelativeTransform(Frame);
	const FVector P = Local.GetLocation();
	if (P.Z < 8.) return EClimbGrip::Free;

	FFaceProbe Probe(Local, bLeft);
	const bool bLateral = Probe.Bearing.Y != 0.;
	const FBox Reach = FBox::BuildAABB(P, FVector(14.));
	// Keep each projecting piece separate. Two unrelated single finger
	// contacts cannot combine into a jug through the gap between them.
	FClimbContact Projecting;
	EClimbGrip OnStone = EClimbGrip::Free;
	auto Piece = [&](auto Triangles, bool bRecovery)
	{
		FFaceProbe Edge(Local, bLeft);
		Edge.Wall = Probe.Wall;
		Edge.Fragment(Triangles);
		FClimbContact Pads;
		const EClimbGrip Shape = Edge.Finish(Frame, bLeft, Pads, Occupied);
		if (Shape == EClimbGrip::Free) return;
		Pads.bOffRoute = bRecovery;
		if (bRecovery) Pads.Quality = FMath::Min(.44f, Pads.Quality);
		if (OnStone == EClimbGrip::Free || Pads.Quality > Projecting.Quality)
		{
			Projecting = Pads;
			OnStone = Shape;
		}
	};
	VisitParts(Bands, Reach, [&](const auto& S, const FStonePart& Part)
	{
		// Check the projecting faces and anything behind them, including
		// the original shelf where the tip of a plate meets the wall.
		Probe.Wall = this;
		Piece([&](auto Visit) { PartTriangles(S, Part, Visit); }, false);
	});
	VisitChips(Bands, Reach, [&](const auto& V, const FClimbChip& Chip)
	{
		Piece([&](auto Visit) { ChipTriangles(V, Chip, Visit); }, true);
	});
	// Require fingers reaching across the lip. A vertical blade pressed
	// against one bank has no purchase, even with the palm turned sideways.
	if (bLateral && Probe.Along.Y * Probe.Bearing.Y > .4)
		Probe.SampleBank(FClimbCrack::NearestAt(P, ClimbLevel), P);
	VisitFace(Bands, Reach, true, [&](const auto& V, int32 Start, int32 Count, int32 RowSize)
	{
		for (int32 Step = 0; Step < Count; ++Step)
		{
			const int32 Index = Start + Step * RowSize;
			const FVector& A = V[Index].Position;
			const FVector& B = V[Index + 1].Position;
			const FVector& C = V[Index + RowSize].Position;
			const FVector& D = V[Index + RowSize + 1].Position;
			if (!bLateral)
			{
				// Trace the roll out to the nose. A change of slope can
				// produce a bearing anywhere, on either side of a block.
				const bool bUp = Probe.Bearing.Z > 0.;
				const int32 Outward = bUp ? -RowSize : RowSize;
				int32 Lip = bUp ? Index : Index + RowSize;
				auto RollsIn = [&](int32 Edge)
				{
					const FVector L = V[Edge - Outward].Position - V[Edge].Position;
					const FVector R = V[Edge + 1 - Outward].Position - V[Edge + 1].Position;
					return L.X + R.X > .85 * (FMath::Abs(L.Z) + FMath::Abs(R.Z));
				};
				if (!RollsIn(Lip)) continue;
				const int32 Limit = bUp ? Start : Start + Count * RowSize;
				while (Lip != Limit && RollsIn(Lip + Outward)) Lip += Outward;
				const FVector& Left = V[Lip].Position;
				const FVector& Right = V[Lip + 1].Position;
				Probe.Sample(A, B, D, Left, Right);
				Probe.Sample(A, D, C, Left, Right);
				continue;
			}
			const int32 LipIndex = Index + (A.X + C.X > B.X + D.X ? 1 : 0);
			const FVector& Lip0 = V[LipIndex].Position;
			const FVector& Lip1 = V[LipIndex + RowSize].Position;
			Probe.Sample(A, B, D, Lip0, Lip1);
			Probe.Sample(A, D, C, Lip0, Lip1);
		}
	});
	EClimbGrip Grip = OnStone;
	if (OnStone == EClimbGrip::Free) Grip = Probe.Finish(Frame, bLeft, Out, Occupied);
	else Out = Projecting;
	if (Grip != EClimbGrip::Free)
	{
		// Fingers curling into a short cavity need headroom right through
		// the opening. Use the same walls that stop the cam lobes. Never
		// count a distant ceiling or a shallow divot as a pocket.
		if (Grip == EClimbGrip::Ledge && Out.DepthCm >= 2. && Out.FingerCount < 4)
		{
			const auto* Slot = CrossCrack(Frame.InverseTransformPosition(Out.Point));
			if (Slot && !Slot->SlotFrame && Slot->Height <= 10.)
			{
				int32 Enclosed = 0;
				for (int32 I = 0; I < 4; ++I)
				{
					if (Out.FingerDepth[I] <= 0.) continue;
					const FVector Pad = Slot->Frame().InverseTransformPosition(Frame.InverseTransformPosition(Out.Pads[I]));
					if (!Slot->IsOpen(Pad.Z) || Slot->Inset(Pad) < 1.4 || Slot->DepthAt(Pad.Z) < Slot->Inset(Pad)) continue;
					const FVector2D Gap = Slot->Section(Pad.X, Pad.Z);
					if (Gap.Y - Gap.X <= 5. && Pad.Y - Gap.X >= 1. && FMath::Abs(Pad.Y - Gap.Y) < .95) ++Enclosed;
				}
				Out.bFingerPocket = Enclosed == Out.FingerCount;
			}
		}
		return Grip;
	}

	return bAllowSloper && FindPalmSupport(Palm, Out) ? EClimbGrip::Sloper : EClimbGrip::Free;
}

// A palm needs a broad patch which can push upward. The vertex normal
// is smoothed for lighting, so measure the slope on both sides of the
// heel and across the width of the palm on the actual wall instead.
bool AClimbingCrag::FindPalmSupport(const FTransform& Palm, FClimbContact& Out) const
{
	FClimbContact Patch;
	if (!FindSloper(Palm.GetLocation(), Patch)) return false;
	const FTransform Frame = GetActorTransform();
	const FVector Up = Frame.GetUnitAxis(EAxis::Z);
	const FVector Across = Frame.GetUnitAxis(EAxis::Y);
	FClimbContact Above, Below, Left, Right;
	if (!FindSloper(Patch.Point + 2. * Up, Above) || !FindSloper(Patch.Point - 2. * Up, Below) ||
		!FindSloper(Patch.Point + 2.3 * Across, Right) || !FindSloper(Patch.Point - 2.3 * Across, Left))
		return false;
	const FVector N = ((Above.Point - Below.Point) ^ (Right.Point - Left.Point)).GetSafeNormal();
	if ((N | Up) < (Patch.bOffRoute ? .23 : .30) || (N | Patch.Normal) < .8) return false;
	for (const FVector& P : {Above.Point, Below.Point, Left.Point, Right.Point})
	{
		if (FMath::Abs((P - Patch.Point) | N) > .6) return false;
	}
	const double Clearance = (Palm.GetLocation() - Patch.Point) | N;
	if (Clearance < -.5 || Clearance > (Patch.bOffRoute ? 2.5 : 1.8)) return false;

	Patch.Normal = N;
	Patch.Tangent = (Palm.GetUnitAxis(EAxis::Y) ^ N).GetSafeNormal();
	Patch.Quality = Patch.SloperQuality(Palm.GetRotation());
	if (Patch.Quality <= 0.f) return false;
	// A smooth patch can sit just above the nose of a different plate.
	// A hard step under the heel would cut through the wrist. Beyond
	// the knuckles the fingers can extend to follow the changing slope.
	for (const double Run : {-FClimbingHand::WristToPalmCm, 4., 8., 11.})
	{
		const FVector Skin = Patch.Point + Run * Patch.Tangent;
		FClimbContact Obstacle;
		if (!FindSloper(Skin, Obstacle, true)) continue;
		const double Rise = (Obstacle.Point - Skin) | N;
		if (Run <= 4.)
		{
			if (Rise > .65) return false;
			continue;
		}
		const double Reach = ((Obstacle.Point - Patch.Point) | Patch.Tangent) - 4.;
		if (Rise <= .18) continue;
		const double Lift = FMath::RadiansToDegrees(FMath::Atan2(Rise - .18, Reach));
		if (Lift > 40.) return false;
		Patch.KnuckleLiftDegrees = FMath::Max(Patch.KnuckleLiftDegrees, float(Lift + 6.));
	}
	Out = Patch;
	return true;
}

float FClimbContact::SloperQuality(const FQuat& Orientation) const
{
	const double Press = -(Orientation.GetAxisX() | Normal);
	// A glancing wrist, the back of the hand and a karate chop all slip.
	if (Press < .36 || (Orientation.GetAxisZ() | Normal) < -.05 ||
		FMath::Abs(Orientation.GetAxisY() | Normal) > .55) return 0.f;
	return float(Press * Press) * (bOffRoute ? .46f : 1.f);
}

// Try a small amount of wrist flexion, keeping the wrist and the chosen
// side of the edge fixed. Every candidate must pass the same rock and
// finger-length tests as the player's original pose.
EClimbGrip AClimbingCrag::SeatFaceGrip(FTransform& Palm, bool bLeft, FClimbContact& Out,
	const FPlantedEdge* Occupied) const
{
	// Skip all five wrist poses in open air. Include the extra travel of
	// the assisted wrist on top of the original finger search radius.
	const FBox Reach = FBox::BuildAABB(GetActorTransform().InverseTransformPosition(Palm.GetLocation()), FVector(22.));
	if (!Bands.ContainsByPredicate([&](const FClimbBand& Band)
	{
		if (!Band.Bounds.Intersect(Reach)) return false;
		if (Band.Parts.ContainsByPredicate([&](const FStonePart& Part) { return Part.Bounds.Intersect(Reach); })) return true;
		return Band.Face.ContainsByPredicate([&](const FClimbStripGroup& Group)
		{
			return Group.Bounds.Intersect(Reach) && Group.Strips.ContainsByPredicate(
				[&](const FClimbStrip& Strip) { return Strip.Bounds.Intersect(Reach); });
		});
	}))
	{
		Out = {};
		return EClimbGrip::Free;
	}
	// Beyond both hands' combined reach even the assisted poses are clear.
	if (Occupied && FVector::DistSquared(Palm.GetLocation(), Occupied->Palm.GetLocation()) > FMath::Square(30.))
		Occupied = nullptr;
	EClimbGrip Best = ProbeFace(Palm, bLeft, Out, true, Occupied);
	const FTransform Raw = Palm;
	// Once the pads have entered an enclosed pocket, pitching the wrist
	// onto a wider ledge would drive the fingers through its ceiling.
	if (Out.bFingerPocket || (Best != EClimbGrip::Sloper && Out.Quality > .91f)) return Best;
	const bool bOnEdge = Best != EClimbGrip::Free && Best != EClimbGrip::Sloper;
	const FVector Wrist = Raw.GetLocation() - Raw.GetUnitAxis(EAxis::X) * FClimbingHand::WristToPalmCm;
	const FVector Bearing = Crag::FFaceProbe(Raw, bLeft).Bearing;
	const FVector Original = Out.Point;
	float Score = bOnEdge ? Out.Quality : .12f;
	for (double Degrees : {-7., 7., -14., 14.})
	{
		const FQuat Q = Raw.GetRotation() * FQuat(FVector::RightVector, FMath::DegreesToRadians(Degrees));
		const FTransform Candidate(Q, Wrist + Q.GetAxisX() * FClimbingHand::WristToPalmCm);
		if (Crag::FFaceProbe(Candidate, bLeft).Bearing != Bearing) continue;
		FClimbContact Test;
		// Assistance can curl fingers onto an edge, but only the tracked
		// palm can bear down on a sloper. Skip the unused palm traces.
		const EClimbGrip Grip = ProbeFace(Candidate, bLeft, Test, false, Occupied);
		if (Grip == EClimbGrip::Free || Test.FingerCount < 2) continue;
		// Reject another shelf, a different flake, or a palm inside stone.
		if (bOnEdge && FMath::Abs((Test.Point - Original) | Bearing) > 3.) continue;
		const float Value = Test.Quality - .006f * float(FMath::Abs(Degrees));
		if (Value <= Score) continue;
		FClimbContact Surface;
		if (FindSloper(Candidate.GetLocation(), Surface, true) &&
			Candidate.GetLocation().X > Surface.Point.X - .7) continue;
		Score = Value;
		Best = Grip;
		Palm = Candidate;
		Out = Test;
		Out.WristAxis = Raw.GetUnitAxis(EAxis::X);
	}
	return Best;
}

// Sample the exposed tops of the same rock sheets the fingers use.
// No foot trackers. Look for room to edge each shoe on the natural
// stance below the headset, allowing a step up with one foot.
EClimbRest AClimbingCrag::FootSupport(const FVector& Feet, bool bBraced) const
{
	using namespace StoneFoot;
	const FVector P = GetActorTransform().InverseTransformPosition(Feet);
	const FBox Reach(P - FVector(22., 60., 22.), P + FVector(82., 60., 34.));
	// Three neighbouring samples must belong to a continuous tread.
	// Keep the two shoes apart even when they share one wide ledge.
	FToes Toe;
	Crag::VisitFace(Bands, Reach, false, [&](const auto& V, int32 Start, int32, int32 Stride)
	{
		const auto& A = V[Start].Position;
		const auto& B = V[Start + 1].Position;
		const auto& C = V[Start + 3 * Stride].Position;
		const auto& D = V[Start + 3 * Stride + 1].Position;
		const double Width = B.Y - A.Y;
		if (Width < .01 || FMath::Abs(B.Z - A.Z) > .72 * Width ||
			FMath::Max(C.X - A.X, D.X - B.X) < Minimum) return;
		for (int32 Side : {0, 1})
		{
			const double Sign = Side ? 1. : -1.;
			const double Near = Sign * ((Side ? A.Y : B.Y) - P.Y);
			const double Far = Near + Width;
			const int32 First = FMath::Max(0, FMath::CeilToInt((Near - FirstToe) / Spacing));
			for (int32 I = First; I < Lanes && FirstToe + I * Spacing <= Far; ++I)
			{
				const double T = (P.Y + Sign * (FirstToe + I * Spacing) - A.Y) / Width;
				const FVector Lip = FMath::Lerp(A, B, T);
				if (!Reach.IsInsideOrOn(Lip)) continue;
				const FVector Back = FMath::Lerp(C, D, T);
				const double Depth = Back.X - Lip.X;
				if (Depth < Minimum || FMath::Abs(Back.Z - Lip.Z) > .50 * Depth ||
					FMath::Abs(Back.Y - Lip.Y) > 1.25 * Depth || Back.X < P.X - 5.) continue;
				// A deep but finger-height slot does not admit a shoe.
				const auto& Upper = V[Start + 5 * Stride].Position;
				const auto& Next = V[Start + 5 * Stride + 1].Position;
				const FVector Roof = FMath::Lerp(Upper, Next, T);
				if (Roof.Z < Lip.Z + 5. && Roof.X < Lip.X + 4.) continue;
				auto& Sample = Toe[Side][I];
				if (Depth > Sample.Depth) Sample = {Lip.X, Lip.Z, Depth, Back.Z - Lip.Z};
			}
		}
	});
	AddParts(Bands, P, Reach, Toe, [&](const FBox& Box, FBed Visit) { Crag::VisitFace(Bands, Box, true, Visit); });
	double Tread[2] = {};
	bool Corner[2] = {};
	for (int32 Side : {0, 1})
	{
		for (int32 I = 1; I < Lanes - 1; ++I)
		{
			const auto& A = Toe[Side][I - 1];
			const auto& B = Toe[Side][I];
			const auto& C = Toe[Side][I + 1];
			if (A.Part != B.Part || C.Part != B.Part) continue;
			const double Depth = FMath::Min3(A.Depth, B.Depth, C.Depth);
			if (Depth <= 0. || FMath::Abs(A.Z - B.Z) > 2.5 || FMath::Abs(C.Z - B.Z) > 2.5 ||
				FMath::Abs(A.X - B.X) > 6. || FMath::Abs(C.X - B.X) > 6.) continue;
			Tread[Side] = FMath::Max(Tread[Side], Depth);
			// In an inside corner the two faces turn toward the climber
			// as the shoes spread outward from the seam.
			Corner[Side] |= A.X - C.X > .8;
		}
	}
	const double Best = FMath::Max(Tread[0], Tread[1]);
	const double Other = FMath::Min(Tread[0], Tread[1]);
	if (Other >= 7. || (Best >= 9. && Other >= 4.)) return EClimbRest::Shelf;
	if (Corner[0] && Corner[1]) return EClimbRest::Corner;
	if (Stream && bBraced)
	{
		// In the flake a climber can oppose the rear wall with their
		// back. A dihedral needs two inward-facing patches for the shoes.
		FVector2D Gap;
		if (FlakeGap(Feet, Gap) && Gap.Y - Gap.X >= 38. && Gap.Y - Gap.X <= 72. &&
			P.X >= Gap.X + 8. && P.X <= Gap.Y - 8.) return EClimbRest::Corner;
		if (ElCap::CornerAt(ClimbLevel, P.Z).Amount > 0.f)
		{
			for (double Spread : {32., 40., 48.})
			{
				auto Opposes = [&](double Sign)
				{
					FClimbContact Shoe;
					if (!FindSloper(Feet + FVector(0., Sign * Spread, 0.), Shoe, true)) return false;
					return Shoe.Point.X > Feet.X - 20. && Shoe.Point.X < Feet.X + 66. &&
						Shoe.Normal.Y * Sign < -.35 && Shoe.Normal.Z > -.32;
				};
				if (Opposes(-1.) && Opposes(1.)) return EClimbRest::Corner;
			}
		}
	}
	// Without foot trackers, allow two secure hands to balance a high
	// step on one foot, or two small edges that don't quite oppose.
	if (bBraced && (Best >= 5.5 || Other > 0.)) return EClimbRest::Brace;
	return EClimbRest::None;
}

bool AClimbingCrag::FindSloper(const FVector& Palm, FClimbContact& Out, bool bTrace) const
{
	using namespace Crag;
	const FVector Local = GetActorTransform().InverseTransformPosition(Palm);
	if (Local.Z < 8. && !(Stream && bTrace)) return false;

	FVector2D Gap;
	const double RayStart = FlakeGap(Palm, Gap) && Local.X >= Gap.X ? Gap.X : -UE_DOUBLE_BIG_NUMBER;
	double Front = UE_DOUBLE_BIG_NUMBER;
	FVector Normal = FVector::ZeroVector;
	auto Intersect = [&](const FProcMeshVertex& A, const FProcMeshVertex& B, const FProcMeshVertex& C)
	{
		// Signed areas in YZ reject back faces and give the barycentric weights.
		const FVector PA = A.Position - Local, PB = B.Position - Local, PC = C.Position - Local;
		const double WA = (PB ^ PC).X, WB = (PC ^ PA).X, WC = (PA ^ PB).X;
		const double Area = WA + WB + WC;
		if (Area < UE_DOUBLE_SMALL_NUMBER || FMath::Min3(WA, WB, WC) < -UE_DOUBLE_SMALL_NUMBER) return;
		const double X = (WA * A.Position.X + WB * B.Position.X + WC * C.Position.X) / Area;
		if (X < RayStart || X >= Front) return;
		Front = X;
		// Each vertex normal already averages the adjacent faces. Interpolating
		// keeps the palm angle continuous across mesh diagonals.
		Normal = ((WA * A.Normal + WB * B.Normal + WC * C.Normal) / Area).GetSafeNormal();
		// At a sharp fold, lighting normals may turn away even though
		// the ray hit a solid, front-facing triangle.
		if (Normal.X >= 0.) Normal = ((PC - PA) ^ (PB - PA)).GetSafeNormal();
	};
	const FBox Ray = FBox::BuildAABB(Local, FVector(UE_BIG_NUMBER, 0., 0.));
	VisitFace(Bands, Ray, false, [&](const auto& V, int32 Start, int32 Count, int32 RowSize)
	{
		for (int32 Step = 0; Step < Count; ++Step)
		{
			const int32 A = Start + Step * RowSize;
			Intersect(V[A], V[A + 1], V[A + RowSize + 1]);
			Intersect(V[A], V[A + RowSize + 1], V[A + RowSize]);
		}
	});
	VisitParts(Bands, Ray, [&](const auto& Surface, const FStonePart& Part)
	{
		PartTriangles(Surface, Part, Intersect);
	});
	const double Sheet = Front;
	VisitChips(Bands, Ray, [&](const auto& V, const FClimbChip& Chip)
	{
		ChipTriangles(V, Chip, Intersect);
	});
	const bool bChip = Front < Sheet;
	// The low buttresses beside the climb also stop feet and eyes. Only
	// trace them for clearance, never as handholds on the scenery.
	if (Stream && bTrace && Normal.X >= 0.)
	{
		const auto& Base = *Rock->GetProcMeshSection(0);
		const auto& V = Base.ProcVertexBuffer;
		const auto& Indices = Base.ProcIndexBuffer;
		for (int32 I : ElCapApproachTriangles(Local))
			Intersect(V[Indices[I]], V[Indices[I + 1]], V[Indices[I + 2]]);
	}
	if (Normal.X >= 0. || (!bTrace && (Front - Local.X > 8. || Local.X - Front > 5.))) return false;
	Out = {};
	Out.bOffRoute = bChip;
	Out.Point = GetActorTransform().TransformPosition({Front, Local.Y, Local.Z});
	Out.Normal = GetActorTransform().TransformVectorNoScale(Normal);
	return true;
}

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClimbEdgeTest, "TradDadVR.Climbing.EdgePurchase",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FClimbEdgeTest::RunTest(const FString& Parameters)
{
	using namespace Crag;
	// Trim the same horizontal shelf until it can only catch the tip of
	// the middle finger, then until no pad can get far enough over the lip.
	for (bool bLeft : {false, true})
	{
		const FTransform Palm(FRotator(60., 0., 0.), FVector(-5., 0., 0.));
		FClimbContact Hit;
		auto Shelf = [&](double HalfWidth, double ShelfDepth)
		{
			FFaceProbe Probe(Palm, bLeft);
			const double Y = Probe.Base[1].Y;
			const FVector A(0., Y - HalfWidth, 4.), B(0., Y + HalfWidth, 4.);
			const FVector C(ShelfDepth, A.Y, 4.), D(ShelfDepth, B.Y, 4.);
			Probe.Sample(A, B, D, A, B);
			Probe.Sample(A, D, C, A, B);
			if (HalfWidth < 1.) TestTrue(TEXT("Middle finger can reach the chip"), Probe.Hit.FingerDepth[1] > 0.f);
			return Probe.Finish(FTransform::Identity, bLeft, Hit);
		};
		TestTrue(TEXT("A broad shelf supports multiple loaded pads"),
			Shelf(5., 4.) == EClimbGrip::Ledge && Hit.FingerCount >= 2 && Hit.Quality > 0.f);
		const FClimbContact Reference = Hit;
		// Subdivide the same surface into strips narrower than a fingertip
		// and deliver triangles in reverse order without a tagged edge.
		FFaceProbe Fine(Palm, bLeft);
		Fine.Fragment([&](auto Visit)
		{
			const double Y = Fine.Base[1].Y;
			for (int32 J = 15; J >= 0; --J)
			{
				FProcMeshVertex A, B, C, D;
				A.Position = {J * .25, Y - 5., 4.};
				B.Position = {J * .25, Y + 5., 4.};
				C.Position = A.Position + FVector(.25, 0., 0.);
				D.Position = B.Position + FVector(.25, 0., 0.);
				Visit(A, D, C);
				Visit(A, B, D);
			}
		});
		TestTrue(TEXT("Triangle boundaries do not change the exposed lip"),
			Fine.Finish(FTransform::Identity, bLeft, Hit) == EClimbGrip::Ledge &&
			Hit.FingerCount == Reference.FingerCount && FMath::Abs(Hit.DepthCm - Reference.DepthCm) < .001f);
		TestTrue(TEXT("One finger alone cannot anchor the climber"),
			Shelf(.6, 4.) == EClimbGrip::Free && Hit.FingerCount == 0 && Hit.Quality == 0.f);
		TestTrue(TEXT("Brushing the rim with all four tips gives no leverage"),
			Shelf(5., .4) == EClimbGrip::Free && Hit.FingerCount == 0 && Hit.Quality == 0.f);
	}
	return true;
}

static bool TestDistantBand(FAutomationTestBase& Test, const FClimbBand& Band, EClimbLevel Level,
	const FProcMeshSection& Fine, const FProcMeshSection& Coarse, FVector (&LowerEnds)[2][2], bool bFirst)
{
	using namespace Crag;
	const auto& V = Fine.ProcVertexBuffer;
	const auto& Far = Coarse.ProcVertexBuffer;
	const auto& Indices = Coarse.ProcIndexBuffer;
	const int32 Rows = DistantRows(Band.Rows);
	const int32 Top = DistantTopStart(Band.Rows);
	const int32 FaceIndices = 6 * ((Rows - 1) * (DistantColumns.Count - 1) + Stride - 1);
	const bool bSummit = Band.LipStride == Stride;
	const int32 CapSize = Band.LipStride * ((bSummit ? ShelfRows : LedgeRows) + 1);
	const int32 Width = (bSummit ? ShelfRows : SideDepth) + 1;
	const int32 SideStart = Top + Stride + CapSize;
	const int32 FineSideStart = (Band.Rows + 1) * Stride + CapSize;
	const int32 GroundStart = SideStart + 2 * Width * (Rows + 1);
	const int32 FineGroundStart = FineSideStart + 2 * Width * (Band.Rows + 1);
	const int32 CapIndices = Band.LipStride ? 6 * (Band.LipStride - 1) * (bSummit ? ShelfRows : LedgeRows) : 0;
	const int32 FineFaceIndices = 6 * Band.Rows * (Stride - 1);
	const int32 GroundIndex = FaceIndices + CapIndices + 12 * Rows * (Width - 1);
	const int32 FineGroundIndex = FineFaceIndices + CapIndices + 12 * Band.Rows * (Width - 1);
	// The fine section alone carries the small off-route flakes as a suffix.
	const int32 ChipVertices = Band.Chips.Num() * FClimbChip::Width * (FClimbChip::Rows + 1);
	const int32 ChipIndices = Band.Chips.Num() * 6 * (FClimbChip::Width - 1) * FClimbChip::Rows;
	if (!Test.TestTrue(TEXT("Distant geometry has valid vertices, normals and indices"),
		Far.Num() >= GroundStart && Far.Num() - GroundStart == V.Num() - FineGroundStart - ChipVertices &&
		Indices.Num() >= GroundIndex && Indices.Num() % 3 == 0 &&
		Indices.Num() - GroundIndex == Fine.ProcIndexBuffer.Num() - FineGroundIndex - ChipIndices &&
		!Indices.ContainsByPredicate([&](uint32 I) { return !Far.IsValidIndex(I); }) &&
		!Far.ContainsByPredicate([](const FProcMeshVertex& P) { return P.Position.ContainsNaN() || !P.Normal.IsNormalized(); })))
		return false;

	// Check winding and coverage in grid coordinates. Real ledges can fold
	// back on themselves and a closed slot can have zero area in world space.
	auto GridPoint = [&](int32 I) -> FIntPoint
	{
		if (I < Stride) return {I, 0};
		if (I >= Top) return {I - Top, Rows};
		const auto& Layout = Level == EClimbLevel::Haller || Level == EClimbLevel::IndianCreek ? HallerColumns :
			Level == EClimbLevel::Hallinden ? MainWallColumns : DistantColumns;
		return {Layout.U[(I - Stride) % DistantColumns.Count], 1 + (I - Stride) / DistantColumns.Count};
	};
	int32 Area = 0;
	for (int32 I = 0; I < FaceIndices; I += 3)
	{
		const FIntPoint A = GridPoint(Indices[I]), B = GridPoint(Indices[I + 1]), C = GridPoint(Indices[I + 2]);
		const int32 TwiceArea = (B.X - A.X) * (C.Y - A.Y) - (B.Y - A.Y) * (C.X - A.X);
		if (TwiceArea <= 0 || FMath::Max3(A.X, B.X, C.X) >= Stride)
			return Test.TestTrue(TEXT("Distant face triangles point outwards and stay on the face"), false);
		Area += TwiceArea;
	}
	if (!Test.TestEqual(TEXT("Distant face covers the full grid"), Area, 2 * Rows * (Stride - 1))) return false;
	auto Unchanged = [&](int32 A, int32 B, int32 Count)
	{
		for (int32 I = 0; I < Count; ++I)
			if (V[A + I].Position != Far[B + I].Position || V[A + I].Normal != Far[B + I].Normal ||
				V[A + I].Color != Far[B + I].Color) return false;
		return true;
	};
	if (!Test.TestTrue(TEXT("Caps and ground cover retain their shape and shading"),
		Unchanged(FineSideStart - CapSize, SideStart - CapSize, CapSize) &&
		Unchanged(FineGroundStart, GroundStart, Far.Num() - GroundStart))) return false;
	for (int32 I = 0; I < CapIndices; ++I)
		if (Indices[FaceIndices + I] + (FineSideStart - SideStart) != Fine.ProcIndexBuffer[FineFaceIndices + I])
			return Test.TestTrue(TEXT("Cap indices address the same vertices"), false);
	for (int32 I = 0; I < Indices.Num() - GroundIndex; ++I)
		if (Indices[GroundIndex + I] + (FineGroundStart - GroundStart) != Fine.ProcIndexBuffer[FineGroundIndex + I])
			return Test.TestTrue(TEXT("Ground indices address the same vertices"), false);
	for (int32 Side : {0, 1})
	{
		const int32 Start = SideStart + Side * Width * (Rows + 1);
		const int32 FineStart = FineSideStart + Side * Width * (Band.Rows + 1);
		const int32 SideIndex = FaceIndices + CapIndices + Side * 6 * Rows * (Width - 1);
		if (!Test.TestTrue(TEXT("The two returns use opposite winding"),
			Indices[SideIndex + 1] == uint32(Start + (Side ? 1 : Width)))) return false;
		for (int32 Row = 0; Row <= Rows; ++Row)
		{
			const int32 FaceStart = Row ? Stride + (Row - 1) * DistantColumns.Count : 0;
			const int32 Count = Row == 0 || Row == Rows ? Stride : DistantColumns.Count;
			const auto& Corner = Far[Start + Row * Width].Position;
			if (!Corner.Equals(Far[FaceStart + Side * (Count - 1)].Position, .001))
				return Test.TestTrue(TEXT("Distant returns stay closed against the front face"), false);
		}
		for (int32 U = 0; U < Width; ++U)
			if (Far[Start + U].Position != V[FineStart + U].Position ||
				Far[Start + Width * Rows + U].Position != V[FineStart + Width * Band.Rows + U].Position)
				return Test.TestTrue(TEXT("Both details share every return boundary vertex"), false);
		for (int32 End : {0, 1})
		{
			const int32 I = Start + End * (Width - 1);
			if (!bFirst && !Far[I].Position.Equals(LowerEnds[Side][End], .001))
				return Test.TestTrue(TEXT("Front and rear corners meet the band below"), false);
			LowerEnds[Side][End] = Far[I + Width * Rows].Position;
		}
	}
	return true;
}

static bool TestHallinden(FAutomationTestBase& Test, const AClimbingCrag& Wall, const FProcMeshSection& Ridge,
	const FProcMeshSection& Woods)
{
	const auto Joints = FClimbCrack::All(EClimbLevel::Hallinden);
	for (int32 I : {0, 2, 4, 5, 7})
	{
		const auto& Slot = Joints[I];
		const FVector Exit = Slot.Point(Slot.Height);
		const FVector Rim = Wall.RimAt(Exit.Y);
		const double Outline = Wall.Skyline(Exit.Y, EClimbLevel::Hallinden);
		double Floor = 0.;
		const bool bWalk = Wall.WalkHeight(Exit + FVector(110., 0., 0.), true, Floor);
		if (!Test.TestTrue(FString::Printf(TEXT("Course %d reaches %s. Rim %s, skyline %.2f, walkable %d at %.2f"),
			I, *Exit.ToString(), *Rim.ToString(), Outline, int32(bWalk), Floor),
			Slot.Height - Slot.BaseZ == (I == 4 ? 6000.f : 5500.f) && Slot.IsOpen(Slot.Height) &&
			Rim.Equals(Exit, .01) && FMath::IsNearlyEqual(Outline, Exit.Z, 1.) &&
			bWalk && FMath::Abs(Floor - Exit.Z) < 20.))
			return false;
	}
	// Walk from the field to the wall. The outside cliffs are scenery,
	// so their summits must not be used for a route's mantle height.
	for (double X = -5500.; X <= -400.; X += 50.)
	{
		double Floor = 0.;
		if (!Wall.WalkHeight({X, 0., 0.}, false, Floor) || FMath::Abs(Floor) > 250.)
			return Test.TestTrue(TEXT("The approach across the field stays clear"), false);
	}
	for (int32 I : {5, 7})
	{
		const auto& Slot = Joints[I];
		FVector Feet = Slot.Point(Slot.BaseZ + 145.) - FVector(53., 0., 145.);
		double Ground;
		if (!Test.TestTrue(TEXT("Eastern routes start on the walkable sloping shelf"),
			Slot.BaseZ >= 800. && Wall.WalkHeight(Feet, false, Ground) && FMath::Abs(Ground - Slot.BaseZ) < 1. &&
			Wall.GroundHeight(Feet - FVector(1700., 0., 0.)) < Ground - 600.)) return false;
	}
	const FVector Step = Joints[7].Point(Joints[7].BaseZ + 1980.);
	bool bGrowth = false;
	for (const auto& Vertex : Woods.ProcVertexBuffer)
	{
		const FVector P = Vertex.Position - Step;
		if (!FMath::IsWithin(P.Z, -40., 70.) || !FMath::IsWithin(P.X, -300., 50.) || FMath::Abs(P.Y) > 300.) continue;
		if (FMath::Abs(P.Y) < 50.) return Test.TestTrue(TEXT("Plants leave the restart clear"), false);
		bGrowth = true;
	}
	if (!Test.TestTrue(TEXT("Soil pockets on the I Tredje Hand ledge carry plants"), bGrowth)) return false;
	double West = 0., East = 0., Foot = 0., Terrace = -10000.;
	for (const auto& Vertex : Ridge.ProcVertexBuffer)
	{
		const FVector& P = Vertex.Position;
		if (FMath::Abs(P.Y + 5500.) < 500.) West = FMath::Max(West, P.Z);
		if (FMath::Abs(P.Y - 5500.) > 500.) continue;
		East = FMath::Max(East, P.Z);
		if (P.X < -1000. && P.X > -1800.)
		{
			Foot = FMath::Min(Foot, P.Z);
			Terrace = FMath::Max(Terrace, P.Z);
		}
	}
	return Test.TestTrue(TEXT("The high right buttress stands behind a separate wooded cliff"),
		West > 3950. && East > West + 1500. && Terrace - Foot > 1800. && FMath::Abs(Terrace - Hallinden::CornerBase) < 150.);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClimbSloperTest, "TradDadVR.Climbing.SloperSurface",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FClimbSloperTest::RunTest(const FString& Parameters)
{
	using namespace Crag;
	UWorld* World = nullptr;
	for (const FWorldContext& Context : GEngine->GetWorldContexts())
	{
		if (Context.WorldType == EWorldType::Game) World = Context.World();
	}
	if (!TestNotNull(TEXT("Run in the game world"), World)) return false;
	TActorIterator<AClimbingCrag> Cliff(World);
	if (!TestTrue(TEXT("Crag has spawned"), bool(Cliff))) return false;
	const FTransform Frame = Cliff->GetActorTransform();
	const FVector IntoWall = Frame.GetUnitAxis(EAxis::X);
	FClimbContact Hit;
	auto* Rock = CastChecked<UProceduralMeshComponent>(Cliff->GetRootComponent());
	ON_SCOPE_EXIT { Cliff->SetClimbLevel(EClimbLevel::Hallinden); };
	for (EClimbLevel Level : {EClimbLevel::BirchSlab, EClimbLevel::RavensEdge, EClimbLevel::Hallinden})
	{
		Cliff->SetClimbLevel(Level);
		// Check the final uploaded sections after each level change. A stale
		// tree at an old summit would hang in open air above the next climb.
		const auto* Terrain = Cliff->Landscape->GetProcMeshSection(0);
		if (!TestNotNull(TEXT("Valley floor is present"), Terrain)) return false;
		bool bFields = false, bWater = false, bOpenWater = false, bSheltered = false, bExposed = false;
		for (const FProcMeshVertex& V : Terrain->ProcVertexBuffer)
		{
			if (V.UV1.X > 0.)
			{
				bFields = true;
				if (V.Position.Size2D() <= FCragWalk::Radius || V.UV0.X < 0. || V.UV0.X > 1. ||
					V.UV0.Y < 0. || V.UV0.Y > 1.)
					return TestTrue(TEXT("Field mapping stays beyond the approach and inside the atlas"), false);
			}
			if (V.UV1.Y > 0.)
			{
				bWater = true;
				bSheltered |= V.UV1.Y < .3;
				bExposed |= V.UV1.Y > .9;
				if (V.Normal.Z < .99) return TestTrue(TEXT("Water surface faces up"), false);
				bOpenWater |= Terrain->SectionLocalBox.Min.Z < V.Position.Z && V.Position.Z < 0.;
			}
		}
		const bool bCoastal = Level == EClimbLevel::RavensEdge;
		TestTrue(TEXT("Inland climbs overlook fields"), bFields == !bCoastal);
		TestTrue(TEXT("Only the coastal climb has a flooded inlet"), bWater == bCoastal && bOpenWater == bCoastal);
		TestTrue(TEXT("Sea shading covers both shelter and open water"), !bCoastal || (bSheltered && bExposed));
		const auto* Ridge = Cliff->Landscape->GetProcMeshSection(1);
		const auto* Woods = Cliff->Landscape->GetProcMeshSection(2);
		const auto* Plants = Cliff->Foliage->GetProcMeshSection(0);
		if (!TestTrue(TEXT("All landscape sections are present"), Ridge && Woods && Plants)) return false;
		auto* Stone = Level == EClimbLevel::Hallinden ? Cliff->HallindenGranite.Get() : Cliff->LocalGranite.Get();
		TestTrue(TEXT("Rock weathering and approach shadows use the same crag across draws"),
			Cliff->Landscape->GetMaterial(0) == Cliff->Terrain &&
			!Cliff->Terrain->HasCustomPrimitiveData() && !Cliff->LocalGranite->HasCustomPrimitiveData() &&
			Cliff->Terrain->K2_GetScalarParameterValue(TEXT("WeatheringPhase")) == float(Level) &&
			Cliff->LocalGranite->K2_GetScalarParameterValue(TEXT("WeatheringPhase")) == float(Level));
		if (!TestTrue(TEXT("Rock, summit and surrounding hills share this crag's granite"),
			Stone && Rock->GetMaterial(0) == Stone && Cliff->Landscape->GetMaterial(1) == Stone &&
			Cliff->SummitHardware->GetMaterial(1) == Stone && Cliff->Landscape->GetMaterial(3) == Stone &&
			Cliff->Bands.Last().Tile->GetMaterial(0) == Stone && Cliff->Bands.Last().Tile->GetMaterial(1) == Stone))
			return false;
		if (Level == EClimbLevel::Hallinden && !TestHallinden(*this, **Cliff, *Ridge, *Woods)) return false;
		const double Summit = FClimbCrack::Nearest(0., Level).Height;
		TestTrue(TEXT("Rock continues behind the summit and across both shoulders"),
			Ridge->SectionLocalBox.Max.X > 2400. && Ridge->SectionLocalBox.Min.Y < -4000. &&
			Ridge->SectionLocalBox.Max.Y > 4000. && Ridge->SectionLocalBox.Max.Z >= Summit);
#if WITH_EDITOR
		// Optional input for Tools/BakeApproach.py. Only export during an
		// explicit art bake, after placement and section generation are done.
		if (FParse::Param(FCommandLine::Get(), TEXT("ExportApproach")))
		{
			TArray<float> Data;
			const FProcMeshSection* Foot = Rock->GetProcMeshSection(0);
			if (!TestNotNull(TEXT("Approach rock section is present"), Foot)) return false;
			for (const FProcMeshSection* Patch : {Foot, Plants, Woods})
			{
				for (int32 I = 0; I < Patch->ProcIndexBuffer.Num(); I += 3)
				{
					const FVector P = Patch->ProcVertexBuffer[Patch->ProcIndexBuffer[I]].Position;
					if (P.X > 500. || P.X < -5100. || FMath::Abs(P.Y) > 4300. || P.Z > 2200.) continue;
					for (int32 J = I; J < I+3; ++J)
					{
						const auto& V = Patch->ProcVertexBuffer[Patch->ProcIndexBuffer[J]];
						Data.Append({float(V.Position.X), float(V.Position.Y), float(V.Position.Z),
							Patch == Foot ? -1.f : float(V.UV0.X), float(V.UV0.Y)});
					}
				}
			}
			const FString Path = FPaths::ProjectSavedDir() / FString::Printf(TEXT("Approach-%d.bin"), int32(Level));
			const auto Bytes = MakeArrayView(reinterpret_cast<const uint8*>(Data.GetData()), Data.Num() * int32(sizeof(float)));
			if (!TestTrue(TEXT("Exported approach triangles"), FFileHelper::SaveArrayToFile(Bytes, *Path))) return false;
		}
#endif
		TestTrue(TEXT("Near and distant foliage share a loaded material"), Cliff->Foliage->GetMaterial(0) &&
			Cliff->Foliage->GetMaterial(0) == Cliff->Landscape->GetMaterial(2));
		for (const auto* Patch : {Woods, Plants})
		{
			if (!TestTrue(TEXT("Vegetation has valid geometry"), !Patch->ProcIndexBuffer.IsEmpty() &&
				!Patch->ProcIndexBuffer.ContainsByPredicate([&](uint32 I) { return !Patch->ProcVertexBuffer.IsValidIndex(I); })))
				return false;
			for (const FProcMeshVertex& Vertex : Patch->ProcVertexBuffer)
			{
				const FVector& P = Vertex.Position;
				if (P.ContainsNaN() || Vertex.Normal.ContainsNaN() || (P.Size2D() < 4000. && P.Z > Summit + 1800.))
					return TestTrue(TEXT("Vegetation belongs to the current hillside"), false);
				if (FMath::Abs(P.Y) > 160. || P.Z < 90. || P.Z > Summit + 190.) continue;
				const FVector Axis = Cliff->CrackPoint(P.Z);
				if (FMath::Abs(P.Y - Axis.Y) < 70. && P.X > Axis.X - 110. && P.X < Axis.X + 115.)
					return TestTrue(TEXT("Trees leave the central climb clear"), false);
			}
		}
		FVector LowerEnds[2][2]{};
		for (int32 Part = 0; Part < Cliff->Bands.Num(); ++Part)
		{
			const auto& Band = Cliff->Bands[Part];
			const int32 Rows = Band.Rows;
			Cliff->UpdateDetail(.5 * (Band.Top + Band.Bottom));
			auto* Tile = Band.Tile;
			if (!TestTrue(TEXT("Each band has its own registered fine and distant pair"),
				Tile && Tile->IsRegistered() && Tile->GetNumSections() == 2 &&
				(Part == 0 ? Tile == Rock : Tile != Rock && Tile != Cliff->Bands[Part - 1].Tile))) return false;
			TestTrue(TEXT("Detail follows the climber"), Tile->IsMeshSectionVisible(0) &&
				!Tile->IsMeshSectionVisible(1));
			const auto* Surface = Tile->GetProcMeshSection(0);
			if (!TestNotNull(TEXT("Rock mesh has been built"), Surface)) return false;
			const auto& V = Surface->ProcVertexBuffer;
			const auto Cracks = FClimbCrack::All(Level);
			if (Level == EClimbLevel::Hallinden)
			{
				// Each shelf is part of a face band, so its tread uses
				// rock rows instead of the central ledges' separate caps.
				for (int32 Seam : {2, 7})
				{
					const auto* Stance = Hallinden::ShelfAt(Cracks[Seam].Y);
					if (!TestNotNull(TEXT("Local shelf on the surveyed seam"), Stance)) return false;
					if (Band.Bottom >= Stance->Bed || Band.Top <= Stance->Bed) continue;
					const int32 Centre = HalfColumns + MainWallSeams[Seam];
					int32 Row = 0;
					while (Row < Rows && V[Row * Stride + Centre].Position.Z < Stance->Z) Row += RowsPerBed;
					if (!TestTrue(TEXT("Changeover sits at the route's break"), Row + 3 < Rows &&
						V[Row * Stride + Centre].Position.Z == Stance->Z)) return false;
					for (int32 U = 0; U < Stride; ++U)
					{
						const double D = FMath::Abs(ColumnAt(U - HalfColumns, Level).Y - Stance->Y);
						if (D > 194.) continue;
						const int32 I = Row * Stride + U;
						if (D <= ClimbLedges::HalfWidth)
							TestTrue(TEXT("The belay stance has a full tread"), V[I + 3 * Stride].Position.X - V[I].Position.X > 86.);
						for (int32 J = I; J < I + 3 * Stride; J += Stride)
							TestTrue(TEXT("The rolled ledge never folds through the adjoining row"),
								V[J + Stride].Position.X > V[J].Position.X && V[J + Stride].Position.Z > V[J].Position.Z);
					}
				}
				int32 Fins = 0;
				double Worst = 0.;
				for (int32 U = 1; U + 1 < Stride; ++U)
				{
					if (FMath::Abs(ColumnAt(U - HalfColumns, Level).Offset) <= MouthColumn) continue;
					for (int32 R = 1; R < Rows; ++R)
					{
						const int32 D = R * Stride + U;
						for (int32 Step : {1, Stride})
						{
							const auto& P = V[D].Position;
							const double Spike = FMath::Abs(Fin(V[D - Step].Position, P, V[D + Step].Position, 3.));
							Worst = FMath::Max(Worst, Spike);
							if (Spike > 3.) ++Fins;
						}
					}
				}
				AddInfo(FString::Printf(TEXT("Narrow fins in band %d: %d, largest %.2f cm"), Part, Fins, Worst));
				TestTrue(TEXT("No long unsupported blade of rock"), Worst < 4.);
			}
			// Check the bearing edge across all mouths, excluding buried
			// vertices which can lean sideways below the surface.
			const bool bSummit = Part == Cliff->Bands.Num() - 1;
			for (int32 U = 1; U < Stride; ++U)
			{
				if (!bSummit && (!Band.LipStride || FMath::Abs(U - HalfColumns) > CentreRadius)) continue;
				const FVector A = RimPoint(V, Rows * Stride, U - 1, Level);
				const FVector B = RimPoint(V, Rows * Stride, U, Level);
				if (!TestTrue(FString::Printf(TEXT("Ordered rim on wall %d, band %d, column %d (%s to %s)"),
					int32(Level), Part, U, *A.ToString(), *B.ToString()),
					B.Y > A.Y || B.Equals(A, .001)))
					return false;
			}
			for (int32 I = 0; I < Cracks.Num(); ++I)
			{
				const FClimbCrack& Crack = Cracks[I];
				for (int32 Row = 0; Row <= Rows; Row += 7)
				{
					const int32 Centre = Row * Stride + HalfColumns + SeamColumns(Level)[I];
					const FVector Mouth = Crack.Point(V[Centre + MouthColumn].Position.Z);
					if (!TestTrue(TEXT("Crack entrance follows the 3D seam"),
						FMath::IsNearlyEqual(V[Centre + MouthColumn].Position.X, Mouth.X, .001))) return false;
					for (int32 Offset = 1; Offset <= MouthColumn; ++Offset)
					{
						const FVector& A = V[Centre - Offset].Position;
						const FVector& B = V[Centre + Offset].Position;
						const FVector2D Edges = Crack.Section(A.X, A.Z);
						if (!TestTrue(TEXT("Both visible walls agree with the physical crack through its full depth"),
							A.Equals({B.X, Edges.X, A.Z}, .001) && B.Equals({A.X, Edges.Y, A.Z}, .001) &&
							FMath::IsNearlyEqual(A.X, Crack.MouthX(A.Z) + Inset[Offset] * Crack.Exposure(A.Z), .001)))
							return false;
					}
					if (!Crack.IsOpen(Mouth.Z))
					{
						if (!TestTrue(TEXT("The two lips join where a branch ends"),
							V[Centre - MouthColumn].Position.Equals(V[Centre + MouthColumn].Position, .001))) return false;
						continue;
					}
					if (!TestFalse(TEXT("Open seams give no false palm support"),
						Cliff->FindSloper(Frame.TransformPosition(Mouth), Hit, true))) return false;
				}
			}
			const auto* Distant = Tile->GetProcMeshSection(1);
			if (!TestNotNull(TEXT("Distant rock mesh is present"), Distant) ||
				!TestDistantBand(*this, Band, Level, *Surface, *Distant, LowerEnds, Part == 0)) return false;
			const auto& Far = Distant->ProcVertexBuffer;
			if (Band.LipStride)
			{
				const int32 Start = LipStart(Band, HalfColumns);
				const int32 Last = bSummit ? ShelfRows : LedgeRows;
				bool bCloses = false, bContinues = false;
				for (int32 Row = 0; Row <= Last; ++Row)
				{
					const int32 K = Start + Row * Band.LipStride;
					const FVector& Root = V[K].Position;
					const FVector& Left = V[K - MouthColumn].Position;
					const FVector& Right = V[K + MouthColumn].Position;
					const double Width = Right.Y - Left.Y;
					if (!TestTrue(TEXT("The joint banks stay ordered across the top"),
						!Root.ContainsNaN() && Width >= 0. && (Row == 0 || Left.X > V[K - MouthColumn - Band.LipStride].Position.X)))
						return false;
					if (!Row)
						TestTrue(TEXT("The back of the hand slot is buried beneath the rolled lip"),
							Root.Z < Left.Z - 10. && FMath::IsNearlyEqual(Left.Z, Band.Top, .01));
					const double Run = Left.X - V[Start - MouthColumn].Position.X;
					if (Run > Depth && Run < 40. && Width > .25 && Root.Z < Left.Z - 2.) bContinues = true;
					if (Left.Equals(Right, .001) && Left.Equals(Root, .001)) bCloses = true;
				}
				TestTrue(TEXT("An open groove extends past the hand solver depth"), bContinues);
				TestEqual(TEXT("Summit cracks and the interrupted shield trace pinch out"),
					bCloses, bSummit || Band.Top == ClimbLedges::Heights[1]);
				for (int32 U = HalfColumns - Band.LipStride / 2; U <= HalfColumns + Band.LipStride / 2; ++U)
				{
					const auto& Edge = V[Rows * Stride + U];
					const auto& Cap = V[LipStart(Band, U)];
					if (!TestTrue(TEXT("The standing surface shares the exact bank and its colour"),
						Cap.Position == Edge.Position && Cap.Color == Edge.Color)) return false;
				}
			}
			for (int32 U = 0; U < Stride; ++U)
			{
				const FVector& Lip = V[Rows * Stride + U].Position;
				if (!TestTrue(TEXT("Both details meet at the same boundary"),
					Lip == Far[DistantTopStart(Rows) + U].Position && V[U].Position == Far[U].Position)) return false;
				if (Part + 1 == Cliff->Bands.Num()) continue;
				const int32 Join = Band.LipStride && FMath::Abs(U - HalfColumns) <= Band.LipStride / 2
					? LipStart(Band, U) + LedgeRows * Band.LipStride : Rows * Stride + U;
				if (!TestTrue(TEXT("The upper face meets the rock below"),
					V[Join].Position.Equals(Cliff->Bands[Part + 1].Surface().ProcVertexBuffer[U].Position, .001)))
					return false;
			}
		}
		Cliff->UpdateDetail(163.);
	}
	const auto& V = Rock->GetProcMeshSection(0)->ProcVertexBuffer;
	// Probe triangle interiors in the irregular strips beside the seam and the
	// regular grid. Sample mid-bed to avoid the overhanging folds at a lip.
	for (int32 Strip : {-205, -152, -106, -73, -68, -32, -9, 8, 31, 63, 85, 110, 150, 195})
	{
		const int32 A = (20 * RowsPerBed + 7) * Stride + HalfColumns + Strip;
		const FVector Point = Frame.TransformPosition(
			(V[A].Position + V[A + Stride + 1].Position + V[A + Stride].Position) / 3.);
		const FVector Expected = Frame.TransformVectorNoScale(
			(V[A].Normal + V[A + Stride + 1].Normal + V[A + Stride].Normal).GetSafeNormal());
		TestTrue(TEXT("Palm hits the visible triangle and follows its outward normal"),
			Cliff->FindSloper(Point - 5. * IntoWall, Hit) && Hit.Point.Equals(Point, .001) &&
			Hit.Normal.Equals(Expected, .001) && (Hit.Normal | IntoWall) < 0.);
		TestFalse(TEXT("Cannot palm from too far away"), Cliff->FindSloper(Point - 14. * IntoWall, Hit));
		TestTrue(TEXT("The collision query can still locate distant rock"),
			Cliff->FindSloper(Point - 14. * IntoWall, Hit, true) && Hit.Point.Equals(Point, .001));
		TestFalse(TEXT("Cannot reach back through the rock"), Cliff->FindSloper(Point + 14. * IntoWall, Hit));
	}
	TestFalse(TEXT("No palm support in an open crack"), Cliff->FindSloper(Cliff->CrackPoint(260.f), Hit));
	TestFalse(TEXT("No rock beyond the cliff"), Cliff->FindSloper(Frame.TransformPosition({0., Hallinden::EastEnd + 10., 50.}), Hit, true));

	// Slide over the same shelf, moving the wrist only in depth. Check that
	// each marked digit can actually reach the contact in its flexion plane.
	float LastQuality = 0.f;
	for (double X : {-10., -8., -6.})
	{
		const FTransform Palm = FTransform(FRotator(59., 0., 0.), FVector(X, -31., 132.)) * Frame;
		if (!TestTrue(TEXT("Deeper shelf placement improves purchase"),
			Cliff->FindFaceGrip(Palm, true, Hit) == EClimbGrip::Ledge && Hit.Quality > LastQuality)) return false;
		LastQuality = Hit.Quality;
		for (int32 I = 0; I < 4; ++I)
		{
			if (Hit.FingerDepth[I] <= 0.f) continue;
			const FVector Delta = Palm.InverseTransformPosition(Hit.Pads[I]) - FClimbingHand::FingerBase(I, true);
			TestTrue(TEXT("No unreachable pad targets"),
				FMath::Abs(Delta.Y) < .001 && Delta.Size() >= 2.73 && Delta.Size() <= FClimbingHand::PadReach(I));
		}
	}
	TestTrue(TEXT("Four fingers can rest on a deep shelf"), Hit.FingerCount == 4 && Hit.Quality > .68f);
	// Sweep across the starting jug with realistic differences in wrist
	// flexion, height and reach. Count rest-quality grips on the same rock.
	int32 Before = 0, After = 0;
	for (double PitchAngle : {38., 47., 56., 65., 74., 83.})
	for (double HeightOffset = -4.; HeightOffset <= 4.; HeightOffset += 1.)
	for (double X : {-9., -7.5, -6.})
	{
		FTransform Palm(FRotator(PitchAngle, 0., 0.), FVector(X, -31., 132. + HeightOffset));
		const FVector Wrist(-FClimbingHand::WristToPalmCm, 0., 0.);
		const FVector Fixed = Palm.TransformPosition(Wrist);
		const auto RawGrip = Cliff->FindFaceGrip(Palm, true, Hit);
		const float RawQuality = Hit.Quality;
		Before += RawGrip == EClimbGrip::Ledge && Hit.Quality >= .68f;
		const auto Grip = Cliff->SeatFaceGrip(Palm, true, Hit);
		After += Grip == EClimbGrip::Ledge && Hit.Quality >= .68f;
		TestTrue(TEXT("Wrist stays put while the hand closes"), Palm.TransformPosition(Wrist).Equals(Fixed, .001));
		if (RawGrip == EClimbGrip::Ledge)
			TestTrue(TEXT("An existing ledge grip cannot get worse"), Grip == RawGrip && Hit.Quality >= RawQuality);
	}
	AddInfo(FString::Printf(TEXT("Resting grips on the starting shelf: %d before, %d assisted out of 162"), Before, After));
	TestTrue(TEXT("Local wrist flexion widens the usable jug"), After >= Before + 8);

	const FTransform Under(FRotator(-45., 0., 180.), FVector(-6., -31., 139.));
	for (int32 Z = 124; Z <= 144; ++Z)
	{
		const FTransform Below(Under.GetRotation(), FVector(-6., -31., Z));
		TestTrue(TEXT("Ordinary shelves have no undercling"),
			Cliff->FindFaceGrip(Below * Frame, true, Hit) != EClimbGrip::Undercling);
	}
	auto UsableUndercuts = [&](int32 Step)
	{
		int32 Usable = 0;
		for (int32 Layer = 0; Layer < UE_ARRAY_COUNT(Levels) - 1; ++Layer)
		{
			// Count distinct elevations. Probe actual downward-facing lips
			// across the face without assuming a particular roof spacing.
			for (int32 Col = 1; Col < Stride - 1; ++Col)
			{
				const int32 A = (Layer * RowsPerBed + Step + 1) * Stride + Col;
				const FVector& Nose = V[A].Position;
				const FVector& Back = V[A - Stride].Position;
				if (Nose.Z >= Back.Z || Back.X - Nose.X < 3.) continue;
				bool bCaught = false;
				for (int32 HeightOffset = 0; HeightOffset <= 10; ++HeightOffset)
				{
					const FTransform Reach(Under.GetRotation(), Nose + FVector(-3., 0., HeightOffset));
					if (Cliff->FindFaceGrip(Reach * Frame, true, Hit) == EClimbGrip::Undercling &&
						Hit.FingerCount >= 2 && Hit.Normal.Z < -.5 && Hit.Quality > .3f)
					{
						bCaught = true;
						break;
					}
				}
				if (!bCaught) continue;
				++Usable;
				break;
			}
		}
		return Usable;
	};
	const int32 Roofs = UsableUndercuts(RowsPerBed - 2);
	const int32 Splits = UsableUndercuts(4);
	TestTrue(FString::Printf(TEXT("Independent usable overhangs throughout the climb (%d)"), Roofs), Roofs >= 8);
	TestTrue(FString::Printf(TEXT("Cross joints can be gripped from below (%d)"), Splits), Splits >= 3);
	TestTrue(TEXT("A distant upturned palm cannot reach the underside"),
		Cliff->FindFaceGrip(FTransform(Under.GetRotation(), FVector(-20., -31., 139.)) * Frame,
			true, Hit) == EClimbGrip::Free);

	const FTransform Side = FTransform(FRotator(0., 75., 90.), FVector(-6., 49., 220.)) * Frame;
	TestTrue(TEXT("The flake supports an inside or outside pull according to the hand used"),
		Cliff->FindFaceGrip(Side, false, Hit) == EClimbGrip::Sidepull &&
		Hit.FingerCount >= 2 && Hit.Normal.Y > .5 &&
		Cliff->FindFaceGrip(Side, true, Hit) == EClimbGrip::Gaston && Hit.FingerCount >= 2);
	return true;
}
#endif
