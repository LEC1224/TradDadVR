#include "CragWall.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "ClimbForest.h"
#include "ClimbingCrag.h"
#include "Greggered.h"
#include "GreggeredLandscape.h"
#include "Haller.h"
#include "HallerLandscape.h"
#include "Hallinden.h"
#include "YosemiteValley.h"

namespace Crag
{
// Coordinates on the valley floor are in metres, measured across and
// away from the crag. Rotate the whole basin, including farms and tracks,
// for the view from the lower birch slab.
constexpr int32 Sectors = 192;
constexpr int32 BackRows = 32;
constexpr int32 ValleyRows = 180;
constexpr float SeaLevel = -1730.f;

struct FValley
{
	float Cos, Sin;
	bool bCoast;
	bool bHaller;
	bool bHyllan;

	explicit FValley(EClimbLevel Level)
	{
		bHaller = Level == EClimbLevel::Haller;
		bHyllan = Level == EClimbLevel::Greggered;
		const float Angle = CragOf(Level) == EClimbLevel::BirchSlab ? .69f : bHaller ? .065f : bHyllan ? -.37f : 0.f;
		Cos = FMath::Cos(Angle);
		Sin = FMath::Sin(Angle);
		bCoast = Level == EClimbLevel::RavensEdge;
	}

	FVector2D Map(float X, float Y) const
	{
		// Looking right from Mallorol the first farm lies well along
		// the slope. Move the crop map and all its landmarks together.
		const FVector2D P(.01f * (Y * Cos - X * Sin), -.01f * (X * Cos + Y * Sin));
		return bHaller ? P + FVector2D(-96., 60.) : P;
	}

	FVector Site(float U, float V, float Z) const
	{
		if (bHaller) { U += 96.f; V -= 60.f; }
		return {-100.f * (V * Cos + U * Sin), 100.f * (U * Cos - V * Sin), Z};
	}

	// Signed distance out of the fields or inlet. Exposed headlands reach
	// much farther out into the sound than the wooded sides of the valley.
	float Margin(float U, float V) const
	{
		const float Rock = 31.f * Noise(.014f * U, .017f * V) + 10.f * Noise(.039f * U, .034f * V);
		if (bCoast)
		{
			const float Head = 84.f + 46.f * Noise(.011f * U + 8.3f, .84f)
				+ 213.f * Span(U, 219, 255, 93) + 136.f * Span(U, -348, -241, 130);
			const float West = -U - 528.f + 206.f * Span(V, 451, 478, 141)
				+ 93.f * Span(V, 756, 830, 95);
			const float East = U - 565.f + 325.f * Span(V, 551, 612, 213);
			return FMath::Max(FMath::Max(West, East),
				FMath::Max(Head - V, V - 969.f + 120.f * Noise(.008f * U, .2f))) + Rock;
		}
		if (bHaller)
		{
			const float Width = 458.f - .00056f * FMath::Square(V - 207.f);
			const float End = 529.f + 19.f * Noise(.009f * U, .2f) - .00024f * U * U;
			return FMath::Max3(FMath::Abs(U) - Width, V - End, 63.f - V) + Rock;
		}
		if (bHyllan)
		{
			// A narrow ribbon of hayfields winds between the wooded hills.
			const float Bend = 48.f * FMath::Sin(.019f * V);
			const float Width = 235.f - .0016f * FMath::Square(V - 170.f);
			return FMath::Max3(FMath::Abs(U - Bend) - Width, V - 343.f, 42.f - V) + Rock;
		}
		const float Width = 439.f - .00094f * FMath::Square(V - 159.f);
		const float End = 459.f + 22.f * Noise(U * .009f, .7f) - .00027f * U * U;
		return FMath::Max3(FMath::Abs(U) - Width, V - End, 14.f - V) + Rock;
	}
};

// The original approach and walkable triangles extend out to 60 m.
// Blend beyond that boundary into the near pastures or the foreshore.
static float Approach(float X, float Y, float R)
{
	const float Rise = FMath::SmoothStep(670.f, 2450.f, R);
	const float Divide = Noise(X * .00012f, Y * .00014f);
	const float Folds = Noise((X - .34f * Y) * .00029f, Y * .00014f);
	const float Knolls = Noise(X * .00059f, Y * .00063f);
	const float Ridges = FMath::SmoothStep(3700.f, 13800.f, R);
	const float Basin = FMath::SmoothStep(1700.f, 5900.f, R);
	return Rise * (68.f * Noise(X * .0017f, Y * .0021f) + 253.f * Knolls)
		+ Basin * (-887.f + 513.f * Folds) + Ridges * (1400.f + 2960.f * Divide + 950.f * Folds);
}

float Ground(float X, float Y, EClimbLevel Level)
{
	if (IsElCap(Level)) return Yosemite::Ground(X, Y);
	const float Rise = CragOf(Level) == EClimbLevel::BirchSlab ? .64f : Level == EClimbLevel::RavensEdge ? 1.21f : 1.f;
	const float R = FMath::Sqrt(X * X + Y * Y);
	const bool bHaller = Level == EClimbLevel::Haller;
	float Near = bHaller ? Haller::Valley::Apron(X, Y) :
		Level == EClimbLevel::Greggered ? Greggered::Valley::Apron(X, Y) : Rise * Approach(X, Y, R);
	if (Level == EClimbLevel::Hallinden)
	{
		// The eastern apron has its own rock face and walkable tread.
		// Continue the pasture beneath it, right up to the lower cliff.
		const float Turf = 31.f * Noise(.00064f * X, .00091f * Y) - 156.f * FMath::SmoothStep(1100.f, 6430.f, R)
			- 884.f * FMath::SmoothStep(5180.f, 9290.f, R);
		Near = FMath::Lerp(Turf, Near, .13f * (1.f - Hallinden::Meadow(X, Y))) * FMath::SmoothStep(1160.f, 1920.f, R);
		Near *= FMath::Lerp(1.f, FMath::SmoothStep(412.f, 1020.f, -X), Span(Y, -5130, 380, 690));
	}
	if (R <= (bHaller ? 13000.f : 6600.f)) return Near;
	const FValley Valley(Level);
	const FVector2D Site = Valley.Map(X, Y);
	const float U = Site.X, V = Site.Y;
	const float D = Valley.Margin(U, V);
	const float Divide = Noise((U + .57f * V) * .0052f, .0045f * V);
	const float Folds = Noise(.016f * U, .014f * V);
	const float Crest = 4130.f + 3450.f * Divide + 1150.f * Folds;
	float Elevation = -1040.f + FMath::SmoothStep(-8.f, 101.f, D) * Crest;
	if (Valley.bCoast)
	{
		Elevation = SeaLevel - 1250.f + FMath::SmoothStep(-25.f, 74.f, D) * (Crest * .84f + 810.f);
	}
	const float Far = 6900.f + 5770.f * Noise(.0031f * U, .0039f * V) + 1880.f * Divide;
	if (Valley.bHyllan)
	{
		const float Hills = FMath::Lerp(Elevation, Far, FMath::SmoothStep(41000.f, 87500.f, R));
		return FMath::Lerp(Near, .63f * (Hills + 1040.f) - 1040.f, FMath::SmoothStep(6600.f, 9600.f, R));
	}
	if (bHaller)
	{
		// Brodalen runs out to a long, low wooded plateau. Keep the
		// distant cuttings aligned with the opposite edge of the fields.
		const float Plateau = FMath::Lerp(Elevation, .66f * Far + 1200.f, FMath::SmoothStep(65000.f, 106000.f, R));
		return FMath::Lerp(Near, Plateau, FMath::SmoothStep(13000.f, 15500.f, R));
	}
	// Continue the sound between the headlands to a lower, uneven far shore.
	const float Fade = Valley.bCoast ? FMath::SmoothStep(99000.f, 126000.f, R)
		: FMath::SmoothStep(66100.f, 106000.f, R);
	Elevation = FMath::Lerp(Elevation, Valley.bCoast ? Far * .59f : Far, Fade);
	return FMath::Lerp(Near, Elevation, FMath::SmoothStep(6600.f, 9670.f, R));
}

static float Ring(int32 Row)
{
	// Keep the original close mesh. Use smaller spacing than a cubic
	// extrapolation for the distant shore and the hills beyond it.
	constexpr int32 Join = 79;
	const float NearRow = FMath::Min(Row, Join);
	const float D = FMath::Max(0.f, NearRow - 32.f);
	const float T = Row - NearRow;
	return 2.f + 24.f * NearRow + .054f * D * D * D + 386.f * T + 8.28f * T * T;
}

// The distant farms are in the open basin beyond the walkable map.
// Meshes share the terrain material and are drawn in the same section.
void Countryside(FSurface& Mesh, FProcMeshSection& Woods, EClimbLevel Level)
{
	using namespace ClimbForest;
	const FValley Basin(Level);
	if (Basin.bCoast)
	{
		// Submerge the bed itself, so the waterline follows the granite
		// peninsulas and coves with full stereo depth.
		Mesh.Grid(24, 21, [&](int32 I, int32 J)
		{
			const float U = (I - 12) * 62.f;
			const float V = (J - 2) * 60.f;
			Mesh.Point(Basin.Site(U,V,SeaLevel), FLinearColor::White);
			auto& Water = Mesh.Section.ProcVertexBuffer.Last();
			Water.UV0 = FVector2D(U,V) / 527.;
			// Keep a positive water flag even at the sheltered shore.
			Water.UV1.Y = .1f + .9f * FMath::SmoothStep(0.f, 96.f, -Basin.Margin(U, V));
		}, true);
		return;
	}

	struct FFarm { float U, V, Angle; int32 Model; };
	constexpr FFarm Farms[] = {
#include "BohusSites.inl"
	};
	FRandomStream Roots(9176);
	for (const FFarm& Yard : Farms)
	{
		if (Basin.bHyllan && Basin.Margin(Yard.U, Yard.V) > -38.f) continue;
		FVector Base = Basin.Site(Yard.U, Yard.V, -1040.f);
		if (Basin.bHaller) Base.Z = Ground(Base.X, Base.Y, Level);
		const float Yaw = UE_HALF_PI + FMath::Atan2(Basin.Sin, Basin.Cos) + Yard.Angle;
		// The paint and slate share a draw with the terrain, but should
		// not pick up the large dark patches from the forest floor.
		const int32 First = Mesh.Section.ProcVertexBuffer.Num();
		Farm(Mesh, Base, Yaw, Yard.Model);
		for (int32 I = First; I < Mesh.Section.ProcVertexBuffer.Num(); ++I)
			Mesh.Section.ProcVertexBuffer[I].UV1.Y = -1.;
		const FVector Along(FMath::Cos(Yaw), FMath::Sin(Yaw), 0.);
		const FVector Back(-Along.Y, Along.X, 0.);
		for (const FVector2D& P : {FVector2D(-23,-9), FVector2D(22,11), FVector2D(20,-8),
			FVector2D(-6,13), FVector2D(-21,-3)})
		{
			Add(Woods, Roots, EPlant::Birch, Base + 100. * (Along * P.X + Back * P.Y),
				Roots.FRandRange(785.f, 1270.f), 1);
		}
	}

	// Scattered sallows follow drainage ditches between the long strips.
	auto Windbreak = [&](float Bank, float Start, float End)
	{
		for (float V = Start; V < End; V += Roots.FRandRange(2.5f, 6.f))
		{
			const float U = Bank - .22f * V - 5.3f * FMath::Sin(.017f * V);
			const float X = U - 2.4f * FMath::Sin(.025f * U) + Roots.FRandRange(-1.3f, 1.3f);
			const float Size = Roots.FRandRange(2.4f, 6.6f) + (Roots.FRand() < .23f ? 5.f : 0.f);
			const FVector P = Basin.Site(X,V,-1040.f);
			if (Basin.bHyllan && Basin.Margin(X, V) > -12.f) continue;
			if (Basin.bHaller && P.X > -8200.) continue;
			Add(Woods, Roots, EPlant::Birch, P, Size * 100.f, 0);
			HorizonTree(Woods, Roots, P, Size * 48.f, true);
		}
	};
	Windbreak(-113, 101, 128);
	Windbreak(-28, 226, 258);
	Windbreak(91, 158, 277);
	Windbreak(187, 98, 134);
	Windbreak(304, 255, 326);
	Windbreak(-238, 245, 351);
}

void Valley(FSurface& Mesh, EClimbLevel Level)
{
	const FValley Basin(Level);
	Mesh.Grid(Sectors, ValleyRows, [&](int32 U, int32 V)
	{
		const float Angle = UE_TWO_PI * (U % Sectors) / Sectors;
		const float Radius = Ring(V);
		const float X = Radius * FMath::Cos(Angle);
		const float Y = Radius * FMath::Sin(Angle);
		const float Z = Ground(X, Y, Level);
		const FLinearColor Soil = FMath::Lerp(FLinearColor(.178f, .156f, .137f),
			FLinearColor(.106f, .102f, .088f), FMath::SmoothStep(-.2f, .44f, Noise(X * .009f, Y * .013f)));
		const FVector2D Site = Basin.Map(X, Y);
		const float D = Basin.Margin(Site.X, Site.Y);
		const float Grove = Noise(X * .00091f, Y * .00091f);
		const float Green = FMath::SmoothStep(-.47f, .56f, Grove + .36f * Noise(X * .00018f, Y * .00021f));
		const FLinearColor Forest = FMath::Lerp(FLinearColor(.013f, .032f, .02f),
			FLinearColor(.074f, .097f, .035f), Green);
		const float Shore = Basin.bCoast ? 1.f - FMath::SmoothStep(SeaLevel, SeaLevel + 510.f, Z) : 0.f;
		const float Distant = FMath::SmoothStep(35000.f, 75000.f, Radius);
		const FLinearColor Hills = FMath::Lerp(Forest * (1.f - .54f * Distant), Granite, Shore);
		const float Shade = 1.f - .48f * (1.f - FMath::SmoothStep(0.f, 42.f, FMath::Abs(X)))
			* (1.f - FMath::SmoothStep(280.f, 470.f, FMath::Abs(Y)));
		FLinearColor Cover = FMath::Lerp(Soil * Shade, Hills, FMath::SmoothStep(196.f, 1020.f, Radius + 272.f * Grove));
		if (Basin.bHaller && Radius < 15900.f)
			Cover = Haller::Valley::Pasture(X, Y, Grove, Cover);
		if (Basin.bHyllan && Radius < 6600.f)
			Cover = Greggered::Valley::Clearing(X, Y, Grove, Cover);
		if (Level == EClimbLevel::Hallinden && Radius < 9300.f)
		{
			// Two wheel tracks cross the hayfield and become a single
			// footpath in the shaded strip under the wall.
			const float Along = -X;
			const float Grass = FMath::SmoothStep(-.41f, .52f, Grove + .38f * Noise(.00042f * X, .0057f * Y));
			const FLinearColor Hay = FMath::Lerp(FLinearColor(.105f, .142f, .047f),
				FLinearColor(.218f, .232f, .076f), Grass);
			const float Across = Y + .092f * Along + 54.f * Noise(.00079f * Along, 2.4f);
			const float Track = FMath::Abs(FMath::Abs(Across) - 83.f);
			const float Rut = (1.f - FMath::SmoothStep(19.f, 71.f, Track)) * FMath::SmoothStep(1780.f, 2730.f, Along);
			const float Field = Hallinden::Meadow(X, Y) * (1.f - FMath::SmoothStep(6690.f, 9300.f, Radius));
			Cover = FMath::Lerp(Cover, FMath::Lerp(Hay, Soil, Rut * .79f), Field);
		}
		if (Radius < 2400.f && X < -235.f)
		{
			// A worn footpath threads the existing clearing. Feather the
			// shoulders into tufts of moss without changing walkable height.
			const float Drift = Noise(X * .0031f, 4.f + float(CragOf(Level)));
			const float Edge = Noise(.008f * X, .012f * Y);
			const float Across = FMath::Abs(Y - Drift * 147.f - .053f * X) + Edge * 74.f;
			const float Trail = Span(-X, 570.f, 1690.f, 327.f) * (1.f - FMath::SmoothStep(26.f, 138.f, Across));
			const FLinearColor Peat = FMath::Lerp(FLinearColor(.094f, .064f, .043f),
				FLinearColor(.221f, .166f, .112f), FMath::SmoothStep(-.43f, .43f, Edge));
			Cover = FMath::Lerp(Cover, Peat, Trail * .92f);
		}
		Mesh.Point({X, Y, Z}, Cover);
		auto& Vertex = Mesh.Section.ProcVertexBuffer.Last();
		Vertex.UV0 = (Site + FVector2D(512., 256.)) / 1024.;
		Vertex.UV1.X = Basin.bCoast ? 0.f : FMath::SmoothStep(6150.f, 8880.f, Radius)
			* (1.f - FMath::SmoothStep(-24.f, 6.f, D));
		if (Basin.bHaller)
		{
			const float Yard = Span(Y, -11200, -5210, 1150) * Span(X, -7600, -2350, 1880);
			Vertex.UV1.X *= FMath::Lerp(FMath::SmoothStep(11600.f, 13000.f, Radius), 1.f - Yard,
				FMath::SmoothStep(6560.f, 9340.f, -X));
		}
	});
	const int32 Center = Mesh.Section.ProcVertexBuffer.Num();
	Mesh.Point(FVector::ZeroVector, Granite * .33f);
	for (int32 U = 0; U < Sectors; ++U) Mesh.Triangle(Center, U + 1, U);
}

// The skyline and front of the outcrop are surveyed independently.
// In the centre the hill passes behind the playable lip and rises through
// the back of the cap. On the flanks the two surfaces interlock.
struct FProfile
{
	float Y, Front, Crest;
};

constexpr float CrestSetback = 74.f;

TConstArrayView<FProfile> Profile(EClimbLevel Level)
{
	// Looking from the field, the ledgy west shoulder rises in steps
	// towards the broad high slab and the abrupt eastern buttress.
	static constexpr FProfile MainWall[] = {
		{-14500,3500,-800}, {-12800,1690,910}, {-11050,1470,1900}, {-9690,592,2210},
		{-8460,85,2740}, {-7790,830,3220}, {-6850,523,3430}, {-6510,107,3690},
		{-5950,-106,4050}, {-5530,48,4320}, {-5200,275,4860}, {-4860,540,5310},
		{-4500,540,5510}, {-3860,540,5570}, {-3480,540,5600}, {-3000,540,5700},
		{-2680,540,5720}, {-2430,540,5790}, {-2180,540,5820}, {-1860,540,5890},
		{-1610,540,5900}, {-1380,540,5970}, {-1190,540,5990}, {-990,540,6050},
		{-743,540,6070}, {-440,540,6170}, {-214,540,6290}, {0,540,6360},
		{113,540,6380}, {365,540,6330}, {781,540,6360}, {1030,540,6320},
		{1220,540,6420}, {1410,540,6470}, {1740,540,6610}, {2020,540,6620},
		{2510,540,6670}, {2920,540,6790}, {3180,540,6750}, {3460,540,6810},
		{3660,540,6920}, {3960,540,6990}, {4150,540,7880}, {4420,540,8230},
		{5040,540,8570}, {5640,210,8750}, {5930,-562,8520}, {6460,-76,8370},
		{6860,-412,8130}, {7160,-737,8010}, {7790,-551,7360}, {8530,480,6390},
		{9160,311,5890}, {10030,780,5160}, {11600,1190,4150}, {12350,750,3170},
		{14200,2510,1220}, {15500,3940,-800}
	};
	static constexpr FProfile Birch[] = {
		{-6100,2200,-760}, {-4970,910,380}, {-3870,300,770}, {-3360,-110,840},
		{-2650,-430,632}, {-1960,-175,457}, {-1260,148,540}, {-720,524,645},
		{0,540,706}, {660,540,635}, {1280,56,397}, {2170,-590,335},
		{2710,-270,428}, {3380,530,283}, {3950,975,331}, {5690,2190,-800}
	};
	static constexpr FProfile Raven[] = {
		{-8100,1650,-860}, {-6730,670,820}, {-5630,-630,1290}, {-3920,-840,1870},
		{-3220,-570,2130}, {-2870,-310,2150}, {-2370,290,1760}, {-1830,735,1480},
		{-1160,455,1610}, {-665,540,1690}, {0,540,1992}, {681,540,1630},
		{1160,180,1580}, {1790,-310,1332}, {2040,-597,1200}, {2970,-430,738},
		{3820,320,577}, {4750,220,650}, {6510,1980,-800}
	};
	// The playable slab ends at two low notches. A broken wall curls
	// forward through the trees on the west side of Hyllan.
	static constexpr FProfile Hyllan[] = {
		{-6650,1850,-660}, {-5370,780,430}, {-4420,130,670}, {-3650,-365,940},
		{-3100,-670,1100}, {-2600,-340,870}, {-2180,85,530}, {-1740,540,252},
		{1740,540,252}, {2210,60,412}, {2600,-155,645}, {3070,130,705},
		{3660,520,960}, {4240,510,805}, {5080,920,513}, {6380,2380,-690}
	};
	// West of Minaret a deep notch opens to the camping farm. The
	// columns rise behind Rätt Lätt and Offline, then the rim descends
	// in broken steps to the separate, lower wall beyond Mallorol.
	static constexpr FProfile HallerWall[] = {
		{-16300,3500,-700}, {-14700,1620,1320}, {-12700,1350,2660}, {-11050,2360,3010},
		{-9860,2740,1880}, {-9260,2270,930}, {-8700,603,1070}, {-8130,840,1850},
		{-7660,1150,2650}, {-7130,960,3350}, {-6690,1220,3900}, {-5950,970,4270},
		{-5340,1070,4470}, {-4950,1270,4880}, {-4520,1120,5020}, {-3870,1090,5220},
		{-3200,1260,5110}, {-2570,1020,5350}, {-2010,1110,5470}, {-1070,1230,5410},
		{-490,1050,5480}, {85,920,5450}, {640,1090,5470}, {1460,1280,5170},
		{2040,1230,4620}, {2740,970,4390}, {3360,1000,3980}, {4340,1260,3710},
		{5020,1240,3350}, {5900,1010,2910}, {6780,126,2620}, {7320,350,2360},
		{8160,591,1830}, {9480,2180,1610}, {10900,2650,1420}, {13400,4120,-690}
	};
	if (Level == EClimbLevel::Haller) return HallerWall;
	if (Level == EClimbLevel::Greggered) return Hyllan;
	if (Level == EClimbLevel::BirchSlab) return Birch;
	if (Level == EClimbLevel::RavensEdge) return Raven;
	return MainWall;
}

FProfile Station(TConstArrayView<FProfile> Path, float Y, EClimbLevel Level)
{
	if (Level == EClimbLevel::Greggered && FMath::Abs(Y) <= ExtentY)
		return {Y, 540.f, Greggered::Rim(Y) - 28.f};
	int32 I = 1;
	while (I + 1 < Path.Num() && Y > Path[I].Y) ++I;
	const auto& A = Path[I - 1];
	const auto& B = Path[I];
	const float T = FMath::Clamp((Y - A.Y) / (B.Y - A.Y), 0.f, 1.f);
	return {Y, FMath::Lerp(A.Front, B.Front, T), FMath::Lerp(A.Crest, B.Crest, T)};
}

// Roll the central summit into the hillside beyond the mantle. Cross
// just above the crest and bury the rear edge underneath the backslope.
double MeetRidge(const FVector& P, float Along, EClimbLevel Level)
{
	if (Level == EClimbLevel::Haller) return P.Z; // linked directly in BackLedge
	const float Limit = Level == EClimbLevel::Hallinden ? 5030.f : Level == EClimbLevel::Greggered ? ExtentY + 130.f : 680.f;
	if (Along < 126.f || FMath::Abs(P.Y) > Limit) return P.Z;
	const FProfile Rock = Station(Profile(Level), P.Y, Level);
	// The right-hand headwall is several storeys taller than the
	// accessible rim. Break up its return with slanting vertical joints.
	const float Slant = Level == EClimbLevel::Hallinden ?
		(27.f * Noise(.0029f * P.Y, .0021f * P.X) - 25.f * Span(P.Y - .4f * P.X, 3940, 4130, 63)) : 0.f;
	const float X = P.X - (Rock.Front + CrestSetback + Slant);
	const float Join = FMath::SmoothStep(-186.f, 0.f, X) * FMath::SmoothStep(126.f, 258.f, Along)
		* (1.f - FMath::SmoothStep(Limit - 130.f, Limit, float(FMath::Abs(P.Y))));
	const float Dome = 12.f + 14.f * Noise(.014f * P.X, .013f * P.Y)
		+ 6.f * Noise(.032f * P.X, .045f * P.Y) - 42.f * FMath::SmoothStep(0.f, 119.f, X);
	return FMath::Lerp(P.Z, double(Rock.Crest + Dome), Join);
}

struct FRidge
{
	EClimbLevel Level;
	float Depth;
	float Scale;
	TConstArrayView<FProfile> Path;

	int32 Columns() const { return FMath::RoundToInt(290.f + 315.f * Scale); }
	int32 FaceRows() const { return FMath::RoundToInt(28.f + 86.f * Scale); }

	FVector MainWall(const FProfile& Front, float T, float& Shade, float& Moss) const
	{
		float Y = Front.Y;
		const float Rise = FMath::Min(1.f, T);
		const float Back = FMath::Max(0.f, T - 1.f);
		const float Margin = Hallinden::Margin(Y);
		const float Flank = 1.f - FMath::SmoothStep(0.f, 700.f, Margin);
		const float West = FMath::SmoothStep(1170.f, 3890.f, -Y);
		const float Base = Ground(Front.Front, Y, Level) - 420.f;
		const float Lip = Front.Crest + Flank * (86.f * Noise(.0037f * Y, .14f) + 32.f * Noise(.008f * Y, 7.3f));
		const float H = FMath::Lerp(Base, Lip, Rise);
		const float Rough = Noise(.0061f * Y, .009f * H);

		// Subhorizontal sheeting breaks the west wall into shallow stairs.
		// The larger eastern sheets are cut by long, near-vertical clefts.
		const float Dip = H + .206f * Y + 15.f * Rough + 72.f * Noise(.00097f * Y, .00086f * H);
		const auto Break = [Dip](float Height, float Width)
		{
			return 1.f - FMath::SmoothStep(8.f, Width, FMath::Abs(Dip - Height));
		};
		const float Left = Span(Y, -6750, -2360, 490) * Break(1750, 46)
			+ Span(Y, -5060, -1410, 275) * Break(2800, 38);
		const float Right = Span(Y, 1640, 4620, 270) * Break(3980, 48)
			+ Span(Y, 3880, 7040, 390) * Break(5210, 37);
		const float Fracture = Left + Right;
		const float Step = Span(Dip, 1750, 2800, 41) * Span(Y, -5760, -1890, 315)
			+ Span(Dip, 3980, 5210, 42) * Span(Y, 2080, 5250, 210);
		// The ledges taper out before the climbers' exits. Junipers and
		// young pines take root on the wider treads of these shelves.
		const float Bench = Span(Dip, 1190, 1750, 58) * Span(Y, -6610, -5420, 230)
			+ Span(Dip, 1990, 2800, 64) * Span(Y, -4500, -3410, 310)
			+ Span(Dip, 3640, 4240, 73) * Span(Y, -2870, -1780, 305);
		const float Recess = FMath::Lerp(1.f, .2f, Span(Y, -6700, 8050, 2200));
		const float Face = Front.Front * Recess + (Y > 0.f ? -.021f : -.035f) * Y
			+ .038f * H - 113.f + 126.f * West * Rise + 21.f * Rough + 35.f * Fracture - 52.f * Step - 161.f * Bench;
		const float Join = FMath::Lerp(Hallinden::Shoulder(Y, H), 540.f, FMath::SmoothStep(260.f, 700.f, Margin));
		const float Roll = FMath::SmoothStep(.94f, 1.f, Rise);
		float X = FMath::Lerp(Face, Join, FMath::SmoothStep(-560.f, 155.f, Margin)) + CrestSetback * Roll + Back * Depth;
		float Z = H + Flank * 8.f * Rough;
		Shade = (.89f + .36f * Rough) * (1.f - .48f * Fracture);
		if (Margin < 0.f) Hallinden::Fault((Path.Last().Y - Path[0].Y) / Columns(), H, X, Y, Shade);
		if (Back > 0.f)
		{
			Z += FMath::SmoothStep(0.f, .2f, Back) * (141.f + 224.f * Noise(.00082f * X, .001f * Y));
			Z = FMath::Lerp(Z, Ground(X, Y, Level) - 460.f, FMath::SmoothStep(.26f, 1.f, Back));
		}
		Moss = FMath::SmoothStep(.12f, .54f, .34f * Rough + .64f * Back + .15f * West + .09f * Roll);
		return {X,Y,Z};
	}

	FVector Point(float Y, float T, float& Shade, float& Moss) const
	{
		const FProfile StationAtY = Station(Path, Y, Level);
		if (Level == EClimbLevel::Haller)
			return Haller::Valley::Buttress(Y, StationAtY.Front, StationAtY.Crest, T, Depth, Shade, Moss);
		if (Level == EClimbLevel::Hallinden) return MainWall(StationAtY, T, Shade, Moss);
		const float Wing = Level == EClimbLevel::Greggered ? FMath::SmoothStep(ExtentY, 2410.f, FMath::Abs(Y))
			: FMath::SmoothStep(650.f, 1510.f, FMath::Abs(Y));
		const float Key = 17.f * int32(Level);
		const float Dip = Noise(.00064f * Y, Key + .24f);
		const float Base = Ground(StationAtY.Front, Y, Level) - 420.f;
		const float Top = StationAtY.Crest + Wing * Scale * (284.f * Dip + 92.f * Noise(.0032f * Y, 6.27f));
		const float Rise = FMath::Min(T, 1.f);
		const float Back = FMath::Max(T - 1.f, 0.f);
		const float H = FMath::Lerp(Base, Top, Rise);
		const float Joint = Y + .16f * H + 27.f * Noise(.0031f * Y, .0024f * H) + 360.f * Dip;
		const float Seam = Noise(.0023f * Joint, .00035f * H + Key);
		const float Groove = 1.f - FMath::SmoothStep(.012f, .103f, FMath::Abs(Seam));
		const float Flank = Noise(.00087f * Y, .00073f * H + Key + 4.1f);
		const float Bed = Noise(.0011f * Y, .0045f * (H + .18f * Y));
		const float Plate = FMath::SmoothStep(-.19f, .02f, Seam);
		const float Step = FMath::SmoothStep(.16f, .32f, Bed);
		// Intersect the wide slabs with inclined splits and narrower joints.
		const float Line = Noise((Y - H * .34f) * .0049f, .0011f * H + Key + 6.f);
		const float Split = 1.f - FMath::SmoothStep(.019f, .125f, FMath::Abs(Line + .085f));
		const float Grain = Noise(.012f * Y, .023f * H);
		const float Buttress = 223.f * Flank + 125.f * Plate + 65.f * Step - 95.f * Groove
			+ 54.f * FMath::SmoothStep(.12f, .22f, Line) - 42.f * Split + 17.f * Grain;
		const float Foot = 183.f * FMath::Square(1.f - Rise);
		const float Crest = FMath::SmoothStep(.8f, 1.f, Rise);
		const float Edge = Wing * Scale * (120.f * Crest - Foot - Buttress);
		const float X = StationAtY.Front + Edge + Back * Depth + CrestSetback * Crest;
		const float Rough = Noise(.0036f * X, .0031f * Y + .0034f * H);
		float Z = H + Wing * Scale * (42.f * Rough + 74.f * Flank);
		if (Back > 0.f)
		{
			const float Hill = 1.f - FMath::SmoothStep(.23f, 1.f, Back);
			const float Roll = FMath::SmoothStep(0.f, .18f, Back);
			const float Ridge = Noise(.00091f * X, .00073f * Y);
			Z += Roll * Scale * (226.f + 235.f * Ridge + 120.f * Rough);
			Z = FMath::Lerp(Ground(X, Y, Level) - 460.f, Z, Hill);
		}
		Shade = (1.f - .61f * Groove) * (1.f - .47f * Split) *
			(.95f + .37f * Rough + .29f * Flank - .26f * Step + .32f * Grain);
		Moss = FMath::SmoothStep(.16f, .49f, .65f * Rough + .47f * Bed + .42f * Back);
		return {X,Y,Z};
	}
};

FRidge Spine(EClimbLevel Level)
{
	if (Level == EClimbLevel::Greggered) return {Level, 3670.f, .47f, Profile(Level)};
	const float Scale = Level == EClimbLevel::Hallinden ? 1.f : Level == EClimbLevel::BirchSlab ? .42f : .76f;
	return {Level, 7500.f * Scale, Scale, Profile(Level)};
}

FLinearColor RockColor(EClimbLevel Level)
{
	if (Level == EClimbLevel::Greggered) return FLinearColor(.262f, .241f, .218f);
	if (Level == EClimbLevel::BirchSlab) return Granite * FLinearColor(1.23f, 1.38f, 1.2f);
	if (Level == EClimbLevel::RavensEdge) return Granite * FLinearColor(.57f, .8f, 1.03f);
	return Granite;
}

void Ridge(FSurface& Mesh, const FRidge& Hill)
{
	const FLinearColor Stone = RockColor(Hill.Level);
	const int32 Columns = Hill.Columns();
	const int32 FaceRows = Hill.FaceRows();
	Mesh.Grid(Columns, FaceRows + BackRows, [&](int32 U, int32 V)
	{
		const float Y = FMath::Lerp(Hill.Path[0].Y, Hill.Path.Last().Y, float(U) / Columns);
		const float T = V <= FaceRows ? float(V) / FaceRows : 1.f + float(V - FaceRows) / BackRows;
		float Shade, Moss;
		const FVector P = Hill.Point(Y, T, Shade, Moss);
		const float Mineral = Noise(.0029f * Y + .0007f * P.Z, .0031f * P.Z);
		const float Cool = FMath::SmoothStep(-.2f, .47f, Mineral);
		const FLinearColor Rock = Hill.Level == EClimbLevel::Hallinden ? Hallinden::Granite(P.Y, P.Z, Cool)
			: Hill.Level == EClimbLevel::Haller ? Haller::Granite(P.Y, P.Z)
			: FMath::Lerp(Stone, FLinearColor(.164f, .16f, .155f), Cool);
		const FLinearColor Lichen(.107f, .114f, .069f);
		const float Patina = Hill.Level == EClimbLevel::Hallinden ? .4f : Hill.Level == EClimbLevel::Haller ? .21f : .67f;
		Mesh.Point(P, FMath::Lerp(Rock, Lichen, Moss * Patina) * Shade);
	});
}

// Convex granite noses at the foot of the crag and the neighbouring hills.
// Their split faces point down-valley. Bury the outer ring in the terrain.
void Knoll(FSurface& Mesh, EClimbLevel Level, FVector2D Centre, FVector2D Radii,
	float KnollHeight, float Yaw, int32 Segments, int32 Rows)
{
	const float Cos = FMath::Cos(Yaw), Sin = FMath::Sin(Yaw);
	const float Floor = Ground(Centre.X, Centre.Y, Level);
	const FLinearColor Stone = RockColor(Level);
	Mesh.Grid(Segments, Rows, [&](int32 U, int32 V)
	{
		const float A = (U % Segments) * UE_TWO_PI / Segments;
		const float T = float(V) / Rows;
		const float Radius = FMath::Pow(1.f - T, Segments < 30 ? .86f : .45f);
		const float RidgeX = .85f * FMath::Cos(A) * Radius, RidgeY = FMath::Sin(A) * Radius;
		const float N = Noise(.002f * Centre.X + 2.71f * RidgeY, 2.6f * RidgeX + .9f * T);
		const float Joint = 1.f - FMath::SmoothStep(.02f, .17f, FMath::Abs(N));
		const float X = Radii.X * (RidgeX * (1.f - .12f * Joint) + .28f * T);
		const float Y = Radii.Y * RidgeY * (1.f + .17f * N);
		const float WX = Centre.X + Cos * X - Sin * Y;
		const float WY = Centre.Y + Sin * X + Cos * Y;
		const float GroundZ = Ground(WX, WY, Level);
		const float Dirt = Noise(.006f * WX, .006f * WY);
		const float Z = FMath::Lerp(GroundZ - .24f * KnollHeight, Floor + KnollHeight, T) +
			KnollHeight * (.12f * N + .04f * Dirt - .044f * Joint);
		const FLinearColor Hue = FMath::Lerp(Stone, FLinearColor(.071f, .078f, .041f),
			FMath::SmoothStep(.1f, .5f, Dirt + .19f * T));
		Mesh.Point({WX, WY, Z}, Hue * (.89f - .43f * Joint + .23f * Dirt));
	}, true);
}

// Short, steep exposures set into the wooded hills. The centre of each
// wall stands proud of its flanks and the cap rolls back into the hill.
// Dimensions are in metres, including the absolute height of the lip.
static void Bluff(FSurface& Mesh, FProcMeshSection& Woods, EClimbLevel Level, float U, float V, float Width, float Lip)
{
	const FValley Basin(Level);
	const FVector Centre = Basin.Site(U, V, 0.f);
	const FVector Front = -Centre.GetSafeNormal();
	const FVector Along(Front.Y, -Front.X, 0.);
	const float Key = .041f * U;
	FRandomStream Pines(FMath::RoundToInt(U * 1021.f));
	constexpr int32 Rows = 15;
	Mesh.Grid(72, Rows + 4, [&](int32 I, int32 J)
	{
		const float W = (I - 36) / 36.f;
		const float Outcrop = 1.f - FMath::SmoothStep(.49f, 1.f, FMath::Abs(W));
		const float T = FMath::Min(1.f, float(J) / Rows);
		const float Cap = FMath::Max(0.f, (J - Rows) * .25f);
		const float Ribs = Noise(2.7f * W + .21f * T, Key);
		const float Bench = Noise(3.4f * W, 6.7f * T - W * .81f + Key);
		const float Step = FMath::SmoothStep(.04f, .22f, Bench);
		const float Split = Noise(9.4f * W + .43f * T, Key + .51f * T);
		const float Crease = 1.f - FMath::SmoothStep(.03f, .17f, FMath::Abs(Split));
		const float Stain = Noise(W * 21.f - T * 1.4f, Key + 1.72f * T);
		const float Nose = 12.f * Outcrop + 5.4f * Ribs + 2.1f * Split - 1.4f * Crease + 2.f * Step
			- 5.f * T - 4.f * FMath::Pow(T, 8.f) - 42.f * Cap;
		FVector P = Centre + 50.f * W * Width * Along + 100.f * Nose * Front;
		const float Foot = Ground(P.X, P.Y, Level) - 420.f;
		const float Top = 100.f * (Lip + 8.f * Ribs + 1.7f * Split + 8.f * W + 2.f * Cap);
		P.Z = FMath::Lerp(Foot, Top, Outcrop * T * (1.f - Cap * Cap));
		const float Shade = (1.f - .52f * Crease) * (1.f + .48f * Stain + .27f * Ribs - .24f * Step);
		const float Cover = FMath::SmoothStep(.68f, 1.14f, T + Cap + .38f * Stain + .43f * Bench);
		if (J == Rows && Outcrop > .32f && Pines.FRand() < .61f)
			ClimbForest::HorizonTree(Woods, Pines, P, Pines.FRandRange(267.f, 761.f), false);
		const FLinearColor Rock(.51f, .355f, .272f);
		Mesh.Point(P, FMath::Lerp(Rock, FLinearColor(.035f, .063f, .023f), Cover) * Shade);
	});
}

void Foothills(FSurface& Mesh, FProcMeshSection& Woods, EClimbLevel Level, FCragWalk& Walk)
{
	if (Level == EClimbLevel::Greggered)
	{
		// Low outcrops flank the grass shelf and the path down to the trees.
		Knoll(Mesh, Level, {-410, -2070}, {360, 470}, 152, .12f, 35, 14);
		Knoll(Mesh, Level, {-240, 2180}, {490, 570}, 249, -.31f, 39, 19);
		Knoll(Mesh, Level, {-1510, 935}, {198, 332}, 67, -.15f, 25, 12);
		Knoll(Mesh, Level, {-1810, -1260}, {331, 232}, 116, .42f, 26, 13);
		return;
	}
	FRandomStream Random(222 + int32(Level) * 461);
	if (Level == EClimbLevel::Hallinden)
	{
		Hallinden::Terrace(Mesh, Woods, Walk);
		Knoll(Mesh, Level, {-1100, -3400}, {425, 718}, 437, -.14f, 39, 18);
		Knoll(Mesh, Level, {-765, -6750}, {1350, 1550}, 1650, .27f, 46, 26);
	}
	else if (Level == EClimbLevel::BirchSlab)
	{
		Knoll(Mesh, Level, {-370, -1970}, {560, 1270}, 365, .1f, 38, 21);
		Knoll(Mesh, Level, {-610, 2480}, {820, 1530}, 291, .34f, 43, 18);
	}
	else if (Level == EClimbLevel::Haller)
	{
		Haller::Valley::Talus(Mesh);
		Knoll(Mesh, Level, {-565,-9520}, {1090, 1150}, 1310, .51f, 42, 18);
		Knoll(Mesh, Level, {-760,8540}, {1480,1920}, 1370, -.36f, 48, 23);
	}
	else
	{
		Knoll(Mesh, Level, {-530, -2540}, {1230, 1520}, 1260, -.34f, 52, 29);
		Knoll(Mesh, Level, {-390, 2780}, {890, 1770}, 722, .48f, 41, 22);
	}
	// Keep the fields open. Exposed rock breaks through the tree line on
	// the opposite side of the valley, or along the seaward headlands.
	const FValley Basin(Level);
	if (Basin.bCoast)
	{
		Bluff(Mesh, Woods, Level, -284, 192, 112, 21);
		Bluff(Mesh, Woods, Level, 226, 249, 122, 25);
		Bluff(Mesh, Woods, Level, -366, 465, 113, 18);
		for (const FVector2D Site : {FVector2D(-276,216), FVector2D(-364,181), FVector2D(210,260),
			FVector2D(274,247), FVector2D(-146,620), FVector2D(-69,653), FVector2D(253,519)})
		{
			const FVector Centre = Basin.Site(Site.X, Site.Y, 0.f);
			const float Size = Random.FRandRange(1940.f, 3560.f);
			Knoll(Mesh, Level, {Centre.X, Centre.Y}, {Size, Size * 1.65f},
				Size * (Site.Y > 600. ? .62f : .72f), Random.FRandRange(-.9f, .9f), 38, 17);
		}
	}
	else if (Basin.bHaller)
	{
		Bluff(Mesh, Woods, Level, -296, 541, 103, 26);
		Bluff(Mesh, Woods, Level, 191, 535, 124, 30);
		Bluff(Mesh, Woods, Level, 459, 211, 176, 34);
		Bluff(Mesh, Woods, Level, -462, 182, 135, 23);
	}
	else
	{
		Bluff(Mesh, Woods, Level, 118, 492, 149, 38);
		Bluff(Mesh, Woods, Level, 49, 508, 93, 30);
		Bluff(Mesh, Woods, Level, -210, 487, 115, 21);
		Bluff(Mesh, Woods, Level, -452, 231, 210, 48);
		Bluff(Mesh, Woods, Level, -459, 116, 106, 34);
		Bluff(Mesh, Woods, Level, 469, 255, 157, 36);
		Bluff(Mesh, Woods, Level, 427, 59, 115, 26);
		// Low patches of bedrock interrupt the rough grazing at field edges.
		for (const FVector2D Site : {FVector2D(-24,96), FVector2D(88,186), FVector2D(-272,152),
			FVector2D(216,86), FVector2D(-158,264), FVector2D(274,294)})
		{
			for (int32 I = 0; I < 5; ++I)
			{
				const FVector Centre = Basin.Site(Site.X + Random.FRandRange(-15.f, 15.f),
					Site.Y + Random.FRandRange(-4.f, 4.f), 0.f);
				const float Size = Random.FRandRange(208.f, 674.f);
				Knoll(Mesh, Level, {Centre.X, Centre.Y}, {Size * .53, Size},
					Size * Random.FRandRange(.16f, .43f), .19f, 19, 6);
			}
		}
	}
}

// Root plants on the triangles that are actually drawn. A second
// evaluation of the height field would leave floating trees out on the
// coarser rings of the valley mesh, particularly on the steep slopes.
void Woodland(FProcMeshSection& NearTrees, FProcMeshSection& Woods,
	FSurface& ValleyMesh, FSurface& Hills, EClimbLevel Level, FCragWalk& WalkMap)
{
	using namespace ClimbForest;
	FRandomStream Sites(7013 + 253 * int32(Level));
	FRandomStream Twigs(819 + 515 * int32(Level));
	const bool bHaller = Level == EClimbLevel::Haller;
	const bool bHyllan = Level == EClimbLevel::Greggered;
	const float Birch = bHyllan ? .54f : Level == EClimbLevel::BirchSlab ? .75f :
		Level == EClimbLevel::Hallinden ? .24f : bHaller ? .34f : .07f;
	auto& GroundV = ValleyMesh.Section.ProcVertexBuffer;
	FRandomStream Roots(1002 + int32(Level));
	auto ShadeSoil = [](FProcMeshVertex& Vertex, float Amount)
	{
		const FLinearColor Original = Vertex.Color.ReinterpretAsLinear();
		Vertex.Color = FMath::Lerp(Original, FLinearColor(.028f, .039f, .015f), Amount).QuantizeRound();
	};
	auto Stand = [&](FVector P, float H, int32 Detail, float Chance)
	{
		const EPlant Kind = Sites.FRand() < Chance ? EPlant::Birch : EPlant::Pine;
		if (P.SizeSquared2D() > FMath::Square(bHaller ? 12200. : 7300.)) return;
		WalkMap.Block(P, 22.f + H * (Kind == EPlant::Birch ? .014f : .019f));
		auto& Trees = Detail == 2 ? NearTrees : Woods;
		const int32 First = Trees.ProcVertexBuffer.Num();
		Add(Trees, Twigs, Kind, P, H, Detail);
		if (bHaller)
		{
			for (int32 I = First; I < Trees.ProcVertexBuffer.Num(); ++I)
			{
				FColor& Color = Trees.ProcVertexBuffer[I].Color;
				Color.R = uint8(Color.R * .57f);
				Color.G = uint8(Color.G * .65f);
				Color.B = uint8(Color.B * .72f);
			}
		}
		if (Detail == 2)
		{
			// Plants in pockets of soil around the roots of close trees.
			for (int32 I = 0; I < 7; ++I)
			{
				const float Angle = Roots.FRandRange(0.f, UE_TWO_PI);
				const float Radius = Roots.FRandRange(12.f, 44.f);
				const FVector Root = P + FVector(Radius * FMath::Cos(Angle), Radius * FMath::Sin(Angle), -7.);
				Add(NearTrees, Roots, I < 2 ? EPlant::Juniper : EPlant::Grass, Root, Roots.FRandRange(26.f, 68.f), 1);
			}
		}
	};

	// Gather into islands on the valley floor, with clearings running
	// diagonally between them. The talus and the central approach stay open.
	for (int32 Row = 32; Row < 113; ++Row)
	{
		for (int32 Col = 0; Col < Sectors; ++Col)
		{
			const int32 I = Row * (Sectors + 1) + Col;
			const FVector A = GroundV[I].Position;
			if (A.X > -500. && FMath::Abs(A.Y) < 9100.) continue;
			const float R = A.Size2D();
			if (R < 1850.f) continue;
			if (bHyllan && Greggered::Valley::OpenSlope(A.X, A.Y) > .3f) continue;
			if (Level == EClimbLevel::Hallinden && (FMath::Abs(A.Y) < 280. || Hallinden::Meadow(A.X, A.Y) > .44f)) continue;
			// A belt of young deciduous trees runs along the foot of the
			// cliff. Leave the pasture and the west farmyard in the open.
			if (bHaller && (A.X < -3430. || A.X > -1420. || FMath::Abs(A.Y) < 526. ||
				(A.X < -2280. && A.Y < -5040.))) continue;
			const float Grove = Noise(.00055f * A.X, .00063f * A.Y + 3.f * int32(Level));
			const float Chance = FMath::SmoothStep(-.41f, .29f, Grove);
			const float Density = bHaller ? .53f : R < 4000.f ? .042f : R < 8200.f ? .23f : .5f;
			if (Sites.FRand() > Density * Chance) continue;
			const FVector B = GroundV[I + 1].Position;
			const FVector C = GroundV[I + Sectors + 2].Position;
			const FVector P = FMath::Lerp(FMath::Lerp(A, B, Sites.FRand()), C, Sites.FRand());
			if (bHaller && P.X > -1230.) continue;
			const float Size = Sites.FRandRange(630.f, 1520.f) * (.93f + Grove * .36f);
			const float Window = Level == EClimbLevel::BirchSlab ? 1.f - FMath::SmoothStep(.18f, .45f,
				float(FMath::Abs(P.Y + .085 * P.X) / R)) : 0.f;
			Stand(P, Size * (1.f - .77f * Window), R < 3750.f && !bHaller ? 1 : 0, Birch);
			if (P.SizeSquared2D() > FMath::Square(7300.)) continue;
			// Distant vegetation sits outside the dynamic shadow cascades.
			for (int32 J = -1; J <= 1; ++J)
			for (int32 K = -2; K <= 2; ++K)
			{
				auto& Soil = GroundV[I + J * (Sectors + 1) + K];
				const float D = FVector::Dist(Soil.Position, P);
				ShadeSoil(Soil, .6f * (1.f - FMath::SmoothStep(.13f * Size, .57f * Size, D)));
			}
		}
	}

	if (Level == EClimbLevel::Hallinden)
	{
		// Young birches border the nearer field. The short grass leaves
		// a clear view of the skyline from the approach and the summit.
		FRandomStream Field(6131);
		FRandomStream Grove(273);
		for (int32 Row = 46; Row < 80; ++Row)
		for (int32 Col = 0; Col < Sectors; ++Col)
		{
			const int32 I = Row * (Sectors + 1) + Col;
			const FVector A = GroundV[I].Position;
			if (A.X < -810. && A.X > -2030. && A.Y < -2190. && A.Y > -6630. && Grove.FRand() < .37f)
			{
				const float H = Grove.FRandRange(580.f, 1470.f);
				const EPlant Kind = Grove.FRand() < .23f ? EPlant::Birch : EPlant::Pine;
				Add(Woods, Grove, Kind, A, H, 0);
				WalkMap.Block(A, 22.f + .018f * H);
				ShadeSoil(GroundV[I], .69f);
			}
			if (A.X > -1320. || Field.FRand() > .34f) continue;
			const FVector B = GroundV[I + 1].Position;
			const FVector C = GroundV[I + Sectors + 2].Position;
			const FVector P = FMath::Lerp(FMath::Lerp(A, B, Field.FRand()), C, Field.FRand());
			const float Open = Hallinden::Meadow(P.X, P.Y);
			if (Open < .12f || FMath::Abs(P.Y - .092 * P.X) < 269.) continue;
			if (Open < .72f && Field.FRand() < .19f)
				Stand(P, Field.FRandRange(119.f, 405.f), 1, .87f);
			else
				Add(Woods, Field, EPlant::Grass, P, Field.FRandRange(14.f, 36.f), 0);
		}
	}

	// At the edge of the fields, each fixed quad shows a group of pines.
	// Face them toward the crag and break up the skyline with variations
	// in height, tint, tilt and spacing.
	const FValley Basin(Level);
	FRandomStream Border(1453 + int32(Level));
	for (int32 Row = 80; Row < ValleyRows - 5; ++Row)
	{
		for (int32 Col = 0; Col < Sectors; ++Col)
		{
			const int32 I = Row * (Sectors + 1) + Col;
			const FVector A = GroundV[I].Position;
			const FVector2D Map = Basin.Map(A.X, A.Y);
			const float D = Basin.Margin(Map.X, Map.Y);
			if (D < (Basin.bCoast ? 9.f : -26.f) || A.Z < SeaLevel + 226.) continue;
			const float R = A.Size2D();
			if (bHaller && R < 13200.f && (A.X < -1570. || FMath::Abs(A.Y) < 8400.)) continue;
			const int32 Count = (R > 67000.f || (D < 64.f && R > 24800.f)) ? 2 : 1;
			const float Grove = Noise(.023f * Map.X, .021f * Map.Y);
			const FVector B = GroundV[I + 1].Position;
			const FVector C = GroundV[I + Sectors + 2].Position;
			for (int32 J = 0; J < Count; ++J)
			{
				const FVector Root = FMath::Lerp(FMath::Lerp(A, B, Border.FRand()), C, Border.FRand());
				if (Basin.bCoast && Root.Z < SeaLevel + 180.) continue;
				const float Canopy = Border.FRandRange(760.f, 1440.f) * (1.f + .46f * Grove);
				HorizonTree(Woods, Border, Root, Canopy, Grove > .22f);
			}
		}
	}

	// Trees rooted on the crest, in hollows on the backslope and on
	// the rock noses. Exposed pines on the lip are shorter and solitary.
	auto& Outcrop = Hills.Section.ProcVertexBuffer;
	const FRidge Hill = Spine(Level);
	const int32 HillStride = Hill.Columns() + 1;
	if (bHaller)
	{
		// Dark stands gather in the saddle above the camping farm and on the
		// two lower shoulders. Leave the bare central towers exposed.
		FRandomStream Pines(714);
		for (int32 Col = 15; Col < HillStride - 15; Col += Pines.RandRange(3, 7))
		{
			const int32 Row = Hill.FaceRows() + Pines.RandRange(1, 6);
			const FVector P = Outcrop[Row * HillStride + Col].Position;
			if (P.Z < 120. || (P.Y > -4200. && P.Y < 4360.)) continue;
			HorizonTree(Woods, Pines, P, Pines.FRandRange(430.f, 870.f), false);
		}
	}
	for (int32 Row : {0, 1, 4, 8, 13, 19})
	{
		for (int32 Col = 8; Col < HillStride - 8; Col += Sites.RandRange(3, 10))
		{
			const FVector P = Outcrop[(Hill.FaceRows() + Row) * HillStride + Col].Position;
			if (bHyllan && P.X < 1010. && FMath::Abs(P.Y) < ExtentY + 215.f) continue;
			const double Clear = Level == EClimbLevel::Hallinden ? 5110. : bHaller ? 7630. : 620.;
			if (P.Z < 165. || (Row == 0 && FMath::Abs(P.Y) < Clear)) continue;
			if (Row < 4 && Sites.FRand() < .46f)
			{
				Add(Woods, Twigs, EPlant::Juniper, P, Sites.FRandRange(62.f, 162.f), 1);
				continue;
			}
			const float Scale = Level == EClimbLevel::Hallinden ? .66f : bHaller ? .44f : 1.f;
			const float H = Sites.FRandRange(373.f, 901.f) * (Row < 2 ? .77f : 1.f) * Scale;
			const int32 Detail = P.Size2D() < 1570. ? 2 : (Row < 5 || bHaller) ? 1 : 0;
			Stand(P, H, Detail, Birch * .41f);
			for (int32 J = -2; J <= 2; ++J)
				ShadeSoil(Outcrop[(Hill.FaceRows() + Row) * HillStride + Col + J], .79f - .29f * FMath::Abs(J));
		}
	}

	const int32 FirstKnoll = HillStride * (Hill.FaceRows() + BackRows + 1);
	if (Level == EClimbLevel::Hallinden)
	{
		// Saplings in sheltered pockets just behind the skyline. Keep
		// living branches out of the landing strip at all five exits.
		FRandomStream Crown(3157);
		for (int32 Col = 13; Col < HillStride - 13; Col += Crown.RandRange(2, 6))
		{
			const FVector P = Outcrop[(Hill.FaceRows() + 1) * HillStride + Col].Position;
			if (P.Z < 1710. || FMath::Abs(P.Y) > 9030.) continue;
			const float H = Crown.FRandRange(95.f, 365.f);
			Add(Woods, Crown, Crown.FRand() < .32f ? EPlant::Juniper : EPlant::Pine, P, H, 0);
		}
		// Locate actual upward-facing treads on the stepped west wall.
		// Limit each planting to a single root per sampled column.
		for (int32 Col = 0; Col < HillStride; Col += Crown.RandRange(1, 3))
		{
			const double Y = Outcrop[Col].Position.Y;
			if (Y < -6770. || Y > -1700.) continue;
			for (int32 Row = Hill.FaceRows() - 9; Row > 0; --Row)
			{
				auto& V = Outcrop[Row * HillStride + Col];
				if (V.Normal.GetSafeNormal().Z < .61 || V.Position.Z < 2100.) continue;
				const bool bPine = Crown.FRand() < .24f;
				const float H = bPine ? Crown.FRandRange(190.f, 412.f) : Crown.FRandRange(66.f, 176.f);
				Add(Woods, Crown, bPine ? EPlant::Pine : EPlant::Juniper, V.Position, H, 0);
				ShadeSoil(V, .78f);
				break;
			}
		}
	}
	for (int32 I = FirstKnoll; I < Outcrop.Num(); I += Sites.RandRange(20, 45))
	{
		const FVector P = Outcrop[I].Position;
		if (P.Size2D() > 7300. || P.Z < 110. || Outcrop[I].Normal.GetSafeNormal().Z < .62) continue;
		if (Level == EClimbLevel::Hallinden && P.Y > 0.) continue; // planted directly on the terrace
		if (Sites.FRand() > .35f)
			Add(Woods, Twigs, EPlant::Juniper, P, Sites.FRandRange(54.f, 141.f), 1);
		else Stand(P, Sites.FRandRange(228.f, 638.f), 1, .2f);
	}

	if (bHyllan)
	{
		Greggered::Valley::Glade(NearTrees, WalkMap);
		return;
	}

	// Individual stems beside the trail. Keep every crown back from the
	// reachable cracks and leave a window through the trees to the valley.
	for (int32 Side : {-1, 1})
	{
		for (int32 I = 0; I < 8; ++I)
		{
			const float X = Sites.FRandRange(-1740.f, bHaller ? -983.f : -614.f);
			const float Y = Side * (Level == EClimbLevel::Hallinden
				? Sites.FRandRange(1300.f, 2360.f) : Sites.FRandRange(770.f, 1720.f));
			const float H = Sites.FRandRange(490.f, 1100.f);
			Stand({X, Y, Ground(X,Y,Level) - 6.f}, H, 2, Birch);
		}
		for (int32 Patch = 0; Patch < 66; ++Patch)
		{
			const float X = Sites.FRandRange(-1650.f, -128.f);
			const float Y = Side * Sites.FRandRange(181.f, 1570.f);
			if (bHaller && X > -886.f) continue;
			if (X > -300.f && FMath::Abs(Y) > 592.f) continue;
			if (Level == EClimbLevel::Hallinden && X > -487.f) continue;
			// Keep the table, bench and open side of the mat clear of
			// spreading juniper without reseeding the rest of the approach.
			const float PatchY = X > -590.f && Y < 0.f && Y > -345.f ? Y - 265.f : Y;
			const float Soil = Ground(X, PatchY, Level);
			// Low cover at the base of Birch and Raven's leaves the cloth
			// clear. Keep the same roots and random sequence in the woods.
			const bool bRacking = (Level == EClimbLevel::BirchSlab || Level == EClimbLevel::RavensEdge)
				&& X > -412.f && FMath::Abs(PatchY) < 810.f;
			if (Patch % 3 == 0)
			{
				const float H = Sites.FRandRange(45.f, 137.f);
				Add(NearTrees, Twigs, EPlant::Juniper, {X,PatchY,Soil - 4.}, bRacking ? H * .38f : H, X > -830.f ? 2 : 1);
			}
			const int32 Count = Sites.RandRange(5, 14);
			for (int32 I = 0; I < Count; ++I)
			{
				const float PX = X + Sites.FRandRange(-87.f, 87.f);
				const float PY = PatchY + Sites.FRandRange(-65.f, 65.f);
				const FVector Root(PX, PY, Ground(PX, PY, Level) - 2.f);
				const bool bFern = (I == 0 || I == 3) && Patch % 4 == 1;
				const float H = Sites.FRandRange(18.f, 52.f);
				Add(NearTrees, Twigs, bFern ? EPlant::Fern : EPlant::Grass, Root, bFern && !bRacking ? H * 1.36f : H,
					bFern || Root.Size2D() < 610. ? 1 : 0);
			}
		}
	}
}

void BuildLandscape(UProceduralMeshComponent* Landscape, UProceduralMeshComponent* Foliage,
	UMaterialInterface* TerrainMaterial, UMaterialInterface* Material, EClimbLevel Level, FCragWalk& WalkMap,
	TConstArrayView<FClimbBand> Cliff)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(Climb_Landscape);
	if (IsElCap(Level))
	{
		Yosemite::BuildValley(Landscape, Foliage, TerrainMaterial, Material, WalkMap);
		return;
	}
	FSurface Terrain, Hills;
	Valley(Terrain, Level);
	Ridge(Hills, Spine(Level));
	FProcMeshSection NearTrees, Woods;
	Foothills(Hills, Woods, Level, WalkMap);
	Woodland(NearTrees, Woods, Terrain, Hills, Level, WalkMap);
	if (Level == EClimbLevel::Hallinden) Hallinden::LedgePlants(Woods, Cliff);
	if (Level == EClimbLevel::Haller)
	{
		// The terrace and rear ledge must stay free of randomly planted
		// trees and groundcover, even if they look like exposed knolls.
		if (!Cliff.IsEmpty()) Haller::Valley::BackLedge(Hills, Cliff.Last());
		Haller::BuildTerrace(Hills, WalkMap);
	}
	WalkMap.Index(Terrain.Section, FCragWalk::Valley);
	WalkMap.Index(Hills.Section, FCragWalk::Hills);
	Countryside(Terrain, Woods, Level);
	if (Level == EClimbLevel::Haller) Haller::Valley::Farmyard(Terrain, Woods, WalkMap);
	Terrain.Upload(Landscape, TerrainMaterial);
	Hills.Upload(Landscape, Material, 1);
	Landscape->SetMaterial(2, Foliage->GetMaterial(0));
	Landscape->SetProcMeshSection(2, Woods);
	Foliage->SetProcMeshSection(0, NearTrees);
}
}
