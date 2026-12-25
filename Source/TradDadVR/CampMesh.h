#pragma once

#include "ClimbMesh.h"

// Batch static furnishings in centimetres, with the same vertex colour
// and metalness convention as the climbing hardware.
struct FCampMesh : FClimbMesh
{
	static FLinearColor Paint(uint32 RGB, float Metal = 0.f)
	{
		FLinearColor C(FColor(uint8(RGB >> 16), uint8(RGB >> 8), uint8(RGB)));
		C.A = Metal;
		return C;
	}

	void Block(FVector P0, FVector Size, FLinearColor Color, FRotator Rotation = FRotator::ZeroRotator)
	{
		const FQuat R = Rotation.Quaternion();
		const FVector Axes[] = {R.GetAxisX() * (.5 * Size.X), R.GetAxisY() * (.5 * Size.Y), R.GetAxisZ() * (.5 * Size.Z)};
		for (int32 I = 0; I < 3; ++I)
		{
			const FVector U = Axes[(I + 1) % 3], V = Axes[(I + 2) % 3];
			for (double S : {-1., 1.})
			{
				const FVector W = S * Axes[I], C = P0 + W;
				Face(C - U - V, C + U - V, C + U + V, C - U + V, W, Color);
			}
		}
	}

	// Soft corners on the seats, headrests and trim. Round the edges of
	// a cuboid by projecting a small grid onto its inset core.
	void Cushion(FVector Centre, FVector Size, double Bevel, FLinearColor Color, FRotator Rotation = FRotator::ZeroRotator)
	{
		const FQuat R = Rotation.Quaternion();
		const FVector Half = Size * .5;
		const FVector Core = Half - FVector(Bevel);
		for (int32 I = 0; I < 3; ++I)
		for (double S : {-1., 1.})
		{
			const int32 A = (I + 1) % 3, B = (I + 2) % 3;
			const double U[] = {-Half[A], -Core[A], Core[A], Half[A]};
			const double V[] = {-Half[B], -Core[B], Core[B], Half[B]};
			for (int32 J = 0; J < 4; ++J)
			for (int32 K = 0; K < 4; ++K)
			{
				FVector D;
				D[I] = S * Half[I];
				D[A] = U[K] * S;
				D[B] = V[J];
				const FVector Inside = D.BoundToBox(-Core, Core);
				const FVector Normal = (D - Inside).GetSafeNormal();
				const int32 End = P.Num();
				Vertex(Centre + R.RotateVector(Inside + Normal * Bevel), R.RotateVector(Normal), Color);
				if (J && K) Indices.Append({End - 5, End - 1, End, End - 5, End, End - 4});
			}
		}
	}

	void Ring(FVector Centre, FVector U, FVector V, double Radius, FLinearColor Color, int32 Steps = 28)
	{
		TArray<FVector, TInlineAllocator<40>> Points;
		for (int32 I = 0; I <= Steps; ++I)
		{
			const double T = 2. * UE_DOUBLE_PI * I / Steps;
			Points.Add(Centre + U * FMath::Cos(T) + V * FMath::Sin(T));
		}
		Tube(Points, Radius, Color);
	}
};
