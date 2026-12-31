#include "StoneFoot.h"

#include "CragScatter.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#endif

namespace StoneFoot
{
// One shoe lane is a vertical XZ section. X increases into the wall.
struct FCut
{
	FVector2D A, B;
	const FStonePart* Part;

	double Depth() const { return B.X - A.X; }

	// Trim purchase at the first obstruction in the five centimetres
	// above the sole. In front of the lip the shoe approaches level.
	void Trim(const FCut& Rock)
	{
		if (Depth() < Minimum || Rock.A.X >= B.X) return;
		const double Slope = (B.Y - A.Y) / Depth();
		auto Clip = [&](FVector2D From, FVector2D To)
		{
			auto Height = [&](FVector2D P) { return P.Y - A.Y - Slope * FMath::Max(0., P.X - A.X); };
			const double Low = Height(From), High = Height(To);
			if (FMath::Max(Low, High) <= .05 || FMath::Min(Low, High) >= 5.) return;
			const double T = Low < .05 ? (.05 - Low) / (High - Low) :
				Low > 5. ? (5. - Low) / (High - Low) : 0.;
			const double X = FMath::Lerp(From.X, To.X, T);
			if (X < B.X) B = {X, A.Y + Slope * (X - A.X)};
		};
		if (Rock.A.X < A.X && Rock.B.X > A.X)
		{
			const auto Mid = FMath::Lerp(Rock.A, Rock.B, (A.X - Rock.A.X) / Rock.Depth());
			Clip(Rock.A, Mid);
			Clip(Mid, Rock.B);
		}
		else Clip(Rock.A, Rock.B);
	}
};

struct FLane
{
	TArray<FCut, TInlineAllocator<12>> Blocks;
	TArray<FCut, TInlineAllocator<3>> Tops;

	// A face divided by a mesh diagonal still carries the whole toe.
	// Never extend the interval across air or into an unrelated plate.
	void AddTop(FCut Top)
	{
		for (int32 I = Tops.Num() - 1; I >= 0; --I)
		{
			const auto& Other = Tops[I];
			if (Other.Part != Top.Part) continue;
			if (Top.A.Equals(Other.B, .001)) Top.A = Other.A;
			else if (Top.B.Equals(Other.A, .001)) Top.B = Other.B;
			else continue;
			Tops.RemoveAtSwap(I, 1, EAllowShrinking::No);
		}
		Tops.Add(Top);
	}

	void Resolve(FSample& Sample, double Y, const FBox& Reach, double BackLimit) const
	{
		if (Sample.Depth > 0. && !Blocks.IsEmpty())
		{
			FCut Bed{{Sample.X, Sample.Z}, {Sample.X + Sample.Depth, Sample.Z + Sample.Rise}, nullptr};
			for (const FCut& Rock : Blocks) Bed.Trim(Rock);
			Sample.Depth = Bed.Depth() >= Minimum && Bed.B.X >= BackLimit ? Bed.Depth() : 0.;
		}
		for (FCut Top : Tops)
		{
			if (!Reach.IsInsideOrOn(FVector(Top.A.X, Y, Top.A.Y))) continue;
			for (const FCut& Rock : Blocks) Top.Trim(Rock);
			if (Top.Depth() >= Minimum && Top.Depth() > Sample.Depth && Top.B.X >= BackLimit)
				Sample = {Top.A.X, Top.A.Y, Top.Depth(), Top.B.Y - Top.A.Y, Top.Part};
		}
	}
};

struct FProfile
{
	FLane Shoe[2][Lanes];
	FBox Clearance{ForceInit};
	double Centre;

	explicit FProfile(double Y) : Centre(Y) {}

	// Only detached stone contributes new treads. The wall is already
	// sampled by FootSupport, but can bury the rear of a projecting top.
	void Triangle(const FVector& A, const FVector& B, const FVector& C, const FStonePart* Part)
	{
		const double Left = FMath::Min3(A.Y, B.Y, C.Y), Right = FMath::Max3(A.Y, B.Y, C.Y);
		const FVector N = (C - A) ^ (B - A);
		const bool bTop = Part && N.Z > 0. && FMath::Abs(N.X) <= .50 * N.Z && FMath::Abs(N.Y) <= .72 * N.Z;
		for (int32 Side : {0, 1})
		{
			const double Sign = Side ? 1. : -1.;
			const double Near = Sign * ((Side ? Left : Right) - Centre);
			const int32 First = FMath::Max(0, FMath::CeilToInt((Near - FirstToe) / Spacing));
			for (int32 I = First; I < Lanes && FirstToe + I * Spacing <= Near + Right - Left; ++I)
			{
				auto& Lane = Shoe[Side][I];
				if (!Part && Lane.Tops.IsEmpty()) continue;
				const double Y = Centre + Sign * (FirstToe + I * Spacing);
				if (Y < Left || Y >= Right) continue;
				FVector2D Ends[2];
				int32 Count = 0;
				auto Edge = [&](const FVector& U, const FVector& V)
				{
					if ((U.Y > Y) == (V.Y > Y)) return;
					const FVector P = FMath::Lerp(U, V, (Y - U.Y) / (V.Y - U.Y));
					Ends[Count++] = {P.X, P.Z};
				};
				Edge(A, B);
				Edge(B, C);
				Edge(C, A);
				if (Count != 2) continue;
				if (Ends[0].X > Ends[1].X) Swap(Ends[0], Ends[1]);
				const FCut Cut{Ends[0], Ends[1], Part};
				if (!Part)
				{
					for (auto& Top : Lane.Tops) Top.Trim(Cut);
					continue;
				}
				Lane.Blocks.Add(Cut);
				if (!bTop || Cut.Depth() < .0001) continue;
				Lane.AddTop(Cut);
				for (const auto& End : Ends) Clearance += FVector(End.X, Y, End.Y);
			}
		}
	}

	void Resolve(const FVector& Feet, const FBox& Reach, FToes& Toe) const
	{
		for (int32 Side : {0, 1})
		for (int32 I = 0; I < Lanes; ++I)
			Shoe[Side][I].Resolve(Toe[Side][I], Centre + (Side ? 1. : -1.) * (FirstToe + I * Spacing), Reach, Feet.X - 5.);
	}
};

void AddParts(const TArray<FClimbBand>& Bands, const FVector& Feet, const FBox& Reach, FToes& Toe,
	TFunctionRef<void(const FBox&, FBed)> VisitBeds)
{
	TOptional<FProfile> Profile;
	FBox Search = Reach;
	Search.Max.Z += 5.;
	Crag::VisitParts(Bands, Search, [&](const FProcMeshSection& Surface, const FStonePart& Part)
	{
		if (!Profile.IsSet()) Profile.Emplace(Feet.Y);
		Crag::PartTriangles(Surface, Part, [&](const auto& A, const auto& B, const auto& C)
		{
			Profile->Triangle(A.Position, B.Position, C.Position, &Part);
		});
	});
	if (!Profile.IsSet()) return;
	if (Profile->Clearance.IsValid)
	{
		FBox Box = Profile->Clearance;
		Box.Min.X = FMath::Min(Box.Min.X, Reach.Min.X);
		Box.Max.Z += 5.;
		VisitBeds(Box, [&](const auto& V, int32 Start, int32 Count, int32 Stride)
		{
			for (int32 K = Start; K < Start + Count * Stride; K += Stride)
			{
				const auto& A = V[K].Position;
				const auto& C = V[K + Stride + 1].Position;
				Profile->Triangle(A, V[K + 1].Position, C, nullptr);
				Profile->Triangle(A, C, V[K + Stride].Position, nullptr);
			}
		});
	}
	Profile->Resolve(Feet, Reach, Toe);
}
}

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClimbStoneFootTest, "TradDadVR.Climbing.StoneFoot",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FClimbStoneFootTest::RunTest(const FString& Parameters)
{
	using namespace StoneFoot;
	const FVector Feet(0., 0., 100.);
	const FBox Reach(Feet - FVector(22., 60., 22.), Feet + FVector(82., 60., 34.));
	const FStonePart Plate, Block;
	FProfile Profile(Feet.Y);
	auto Strip = [&](double X, double Z, double Back, double Rise, const FStonePart* Part)
	{
		const FVector A(X, 8., Z), B(X, 16., Z), C(Back, 16., Z + Rise), D(Back, 8., Z + Rise);
		Profile.Triangle(A, B, C, Part);
		Profile.Triangle(A, C, D, Part);
	};
	// No individual facet spans the minimum depth. Only a continuous
	// top across all four strips should give a full shoe purchase.
	for (int32 I = 0; I < 4; ++I) Strip(40. + 2. * I, 100. + .5 * I, 42. + 2. * I, .5, &Plate);
	FToes Toe;
	Profile.Resolve(Feet, Reach, Toe);
	for (int32 I = 0; I < 3; ++I)
		TestTrue(TEXT("Three adjacent toe samples on the exposed crown"),
			Toe[1][I].Part == &Plate && FMath::IsNearlyEqual(Toe[1][I].Depth, 8.));
	TestTrue(TEXT("No support outside the footprint"), Toe[1][3].Depth == 0. && Toe[0][0].Depth == 0.);

	Strip(46., 92., 46., 23., nullptr);
	FToes Clipped;
	Profile.Resolve(Feet, Reach, Clipped);
	TestTrue(TEXT("The host bed hides the rear two centimetres"), FMath::IsNearlyEqual(Clipped[1][1].Depth, 6.));
	Strip(37., 96., 37., 15., &Block);
	FToes Hidden;
	Hidden[1][0] = {50., 100., 10.};
	Profile.Resolve(Feet, Reach, Hidden);
	TestTrue(TEXT("A block hides both a plate and an older wall step"), Hidden[1][0].Depth == 0. && Hidden[1][1].Depth == 0.);

	Profile = FProfile(Feet.Y);
	Strip(40., 100., 43., 0., &Plate);
	Strip(44., 100., 47., 0., &Plate);
	Strip(47., 100., 50., 0., &Block);
	FToes Broken;
	Profile.Resolve(Feet, Reach, Broken);
	TestTrue(TEXT("No purchase across air or unrelated triangles"), Broken[1][1].Depth == 0.);

	Profile = FProfile(Feet.Y);
	Strip(40., 100., 50., 0., &Plate);
	Strip(50., 104., 38., 0., &Block);
	FToes Slot;
	Profile.Resolve(Feet, Reach, Slot);
	TestTrue(TEXT("A four-centimetre horizontal takes fingers but no shoe"), Slot[1][1].Depth == 0.);
	return true;
}
#endif
