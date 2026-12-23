#include "ClimbingCrag.h"

#include "ClimbCrack.h"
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
constexpr float Depth = FClimbCrack::Depth;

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
constexpr int32 HalfColumns = 168;
constexpr int32 Stride = 2 * HalfColumns + 1;
constexpr int32 MouthColumn = 6;
constexpr int32 FirstColumn = 11;
constexpr float StartY = 15.f;
constexpr float Pitch = 2.f;

// Extra vertices at each seam describe the actual depth of the slot,
// the bevel at the mouth, then a short fan back to the surrounding rock.
constexpr int32 Seams[] = {-138, -82, 0, 82, 138};

struct FColumn
{
	const FClimbCrack* Crack;
	int32 Offset;
	float Y;
	float X;
	float Top;
};

// Blend the slabs between cracks. Leave the mouth and its adjacent fan
// at the same depth and height as the physical jam profile.
FVector SlabAt(float Y)
{
	const auto Cracks = FClimbCrack::All();
	for (int32 I = 1; I < Cracks.Num(); ++I)
	{
		const FClimbCrack& A = Cracks[I - 1];
		const FClimbCrack& B = Cracks[I];
		if (Y < A.Y || Y > B.Y) continue;
		const float T = FMath::SmoothStep(A.Y + (A.Y == 0.f ? 86.f : 22.f),
			B.Y - (B.Y == 0.f ? 86.f : 22.f), Y);
		return {FMath::Lerp(A.X, B.X, T), Y, FMath::Lerp(A.Height, B.Height, T)};
	}
	const FClimbCrack& End = FClimbCrack::Nearest(Y);
	const float T = FMath::SmoothStep(22.f, 106.f, FMath::Abs(Y - End.Y));
	return {End.X + 32.f * T, Y, End.Height - 58.f * T};
}

FColumn ColumnAt(int32 Column)
{
	const auto Cracks = FClimbCrack::All();
	check(Cracks.Num() == UE_ARRAY_COUNT(Seams));
	// Interpolate only the gaps between crack fans. The original slab keeps
	// its fine grid through the two vertical flakes and the starting jugs.
	int32 Left = -HalfColumns;
	float LeftY = -472.f;
	for (int32 I = 0; I <= Cracks.Num(); ++I)
	{
		const bool bEnd = I == Cracks.Num();
		const bool bCentral = !bEnd && Cracks[I].Y == 0.f;
		const int32 Radius = bCentral ? 56 : FirstColumn;
		const float Fan = bCentral ? StartY : 22.f;
		const float Extent = Fan + Pitch * (Radius - FirstColumn);
		const int32 Right = bEnd ? HalfColumns : Seams[I] - Radius;
		const float RightY = bEnd ? 472.f : Cracks[I].Y - Extent;
		if (bEnd || Column < Right)
		{
			const float Y = FMath::Lerp(LeftY, RightY, float(Column - Left) / (Right - Left));
			const FClimbCrack& Crack = FClimbCrack::Nearest(Y);
			const FVector Slab = SlabAt(Y);
			return {&Crack, Y < Crack.Y ? -FirstColumn : FirstColumn, Y, float(Slab.X), float(Slab.Z)};
		}
		const int32 Offset = Column - Seams[I];
		if (Offset <= Radius)
		{
			const int32 Index = FMath::Abs(Offset);
			const float Near = FMath::Clamp(float(Index - MouthColumn) / (FirstColumn - MouthColumn), 0.f, 1.f);
			const float Y = Cracks[I].Y + FMath::Sign(Offset) * (Near * Fan + Pitch * FMath::Max(0, Index - FirstColumn));
			const FVector Slab = SlabAt(Y);
			return {&Cracks[I], Offset, Y, float(Slab.X), float(Slab.Z)};
		}
		Left = Seams[I] + Radius;
		LeftY = Cracks[I].Y + Extent;
	}
	checkNoEntry();
	return {};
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

struct FBed
{
	float Z;
	float Projection;
	float Roof = 0.f;
};

FBed BedAt(const FColumn& Column, int32 Layer)
{
	const float Y = Column.Y;
	const float LocalY = Y - Column.Crack->Y;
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
	const float Exposure = FMath::SmoothStep(4.f, 19.f, FMath::Abs(LocalY));
	float Mass = FMath::SmoothStep(-.26f, .65f, Hardness);
	// A deeper run of stone across the start gives both hands a place to settle.
	if (Z == 130.f || Z == 166.f)
	{
		Mass = FMath::Max(Mass, .96f - .42f * FMath::SmoothStep(10.f, 72.f,
			FMath::Abs(Y - (Z == 130.f ? -34.f : 34.f))));
	}
	// Long, staggered shelves link otherwise blank patches. Blend them
	// out around the original starting holds and the first vertical flake.
	const float Coverage = FMath::Max(FMath::SmoothStep(59.f, 85.f, FMath::Abs(Y)),
		FMath::SmoothStep(230.f, 320.f, Z));
	const float Run = FMath::Sin(.029f * Y + .083f * Z) + .4f * FMath::Sin(.054f * Y - .12f * Z);
	Mass = FMath::Max(Mass, .81f * Coverage * FMath::SmoothStep(.3f, .95f, Run));
	// A broken band of overhanging stone every few beds. Its nose
	// blends back into the slab above, leaving no horizontal shelf there.
	const float Phase = Column.Crack->Y * .047f;
	const int32 Sequence = Layer + 24 + FMath::RoundToInt(Phase);
	const float Centre = (Sequence % 8 == 3 ? -1.f : 1.f) * (37.f + 11.f * FMath::Sin(Z * .04f + Phase));
	const float Band = Sequence % 4 == 3 ? 1.f - FMath::SmoothStep(9.f, 24.f, FMath::Abs(LocalY - Centre)) : 0.f;
	const float Roof = Band * Exposure * (7.4f + 1.3f * Noise(Y * .09f, Z * .031f));
	return {Z + Fold, Exposure * (9.f * Mass * Mass + .9f * Mass) *
		(1.f - FMath::SmoothStep(0.f, .3f, Band)), Roof};
}

// Carry each row all the way through the face. Where erosion is strong, rows
// bunch at the lip and run back into the cliff before rising to the next bed.
// Where the projection dies away, they spread evenly over the wall again.
void WallPoint(FSurface& Mesh, const FColumn& Column, int32 Row)
{
	const FClimbCrack& Crack = *Column.Crack;
	const float Side = Column.Offset < 0 ? -1.f : 1.f;
	const int32 Index = FMath::Abs(Column.Offset);
	const int32 Layer = FMath::Min(Row / RowsPerBed, Beds - 1);
	const int32 Step = Row - Layer * RowsPerBed;
	const float Near = FMath::Clamp(float(Index - MouthColumn) / (FirstColumn - MouthColumn), 0.f, 1.f);
	const float BaseY = Column.Y;
	const float Distance = FMath::Abs(BaseY - Crack.Y);
	const FBed Lower = BedAt(Column, Layer);
	const FBed Upper = BedAt(Column, Layer + 1);
	const float Amount = FMath::SmoothStep(.1f, 1.05f, Lower.Projection);
	const float RiseFraction = float(Step) / RowsPerBed;
	const float RegularZ = FMath::Lerp(Lower.Z, Upper.Z, RiseFraction);
	float Z = RegularZ;
	float Projection = 0.f;
	float Recess = 0.f;
	float Undercut = 0.f;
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
		Projection = Lower.Projection * (1.f - Hollow - Back[Step]) + .58f * Lower.Roof * (1.f - RiseFraction);
		Recess = Amount * Back[Step];
	}
	else
	{
		const float T = FMath::Lerp(RiseFraction, (Step - 3.f) / (RowsPerBed - 3.f), Amount);
		Z = FMath::Lerp(Lower.Z, Upper.Z, T);
		const float Root = .10f + .18f * Noise(.058f * BaseY, .076f * Upper.Z);
		Projection = FMath::Lerp(-Hollow * Lower.Projection + .406f * Lower.Roof,
			(1.f - NextHollow) * Upper.Projection, FMath::SmoothStep(Root, .94f, T));
		// Hollow the slab below isolated roofs. The last two rows run from
		// the recess out to the nose, exposing a real downward-facing lip.
		if (Step >= RowsPerBed - 2)
		{
			Undercut = FMath::SmoothStep(.3f, 3.f, Upper.Roof);
			const bool bBack = Step == RowsPerBed - 2;
			const float Thickness = FMath::Min(3.8f, .20f * (Upper.Z - Lower.Z));
			Z = FMath::Lerp(Z, Upper.Z - Thickness - (bBack ? 0.f : .24f), Undercut);
			Projection = FMath::Lerp(Projection,
				(bBack ? -.42f : .58f) * Upper.Roof, Undercut);
			Recess = bBack ? Undercut : 0.f;
		}
	}

	const float Wear = Noise(Z * .065f, Side * 3.8f);
	const float Rise = Z / Height;
	const float WorldZ = Rise * Column.Top;
	if (Index <= MouthColumn)
	{
		constexpr float Inset[] = {Depth, Depth, 19, 10, 4, 1.5f, 0};
		const float X = Crack.X + Inset[Index];
		const FVector2D Edges = Crack.Section(X, WorldZ);
		const double Y = Index == 0 ? Crack.Point(WorldZ).Y : (Side < 0.f ? Edges.X : Edges.Y);
		const float Ambient = Index == MouthColumn ? 1.f : .085f + .56f * FMath::Square(1.f - Inset[Index] / Depth);
		Mesh.Point({X, Y, WorldZ}, Granite * Ambient * (1.f + .19f * Wear));
		return;
	}

	float Y = BaseY;
	// Carry a wandering seam into its surrounding slab so even a large
	// bend never folds the nearby stone across the opening.
	if (Crack.Y != 0.f && Distance < 78.f)
		Y += (1.f - Distance / 78.f) * float(Crack.Point(WorldZ).Y - Crack.Y);
	if (Near < 1.f)
	{
		const FVector2D Edges = Crack.Section(Crack.X, WorldZ);
		const double Center = Crack.Y == 0.f ? 0. : Crack.Point(WorldZ).Y;
		Y += (1.f - Near) * float((Side < 0.f ? Edges.X : Edges.Y) - Center);
	}
	const float Wing = FMath::SmoothStep(397.f, 472.f, FMath::Abs(BaseY));
	Y += Side * Wing * (68.f * FMath::Square(1.f - Rise) + 22.f * Noise(.005f * Z, .7f * Side));
	// Evaluate the backing face at a single height across the horizontal part
	// of each shelf so that the measured lip depth is the actual projection.
	const float ReliefZ = Step <= 3 ? FMath::Lerp(Z, Lower.Z, Amount) : FMath::Lerp(Z, Upper.Z, Undercut);
	const float Fold = ReliefZ + .19f * Y + 10.f * Noise(.012f * Y, .014f * ReliefZ);
	const float Bed = Noise(.008f * Y, .037f * Fold);
	const float Joint = FMath::Abs(Noise(.015f * Y - .004f * ReliefZ, .009f * Fold));
	const float Fracture = 1.f - FMath::SmoothStep(.0f, .085f, Joint);
	const float Grain = Noise(.15f * Y, .22f * ReliefZ);
	const float Stain = Noise(.025f * Y, .009f * ReliefZ + 47.f);
	const float Broad = Noise(.008f * Y + 18.f, .007f * ReliefZ);
	const float Roughness = FMath::SmoothStep(0.f, 17.f, Distance);
	const float LedgeRoll = FMath::SmoothStep(992.f, Height, Z);
	// Vertical flakes interrupt the bedding. Either exposed edge can support
	// lateral pulls, and both thin back into the slab between outcrops.
	const float Phase = Side + Crack.Y * .039f;
	const float Across = Distance + 2.8f * FMath::Sin(.028f * ReliefZ + Phase);
	const float Flake = FMath::SmoothStep(43.f, 45.f, Across) * (1.f - FMath::SmoothStep(55.f, 57.f, Across))
		* FMath::SmoothStep(-.2f, .65f, FMath::Sin(.029f * ReliefZ + Phase));
	const float Relief = 6.7f * Broad + 3.65f * Bed + 1.7f * Fracture + .73f * Grain - 5.5f * Flake;
	const float X = Column.X + Roughness * (1.f - LedgeRoll) * Relief - Projection +
		Wing * (18.f * Broad - 62.f * FMath::Pow(1.f - Rise, 3.f));

	const float Vein = 1.f - FMath::SmoothStep(.0f, .035f, FMath::Abs(Bed - .36f));
	const float Cooled = FMath::SmoothStep(-.54f, .51f, Stain);
	const FLinearColor Stone = FMath::Lerp(Granite, FLinearColor(.255f, .239f, .219f), Cooled);
	const float Lichen = FMath::SmoothStep(.31f, .48f, Stain + .32f * Grain) * Roughness;
	const FLinearColor Weathered = FMath::Lerp(Stone, FLinearColor(.195f, .188f, .104f), Lichen);
	const float Polish = (1.f - Near) * (.27f + .21f * Wear) + .09f * FMath::SmoothStep(1.f, 10.f, Projection);
	const float Light = 1.f + .23f * Grain + .23f * Bed - .31f * Fracture - .13f * Broad - .22f * Recess;
	const float FootShade = .63f + .37f * FMath::SmoothStep(0.f, 24.f, Z);
	Mesh.Point({X, Y, WorldZ}, FMath::Lerp(Weathered, Quartz, Polish + .31f * Vein) * Light * FootShade);
}

void Wall(FSurface& Mesh)
{
	FColumn Columns[Stride];
	for (int32 U = 0; U < Stride; ++U) Columns[U] = ColumnAt(U - HalfColumns);
	Mesh.Grid(Stride - 1, Rows, [&](int32 U, int32 V)
	{
		WallPoint(Mesh, Columns[U], V);
	});

	// Copy the actual contour to seal the summit, including the notch at the seam.
	constexpr int32 ShelfRows = 14;
	Mesh.Grid(Stride - 1, ShelfRows, [&](int32 U, int32 V)
	{
		const FVector Lip = Mesh.Section.ProcVertexBuffer[Rows * Stride + U].Position;
		const float X = FMath::Lerp(float(Lip.X), 460.f, FMath::Square(float(V) / ShelfRows));
		const float Y = float(Lip.Y);
		const float N = Noise(.022f * X, .032f * Y);
		// Keep the first metre and the mantle landing level with the lip.
		const float Z = float(Lip.Z) + 12.f * N * FMath::SmoothStep(150.f, 330.f, X - float(Lip.X));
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

// Index the generated rock once. The wider shoulders skew in all three
// axes, so neither the nearest column nor the bed can be inferred from
// distance to the crack. Leave the slot interior to the jam solver.
void IndexFace(const FProcMeshSection& Surface, TArray<FClimbStrip>& Face)
{
	Face.Reset();
	const auto& V = Surface.ProcVertexBuffer;
	for (int32 U = 0; U < Stride - 1; ++U)
	{
		const int32 Offset = ColumnAt(U - HalfColumns).Offset;
		if (Offset >= -MouthColumn && Offset < MouthColumn) continue;
		FClimbStrip& Strip = Face.AddDefaulted_GetRef();
		Strip.Column = U;
		Strip.Beds.Reserve(Beds + 1);
		for (int32 Bed = 0; Bed <= Beds; ++Bed)
		{
			// The horizontal cap duplicates the very last wall row for a sharp rim.
			const int32 Start = Bed == Beds ? Rows + 1 : Bed * RowsPerBed;
			const int32 Count = Bed == Beds ? 3 : RowsPerBed;
			FBox& Box = Strip.Beds.Emplace_GetRef(ForceInit);
			for (int32 Row = Start; Row <= Start + Count; ++Row)
			{
				const int32 A = Row * Stride + U;
				Box += V[A].Position;
				Box += V[A + 1].Position;
			}
			Strip.Bounds += Box;
		}
	}
}

// Visit nearby patches without allocating or scanning the whole mesh.
template <typename Visitor>
void VisitFace(const TArray<FClimbStrip>& Face, const FBox& Search, bool bIncludeRim, Visitor Visit)
{
	for (const FClimbStrip& Strip : Face)
	{
		if (!Strip.Bounds.Intersect(Search)) continue;
		for (int32 Bed = 0; Bed < Beds + int32(bIncludeRim); ++Bed)
		{
			if (!Strip.Beds[Bed].Intersect(Search)) continue;
			const int32 Row = Bed == Beds ? Rows + 1 : Bed * RowsPerBed;
			Visit(Row * Stride + Strip.Column, Bed == Beds ? 3 : RowsPerBed);
		}
	}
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

	void Sample(const FVector& A, const FVector& B, const FVector& C, const FVector& Lip0, const FVector& Lip1)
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
			const FVector Segment = Cut[1] - Cut[0];
			const double Length = Segment.Size();
			if (Segment.X < .001) continue;
			const FVector Axis = Segment / Length;
			const double Closest = (Origin - Cut[0]) | Axis;
			const double OffsetSq = (Origin - Cut[0] - Axis * Closest).SizeSquared();
			const double Reach = FClimbingHand::PadReach(I) - .04;
			if (OffsetSq > Reach * Reach) continue;
			const double Radius = FMath::Sqrt(Reach * Reach - OffsetSq);
			if (Closest + Radius <= 0. || Closest - Radius >= Length) continue;

			// The finger must clear the lip before it can curl over the edge.
			// Spend the length needed to get there before measuring purchase.
			const FVector End = Cut[0] + Axis * FMath::Min(Length, Closest + Radius);
			const FVector Edge = Lip1 - Lip0;
			const double Span = Bearing.Y == 0. ? Edge.Y : Edge.Z;
			if (FMath::Abs(Span) < .001) continue;
			const double T = (Bearing.Y == 0. ? End.Y - Lip0.Y : End.Z - Lip0.Z) / Span;
			const FVector Lip = Lip0 + Edge * FMath::Clamp(T, 0., 1.);
			const double Rise = (Lip - Base[I]) | Bearing;
			if (Base[I].X > Lip.X - .5 && Rise > -.5) continue;
			const double ToLip = FMath::Sqrt(FMath::Square(Base[I].X - Lip.X) + FMath::Square(FMath::Max(0., Rise + Pad)));
			const double Limit = Rise < -Pad ? Length : (Lip.X + Reach - ToLip - Cut[0].X) / Axis.X;
			if (Limit < FMath::Max(0., Closest - Radius)) continue;
			const FVector Touch = Cut[0] + Axis * FMath::Min3(Limit, Length, Closest + Radius);
			const FVector Delta = Touch - Origin;
			// A fully curled finger still has a minimum length. Reject targets
			// behind the knuckle or requiring backwards hyperextension.
			if (Delta.SizeSquared() < FMath::Square(2.73) || (Delta | Along) < -1.7 || (Delta | Back) > .85)
				continue;
			const float Purchase = float(Touch.X - Lip.X);
			if (Purchase <= FMath::Max(.65f, Hit.FingerDepth[I])) continue;
			Hit.FingerDepth[I] = Purchase;
			Hit.Pads[I] = Touch + Pad * N;
			Normals[I] = N;
		}
	}

	EClimbGrip Finish(const FTransform& Frame, bool bLeft, FClimbContact& Out) const
	{
		// Check the actual curl before accepting a triangle intersection.
		// A tip grazed against the rim, or a nail facing into the surface,
		// cannot support a pull. Use the same joint solve as the visible hand.
		FVector Average = FVector::ZeroVector;
		for (int32 I = 0; I < 4; ++I)
			if (Hit.FingerDepth[I] > 0.f) Average += Normals[I];
		const FVector Tangent = FVector::VectorPlaneProject(FVector::ForwardVector, Average.GetSafeNormal()).GetSafeNormal();
		auto Local = [&](const FVector& V)
		{
			return FVector(V | Along, (V | Across) * (bLeft ? -1. : 1.), V | Back);
		};
		Out = {};
		for (int32 I = 0; I < 4; ++I)
		{
			if (Hit.FingerDepth[I] <= 0.f) continue;
			const FVector Goal = Local(Hit.Pads[I] - Base[I]);
			const FClimbDigit D = FClimbingHand::CurlToPad(I, Goal, Local(Tangent));
			const FVector Centre = FMath::Lerp(D.Second, D.Tip, FClimbingHand::PadFraction);
			const double Thickness = FClimbingHand::PadRadius(I) * (D.Back | Local(Normals[I]));
			if (!Centre.Equals(Goal, .01) || Thickness < Pad) continue;
			Out.FingerDepth[I] = Hit.FingerDepth[I];
			Out.Pads[I] = Frame.TransformPosition(Hit.Pads[I]);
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
			Scree(Mesh, {FMath::Max(X + 412.f, 210.f), Y, SlabAt(Y).Z - 6.f}, Random.FRandRange(26.f, 46.f), Random);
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

void AClimbingCrag::Build(UMaterialInterface* Material, UMaterialInterface* TerrainMaterial)
{
	Crag::FSurface Cliff;
	Crag::Wall(Cliff);
	Crag::IndexFace(Cliff.Section, Face);
	Crag::GroundCover(Cliff);
	Cliff.Upload(Rock, Material);

	Crag::FSurface Terrain;
	Crag::Valley(Terrain);
	Terrain.Upload(Landscape, TerrainMaterial);
}

FVector2D AClimbingCrag::CrackSection(float X, float Z)
{
	return FClimbCrack::Nearest(0.).Section(X, Z);
}

FVector AClimbingCrag::CrackPoint(float Z) const
{
	return GetActorTransform().TransformPosition(FClimbCrack::Nearest(0.).Point(Z));
}

// Interpolate the actual lip, including the lower, irregular shoulders.
FVector AClimbingCrag::RimAt(double Y) const
{
	using namespace Crag;
	const auto& V = Rock->GetProcMeshSection(0)->ProcVertexBuffer;
	int32 Lo = Rows * Stride, Hi = Lo + Stride - 1;
	while (Hi - Lo > 1)
	{
		const int32 Mid = (Lo + Hi) / 2;
		if (V[Mid].Position.Y < Y) Lo = Mid;
		else Hi = Mid;
	}
	const FVector& A = V[Lo].Position;
	const FVector& B = V[Hi].Position;
	return FMath::Lerp(A, B, FMath::Clamp((Y - A.Y) / (B.Y - A.Y), 0., 1.));
}

double AClimbingCrag::FaceDepth(const FVector& Position) const
{
	FClimbContact Surface;
	if (FindSloper(Position, Surface, true)) return Surface.Point.X;
	// Keep the eyes in front of the crack even when the ray goes inside.
	const FClimbCrack& Crack = FClimbCrack::Nearest(Position.Y);
	if (FMath::Abs(Position.Y - Crack.Point(Position.Z).Y) < 14.) return Crack.X;
	return RimAt(Position.Y).X;
}

EClimbGrip AClimbingCrag::FindFaceGrip(const FTransform& Palm, bool bLeft, FClimbContact& Out) const
{
	using namespace Crag;
	Out = {};
	const FTransform Frame = GetActorTransform();
	const FTransform Local = Palm.GetRelativeTransform(Frame);
	const FVector P = Local.GetLocation();
	const FProcMeshSection* Surface = Rock->GetProcMeshSection(0);
	if (!Surface || P.Z < 8.) return EClimbGrip::Free;

	FFaceProbe Probe(Local, bLeft);
	const auto& V = Surface->ProcVertexBuffer;
	const bool bLateral = Probe.Bearing.Y != 0.;
	const FBox Reach = FBox::BuildAABB(P, FVector(14.));
	VisitFace(Face, Reach, true, [&](int32 Start, int32 Count)
	{
		for (int32 Step = 0; Step < Count; ++Step)
		{
			if (!bLateral && (Probe.Bearing.Z > 0. ? Step > 2 : Step != RowsPerBed - 2)) continue;
			const int32 Index = Start + Step * Stride;
			const FVector& A = V[Index].Position;
			const FVector& B = V[Index + 1].Position;
			const FVector& C = V[Index + Stride].Position;
			const FVector& D = V[Index + Stride + 1].Position;
			// An undercut slopes down from the recess to the nose. A steep
			// section of slab below an ordinary shelf has no underside.
			if (Probe.Bearing.Z < 0. && C.Z >= A.Z && D.Z >= B.Z) continue;
			const int32 LipIndex = bLateral ? Index + (A.X + C.X > B.X + D.X ? 1 : 0)
				: Probe.Bearing.Z > 0. ? Start : Index + Stride;
			const FVector& Lip0 = V[LipIndex].Position;
			const FVector& Lip1 = V[LipIndex + (bLateral ? Stride : 1)].Position;
			Probe.Sample(A, B, D, Lip0, Lip1);
			Probe.Sample(A, D, C, Lip0, Lip1);
		}
	});
	const EClimbGrip Grip = Probe.Finish(Frame, bLeft, Out);
	if (Grip != EClimbGrip::Free) return Grip;

	return FindPalmSupport(Palm, Out) ? EClimbGrip::Sloper : EClimbGrip::Free;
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
	if ((N | Up) < .30 || (N | Patch.Normal) < .8) return false;
	for (const FVector& P : {Above.Point, Below.Point, Left.Point, Right.Point})
	{
		if (FMath::Abs((P - Patch.Point) | N) > .6) return false;
	}
	const double Clearance = (Palm.GetLocation() - Patch.Point) | N;
	if (Clearance < -.5 || Clearance > 1.8) return false;

	Patch.Normal = N;
	Patch.Tangent = (Palm.GetUnitAxis(EAxis::Y) ^ N).GetSafeNormal();
	Patch.Quality = Patch.SloperQuality(Palm.GetRotation());
	if (Patch.Quality <= 0.f) return false;
	Out = Patch;
	return true;
}

float FClimbContact::SloperQuality(const FQuat& Orientation) const
{
	const double Press = -(Orientation.GetAxisX() | Normal);
	// A glancing wrist, the back of the hand and a karate chop all slip.
	if (Press < .36 || (Orientation.GetAxisZ() | Normal) < -.05 ||
		FMath::Abs(Orientation.GetAxisY() | Normal) > .55) return 0.f;
	return float(Press * Press);
}

// Try a small amount of wrist flexion, keeping the wrist and the chosen
// side of the edge fixed. Every candidate must pass the same rock and
// finger-length tests as the player's original pose.
EClimbGrip AClimbingCrag::SeatFaceGrip(FTransform& Palm, bool bLeft, FClimbContact& Out) const
{
	// Skip all five wrist poses in open air. Include the extra travel of
	// the assisted wrist on top of the original finger search radius.
	const FBox Reach = FBox::BuildAABB(GetActorTransform().InverseTransformPosition(Palm.GetLocation()), FVector(16.));
	if (!Face.ContainsByPredicate([&](const FClimbStrip& Strip) { return Strip.Bounds.Intersect(Reach); }))
	{
		Out = {};
		return EClimbGrip::Free;
	}
	EClimbGrip Best = FindFaceGrip(Palm, bLeft, Out);
	const FTransform Raw = Palm;
	if (Best != EClimbGrip::Sloper && Out.Quality > .91f) return Best;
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
		const EClimbGrip Grip = FindFaceGrip(Candidate, bLeft, Test);
		if (Grip == EClimbGrip::Free || Grip == EClimbGrip::Sloper || Test.FingerCount < 2) continue;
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

bool AClimbingCrag::FindSloper(const FVector& Palm, FClimbContact& Out, bool bTrace) const
{
	using namespace Crag;
	const FVector Local = GetActorTransform().InverseTransformPosition(Palm);
	const FProcMeshSection* Surface = Rock->GetProcMeshSection(0);
	if (!Surface || Local.Z < 8.) return false;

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
		// At a sharp fold, lighting normals may turn away even though
		// the ray hit a solid, front-facing triangle.
		if (Normal.X >= 0.) Normal = ((PC - PA) ^ (PB - PA)).GetSafeNormal();
	};
	const auto& V = Surface->ProcVertexBuffer;
	const FBox Ray = FBox::BuildAABB(Local, FVector(UE_BIG_NUMBER, 0., 0.));
	VisitFace(Face, Ray, false, [&](int32 Start, int32 Count)
	{
		for (int32 Step = 0; Step < Count; ++Step)
		{
			const int32 A = Start + Step * Stride;
			Intersect(V[A], V[A + 1], V[A + Stride + 1]);
			Intersect(V[A], V[A + Stride + 1], V[A + Stride]);
		}
	});
	if (Normal.X >= 0. || (!bTrace && (Front - Local.X > 8. || Local.X - Front > 5.))) return false;
	Out = {};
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
		TestTrue(TEXT("One finger alone cannot anchor the climber"),
			Shelf(.6, 4.) == EClimbGrip::Free && Hit.FingerCount == 0 && Hit.Quality == 0.f);
		TestTrue(TEXT("Brushing the rim with all four tips gives no leverage"),
			Shelf(5., .4) == EClimbGrip::Free && Hit.FingerCount == 0 && Hit.Quality == 0.f);
	}
	return true;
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
	const auto* Surface = CastChecked<UProceduralMeshComponent>(Cliff->GetRootComponent())->GetProcMeshSection(0);
	if (!TestNotNull(TEXT("Rock mesh has been built"), Surface)) return false;
	const auto& V = Surface->ProcVertexBuffer;
	const FTransform Frame = Cliff->GetActorTransform();
	const FVector IntoWall = Frame.GetUnitAxis(EAxis::X);
	FClimbContact Hit;
	const auto Cracks = FClimbCrack::All();
	for (int32 U = 1; U < Stride; ++U)
	{
		const int32 Top = Rows * Stride + U;
		if (!TestTrue(TEXT("The rim never folds across a crack"), V[Top].Position.Y > V[Top - 1].Position.Y))
			return false;
	}
	for (int32 I = 0; I < Cracks.Num(); ++I)
	{
		const FClimbCrack& Crack = Cracks[I];
		for (int32 Row = 0; Row <= Rows; Row += 7)
		{
			const int32 Centre = Row * Stride + HalfColumns + Seams[I];
			const FVector Mouth = Crack.Point(V[Centre].Position.Z);
			for (int32 Offset = 1; Offset <= MouthColumn; ++Offset)
			{
				const FVector& A = V[Centre - Offset].Position;
				const FVector& B = V[Centre + Offset].Position;
				const FVector2D Edges = Crack.Section(A.X, Mouth.Z);
				if (!TestTrue(TEXT("Both visible walls agree with the physical crack through its full depth"),
					A.Equals({B.X, Edges.X, Mouth.Z}, .001) && B.Equals({A.X, Edges.Y, Mouth.Z}, .001)))
					return false;
			}
			if (!TestFalse(TEXT("Open seams give no false palm support"),
				Cliff->FindSloper(Frame.TransformPosition(Mouth), Hit, true))) return false;
		}
	}
	// Probe triangle interiors in the irregular strips beside the seam and the
	// regular grid. Sample mid-bed to avoid the overhanging folds at a lip.
	for (int32 Strip : {-164, -116, -73, -64, -32, -9, 8, 31, 63, 72, 113, 163})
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
	TestFalse(TEXT("No rock beyond the cliff"), Cliff->FindSloper(Frame.TransformPosition({0., 800., 150.}), Hit, true));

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
	int32 Usable = 0;
	for (int32 Layer = 3; Layer < Beds; Layer += 4)
	{
		const double Y = (Layer % 8 == 3 ? -1. : 1.) * (37. + 11. * FMath::Sin(Bedding[Layer] * .04));
		const double Across = (FMath::Abs(Y) - StartY) / Pitch;
		const int32 Index = FMath::FloorToInt(Across);
		const int32 Side = Y >= 0. ? 1 : -1;
		const int32 A = (Layer * RowsPerBed - 1) * Stride + HalfColumns + Side * (FirstColumn + Index);
		const FVector Nose = FMath::Lerp(V[A].Position, V[A + Side].Position, Across - Index);
		bool bCaught = false;
		for (int32 HeightOffset = 0; HeightOffset <= 10; ++HeightOffset)
		{
			const FTransform Reach(Under.GetRotation(), Nose + FVector(-3., 0., HeightOffset));
			if (Cliff->FindFaceGrip(Reach * Frame, true, Hit) == EClimbGrip::Undercling &&
				Hit.FingerCount >= 2 && Hit.Normal.Z < -.5 && Hit.Quality > .3f) bCaught = true;
		}
		if (bCaught) ++Usable;
	}
	TestTrue(FString::Printf(TEXT("Independent usable undercuts throughout the climb (%d)"), Usable), Usable >= 8);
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
