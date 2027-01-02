#include "ClimbRoutes.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "GearTestPlacement.h"
#include "ClimbRope.h"
#include "Haller.h"
#include "IndianCreek.h"
#include "Josemity.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRouteGearTest, "TradDadVR.Climbing.Protection.RouteRack",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGearSkidTest, "TradDadVR.Climbing.Protection.Skid",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FGearSkidTest::RunTest(const FString& Parameters)
{
	using namespace Protection;
	AClimbingCrag* Wall = nullptr;
	for (const auto& Context : GEngine->GetWorldContexts())
	{
		if (Context.WorldType != EWorldType::Game || !Context.World()) continue;
		TActorIterator<AClimbingCrag> It(Context.World());
		if (It) { Wall = *It; break; }
	}
	if (!TestNotNull(TEXT("In game wall"), Wall)) return false;
	const auto Level = Wall->GetClimbLevel();
	ON_SCOPE_EXIT { Wall->SetClimbLevel(Level); };
	for (bool bRoof : {false, true})
	{
		Wall->SetClimbLevel(bRoof ? EClimbLevel::Josemity : EClimbLevel::Hallinden);
		const auto& Slot = bRoof ? Josemity::RoofSlot() : FClimbCrack::Nearest(0.);
		const auto Frame = Slot.Frame();
		for (int32 I : {0, 1})
		for (int32 Id : {8, 15})
		for (int32 Hz : {45, 120})
		{
			const auto& Size = Catalogue()[Id];
			const double Side = I ? 1. : -1.;
			const double Along = bRoof ? 283. : Size.bCam ? 165. : 144.;
			const FVector Eye(0., 0., 163.);
			FClimbMotion Motion;
			if (bRoof) Motion.Origin = Frame.TransformPosition(Slot.Point(Along)) - Eye - FVector(22., 0., 40.);
			FLoadout Kit;
			const int32 Copy = Kit.Add(Id, I);
			FRack Gear(Kit);
			const auto& Piece = Gear.Pieces[Copy];
			auto Move = [&](double Inset, double Across, double Lift, double Yaw, float Trigger = 1.f, float Grip = 1.f)
			{
				const FVector Local = Slot.Point(Along + Lift) + FVector(Inset, Side * Across, 0.);
				const FTransform Aim = FTransform(FRotator(bRoof ? -90. : -25., Yaw, 0.), Local) * Frame;
				const FQuat Basis = Aim.GetRotation() * FRotator(25., 0., 0.).Quaternion();
				const FQuat Rot = FRotationMatrix::MakeFromXZ(Basis.GetAxisX(), Side * Basis.GetAxisY()).ToQuat();
				const FVector Palm = Aim.GetLocation() - FRack::Tool(FTransform(Rot), I).GetLocation();
				FClimbInput Samples[2] = {};
				Samples[I] = {Palm - Motion.Origin, Grip, true, Rot};
				Samples[I].Trigger = Trigger;
				Gear.Read(Motion, Eye, Samples, Id);
				Motion.Hands[I].PalmWorld = FTransform(Rot, Palm);
				Gear.Update(Motion, Eye, Samples, *Wall, 1.f / Hz);
				return Aim;
			};
			Move(-12., 16., -5., 0.);
			const FTransform Wide = Move(6., 16., -5., 0.);
			const FVector Stop = Frame.InverseTransformVectorNoScale(Piece.Head.GetLocation() - Wide.GetLocation());
			TestTrue(FString::Printf(TEXT("Miss outside the opening stays on the nearby rock, roof %d, error %s"),
				bRoof, *Stop.ToString()), Piece.bTouching && Stop.X < 0. && Stop.X > -16. &&
				FMath::Abs(Stop.Y) < .02 && FMath::Abs(Stop.Z) < .02);
			Move(6., 9., -5., 0.);
			if (!TestTrue(TEXT("Miss stops against the bank"), Piece.bTouching && !Piece.Fit.bSeated)) return false;
			// Keep pressing while turning the wrist and moving diagonally over the lip.
			const int32 Frames = Hz / 4;
			for (int32 K = 1; K <= Frames; ++K)
			{
				const double T = double(K) / Frames;
				const FTransform Aim = Move(6., 9. - 4. * T, 5. * (T - 1.), 18. * FMath::Sin(UE_DOUBLE_PI * T));
				const FVector Delta = Frame.InverseTransformVectorNoScale(Piece.Head.GetLocation() - Aim.GetLocation());
				if (!TestTrue(FString::Printf(TEXT("Held %d follows the wrist on the rock, roof %d hand %d at %d Hz, error %s"),
					Id, bRoof, I, Hz, *Delta.ToString()), Piece.Location == ELocation::InHand && Piece.bTouching &&
					FMath::Abs(Delta.Y) < .02 && FMath::Abs(Delta.Z) < .02 && Delta.X < -4. &&
					Piece.Head.GetRotation().Equals(Aim.GetRotation(), .001) && FitsInHand(Slot, Size, Piece.Head, 1.) &&
					FRack::Tool(Motion.Hands[I].PalmWorld, I).Equals(Piece.Head, .01))) return false;
			}
			// Test a gradual slide as well as a fast move across the lip.
			if (Hz == 120)
				for (int32 K = 1; K < Frames; ++K) Move(6., 5. * (1. - double(K) / Frames), 0., 0.);
			const FTransform Target = Move(6., 0., 0., 0.);
			if (!TestTrue(TEXT("Crossing the mouth enters the crack on the same stroke"),
				Piece.Head.Equals(Target, .05) && FitsInHand(Slot, Size, Piece.Head, 1.))) return false;
			Move(6., 0., 0., 0., 0.f);
			Move(6., 0., 0., 0., 0.f, 0.f);
			for (int32 K = 0; K < Hz && Piece.Location == ELocation::Sliding; ++K) Move(6., 0., 0., 0., 0.f, 0.f);
			if (!bRoof || Size.bCam)
				TestTrue(TEXT("A suitable placement still seats after skidding"), Piece.Location == ELocation::Placed);
		}
	}
	return true;
}

// Replay a successful trial using the actual rack, including the choice
// between adjacent seams, crossing joints, wire pull, release and gravity.
// The rack shortcut supplies only the selected size. Move the resulting
// full-size head from air using an ordinary right-hand controller pose.
static bool SeatFromRack(const AClimbingCrag& Wall, int32 Id, const FTransform& Aim,
	const FVector& Into = FVector::ForwardVector, double* SeatedZ = nullptr)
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
	Motion.Origin = Palm - (Into.Z > .9 ? FVector(17., 12., 184.) : FVector(48., 12., 146.));
	constexpr float Dt = 1.f / 90.f;
	auto Step = [&](double X, float Trigger, float Grip)
	{
		const FVector Hand = Palm + X * Into;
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
	if (SeatedZ) *SeatedZ = Placed.Head.GetLocation().Z;
	return Placed.Location == ELocation::Placed && Placed.Fit.Grade() >= EGrade::Good &&
		Placed.Hanging.IsSet() && Placed.Draw().Basket().X < Wall.RockFront(Placed.Draw().Basket()) &&
		(Into.Z < .9 || FClimbRope::Accessible(Placed.Draw(), Wall));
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
	// Exercise the actual overhead insertion stroke and hanging draw
	// at the heel, in mid-span, and in the thinning section near the lip.
	Wall->SetClimbLevel(L::Josemity);
	const auto& Slot = Josemity::RoofSlot();
	const FTransform Frame = Slot.Frame();
	for (double Along : {70., 283., 507.})
	{
		bool bPlaced = false;
		for (int32 Id = NutCount; Id < Sizes.Num() && !bPlaced; ++Id)
		{
			for (double DepthCm : {6., 8., 10.})
			{
				const FVector Local = Slot.Point(Along) + FVector(DepthCm,0.,0.);
				const FTransform Aim = FTransform(FRotator(-90.,0.,0.), Local) * Frame;
				if (&Wall->CrackAt(Aim.GetLocation()) != &Slot ||
					Evaluate(Slot, Sizes[Id], Aim, 0.).Grade() < EGrade::Good) continue;
				if (SeatFromRack(*Wall, Id, Aim, Frame.GetUnitAxis(EAxis::X)))
				{
					bPlaced = true;
					AddInfo(FString::Printf(TEXT("Virtual Reality cam %d at %.2f m out"), Id, Along / 100.));
					break;
				}
			}
		}
		TestTrue(FString::Printf(TEXT("Seat a cam %.2f m along the roof and hang its draw"), Along / 100.), bPlaced);
	}
	TArray<int32> Counts;
	Counts.Init(0, Sizes.Num());
	for (L Level : {L::Hallinden, L::BirchSlab, L::RavensEdge, L::Haller, L::IndianCreek})
	for (const auto& Route : ClimbRoutes::For(Level))
	{
		// Check the line a climber actually selects, excluding the many
		// remote side seams which would require leaving the route.
		const auto& Crack = Route.Crack();
		Wall->SetClimbLevel(Level);
		TArray<double> Last;
		Last.Init(-100., Sizes.Num());
		FString Found;
		const double Changeover = Route.HasMiddleBelay() ? Route.MiddleHeight() : Crack.Height;
		bool bFirst = false, bSecond = false;
		const bool bOnline = Level == L::Haller && Route.Seam == Haller::Offline;
		constexpr int32 LargePurple = 19;
		constexpr double SteepStart = Haller::OnlineFold + 30.f;
		bool bLowerSeat = false;
		double Below = Width(Crack, Crack.BaseZ + 85.);
		for (double Z = Crack.BaseZ + 87.; Z < Crack.Height - 25.; Z += 2.)
		{
			const double Here = Width(Crack, Z);
			for (int32 Id = 0; Id < Sizes.Num(); ++Id)
			{
				// Require a real offwidth placement on Tvåan. A large
				// cam can also fit a fist crack when nearly retracted.
				if (Level == L::Hallinden && Route.Seam == 5 && Id == 20 && Here <= 10.5) continue;
				// Stop after the first example for this size on each line
				// unless a second distinct placement is still needed.
				if (Level == L::IndianCreek)
				{
					if (Last[Id] > 0. && (Z < Changeover || Last[Id] > Changeover)) continue;
				}
				else if (bOnline && Id == LargePurple)
				{
					// A lower placement cannot stand in for the steep offwidth.
					if (Last[Id] > SteepStart || (Last[Id] > 0. && Z <= SteepStart)) continue;
				}
				else if (Last[Id] > 0. && (Level == L::Haller || Counts[Id] >= 2 || Z - Last[Id] < 60.)) continue;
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
				double SeatedZ = P.Z;
				if (&Wall->CrackAt(P) != &Crack || !Route.OnLine(P) ||
					!SeatFromRack(*Wall, Id, Insertion, Crack.InsertionAxis(Insertion.GetLocation().Z),
						bOnline ? &SeatedZ : nullptr)) continue;
				// Extra seats on the new crag must not hide a regression in
				// catalogue coverage on the three established small crags.
				if (Level != L::Haller && Level != L::IndianCreek) ++Counts[Id];
				bFirst |= P.Z < Changeover;
				bSecond |= P.Z > Changeover;
				if (bOnline && SeatedZ > 0. && SeatedZ < Haller::OnlineEdge) bLowerSeat = true;
				Last[Id] = SeatedZ;
				Found += FString::Printf(TEXT(" %d@%.2fm"), Id, (SeatedZ - Crack.BaseZ) / 100.);
			}
			Below = Here;
		}
		AddInfo(FString::Printf(TEXT("%s good or better by catalogue ID and height:%s"), Route.Name, *Found));
		if (Level == L::IndianCreek)
			TestTrue(FString::Printf(TEXT("An on-route seat from the rack on every pitch of %s"), Route.Name),
				bFirst && (!Route.HasMiddleBelay() || bSecond));
		if (Level == L::Haller)
		{
			TestTrue(FString::Printf(TEXT("An on-route placement is reachable on %s"), Route.Name),
				Last.ContainsByPredicate([](double Z) { return Z > 0.; }));
			if (Route.Seam == Haller::Minaret)
			{
				double Open = 0., Runout = 0., Longest = 0.;
				for (double Z = Crack.BaseZ; Z < Crack.Height; Z += 10.)
				{
					if (Crack.IsOpen(Z)) { Open += 10.; Runout = 0.; }
					else Runout += 10.;
					Longest = FMath::Max(Longest, Runout);
				}
				TestTrue(TEXT("Dinaret's isolated slots leave long stretches of unbroken rock"),
					Open < .4 * Route.Height() && Longest >= 350.);
			}
			if (Route.Seam == Haller::Tor)
				TestTrue(TEXT("A hand-size cam fits on the first pitch of Odin Line"),
					(Last[15] > 0. && Last[15] < Haller::TorBelay) || (Last[16] > 0. && Last[16] < Haller::TorBelay));
			if (Route.Seam == Haller::Offline)
			{
				TestTrue(TEXT("Online takes protection below the outside corner"), bLowerSeat);
				TestTrue(TEXT("Online takes the large purple cam above the inside corner"), Last[LargePurple] > SteepStart);
			}
		}
		if (Level == L::Hallinden && Route.Seam == 5)
			for (int32 Id : {18, 19, 20})
				TestTrue(FString::Printf(TEXT("Tvåan takes the %.1f cm cam"), Sizes[Id].Width), Last[Id] > 0.);
		if (Level == L::Hallinden && Route.Seam == 2)
			TestTrue(TEXT("Prize Master takes a small wire and a micro cam"),
				(Last[0] > 0. || Last[1] > 0. || Last[2] > 0.) && (Last[21] > 0. || Last[22] > 0.));
		if (Level == L::BirchSlab && Route.Seam == 7)
			for (int32 Id : {18, 19, 20})
				TestTrue(FString::Printf(TEXT("Bell Mouth takes %.1f cm from the ground"), Sizes[Id].Width),
					Last[Id] > 0. && Last[Id] < 165.);
	}
	// A small unnamed split between Thin Change and Sundial. Try several
	// wires with a real release into the lower constriction, off either line.
	Wall->SetClimbLevel(L::IndianCreek);
	const auto& Spur = IndianCreek::Survey()[IndianCreek::SpurSeam];
	bool bWire = false;
	for (double Z = 147.; Z <= 158. && !bWire; ++Z)
	for (int32 Id = 0; Id < NutCount && !bWire; ++Id)
	{
		FPiece Piece;
		FTransform Insertion;
		if (!Place(Spur, Sizes[Id], Z, false, Piece, &Insertion) || Piece.Fit.Grade() < EGrade::Good) continue;
		const FVector P = Piece.Head.GetLocation();
		bWire = &Wall->CrackAt(P) == &Spur && !ClimbRoutes::For(L::IndianCreek).ContainsByPredicate(
			[&](const auto& Route) { return Route.OnLine(P); }) && SeatFromRack(*Wall, Id, Insertion);
	}
	TestTrue(TEXT("A wire seats in the unnamed sandstone spur"), bWire);
	for (int32 I = 0; I < Sizes.Num(); ++I)
		TestTrue(FString::Printf(TEXT("Multiple good seats for %.2f cm %s (ID %d, found %d)"), Sizes[I].Width,
			Sizes[I].bCam ? TEXT("cam") : TEXT("nut"), I, Counts[I]), Counts[I] >= 2);
	return true;
}
#endif
