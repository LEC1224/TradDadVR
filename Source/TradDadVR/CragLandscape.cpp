#include "CragSurface.h"
#include "ClimbForest.h"

namespace Crag
{
// Keep the belay clear, then drop into a narrow wooded valley. Successive
// ridges run obliquely to the cliff instead of following the radial grid.
float Elevation(float X, float Y)
{
	const float R = FMath::Sqrt(X * X + Y * Y);
	const float Rise = FMath::SmoothStep(670.f, 2450.f, R);
	const float Divide = Noise(X * .00012f, Y * .00014f);
	const float Folds = Noise((X - .34f * Y) * .00029f, Y * .00014f);
	const float Knolls = Noise(X * .00059f, Y * .00063f);
	const float Ridges = FMath::SmoothStep(3700.f, 13800.f, R);
	const float Basin = FMath::SmoothStep(1700.f, 5900.f, R);
	const float Moor = Noise(X * .000034f, Y * .000031f);
	return Rise * (68.f * Noise(X * .0017f, Y * .0021f) + 253.f * Knolls)
		+ Basin * (-887.f + 513.f * Folds) + Ridges * (1400.f + 2960.f * Divide + 950.f * Folds)
		+ FMath::SmoothStep(17100.f, 53000.f, R) * (R * .079f + 6040.f * Moor);
}

float Ground(float X, float Y, EClimbLevel Level)
{
	const float Rise = Level == EClimbLevel::BirchSlab ? .64f : Level == EClimbLevel::RavensEdge ? 1.21f : 1.f;
	return Rise * Elevation(X, Y);
}

constexpr int32 Sectors = 192;
constexpr int32 BackRows = 32;

void Valley(FSurface& Mesh, EClimbLevel Level)
{
	Mesh.Grid(Sectors, 149, [&](int32 U, int32 V)
	{
		const float Angle = UE_TWO_PI * (U % Sectors) / Sectors;
		const float Distance = FMath::Max(0.f, V - 32.f);
		const float Radius = 2.f + 24.f * V + .054f * Distance * Distance * Distance;
		const float X = Radius * FMath::Cos(Angle);
		const float Y = Radius * FMath::Sin(Angle);
		const float Z = Ground(X, Y, Level);
		const FLinearColor Soil = FMath::Lerp(FLinearColor(.178f, .156f, .137f),
			FLinearColor(.106f, .102f, .088f), FMath::SmoothStep(-.2f, .44f, Noise(X * .009f, Y * .013f)));
		const float Haze = FMath::SmoothStep(5400.f, 54000.f, Radius);
		const float Grove = Noise(X * .00091f, Y * .00091f);
		const FLinearColor Forest = FMath::Lerp(FLinearColor(.029f, .055f, .024f),
			FLinearColor(.144f, .16f, .067f), FMath::SmoothStep(-.43f, .38f, Grove));
		const float Rock = FMath::SmoothStep(.22f, .54f, Noise(X * .00053f, Y * .00039f) - .24f * Grove);
		const FLinearColor Hills = FMath::Lerp(FMath::Lerp(Forest, Granite * .73f, Rock),
			FLinearColor(.126f, .186f, .23f), Haze);
		const float Shade = 1.f - .48f * (1.f - FMath::SmoothStep(0.f, 42.f, FMath::Abs(X)))
			* (1.f - FMath::SmoothStep(280.f, 470.f, FMath::Abs(Y)));
		Mesh.Point({X, Y, Z}, FMath::Lerp(Soil * Shade, Hills, FMath::SmoothStep(196.f, 1020.f, Radius + 272.f * Grove)));
	});
	const int32 Center = Mesh.Section.ProcVertexBuffer.Num();
	Mesh.Point(FVector::ZeroVector, Granite * .33f);
	for (int32 U = 0; U < Sectors; ++U)
	{
		Mesh.Triangle(Center, U + 1, U);
	}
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
	static constexpr FProfile Hallinden[] = {
		{-12000,3300,-800}, {-10200,1700,2030}, {-8580,430,3350}, {-7650,75,3240},
		{-7070,670,2780}, {-6050,-720,4260}, {-5030,-1170,4700}, {-4040,-830,4450},
		{-3640,100,3920}, {-3090,-250,4650}, {-2350,-474,5110}, {-1800,-318,5190},
		{-1290,-248,5610}, {-850,220,5780}, {-625,540,5980}, {0,540,6065},
		{590,540,6100}, {850,273,6160}, {1140,-225,6120}, {1680,-574,5900},
		{2340,-711,5820}, {2820,30,5380}, {3460,475,5120}, {4200,-135,5320},
		{5160,-520,4860}, {5730,-385,3750}, {6380,565,3040}, {7610,340,3300},
		{9180,1740,1950}, {11200,3200,-800}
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
	if (Level == EClimbLevel::BirchSlab) return Birch;
	if (Level == EClimbLevel::RavensEdge) return Raven;
	return Hallinden;
}

FProfile Station(TConstArrayView<FProfile> Path, float Y)
{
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
	if (Along < 126.f || FMath::Abs(P.Y) > 680.) return P.Z;
	const FProfile Rock = Station(Profile(Level), P.Y);
	const float X = P.X - (Rock.Front + CrestSetback);
	const float Join = FMath::SmoothStep(-186.f, 0.f, X) * FMath::SmoothStep(126.f, 258.f, Along)
		* (1.f - FMath::SmoothStep(550.f, 680.f, float(FMath::Abs(P.Y))));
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

	FVector Point(float Y, float T, float& Shade, float& Moss) const
	{
		const FProfile StationAtY = Station(Path, Y);
		const float Wing = FMath::SmoothStep(650.f, 1510.f, FMath::Abs(Y));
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
	const float Scale = Level == EClimbLevel::Hallinden ? 1.f : Level == EClimbLevel::BirchSlab ? .42f : .76f;
	return {Level, 7500.f * Scale, Scale, Profile(Level)};
}

FLinearColor RockColor(EClimbLevel Level)
{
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
		const FLinearColor Rock = FMath::Lerp(Stone, FLinearColor(.164f, .16f, .155f),
			FMath::SmoothStep(-.2f, .47f, Mineral));
		const FLinearColor Lichen(.107f, .114f, .069f);
		Mesh.Point(P, FMath::Lerp(Rock, Lichen, Moss * .67f) * Shade);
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

void Foothills(FSurface& Mesh, EClimbLevel Level)
{
	FRandomStream Random(222 + int32(Level) * 461);
	if (Level == EClimbLevel::Hallinden)
	{
		Knoll(Mesh, Level, {-340, -2810}, {1220, 1830}, 2180, -.18f, 62, 33);
		Knoll(Mesh, Level, {-520, 3650}, {2080, 2290}, 3090, .48f, 75, 43);
		Knoll(Mesh, Level, {-1900, -6030}, {1850, 2850}, 2570, .25f, 56, 32);
	}
	else if (Level == EClimbLevel::BirchSlab)
	{
		Knoll(Mesh, Level, {-370, -1970}, {560, 1270}, 365, .1f, 38, 21);
		Knoll(Mesh, Level, {-610, 2480}, {820, 1530}, 291, .34f, 43, 18);
	}
	else
	{
		Knoll(Mesh, Level, {-530, -2540}, {1230, 1520}, 1260, -.34f, 52, 29);
		Knoll(Mesh, Level, {-390, 2780}, {890, 1770}, 722, .48f, 41, 22);
	}
	for (int32 I = 0; I < 18; ++I)
	{
		const float A = Random.FRandRange(.82f, 5.44f);
		const float D = Random.FRandRange(14000.f, 33300.f);
		const float Width = Random.FRandRange(1200.f, 3810.f);
		Knoll(Mesh, Level, {D * FMath::Cos(A), D * FMath::Sin(A)}, {Width, Width * 1.47f},
			Width * Random.FRandRange(.16f, .52f), Random.FRandRange(-1.6f, 1.6f), 25, 12);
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
	const float Birch = Level == EClimbLevel::BirchSlab ? .75f : Level == EClimbLevel::Hallinden ? .24f : .07f;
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
		WalkMap.Block(P, 22.f + H * (Kind == EPlant::Birch ? .014f : .019f));
		Add(Detail == 2 ? NearTrees : Woods, Twigs, Kind, P, H, Detail);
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
			const float Grove = Noise(.00055f * A.X, .00063f * A.Y + 3.f * int32(Level));
			const float Chance = FMath::SmoothStep(-.41f, .29f, Grove);
			const float Density = R < 4000.f ? .042f : R < 8200.f ? .23f : .5f;
			if (Sites.FRand() > Density * Chance) continue;
			const FVector B = GroundV[I + 1].Position;
			const FVector C = GroundV[I + Sectors + 2].Position;
			const FVector P = FMath::Lerp(FMath::Lerp(A, B, Sites.FRand()), C, Sites.FRand());
			const float Size = Sites.FRandRange(630.f, 1520.f) * (.93f + Grove * .36f);
			Stand(P, Size, R < 3750.f ? 1 : 0, Birch);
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

	// Trees rooted on the crest, in hollows on the backslope and on
	// the rock noses. Exposed pines on the lip are shorter and solitary.
	auto& Outcrop = Hills.Section.ProcVertexBuffer;
	const FRidge Hill = Spine(Level);
	const int32 HillStride = Hill.Columns() + 1;
	for (int32 Row : {0, 1, 4, 8, 13, 19})
	{
		for (int32 Col = 8; Col < HillStride - 8; Col += Sites.RandRange(3, 10))
		{
			const FVector P = Outcrop[(Hill.FaceRows() + Row) * HillStride + Col].Position;
			if (P.Z < 165. || (Row == 0 && FMath::Abs(P.Y) < 620.)) continue;
			if (Row < 4 && Sites.FRand() < .46f)
			{
				Add(Woods, Twigs, EPlant::Juniper, P, Sites.FRandRange(62.f, 162.f), 1);
				continue;
			}
			const float H = Sites.FRandRange(373.f, 901.f) * (Row < 2 ? .77f : 1.f);
			const int32 Detail = P.Size2D() < 1570. ? 2 : Row < 5 ? 1 : 0;
			Stand(P, H, Detail, Birch * .41f);
			for (int32 J = -2; J <= 2; ++J)
				ShadeSoil(Outcrop[(Hill.FaceRows() + Row) * HillStride + Col + J], .79f - .29f * FMath::Abs(J));
		}
	}

	const int32 FirstKnoll = HillStride * (Hill.FaceRows() + BackRows + 1);
	for (int32 I = FirstKnoll; I < Outcrop.Num(); I += Sites.RandRange(20, 45))
	{
		const FVector P = Outcrop[I].Position;
		if (P.Size2D() > 7300. || P.Z < 110. || Outcrop[I].Normal.GetSafeNormal().Z < .62) continue;
		if (Sites.FRand() > .35f)
			Add(Woods, Twigs, EPlant::Juniper, P, Sites.FRandRange(54.f, 141.f), 1);
		else Stand(P, Sites.FRandRange(228.f, 638.f), 1, .2f);
	}

	// Individual stems beside the trail. Keep every crown back from the
	// reachable cracks and leave a window through the trees to the valley.
	for (int32 Side : {-1, 1})
	{
		for (int32 I = 0; I < 8; ++I)
		{
			const float X = Sites.FRandRange(-1740.f, -614.f);
			const float Y = Side * Sites.FRandRange(770.f, 1720.f);
			const float H = Sites.FRandRange(490.f, 1100.f);
			Stand({X, Y, Ground(X,Y,Level) - 6.f}, H, 2, Birch);
		}
		for (int32 Patch = 0; Patch < 66; ++Patch)
		{
			const float X = Sites.FRandRange(-1650.f, -128.f);
			const float Y = Side * Sites.FRandRange(181.f, 1570.f);
			if (X > -300.f && FMath::Abs(Y) > 592.f) continue;
			// Keep the table, bench and open side of the mat clear of
			// spreading juniper without reseeding the rest of the approach.
			const float PatchY = X > -590.f && Y < 0.f && Y > -345.f ? Y - 265.f : Y;
			const float Soil = Ground(X, PatchY, Level);
			if (Patch % 3 == 0)
			{
				const float H = Sites.FRandRange(45.f, 137.f);
				Add(NearTrees, Twigs, EPlant::Juniper, {X,PatchY,Soil - 4.}, H, X > -830.f ? 2 : 1);
			}
			const int32 Count = Sites.RandRange(5, 14);
			for (int32 I = 0; I < Count; ++I)
			{
				const float PX = X + Sites.FRandRange(-87.f, 87.f);
				const float PY = PatchY + Sites.FRandRange(-65.f, 65.f);
				const FVector Root(PX, PY, Ground(PX, PY, Level) - 2.f);
				const bool bFern = (I == 0 || I == 3) && Patch % 4 == 1;
				const float H = Sites.FRandRange(18.f, 52.f);
				Add(NearTrees, Twigs, bFern ? EPlant::Fern : EPlant::Grass, Root, bFern ? H * 1.36f : H,
					bFern || Root.Size2D() < 610. ? 1 : 0);
			}
		}
	}
}

void BuildLandscape(UProceduralMeshComponent* Landscape, UProceduralMeshComponent* Foliage,
	UMaterialInterface* TerrainMaterial, UMaterialInterface* Material, EClimbLevel Level, FCragWalk& WalkMap)
{
	FSurface Terrain, Hills;
	Valley(Terrain, Level);
	Ridge(Hills, Spine(Level));
	Foothills(Hills, Level);
	FProcMeshSection NearTrees, Woods;
	Woodland(NearTrees, Woods, Terrain, Hills, Level, WalkMap);
	WalkMap.Index(Terrain.Section, FCragWalk::Valley);
	WalkMap.Index(Hills.Section, FCragWalk::Hills);
	Terrain.Upload(Landscape, TerrainMaterial);
	Hills.Upload(Landscape, Material, 1);
	Landscape->SetMaterial(2, Foliage->GetMaterial(0));
	Landscape->SetProcMeshSection(2, Woods);
	Foliage->SetProcMeshSection(0, NearTrees);
}
}
