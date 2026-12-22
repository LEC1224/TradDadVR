#include "ClimbingCrag.h"

#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/AutomationTest.h"
#endif

namespace Crag
{
constexpr float Height = 1000.f;
constexpr float Depth = 26.f;

// Reference heights of the beds in the stone. Each one can wear away entirely
// or expose a shelf with a different depth and slope under each fingertip.
constexpr float Bedding[] = {
	0, 21, 48, 65, 84, 108, 130, 146, 166, 191, 209, 231, 247, 276, 293, 315,
	346, 363, 386, 401, 422, 441, 467, 494, 515, 534, 564, 580, 609, 629, 643,
	671, 695, 719, 736, 752, 783, 803, 826, 844, 864, 883, 912, 940, 961, 978, Height
};

constexpr int32 Beds = UE_ARRAY_COUNT(Bedding) - 1;
constexpr int32 RowsPerBed = 10;
constexpr int32 Rows = Beds * RowsPerBed;
constexpr int32 HalfColumns = 74;
constexpr int32 Stride = 2 * HalfColumns + 1;
constexpr int32 MouthColumn = 6;
constexpr int32 FirstColumn = 11;
constexpr float StartY = 15.f;
constexpr float Pitch = 2.f;

float Seam(float Z)
{
	return 4.f * FMath::Sin(Z / 89.f) + 2.3f * FMath::Sin(Z / 36.f) + 0.6f * FMath::Sin(Z / 15.f);
}

float Opening(float Z)
{
	// Pinch the seam at three existing constrictions. Both the rock mesh
	// and grip selection sample this profile, including the transitions.
	const float Normal = 5.5f + 1.8f * FMath::Sin((Z - 198.f) / 51.f) + .2f * FMath::Sin(Z / 28.f);
	const float Distance = FMath::Min3(FMath::Abs(Z - 115.f), FMath::Abs(Z - 440.f), FMath::Abs(Z - 765.f));
	const float Finger = 2.15f + .18f * FMath::Sin(Z / 15.f);
	return FMath::Lerp(Finger, Normal, FMath::SmoothStep(4.f, 52.f, Distance));
}

float Noise(float A, float B)
{
	return FMath::PerlinNoise2D(FVector2D(A, B));
}

// Each patch shares vertices internally. Separate patches keep a hard crease
// where a rock face turns over a lip. No collision cooking or per-frame updates.
struct FSurface
{
	FProcMeshSection Section;

	void Point(const FVector& Position, FLinearColor Color)
	{
		FProcMeshVertex& V = Section.ProcVertexBuffer.Emplace_GetRef();
		V.Position = Position;
		V.Normal = FVector::ZeroVector;
		Color.A = 1.f;
		V.Color = Color.QuantizeRound();
		Section.SectionLocalBox += Position;
	}

	void Triangle(int32 A, int32 B, int32 C)
	{
		TArray<FProcMeshVertex>& V = Section.ProcVertexBuffer;
		const FVector N = ((V[C].Position - V[A].Position) ^ (V[B].Position - V[A].Position)).GetSafeNormal();
		V[A].Normal += N;
		V[B].Normal += N;
		V[C].Normal += N;
		Section.ProcIndexBuffer.Add(A);
		Section.ProcIndexBuffer.Add(B);
		Section.ProcIndexBuffer.Add(C);
	}

	// Clockwise front faces in Unreal. The grid normal is dV cross dU.
	template <typename AddPoint>
	void Grid(int32 Columns, int32 RowCount, AddPoint Emit, bool bFlip = false)
	{
		const int32 Start = Section.ProcVertexBuffer.Num();
		for (int32 V = 0; V <= RowCount; ++V)
		{
			for (int32 U = 0; U <= Columns; ++U)
			{
				Emit(U, V);
				if (U && V)
				{
					const int32 D = Start + V * (Columns + 1) + U;
					const int32 A = D - Columns - 2;
					const int32 B = bFlip ? D - 1 : A + 1;
					const int32 C = bFlip ? A + 1 : D - 1;
					Triangle(A, B, D);
					Triangle(A, D, C);
				}
			}
		}
	}

	void Upload(UProceduralMeshComponent* Component, UMaterialInterface* Material)
	{
		for (FProcMeshVertex& V : Section.ProcVertexBuffer)
		{
			V.Normal = V.Normal.GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector);
			const FVector Axis = FMath::Abs(V.Normal.Z) < .95 ? FVector::UpVector : FVector::RightVector;
			V.Tangent = FProcMeshTangent((Axis ^ V.Normal).GetSafeNormal(), false);
		}
		Component->SetMaterial(0, Material);
		Component->SetProcMeshSection(0, Section);
	}
};

const FLinearColor Granite(.324f, .254f, .192f);
const FLinearColor Quartz(.58f, .536f, .458f);

// Keep the playable rim flat and break up the outer shoulders of the formation.
float Crest(float Y)
{
	const float Edge = FMath::Abs(Y);
	const float Drop = (Y < 0.f ? 396.f : 277.f) * FMath::SmoothStep(122.f, 472.f, Edge);
	const float Outcrop = 63.f * Noise(.013f * Y, .84f) + 32.f * Noise(.029f * Y, .1f);
	return Height - Drop + Outcrop * FMath::SmoothStep(116.f, 221.f, Edge);
}

struct FBed
{
	float Z;
	float Projection;
};

FBed BedAt(float Y, int32 Layer)
{
	const float Z = Bedding[Layer];
	if (Layer == 0 || Layer == Beds)
	{
		return {Z, 0.f};
	}

	// Follow long diagonal fractures. Some beds disappear into the wall
	// entirely, others run for a metre before tapering to a fingertip edge.
	const float Fold = 7.3f * FMath::Sin(.028f * Y + .014f * Z)
		+ 2.4f * FMath::Sin(.067f * Y - .027f * Z) + 1.65f * Noise(.059f * Y, .024f * Z);
	const float Hardness = .93f * Noise(.018f * Y + .005f * Z, .083f * Z)
		+ .45f * Noise(.045f * Y, .016f * Z) + .17f * FMath::Sin(.038f * Y - .11f * Z);
	const float Exposure = FMath::SmoothStep(4.f, 19.f, FMath::Abs(Y))
		* (1.f - FMath::SmoothStep(100.f, 320.f, FMath::Abs(Y)));
	float Mass = FMath::SmoothStep(-.26f, .65f, Hardness);
	// A deeper run of stone across the start gives both hands a place to settle.
	if (Z == 130.f || Z == 166.f)
	{
		Mass = FMath::Max(Mass, .96f - .42f * FMath::SmoothStep(10.f, 72.f,
			FMath::Abs(Y - (Z == 130.f ? -34.f : 34.f))));
	}
	return {Z + Fold, Exposure * (9.f * Mass * Mass + .9f * Mass)};
}

// Carry each row all the way through the face. Where erosion is strong, rows
// bunch at the lip and run back into the cliff before rising to the next bed.
// Where the projection dies away, they spread evenly over the wall again.
void WallPoint(FSurface& Mesh, int32 Column, int32 Row)
{
	const float Side = Column < 0 ? -1.f : 1.f;
	const int32 Index = FMath::Abs(Column);
	const int32 Layer = FMath::Min(Row / RowsPerBed, Beds - 1);
	const int32 Step = Row - Layer * RowsPerBed;
	const float Near = FMath::Clamp(float(Index - MouthColumn) / (FirstColumn - MouthColumn), 0.f, 1.f);
	const float Distance = StartY * Near + Pitch * FMath::Max(0, Index - FirstColumn)
		+ 1.31f * FMath::Square(FMath::Max(0, Index - 59));
	const float Wing = FMath::SmoothStep(112.f, 417.f, Distance);
	const float BaseY = Side * Distance;
	const FBed Lower = BedAt(BaseY, Layer);
	const FBed Upper = BedAt(BaseY, Layer + 1);
	const float Amount = FMath::SmoothStep(.1f, 1.05f, Lower.Projection);
	const float RiseFraction = float(Step) / RowsPerBed;
	const float RegularZ = FMath::Lerp(Lower.Z, Upper.Z, RiseFraction);
	float Z = RegularZ;
	float Projection = 0.f;
	float Recess = 0.f;
	// Divide the usable depth between a projecting lower lip and a hollow
	// behind it. This keeps the shelf continuous with the surrounding slab.
	const float Hollow = .46f + .23f * Noise(BaseY * .018f, Lower.Z * .047f);
	const float NextHollow = .46f + .23f * Noise(BaseY * .018f, Upper.Z * .047f);
	if (Step <= 3)
	{
		const float Scoop = FMath::SmoothStep(2.f, 10.f, Lower.Projection);
		const float Roll[] = {0.f, .38f, .65f - .42f * Scoop, .8f - .65f * Scoop};
		constexpr float Back[] = {0.f, .20f, .62f, 1.f};
		Z = FMath::Lerp(RegularZ, Lower.Z + Roll[Step], Amount);
		Projection = Lower.Projection * (1.f - Hollow - Back[Step]);
		Recess = Amount * Back[Step];
	}
	else
	{
		const float T = FMath::Lerp(RiseFraction, (Step - 3.f) / (RowsPerBed - 3.f), Amount);
		Z = FMath::Lerp(Lower.Z, Upper.Z, T);
		const float Root = .10f + .18f * Noise(.058f * BaseY, .076f * Upper.Z);
		Projection = FMath::Lerp(-Hollow * Lower.Projection,
			(1.f - NextHollow) * Upper.Projection, FMath::SmoothStep(Root, .94f, T));
	}

	const float Wear = Noise(Z * .065f, Side * 3.8f);
	if (Index <= MouthColumn)
	{
		constexpr float X[] = {Depth, Depth, 19, 10, 4, 1.5f, 0};
		const FVector2D Edges = AClimbingCrag::CrackSection(X[Index], Z);
		const double Y = Index == 0 ? Seam(Z) : (Side < 0.f ? Edges.X : Edges.Y);
		const float Ambient = Index == MouthColumn ? 1.f : .085f + .56f * FMath::Square(1.f - X[Index] / Depth);
		Mesh.Point({X[Index], Y, Z}, Granite * Ambient * (1.f + .19f * Wear));
		return;
	}

	const float Rise = Z / Height;
	const float Flare = 158.f * FMath::Square(1.f - Rise) - 46.f * Rise + 54.f * Noise(.005f * Z, .7f * Side);
	const float Y = BaseY + (1.f - Near) * (Seam(Z) + Side * (.5f * Opening(Z) + .6f)) + Side * Wing * Flare;
	// Evaluate the backing face at a single height across the horizontal part
	// of each shelf so that the measured lip depth is the actual projection.
	const float ReliefZ = Step <= 3 ? FMath::Lerp(Z, Lower.Z, Amount) : Z;
	const float Fold = ReliefZ + .19f * Y + 10.f * Noise(.012f * Y, .014f * ReliefZ);
	const float Bed = Noise(.008f * Y, .037f * Fold);
	const float Joint = FMath::Abs(Noise(.015f * Y - .004f * ReliefZ, .009f * Fold));
	const float Fracture = 1.f - FMath::SmoothStep(.0f, .085f, Joint);
	const float Grain = Noise(.15f * Y, .22f * ReliefZ);
	const float Stain = Noise(.025f * Y, .009f * ReliefZ + 47.f);
	const float Broad = Noise(.008f * Y + 18.f, .007f * ReliefZ);
	const float Roughness = FMath::SmoothStep(0.f, 17.f, Distance);
	const float LedgeRoll = FMath::SmoothStep(992.f, Height, Z);
	const float Relief = 6.7f * Broad + 3.65f * Bed + 1.7f * Fracture + .73f * Grain;
	const float X = Roughness * (1.f - LedgeRoll) * Relief - Projection +
		Wing * (46.f * Broad + 9.f * Bed - 18.f - 137.f * FMath::Pow(1.f - Rise, 3.f));

	const float Vein = 1.f - FMath::SmoothStep(.0f, .035f, FMath::Abs(Bed - .36f));
	const float Cooled = FMath::SmoothStep(-.54f, .51f, Stain);
	const FLinearColor Stone = FMath::Lerp(Granite, FLinearColor(.255f, .239f, .219f), Cooled);
	const float Lichen = FMath::SmoothStep(.31f, .48f, Stain + .32f * Grain) * Roughness;
	const FLinearColor Weathered = FMath::Lerp(Stone, FLinearColor(.195f, .188f, .104f), Lichen);
	const float Polish = (1.f - Near) * (.27f + .21f * Wear) + .09f * FMath::SmoothStep(1.f, 10.f, Projection);
	const float Light = 1.f + .23f * Grain + .23f * Bed - .31f * Fracture - .13f * Broad - .22f * Recess;
	const float FootShade = .63f + .37f * FMath::SmoothStep(0.f, 24.f, Z);
	Mesh.Point({X, Y, Rise * Crest(Y)}, FMath::Lerp(Weathered, Quartz, Polish + .31f * Vein) * Light * FootShade);
}

void Wall(FSurface& Mesh)
{
	Mesh.Grid(2 * HalfColumns, Rows, [&](int32 U, int32 V)
	{
		WallPoint(Mesh, U - HalfColumns, V);
	});

	// Copy the actual contour to seal the summit, including the notch at the seam.
	constexpr int32 ShelfRows = 14;
	Mesh.Grid(Stride - 1, ShelfRows, [&](int32 U, int32 V)
	{
		const FVector Lip = Mesh.Section.ProcVertexBuffer[Rows * Stride + U].Position;
		const float X = FMath::Lerp(float(Lip.X), 460.f, FMath::Square(float(V) / ShelfRows));
		const float Y = float(Lip.Y);
		const float N = Noise(.022f * X, .032f * Y);
		const float Z = float(Lip.Z) + 12.f * N * FMath::SmoothStep(115.f, 330.f, FMath::Abs(Y));
		Mesh.Point({X, Y, V == 0 ? Lip.Z : Z}, Granite * (1.11f + .32f * N));
	});

	for (int32 Side : {-1, 1})
	{
		Mesh.Grid(ShelfRows, Rows, [&](int32 U, int32 V)
		{
			const int32 Edge = Side < 0 ? 0 : Stride - 1;
			const FVector Face = Mesh.Section.ProcVertexBuffer[V * Stride + Edge].Position;
			const FVector Top = Mesh.Section.ProcVertexBuffer[(Rows + 1 + U) * Stride + Edge].Position;
			const float X = FMath::Lerp(float(Face.X), 460.f, FMath::Square(float(U) / ShelfRows));
			const float N = Noise(X * .016f, V * .025f);
			const float Y = float(Face.Y) + Side * 34.f * N * FMath::SmoothStep(0.f, 5.f, float(U))
				* (1.f - FMath::SmoothStep(float(Rows - 20), float(Rows), float(V)));
			const double CornerZ = Mesh.Section.ProcVertexBuffer[Rows * Stride + Edge].Position.Z;
			Mesh.Point({X, Y, Face.Z + (Top.Z - CornerZ) * V / Rows}, Granite * (.87f + .22f * N));
		}, Side < 0);
	}
}

// Interpolate directly along the rendered row, including its chipped edge.
// Core columns are two centimetres apart on either side of the crack.
struct FProfile
{
	const FProcMeshSection& Surface;
	float Y;

	FVector At(int32 Row) const
	{
		const float Across = (FMath::Abs(Y) - StartY) / Pitch;
		const int32 Index = FMath::FloorToInt(Across);
		const int32 Side = Y >= 0.f ? 1 : -1;
		const int32 A = Row * Stride + HalfColumns + Side * (FirstColumn + Index);
		return FMath::Lerp(Surface.ProcVertexBuffer[A].Position, Surface.ProcVertexBuffer[A + Side].Position,
			Across - Index);
	}

	// Lip heights are ordered even when the lip itself rolls down into a scoop.
	int32 BedBelow(float Z) const
	{
		int32 Bottom = 0, Top = Beds;
		while (Top - Bottom > 1)
		{
			const int32 Middle = (Bottom + Top) / 2;
			if (At(Middle * RowsPerBed).Z <= Z) Bottom = Middle;
			else Top = Middle;
		}
		return Bottom;
	}

	bool Contact(int32 Layer, FClimbContact& Out) const
	{
		const int32 Row = Layer * RowsPerBed;
		const FVector Lip = At(Row);
		const FVector Back = At(Row + 3);
		const float DepthHere = float(Back.X - Lip.X);
		if (DepthHere < 1.f || Back.Z - Lip.Z > 1.1) return false;

		// The tilted line across the knuckles determines how much purchase
		// each finger really has. A flake under just one finger won't hold.
		const FVector Left = FProfile{Surface, Y - 3.f}.At(Row);
		const FVector Right = FProfile{Surface, Y + 3.f}.At(Row);
		const float Slope = float(Right.Z - Left.Z) / 6.f;
		float Supported = 0.f;
		float Purchase = 0.f;
		for (float Offset : {-3.f, -1.f, 1.f, 3.f})
		{
			const FProfile Finger{Surface, Y + Offset};
			const FVector Edge = Finger.At(Row);
			const FVector End = Finger.At(Row + 3);
			const float Behind = float(FMath::Max(Lip.X, Edge.X));
			const float DepthUnderPad = FMath::Max(0.f, float(End.X) - Behind);
			const float Deviation = FMath::Abs(float(Edge.Z - Lip.Z) - Slope * Offset);
			const float Support = (1.f - FMath::SmoothStep(.3f, 1.7f, Deviation))
				* FMath::SmoothStep(.38f, 1.2f, DepthUnderPad);
			Supported += Support;
			Purchase += Support * FMath::Min(10.f, DepthUnderPad);
		}
		if (Supported < 2.15f) return false;

		Out.Point = Lip;
		Out.Width = 0.f;
		Out.bLedge = true;
		Out.DepthCm = DepthHere;
		Out.TiltDegrees = FMath::RadiansToDegrees(FMath::Atan(Slope));
		Out.Quality = FMath::SmoothStep(1.f, 8.f, .25f * Purchase);
		return true;
	}
};

// A talus shelf falls away into an alpine valley. Overlapping ridges get
// progressively bluer and less saturated to retain depth without volumetrics.
float Elevation(float X, float Y)
{
	const float R = FMath::Sqrt(X * X + Y * Y);
	const float Apron = FMath::SmoothStep(740.f, 1450.f, R);
	const float Drop = FMath::SmoothStep(750.f, 6700.f, R);
	const float Ridge = FMath::SmoothStep(4500.f, 11500.f, R);
	// The radial mesh becomes coarser with distance. Lengthen the wavelengths
	// to keep the horizon smooth without adding tens of thousands of vertices.
	const float Scale = 1.f / (5100.f + .34f * R);
	const float Hills = Noise(X * Scale, Y * Scale);
	const float RidgeLine = Noise(2.1f * X * Scale, 2.1f * Y * Scale);
	const float Peaks = .147f + .052f * FMath::Sin(R * .00026f + 2.6f * Hills)
		+ .15f * Hills + .042f * RidgeLine;
	const float Gravel = Noise(X * .002f, Y * .002f) * (1.f - Drop);
	return Apron * (63.f * Gravel + 348.f * RidgeLine) - 1470.f * Drop + R * Ridge * Peaks;
}

void Valley(FSurface& Mesh)
{
	constexpr int32 Sectors = 144;
	Mesh.Grid(Sectors, 116, [&](int32 U, int32 V)
	{
		const float Angle = UE_TWO_PI * (U % Sectors) / Sectors;
		const float Distance = FMath::Max(0.f, V - 32.f);
		const float Radius = 2.f + 22.f * V + .14f * Distance * Distance * Distance;
		const float X = Radius * FMath::Cos(Angle);
		const float Y = Radius * FMath::Sin(Angle);
		const float Z = Elevation(X, Y);
		const float Moss = Noise(X * .011f, Y * .013f);
		const FLinearColor Soil = FMath::Lerp(FLinearColor(.225f, .172f, .126f),
			FLinearColor(.115f, .126f, .058f), FMath::SmoothStep(-.2f, .44f, Moss));
		const float Haze = FMath::SmoothStep(2400.f, 42000.f, Radius);
		const float Grove = Noise(X * .00091f, Y * .00091f);
		const FLinearColor Forest = FMath::Lerp(FLinearColor(.031f, .071f, .055f),
			FLinearColor(.121f, .145f, .099f), FMath::SmoothStep(-.43f, .38f, Grove));
		const FLinearColor Ridge = FMath::Lerp(Forest, FLinearColor(.21f, .287f, .376f), Haze);
		const float Snow = FMath::SmoothStep(12500.f, 15000.f, Z + 1000.f * Moss);
		const FLinearColor Hills = FMath::Lerp(Ridge, FLinearColor(.72f, .775f, .811f), Snow);
		const float Shade = 1.f - .48f * (1.f - FMath::SmoothStep(0.f, 42.f, FMath::Abs(X)))
			* (1.f - FMath::SmoothStep(280.f, 470.f, FMath::Abs(Y)));
		Mesh.Point({X, Y, Z}, FMath::Lerp(Soil * Shade, Hills, FMath::SmoothStep(800.f, 3300.f, Radius)));
	});
	const int32 Center = Mesh.Section.ProcVertexBuffer.Num();
	Mesh.Point(FVector::ZeroVector, Granite * .33f);
	for (int32 U = 0; U < Sectors; ++U)
	{
		Mesh.Triangle(Center, U + 1, U);
	}
}

void Scree(FSurface& Mesh, const FVector& Origin, float Size, FRandomStream& Random)
{
	const float Skew = Random.FRandRange(-.4f, .4f);
	const float Flatten = Random.FRandRange(.45f, .83f);
	const FLinearColor Stone = Granite * Random.FRandRange(.59f, 1.17f);
	const int32 First = Mesh.Section.ProcVertexBuffer.Num();
	Mesh.Grid(7, 2, [&](int32 U, int32 V)
	{
		const float Angle = UE_TWO_PI * (U % 7) / 7.f;
		constexpr float Breadth[] = {.86f, 1.f, .61f};
		constexpr float Rise[] = {-.48f, .28f, .84f};
		const float R = Breadth[V] * (1.f + .17f * Noise(U % 7 + .7f, Size + V));
		const float X = R * FMath::Cos(Angle) + Rise[V] * Skew;
		const float Y = .78f * R * FMath::Sin(Angle);
		const float Z = Rise[V] * Flatten + Y * Skew * .43f;
		Mesh.Point(Origin + FVector(X, Y, Z) * Size, Stone * (.57f + Rise[V] * .53f));
	}, true);
	const int32 Zenith = Mesh.Section.ProcVertexBuffer.Num();
	Mesh.Point(Origin + FVector(.89f * Skew, 0.f, .89f * Flatten) * Size, Stone);
	for (int32 U = First + 16; U < Zenith - 1; ++U)
	{
		Mesh.Triangle(Zenith, U + 1, U);
	}
}

void GroundCover(FSurface& Mesh)
{
	FRandomStream Random(271);
	for (int32 I = 0; I < 90; ++I)
	{
		const float Y = Random.FRandRange(95.f, 385.f) * ((I & 1) ? 1.f : -1.f);
		const float X = Random.FRandRange(-370.f, -8.f);
		const float Z = Elevation(X, Y);
		Scree(Mesh, {X, Y, Z}, 2.f + 35.f * FMath::Pow(Random.FRand(), 5.f), Random);
		if (I < 24 && FMath::Abs(Y) <= 235.f)
		{
			Scree(Mesh, {X + 412.f, Y, Crest(Y) - 6.f}, Random.FRandRange(26.f, 46.f), Random);
		}
		// Irregular, two-sided blades. Wind bends the tips towards the cliff.
		for (int32 Blade = 0; Blade < 11; ++Blade)
		{
			const FVector Base = FVector(X + 7, Y, Z - 3) + Random.VRand() * 2.7;
			const FVector Tip = Base + FVector(Random.FRandRange(-4.f, 8.f),
				Random.FRandRange(-11.f, 11.f), Random.FRandRange(8.f, 23.f));
			const FVector Width = Random.VRand() * .66;
			for (int32 Side : {-1, 1})
			{
				const int32 Start = Mesh.Section.ProcVertexBuffer.Num();
				Mesh.Point(Base - Width * Side, {.057f, .061f, .018f});
				Mesh.Point(Base + Width * Side, {.077f, .074f, .026f});
				Mesh.Point(Tip, {.37f, .314f, .116f});
				Mesh.Triangle(Start, Start + 1, Start + 2);
			}
		}
	}
}
}

AClimbingCrag::AClimbingCrag()
{
	Rock = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Rock"));
	SetRootComponent(Rock);
	Rock->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Landscape = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Valley"));
	Landscape->SetupAttachment(Rock);
	Landscape->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Landscape->SetCastShadow(false);
}

void AClimbingCrag::Build(UMaterialInterface* Material)
{
	Crag::FSurface Cliff;
	Crag::Wall(Cliff);
	Crag::GroundCover(Cliff);
	Cliff.Upload(Rock, Material);

	Crag::FSurface Terrain;
	Crag::Valley(Terrain);
	Terrain.Upload(Landscape, Material);
}

FVector2D AClimbingCrag::CrackSection(float X, float Z)
{
	const float Bevel = .6f * FMath::Clamp(1.f - X / 1.5f, 0.f, 1.f);
	const float Taper = .2f * FMath::Clamp((X - 1.5f) / (Crag::Depth - 1.5f), 0.f, 1.f);
	const float Half = .5f * Crag::Opening(Z) + Bevel - Taper;
	const float Center = Crag::Seam(Z);
	return {Center - Half, Center + Half};
}

FVector AClimbingCrag::CrackPoint(float Z) const
{
	return GetActorTransform().TransformPosition({0.f, Crag::Seam(Z), Z});
}

float AClimbingCrag::SurfaceX(const FVector& Palm) const
{
	const FVector Local = GetActorTransform().InverseTransformPosition(Palm);
	const float Y = float(Local.Y);
	const float Z = float(Local.Z);
	const float Datum = float(GetActorLocation().X);
	const FProcMeshSection* Surface = Rock->GetProcMeshSection(0);
	if (!Surface || FMath::Abs(Y) <= 5.f || Z >= Crag::Height || Z <= 0.f) return Datum;

	const float Across = FMath::Clamp(FMath::Abs(Y), Crag::StartY, 110.f);
	const Crag::FProfile Profile{*Surface, Y < 0.f ? -Across : Across};
	const int32 Bed = Profile.BedBelow(Z);
	float X = 0.f;
	// Sweep the finger reach up the actual face and soften contact around
	// the ends of the sweep so the hand doesn't pop over a projecting lip.
	const int32 FirstRow = FMath::Max(0, Bed - 1) * Crag::RowsPerBed;
	const int32 LastRow = FMath::Min(Crag::Rows, (Bed + 2) * Crag::RowsPerBed);
	for (int32 Row = FirstRow; Row <= LastRow; ++Row)
	{
		const FVector P = Profile.At(Row);
		const float Delta = float(P.Z) - Z;
		const float Weight = FMath::SmoothStep(-8.f, -2.f, Delta) * (1.f - FMath::SmoothStep(8.f, 13.f, Delta));
		X = FMath::Min(X, Weight * float(P.X));
	}
	return Datum + X * FMath::SmoothStep(5.f, Crag::StartY, FMath::Abs(Y));
}

bool AClimbingCrag::FindGrip(const FVector& Palm, FClimbContact& Out) const
{
	const FVector Local = GetActorTransform().InverseTransformPosition(Palm);
	const float X = float(Local.X);
	const float Y = float(Local.Y);
	const float Z = float(Local.Z);
	if (Z < 8.f || Z > Crag::Height + 9.f || FMath::Abs(Y) > 110.f) return false;

	if (Z >= Crag::Height - 9.f && X >= -12.f && X <= 11.f)
	{
		const float Center = Crag::Seam(Crag::Height);
		const float Clear = .5f * Crag::Opening(Crag::Height) + 6.f;
		const float Side = Y >= Center ? 1.f : -1.f;
		const float Across = Center + Side * FMath::Max(Clear, FMath::Abs(Y - Center));
		Out = {};
		Out.Point = GetActorTransform().TransformPosition({0.f, Across, Crag::Height});
		Out.bLedge = true;
		Out.DepthCm = 14.f;
		Out.Quality = 1.f;
		return true;
	}

	const float Width = Crag::Opening(Z);
	if (X >= -11.f && X <= 14.f && Z < Crag::Height - 9.f
		&& FMath::Abs(Y - Crag::Seam(Z)) <= .5f * Width + 2.f)
	{
		Out = {};
		Out.Point = CrackPoint(Z);
		Out.Width = Width;
		Out.TiltDegrees = FMath::RadiansToDegrees(FMath::Atan((Crag::Seam(Z - 4.f) - Crag::Seam(Z + 4.f)) / 8.f));
		Out.DepthCm = Crag::Depth;
		if (Width < FClimbContact::HandWidthCm)
		{
			// A lock seats best just above a constriction. Wider, flaring
			// placements need more sustained effort from the forearm.
			const float Neck = FMath::Clamp((Width - Crag::Opening(Z - 6.f)) / .3f, 0.f, 1.f);
			Out.Quality = .46f + .12f * Neck - .19f * FMath::SmoothStep(2.4f, FClimbContact::HandWidthCm, Width);
			return true;
		}
		const float Fit = Width < FClimbContact::FistWidthCm ? FMath::Abs(Width - 4.5f) / 1.4f : FMath::Abs(Width - 7.f);
		Out.Quality = .64f - .24f * FMath::SmoothStep(0.f, 1.f, Fit);
		return true;
	}

	const FProcMeshSection* Surface = Rock->GetProcMeshSection(0);
	if (!Surface || FMath::Abs(Y) < Crag::StartY + 3.f || FMath::Abs(Y) > 106.f) return false;
	const Crag::FProfile Profile{*Surface, Y};
	const int32 Below = Profile.BedBelow(Z);
	float Best = TNumericLimits<float>::Max();
	for (int32 Layer : {Below, Below + 1})
	{
		if (Layer <= 0 || Layer >= Crag::Beds) continue;
		FClimbContact Candidate;
		if (!Profile.Contact(Layer, Candidate)) continue;
		const float DX = X - float(Candidate.Point.X);
		const float DZ = Z - float(Candidate.Point.Z);
		const float Distance = DX * DX + DZ * DZ;
		if (DX >= -12.f && DX <= 11.f && FMath::Abs(DZ) <= 9.f && Distance < Best)
		{
			Best = Distance;
			Out = Candidate;
			Out.Point = GetActorTransform().TransformPosition(Candidate.Point);
		}
	}
	return Best < TNumericLimits<float>::Max();
}

bool AClimbingCrag::FindSloper(const FVector& Palm, FClimbContact& Out) const
{
	using namespace Crag;
	const FVector Local = GetActorTransform().InverseTransformPosition(Palm);
	const float Y = float(Local.Y), Z = float(Local.Z);
	const FProcMeshSection* Surface = Rock->GetProcMeshSection(0);
	if (!Surface || Z < 8.f || Z >= Height || FMath::Abs(Y) > 110.f) return false;

	// Trace along +X through the visible face only. The first five strips beside
	// the seam follow its bends, while the rest are uniformly spaced in Y.
	const int32 Side = Y < Seam(Z) ? -1 : 1;
	const int32 Column = FirstColumn + FMath::FloorToInt((FMath::Abs(Y) - StartY) / Pitch);
	const int32 First = Column < FirstColumn ? MouthColumn : Column;
	const int32 Last = Column < FirstColumn ? FirstColumn : Column + 1;
	const FProfile Profile{*Surface, Side * FMath::Max(StartY, FMath::Abs(Y))};
	const int32 Bed = Profile.BedBelow(Z);
	const int32 FirstRow = FMath::Max(0, Bed - 1) * RowsPerBed;
	const int32 LastRow = FMath::Min(Beds, Bed + 2) * RowsPerBed;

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
		if (X >= Front) return;
		Front = X;
		// Each vertex normal already averages the adjacent faces. Interpolating
		// keeps the palm angle continuous across mesh diagonals.
		Normal = ((WA * A.Normal + WB * B.Normal + WC * C.Normal) / Area).GetSafeNormal();
	};
	const auto& V = Surface->ProcVertexBuffer;
	for (int32 Row = FirstRow; Row < LastRow; ++Row)
	{
		for (int32 Strip = First; Strip < Last; ++Strip)
		{
			const int32 A = Row * Stride + HalfColumns + (Side > 0 ? Strip : -Strip - 1);
			Intersect(V[A], V[A + 1], V[A + Stride + 1]);
			Intersect(V[A], V[A + Stride + 1], V[A + Stride]);
		}
	}
	if (Front - Local.X > 8. || Local.X - Front > 5. || Normal.X >= 0.) return false;
	Out = {};
	Out.Point = GetActorTransform().TransformPosition({Front, Local.Y, Local.Z});
	Out.Normal = GetActorTransform().TransformVectorNoScale(Normal);
	return true;
}

#if WITH_DEV_AUTOMATION_TESTS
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
	const auto* Surface = CastChecked<UProceduralMeshComponent>(Cliff->GetRootComponent())->GetProcMeshSection(0);
	if (!TestNotNull(TEXT("Rock mesh has been built"), Surface)) return false;
	const auto& V = Surface->ProcVertexBuffer;
	const FTransform Frame = Cliff->GetActorTransform();
	const FVector IntoWall = Frame.GetUnitAxis(EAxis::X);
	FClimbContact Hit;
	// Probe triangle interiors in the irregular strips beside the seam and the
	// regular grid. Sample mid-bed to avoid the overhanging folds at a lip.
	for (int32 Strip : {-32, -9, 8, 31})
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
		TestFalse(TEXT("Cannot reach back through the rock"), Cliff->FindSloper(Point + 14. * IntoWall, Hit));
	}
	TestFalse(TEXT("No palm support in an open crack"), Cliff->FindSloper(Cliff->CrackPoint(260.f), Hit));
	TestFalse(TEXT("Cannot palm beyond the route"), Cliff->FindSloper(Frame.TransformPosition({0., 120., 150.}), Hit));
	return true;
}
#endif
