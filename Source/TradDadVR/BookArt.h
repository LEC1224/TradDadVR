#pragma once

#include "BookPrint.h"
#include "CompGeom/PolygonTriangulation.h"
#include "Rendering/SlateResourceHandle.h"

// Batch the flat colours of a printed illustration in painter's order.
// The book widget repaints on page turns, independently of head movement.
struct FBookArt
{
	explicit FBookArt(FBookPrint& InPage) : Page(InPage) {}

	void Place(FVector2f Origin, float Scale = 1.f)
	{
		Offset = Origin;
		Zoom = Scale;
	}

	void Print()
	{
		FSlateDrawElement::MakeCustomVerts(Page.Out, Page.Layer++, FSlateResourceHandle(),
			Vertices, Indices, nullptr, 0, 0);
	}

	void Shape(FLinearColor Color, const TArray<FVector2f>& Outline)
	{
		PolygonTriangulation::TriangulateSimplePolygon(Outline, Triangles, false);
		const int32 Start = Vertices.Num();
		const FColor Dye = Color.ToFColorSRGB();
		for (FVector2f P : Outline) Point(P, Dye);
		for (const auto& Tri : Triangles) Triangle(Start + Tri.A, Start + Tri.B, Start + Tri.C);
	}

	void Oval(FLinearColor Color, FVector2f Centre, float Rx, float Ry)
	{
		const int32 Count = FMath::Max(Rx, Ry) > 20.f ? 36 : 16;
		const int32 Start = Vertices.Num();
		const FColor Dye = Color.ToFColorSRGB();
		for (int32 I = 0; I < Count; ++I)
		{
			float Sine, Cosine;
			FMath::SinCos(&Sine, &Cosine, I * UE_TWO_PI / Count);
			Point(Centre + FVector2f(Cosine * Rx, Sine * Ry), Dye);
			if (I >= 2) Triangle(Start, Start + I - 1, Start + I);
		}
	}

	// Rounded strokes with a variable radius give the limbs and seams
	// tapered silhouettes without a square end at every bend.
	struct FMark { float X, Y, Radius; };
	void Brush(FLinearColor Color, std::initializer_list<FMark> Marks)
	{
		const FColor Dye = Color.ToFColorSRGB();
		FVector2f Previous{};
		float Radius = 0.f;
		for (const auto& M : Marks)
		{
			const FVector2f P(M.X, M.Y);
			if (Radius > 0.f)
			{
				const FVector2f V = (P - Previous).GetSafeNormal();
				const FVector2f Across(-V.Y, V.X);
				const int32 Start = Vertices.Num();
				Point(Previous + Across * Radius, Dye);
				Point(P + Across * M.Radius, Dye);
				Point(P - Across * M.Radius, Dye);
				Point(Previous - Across * Radius, Dye);
				Triangle(Start, Start + 1, Start + 2);
				Triangle(Start, Start + 2, Start + 3);
			}
			Oval(Color, P, M.Radius, M.Radius);
			Previous = P;
			Radius = M.Radius;
		}
	}

private:
	void Point(FVector2f P, FColor Dye)
	{
		Vertices.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Page.Geo.GetAccumulatedRenderTransform(),
			Offset + P * Zoom, FVector2f::ZeroVector, Dye));
	}
	void Triangle(int32 A, int32 B, int32 C)
	{
		Indices.Add(A);
		Indices.Add(B);
		Indices.Add(C);
	}
	FBookPrint& Page;
	FVector2f Offset = FVector2f::ZeroVector;
	float Zoom = 1.f;
	TArray<FSlateVertex> Vertices;
	TArray<SlateIndex> Indices;
	TArray<UE::Geometry::FIndex3i> Triangles;
};
