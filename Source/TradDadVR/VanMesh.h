#pragma once

#include "CampMesh.h"

// Positions are in centimetres in the parked van, +X towards the windscreen.
// The camper material reserves alpha above .7 for its three textile and wood
// masks. Keep this tag unchanged when shading a vertex.
struct FVanMesh : FCampMesh
{
	static FLinearColor Wood(uint32 C) { return Paint(C, 1.f); }
	static FLinearColor Fabric(uint32 C) { return Paint(C, .88f); }
	static FLinearColor Cane(uint32 C) { return Paint(C, .78f); }
	static FLinearColor Shade(FLinearColor C, double S)
	{
		return FLinearColor(C.R*S, C.G*S, C.B*S, C.A);
	}

	const FLinearColor Oak = Wood(0xbe8454), Walnut = Wood(0x71442d), Birch = Wood(0xdea86e);
	const FLinearColor Linen = Fabric(0xe4cfab), Slate = Paint(0x263037), Rubber = Paint(0x171d24);
	const FLinearColor Brass = Paint(0xc08b47, .32f), Chrome = Paint(0x889492, .57f);
	const FLinearColor Sage = Paint(0x466359), Spice = Fabric(0xb24e32), Ink = Fabric(0x25373c);

	// Connect a regular grid, orienting its front to dP/du cross dP/dv.
	template<class Surface>
	void Sheet(int32 Cols, int32 Rows, FLinearColor Dye, Surface Point, bool bBack = false)
	{
		const int32 Start = P.Num(), Stride = Cols + 1;
		for (int32 J = 0; J <= Rows; ++J)
		for (int32 I = 0; I <= Cols; ++I)
		{
			const int32 K = P.Num();
			Vertex(Point(double(I)/Cols, double(J)/Rows), FVector::ZeroVector, Dye);
			if (!I || !J) continue;
			if (bBack) Indices.Append({K-Stride-1,K-Stride,K, K-Stride-1,K,K-1});
			else Indices.Append({K-Stride-1,K-1,K, K-Stride-1,K,K-Stride});
		}
		for (int32 J = 0; J <= Rows; ++J)
		for (int32 I = 0; I <= Cols; ++I)
		{
			const int32 K = Start + J*Stride + I;
			const FVector U = P[I<Cols ? K+1 : K] - P[I ? K-1 : K];
			const FVector V = P[J<Rows ? K+Stride : K] - P[J ? K-Stride : K];
			N[K] = (bBack ? V ^ U : U ^ V).GetSafeNormal();
		}
	}

	// Cross sections allow a seam to taper around a bolster, or run up
	// the outside and down the inside of a hollow vessel.
	struct FSection { double Z, RX, RY, X = 0., Y = 0.; };
	void Loft(FVector Base, FLinearColor Dye, std::initializer_list<FSection> Sections,
		double Power = 1., double Yaw = 0., int32 Segments = 24)
	{
		const FQuat R = FRotator(0., Yaw, 0.).Quaternion();
		const int32 First = P.Num();
		Sheet(Segments, int32(Sections.size())-1, Dye, [&](double U, double V)
		{
			const auto& S = Sections.begin()[FMath::RoundToInt(V*(Sections.size()-1))];
			auto Curve = [Power](double X) { return FMath::Sign(X)*FMath::Pow(FMath::Abs(X), Power); };
			const double T = U*2.*UE_DOUBLE_PI;
			return Base + R.RotateVector({S.X + S.RX*Curve(FMath::Cos(T)), S.Y + S.RY*Curve(FMath::Sin(T)), S.Z});
		});
		for (int32 J = First; J < P.Num(); J += Segments+1)
			N[J] = N[J+Segments] = (N[J]+N[J+Segments]).GetSafeNormal();
		// Cap the bottom and top without softening the silhouette.
		for (int32 I = 1; I < Segments-1; ++I)
		{
			const int32 Last = P.Num()-1-Segments;
			Indices.Append({First,First+I,First+I+1, Last,Last+I+1,Last+I});
		}
	}

	void Disc(FVector Centre, FVector U, FVector V, FLinearColor C, int32 Segments = 20)
	{
		const FVector Normal = (U ^ V).GetSafeNormal();
		const int32 Root = P.Num();
		Vertex(Centre, Normal, C);
		for (int32 J=0; J<=Segments; ++J)
		{
			const double A = 2.*UE_DOUBLE_PI*J/Segments;
			Vertex(Centre + U*FMath::Cos(A) + V*FMath::Sin(A), Normal, C);
			if (J) Indices.Append({Root,Root+J+1,Root+J});
		}
	}

	void Finish(const FTransform* ToCabin = nullptr);
	void Cab(FVanMesh& Lamps);
	void Chair(FVector C, double Yaw, bool bPassenger);
	void Galley(FVanMesh& Lamps);
	void Bunk(FVanMesh& Lamps);
	void Bedding();
	void HangRope(FClimbMesh& Rope);
	void RestingHarness();
	void Drapes(FVector Centre, double Width, double Height, double Yaw, FLinearColor Dye);
};
