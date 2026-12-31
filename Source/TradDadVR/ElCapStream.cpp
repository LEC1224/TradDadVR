#include "ClimbingCrag.h"
#include "CragWall.h"
#include "CragScatter.h"
#include "ElCapRoute.h"

#include "Algo/BinarySearch.h"
#include "Async/Async.h"

namespace ElCap
{
// Five independently replaceable pieces keep at least seven metres of
// full detail in each direction. The final cap stays indexed for walking.
constexpr int32 Radius = 2;
constexpr int32 Count = Radius * 2 + 1;
constexpr int32 Cap = Count;
constexpr int32 Below = Cap + 1;
constexpr int32 Above = Below + 1;

struct FSlice
{
	float Low, High;
	int32 Number;
	int32 Pitch;
	EClimbLevel Level;
	int32 FirstIndex = 0, LastIndex = 0;
};

struct FDetail
{
	Crag::FSurface Rock;
	FClimbBand Band;
};

// The fingers can read a 3 cm step that disappears in grazing sunlight.
// Measure the exposed ledge after carving. Cool its shaded root, lighten
// the worn lip and let the shadow fall off on the two rows underneath.
static void ShadeEdges(Crag::FSurface& Mesh, EClimbLevel Level, TConstArrayView<float> Joints)
{
	auto& V = Mesh.Section.ProcVertexBuffer;
	for (int32 Bed = 1; Bed + 1 < Joints.Num(); ++Bed)
	{
		const auto Move = MoveAt(Level, Joints[Bed], 82.f);
		if (Move == EMove::Crack) continue;
		const int32 Centre = Bed * Crag::RowsPerBed * Crag::Stride + Crag::HalfColumns;
		for (int32 I = -36; I <= 36; ++I)
		{
			const FVector& Lip = V[Centre + I].Position;
			const FVector& Back = V[Centre + I + 3 * Crag::Stride].Position;
			if (FMath::Abs(Lip.Z - Back.Z) > 1.) continue;
			const float Amount = FMath::SmoothStep(.72f, 3.25f, float(Back.X - Lip.X)) *
				(Move == EMove::Slab ? .73f : .45f);
			auto Tint = [&](int32 Step, FLinearColor Color)
			{
				auto& C = V[Centre + I + Step * Crag::Stride].Color;
				C = (C.ReinterpretAsLinear() * FMath::Lerp(FLinearColor::White, Color, Amount)).QuantizeRound();
			};
			Tint(-2, {.81f, .82f, .86f});
			Tint(-1, {.41f, .44f, .48f});
			Tint(0, {1.31f, 1.27f, 1.21f});
			Tint(2, {.66f, .68f, .72f});
			Tint(3, {.38f, .40f, .45f});
		}
	}
}

// No actors, scene components or shared random stream on worker threads.
// The section owns the same triangles that were indexed for the fingers.
static TUniquePtr<FDetail> Carve(FSlice Cut)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(ElCap_Carve);
	auto Result = MakeUnique<FDetail>();
	auto& Mesh = Result->Rock;
	auto& Band = Result->Band;
	const EClimbLevel Level = Cut.Level;
	FRandomStream Random((Level == EClimbLevel::Freerider ? 7043 : 1327) + 5197 * Cut.Number);
	TArray<float> Joints;
	// A slice boundary is a shared smooth row. Centre the beds on
	// either side to avoid losing an entire reach across the join.
	Joints.Add(Cut.Low);
	const float Spacing = FMath::Lerp(29.f, 36.f, Cut.Low / Height);
	auto Fill = [&](float End, bool bRail)
	{
		const float Start = Joints.Last();
		const float Offset = Start == Cut.Low ? .5f : 1.f;
		const int32 N = FMath::RoundToInt((End - Start) / Spacing + 1.f - Offset - (bRail ? .5f : 0.f));
		const float Step = (End - Start) / (N + Offset - (bRail ? 0.f : .5f));
		for (int32 I = 0; I < N; ++I)
		{
			const float Z = Start + (I + Offset) * Step;
			const float Scatter = MoveAt(Level, Z) == EMove::Slab ? 4.9f : 1.6f;
			Joints.Add(Z + Random.FRandRange(-Scatter, Scatter));
		}
		Joints.Add(End);
	};
	for (const auto& Rail : Traverses(Level))
		if (Rail.Z > Cut.Low && Rail.Z < Cut.High) Fill(Rail.Z, true);
	Fill(Cut.High, false);
	Crag::Wall(Mesh, Level, Joints, Height);
	ShadeEdges(Mesh, Level, Joints);
	Band.Rows = (Joints.Num() - 1) * Crag::RowsPerBed;
	Band.Bottom = Cut.Low;
	Band.Top = Cut.High;
	Band.LipStride = Cut.High == Height ? Crag::Stride : Crag::IsLedge(Level, Cut.High) ? Crag::LedgeStride : 0;
	Crag::IndexFace(Mesh.Section, Band, Level);
	Crag::Scatter(Mesh, Band, Level);
	Crag::IndexSplits(Mesh.Section, Band, Level);
	Mesh.Finish();
	return Result;
}

// Every boundary is a full row, identical on both sides of a detail
// switch. In between, keep both lips and the dark root of every fissure.
// The unequal rows are zipped in column order without T-junctions.
struct FProfile
{
	Crag::FColumn Columns[Crag::Stride];
	TArray<int32> Full, Coarse, Folded;

	explicit FProfile(EClimbLevel Level)
	{
		for (int32 U = 0; U < Crag::Stride; ++U)
		{
			Columns[U] = Crag::ColumnAt(U - Crag::HalfColumns, Level);
			Full.Add(U);
			const int32 D = FMath::Abs(Columns[U].Offset);
			const bool bKeep = D == 0 || D == Crag::MouthColumn ||
				(D >= Crag::FirstColumn && (U % 7 == 0 || U == Crag::Stride - 1));
			if (bKeep) Coarse.Add(U);
			// A coarsened wall must still turn all the way around the
			// flake. Include both tangencies and the narrow return.
			const float Y = FMath::Abs(Columns[U].Y);
			if (bKeep || (Y >= 25.f && Y <= 137.f && (U % 3 == 0 || Y >= 53.f))) Folded.Add(U);
		}
	}

	void Join(Crag::FSurface& Mesh, TConstArrayView<int32> Lower, TConstArrayView<int32> Upper) const
	{
		const int32 B = Mesh.Section.ProcVertexBuffer.Num() - Upper.Num();
		const int32 A = B - Lower.Num();
		int32 I = 0, J = 0;
		while (I + 1 < Lower.Num() || J + 1 < Upper.Num())
		{
			if (J + 1 == Upper.Num() || (I + 1 < Lower.Num() && Lower[I + 1] <= Upper[J + 1]))
			{
				Mesh.Triangle(A + I, A + I + 1, B + J);
				++I;
			}
			else
			{
				Mesh.Triangle(A + I, B + J + 1, B + J);
				++J;
			}
		}
	}

	void Append(Crag::FSurface& Mesh, FSlice& Slice) const
	{
		const EClimbLevel Level = Slice.Level;
		auto& Section = Mesh.Section;
		Slice.FirstIndex = Section.ProcIndexBuffer.Num();
		// Sample the heel and tip of a roof in the distant mesh too.
		// Otherwise the climb and the view from below disagree on the lip.
		float Spacing = 58.f;
		const float Mid = .5f * (Slice.Low + Slice.High);
		const bool bFolded = FlakeAt(Level, Mid) || FlakeAt(Level, Slice.Low) || FlakeAt(Level, Slice.High) ||
			CornerAt(Level, Mid).Amount > 0.f;
		const auto& Profile = bFolded ? Folded : Coarse;
		if (bFolded) Spacing = 31.f;
		for (const auto& Rail : Traverses(Level))
			if (Rail.RoofDepth && Rail.Z + 86.f > Slice.Low && Rail.Z < Slice.High) Spacing = 9.f;
		const int32 Intervals = FMath::RoundToInt((Slice.High - Slice.Low) / Spacing);
		for (int32 I = 0; I <= Intervals; ++I)
		{
			if (I == 0 && Slice.FirstIndex) continue;
			const float Z = FMath::Lerp(Slice.Low, Slice.High, float(I) / Intervals);
			const bool bAboveLip = I == 0 && Crag::IsLedge(Level, Slice.Low);
			const auto& Row = I == 0 || I == Intervals ? Full : Profile;
			for (int32 U : Row) Point(Mesh, Level, Columns[U], Z, 0.f, 0.f, bAboveLip);
			if (I > 0) Join(Mesh, I == 1 ? Full : Profile, Row);
		}
		if (Crag::IsLedge(Level, Slice.High))
		{
			// A single strip closes the small tread at viewing distance.
			for (int32 U : Full) Point(Mesh, Level, Columns[U], Slice.High, 0.f, 0.f, true);
			Join(Mesh, Full, Full);
		}
		Slice.LastIndex = Section.ProcIndexBuffer.Num();
	}
};

// The last clipped piece can be a whole pitch below the climber. Index
// the rendered distant surface too, so the rope never sees empty space
// when the detailed hand contacts move up to the next band.
struct FRun
{
	static constexpr int32 IndexCount = 3 * 24;
	FBox Bounds{ForceInit};
	int32 Start;
};

struct FUpcoming
{
	int32 Number = INDEX_NONE;
	TFuture<TUniquePtr<FDetail>> Job;

	void Prepare(const FSlice& Cut)
	{
		if (Number == Cut.Number) return;
		Number = Cut.Number;
		Job = Async(EAsyncExecution::ThreadPool, [Cut]() { return Carve(Cut); });
	}

	TUniquePtr<FDetail> Take()
	{
		Number = INDEX_NONE;
		return Job.Consume();
	}
};
}

struct FElCapStream
{
	TArray<ElCap::FSlice> Slices;
	TArray<TArray<ElCap::FRun>> DistantRuns;
	// The approach drops below the level start. Index the wings and the
	// short skirt under the crack in metre-wide strips, including enough
	// headroom for a standing player and a little room-scale movement.
	static constexpr double ApproachHeight = 500.;
	TMap<int32, TArray<int32>> Approach;

	void IndexApproach(const FProcMeshSection& Base)
	{
		const auto& V = Base.ProcVertexBuffer;
		const auto& Indices = Base.ProcIndexBuffer;
		constexpr double Reach = FCragWalk::Radius + 250.;
		for (int32 I = 0; I < Indices.Num(); I += 3)
		{
			const FVector& A = V[Indices[I]].Position;
			const FVector& B = V[Indices[I + 1]].Position;
			const FVector& C = V[Indices[I + 2]].Position;
			if (FMath::Min3(A.Z, B.Z, C.Z) > ApproachHeight) continue;
			const double Low = FMath::Max(-Reach, FMath::Min3(A.Y, B.Y, C.Y));
			const double High = FMath::Min(Reach, FMath::Max3(A.Y, B.Y, C.Y));
			for (int32 Y = FMath::FloorToInt32(Low / 100.); Y <= FMath::FloorToInt32(High / 100.); ++Y)
				Approach.FindOrAdd(Y).Add(I);
		}
	}

	int32 First = INDEX_NONE;
	ElCap::FUpcoming Up, Down;

	// Each complete distant pitch takes one draw. Only the two partial
	// pitches at the ends of the detailed range need trimmed index buffers.
	static void Trim(UProceduralMeshComponent* Piece, const FProcMeshSection& Source, int32 FirstIndex, int32 EndIndex)
	{
		if (EndIndex == FirstIndex)
		{
			Piece->SetVisibility(false);
			return;
		}
		FProcMeshSection Part;
		Part.ProcIndexBuffer.Append(Source.ProcIndexBuffer.GetData() + FirstIndex, EndIndex - FirstIndex);
		const uint32 Start = Part.ProcIndexBuffer[0];
		uint32 End = Start;
		for (uint32 Index : Part.ProcIndexBuffer) End = FMath::Max(End, Index + 1);
		Part.ProcVertexBuffer.Append(Source.ProcVertexBuffer.GetData() + Start, End - Start);
		for (auto& Index : Part.ProcIndexBuffer) Index -= Start;
		for (const auto& Vertex : Part.ProcVertexBuffer) Part.SectionLocalBox += Vertex.Position;
		Piece->SetProcMeshSection(0, Part);
		Piece->SetVisibility(true);
	}
};

TConstArrayView<int32> AClimbingCrag::ElCapApproachTriangles(const FVector& Local) const
{
	if (Local.Z <= FElCapStream::ApproachHeight)
		if (const auto* Strip = Stream->Approach.Find(FMath::FloorToInt32(Local.Y / 100.))) return *Strip;
	return {};
}

void AClimbingCrag::AddDistantTriangles(FRockFrontTile& Tile, const FBox& Search) const
{
	const auto& Slices = Stream->Slices;
	const int32 FirstHit = Algo::LowerBoundBy(Slices, Search.Min.Z, &ElCap::FSlice::High);
	for (int32 I = FirstHit; I < Slices.Num() - 1 && Slices[I].Low <= Search.Max.Z; ++I)
	{
		if (I >= Stream->First && I < Stream->First + ElCap::Count) continue;
		const auto& Surface = *PitchFaces[Slices[I].Pitch]->GetProcMeshSection(0);
		const auto& V = Surface.ProcVertexBuffer;
		const auto& Indices = Surface.ProcIndexBuffer;
		for (const auto& Run : Stream->DistantRuns[I])
		{
			if (!Run.Bounds.Intersect(Search)) continue;
			const int32 End = FMath::Min(Run.Start + ElCap::FRun::IndexCount, Slices[I].LastIndex);
			for (int32 J = Run.Start; J < End; J += 3)
				Tile.AddTriangle(V[Indices[J]].Position, V[Indices[J + 1]].Position, V[Indices[J + 2]].Position);
		}
	}
}

bool AClimbingCrag::DistantBlocksSight(const FVector& Eye, const FVector& Target) const
{
	// Outside the five live slices the visible surface is the coarse pitch mesh.
	const auto& Slices = Stream->Slices;
	const FVector Delta = Target - Eye;
	const FVector Inverse = Delta.Reciprocal();
	for (int32 I = 0; I < Slices.Num() - 1; ++I)
	{
		if (Slices[I].Low > FMath::Max(Eye.Z, Target.Z)) break;
		if (Slices[I].High < FMath::Min(Eye.Z, Target.Z) || (I >= Stream->First && I < Stream->First + ElCap::Count)) continue;
		for (const auto& Run : Stream->DistantRuns[I])
		{
			if (!FMath::LineBoxIntersection(Run.Bounds, Eye, Target, Delta, Inverse)) continue;
			const auto& Surface = *PitchFaces[Slices[I].Pitch]->GetProcMeshSection(0);
			const auto& V = Surface.ProcVertexBuffer;
			const auto& Id = Surface.ProcIndexBuffer;
			const int32 End = FMath::Min(Run.Start + ElCap::FRun::IndexCount, Slices[I].LastIndex);
			FVector P, N;
			for (int32 J = Run.Start; J < End; J += 3)
				if (FMath::SegmentTriangleIntersection(Eye, Target, V[Id[J]].Position,
					V[Id[J+1]].Position, V[Id[J+2]].Position, P, N)) return true;
		}
	}
	return false;
}

void AClimbingCrag::BuildElCap(UMaterialInterface* TerrainMaterial)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(ElCap_Build);
	Stream = MakeShared<FElCapStream>();
	auto& Slices = Stream->Slices;
	for (int32 I = 0; I < ElCap::PitchCount; ++I)
	{
		const float Base = ElCap::Bottom(I);
		const float Top = ElCap::Top(I);
		const int32 Steps = FMath::RoundToInt((Top - Base) / 400.f);
		float Low = Base;
		for (int32 J = 1; J <= Steps; ++J)
		{
			const float High = FMath::RoundToFloat(FMath::Lerp(Base, Top, float(J) / Steps));
			Slices.Add({Low, High, Slices.Num(), I, ClimbLevel});
			Low = High;
		}
	}

	// All render uploads and lifetime changes happen on the game thread.
	auto Summit = Async(EAsyncExecution::ThreadPool, [Last = Slices.Last()] { return ElCap::Carve(Last); });
	auto NewPiece = [this](bool bShadow)
	{
		auto* Tile = NewObject<UProceduralMeshComponent>(this);
		Tile->SetupAttachment(Rock);
		Tile->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Tile->SetCastShadow(bShadow);
		Tile->SetMaterial(0, ElCapGranite);
		Tile->RegisterComponent();
		return Tile;
	};
	for (int32 I = 0; I <= ElCap::Above; ++I) Tiles.Add(NewPiece(I <= ElCap::Cap));
	Bands.SetNum(ElCap::Cap + 1);
	ElCap::FProfile Profile(ClimbLevel);
	int32 Next = 0;
	Stream->DistantRuns.SetNum(Slices.Num());
	for (int32 I = 0; I < ElCap::PitchCount; ++I)
	{
		Crag::FSurface Distant;
		while (Next < Slices.Num() - 1 && Slices[Next].Pitch == I)
		{
			const int32 Index = Next++;
			auto& Cut = Slices[Index];
			Profile.Append(Distant, Cut);
			const auto& V = Distant.Section.ProcVertexBuffer;
			const auto& Indices = Distant.Section.ProcIndexBuffer;
			for (int32 K = Cut.FirstIndex; K < Cut.LastIndex; K += ElCap::FRun::IndexCount)
			{
				auto& Run = Stream->DistantRuns[Index].AddDefaulted_GetRef();
				Run.Start = K;
				const int32 End = FMath::Min(K + ElCap::FRun::IndexCount, Cut.LastIndex);
				for (int32 U = K; U < End; ++U) Run.Bounds += V[Indices[U]].Position;
			}
		}
		// The root bounds encompass both wings and the whole wall. Give
		// the renderer one local bound per pitch, so a view into the rock
		// can reject the pitches hundreds of metres above or below it.
		auto* Face = NewPiece(false);
		PitchFaces.Add(Face);
		Distant.Upload(Face, ElCapGranite, 0);
	}

	auto Top = Summit.Consume();
	const int32 Start = Top->Band.Rows * (Crag::Stride - 1) * 6;
	WalkMap.Index(Top->Rock.Section, FCragWalk::Summit, Start, Start + Crag::ShelfRows * (Crag::Stride - 1) * 6);
	Bands.Last() = MoveTemp(Top->Band);
	Bands.Last().Tile = Tiles[ElCap::Cap];
	Tiles[ElCap::Cap]->SetProcMeshSection(0, Top->Rock.Section);
	StreamElCap(163.);

	Crag::FSurface Flanks;
	FProcMeshSection Pines;
	ElCap::Massif(Flanks, Pines, WalkMap, ClimbLevel);
	Stream->IndexApproach(Flanks.Section);
	Crag::GroundCover(Flanks, ClimbLevel, &WalkMap);
	Flanks.Upload(Rock, ElCapGranite, 0);
	Rock->SetMaterial(1, Foliage->GetMaterial(0));
	Rock->SetProcMeshSection(1, Pines);
	Crag::BuildLandscape(Landscape, Foliage, TerrainMaterial, ElCapGranite, ClimbLevel, WalkMap);
}

void AClimbingCrag::StreamElCap(double EyeZ)
{
	const auto& Slices = Stream->Slices;
	const int32 Previous = Stream->First;
	// Hysteresis keeps a small head movement at a seam from alternating
	// between two buffers. Never recycle within reach of a loaded hand.
	if (Previous >= 0)
	{
		const auto& Centre = Slices[Previous + ElCap::Radius];
		if (EyeZ >= Centre.Low - 41. && EyeZ <= Centre.High + 41.) return;
	}
	const int32 Current = Algo::LowerBoundBy(Slices, EyeZ, &ElCap::FSlice::High);
	const int32 First = FMath::Clamp(Current - ElCap::Radius, 0, Slices.Num() - 1 - ElCap::Count);
	if (First == Previous) return;
	TRACE_CPUPROFILER_EVENT_SCOPE(ElCap_Stream);
	const int32 Last = First + ElCap::Count - 1;
	Stream->First = First;
	for (int32 I = First; I <= Last; ++I)
	{
		if (Previous >= 0 && I >= Previous && I < Previous + ElCap::Count) continue;
		auto Detail = Stream->Up.Number == I ? Stream->Up.Take() :
			Stream->Down.Number == I ? Stream->Down.Take() : ElCap::Carve(Slices[I]);
		const int32 Slot = I % ElCap::Count;
		// Invalidate only the cached rope cells whose source is changing.
		// Adjacent fine cells stay warm during a lead fall.
		for (auto& Tile : RockTiles)
		{
			if (Tile.Key.Y == MAX_int32) continue;
			const int32 Z = Tile.Key.Y * FRockFrontTile::Size;
			auto Changed = [Z](const FClimbBand& B)
			{
				return Z + FRockFrontTile::Size + 1 >= B.Bottom && Z <= B.Top + 1.;
			};
			if (Changed(Bands[Slot]) || Changed(Detail->Band)) Tile.Key = FIntPoint(MAX_int32, MAX_int32);
		}
		Bands[Slot] = MoveTemp(Detail->Band);
		Bands[Slot].Tile = Tiles[Slot];
		Tiles[Slot]->SetProcMeshSection(0, Detail->Rock.Section);
	}
	if (Last + 1 < Slices.Num() - 1) Stream->Up.Prepare(Slices[Last + 1]);
	if (First > 0) Stream->Down.Prepare(Slices[First - 1]);
	for (int32 P = 0; P < ElCap::PitchCount; ++P)
	{
		const bool Visible = P < Slices[First].Pitch || P > Slices[Last].Pitch;
		if (PitchFaces[P]->IsVisible() != Visible) PitchFaces[P]->SetVisibility(Visible);
	}
	const auto* Low = PitchFaces[Slices[First].Pitch]->GetProcMeshSection(0);
	const auto* High = PitchFaces[Slices[Last].Pitch]->GetProcMeshSection(0);
	Stream->Trim(Tiles[ElCap::Below], *Low, 0, Slices[First].FirstIndex);
	Stream->Trim(Tiles[ElCap::Above], *High, Slices[Last].LastIndex, High->ProcIndexBuffer.Num());
}
