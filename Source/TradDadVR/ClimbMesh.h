#pragma once

#include "ProceduralMeshComponent.h"

// Shared tube and surface builder for the rack and rope hardware.
struct FClimbMesh
{
	TArray<FVector> P, N;
	TArray<FVector2D> UV;
	TArray<FColor> Colors;
	TArray<int32> Indices;

	explicit FClimbMesh(int32 Capacity = 3000)
	{
		P.Reserve(Capacity);
		N.Reserve(Capacity);
		Colors.Reserve(Capacity);
		Indices.Reserve(3 * Capacity);
	}

	void Reset()
	{
		P.Reset();
		N.Reset();
		UV.Reset();
		Colors.Reset();
		Indices.Reset();
	}

	void Vertex(const FVector& Point, const FVector& Normal, FLinearColor Color)
	{
		P.Add(Point);
		N.Add(Normal);
		Colors.Add(Color.QuantizeRound());
	}

	void Face(FVector A, FVector B, FVector C, FVector D, const FVector& Outside, FLinearColor Color)
	{
		const int32 Start = P.Num();
		FVector Normal = ((C - A) ^ (B - A)).GetSafeNormal();
		if ((Normal | Outside) < 0.)
		{
			Swap(B, D);
			Normal *= -1.;
		}
		for (const FVector& V : {A, B, C, D}) Vertex(V, Normal, Color);
		Indices.Append({Start, Start + 1, Start + 2, Start, Start + 2, Start + 3});
	}

	// Carry the cross section through the bends of a cable or a forged
	// spine. A flattened section makes the sewn loops of the dogbone.
	void Sweep(std::initializer_list<FVector> Path, double Radius, FLinearColor Color,
		int32 Sides = 8, FVector Wide = FVector::ZeroVector, double Width = 0.)
	{
		Tube(MakeArrayView(Path.begin(), int32(Path.size())), Radius, Color, Sides, Wide, Width);
	}

	enum class ECaps { Both, EndOnly, None };

	void Tube(TConstArrayView<FVector> Points, double Radius, FLinearColor Color,
		int32 Sides = 8, FVector Wide = FVector::ZeroVector, double Width = 0., double RepeatCm = 0.,
		ECaps Caps = ECaps::Both, bool bWrapLength = false)
	{
		const int32 Last = Points.Num() - 1;
		// Textured sweeps duplicate the seam so no triangle interpolates
		// backwards across the tile. Use arc length, even on a short guide
		// between two fingers or when the particle count changes.
		const bool bTiled = RepeatCm != 0.;
		const int32 Stride = bTiled ? Sides + 1 : Sides;
		if (Last < 1 || Sides < 3) return;
		// All rings share one cross section. A long rope repeats the same
		// eight angles and colour several hundred times per frame.
		const FColor Paint = Color.QuantizeRound();
		const double R = Width > 0. ? Width : Radius;
		struct FSectionPoint
		{
			double X, Y, NX, NY, TextureU;
		};
		TArray<FSectionPoint, TInlineAllocator<16>> Ring;
		Ring.Reserve(Sides);
		for (int32 K = 0; K < Sides; ++K)
		{
			double S, C;
			FMath::SinCos(&S, &C, 2. * UE_DOUBLE_PI * K / Sides);
			Ring.Add({C * R, S * Radius, C * Radius, S * R, double(K) / Sides});
		}
		if (bTiled) UV.Reserve(P.Num() + Points.Num() * Stride);
		double Along = 0.;
		FVector U = Wide, V;
		FVector Tangent = FVector::UpVector;
		for (int32 J = 0; J <= Last; ++J)
		{
			if (bTiled && J) Along += FVector::Distance(Points[J - 1], Points[J]) / RepeatCm;
			// Pinned guides can coincide or fold back onto the previous link.
			// Carry the last valid frame instead of collapsing the ring.
			const FVector Delta = Points[FMath::Min(J + 1, Last)] - Points[FMath::Max(J - 1, 0)];
			Tangent = Delta.GetSafeNormal(UE_SMALL_NUMBER, Tangent);
			if (U.IsNearlyZero() || FMath::Abs(Tangent | U) > .9999) Tangent.FindBestAxisVectors(U, V);
			V = (Tangent ^ U).GetSafeNormal();
			U = V ^ Tangent;
			const int32 Start = P.Num();
			for (int32 K = 0; K < Sides; ++K)
			{
				const auto& Point = Ring[K];
				if (bTiled) UV.Emplace(Point.TextureU, Along);
				P.Add(Points[J] + U * Point.X + V * Point.Y);
				N.Add((U * Point.NX + V * Point.NY).GetSafeNormal());
				Colors.Add(Paint);
				const int32 A = Start + K, B = Start + (K + 1) % Stride;
				if (J > 0) Indices.Append({A - Stride, A, B, A - Stride, B, B - Stride});
				if (K > 0 && K < Sides - 1)
				{
					if (!J && Caps == ECaps::Both) Indices.Append({Start, A, B});
					if (J == Last && Caps != ECaps::None) Indices.Append({Start, B, A});
				}
			}
			if (bTiled)
			{
				const FVector SeamPoint = P[Start], SeamNormal = N[Start];
				P.Add(SeamPoint);
				N.Add(SeamNormal);
				Colors.Add(Paint);
				UV.Emplace(1., Along);
				// On a long, closely viewed strand, half-precision UVs would
				// eventually round away an entire braid repeat. Restart at a
				// coincident ring so no triangle crosses the change of tile.
				if (bWrapLength && Along >= 32. && J < Last)
				{
					Along -= 32.;
					for (int32 K = 0; K < Stride; ++K)
					{
						const FVector Position = P[Start+K], Normal = N[Start+K];
						P.Add(Position);
						N.Add(Normal);
						Colors.Add(Paint);
						UV.Emplace(double(K)/Sides, Along);
					}
				}
			}
		}
	}

	void Rod(FVector A, FVector B, double Radius, FLinearColor Color, int32 Sides = 8)
	{
		Sweep({A, B}, Radius, Color, Sides);
	}

	void Upload(UProceduralMeshComponent& Mesh) const
	{
		// UpdateMeshSection cannot change connectivity. Two different shapes
		// can have the same vertex count. Replace the section directly when
		// the topology changes, without first submitting an empty section.
		const FProcMeshSection* Old = Mesh.GetProcMeshSection(0);
		if (Old && Old->ProcVertexBuffer.Num() == P.Num() && Old->ProcIndexBuffer.Num() == Indices.Num() &&
			(Indices.IsEmpty() || !FMemory::Memcmp(Old->ProcIndexBuffer.GetData(), Indices.GetData(), Indices.Num() * sizeof(int32))))
			Mesh.UpdateMeshSection(0, P, N, UV, Colors, {});
		else
			Mesh.CreateMeshSection(0, P, Indices, N, UV, Colors, {}, false);
	}
};
