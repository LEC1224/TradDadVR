#include "CragSurface.h"
#include "ClimbForest.h"
#include "HallerLandscape.h"

namespace Crag
{
namespace Farmstead
{
const FLinearColor White(.77f, .73f, .64f);
const FLinearColor Cream(.63f, .59f, .49f);
const FLinearColor Red(.342f, .039f, .023f);
const FLinearColor Tile(.53f, .127f, .048f);
const FLinearColor Slate(.057f, .067f, .076f);
const FLinearColor Glass(.023f, .045f, .058f);
const FLinearColor Sill(.125f, .116f, .099f);
const FVector Up = FVector::UpVector;

// Unshared corners keep the gables and roof edges sharp at valley scale.
// Supply corners in order along the facade, then upwards.
void Quad(FSurface& Mesh, FVector A, FVector B, FVector C, FVector D, FLinearColor Paint)
{
	const int32 I = Mesh.Section.ProcVertexBuffer.Num();
	for (const FVector& P : {A, B, C, D}) Mesh.Point(P, Paint);
	Mesh.Triangle(I, I + 2, I + 1);
	Mesh.Triangle(I, I + 3, I + 2);
}

struct FFacade
{
	FSurface& Mesh;
	FVector Base, Along, Out;

	void Panel(double X, double Z, double Width, double Height, FLinearColor Paint, double Offset = 0.) const
	{
		const FVector P = Base + X * Along + Z * Up + Offset * Out;
		const FVector W = .5 * Width * Along;
		Quad(Mesh, P - W, P + W, P + W + Height * Up, P - W + Height * Up, Paint);
	}

	void Window(double X, double Z, double W, double H) const
	{
		Panel(X, Z, W, H, White, 4.);
		for (double S : {-1., 1.})
			Panel(X + S * (.25 * W - 1.), Z + 10., .5 * W - 16., H - 20., Glass, 8.);
	}

	void BarnDoor(double X, double W, double H) const
	{
		Panel(X, 16., W, H, White, 4.);
		Panel(X, 16., W - 25., H - 14., Slate, 8.);
		Panel(X, 16., 9., H - 14., Sill, 12.);
	}

	void Gable(double Width, double Eaves, double Rise, FLinearColor Paint) const
	{
		const FVector P = Base + Eaves * Up;
		const int32 I = Mesh.Section.ProcVertexBuffer.Num();
		Mesh.Point(P - .5 * Width * Along, Paint);
		Mesh.Point(P + .5 * Width * Along, Paint);
		Mesh.Point(P + Rise * Up, Paint);
		Mesh.Triangle(I, I + 2, I + 1);
	}
};

// The ridge follows X. The fascia follows the same pitch all the way
// out to the overhang, so the ends of the roof meet the gables.
void Roof(FSurface& Mesh, FVector Base, FVector X, FVector Y, double Length, double Width,
	double Eaves, double Rise, FLinearColor Paint, double Overhang = 37.)
{
	const FVector Peak = Base + (Eaves + Rise) * Up;
	const FVector Run = (.5 * Length + Overhang) * X;
	const FVector Edge = (.5 * Width + Overhang) * Y;
	const FVector Drop = Rise * (1. + 2. * Overhang / Width) * Up;
	const FVector Lip = 16. * Up;
	for (double S : {-1., 1.})
	{
		const FVector A = Peak - S * Run;
		const FVector B = Peak + S * Run;
		const FVector C = B - S * Edge - Drop;
		const FVector D = A - S * Edge - Drop;
		Quad(Mesh, D + Lip, C + Lip, B + Lip, A + Lip, Paint);
		Quad(Mesh, A, B, C, D, Sill);
		Quad(Mesh, D, C, C + Lip, D + Lip, Slate);
		Quad(Mesh, C, B, B + Lip, C + Lip, White);
		Quad(Mesh, A, D, D + Lip, A + Lip, White);
	}
}

void Chimney(FSurface& Mesh, FVector P, FVector X, FVector Y)
{
	const FLinearColor Brick(.198f, .077f, .049f);
	for (double S : {-1., 1.})
	{
		FFacade{Mesh, P - S * 36. * Y, S * X, -S * Y}.Panel(0., -85., 92., 196., Brick);
		FFacade{Mesh, P + S * 46. * X, S * Y, S * X}.Panel(0., -85., 72., 196., Brick);
	}
	const FVector Cap = P + 111. * Up;
	Quad(Mesh, Cap - 46. * X - 36. * Y, Cap + 46. * X - 36. * Y,
		Cap + 46. * X + 36. * Y, Cap - 46. * X + 36. * Y, Slate);
}

enum class EUse { House, Barn, Shed };

void Building(FSurface& Mesh, FVector Base, FVector X, FVector Y, double Length, double Width,
	double Eaves, double Rise, EUse Use, FLinearColor Paint, FLinearColor RoofPaint)
{
	const bool bHouse = Use == EUse::House;
	const bool bBarn = Use == EUse::Barn;
	const bool bUpper = bHouse && Eaves > 400.;
	for (double S : {-1., 1.})
	for (bool bEnd : {false, true})
	{
		const FVector Out = bEnd ? S * X : -S * Y;
		const double SpanCm = bEnd ? Width : Length;
		const FVector P = Base + .5 * (bEnd ? Length : Width) * Out;
		const FFacade Wall{Mesh, P, bEnd ? S * Y : S * X, Out};
		Wall.Panel(0., -100., SpanCm, 122., Sill);
		Wall.Panel(0., 22., SpanCm, Eaves - 22., Paint);
		for (double Side : {-1., 1.})
			Wall.Panel(Side * (.5 * SpanCm - 10.), 22., 20., Eaves - (bEnd ? 22. : 55.), White, 3.);
		if (bEnd)
			Wall.Gable(Width, Eaves, Rise, Paint);
		else
			Wall.Panel(0., Eaves - 33., Length, 33., Paint * .48f, 3.);

		if (bHouse)
		{
			const int32 Bays = bEnd ? 2 : 5;
			for (int32 I = 0; I < Bays; ++I)
			{
				const double XPos = SpanCm * ((I + .5) / Bays - .5);
				if (!bEnd && S > 0. && I == 2) continue;
				Wall.Window(XPos, 86., 131., 152.);
				if (bUpper) Wall.Window(XPos, 285., 123., Eaves - 333.);
			}
			if (bEnd) Wall.Window(0., Eaves + 17., 101., 108.);
		}
		else if (bBarn)
		{
			if (bEnd)
			{
				Wall.BarnDoor(0., 408., 373.);
				Wall.Panel(0., Eaves + 24., 127., 89., Slate, 4.);
			}
			else
			{
				for (double Side : {-1., 1.})
				{
					Wall.BarnDoor(Side * .25 * Length, 384., 344.);
					Wall.Window(Side * .43 * Length, 198., 137., 98.);
				}
				Wall.Window(0., 198., 137., 98.);
			}
		}
		else if (bEnd) Wall.Window(0., 99., 128., 110.);
		else Wall.BarnDoor(0., 414., 219.);
	}
	Roof(Mesh, Base, X, Y, Length, Width, Eaves, Rise, RoofPaint);
	if (!bHouse) return;

	// A projecting entrance with a transverse pitched roof and glazed door.
	const FVector Porch = Base - (.5 * Width + 163.) * Y;
	const FFacade Front{Mesh, Porch, X, -Y};
	Front.Panel(0., -58., 298., 308., White);
	Front.Gable(298., 250., 83., White);
	Front.Panel(0., 14., 119., 212., Slate, 5.);
	Front.Panel(0., 139., 83., 74., Glass, 9.);
	for (double S : {-1., 1.})
	{
		const FVector Corner = Porch + S * 149. * X;
		FFacade{Mesh, Corner + 81.5 * Y, S * Y, S * X}.Panel(0., -58., 163., 308., Cream);
	}
	Roof(Mesh, Porch + 81.5 * Y, Y, -X, 163., 298., 250., 83., RoofPaint, 23.);
	Chimney(Mesh, Base + .23 * Length * X + (Eaves + Rise) * Up, X, Y);
}
}

void Farm(FSurface& Mesh, FVector Base, float Yaw, int32 Variant)
{
	using namespace Farmstead;
	const FVector X(FMath::Cos(Yaw), FMath::Sin(Yaw), 0.);
	const FVector Y(-X.Y, X.X, 0.);
	auto At = [&](double U, double V) { return Base + U * X + V * Y; };

	if (Variant == 0)
	{
		Building(Mesh, At(-510,-15), X,Y, 1440,810,495,282, EUse::House, Cream, Tile);
		Building(Mesh, At(1300,360), Y,-X, 2150,920,520,316, EUse::Barn, Red, Tile * .69f);
		Building(Mesh, At(-1640,1010), X,Y, 950,555,280,160, EUse::Shed, Cream, Slate);
	}
	else if (Variant == 1)
	{
		Building(Mesh, At(670,25), X,Y, 1350,790,425,253, EUse::House, Red, Slate);
		Building(Mesh, At(-1200,240), Y,-X, 2320,980,525,288, EUse::Barn, Red * .78f, Tile);
	}
	else
	{
		Building(Mesh, At(-310,200), X,Y, 1140,760,345,249, EUse::House, Cream, Tile);
		Building(Mesh, At(1040,360), Y,-X, 850,550,270,169, EUse::Shed, Red, Slate);
	}
}
}

namespace Haller::Valley
{
void Farmyard(Crag::FSurface& Terrain, FProcMeshSection& Woods, FCragWalk& Walk)
{
	using namespace Crag::Farmstead;
	using ClimbForest::Add;
	using ClimbForest::EPlant;
	// The long barn is against the trees, the cream house below it
	// faces the meadow. Both follow the slight angle of the lane.
	const FVector X(.168, .9858, 0.), Y(-X.Y, X.X, 0.);
	const auto At = [&](double U, double V) { return Yard + U * X + V * Y; };
	const int32 First = Terrain.Section.ProcVertexBuffer.Num();
	const auto Place = [&](FVector Base, float Length, float Width, float Eaves, float Rise,
		EUse Use, FLinearColor Paint, FLinearColor RoofPaint)
	{
		Building(Terrain, Base, X, Y, Length, Width, Eaves, Rise, Use, Paint, RoofPaint);
		// The longer walk from Minaret can reach the barn and north shed.
		// Keep the lane open between the buildings.
		const int32 N = FMath::CeilToInt(Length / (Width * .6f));
		for (int32 I = 0; I <= N; ++I)
			Walk.Block(Base + X * (Length * (float(I) / N - .5f)), .59f * Width);
		// Project the eaves onto the lawn beyond the shadow cascades.
		const FVector Shade = FVector(.53, .65, 0.) * (Eaves / .75);
		for (int32 I = 0; I < First; ++I)
		{
			auto& V = Terrain.Section.ProcVertexBuffer[I];
			const FVector Delta = V.Position - Base;
			if (Delta.SizeSquared2D() > FMath::Square(2550.)) continue;
			double Edge = 2550.;
			for (double T : {0., .5, 1.})
			{
				const FVector Q = Delta - Shade * T;
				Edge = FMath::Min(Edge, FMath::Max(FMath::Abs(Q | X) - .5 * Length,
					FMath::Abs(Q | Y) - .5 * Width));
			}
			const float Light = .37f + .63f * FMath::SmoothStep(-48.f, 245.f, float(Edge));
			V.Color = (V.Color.ReinterpretAsLinear() * Light).QuantizeRound();
		}
	};
	Place(At(375,1170), 1100,754,354,285, EUse::House, FLinearColor(.74f,.52f,.16f), Tile * .59f);
	Place(At(-116,-1080), 2730,1020,524,336, EUse::Barn, Red * .72f, Tile * .36f);
	Place(At(1800,-922), 805,608,298,148, EUse::Shed, Red, Slate);
	Place(At(-2230,-760), 775,520,287,156, EUse::Shed, Red, Tile * .74f);
	// A strip of gravel in front of the barn leads to the flagpole.
	const FLinearColor Gravel(.286f,.259f,.225f);
	Quad(Terrain, At(-2830,-563) + 3. * Up, At(2100,-563) + 3. * Up,
		At(2100,-32) + 3. * Up, At(-2830,434) + 3. * Up, Gravel);
	const FVector Pole = At(-1450,493);
	Walk.Block(Pole, 35.f);
	Terrain.Grid(6,1,[&](int32 U, int32 V)
	{
		const float Angle = UE_TWO_PI * (U % 6) / 6;
		Terrain.Point(Pole + (V ? 4. : 9.) * FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.) +
			(960. * V) * Up, White);
	}, true);

	// Two small groups of plastic-wrapped silage rolls line the fence.
	for (int32 I = 0; I < 8; ++I)
	{
		const FVector P = I < 3 ? At(80 + 143 * I, 2240) : At(1350 + 140 * (I - 3), 2055 + 53 * (I - 3));
		Terrain.Grid(11, 5, [&](int32 U, int32 V)
		{
			const float Angle = (U % 11) * UE_TWO_PI / 11;
			constexpr float Radius[] = {0, 60, 68, 68, 60, 0};
			constexpr float Axis[] = {-64,-62,-54,54,62,64};
			const FVector R = X * FMath::Cos(Angle) + Up * FMath::Sin(Angle);
			Terrain.Point(P + 66. * Up + Radius[V] * R + Axis[V] * Y, White * (.85f + .13f * float(R.Z)));
		});
	}
	for (int32 I = First; I < Terrain.Section.ProcVertexBuffer.Num(); ++I)
		Terrain.Section.ProcVertexBuffer[I].UV1.Y = -1.;

	FRandomStream Garden(1932);
	Add(Woods, Garden, EPlant::Birch, At(1370,10), 1130.f, 1);
	Add(Woods, Garden, EPlant::Birch, At(2170,950), 905.f, 1);
	Add(Woods, Garden, EPlant::Birch, At(-1110,1480), 689.f, 1);
	for (int32 I = 0; I < 24; ++I)
	{
		const FVector P = At(1910 - 129 * I, Garden.FRandRange(1820.f, 1960.f));
		Add(Woods, Garden, EPlant::Juniper, P, Garden.FRandRange(97.f, 187.f), 0);
	}
}
}
