#include "ClimbForest.h"

#include "ProceduralMeshComponent.h"

namespace ClimbForest
{
namespace
{
const FVector Up = FVector::UpVector;

// Bake the canopy's own shade into the existing branch colours. The
// directional light still supplies the small changes across each spray.
FLinearColor CrownLight(const FVector& Out, float Height)
{
	const float Sun = -.632f * Out.X - .775f * Out.Y;
	const float Lit = FMath::Clamp(Height * .74f + Sun * .46f + .08f, 0.f, 1.f);
	return FMath::Lerp(FLinearColor(.52f, .63f, .77f), FLinearColor(1.59f, 1.38f, 1.04f), Lit);
}

FVector Radial(float Angle)
{
	return {FMath::Cos(Angle), FMath::Sin(Angle), 0.};
}

// Work in fractions of the plant's height. Each crown is built from the
// ends of the actual branches, including the small shoots around its edge.
struct FPlant
{
	FProcMeshSection& Mesh;
	FRandomStream& Random;
	EPlant Kind;
	FVector Base;
	float Height;
	int32 Detail;

	float Range(float A, float B) const { return Random.FRandRange(A, B); }

	int32 Point(FVector P, FVector N, FLinearColor Color)
	{
		FProcMeshVertex& V = Mesh.ProcVertexBuffer.Emplace_GetRef();
		V.Position = Base + Height * P;
		V.Normal = N.GetSafeNormal(UE_SMALL_NUMBER, Up);
		const FVector Axis = FMath::Abs(V.Normal.Z) < .95 ? Up : FVector::RightVector;
		V.Tangent = FProcMeshTangent((Axis ^ V.Normal).GetSafeNormal(), false);
		Color.A = 1.f;
		V.Color = Color.QuantizeRound();
		V.UV0 = FVector2D(.0078, .0078);
		Mesh.SectionLocalBox += V.Position;
		return Mesh.ProcVertexBuffer.Num() - 1;
	}

	void Face(int32 A, int32 B, int32 C)
	{
		Mesh.ProcIndexBuffer.Add(A);
		Mesh.ProcIndexBuffer.Add(B);
		Mesh.ProcIndexBuffer.Add(C);
	}

	void Blade(int32 A, int32 B, int32 C)
	{
		Face(A, B, C);
	}

	void BarkStrip(int32 Lower, int32 Upper, int32 Sides)
	{
		for (int32 I = 0; I < Sides; ++I)
		{
			const int32 J = (I + 1) % Sides;
			Face(Lower + I, Upper + I, Upper + J);
			Face(Lower + I, Upper + J, Lower + J);
		}
	}

	void Limb(FVector Start, FVector End, float R, FLinearColor Color)
	{
		const FVector Axis = (End - Start).GetSafeNormal(UE_SMALL_NUMBER, Up);
		const FVector A = (Axis ^ (FMath::Abs(Axis.Z) < .95 ? Up : FVector::RightVector)).GetSafeNormal();
		const FVector B = Axis ^ A;
		const int32 First = Mesh.ProcVertexBuffer.Num();
		for (int32 Ring = 0; Ring < 2; ++Ring)
		{
			for (int32 I = 0; I < 3; ++I)
			{
				const float Angle = UE_TWO_PI * I / 3.f;
				const FVector N = A * FMath::Cos(Angle) + B * FMath::Sin(Angle);
				Point(Ring ? End + N * (.42f * R) : Start + N * R, N, Color * Range(.68f, 1.18f));
			}
		}
		BarkStrip(First, First + 3, 3);
	}

	// The twig atlas has two sprays above two distant crowns. Cross
	// the sprays in three dimensions so they have depth from the side
	// and when looking down from a stance.
	void Spray(FVector Centre, float Radius, FLinearColor Color)
	{
		const bool bBirch = Kind == EPlant::Birch;
		const bool bCrown = Detail == 0 && Kind != EPlant::Juniper;
		const float Tile = bCrown ? .25f : .5f;
		const float U = bBirch ? Tile : 0.f;
		const float V = bCrown ? .5f : 0.f;
		const float Phase = Range(0.f, UE_TWO_PI);
		const float Width = Radius * (bCrown ? 1.24f : 1.47f);
		const float Depth = Radius * (bCrown ? 1.48f : bBirch ? 1.54f : .89f);
		// Overlap the two upright sprays with smaller angled ones to give
		// the crowns volume when viewed from above.
		for (int32 I = 0; I < (bCrown ? 5 : 3); ++I)
		{
			const bool bFlat = I >= 2;
			const FVector Side = Radial(Phase + I * (bCrown ? 1.29f : 1.53f));
			const FVector Away = Up ^ Side;
			const FVector Along = bFlat ? Away + (bCrown ? .53 : .22) * Up : Up + Away * Range(-.43f, .43f);
			const FVector Rise = Along * (bFlat ? Width : Depth);
			const FVector Across = Width * Side * Range(.83f, 1.12f);
			const FVector Offset = bCrown && bFlat ? Radius * (.33 * Side + .61 * Up) : FVector::ZeroVector;
			const int32 Start = Mesh.ProcVertexBuffer.Num();
			for (int32 J = 0; J < 4; ++J)
			{
				const bool bTip = J >= 2;
				const FVector Local = (J % 2 ? Across : -Across) + (bTip ? Rise : -Rise);
				const float Light = bFlat ? 1.07f : bTip ? 1.24f : .54f;
				const FVector Direction = Local.GetSafeNormal();
				const FVector Normal = Up + Direction * (bCrown ? .24 : .66);
				const FLinearColor Tint = bCrown ? Color * CrownLight(Direction, bTip ? .91f : .16f) : Color;
				const int32 Index = Point(Centre + Offset + (bCrown && bFlat ? .72 : 1.) * Local, Normal, Tint * Light);
				const double Bottom = bCrown ? .36 : .484;
				Mesh.ProcVertexBuffer[Index].UV0 = FVector2D(U + (J % 2 ? Tile - .016 : .016), V + (bTip ? .016 : Bottom));
			}
			Face(Start, Start + 2, Start + 3);
			Face(Start, Start + 3, Start + 1);
		}
	}

	// Close enough to touch. Broaden the roots into flutes and carry
	// longitudinal ridges up the trunk, flush under the webbing.
	int32 LowerTrunk(float R, float Wrap, float Phase, int32 Sides)
	{
		int32 Last = INDEX_NONE;
		for (int32 Row = 0; Row <= 32; ++Row)
		{
			const float Z = Row == 0 ? -87.f : Wrap + 8.f * (Row - 22);
			const int32 First = Mesh.ProcVertexBuffer.Num();
			const float Root = 1.f - FMath::SmoothStep(-8.f, 51.f, Z);
			const float Free = FMath::SmoothStep(8.f, 27.f, FMath::Abs(Z - Wrap));
			const FVector Lean = Radial(Phase + 1.f) * (.023 * (Wrap - Z) * Free);
			for (int32 I = 0; I < Sides; ++I)
			{
				const float A = Phase + UE_TWO_PI * I / Sides;
				const FVector N = Radial(A);
				const float Rib = FMath::Square(.5f + .5f * FMath::Cos(6.f * A + .007f * Z));
				const float Groove = FMath::PerlinNoise2D({10.3 * N.X + .016 * Z, 10.3 * N.Y + .013 * Z});
				const float Width = R * (1.f + Free * (.0007f * (Wrap - Z) + .12f * Groove)
					+ Root * (.21f + .84f * Rib));
				const float Light = (.91f + .94f * Groove) * (1.f - .54f * Root) * Range(.68f,1.18f);
				const int32 Index = Point((Up * Z + N * Width + Lean) / Height, N + Up * (Root * Rib * .5f),
					FLinearColor(.133f, .084f, .063f) * Light);
				// Reflect small patches of the bark atlas. Wrapping a single
				// strip around the circumference stretches its last triangle.
				const float U = FMath::Abs((Row % 24) - 12) / 12.f;
				const float V = FMath::Abs((I % 16) - 8) / 8.f;
				Mesh.ProcVertexBuffer[Index].UV0 = FVector2D(.026 + .48 * U + .037 * Groove, .895 + .094 * V);
			}
			if (Last != INDEX_NONE) BarkStrip(Last, First, Sides);
			Last = First;
		}
		return Last;
	}

	void Tree(float AnchorRadius = 0.f, float WrapHeight = 0.f)
	{
		const bool bBirch = Kind == EPlant::Birch;
		const bool bAnchor = AnchorRadius > 0.f;
		const FLinearColor Leaves = bBirch
			? FMath::Lerp(FLinearColor(.063f, .112f, .027f), FLinearColor(.161f, .21f, .059f), Random.FRand())
			: FMath::Lerp(FLinearColor(.022f, .045f, .027f), FLinearColor(.081f, .129f, .061f), Random.FRand());
		const FVector Lean = Radial(Range(0.f, UE_TWO_PI)) * Range(.025f, .15f);
		const FVector Bend = Up ^ Lean;
		const float Width = Range(.78f, 1.22f);
		const float Radius = bAnchor ? AnchorRadius / (Height - .91f * WrapHeight)
			: (bBirch ? .011f : .016f) * Range(.74f, 1.24f);
		const FLinearColor Bark = bBirch ? FLinearColor(.5f, .49f, .43f) : FLinearColor(.091f, .07f, .055f);
		const float Phase = Range(0.f, UE_TWO_PI);
		if (!Detail)
		{
			Limb(-Up * .04f, Lean + Up * .85f, Radius, Bark);
			Spray((Lean + Up) * .69, Width * Range(.213f, .287f), Leaves);
			return;
		}

		// Irregular rings keep the bark continuous around a crooked trunk.
		const int32 Sides = bAnchor ? 64 : Detail == 2 ? 9 : 5;
		const int32 Count = Detail == 2 ? 13 : 7;
		const float Crown = bBirch ? Range(.23f, .39f) : Range(.38f, .63f);
		int32 Last = bAnchor ? LowerTrunk(AnchorRadius, WrapHeight, Phase, Sides) : INDEX_NONE;
		for (int32 Ring = bAnchor ? 0 : -5; Ring < Count; ++Ring)
		{
			const float T = Ring == -5 ? -.045f : Ring < 0 ? .022f + (Crown - .022f) * (Ring + 4) * .25f
				: FMath::Lerp(Crown, .94f, float(Ring) / (Count - 1));
			const FVector P = Up * T + Lean * (T * T) + Bend * (.24f * FMath::Sin(9.f * T));
			const float R = Radius * (1.f - .91f * T) * (Ring == -5 ? 2.12f : Ring == -4 ? 1.24f : 1.f);
			const FLinearColor Wood = bBirch ? Bark : FMath::Lerp(Bark, FLinearColor(.204f, .127f, .08f), T);
			const int32 First = Mesh.ProcVertexBuffer.Num();
			for (int32 I = 0; I < Sides; ++I)
			{
				const FVector N = Radial(Phase + UE_TWO_PI * I / Sides);
				const bool bScar = bBirch && Random.FRand() < .18f;
				const int32 Index = Point(P + N * (R * Range(.91f, 1.09f)), N, Wood * (bScar ? .095f : Range(.64f, 1.13f)));
				Mesh.ProcVertexBuffer[Index].UV0 = FVector2D(.05 + .51 * T, .897 + .093 * I / Sides);
			}
			if (Last != INDEX_NONE) BarkStrip(Last, First, Sides);
			Last = First;
			if (Ring < 0) continue;

			// Offset successive boughs around the leader. Leave light between
			// the lower limbs, then tighten the forks near the top.
			const float F = float(Ring) / (Count - 1);
			const FVector Out = Radial(Phase + 2.4f * Ring + Range(-.37f, .37f));
			const FVector Across = Up ^ Out;
			const float Spread = Width * Range(.125f, .225f) * (1.f - .89f * F * F);
			const float Rise = (1.f - T) * (bBirch ? Range(.42f, .76f) : Range(.07f, .38f));
			const FVector Fork = P + Spread * (.56f * Out + Across * Range(-.16f, .16f)) + Up * (Rise * .36f - .016f);
			const FVector Tip = P + Out * Spread + Up * Rise;
			const float Size = Width * (Detail == 2 ? Range(.064f, .109f) : Range(.11f, .15f));
			const FLinearColor Twig = Wood * (bBirch ? .43f : .68f);
			const FLinearColor Green = Leaves * CrownLight(Out, F) * Range(.73f, 1.19f) * (.66f + T * .46f);
			if (Detail == 1)
			{
				Limb(P, Tip, R * .56f, Twig);
				Spray(Tip, Size, Green);
				Spray(.5 * (P + Tip), Size * .87f, Green * .81f);
				continue;
			}
			Limb(P, Fork, R * .56f, Wood);
			Limb(Fork, Tip, R * .32f, Twig);
			Spray(Tip, Size, Green);
			for (int32 Side : {-1, 1})
			{
				const FVector Shoot = Fork + Across * (Side * Size * Range(.51f, 1.16f))
					+ Out * (.16f * Spread) + Up * (Size * Range(-.27f, .59f));
				Limb(Fork, Shoot, R * .21f, Twig);
				Spray(Shoot, Size * Range(.67f, .96f), Green * Range(.68f, 1.08f));
			}
		}
		if (Detail == 2)
		{
			for (int32 I = 0; I < 6; ++I)
			{
				const FVector N = Radial(Phase + I * 2.4f);
				Limb(Up * .016f, N * Range(.039f, .072f) - Up * .024f, Radius * .63f, Bark * .56f);
				const float T = Range(bAnchor ? .31f : .12f, Crown);
				const FVector P = Up * T + Lean * (T * T) + Bend * (.18f * FMath::Sin(9.f * T));
				Limb(P, P + N * Range(.021f, .093f) + Up * Range(-.022f, .041f), Radius * .24f, Bark * .5f);
			}
		}
	}

	void Juniper()
	{
		const FLinearColor Green = FMath::Lerp(FLinearColor(.033f, .083f, .061f), FLinearColor(.108f, .145f, .066f), Random.FRand());
		const int32 Count = Detail == 2 ? 9 : Detail == 1 ? 5 : 3;
		const float Phase = Range(0.f, UE_TWO_PI);
		const float Width = Range(.52f, 1.09f);
		for (int32 I = 0; I < Count; ++I)
		{
			const float F = float(I) / Count;
			const FVector Axis = Radial(Phase + 2.4f * I);
			const FVector Tip = Axis * (F * Width) + Up * ((.78f - .56f * F) * Range(.78f, 1.1f));
			if (Detail || !I) Limb(-Up * .03f, Tip, .038f, FLinearColor(.09f, .055f, .031f));
			Spray(Tip, Range(.22f, .39f) * (Detail ? 1.f : 1.39f), Green * Range(.75f, 1.18f));
			if (Detail == 2) Spray(Tip * .49f, .24f, Green * .69f);
		}
	}

	void Understory()
	{
		const bool bFern = Kind == EPlant::Fern;
		const int32 Count = bFern ? 4 + 2 * Detail : 6 + 8 * Detail;
		const int32 Steps = bFern ? 2 + 3 * Detail : 1 + Detail;
		const float Phase = Range(0.f, UE_TWO_PI);
		const FLinearColor Green = bFern
			? FLinearColor(.105f, .191f, .032f)
			: FMath::Lerp(FLinearColor(.123f, .17f, .054f), FLinearColor(.33f, .245f, .091f), Random.FRand());
		for (int32 I = 0; I < Count; ++I)
		{
			const FVector Out = Radial(Phase + I * 2.4f + Range(-.42f, .42f));
			const FVector Across = Up ^ Out;
			const float H = Range(.62f, 1.f);
			const float Spread = bFern ? Range(.56f, 1.33f) : Range(.12f, .61f);
			const bool bTuft = !bFern && I == 0 && H > .79f;
			const float Width = bFern ? .187f : Range(.011f, .031f);
			const FLinearColor Color = Green * Range(.74f, 1.19f);
			int32 Last = INDEX_NONE;
			for (int32 J = 0; J <= Steps; ++J)
			{
				const float T = float(J) / Steps;
				const float Z = bFern ? H * T * (2.34f - 1.55f * T) : H * T;
				const FVector P = Up * (Z - .04f) + Out * ((bFern ? .01f : .14f) + T * T * Spread);
				const FVector Normal = Up * T - Out * (1.f - T);
				const float Half = bFern ? Width * (1.f - .39f*T*T)
					: bTuft ? .23f - .04f*T : Width * (1.f - T * .95f);
				const FLinearColor Tint = Color * (.29f + T * 1.17f);
				// The frond follows the same arch as the old stem. Vary the
				// spread and tint over its length and keep the leaflets in the
				// atlas instead of constructing a triangle for each one.
				const bool bVary = bFern && Detail && J;
				const float R = bVary ? Half * Range(.85f, 1.14f) : Half;
				const int32 Left = Point(P - Across * R, Normal, bVary ? Tint * Range(.82f, 1.21f) : Tint);
				const int32 Right = Point(P + Across * R, Normal, bVary ? Tint * Range(.82f, 1.21f) : Tint);
				if (bFern)
				{
					const double U = (692. + 320. * T) / 1024.;
					Mesh.ProcVertexBuffer[Left].UV0 = FVector2D(U, 914. / 1024.);
					Mesh.ProcVertexBuffer[Right].UV0 = FVector2D(U, 1014. / 1024.);
				}
				else if (bTuft)
				{
					const double V = (1014. - T * 100.) / 1024.;
					Mesh.ProcVertexBuffer[Left].UV0 = FVector2D(588. / 1024., V);
					Mesh.ProcVertexBuffer[Right].UV0 = FVector2D(668. / 1024., V);
				}
				if (J)
				{
					Blade(Last, Last + 1, Left);
					Blade(Left, Last + 1, Right);
				}
				Last = Left;
			}
		}
	}
};
}

// Fixed to the ground, with no view-dependent rotation in either eye.
// A broad base overlaps the forest floor on the coarse, distant ridges.
void HorizonTree(FProcMeshSection& Mesh, FRandomStream& Random, FVector Base, float Height, bool bBirch)
{
	const float Width = Height * Random.FRandRange(.87f, 1.32f);
	const FVector Across = FVector(-Base.Y, Base.X, 0.).GetSafeNormal() * Width;
	const FVector Lean = Across * Random.FRandRange(-.061f, .061f);
	const FVector Top = Lean + Up * Height;
	const bool bMirror = Random.FRand() < .5f;
	const FLinearColor Color = (bBirch ? FLinearColor(.057f, .091f, .032f) : FLinearColor(.023f, .046f, .025f))
		* Random.FRandRange(.67f, 1.17f);
	FPlant Plant{Mesh, Random, EPlant::Pine, Base, 1.f, 0};
	const uint32 First = Mesh.ProcVertexBuffer.Num();
	for (int32 J = 0; J < 4; ++J)
	{
		const bool bTip = J >= 2;
		const FVector Local = (bTip ? Top : -.42 * Height * Up) + (J % 2 ? Across : -Across);
		const int32 Index = Plant.Point(Local, Up, Color * (bTip ? 1.13f : .45f));
		Mesh.ProcVertexBuffer[Index].UV0 = FVector2D(((J % 2 != 0) == bMirror) ? .982 : .518, bTip ? .518 : .856);
	}
	Plant.Face(First, First + 2, First + 3);
	Plant.Face(First, First + 3, First + 1);
}

void AnchorPine(FProcMeshSection& Mesh, FRandomStream& Random, FVector Base, float Height, float Radius, float WrapHeight)
{
	FPlant Plant{Mesh, Random, EPlant::Pine, Base, Height, 2};
	Plant.Tree(Radius, WrapHeight);
}

void Add(FProcMeshSection& Mesh, FRandomStream& Random, EPlant Kind, FVector Base, float Height, int32 Detail)
{
	FPlant Plant{Mesh, Random, Kind, Base, Height, FMath::Clamp(Detail, 0, 2)};
	switch (Kind)
	{
	case EPlant::Pine:
	case EPlant::Birch: Plant.Tree(); break;
	case EPlant::Juniper: Plant.Juniper(); break;
	case EPlant::Fern:
	case EPlant::Grass: Plant.Understory(); break;
	}
}
}
