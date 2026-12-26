#include "ClimbRoutes.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "GearTestPlacement.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRouteGearTest, "TradDadVR.Climbing.Protection.RouteRack",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

// Replay a successful trial using the actual rack, including the choice
// between adjacent seams, crossing joints, wire pull, release and gravity.
// The rack shortcut supplies only the selected size. Move the resulting
// full-size head from air using an ordinary right-hand controller pose.
static bool SeatFromRack(const AClimbingCrag& Wall, int32 Id, const FTransform& Aim)
{
	using namespace Protection;
	FLoadout Kit;
	const int32 Copy = Kit.Add(Id, 1);
	FRack Gear(Kit);
	FClimbMotion Motion;
	const FVector Head(0., 0., 163.);
	const FQuat Basis = Aim.GetRotation() * FRotator(25., 0., 0.).Quaternion();
	const FQuat Rotation = FRotationMatrix::MakeFromXZ(Basis.GetAxisX(), Basis.GetAxisY()).ToQuat();
	const FVector Palm = Aim.GetLocation() - FRack::Tool(FTransform(Rotation), 1).GetLocation();
	Motion.Origin = Palm - FVector(48., 12., 146.);
	constexpr float Dt = 1.f / 90.f;
	auto Step = [&](double X, float Trigger, float Grip)
	{
		const FVector Hand = Palm + FVector(X, 0., 0.);
		FClimbInput Samples[2] = {};
		Samples[1] = {Hand - Motion.Origin, Grip, true, Rotation};
		Samples[1].Trigger = Trigger;
		Gear.Read(Motion, Head, Samples, Id);
		Motion.Hands[1].PalmWorld = FTransform(Rotation, Hand);
		Gear.Update(Motion, Head, Samples, Wall, Dt);
	};
	Step(-27., 1.f, 1.f);
	Step(0., 1.f, 1.f);
	Step(0., 0.f, 1.f);
	Step(0., 0.f, 0.f);
	const auto& Placed = Gear.Pieces[Copy];
	for (int32 J = 0; J < 30 && Placed.Location == ELocation::Sliding; ++J)
		Step(0., 0.f, 0.f);
	return Placed.Location == ELocation::Placed && Placed.Fit.Grade() >= EGrade::Good &&
		Placed.Hanging.IsSet() && Placed.Draw().Basket().X < Wall.RockFront(Placed.Draw().Basket());
}

bool FRouteGearTest::RunTest(const FString& Parameters)
{
	using namespace GearTestPlacement;
	using L = EClimbLevel;
	AClimbingCrag* Wall = nullptr;
	for (const auto& Context : GEngine->GetWorldContexts())
	{
		if (Context.WorldType != EWorldType::Game || !Context.World()) continue;
		TActorIterator<AClimbingCrag> It(Context.World());
		if (It) { Wall = *It; break; }
	}
	if (!TestNotNull(TEXT("In game wall"), Wall)) return false;
	const auto Original = Wall->GetClimbLevel();
	ON_SCOPE_EXIT { Wall->SetClimbLevel(Original); };
	const auto Sizes = Catalogue();
	TArray<int32> Counts;
	Counts.Init(0, Sizes.Num());
	for (L Level : {L::Hallinden, L::BirchSlab, L::RavensEdge})
	for (const auto& Route : ClimbRoutes::For(Level))
	{
		// Check the line a climber actually selects, excluding the many
		// remote side seams which would require leaving the route.
		const auto& Crack = Route.Crack();
		Wall->SetClimbLevel(Level);
		TArray<double> Last;
		Last.Init(-100., Sizes.Num());
		FString Found;
		double Below = Width(Crack, Crack.BaseZ + 85.);
		for (double Z = Crack.BaseZ + 87.; Z < Crack.Height - 25.; Z += 2.)
		{
			const double Here = Width(Crack, Z);
			for (int32 Id = 0; Id < Sizes.Num(); ++Id)
			{
				// Require a real offwidth placement on Ettan. A large
				// cam can also fit a fist crack when nearly retracted.
				if (Level == L::Hallinden && Route.Seam == 5 && Id == 20 && Here <= 10.5) continue;
				// Stop after the first example for this size on each line
				// unless a second distinct placement is still needed.
				if (Last[Id] > 0. && (Counts[Id] >= 2 || Z - Last[Id] < 60.)) continue;
				const auto& Size = Sizes[Id];
				bool bWide = false;
				if (Size.bCam)
				{
					if (Here < Size.Closed() || Here > .94 * Size.Width) continue;
				}
				else
				{
					const double Wide = 2. * Size.NutPoint(1., 0., 1.).X;
					bWide = Below <= Wide && Here > Wide;
					if (!bWide && !(Below <= Size.Width && Here > Size.Width)) continue;
				}
				FPiece Piece;
				FTransform Insertion;
				if (!Place(Crack, Size, Z, bWide, Piece, &Insertion) || Piece.Fit.Grade() < EGrade::Good) continue;
				const auto P = Piece.Head.GetLocation();
				if (&Wall->CrackAt(P) != &Crack || !Route.OnLine(P) || !SeatFromRack(*Wall, Id, Insertion)) continue;
				++Counts[Id];
				Last[Id] = P.Z;
				Found += FString::Printf(TEXT(" %d@%.2fm"), Id, (P.Z - Crack.BaseZ) / 100.);
			}
			Below = Here;
		}
		AddInfo(FString::Printf(TEXT("%s good or better by catalogue ID and height:%s"), Route.Name, *Found));
		if (Level == L::Hallinden && Route.Seam == 5)
			for (int32 Id : {18, 19, 20})
				TestTrue(FString::Printf(TEXT("Ettan takes the %.1f cm cam"), Sizes[Id].Width), Last[Id] > 0.);
		if (Level == L::Hallinden && Route.Seam == 2)
			TestTrue(TEXT("Prismaster takes a small wire and a micro cam"),
				(Last[0] > 0. || Last[1] > 0. || Last[2] > 0.) && (Last[21] > 0. || Last[22] > 0.));
		if (Level == L::BirchSlab && Route.Seam == 7)
			for (int32 Id : {18, 19, 20})
				TestTrue(FString::Printf(TEXT("Bell Mouth takes %.1f cm from the ground"), Sizes[Id].Width),
					Last[Id] > 0. && Last[Id] < 165.);
	}
	for (int32 I = 0; I < Sizes.Num(); ++I)
		TestTrue(FString::Printf(TEXT("Multiple good seats for %.2f cm %s (ID %d, found %d)"), Sizes[I].Width,
			Sizes[I].bCam ? TEXT("cam") : TEXT("nut"), I, Counts[I]), Counts[I] >= 2);
	return true;
}
#endif
