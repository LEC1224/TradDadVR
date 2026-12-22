#include "ClimbingCrag.h"

#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"

namespace Crag
{
constexpr float Height = 1000.f;
constexpr float Depth = 26.f;

struct FLedge
{
	float X, Y, Z, HalfSpan, Tilt;
};

// The same lip and fissure dimensions drive both the mesh and the hands.
constexpr FLedge Ledges[] = {
	{-13, -31, 130, 13, -1.1f}, {-14, 33, 166, 15, 0.6f},
	{-12, -38, 233, 12, 1.4f},  {-15, 31, 315, 14, -0.5f},
	{-13, -28, 419, 12, 0.7f},  {-12, 39, 487, 13, -1.4f},
	{-14, -35, 562, 15, -0.9f}, {-12, 30, 661, 12, 0.6f},
	{-15, -32, 753, 14, 1.2f},  {-13, 37, 824, 12, -1.1f},
	{-14, -31, 918, 15, -0.6f}, {-12, 30, 963, 13, 1.3f}
};

float Seam(float Z)
{
	return 4.f * FMath::Sin(Z / 89.f) + 2.3f * FMath::Sin(Z / 36.f) + 0.6f * FMath::Sin(Z / 15.f);
}

float Opening(float Z)
{
	return 8.f + 2.55f * FMath::Sin((Z - 198.f) / 51.f) + 0.45f * FMath::Sin(Z / 17.f);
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
	void Grid(int32 Columns, int32 Rows, AddPoint Emit, bool bFlip = false)
	{
		const int32 Start = Section.ProcVertexBuffer.Num();
		for (int32 V = 0; V <= Rows; ++V)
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

// A continuous section from the back of the crack, round the worn arris,
// then out to the buttresses. Most samples are spent within arm's reach.
constexpr int32 HalfColumns = 65;
constexpr int32 Rows = 400;

// Keep the playable rim flat and break up the outer shoulders of the formation.
float Crest(float Y)
{
	const float Edge = FMath::Abs(Y);
	const float Drop = (Y < 0.f ? 396.f : 277.f) * FMath::SmoothStep(122.f, 472.f, Edge);
	const float Outcrop = 63.f * Noise(.013f * Y, .84f) + 32.f * Noise(.029f * Y, .1f);
	return Height - Drop + Outcrop * FMath::SmoothStep(116.f, 221.f, Edge);
}

void WallPoint(FSurface& Mesh, int32 Column, float Z)
{
	const float Side = Column < 0 ? -1.f : 1.f;
	const int32 Index = FMath::Abs(Column);
	const float Radius = Opening(Z) * .5f;
	const float Center = Seam(Z);
	const float Wear = Noise(Z * .065f, Side * 3.8f);
	if (Index <= 5)
	{
		constexpr float X[] = {Depth, Depth, 19, 10, 4, 1};
		const float Inset = X[Index] / Depth;
		const float Y = Index == 0 ? Center : Center + Side * (Radius - .38f * Inset);
		const float Ambient = .085f + .56f * FMath::Square(1.f - Inset);
		Mesh.Point({X[Index], Y, Z}, Granite * Ambient * (1.f + .19f * Wear));
		return;
	}

	const float I = Index - 6.f;
	const float Offset = .58f + 1.82f * I + .48f * FMath::Square(FMath::Max(0.f, I - 34.f));
	const float Wing = FMath::SmoothStep(65.f, 390.f, Offset);
	const float Rise = Z / Height;
	const float Flare = 158.f * FMath::Square(1.f - Rise) - 46.f * Rise + 54.f * Noise(.005f * Z, .7f * Side);
	const float Y = Center + Side * (Radius + Offset + .32f * Wear + Wing * Flare);
	const float Fold = Z + .19f * Y + 10.f * Noise(.012f * Y, .014f * Z);
	const float Bed = Noise(.008f * Y, .037f * Fold);
	const float Joint = FMath::Abs(Noise(.015f * Y - .004f * Z, .009f * Fold));
	const float Fracture = 1.f - FMath::SmoothStep(.0f, .085f, Joint);
	const float Grain = Noise(.15f * Y, .22f * Z);
	const float Stain = Noise(.025f * Y, .009f * Z + 47.f);
	const float Broad = Noise(.008f * Y + 18.f, .007f * Z);
	const float Roughness = FMath::SmoothStep(0.f, 12.f, I);
	const float LedgeRoll = FMath::SmoothStep(992.f, Height, Z);
	float Relief = 4.f * Broad + 2.7f * Bed + 1.65f * Fracture + .65f * Grain;
	// Each lip grows from a wider sloping buttress below it.
	for (const FLedge& L : Ledges)
	{
		const float Below = L.Z - Z;
		if (Below > -8.f && Below < 38.f)
		{
			const float Along = (Y - L.Y + .27f * Below * L.Tilt) / (1.7f * L.HalfSpan);
			const float Footprint = FMath::Square(Along) + FMath::Square((Below - 15.f) / 23.f);
			Relief -= (4.8f + 2.f * Bed) * (1.f - FMath::SmoothStep(0.f, 1.f, Footprint));
		}
	}
	const float X = Roughness * (1.f - LedgeRoll) * Relief +
		Wing * (46.f * Broad + 9.f * Bed - 18.f - 137.f * FMath::Pow(1.f - Rise, 3.f)) + .32f * Wear;

	const float Vein = 1.f - FMath::SmoothStep(.0f, .035f, FMath::Abs(Bed - .36f));
	const float Cooled = FMath::SmoothStep(-.54f, .51f, Stain);
	const FLinearColor Stone = FMath::Lerp(Granite, FLinearColor(.255f, .239f, .219f), Cooled);
	const float Lichen = FMath::SmoothStep(.31f, .48f, Stain + .32f * Grain) * Roughness;
	const FLinearColor Weathered = FMath::Lerp(Stone, FLinearColor(.195f, .188f, .104f), Lichen);
	const float Polish = (1.f - FMath::SmoothStep(0.f, 4.f, I)) * (.27f + .21f * Wear);
	const float Light = 1.f + .23f * Grain + .23f * Bed - .31f * Fracture - .13f * Broad;
	const float FootShade = .63f + .37f * FMath::SmoothStep(0.f, 24.f, Z);
	Mesh.Point({X, Y, Rise * Crest(Y)}, FMath::Lerp(Weathered, Quartz, Polish + .31f * Vein) * Light * FootShade);
}

void Wall(FSurface& Mesh)
{
	Mesh.Grid(2 * HalfColumns, Rows, [&](int32 U, int32 V)
	{
		WallPoint(Mesh, U - HalfColumns, Height * V / Rows);
	});

	// Copy the actual contour to seal the summit, including the notch at the seam.
	constexpr int32 ShelfRows = 14;
	constexpr int32 Stride = 2 * HalfColumns + 1;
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

void Jug(FSurface& Mesh, const FLedge& L)
{
	// Side profile from buried base, up the overhang and into a shallow scoop.
	// The first two columns are the depth from the lip and height below it.
	constexpr float Profile[][3] = {
		{26,-29,.61f}, {12,-19,.72f}, {7,-14,.76f}, {3,-10,.81f},
		{.35f,-5,.88f}, {-.28f,-1.9f,.99f}, {0,0,1.08f}, {1.25f,.46f,1.16f},
		{3,.08f,1.04f}, {6,-.69f,.95f}, {10,-.5f,.87f}, {26,2,.76f}
	};
	Mesh.Grid(24, UE_ARRAY_COUNT(Profile) - 1, [&](int32 U, int32 V)
	{
		const float T = (U - 12.f) / 12.f;
		// Sweep the whole profile into the wall. Compressing the top groove
		// at the ends would turn its rear edge into a paper-thin fin.
		const float Chip = Noise(T * 3.4f, .29f * V + L.Z);
		const float Edge = T * T;
		const float Recess = Edge * (4.f + 22.f * Edge + 3.6f * T * L.Tilt);
		const float X = L.X + Profile[V][0] + Recess + 1.17f * Chip * FMath::Abs(T);
		const float Z = L.Z + Profile[V][1] + L.Tilt * T - 5.2f * Edge + 1.46f * Chip * FMath::Abs(T);
		const float Chalk = V >= 5 && V <= 8 ? .36f * (1.f - Edge) : 0.f;
		Mesh.Point({X, L.Y + T * L.HalfSpan, Z},
			FMath::Lerp(Granite, Quartz, Chalk) * (Profile[V][2] + .17f * Chip));
	});
}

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
	for (const Crag::FLedge& Ledge : Crag::Ledges)
	{
		Crag::Jug(Cliff, Ledge);
	}
	Crag::GroundCover(Cliff);
	Cliff.Upload(Rock, Material);

	Crag::FSurface Terrain;
	Crag::Valley(Terrain);
	Terrain.Upload(Landscape, Material);
}

float AClimbingCrag::SurfaceX(const FVector& Palm) const
{
	const FVector Local = GetActorTransform().InverseTransformPosition(Palm);
	for (const Crag::FLedge& L : Crag::Ledges)
	{
		const float Across = float(Local.Y) - L.Y;
		const float Below = L.Z + L.Tilt * Across / L.HalfSpan - float(Local.Z);
		if (Below < -9.f || Below > 23.f || FMath::Abs(Across) > L.HalfSpan + 3.f)
		{
			continue;
		}
		// Reserve room for the fingers just below the lip. Use a softer outline
		// than the actual stone so that a grazing hand doesn't catch at an edge.
		const float Side = 1.f - FMath::SmoothStep(.38f * L.HalfSpan, L.HalfSpan + 3.f, FMath::Abs(Across));
		const float Vertical = FMath::SmoothStep(-9.f, -1.f, Below) * (1.f - FMath::SmoothStep(8.f, 23.f, Below));
		return float(GetActorLocation().X) + L.X * Side * Vertical;
	}
	return float(GetActorLocation().X);
}

bool AClimbingCrag::FindGrip(const FVector& Palm, FClimbContact& Out) const
{
	const FVector Local = GetActorTransform().InverseTransformPosition(Palm);
	const float X = float(Local.X);
	const float Y = float(Local.Y);
	const float Z = float(Local.Z);
	auto Contact = [&](float Lip, float Across, float Up, float Width)
	{
		Out.Point = GetActorTransform().TransformPosition({Lip, Across, Up});
		Out.Width = Width;
		Out.bJug = Width == 0.f;
		return true;
	};

	// Grip a solid stretch of the rim, even when reaching over the seam.
	if (Z >= Crag::Height - 10.f && Z <= Crag::Height + 15.f && FMath::Abs(X) <= 16.f && FMath::Abs(Y) <= 110.f)
	{
		const float Center = Crag::Seam(Crag::Height);
		const float Clear = .5f * Crag::Opening(Crag::Height) + 6.f;
		const float Side = Y >= Center ? 1.f : -1.f;
		return Contact(0.f, Center + Side * FMath::Max(Clear, FMath::Abs(Y - Center)), Crag::Height, 0.f);
	}

	for (const Crag::FLedge& Ledge : Crag::Ledges)
	{
		if (FMath::Abs(X - Ledge.X) <= 15.f && FMath::Abs(Y - Ledge.Y) <= Ledge.HalfSpan
			&& FMath::Abs(Z - Ledge.Z) <= 11.f)
		{
			return Contact(Ledge.X, Ledge.Y, Ledge.Z, 0.f);
		}
	}

	const float Width = Crag::Opening(Z);
	const float Center = Crag::Seam(Z);
	if (X >= -15.f && X <= Crag::Depth && Z >= 8.f && Z < Crag::Height - 10.f
		&& FMath::Abs(Y - Center) <= .5f * Width + 7.f)
	{
		return Contact(0.f, Center, Z, Width);
	}
	return false;
}
