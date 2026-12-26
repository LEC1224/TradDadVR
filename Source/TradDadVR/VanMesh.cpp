#include "VanMesh.h"

namespace
{
// Soft contact shading for the fixed conversion. Splat the cabin surfaces
// once, then test short, outward facing rays at each vertex. This keeps
// the moving headset free of per-eye shadow passes or screen-space AO.
struct FCabinOcclusion
{
	static constexpr int32 X = 260, Y = 130, Z = 158;
	TArray<uint8> Occupied;

	static int32 Cell(const FVector& V)
	{
		const int32 I = FMath::FloorToInt(V.X*.5) + 130;
		const int32 J = FMath::FloorToInt(V.Y*.5) + 65;
		const int32 K = FMath::FloorToInt(V.Z*.5) + 32;
		if (I < 0 || I >= X || J < 0 || J >= Y || K < 0 || K >= Z) return 0;
		return I+X*(J+Y*K);
	}

	explicit FCabinOcclusion(const FClimbMesh& M)
	{
		Occupied.SetNumZeroed(X*Y*Z);
		for (int32 I=0; I<M.Indices.Num(); I+=3)
		{
			const FVector A = M.P[M.Indices[I]], B = M.P[M.Indices[I+1]], C = M.P[M.Indices[I+2]];
			const int32 Across = 1+int32((B-A).Size()*.7);
			const int32 Along = 1+int32(FMath::Max((A-C).Size(), (B-C).Size())*.7);
			for (int32 J=0; J<=Along; ++J)
			{
				const double T = double(J)/Along;
				const FVector Start = FMath::Lerp(A,C,T), Step = (B-A)*((1.-T)/Across);
				for (int32 K=0; K<=Across; ++K) Occupied[Cell(Start + K*Step)] = 1;
			}
		}
		Occupied[0] = 0;
	}

	double Light(const FVector& At, const FVector& Normal) const
	{
		FVector U,V;
		Normal.FindBestAxisVectors(U,V);
		double Value = 1.;
		for (FVector D : {U,-U,V,-V,U*.7+V*.7,U*.7-V*.7,-U*.7-V*.7,-U*.7+V*.7})
		{
			const FVector Ray = Normal*.8 + D;
			if (Occupied[Cell(At + Ray*3.)]) Value -= .081;
			else if (Occupied[Cell(At + Ray*6.)]) Value -= .063;
			else if (Occupied[Cell(At + Ray*11.)]) Value -= .042;
			else if (Occupied[Cell(At + Ray*18.)]) Value -= .025;
		}
		return Value;
	}
};
}

void FVanMesh::Finish()
{
	const FCabinOcclusion Volume(*this);
	UV.Reserve(P.Num());
	for (int32 I=0; I<P.Num(); ++I)
	{
		const FVector Q = P[I];
		FLinearColor C = Colors[I].ReinterpretAsLinear();
		// Run grain along the side lining and across cabinet faces.
		const double X = Q.X, Y = Q.Y, Z = Q.Z;
		const bool bTop = FMath::Abs(N[I].Z) > .67;
		const bool bEnd = FMath::Abs(N[I].X) > .73;
		const double Across = bEnd ? Y : X;
		if (C.A > .94f) UV.Emplace(Across/95. + .017*Z, (bTop ? Y : Z)/38.);
		else if (C.A > .74f && C.A < .82f) UV.Emplace(Across/20., Z/12.);
		else UV.Emplace((X+Y*.81)/21., (Z+.42*Y-.53*X)/21.);

		// A soft pool of tungsten under the lockers and two reading lamps.
		// Lighting is baked into the static furniture, never the outdoor rock.
		auto Pool = [Q](FVector Centre, FVector Reach)
		{
			const double D = ((Q-Centre)/Reach).SizeSquared();
			const double T = FMath::Max(0., 1.-D);
			return T*T;
		};
		const double Warm = 1.12*Pool({31.,-56.,166.},{76.,48.,66.}) +
			.83*Pool({-65.,-65.,157.},{67.,62.,95.}) +
			.86*Pool({-178.,70.,136.},{74.,77.,81.}) +
			.68*Pool({100.,44.,155.},{78.,65.,94.}) +
			.67*Pool({-83.,77.,166.},{55.,55.,60.});
		const double Day = .56 + .4*FMath::SmoothStep(5.,114.,Z) +
			.16*FMath::SmoothStep(40.,87.,FMath::Abs(Y));
		const double AO = Volume.Light(Q,N[I]);
		C.R *= AO*(Day + Warm);
		C.G *= AO*(Day*.96 + Warm*.53);
		C.B *= AO*(Day*.97 + Warm*.21);
		Colors[I] = C.QuantizeRound();
	}
}
