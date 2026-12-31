#include "ClimbingCrag.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "CragWall.h"
#include "ClimbRoutes.h"
#include "ElCap.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

// Read back the actual triangles independently of the procedural grid
// traversal. Project both wings into the plane perpendicular to the shared
// edge. A thin fold has two long, almost parallel wings on the SAME side.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRockSurvey, "TradDadVR.Survey.Rock",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRockSurvey::RunTest(const FString&)
{
	using namespace Crag;
	UWorld* World = nullptr;
	for (const auto& Context : GEngine->GetWorldContexts())
		if (Context.WorldType == EWorldType::Game) World = Context.World();
	if (!TestNotNull(TEXT("Run in game world"), World)) return false;
	TActorIterator<AClimbingCrag> Cliff(World);
	if (!TestTrue(TEXT("Cliff has spawned"), bool(Cliff))) return false;
	const auto Original = Cliff->GetClimbLevel();
	ON_SCOPE_EXIT { Cliff->SetClimbLevel(Original); };
	for (const auto Level : {EClimbLevel::Hallinden, EClimbLevel::BirchSlab, EClimbLevel::BirchTutorial,
		EClimbLevel::RavensEdge, EClimbLevel::Haller, EClimbLevel::Greggered, EClimbLevel::Josemity,
		EClimbLevel::ElCapitan, EClimbLevel::Freerider, EClimbLevel::IndianCreek})
	{
		Cliff->SetClimbLevel(Level);
		bool Inside[Stride];
		for (int32 I = 0; I < Stride; ++I)
			Inside[I] = FMath::Abs(Level == EClimbLevel::Josemity ?
				I - HalfColumns : ColumnAt(I - HalfColumns, Level).Offset) < MouthColumn;
		int32 Edges = 0, Folds = 0, Lips = 0;
		int32 Slopers = 0, Crimps = 0, OnRoute = 0, BadChips = 0;
		double Closest = UE_DOUBLE_BIG_NUMBER;
		TMap<FIntPoint, TArray<FVector2D>> Holds;
		auto Bucket = [](FVector2D P) { return FIntPoint(FMath::FloorToInt(P.X / 150.), FMath::FloorToInt(P.Y / 150.)); };
		auto Nearest = [&](FVector2D P)
		{
			double Best = UE_DOUBLE_BIG_NUMBER;
			const FIntPoint Key = Bucket(P);
			for (int32 I = -1; I <= 1; ++I)
			for (int32 J = -1; J <= 1; ++J)
				if (const auto* Cell = Holds.Find(Key + FIntPoint(I, J)))
					for (const auto& Q : *Cell) Best = FMath::Min(Best, (P - Q).SizeSquared());
			return FMath::Sqrt(Best);
		};
		TMap<double, double> Seen;
		auto Inspect = [&](const FClimbBand& Band)
		{
			if (IsElCap(Level) && Seen.Contains(Band.Bottom)) return;
			Seen.Add(Band.Bottom, Band.Top);
			const auto& Mesh = Band.Surface();
			const auto& V = Mesh.ProcVertexBuffer;
			const auto& Id = Mesh.ProcIndexBuffer;
			for (const auto& Chip : Band.Chips)
			{
				const auto P = Chip.Bounds.GetCenter();
				const FVector2D Site(P.Y, P.Z);
				Closest = FMath::Min(Closest, Nearest(Site));
				Holds.FindOrAdd(Bucket(Site)).Add(Site);
				if (Chip.Bounds.GetSize().Z > 40. ||
					!V.IsValidIndex(Chip.Start + (FClimbChip::Rows + 1) * FClimbChip::Width - 1) ||
					!Id.IsValidIndex(Chip.FirstIndex + FClimbChip::Rows * (FClimbChip::Width - 1) * 6 - 1))
				{
					++BadChips;
					continue;
				}
				const int32 Lip = Chip.Start + 2 * FClimbChip::Width + 1;
				const FVector Run = V[Lip].Position - V[Lip - FClimbChip::Width].Position;
				if (FMath::Square(Run.Y) + FMath::Square(Run.Z) >= 16.) ++Slopers;
				else ++Crimps;
				for (const auto& Route : ClimbRoutes::For(Level))
				{
					if (Route.Level == Level && Route.OnLine(P)) ++OnRoute;
				}
			}
			const int32 End = (Band.Rows + 1) * Stride;
			TArray<int32> Wings;
			Wings.Init(INDEX_NONE, End * 3);
			TMap<FIntPoint, int32> Bridge;
			for (int32 I = 0; I + 2 < Id.Num(); I += 3)
			{
				if (int32(FMath::Max3(Id[I], Id[I+1], Id[I+2])) >= End) break;
				for (int32 J = 0; J < 3; ++J)
				{
					int32 A = Id[I+J], B = Id[I+(J+1)%3], C = Id[I+(J+2)%3];
					if (A > B) Swap(A, B);
					if (Inside[A%Stride] || Inside[B%Stride]) continue;
					const int32 K = B - A;
					int32& D = K == 1 ? Wings[3*A] : K == Stride ? Wings[3*A+1] :
						K == Stride+1 ? Wings[3*A+2] : Bridge.FindOrAdd({A,B}, INDEX_NONE);
					if (D == INDEX_NONE) { D = C; continue; }
					const FVector P = V[A].Position;
					const FVector Axis = (V[B].Position - P).GetSafeNormal();
					if (Axis.IsNearlyZero()) continue;
					const FVector L = FVector::VectorPlaneProject(V[C].Position - P, Axis);
					const FVector R = FVector::VectorPlaneProject(V[D].Position - P, Axis);
					const double Width = FMath::Min(L.SizeSquared(), R.SizeSquared());
					++Edges;
					if (Width < .81 || (L | R) <= .927 * FMath::Sqrt(L.SizeSquared() * R.SizeSquared())) continue;
					if (Inside[D%Stride] || Inside[C%Stride]) { ++Lips; continue; }
					if (++Folds <= 5)
						AddError(FString::Printf(TEXT("Narrow fold at %s, wings %.2f cm or longer, edge %d-%d"),
							*P.ToString(), FMath::Sqrt(Width), A, B));
				}
			}
		};
		// Traverse the complete streamed wall, including the permanent cap.
		for (double Z = 0.; ; Z += 1200.)
		{
			Cliff->UpdateDetail(FMath::Min(Z, double(ElCap::Height)));
			for (const auto& B : Cliff->Bands) Inspect(B);
			if (!IsElCap(Level) || Z >= ElCap::Height) break;
		}
		if (IsElCap(Level))
		{
			double Z = 0.;
			while (const double* Next = Seen.Find(Z))
			{
				if (*Next <= Z) break;
				Z = *Next;
			}
			TestEqual(TEXT("Checked every streamed band from the base to the rim"), Z, double(ElCap::Height));
		}
		AddInfo(FString::Printf(TEXT("Rock %d: %d bands, %d shared edges, %d exposed folds, %d at crack lips"),
			int32(Level), Seen.Num(), Edges, Folds, Lips));
		TestTrue(TEXT("Survey covers the wall"), Edges > 10000);
		TestEqual(TEXT("No exposed blades"), Folds, 0);
		TestEqual(TEXT("No blades along crack lips"), Lips, 0);
		AddInfo(FString::Printf(TEXT("Surface %d: %d slopers, %d crimps, %d on route, closest %.1f cm"),
			int32(Level), Slopers, Crimps, OnRoute, Closest));
		TestTrue(TEXT("No duplicate stream seam or close ladder rungs"), Closest > 75.);
		if (Level == EClimbLevel::Hallinden)
		{
			// A plumb line off the second pitch can end on this open panel.
			int32 Near = 0, Total = 0;
			double Worst = 0.;
			for (double Z = 2700.; Z < 6100.; Z += 20.)
			for (double Y = 2800.; Y < 4260.; Y += 20.)
			{
				const double Gap = Nearest({Y, Z});
				Worst = FMath::Max(Worst, Gap);
				Near += Gap < 80.;
				++Total;
			}
			AddInfo(FString::Printf(TEXT("Lindhallen open panel: %d/%d within 80 cm of a hold centre, max %.1f cm"), Near, Total, Worst));
			TestTrue(TEXT("Dense enough for lateral recovery"), Near > .95 * Total && Worst < 160.);
		}
		if (Level == EClimbLevel::IndianCreek || Level == EClimbLevel::Josemity)
			TestEqual(TEXT("Bare sandstone panels and the visor have no added recovery chips"), Slopers + Crimps, 0);
		else
			TestTrue(TEXT("Both kinds of off-route holds"), Slopers > 10 && Crimps > 10);
		TestEqual(TEXT("No holds inside scored corridors"), OnRoute, 0);
		TestEqual(TEXT("Chips fit their query range"), BadChips, 0);
	}
	return true;
}
#endif
