#include "IndianCreekTopo.h"

#include "BookArt.h"
#include "CampMesh.h"
#include "ClimbRoutes.h"
#include "IndianCreek.h"

namespace IndianCreek
{
constexpr float HalfSpan = 3570.f;

FVector2f FTopoPlate::At(double Y, double Z) const
{
	return {Left + Width * float(.5 + .5 * Y / HalfSpan), Top + Height * float(1. - .86 * Z / HighPoint)};
}

void FTopoPlate::Draw(FBookPrint& Page, EDetail Detail) const
{
	auto Paint = [](uint32 RGB) { return FCampMesh::Paint(RGB, 1.f); };
	const auto Sky = Paint(0x90c4cb), Light = Paint(0xffdd94), Ink = Paint(0x3f252b);
	const auto Sand = Paint(0xe9a46c), Wall = Paint(0xd47c4c), Shadow = Paint(0x924237);
	const auto RimLight = Paint(0xffc48a), Base = Paint(0xa7533e);
	FBookArt Art(Page);
	Art.Shape(Sky, {{Left, Top}, {Left + Width, Top}, {Left + Width, Top + Height}, {Left, Top + Height}});
	Art.Oval(Light, At(1140, 4890), .103f * Height, .103f * Height);
	// Distant mesas behind the gap between the towers.
	Art.Shape(Paint(0xe8a46e), {At(-HalfSpan, 0), At(-HalfSpan, 3760), At(-990, 3630), At(-895, 3800),
		At(-801, 4300), At(-380, 4250), At(-278, 3510), At(1181, 3960), At(HalfSpan, 3880), At(HalfSpan, 0)});
	Art.Shape(Paint(0xb7664b), {At(-HalfSpan, 0), At(-HalfSpan, 3180), At(-485, 2840), At(176, 3220),
		At(285, 3830), At(593, 3800), At(628, 3420), At(1227, 3180), At(HalfSpan, 3020), At(HalfSpan, 0)});

	// Cut each sandstone column off at the game's actual rim. Keep the
	// caprock and streaks in one Slate mesh with the background.
	constexpr float Cuts[] = {-HalfSpan,-3370,-3070,-2860,-2560,-2280,-2110,-1960,-1750,-1350,
		-1160,-1010,-643,-534,-314,-170,211,389,610,939,1125,1275,1510,1870,2000,2120,2250,
		2420,2790,3120,3310,HalfSpan};
	for (int32 I = 1; I < UE_ARRAY_COUNT(Cuts); ++I)
	{
		const float A = Cuts[I - 1], B = Cuts[I];
		const float Edge = A + .22f * (B - A);
		const auto Stone = I % 4 == 2 ? Shadow : I % 3 == 0 ? Sand : Wall;
		TArray<FVector2f> Face{At(A, 0)};
		for (int32 J = 0; J <= 8; ++J)
		{
			const float Y = FMath::Lerp(A, B, J / 8.f);
			Face.Add(At(Y, Rim(Y)));
		}
		Face.Add(At(B, 0));
		Art.Shape(Stone, Face);
		const float Crest = FMath::Min(Rim(A), Rim(Edge));
		Art.Shape(I % 4 == 2 ? Base : Shadow, {At(A, 0), At(A, Crest), At(Edge, Crest - 95), At(Edge, Crest * .56f)});
		// Follow the sampled ledges. Joining the two ends of a column
		// directly draws a diagonal through the sky beside a tower.
		const FVector2f Band(0.f, .008f * Height);
		for (int32 J = 1; J < Face.Num() - 2; ++J)
		{
			const auto& P = Face[J];
			const auto& Q = Face[J + 1];
			if (FMath::Abs(Q.Y - P.Y) <= 2.f * (Q.X - P.X))
				Art.Shape(RimLight, {P, Q, Q + Band, P + Band});
		}
	}
	Art.Shape(Base, {At(-HalfSpan, 0), At(-HalfSpan, 610), At(-2500, 900), At(-1260, 460),
		At(130, 570), At(1280, 380), At(2250, 690), At(HalfSpan, 775), At(HalfSpan, 0)});
	Art.Print();
	if (Detail == EDetail::Rock) return;

	TArray<FVector2f, TInlineAllocator<7>> Starts;
	TArray<FVector2f, TInlineAllocator<2>> Stations;
	for (const auto& Route : ClimbRoutes::For(EClimbLevel::IndianCreek))
	{
		auto OnLine = [&](double Z) { return At(Route.Point(Z).Y, Z); };
		TArray<FVector2f> Points;
		for (int32 J = 0; J <= 80; ++J) Points.Add(OnLine(Route.Height() * J / 80.));
		if (Detail == EDetail::Numbered) Starts.Add(Points[0]);
		if (Route.HasMiddleBelay()) Stations.Add(OnLine(Route.FirstPitch()));
		Page.Line(MoveTemp(Points), Ink, 4.f);
	}
	// Slate batches lines separately from boxes and text. Keep the route
	// traces behind the belays and numbers regardless of batch order.
	++Page.Layer;
	for (const auto& Station : Stations)
		Page.Box(Station.X - 7, Station.Y - 7, 14, 14, Light);
	for (const auto& Start : Starts)
		Page.Box(Start.X - 19, Start.Y - 42, 38, 38, Ink, true);
	++Page.Layer;
	for (int32 I = 0; I < Starts.Num(); ++I)
		Page.Text(Starts[I].X, Starts[I].Y - 23, FString::FromInt(I + 1), 22, Light, 33, .5f);
}
}
