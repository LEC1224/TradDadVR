#include "ClimbRope.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Career.h"
#include "RackTestKit.h"
#include "ClimbCrack.h"
#include "ClimbRoutes.h"
#include "ClimbMesh.h"
#include "ElCapRoute.h"
#include "Josemity.h"
#include "RopeTime.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

namespace
{
AClimbingCrag* RopeWall()
{
	for (const auto& Context : GEngine->GetWorldContexts())
	{
		if (Context.WorldType != EWorldType::Game) continue;
		TActorIterator<AClimbingCrag> Wall(Context.World());
		if (Wall) return *Wall;
	}
	return nullptr;
}

struct FRopeRig
{
	const AClimbingCrag& Wall;
	FClimbMotion Motion;
	FClimbRope Rope;
	Protection::FRack Rack{TestRackKit()};
	FVector Head{0., 0., 163.};
	FClimbInput Input[2];
	float Dt = 1.f / 90.f;
	float RightStickY = 0.f;

	explicit FRopeRig(const AClimbingCrag& InWall) : Wall(InWall) {}
	FVector Tie() const { return Rope.Tie(Motion.Origin + Head, Motion.BodyRotation); }

	Protection::FQuickdraw Place(int32 J, double Height, double Depth = 5.)
	{
		const auto& Crack = FClimbCrack::Nearest(0., Wall.GetClimbLevel());
		Protection::FPiece& P = Rack.Pieces[J];
		P.Head = FTransform(FRotator(-25., 0., 0.), Crack.Point(Height) + FVector(Depth, 0., 0.));
		P.Seat();
		P.ResolveDraw(Wall);
		return P.Draw();
	}

	void Grip(int32 I, const FVector& P, float Squeeze = 1.f, float Trigger = 0.f)
	{
		Input[I] = {P - Motion.Origin - FClimbingHand::RopeCentre, Squeeze, true};
		Input[I].Trigger = Trigger;
	}

	EClimbTransition Update(bool bStep = false)
	{
		if (!Motion.IsFalling())
		{
			Rack.Read(Motion, Head, Input);
			Rope.Read(Motion, Rack, Head, Input, RightStickY);
		}
		const auto Next = bStep ? Motion.Step(Wall, Input, Head, Dt, &Rope) : EClimbTransition::None;
		Rack.Update(Motion, Head, Input, Wall, Dt);
		Rope.Update(Motion, Rack, Wall, Head, Input, Dt);
		return Next;
	}

	void Lead(double ClipHeight, double Above)
	{
		const auto Draw = Place(15, ClipHeight + 37.7);
		Motion.Origin.Z = Draw.Basket().Z + Above - Tie().Z;
		Rack.Pieces[15].bClipped = true;
		Rope.Clips.Insert(15, 0);
		Grip(0, Motion.Origin + FVector(16., -34., 130.), 0.f);
		Update();
	}

	void StandAt(int32 Ledge)
	{
		Motion.Landing = Wall.StandingBase(Ledge);
		Motion.Stand();
		Update();
	}

	void ClipAt(int32 Hand, const FVector& Gate, bool bStep = true)
	{
		Grip(Hand, Tie(), 0.f);
		Update(bStep);
		Grip(Hand, Tie());
		Update(bStep);
		Grip(Hand, Gate);
		Update(bStep);
	}
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRerackGearTest, "TradDadVR.Climbing.Rope.RerackGear",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRerackGearTest::RunTest(const FString& Parameters)
{
	using namespace Protection;
	using M = FClimbDifficulty::EMode;
	const auto* Wall = RopeWall();
	if (!TestNotNull(TEXT("Test wall"), Wall)) return false;
	for (auto Mode : {M::BoulderBro, M::SportClimber, M::TradDad, M::Custom})
	for (int32 I : {0, 1})
	for (int32 Size : {3, NutCount + 4})
	{
		FRopeRig Rig(*Wall);
		auto& Rack = Rig.Rack;
		Rack.Rules = FClimbDifficulty::Preset(Mode);
		if (Mode == M::Custom) Rack.Rules.bDrop = true;
		Rack.Loadout = {};
		const int32 J = Rack.Loadout.Add(Size, I);
		auto& Motion = Rig.Motion;
		Motion.Origin = FVector(-160., 0., 500.);
		Motion.BodyRotation = FRotator(0., I ? -75. : 75., 0.).Quaternion();
		const FTransform Belt(Motion.BodyRotation, Motion.Origin + Rig.Head);
		auto Grip = [&](FVector At, float Squeeze, float Trigger = 0.f)
		{
			auto& Sample = Rig.Input[I];
			Sample = {At - Motion.Origin - FVector(2.4, 0., -3.1), Squeeze, true};
			Sample.Trigger = Trigger;
			Motion.Hands[I].PalmWorld = FTransform(Motion.Origin + Sample.Palm);
			Rig.Update();
		};
		const FVector Pick = Rack.Slot(J, Belt.GetLocation(), Motion.BodyRotation).GetLocation();
		Grip(Pick, 1.f);
		if (!TestEqual(TEXT("Take the copy from the loop"), Rack.Hands[I].Held, J)) return false;
		const float Trigger = Size >= NutCount ? 1.f : 0.f;
		Grip(Belt.TransformPosition({40., 0., -20.}), 1.f, Trigger);
		const FVector Hip = Belt.TransformPosition(FRack::LoopPoint(1-I, 0, .5) + FVector(0., 3., 6.));
		Grip(Hip, 1.f, Trigger);
		TestTrue(TEXT("Carrying past the belt does not transfer gear"), Rack.Pieces[J].Location == ELocation::InHand);
		Grip(Hip, 0.f, Trigger);
		TestTrue(TEXT("Cross-body release racks the same copy without a mat or a free trigger"),
			!Rack.Hands[I].IsCarrying() && Rack.Pieces[J].Location == ELocation::Rack &&
			Rack.Loadout[J].Side == 1-I && Rack.Loadout[J].Size == Size && Rack.OnLoop(1-I) == 1 && Rack.OnLoop(I) == 0 &&
			Rack.Hands[I].Pulse > 0.f && Rack.Sounds.Num() == 1 && Rack.Sounds[0].Type == EGearSound::RackClip);
		Grip(Hip, 0.f);
		TestTrue(TEXT("One clip per return"), Rack.Sounds.IsEmpty());
		for (int32 N = 0; N < Rack.Loadout.LoopLimit; ++N) Rack.Loadout.Add(0, I);
		Grip(Rack.Slot(J, Belt.GetLocation(), Motion.BodyRotation).GetLocation(), 1.f);
		const FVector Back = Belt.TransformPosition(FRack::LoopPoint(I, Rack.OnLoop(I), 1.));
		Grip(Back, 0.f);
		TestTrue(TEXT("A full opposite loop keeps the original slot without losing the gear"),
			Rack.OnLoop(I) == Rack.Loadout.LoopLimit && Rack.OnLoop(1-I) == 1 && Rack.Loadout[J].Side == 1-I &&
			Rack.Hands[I].Pulse > 0.f && Rack.Sounds.IsEmpty());
		Grip(Hip, 1.f);
		// Once withdrawn, a previously clipped piece can also be cleaned at the belt.
		Rack.Pieces[J].bClipped = true;
		Rig.Rope.Clips.Add(J);
		Grip(Hip, 0.f);
		TestTrue(TEXT("Returning to the original loop also removes the old rope clip"),
			Rack.OnLoop(1-I) == 1 && Rack.Sounds.Num() == 1 && !Rack.Pieces[J].bClipped && Rig.Rope.Clips.IsEmpty());
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDroppedGearTest, "TradDadVR.Climbing.Rope.DroppedGear",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FDroppedGearTest::RunTest(const FString& Parameters)
{
	using namespace Protection;
	using D = FClimbDifficulty;
	const auto* Wall = RopeWall();
	if (!TestNotNull(TEXT("Test wall"), Wall)) return false;
	for (auto Mode : {D::EMode::BoulderBro, D::EMode::SportClimber, D::EMode::TradDad})
	{
		FRopeRig Rig(*Wall);
		auto& Rack = Rig.Rack;
		Rack.Rules = D::Preset(Mode);
		Rig.Motion.Origin = FVector(-160.,0.,500.);
		auto& Piece = Rack.Pieces[3];
		Rig.Input[0] = {{18., -30., 128.}, 1.f, true};
		Rig.Motion.Hands[0].PalmWorld.SetLocation(Rig.Motion.Origin + Rig.Input[0].Palm);
		Rack.Read(Rig.Motion, Rig.Head, Rig.Input, 3);
		TestTrue(TEXT("Picked up a real copy"), Piece.Location == ELocation::InHand);
		Rig.Input[0].Squeeze = 0.f;
		Rig.Update();
		TestEqual(TEXT("Grip release frees the hand"), Rack.Hands[0].Held, INDEX_NONE);
		if (Mode != D::EMode::TradDad)
		{
			TestTrue(TEXT("Dropped nut re-racks"), Piece.Location == ELocation::Rack);
			continue;
		}
		TestTrue(TEXT("Hard mode loses the dropped copy"), Piece.Location == ELocation::Lost);
		const double Z = Piece.Head.GetLocation().Z;
		Rig.Update();
		TestTrue(TEXT("Dropped nut falls"), Piece.Head.GetLocation().Z < Z);
		for (int32 I = 0; I < 140; ++I) Rig.Update();
		const FVector P = Piece.Head.GetLocation();
		TestTrue(TEXT("Lands on local ground"), FMath::Abs(P.Z - Wall->GroundHeight(P) - 2.) < .01);
		Rack.Reset(true, true);
		Rack.Reset(false, true);
		TestTrue(TEXT("No recovery at an intermediate stance"), Piece.Location == ELocation::Lost);
		Rack.Reset(false);
		TestTrue(TEXT("The next attempt restores the original nut"),
			Piece.Location == ELocation::Rack && Rack.Loadout[3].Size == 3);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSummitClipTest, "TradDadVR.Climbing.Rope.Summit",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FSummitClipTest::RunTest(const FString& Parameters)
{
	auto* Wall = RopeWall();
	if (!TestNotNull(TEXT("In game wall"), Wall)) return false;
	const EClimbLevel Original = Wall->GetClimbLevel();
	ON_SCOPE_EXIT { Wall->SetClimbLevel(Original); };
	using L = EClimbLevel;
	for (const L Level : {L::Hallinden, L::BirchSlab, L::BirchTutorial, L::RavensEdge, L::Haller, L::Greggered, L::Josemity, L::ElCapitan, L::Freerider, L::IndianCreek})
	{
		Wall->SetClimbLevel(Level);
		int32 J = 0;
		int32 Trees = 0;
		auto Check = [&](double Y, const TCHAR* Name)
		{
			FRopeRig Rig(*Wall);
			const auto Gates = Wall->FinishClips();
			if (!TestTrue(Name, Gates.IsValidIndex(J))) return;
			const FVector Gate = Gates[J];
			const FVector Lip = Wall->RimAt(Y);
			Wall->UpdateDetail(Lip.Z + 163.);
			auto& M = Rig.Motion;
			M.Landing = Lip + FVector(110., 0., 0.);
			M.Place(true);
			M.Walk(*Wall, Rig.Head, FVector(Gate.X - M.Origin.X - 46., Gate.Y - M.Origin.Y, 0.));
			TestTrue(FString::Printf(TEXT("Master at waist height on %s"), Name),
				Gate.Z - M.Origin.Z > 98. && Gate.Z - M.Origin.Z < 133.);
			// A step behind the master must encounter a trunk or the
			// higher ground at the top of a bolted face.
			double Top;
			if (Wall->WalkHeight(Gate + FVector(34., 0., 0.), true, Top))
				TestTrue(FString::Printf(TEXT("Solid ground above the bolts on %s"), Name), Top > Gate.Z + 65.);
			else ++Trees;
			TestTrue(FString::Printf(TEXT("Reach %s from %s to %s"), Name, *M.Origin.ToString(), *Gate.ToString()),
				FVector::Dist(Gate, M.Origin + FVector(0., 0., 140.)) < 65.);
			const int32 Side = J % 2;
			Rig.Grip(Side, Gate);
			Rig.Update(true);
			TestEqual(TEXT("An empty hand does not trigger a return"), Rig.Rope.FinishIndex, INDEX_NONE);
			Rig.ClipAt(Side, Gate);
			TestTrue(FString::Printf(TEXT("One rope clip finishes %s"), Name),
				Rig.Rope.FinishIndex == J && Rig.Rope.Belay == INDEX_NONE && !Rig.Rope.Hands[Side].IsHolding());
			++J;
		};
		for (const auto& Line : ClimbRoutes::For(Level))
			if (Line.Level == Level) Check(Line.Point(Line.Height()).Y, Line.Name);
		TestEqual(TEXT("Only this face's summit clips are available"), Wall->FinishClips().Num(), J);
		if (IsElCap(Level) || Level == L::Josemity || Level == L::IndianCreek)
			TestEqual(TEXT("Exposed finishes are bolted"), Trees, 0);
		else
			TestTrue(TEXT("Wooded summits have both trees and bolted faces"), Trees > 0 && Trees < J);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClimbBoltTest, "TradDadVR.Climbing.Rope.FixedBolts",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FClimbBoltTest::RunTest(const FString& Parameters)
{
	auto* Wall = RopeWall();
	if (!TestNotNull(TEXT("In game wall"), Wall)) return false;
	const EClimbLevel Original = Wall->GetClimbLevel();
	auto* Probe = Wall->GetWorld()->SpawnActor<AActor>();
	ON_SCOPE_EXIT { Probe->Destroy(); Wall->SetClimbLevel(Original); };
	auto* Root = NewObject<USceneComponent>(Probe);
	Probe->SetRootComponent(Root);
	Root->RegisterComponent();
	FRopeRig Rig(*Wall);
	auto& Rope = Rig.Rope;
	auto& Fixed = Rope.FixedGear;
	auto* Hardware = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_Protection.M_Protection"));
	auto* Sheath = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_Rope.M_Rope"));
	auto* Finish = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_Belay.M_Belay"));
	if (!TestNotNull(TEXT("Weathered hanger material"), Finish)) return false;
	Rope.Initialize(Probe, Hardware, Sheath, Finish);
	for (const auto& Slot : Fixed.Slots)
		TestTrue(TEXT("Single bolts use the anchor hanger finish"), Slot.Model.Material.IsValid() &&
			Slot.Model.Material->GetMaterial() == Finish->GetMaterial());
	TestTrue(TEXT("The rack lesson stays clear of fixed protection"), ClimbBolts::Survey(EClimbLevel::BirchTutorial).IsEmpty());
	// Travel from the largest survey directly to a single bolt.
	for (const EClimbLevel Level : {EClimbLevel::ElCapitan, EClimbLevel::Freerider,
		EClimbLevel::BirchSlab, EClimbLevel::RavensEdge, EClimbLevel::IndianCreek})
	{
		Wall->SetClimbLevel(Level);
		Rope.UseStations(Level);
		TestTrue(TEXT("Changing walls clears previous rope routing"), Rope.Clips.IsEmpty() && Rope.Belay == INDEX_NONE);
		for (const auto& Slot : Fixed.Slots)
			TestTrue(TEXT("No hardware from the last wall"), Slot.Index == INDEX_NONE && !Slot.Model.Mesh->IsVisible());
		const auto Sites = ClimbBolts::Survey(Level);
		if (!TestTrue(TEXT("Protection sites for this wall"), !Sites.IsEmpty() && Fixed.Bolts.Num() == Sites.Num()))
			return false;
		int32 Last = INDEX_NONE;
		for (int32 J = 0; J < Sites.Num(); ++J)
		{
			const auto& Site = Sites[J];
			const FString Label = FString::Printf(TEXT("Wall %d, bolt %d at %.0f cm"), int32(Level), J, Site.Z);
			// Follow each lead in order, preserving earlier clips when their
			// meshes cycle out of the window. Start a fresh rope at each stance.
			const int32 Pitch = IsElCap(Level) ? ElCap::PitchAt(Site.Z) : Site.Seam;
			if (Pitch != Last)
			{
				if (IsElCap(Level) && Pitch > 0)
				{
					Wall->UpdateDetail(ElCap::Bottom(Pitch) + Rig.Head.Z);
					if (!TestTrue(Label + TEXT(" starts on just the belay"), Rope.StartPitch(*Wall, Pitch - 1) &&
						Rope.OnBelayDraw() && Rope.Clips.Num() == 1)) return false;
				}
				else Rope.Reset(false);
				Last = Pitch;
			}
			Wall->UpdateDetail(Site.Z);
			FVector Eye = FClimbCrack::All(Level)[Site.Seam].Point(Site.Z);
			// On the Great Roof traverse the player is underneath the rail.
			if (FMath::Abs(Site.Offset) > 100.) Eye.Y += Site.Offset;
			Eye.X = Wall->FaceDepth(Eye) - 44.;
			Rig.Motion.Origin = Eye - Rig.Head;
			for (int32 Hand : {0, 1}) Rig.Grip(Hand, Rig.Tie(), 0.f);
			Rig.Update();
			const ClimbBolts::FLine::FSlot* Visible = nullptr;
			for (const auto& Slot : Fixed.Slots) if (Slot.Index == J) Visible = &Slot;
			if (!TestNotNull(Label + TEXT(" placed in detailed rock"), Visible)) continue;
			const auto& Bolt = Fixed.Bolts[J];
			const auto& Draw = Bolt.Draw;
			const int32 Hand = Draw.Gate().Y > Eye.Y ? 1 : 0;
			const double Reach = FVector::Dist(Draw.Gate(), Eye + FVector(0., Hand ? 18. : -18., -20.));
			FClimbContact Surface;
			const auto* Mesh = Visible->Model.Mesh->GetProcMeshSection(0);
			if (!TestTrue(Label + TEXT(" renders a stud and lower basket"), Visible->Model.Mesh->IsVisible() && Mesh &&
				Mesh->SectionLocalBox.IsInsideOrOn(Bolt.Stud) && Mesh->SectionLocalBox.IsInsideOrOn(Draw.Basket()))) continue;
			// Check the uploaded gate, spines and webbing. Only the textured
			// steel hanger and stud are meant to enter the wall.
			int32 Checked = 0;
			double Clearance = UE_DOUBLE_BIG_NUMBER;
			for (const auto& Vertex : Mesh->ProcVertexBuffer)
			{
				if (!Vertex.UV0.IsNearlyZero()) continue;
				++Checked;
				Clearance = FMath::Min(Clearance, Wall->RockFront(Vertex.Position) - Vertex.Position.X);
			}
			TestTrue(Label + TEXT(" hanger has steel weathering UVs"), Checked < Mesh->ProcVertexBuffer.Num());
			TestTrue(Label + FString::Printf(TEXT(" exposed hardware (%.2f cm clearance)"), Clearance),
				Checked > 100 && Clearance > .05 && Draw.Rotation.GetAxisZ().Z > .86);
			TestTrue(Label + FString::Printf(TEXT(" reachable from the route (%.1f cm)"), Reach), Reach < 70. &&
				Wall->FindSloper(Bolt.Stud, Surface, true) && Surface.Point.Equals(Bolt.Stud, .01) &&
				Rope.Accessible(Draw, *Wall) && Draw.Pin(-1.).X + .53 <= Wall->RockFront(Draw.Pin(-1.)) &&
				Draw.Pin(1.).X + .53 <= Wall->RockFront(Draw.Pin(1.)));

			// Drive the pawn's grip and rope calls with the body at a fixed
			// stance. Only the lower gate accepts a lifted bight.
			const int32 Belay = Rope.Belay, Before = Rope.Clips.Num(), Id = Rope.BoltDraw(J);
			Rig.ClipAt(Hand, Draw.Top, false);
			TestTrue(Label + TEXT(" upper carabiner leaves the bight in hand"),
				Rope.Hands[Hand].IsHolding() && Rope.Clips.Num() == Before);
			Rig.Grip(Hand, Draw.Gate());
			Rig.Update();
			if (!TestTrue(Label + TEXT(" takes the lead without changing belay or rack"),
				Rope.Clips.Num() == Before + 1 && Rope.AnchorClip == Id && Rope.Belay == Belay && !Rope.OnBelayDraw() &&
				Rope.Anchor.Equals(Draw.Pin(1.), .01) && Rope.Spans[Id + 1].Nodes[0].P.Equals(Draw.Pin(-1.), .01) &&
				!Rig.Rack.Pieces.ContainsByPredicate([](const auto& P)
				{
					return P.bClipped || P.Location != Protection::ELocation::Rack;
				})))
				continue;
			FLinearColor Glow;
			TestTrue(Label + TEXT(" white flash with fixed-anchor confidence"), Rope.Confidence == 1.f &&
				Visible->Model.Material->GetVectorParameterValue(FMaterialParameterInfo(TEXT("Flash")), Glow) &&
				Glow == FLinearColor::White && Rig.Rack.Hands[Hand].Pulse > .5f);
			Rig.ClipAt(Hand, Draw.Gate(), false);
			TestTrue(Label + TEXT(" already threaded"), Rope.Clips.Num() == Before + 1 && Rope.Hands[Hand].IsHolding());
			Rig.Grip(Hand, Rig.Tie(), 0.f);
			Rig.Update();
			Fixed.Update(*Wall, Eye.Z, Protection::FlashSeconds);
			TestTrue(Label + TEXT(" flash fades"), Visible->Model.Glow == FLinearColor::Transparent);

			if (Level == EClimbLevel::Freerider && Pitch == 2 && Before == 1)
			{
				Rig.Rack.Rules = FClimbDifficulty::Preset(FClimbDifficulty::EMode::Custom);
				Rig.Rack.Rules.Worst = Rig.Rack.Rules.Yellow = 0;
				Rig.Motion.Origin.Z += 130.;
				Rig.Update();
				FClimbMotion Slip = Rig.Motion;
				for (int32 K = 0; K < 270 && !Rope.bHanging; ++K)
					if (Rope.Advance(Slip, *Wall, Rig.Input, Rig.Head, Rig.Dt) != EClimbTransition::None) break;
				TestTrue(TEXT("Slab bolt catches a lead fall above the stance"), Rope.bHanging &&
					Rope.AnchorClip == Id && Slip.Origin.Z > ElCap::Bottom(Pitch) && Slip.Origin.Z < Draw.Basket().Z - Rig.Head.Z);
				Rope.Reset(true);
				Rig.Update();
				TestTrue(TEXT("Landing preserves a threaded bolt"), Rope.AnchorClip == Id && Rope.Belay == Belay);
			}
		}
	}
	Rope.Reset(false);
	TestTrue(TEXT("Fresh lead clears all threads and anchors"), Rope.Clips.IsEmpty() && Rope.AnchorClip == INDEX_NONE);
	for (const auto& Slot : Fixed.Slots) TestFalse(TEXT("No hardware visible at the van"), Slot.Model.Mesh->IsVisible());
	Rig.Update();
	bool bRestored = false;
	for (const auto& Slot : Fixed.Slots)
		if (Slot.Index == Fixed.Bolts.Num() - 1) bRestored = Slot.Model.Mesh->IsVisible();
	TestTrue(TEXT("Restart shows the same permanent draw unthreaded"),
		bRestored && Rope.Clips.IsEmpty() && Rope.AnchorClip == INDEX_NONE);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDrawClearanceTest, "TradDadVR.Climbing.Rope.DrawClearance",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FDrawClearanceTest::RunTest(const FString& Parameters)
{
	using namespace Protection;
	auto* Wall = RopeWall();
	if (!TestNotNull(TEXT("In game wall"), Wall)) return false;
	for (int32 Id : {8, 15})
	{
		FRopeRig Rig(*Wall);
		const FQuickdraw Draw = Rig.Place(Id, Id == 8 ? 144. : 165., 12.);
		const FPiece& Piece = Rig.Rack.Pieces[Id];
		const FTransform Head = Piece.Head;
		const FQuickdraw Straight(Head);
		TestTrue(TEXT("A deep placement angles out toward the climber"),
			Draw.Top.X < Straight.Top.X && Draw.Basket().X < Straight.Basket().X - 4.);
		TestTrue(TEXT("The bend preserves cable, metal and webbing lengths"),
			FMath::IsNearlyEqual(FVector::Dist(Head.GetLocation(), Draw.Top), 14.15, .001) &&
			FMath::IsNearlyEqual(FVector::Dist(Draw.Top, Draw.UpperEye()), FQuickdraw::Bar, .001) &&
			FMath::IsNearlyEqual(FVector::Dist(Draw.UpperEye(), Draw.LowerEye()), FQuickdraw::Web, .001));
		TestTrue(TEXT("Both sides of the rope clear the face"),
			Draw.Pin(-1.).X + .53 <= Wall->RockFront(Draw.Pin(-1.)) &&
			Draw.Pin(1.).X + .53 <= Wall->RockFront(Draw.Pin(1.)));
		Rig.ClipAt(0, Draw.Gate());
		TestTrue(TEXT("The exposed gate clips without disturbing the placement"),
			Piece.Head.Equals(Head, .001) && Piece.bClipped && Rig.Rope.Anchor.Equals(Draw.Pin(1.), .01) &&
			Rig.Rope.Spans[Id + 1].Nodes[0].P.Equals(Draw.Pin(-1.), .01));
	}
	// Follow the low horizontal pockets with the head a few cm behind
	// the lip. A piece can be over a shelf on just one side of the draw.
	int32 Blocked = 0;
	for (int32 Y = -80; Y <= 80; Y += 4)
	for (int32 Z = 90; Z <= 320; Z += 8)
	{
		const FClimbCrack* Cross = Wall->CrossCrack({0., double(Y), double(Z)});
		if (!Cross) continue;
		const double U = Y - Cross->Y;
		FVector P = Cross->Point(U);
		P.X += FMath::Min(5., Cross->DepthAt(U) * .65);
		const FVector2D Gap = Cross->Section(P.X, U);
		P.Y = .5 * (Gap.X + Gap.Y);
		const FVector Axle = Cross->Point(U - 1.) - Cross->Point(U + 1.);
		FPiece Piece;
		const FQuat Tilt = FRotationMatrix::MakeFromZX(FVector::ForwardVector, Axle).ToQuat();
		Piece.Head = FTransform(Tilt * FQuat(FVector::ForwardVector, .8), P) * Cross->Frame();
		Piece.Seat();
		const auto Free = Piece.Draw();
		double Along;
		if (Wall->RopeIntrusion(Free.Top, Free.Basket(), Along) < 1.) continue;
		Piece.ResolveDraw(*Wall);
		const auto D = Piece.Draw();
		++Blocked;
		if (Wall->RopeIntrusion(D.Top, D.UpperEye(), Along) > .01 ||
			Wall->RopeIntrusion(D.UpperEye(), D.LowerEye(), Along) > .01 ||
			Wall->RopeIntrusion(D.LowerEye(), D.Basket(), Along) > .01 ||
			!FClimbRope::Accessible(D, *Wall))
			return TestTrue(FString::Printf(TEXT("A draw over the horizontal lip clears rock at %s"), *Piece.Head.GetLocation().ToString()), false);
	}
	TestTrue(TEXT("Exercised obstructed horizontal placements"), Blocked > 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRunoutTest, "TradDadVR.Climbing.Runout",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRunoutTest::RunTest(const FString& Parameters)
{
	auto* Wall = RopeWall();
	if (!TestNotNull(TEXT("In game wall"), Wall)) return false;
	// Best-case pulls, trading hands on perfect jugs every 35 cm. Even
	// instant handoffs without a search for the next hold must cost effort.
	auto Climb = [&](int32 Hz, int32 Strength, int32 Boldness, bool bClip, bool bFast)
	{
		FRopeRig Rig(*Wall);
		auto& M = Rig.Motion;
		M.bUseSkills = true;
		M.GripDuration = 1.f + .14f * Strength;
		M.SetBoldness(1.f + .2f * Boldness);
		M.bRunoutMastery = Strength == 5 && Boldness == 5;
		M.Place(false);
		M.Origin = {-160., 0., 200.};
		Rig.Rope.AnchorClip = 1;
		Rig.Rope.Confidence = 1.f;
		Rig.Rope.Anchor = Rig.Tie();
		const double Start = M.Origin.Z;
		const int32 Frames = FMath::RoundToInt(Hz * (bFast ? .2f : .5f));
		for (int32 Move = 0; Move < 86; ++Move)
		{
			const int32 I = Move % 2;
			auto& Arm = M.Hands[I];
			if (Arm.GripStrength < .18f) break;
			Arm.Grip = EClimbGrip::Ledge;
			Arm.Contact.Quality = 1.f;
			Arm.LastGrip = {60., I ? 18. : -18., 178.};
			Arm.BeginPull(M.Origin.Z, 15.);
			Rig.Input[I] = {Arm.LastGrip, 1.f, true};
			Rig.Input[1-I] = {{8.,0.,100.}, 0.f, true};
			if (bClip && Move % 7 == 0) Rig.Rope.Anchor = Rig.Tie();
			for (int32 J = 0; J < Frames && Arm.IsHolding(); ++J)
			{
				Rig.Input[I].Palm.Z -= 35. / Frames;
				M.Step(*Wall, Rig.Input, Rig.Head, 1.f / Hz, &Rig.Rope);
			}
			if (!Arm.IsHolding()) break;
		}
		const double Rise = M.Origin.Z - Start;
		AddInfo(FString::Printf(TEXT("%d Hz, S%d B%d, clips %d, fast %d: %.2f m, panic %.2f, stamina %.1f"),
			Hz, Strength, Boldness, bClip, bFast, Rise / 100., M.Panic, M.Stamina));
		if (!bClip) TestTrue(TEXT("Even the expert has to push through panic"), M.Panic > .85f);
		return Rise;
	};
	for (int32 Hz : {45, 90})
	{
		TestTrue(TEXT("Runout defeats a fast starter"), Climb(Hz, 0, 0, false, true) < 1200.);
		TestTrue(TEXT("Clipping makes the same wall manageable"), Climb(Hz, 0, 0, true, false) > 2900.);
		TestTrue(TEXT("Strength alone is insufficient"), Climb(Hz, 5, 4, false, true) < 2000.);
		TestTrue(TEXT("Boldness alone is insufficient"), Climb(Hz, 4, 5, false, true) < 2000.);
		TestTrue(TEXT("Trained climbers can push beyond 20 m"), Climb(Hz, 5, 5, false, false) > 2000.);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClimbFearTest, "TradDadVR.Climbing.Fear",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FClimbFearTest::RunTest(const FString& Parameters)
{
	using namespace Protection;
	auto* Wall = RopeWall();
	if (!TestNotNull(TEXT("In game wall"), Wall)) return false;
	FRopeRig Rig(*Wall);
	auto& Motion = Rig.Motion;
	auto& Rope = Rig.Rope;
	auto& Lead = Rig.Rack.Pieces[15];
	auto& Backup = Rig.Rack.Pieces[8];
	auto SetPiece = [&](int32 J, double Z, double Quality)
	{
		Rig.Place(J, Z);
		auto& Piece = Rig.Rack.Pieces[J];
		Piece.bClipped = Piece.Fit.bSeated = true;
		Piece.Fit.Contact = Piece.Fit.Depth = Piece.Fit.Alignment = Piece.Fit.Size = Quality;
	};
	// Hold the same edge with one hand while changing the protection below.
	auto Hang = [&](double Z)
	{
		Motion.Place(false);
		Motion.Origin.Z = Z;
		auto& Arm = Motion.Hands[0];
		Arm.Grip = EClimbGrip::Ledge;
		Arm.Contact.Point = FVector(0., -18., Z + 165.);
		Arm.Contact.Quality = .7f;
		Arm.LastGrip = Arm.Contact.Point - Motion.Origin;
		Arm.BeginPull(Z, 2.);
		Rig.Input[0] = {Arm.LastGrip, 1.f, true};
	};
	auto Wait = [&](int32 Hz, int32 Seconds)
	{
		for (int32 Frame = 0; Frame < Hz * Seconds; ++Frame)
			Motion.Step(*Wall, Rig.Input, Rig.Head, 1.f / Hz, &Rope);
	};
	auto Fear = [&](double Z, int32 Hz = 90)
	{
		Hang(Z);
		Rig.Update();
		Wait(Hz, 3);
		return Motion.Fear;
	};

	SetPiece(15, 675., 1.);
	Lead.bClipped = false;
	const float Exposed = Fear(650.);
	TestTrue(TEXT("An unthreaded placement gives no relief"), Exposed > .95f);
	const float Start = Motion.Stamina;
	Wait(90, 1);
	const float PanicCost = Start - Motion.Stamina;
	Lead.bClipped = true;
	Rope.Clips = {15};
	Rig.Update();
	Wait(90, 1);
	TestTrue(TEXT("A high clip quickly settles fear without an instant reset"),
		Motion.Fear > .01f && Motion.Fear < .25f && Motion.Stamina < Start);
	const float Calm = Motion.Stamina;
	Wait(90, 1);
	TestTrue(TEXT("The same hang costs much more at full fear"), PanicCost > 2.5f * (Calm - Motion.Stamina));
	const float Strong = Fear(650.);
	const float Higher = Fear(850.);
	TestTrue(TEXT("Height over the basket matters"), Strong < Higher && Higher < Exposed);
	TestTrue(TEXT("Fear timing is independent of frame rate"),
		FMath::IsNearlyEqual(Fear(850., 30), Fear(850., 120), .001f));
	SetPiece(15, 675., .1);
	const float Weak = Fear(650.);
	TestTrue(TEXT("Weak protection gives less relief than a perfect placement"), Strong < Weak && Weak < Exposed);
	Rope.Clips = {15, 8};
	SetPiece(8, 235., 1.);
	const float Distant = Fear(650.);
	SetPiece(8, 590., .1);
	const float PoorBackup = Fear(650.);
	SetPiece(8, 590., 1.);
	const float Close = Fear(650.);
	TestTrue(TEXT("A nearby reliable backup helps most"), Close < PoorBackup && PoorBackup < Distant);
	Lead.Location = ELocation::InHand;
	Rope.Update(Motion, Rig.Rack, *Wall, Rig.Head, Rig.Input, Rig.Dt);
	TestTrue(TEXT("Bumping the top piece exposes the next seated draw"),
		Rope.AnchorClip == 8 && FMath::IsNearlyEqual(Rope.Confidence, .94f));
	Backup.bClipped = false;
	Rope.Update(Motion, Rig.Rack, *Wall, Rig.Head, Rig.Input, Rig.Dt);
	TestTrue(TEXT("The loose draw alone is no protection"), Rope.AnchorClip == INDEX_NONE && Rope.Confidence == 0.f);
	SetPiece(15, 675., .1);
	Rope.Clips = {15};
	Motion.SetBoldness(2.f);
	Motion.SetBoldness(0.f);
	TestTrue(TEXT("Boldness survives placement and tolerates more height above weak gear"), Fear(720.) < Weak);
	Rig.Input[0].Squeeze = 0.f;
	Motion.Origin.Z = Rope.Anchor.Z - 205.;
	Rope.bLoaded = Rope.bHanging = true;
	Rope.LeadLength = FVector::Dist(Rig.Tie(), Rope.Anchor);
	Wait(90, 2);
	TestTrue(TEXT("Resting on a tight rope calms the climber"), Rope.bHanging && Motion.Fear < .01f);
	Motion.Place(false);
	TestEqual(TEXT("Respawn clears fear"), Motion.Fear, 0.f);
	// Use a clean stance between Lindhallen's first two ledges. Hold one
	// ordinary edge at the same height with gear, without it and after training.
	Motion.SetBoldness(1.f);
	Motion.bUseSkills = true;
	Rope.Reset(false);
	Hang(1450.);
	Wait(90, 2);
	const float Unprotected = Motion.Hands[0].GripStrength;
	TestTrue(TEXT("A long unprotected runout impairs even a good edge"),
		Motion.Panic > .95f && Unprotected > .25f && Unprotected < .85f);
	Rope.AnchorClip = 15;
	Rope.Anchor = Rig.Tie();
	Rope.Confidence = .94f;
	Wait(90, 1);
	TestTrue(TEXT("A close clip releases tunnel vision and preserves the remaining grip"),
		Motion.Panic < .04f && Motion.Hands[0].GripStrength > Unprotected - .08f);
	Rope.Reset(false);
	Motion.GripDuration = 1.7f;
	Hang(1450.);
	Wait(90, 2);
	TestTrue(TEXT("Strength preserves grip under the same exposure"),
		Motion.Hands[0].GripStrength > Unprotected + .065f);
	Hang(850.);
	Wait(90, 2);
	const float StarterPanic = Motion.Panic;
	Motion.SetBoldness(2.f);
	Hang(850.);
	Wait(90, 2);
	TestTrue(TEXT("Boldness delays tunnel vision on the same runout"), Motion.Panic < StarterPanic - .3f);
	Hang(1450.);
	Wait(90, 2);
	TestTrue(TEXT("Even maximum boldness cannot switch off deep exposure"), Motion.Panic > .95f);
	Motion.Place(false);
	TestTrue(TEXT("Respawn preserves training and clears panic"),
		Motion.Panic == 0.f && Motion.GripDuration == 1.7f && Motion.bUseSkills);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClimbBumpTest, "TradDadVR.Climbing.Rope.Bump",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FClimbBumpTest::RunTest(const FString& Parameters)
{
	using namespace Protection;
	auto* Wall = RopeWall();
	if (!TestNotNull(TEXT("In game wall"), Wall)) return false;
	FRopeRig Rig(*Wall);
	auto& RackState = Rig.Rack;
	auto& Rope = Rig.Rope;
	const auto& Seam = FClimbCrack::Nearest(0., Wall->GetClimbLevel());
	Rig.Place(8, 144.);
	FPiece& Nut = RackState.Pieces[8];
	const FVector Pocket = Nut.Head.GetLocation();
	Nut.Location = ELocation::InHand;
	Nut.Release(Catalogue()[8], Seam);
	for (int32 J = 0; J < 30 && Nut.Location == ELocation::Sliding; ++J) Rig.Update();
	if (!TestTrue(TEXT("Lower nut wedges in the constriction"), Nut.Location == ELocation::Placed)) return false;
	const FQuickdraw Lower = Nut.Draw();
	Rig.Place(15, 165.);
	FPiece& Cam = RackState.Pieces[15];
	Cam.Fit = Evaluate(Seam, Catalogue()[15], Cam.Head, 0.);
	Cam.bClipped = Nut.bClipped = true;
	Rope.Clips = {15, 8};
	const FVector Start = Cam.Head.GetLocation();
	const FVector Finish = Seam.Point(176.) + FVector(5., 0., 0.);
	auto Reach = [&](FVector P, float Grip, float Trigger)
	{
		// Fingers first, beyond the usual stem pickup radius.
		Rig.Input[0] = {P - Rig.Motion.Origin - FVector(11., 0., 0.), Grip, true, FRotator(0., 0., -90.).Quaternion()};
		Rig.Input[0].Trigger = Trigger;
		Rig.Input[0].SizeAxis = 1.f;
		Rig.Update(true);
	};
	Reach(Start, 0.f, 1.f);
	TestTrue(TEXT("A trigger cannot jam through the cam"), Rig.Input[0].bUsingGear &&
		!Rig.Motion.Hands[0].IsHolding() && RackState.Hands[0].Held == INDEX_NONE);
	Reach(Start, 1.f, 1.f);
	Reach(Start - FVector(12., 0., 0.), 1.f, 1.f);
	if (!TestTrue(TEXT("Grip and trigger lift the original cam without swapping sizes"),
		RackState.Hands[0].Held == 15 && Cam.Location == ELocation::InHand && Cam.bClipped)) return false;
	TestTrue(TEXT("Moving gear guides the strand while the lower piece protects the climber"),
		Rope.Clips.Num() == 2 && Rope.Anchor.Equals(Lower.Basket(), 1.) &&
		Rope.Spans[0].Nodes.Last().P.Equals(Cam.Draw().Pin(1.), .01));
	Reach(Finish - FVector(12., 0., 0.), 1.f, 1.f);
	Reach(Finish, 1.f, 1.f);
	Reach(Finish, 1.f, 0.f);
	Reach(Finish, 0.f, 0.f);
	TestTrue(TEXT("Reseating protects from the new location without clipping again"),
		Cam.Location == ELocation::Placed && Cam.Head.GetLocation().Equals(Finish, .1) &&
		Rope.Clips.Num() == 2 && Rope.Anchor.Equals(Cam.Draw().Pin(1.), .01));
	Reach(Finish, 1.f, 1.f);
	Reach(Finish - FVector(12., 0., 0.), 1.f, 1.f);
	Reach(Finish - FVector(12., 0., 0.), 0.f, 1.f);
	TestTrue(TEXT("Dropping a bumped piece leaves no clip or grabbable phantom strand"),
		Rope.Clips.Num() == 1 && Rope.Spans[16].Nodes.IsEmpty() && Rope.Anchor.Equals(Lower.Basket(), 1.));

	const FVector Wedge = Nut.Head.GetLocation();
	Reach(Wedge, 0.f, 0.f);
	Reach(Wedge, 1.f, 0.f);
	Reach(Pocket, 1.f, 0.f);
	TestTrue(TEXT("Lifting the last nut leaves the rope threaded without a floating anchor"),
		RackState.Hands[0].Held == 8 && Nut.Location == ELocation::InHand && Nut.bClipped &&
		Rope.Clips.Num() == 1 && Rope.AnchorClip == INDEX_NONE);
	Reach(Pocket, 0.f, 0.f);
	for (int32 J = 0; J < 30 && Nut.Location == ELocation::Sliding; ++J) Reach(Pocket, 0.f, 0.f);
	TestTrue(TEXT("A sliding nut carries the rope and protects again when it wedges"),
		Nut.Location == ELocation::Placed && Nut.bClipped && Rope.AnchorClip == 8 &&
		Rope.Anchor.Equals(Nut.Draw().Pin(1.), .01));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCamWithdrawalTest, "TradDadVR.Climbing.Rope.CamWithdrawal",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FCamWithdrawalTest::RunTest(const FString& Parameters)
{
	using namespace Protection;
	auto* Wall = RopeWall();
	if (!TestNotNull(TEXT("In game wall"), Wall)) return false;
	const auto& Seam = FClimbCrack::Nearest(0., Wall->GetClimbLevel());
	for (int32 I : {0, 1})
	for (float Pull : {0.f, .32f, 1.f})
	{
		FRopeRig Rig(*Wall);
		auto& Piece = Rig.Rack.Pieces[15];
		Rig.Place(15, 165.);
		const FTransform Start = Piece.Head;
		Piece.Fit = Evaluate(Seam, Rig.Rack.Size(15), Start, 0.);
		if (!TestTrue(TEXT("Initial placement has four contacts"), Piece.Fit.bSeated)) return false;
		const bool bClipped = I == 1;
		Piece.bClipped = bClipped;
		if (bClipped) Rig.Rope.Clips.Add(15);
		const FQuat R = FRotator(0., 0., I ? 90. : -90.).Quaternion();
		const FVector Tip = FRack::Tool(FTransform(R), I).GetLocation();
		auto Move = [&](FVector Aim, float Grip, float Trigger, double Roll = 0.)
		{
			const FQuat Rot = R * FRotator(0., 0., Roll).Quaternion();
			Rig.Input[I] = {Aim - Tip - Rig.Motion.Origin, Grip, true, Rot};
			Rig.Input[I].Trigger = Trigger;
			Rig.Update(true);
		};
		const FVector P = Start.GetLocation();
		Move(P, 1.f, 0.f);
		Move(P + FVector(.2, 0., .1), 1.f, 0.f);
		TestTrue(TEXT("Just gripping the stem leaves the draw protecting"),
			Rig.Rack.Hands[I].Held == 15 && Piece.Location == ELocation::Placed && Piece.Head.Equals(Start, .01));
		const FVector Clear = P - FVector(18., 0., 0.);
		// The wrist often turns while the thumb and fingers withdraw the stem.
		const double Twist = Pull == 1.f ? 70. : 0.;
		for (int32 K = 1; K <= 12; ++K) Move(FMath::Lerp(P, Clear, K / 12.), 1.f, Pull, Twist * K / 12.);
		TestTrue(FString::Printf(TEXT("Hand can withdraw the cam at %.2f trigger travel"), Pull),
			Piece.Location == ELocation::InHand && Rig.Motion.Hands[I].PalmWorld.GetLocation().Equals(Clear - Tip, .05) &&
			Rig.Rope.AnchorClip == INDEX_NONE && Piece.bClipped == bClipped);
		const FVector Next = Seam.Point(176.) + FVector(5., 0., 0.);
		Move(Next - FVector(18., 0., 0.), 1.f, 1.f);
		Move(Next, 1.f, 1.f);
		Move(Next, 1.f, 0.f);
		Move(Next, 0.f, 0.f);
		TestTrue(TEXT("Normal trigger placement works after withdrawal"),
			Piece.Location == ELocation::Placed && Piece.Head.GetLocation().Equals(Next, .1) &&
			Rig.Rope.AnchorClip == (bClipped ? 15 : INDEX_NONE));
		Move(Next, 1.f, 0.f);
		for (int32 J = 1; J <= 11; ++J)
			Move(Seam.Point(176. - J) + FVector(5., 0., 0.), 1.f, 0.f);
		TestTrue(TEXT("A grip-only bump slides in the seam without setting again mid-move"),
			Piece.Location == ELocation::InHand && Piece.Head.GetLocation().Equals(P, .1) &&
			Rig.Rope.AnchorClip == INDEX_NONE && Rig.Rope.Clips.Contains(15) == bClipped);
		Move(P, 0.f, 0.f);
		TestTrue(TEXT("Letting go seats the shifted cam where the lobes find rock"),
			Piece.Location == ELocation::Placed && Piece.Head.GetLocation().Equals(P, .1) &&
			Rig.Rope.AnchorClip == (bClipped ? 15 : INDEX_NONE));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClimbPitchTest, "TradDadVR.Climbing.Rope.Multipitch",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FClimbPitchTest::RunTest(const FString& Parameters)
{
	auto* Wall = RopeWall();
	if (!TestNotNull(TEXT("In game wall"), Wall)) return false;
	FRopeRig Rig(*Wall);
	auto& Rope = Rig.Rope;
	auto& Pieces = Rig.Rack.Pieces;
	for (int32 I = 0; I < UE_ARRAY_COUNT(ClimbLedges::Heights); ++I)
	{
		const double Z = ClimbLedges::Heights[I];
		if (!I)
		{
			Rig.Place(15, Z - 120.);
			Pieces[15].bClipped = true;
			Rope.Clips.Add(15);
		}
		Rig.Place(4, Z - 170.);
		Rig.StandAt(I);
		const auto& Station = Rope.Stations[I];
		const int32 First = I % 2, Second = 1 - First;
		for (int32 Side : {0, 1})
		{
			const auto Draw = Station.Draw(Side);
			FClimbContact Surface;
			TestTrue(TEXT("Bolt touches solid granite"), Wall->FindSloper(Station.Bolts[Side], Surface, true) &&
				Surface.Point.Equals(Station.Bolts[Side], .01));
			for (double Down : {1., 4., 7., 13., 19., 23., 25.})
			{
				const double Width = Down == 13. ? .8 : 1.5;
				for (double Offset : {-Width, 0., Width})
				{
					const FVector P = Draw.Top + Offset * Draw.Side + Down * FVector::DownVector;
					TestTrue(TEXT("The hanging quickdraw clears the wall"), P.X + .46 < Wall->FaceDepth(P));
				}
			}
			TestTrue(TEXT("Lower gate clears the rock and is in reach from the stance"), Rope.Accessible(Draw, *Wall) &&
				FVector::Dist(Draw.Gate(), Rig.Motion.Origin + FVector(0., Side ? 18. : -18., 143.)) < 60.);
		}
		const int32 Before = Rope.Clips.Num();
		Rig.ClipAt(First, Station.Draw(First).Top);
		TestTrue(TEXT("The hanger carabiner cannot start a pitch"), Rope.Clips.Num() == Before);
		Rig.Grip(First, Station.Draw(First).Gate());
		Rig.Update(true);
		if (!TestTrue(TEXT("Either lower gate clips while keeping all previous protection"),
			Rope.Clips.Num() == Before + 1 && Rope.Belay == I - 1 && Pieces[15].bClipped &&
			Rope.Anchor.Equals(Station.Draw(First).Basket(), 1.) && !Rope.Hands[First].IsHolding())) return false;
		Rig.ClipAt(First, Station.Draw(First).Gate());
		TestTrue(TEXT("Clipping the same gate twice cannot complete the station"),
			Rope.Clips.Num() == Before + 1 && Rope.Hands[First].IsHolding());
		Rig.Grip(First, Rig.Tie(), 0.f);
		Rig.Update(true);
		Rig.ClipAt(Second, Station.Draw(Second).Gate());
		if (!TestTrue(TEXT("Second distinct clip starts a fresh, protected pitch"),
			Rope.Belay == I && Rope.OnBelayDraw() && Rope.Anchor.Equals(Station.Draw(0).Basket(), 1.) &&
			Rig.Motion.bOnLedge && Rig.Motion.Origin.Equals(Wall->StandingBase(I)))) return false;
		TestTrue(TEXT("The old lead is gone and the brake end starts at the master point"),
			Rope.LeadLength < 65. && Rope.Spans[16].Nodes.IsEmpty() &&
			Rope.Spans[Rope.Clips[0] + 1].Nodes.Last().P.Equals(Station.Master(), .01));
		const auto& Run = Rope.Spans[Rope.Clips[0] + 1].Nodes;
		for (int32 J = 1; J < Run.Num(); ++J)
		for (int32 L = 1; L <= 10; ++L)
		{
			const FVector P = FMath::Lerp(Run[J - 1].P, Run[J].P, L / 10.);
			FClimbContact Surface;
			if (Wall->FindSloper(P, Surface, true) && P.X + .53 > Surface.Point.X)
				return TestTrue(FString::Printf(TEXT("Station %d link %d must clear %.2f at %s"),
					I, J, Surface.Point.X, *P.ToString()), false);
		}
		TestTrue(TEXT("Second clip gives feedback and needs a fresh grip"),
			Rig.Rack.Sounds.Num() == 1 && Rig.Rack.Sounds[0].Type == Protection::EGearSound::RopeClip &&
			Rig.Rack.Hands[Second].Pulse > .5f && Rig.Rack.Hands[Second].bWaitForRelease);
		for (int32 J = 0; J < Pieces.Num(); ++J)
			TestTrue(TEXT("Every piece returns to its own loop, including unclipped gear"),
				Pieces[J].Location == Protection::ELocation::Rack && !Pieces[J].bClipped &&
				Pieces[J].Head.Equals(Rig.Rack.Slot(J, Rig.Motion.Origin + Rig.Head)));
		Rig.Grip(Second, Rig.Tie(), 0.f);
		Rig.Update(true);
		const auto Higher = Rig.Place(15, Z + 202.);
		Rig.ClipAt(0, Higher.Gate());
		TestTrue(TEXT("A reused cam takes over as the high point"),
			Rope.Clips.Num() == 2 && Rope.Anchor.Equals(Higher.Basket(), 1.) && !Rope.OnBelayDraw());
		Pieces[15].Location = Protection::ELocation::InHand;
		Rope.Update(Rig.Motion, Rig.Rack, *Wall, Rig.Head, Rig.Input, Rig.Dt);
		TestTrue(TEXT("Lifting the first cam leaves the fixed draw protecting the pitch"),
			Rope.Clips.Num() == 2 && Rope.OnBelayDraw() && Rope.Anchor.Equals(Station.Draw(0).Basket(), 1.));
		Pieces[15].Seat();
		Rig.Grip(0, Rig.Tie(), 0.f);
		Rig.Update(true);
		TestTrue(TEXT("Reseating restores protection above the station"), Rope.AnchorClip == 15);
		Rig.ClipAt(1, Station.Draw(1).Gate());
		TestTrue(TEXT("A completed station cannot be farmed to retrieve new gear"), Pieces[15].bClipped);
		Rig.Grip(1, Rig.Tie(), 0.f);
		Rig.Update(true);
		Rope.Reset(true);
		TestTrue(TEXT("An ordinary landing retains the belay"), Rope.Belay == I && Rope.Clips.Num() == 2);
	}
	Rope.Reset(false);
	TestTrue(TEXT("Respawn starts back with a ground belay"),
		Rope.Belay == INDEX_NONE && Rope.Clips.IsEmpty() && Rope.Spans.IsEmpty());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHallindenCornerTest, "TradDadVR.Climbing.Rope.CornerBelay",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FHallindenCornerTest::RunTest(const FString& Parameters)
{
	auto* Wall = RopeWall();
	if (!TestNotNull(TEXT("In game wall"), Wall)) return false;
	for (int32 Index : {ClimbLedges::CornerStation, ClimbLedges::PrismasterStation})
	{
		FRopeRig Rig(*Wall);
		auto& Rope = Rig.Rope;
		Rig.StandAt(Index);
		const auto& Station = Rope.Stations[Index];
		if (!TestTrue(TEXT("Both studs seated on the second pitch"), Station.IsPlaced())) return false;
		for (int32 Side : {1, 0})
		{
			const auto Draw = Station.Draw(Side);
			FClimbContact Surface;
			TestTrue(TEXT("Anchor sits on solid rock"), Wall->FindSloper(Station.Bolts[Side], Surface, true) &&
				Surface.Point.Equals(Station.Bolts[Side], .01));
			TestTrue(TEXT("Gate within reach from the stance"), FVector::Dist(Draw.Gate(),
				Wall->StandingBase(Index) + FVector(0., Side ? 18. : -18., 143.)) < 60.);
			Rig.ClipAt(Side, Draw.Gate());
			TestEqual(TEXT("Only both draws commit the pitch"), Rope.Belay, Side ? INDEX_NONE : Index);
			TestTrue(TEXT("Both anchor gates have their own click, including the changeover"),
				Rig.Rack.Sounds.Num() == 1 && Rig.Rack.Sounds[0].Type == Protection::EGearSound::RopeClip);
		}
		TestTrue(TEXT("Fresh pitch starts on anchor"), Rope.OnBelayDraw() && Rope.Clips.Num() == 1);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClimbBelayFallTest, "TradDadVR.Climbing.Rope.BelayFall",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FClimbBelayFallTest::RunTest(const FString& Parameters)
{
	auto* Wall = RopeWall();
	if (!TestNotNull(TEXT("In game wall"), Wall)) return false;
	for (int32 I = 0; I < UE_ARRAY_COUNT(ClimbLedges::Heights); ++I)
	for (int32 Hz : {45, 90, 120})
	for (double Rise : {15., 40., 80., 160., 300., 650., 1150.})
	{
		FRopeRig Rig(*Wall);
		Rig.Dt = 1.f / Hz;
		Rig.StandAt(I);
		auto& Rope = Rig.Rope;
		for (int32 Side : {0, 1}) Rig.ClipAt(0, Rope.Stations[I].Draw(Side).Gate());
		if (!TestTrue(TEXT("Started the next pitch"), Rope.OnBelayDraw())) return false;
		const FVector Shelf = Rig.Motion.Landing;
		Rig.Motion.Origin.Z += Rise;
		Rig.Grip(0, Rig.Tie(), 0.f);
		Rig.Update(true);
		const double Start = Rig.Tie().Z;
		const double Above = Start - Rope.Anchor.Z;
		double Lowest = Start, LargestStep = 0.;
		EClimbTransition Next = EClimbTransition::None;
		for (int32 J = 0; J < 6 * Hz && Next == EClimbTransition::None; ++J)
		{
			const FVector Before = Rig.Motion.Origin;
			Next = Rig.Update(true);
			Lowest = FMath::Min(Lowest, Rig.Tie().Z);
			LargestStep = FMath::Max(LargestStep, FVector::Dist(Before, Rig.Motion.Origin));
		}
		const FString Label = FString::Printf(TEXT("Ledge %d, %d Hz, %.0f cm rise, drop %.1f, end %.1f, step %.1f, speed %.1f"),
			I, Hz, Rise, Start - Lowest, Rig.Motion.Origin.Z - Shelf.Z, LargestStep, Rope.Velocity.Size());
		TestTrue(Label, Next == EClimbTransition::None && Rope.bHanging && Rig.Motion.Origin.Z < Shelf.Z &&
			!Rig.Motion.HasFooting() && Rig.Motion.Origin.Z > 0. && Rope.Velocity.Size() < 10. &&
			Wall->LedgeOverhang(Shelf, Rig.Motion.Origin + Rig.Head) > 0. && LargestStep < 2300. / Hz);
		if (Rise == 300.)
		{
			TestTrue(TEXT("A clean runout falls about twice the distance above the draw, plus stretch"),
				Start - Lowest > 1.85 * Above && Start - Lowest < 2.4 * Above);
			const double LipZ = Shelf.Z + .55;
			TestTrue(TEXT("The visible rope also turns over the ledge"),
				Rope.Spans[0].Nodes.ContainsByPredicate([&](const FRopeSpan::FParticle& Node)
				{
					return FMath::IsNearlyEqual(Node.P.Z, LipZ, .01) &&
						FMath::IsNearlyEqual(Node.P.X, Shelf.X - ClimbLedges::Inset - .55, .01);
				}));
			const FVector StartHold = Rig.Tie() + FVector(0., 0., 32.);
			const double Caught = Rig.Tie().Z;
			for (int32 J = 0; J <= 25; ++J)
			{
				Rig.Grip(0, StartHold + FVector(0., 0., Rig.Tie().Z - Caught - J));
				Rig.Update(true);
			}
			Rig.Grip(0, Rig.Tie(), 0.f);
			for (int32 J = 0; J < Hz; ++J) Rig.Update(true);
			TestTrue(TEXT("Pulling the rope still works below the belay"), Rope.bHanging && Rig.Tie().Z > Caught + 18.);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClimbRopeClipTest, "TradDadVR.Climbing.Rope.Clip",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FClimbRopeClipTest::RunTest(const FString& Parameters)
{
	auto* Wall = RopeWall();
	if (!TestNotNull(TEXT("In game wall"), Wall)) return false;
	FRopeRig Turned(*Wall);
	Turned.Motion.BodyRotation = FRotator(0., 90., 0.).Quaternion();
	const FVector Eye = Turned.Motion.Origin + Turned.Head;
	Turned.Update();
	TestTrue(TEXT("The strand begins at the rotated knot"),
		Turned.Rope.Spans[0].Nodes[0].P.Equals(Eye + FVector(0., 19., -55.), .001));
	const FVector Slot = Turned.Rack.Slot(0, FVector::ZeroVector).GetLocation();
	TestTrue(TEXT("Gear follows the same turn as the knot"),
		Turned.Rack.Pieces[0].Head.GetLocation().Equals(Eye + FVector(-Slot.Y, Slot.X, Slot.Z), .001));
	Turned.Grip(0, Turned.Tie());
	Turned.Update();
	TestTrue(TEXT("The rotated knot can be picked up"), Turned.Rope.Hands[0].IsHolding());
	Turned.Grip(1, Eye + Turned.Motion.BodyRotation.RotateVector(FRappelDevice::Rear));
	Turned.Update();
	TestTrue(TEXT("The rear loop turns with the belt"), Turned.Rope.Device.Hand == 1);
	FRopeRig Rig(*Wall);
	auto& Rope = Rig.Rope;
	const auto Draw = Rig.Place(15, 165.);
	Rig.Place(8, 193., 23.);
	// A straight drop would bury this gate. Reaching through the wall
	// to that old position must not clip the rotated draw.
	const Protection::FQuickdraw Deep(Rig.Rack.Pieces[8].Head);
	const auto& Seam = FClimbCrack::Nearest(0., Wall->GetClimbLevel());
	// Centre the basket in the opening, with the gate close to one wall.
	const FVector Basket = Seam.Point(176.) + FVector(8., -.8, 0.);
	const Protection::FQuickdraw Recessed(FTransform(Basket - Protection::FQuickdraw::Eye +
		FVector::UpVector * (Protection::FQuickdraw::Length - 1.15)));
	TestTrue(TEXT("A reachable basket takes a bight even with the gate against rock"), Rope.Accessible(Recessed, *Wall));
	TestFalse(TEXT("A blocked path through the side of the slot cannot clip"), Rope.Accessible(
		Protection::FQuickdraw(FTransform(Recessed.Top + FVector(0., -5., 0.) - Protection::FQuickdraw::Eye)), *Wall));
	const FClimbCrack* Pod = Wall->CrossCrack({0., -64., 200.});
	if (!TestNotNull(TEXT("Low horizontal pocket"), Pod)) return false;
	const FVector Mouth = Pod->Frame().TransformPosition(Pod->Point(-64. - Pod->Y));
	auto Across = [&](double Inset)
	{
		const FVector Top = Mouth + FVector(Inset, 0., Protection::FQuickdraw::Length - 1.15);
		return Protection::FQuickdraw(FTransform(Top - Protection::FQuickdraw::Eye));
	};
	TestTrue(TEXT("A recessed horizontal basket leaves a path for the rope"), Rope.Accessible(Across(5.), *Wall));
	TestFalse(TEXT("Rock behind the horizontal pocket blocks the clip"), Rope.Accessible(Across(19.), *Wall));
	TestTrue(TEXT("Normal draw is exposed"), Rope.Accessible(Draw, *Wall));
	TestFalse(TEXT("Recessed lower gate is inaccessible"), Rope.Accessible(Deep, *Wall));
	Rig.Update();
	const double Initial = Rope.LeadLength;
	Rig.Grip(0, Rig.Tie(), 0.f, 1.f);
	Rig.Update();
	TestFalse(TEXT("Trigger alone leaves the rope alone"), Rope.Hands[0].IsHolding());
	Rig.Grip(0, Rig.Tie());
	Rig.Update();
	TestTrue(TEXT("Grip picks up a bight and suppresses rock"), Rope.Hands[0].IsHolding() &&
		Rig.Input[0].bUsingGear && Rig.Input[0].Squeeze == 0.f);
	Rig.Grip(0, Deep.Gate());
	Rig.Update();
	TestTrue(TEXT("Pulling pays out but cannot clip through granite"), Rope.LeadLength > Initial + 20. && Rope.Clips.IsEmpty());
	Rig.Grip(0, Draw.Top);
	Rig.Update();
	TestTrue(TEXT("Upper carabiner does not clip"), Rope.Clips.IsEmpty());
	Rig.Grip(0, Draw.Basket() + FVector::DownVector * 4.);
	Rig.Update();
	if (!TestEqual(TEXT("Lower gate clips even a red placement"), Rope.Clips.Num(), 1)) return false;
	TestTrue(TEXT("Basket carries both sides of the rope"), Rope.Spans[0].Nodes.Last().P.Equals(Rope.Anchor) &&
		Rope.Anchor.Equals(Draw.Basket(), 1.) && Rope.Spans[16].Nodes[0].P.Equals(Draw.Basket(), 1.));
	TestTrue(TEXT("Clipping frees the hand and clicks once"), !Rope.Hands[0].IsHolding() &&
		Rig.Rack.Pieces[15].bClipped && Rig.Rack.Sounds.Num() == 1 &&
		Rig.Rack.Sounds[0].Type == Protection::EGearSound::RopeClip);
	Rig.Grip(0, Draw.Gate(), 0.f);
	Rig.Update();
	Rig.Grip(0, Draw.Top);
	Rig.Update();
	TestTrue(TEXT("Grip picks up a threaded piece without unseating it"), Rig.Rack.Hands[0].Held == 15 &&
		Rig.Rack.Pieces[15].Location == Protection::ELocation::Placed);
	Rig.Grip(0, Draw.Top, 0.f);
	Rig.Update();
	const FVector Mid = Rope.Spans[0].Nodes[Rope.Spans[0].Nodes.Num() / 2].P;
	Rig.Grip(1, Mid);
	Rig.Update();
	TestTrue(TEXT("The other hand takes the visible strand"), Rope.Hands[1].IsHolding());
	const auto Higher = Rig.Place(4, 206.);
	Rig.Grip(1, Higher.Gate());
	Rig.Update();
	TestTrue(TEXT("The rope remains threaded through the previous piece"), Rope.Clips.Num() == 2 &&
		Rope.Anchor.Equals(Higher.Basket(), 1.) && Rope.Spans[5].Nodes.Last().P.Equals(Draw.Basket(), 1.));
	Rope.Reset(false);
	TestTrue(TEXT("Reset clears the entire route"), Rope.Clips.IsEmpty() && Rope.Spans.IsEmpty());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRoofClipOrderTest, "TradDadVR.Climbing.Rope.RoofOrder",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRoofClipOrderTest::RunTest(const FString& Parameters)
{
	auto* Wall = RopeWall();
	if (!TestNotNull(TEXT("In game wall"), Wall)) return false;
	const auto Level = Wall->GetClimbLevel();
	ON_SCOPE_EXIT { Wall->SetClimbLevel(Level); };
	Wall->SetClimbLevel(EClimbLevel::Josemity);
	const auto& Slot = Josemity::RoofSlot();
	FRopeRig Rig(*Wall);
	auto& Rope = Rig.Rope;
	Rig.Rack.Loadout = {};
	// Consecutive red cams. The middle cam sits deeper, so its basket
	// hangs higher than the last one despite the slight rise of the roof.
	for (int32 J = 0; J < 3; ++J)
	{
		const double Along = 250. + J * 55.;
		const FVector P = Slot.Point(Along) + FVector(J == 1 ? 10. : 6., 0., 0.);
		const int32 Id = Rig.Rack.Loadout.Add(15, J % 2);
		if (!TestEqual(TEXT("Distinct copy on the rack"), Id, J)) return false;
		auto& Piece = Rig.Rack.Pieces[J];
		Piece.Head = FTransform(FRotator(-90., 0., 0.), P) * Slot.Frame();
		Piece.Seat();
		Piece.ResolveDraw(*Wall);
		const FVector Gate = Piece.Draw().Gate();
		Rig.Motion.Origin = Gate - Rig.Head - FVector(21., 0., 8.);
		Rig.Grip(0, Rig.Tie());
		Rig.Update();
		if (!TestEqual(TEXT("Take the strand at the knot"), Rope.Hands[0].Span, 0)) return false;
		Rig.Grip(0, Gate);
		Rig.Update();
		if (!TestTrue(TEXT("Thread the requested basket"), Piece.bClipped && Rope.Clips.Num() == J + 1)) return false;
		Rig.Grip(0, Gate, 0.f);
		Rig.Update();
	}
	const auto& Pieces = Rig.Rack.Pieces;
	TestTrue(TEXT("The middle draw is higher"), Pieces[1].Draw().Basket().Z > Pieces[2].Draw().Basket().Z);
	auto CheckPath = [&]()
	{
		return Rope.Clips == TArray<int32>{2, 1, 0} && Rope.AnchorClip == 2 &&
			Rope.Spans[0].Nodes.Last().P.Equals(Pieces[2].Draw().Pin(1.), .01) &&
			Rope.Spans[3].Nodes.Last().P.Equals(Pieces[1].Draw().Pin(1.), .01) &&
			Rope.Spans[2].Nodes.Last().P.Equals(Pieces[0].Draw().Pin(1.), .01);
	};
	TestTrue(TEXT("The lead runs out to the last cam and back through each earlier draw in turn"), CheckPath());
	auto& Last = Rig.Rack.Pieces[2];
	Last.Location = Protection::ELocation::InHand;
	Rope.Update(Rig.Motion, Rig.Rack, *Wall, Rig.Head, Rig.Input, Rig.Dt);
	TestTrue(TEXT("A moving cam stays threaded while the next draw takes the load"),
		Rope.Clips[0] == 2 && Rope.AnchorClip == 1);
	Last.Seat();
	Rig.Update();
	TestTrue(TEXT("Reseating restores protection without rethreading by height"), CheckPath());

	// A backup clipped from between two pieces should split only that span.
	const auto& Strand = Rope.Spans[2].Nodes;
	Rig.Grip(1, Strand[Strand.Num() / 2].P);
	Rig.Update();
	if (!TestEqual(TEXT("Pick up the strand between the first two cams"), Rope.Hands[1].Span, 2)) return false;
	const int32 Id = Rig.Rack.Loadout.Add(15, 1);
	auto& Backup = Rig.Rack.Pieces[Id];
	Backup.Head = FTransform(FRotator(-90., 0., 0.), Slot.Point(277.) + FVector(12., 0., 0.)) * Slot.Frame();
	Backup.Seat();
	Backup.ResolveDraw(*Wall);
	Rig.Grip(1, Backup.Draw().Gate());
	Rig.Update();
	TestTrue(TEXT("A backup on the middle strand leaves the lead alone"),
		Rope.Clips == TArray<int32>{2, 1, Id, 0} && Rope.AnchorClip == 2 &&
		Rope.Spans[2].EndClip == Id && Rope.Spans[Id + 1].EndClip == 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClimbRopeReleaseTest, "TradDadVR.Climbing.Rope.InterruptedGrip",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FClimbRopeReleaseTest::RunTest(const FString& Parameters)
{
	auto* Wall = RopeWall();
	if (!TestNotNull(TEXT("In game wall"), Wall)) return false;
	FRopeRig Rig(*Wall);
	Rig.Grip(0, Rig.Tie());
	Rig.Grip(1, Rig.Motion.Origin + Rig.Head + FRappelDevice::Rear);
	Rig.Update(true);
	if (!TestTrue(TEXT("Both hands are occupied before loss"),
		Rig.Rope.Hands[0].IsHolding() && Rig.Rope.Device.Hand == 1)) return false;
	Rig.Input[0] = {};
	Rig.Input[1] = {};
	Rig.Update(true);
	TestTrue(TEXT("Losing tracking frees the strand and the brake"),
		!Rig.Rope.Hands[0].IsHolding() && Rig.Rope.Device.Hand == INDEX_NONE);

	// Recover at two real holds with the old inputs still squeezed.
	auto Reach = [&](float Grip, float Trigger)
	{
		const FQuat Pose = FRotator(59., 0., 0.).Quaternion();
		Rig.Input[0] = {{44., -31., 132.}, Grip, true, Pose};
		Rig.Input[1] = {{40., 33., 158.}, Grip, true, Pose};
		for (auto& Sample : Rig.Input) Sample.Trigger = Trigger;
		Rig.Update(true);
	};
	Reach(1.f, 1.f);
	TestTrue(TEXT("Restored rope and brake grips cannot grab the wall"),
		!Rig.Motion.Hands[0].IsHolding() && !Rig.Motion.Hands[1].IsHolding());
	Reach(0.f, 1.f);
	TestTrue(TEXT("A lingering trigger still waits for release"),
		!Rig.Motion.Hands[0].IsHolding() && !Rig.Motion.Hands[1].IsHolding());
	Reach(0.f, 0.f);
	Reach(1.f, 0.f);
	TestTrue(TEXT("Fresh squeezes catch both edges"),
		Rig.Motion.Hands[0].IsHolding() && Rig.Motion.Hands[1].IsHolding());

	FRopeRig Drop(*Wall);
	Drop.Lead(410., -98.);
	const auto& Strand = Drop.Rope.Spans[16].Nodes;
	const FVector Middle = Strand[Strand.Num() / 2].P;
	Drop.Grip(1, Middle);
	Drop.Update(true);
	if (!TestEqual(TEXT("Grip the outgoing strand"), Drop.Rope.Hands[1].Span, 16)) return false;
	Drop.Rack.Pieces[15] = {};
	Drop.Grip(1, Middle);
	Drop.Update(true);
	TestTrue(TEXT("Removing a threaded piece only disarms the hand on its outgoing strand"),
		!Drop.Rope.Hands[1].IsHolding() && Drop.Rack.Hands[1].bWaitForRelease && !Drop.Rack.Hands[0].bWaitForRelease);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClimbRopePalmTest, "TradDadVR.Climbing.Rope.PalmRoute",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FClimbRopePalmTest::RunTest(const FString& Parameters)
{
	auto* Wall = RopeWall();
	if (!TestNotNull(TEXT("In game wall"), Wall)) return false;
	FRopeRig Rig(*Wall);
	Rig.Update();
	for (int32 I : {0, 1})
	{
		Rig.Grip(I, Rig.Tie());
		Rig.Update();
		for (int32 Roll = 0; Roll <= 180; Roll += 15)
		{
			FClimbInput& Sample = Rig.Input[I];
			const double Side = I ? 1. : -1.;
			Sample = {FVector(30., Side * 13., 151.), 1.f, true, FRotator(2., -Side * 14., Side * Roll).Quaternion()};
			Rig.Update();
			const auto& Span = Rig.Rope.Spans[0];
			if (!TestEqual(TEXT("One guided length per hand"), Span.PalmLinks.Num(), 1)) return false;
			const int32 J = Span.PalmLinks[0];
			const FTransform Frame(Sample.Rotation, Rig.Motion.Origin + Sample.Palm);
			const FVector A = Frame.InverseTransformPosition(Span.Nodes[J].P);
			const FVector B = Frame.InverseTransformPosition(Span.Nodes[J + 1].P);
			TestTrue(TEXT("Entire closed hand contains the straight section through a wrist roll"),
				FMath::Min(A.Y, B.Y) < -4. && FMath::Max(A.Y, B.Y) > 4. &&
				((A + B) * .5).Equals(FClimbingHand::RopeCentre, .001) && FMath::Abs(A.Z - B.Z) < .001);
		}
		Rig.Grip(I, Rig.Tie(), 0.f);
		Rig.Update();
	}
	Rig.Grip(0, Rig.Tie());
	Rig.Grip(1, Rig.Tie() - FVector(0., 0., 4.));
	Rig.Update();
	TestEqual(TEXT("Both hands can guide the same strand"), Rig.Rope.Spans[0].PalmLinks.Num(), 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClimbRopeSheathTest, "TradDadVR.Climbing.Rope.Sheath",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FClimbRopeSheathTest::RunTest(const FString& Parameters)
{
	const FVector Points[] = {{0., 0., 0.}, {1., 0., 0.}, {1., 4., 0.}, {1., 4., 2.}};
	FClimbMesh Mesh;
	Mesh.Tube(Points, .53, FLinearColor::White, 8, FVector::UpVector, 0., 7.);
	constexpr int32 Stride = 9;
	const double Distances[] = {0., 1., 5., 7.};
	if (!TestEqual(TEXT("One duplicated seam per ring"), Mesh.UV.Num(), 4 * Stride)) return false;
	for (int32 J = 0; J < 4; ++J)
	{
		const int32 A = J * Stride, B = A + Stride - 1;
		TestTrue(TEXT("No split in the surface or normals"), Mesh.P[A] == Mesh.P[B] && Mesh.N[A] == Mesh.N[B]);
		TestTrue(TEXT("Pattern follows distance across unequal links"),
			Mesh.UV[A].Equals({0., Distances[J] / 7.}) && Mesh.UV[B].Equals({1., Distances[J] / 7.}));
	}
	for (int32 I : Mesh.Indices)
		if (!Mesh.P.IsValidIndex(I)) return TestTrue(TEXT("Rope index in range"), false);
	TestEqual(TEXT("UV seam adds no triangles"), Mesh.Indices.Num(), 3 * (3 * 16 + 12));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClimbRopeTimeTest, "TradDadVR.Climbing.Rope.Substeps",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FClimbRopeTimeTest::RunTest(const FString& Parameters)
{
	struct FCase { int32 Hz, Particles, Load; };
	constexpr FCase Rates[] = {{30, 4, 6}, {45, 3, 4}, {60, 2, 3}, {72, 2, 3}, {90, 2, 2}, {120, 1, 2}};
	for (const auto& Rate : Rates)
	{
		const float Dt = 1.f / Rate.Hz;
		TestEqual(FString::Printf(TEXT("Particle steps at %d Hz"), Rate.Hz),
			RopeTime::Substeps(Dt, RopeTime::ParticleHz), Rate.Particles);
		TestEqual(FString::Printf(TEXT("Catch steps at %d Hz"), Rate.Hz),
			RopeTime::Substeps(Dt, RopeTime::LoadHz), Rate.Load);
	}
	TestEqual(TEXT("A real overrun needs a second step"), RopeTime::Substeps(1. / 120. + .000001, RopeTime::ParticleHz), 2);
	TestEqual(TEXT("No time elapsed"), RopeTime::Substeps(0., RopeTime::LoadHz), 0);

	auto* Wall = RopeWall();
	if (!TestNotNull(TEXT("In game wall"), Wall)) return false;
	FRopeRig Rig(*Wall);
	Rig.Lead(520., 150.);
	// The grace period expires partway through this frame. While the
	// line is still slack, gravity alone determines both speed and drop.
	Rig.Motion.UnheldTime = .316f;
	const double Time = (Rig.Motion.UnheldTime + Rig.Dt) - .32f;
	const double H = 1. / RopeTime::LoadHz;
	const double Start = Rig.Motion.Origin.Z;
	Rig.Update(true);
	TestTrue(TEXT("A catch integrates just the airborne part, including its fractional last step"),
		FMath::IsNearlyEqual(Rig.Motion.FallSpeed, 981. * Time, .0001) &&
		FMath::IsNearlyEqual(Start - Rig.Motion.Origin.Z, 981. * (H * H + Time * (Time - H)), .000001));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRopeMatTest, "TradDadVR.Climbing.Rope.Mat",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRopeMatTest::RunTest(const FString& Parameters)
{
	auto* Wall = RopeWall();
	if (!TestNotNull(TEXT("In game wall"), Wall)) return false;
	AActor* Probe = Wall->GetWorld()->SpawnActor<AActor>();
	if (!TestNotNull(TEXT("Rope mat owner"), Probe)) return false;
	ON_SCOPE_EXIT { Probe->Destroy(); };
	auto* Root = NewObject<USceneComponent>(Probe);
	Probe->SetRootComponent(Root);
	Root->RegisterComponent();
	FRopeRig Rig(*Wall);
	auto& Rope = Rig.Rope;
	auto& Mat = Rope.Mat;
	auto* Sheath = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_Rope.M_Rope"));
	auto* Hardware = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_Protection.M_Protection"));
	Rope.Initialize(Probe, Hardware, Sheath, LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_Belay.M_Belay")));
	Mat.Initialize(Probe, LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_Camper.M_Camper")), Sheath);
	TestFalse(TEXT("No floor prop inside the van"), Mat.Cloth.Mesh->IsVisible() || Mat.Flakes.Mesh->IsVisible());
	const FVector Pin = Rope.GroundFeed + FVector(0.,0.,Wall->GroundHeight(Rope.GroundFeed)+.6);
	auto Vertices = [&]() { return Mat.Flakes.Mesh->GetProcMeshSection(0)->ProcVertexBuffer.Num(); };
	int32 Previous = 0;
	constexpr int32 Counts[] = {5,6,7,8,10};
	static_assert(UE_ARRAY_COUNT(Counts) == UE_ARRAY_COUNT(FCareer::Ropes));
	for (int32 I = 0; I < UE_ARRAY_COUNT(FCareer::Ropes); ++I)
	{
		Mat.Metres = FCareer::Ropes[I];
		const double Step = 100.*Mat.Metres / Counts[I];
		const double Start = FPlatformTime::Seconds();
		Mat.Update(*Wall, Pin, 150.);
		const auto& Full = Mat.Flakes.Mesh->GetProcMeshSection(0)->ProcVertexBuffer;
		const int32 Sample = Full.Num()/3;
		const FVector Base = Full[Sample].Position;
		int32 Size = Vertices();
		AddInfo(FString::Printf(TEXT("%d m reserve: %d vertices, %.2f ms"), Mat.Metres, Size,
			1000.*(FPlatformTime::Seconds()-Start)));
		TestTrue(TEXT("A longer rope starts with more folds"), Size > Previous);
		Previous = Size;
		bool bTiled = true, bClear = true;
		for (const auto& V : Full)
		{
			bTiled &= V.UV0.Y >= 0. && V.UV0.Y < 34.;
			if (V.Position.X < -26. && V.Position.Y > -35. && V.Position.Y < 1.)
				bClear &= V.Position.Z < 5.;
		}
		TestTrue(TEXT("The stopper and tail stay to the side of the pile"), bClear && Full[0].Position.Y < -33.);
		TestTrue(TEXT("The braid stays within mobile texture precision"), bTiled);
		for (int32 K = 1; K <= Counts[I]; ++K)
		{
			Mat.Update(*Wall, Pin, K*Step-1.);
			TestEqual(TEXT("Keep the layer until it pays out"), Vertices(), Size);
			Mat.Update(*Wall, Pin, K*Step+1.);
			TestTrue(TEXT("Paying out removes folds"), Vertices() < Size);
			Size = Vertices();
			if (K == 1) TestTrue(TEXT("The lower folds stay in place"),
				Mat.Flakes.Mesh->GetProcMeshSection(0)->ProcVertexBuffer[Sample].Position.Equals(Base));
			Mat.Update(*Wall, Pin, K*Step-2.);
			TestEqual(TEXT("No flicker with a little slack at a boundary"), Vertices(), Size);
		}
		Mat.Update(*Wall, Pin, 150.);
		TestEqual(TEXT("Taking in the rope restores the pile"), Vertices(), Previous);
	}
	Mat.Metres = 20;
	Mat.Update(*Wall, Pin, 150.);
	const int32 FullSize = Vertices();
	Rig.Lead(530., 40.);
	TestTrue(TEXT("The long span below the draw also pays out"), Rope.Spans[0].Rest < 400. && Vertices() < FullSize);
	TestTrue(TEXT("The mat is visible and cannot snag the player"), Mat.Cloth.Mesh->IsVisible() &&
		Mat.Flakes.Mesh->IsVisible() && !Mat.Cloth.Mesh->IsCollisionEnabled() && !Mat.Flakes.Mesh->IsCollisionEnabled());
	Rope.Reset(false);
	TestFalse(TEXT("Leaving the climb hides both surfaces"), Mat.Cloth.Mesh->IsVisible() || Mat.Flakes.Mesh->IsVisible());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRopeDrapeMeshTest, "TradDadVR.Climbing.Rope.DrapeMesh",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRopeDrapeMeshTest::RunTest(const FString& Parameters)
{
	auto* Wall = RopeWall();
	if (!TestNotNull(TEXT("In game wall"), Wall)) return false;
	AActor* Probe = Wall->GetWorld()->SpawnActor<AActor>();
	if (!TestNotNull(TEXT("Rope mesh owner"), Probe)) return false;
	ON_SCOPE_EXIT { Probe->Destroy(); };
	auto* Root = NewObject<USceneComponent>(Probe);
	Probe->SetRootComponent(Root);
	Root->RegisterComponent();
	auto* Metal = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_Protection.M_Protection"));
	auto* Sheath = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_Rope.M_Rope"));
	auto* Bolt = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_Belay.M_Belay"));
	FRopeRig Rig(*Wall);
	auto& Rope = Rig.Rope;
	Rope.Initialize(Probe, Metal, Sheath, Bolt);
	for (int32 I = 0; I < UE_ARRAY_COUNT(ClimbLedges::Heights); ++I)
	{
		Rope.Reset(false);
		Rope.Belay = I;
		Rope.Clips.Add(FClimbRope::FixedDraw(I, 0));
		Rig.StandAt(I);
		const auto& Station = Rope.Stations[I];
		const auto* Line = Rope.Line.Mesh->GetProcMeshSection(0);
		if (!TestNotNull(TEXT("Rope is rendered"), Line)) return false;
		// Check the finished tube itself from the left draw down to the
		// master point. This includes the cubic rings between particles.
		int32 Checked = 0;
		for (const auto& Vertex : Line->ProcVertexBuffer)
		{
			const FVector& P = Vertex.Position;
			if (P.Z < Station.Master().Z - 1. || P.Z > Station.Draw(0).Basket().Z + 1.) continue;
			FClimbContact Surface;
			if (!Wall->FindSloper(P, Surface, true)) continue;
			++Checked;
			if (P.X > Surface.Point.X + .01)
				return TestTrue(FString::Printf(TEXT("Rope sheath on pitch %d buried by %.2f cm at %s"),
					I + 1, P.X - Surface.Point.X, *P.ToString()), false);
		}
		TestTrue(TEXT("Checked the exposed span against granite"), Checked > 40);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClimbRopeRubbingTest, "TradDadVR.Climbing.Rope.Rubbing",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FClimbRopeRubbingTest::RunTest(const FString& Parameters)
{
	auto* Wall = RopeWall();
	if (!TestNotNull(TEXT("In game wall"), Wall)) return false;
	const FVector Lip = Wall->StandingBase(ClimbLedges::CornerStation) - FVector(ClimbLedges::Inset, 0., 0.);
	for (const int32 Hz : {60, 90, 120})
	{
		FRopeSpan Span;
		FVector Ends[] = {Lip + FVector(-38., 17., -105.), Lip + FVector(61., 17., 120.)};
		double At;
		if (!TestTrue(TEXT("Direct line cuts through the front of the shelf"), Wall->RopeIntrusion(Ends[0], Ends[1], At) > 5.)) return false;
		double Rebound = 0., Rubbing = 0., Drift = 0., Clipping = 0., Shift = 0.;
		TArray<FVector> Previous;
		for (int32 K = 0; K < 3 * Hz; ++K)
		{
			// Start across the lip, slide sideways, then hold still.
			const double T = FMath::Clamp(double(K) / Hz - 1., 0., 1.);
			Ends[1].Y = Lip.Y + 17. - 38. * FMath::SmoothStep(0., 1., T);
			Span.Simulate(Ends, 258., *Wall, 1. / Hz);
			for (int32 J = 1; J + 1 < Span.Nodes.Num(); ++J)
			{
				const auto& Node = Span.Nodes[J];
				if (!K) Rebound = FMath::Max(Rebound, -Node.Velocity.X);
				if (K >= Hz && K < 2 * Hz) Rubbing = FMath::Max(Rubbing, FMath::Abs(Node.Velocity.X));
				if (K > 2.8 * Hz)
				{
					Drift = FMath::Max(Drift, Node.Velocity.Size());
					if (Previous.IsValidIndex(J)) Shift = FMath::Max(Shift, FVector::Dist(Previous[J], Node.P));
				}
				Clipping = FMath::Max(Clipping, Wall->RopeIntrusion(Span.Nodes[J - 1].P, Node.P, At));
			}
			Clipping = FMath::Max(Clipping, Wall->RopeIntrusion(Span.Nodes.Last(1).P, Ends[1], At));
			Previous.Reset();
			for (const auto& Node : Span.Nodes) Previous.Add(Node.P);
		}
		AddInfo(FString::Printf(TEXT("Rope rubbing %d Hz: initial %.1f, sliding %.1f, resting %.1f cm/s, drift %.3f cm, overlap %.3f cm"),
			Hz, Rebound, Rubbing, Drift, Shift, Clipping));
		TestTrue(TEXT("Resolving rock penetration does not launch a span"), Rebound < 150.);
		TestTrue(TEXT("Sliding contact settles"), Rubbing < 90. && Drift < 25. && Shift < .1);
		TestTrue(TEXT("Rope clears the shelf"), Clipping < .1);
		TestTrue(TEXT("Both guides remain pinned"), Span.Nodes[0].P.Equals(Ends[0]) && Span.Nodes.Last().P.Equals(Ends[1]));
		const FVector Still = Span.Nodes.Last(1).P;
		Ends[1].Y += 7.;
		Span.Simulate(Ends, 258., *Wall, 1. / Hz);
		TestTrue(TEXT("The strand moves again when the upper end moves"),
			Span.SettledTime == 0. && FVector::Dist(Still, Span.Nodes.Last(1).P) > .3);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClimbRopeDynamicsTest, "TradDadVR.Climbing.Rope.Dynamics",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FClimbRopeDynamicsTest::RunTest(const FString& Parameters)
{
	auto* Wall = RopeWall();
	if (!TestNotNull(TEXT("In game wall"), Wall)) return false;
	FRopeSpan Span;
	const FVector Ends[] = {{-51., -40., 164.}, {-51., 40., 164.}};
	const FVector Bight[] = {Ends[0], {-95., 7., 132.}, Ends[1]};
	for (int32 I = 0; I < 60; ++I) Span.Simulate(Ends, 121., *Wall, 1. / 90.);
	auto Middle = [&]() { return Span.Nodes[Span.Nodes.Num() / 2].P; };
	TestTrue(TEXT("Free particles sag under gravity"), Middle().Z < 140.);
	for (int32 I = 0; I < 45; ++I) Span.Simulate(Bight, 135., *Wall, 1. / 90.);
	double Gap = 100.;
	Span.Nearest(Bight[1], Gap);
	TestTrue(TEXT("A sliding hand pins the bight"), Gap < .001);
	Span.Simulate(Ends, 135., *Wall, 1. / 90.);
	const FVector Released = Middle();
	for (int32 I = 0; I < 32; ++I) Span.Simulate(Ends, 135., *Wall, 1. / 90.);
	TestTrue(FString::Printf(TEXT("Release retains inertia and swings back, %.1f to %.1f"), Released.X, Middle().X),
		Released.X < -70. && Middle().X > Released.X + 8.);
	TestTrue(TEXT("Both ends stay pinned"), Span.Nodes[0].P.Equals(Ends[0]) && Span.Nodes.Last().P.Equals(Ends[1]));
	const FVector Short[] = {{-51., 0., 164.}, {-51., 7., 164.}, {-51., 14., 164.}};
	Span.Simulate(Short, 14., *Wall, 1.f / 60.f);
	if (!TestEqual(TEXT("Two short links"), Span.Nodes.Num(), 3)) return false;
	for (int32 I = 0; I < 3; ++I)
		TestTrue(TEXT("Consecutive single links pin every guide and clear old motion"),
			Span.Nodes[I].P.Equals(Short[I]) && Span.Nodes[I].Velocity.IsZero());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClimbRopeRipTest, "TradDadVR.Climbing.Rope.Rip",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FClimbRopeRipTest::RunTest(const FString& Parameters)
{
	using namespace Protection;
	using D = FClimbDifficulty;
	auto FitAt = [](double Score)
	{
		FFit Fit;
		Fit.bSeated = true;
		Fit.Size = Fit.Contact = Fit.Depth = 1.;
		Fit.Alignment = Score;
		return Fit;
	};
	for (auto Mode : {D::EMode::BoulderBro, D::EMode::SportClimber, D::EMode::TradDad})
	{
		const auto Rules = D::Preset(Mode);
		const double Low = Mode == D::EMode::BoulderBro ? 1. : Mode == D::EMode::SportClimber ? .50 : .33;
		const double Yellow = Mode == D::EMode::BoulderBro ? 1. : Mode == D::EMode::SportClimber ? .80 : .60;
		for (double S : {0., .15, .30, .44, .58, .85})
		{
			const double Expected = S == 0. ? Low : S == .15 ? .5 * (Low + Yellow) :
				S == .30 ? Yellow : S == .44 ? .5 * (Yellow + 1.) : 1.;
			TestTrue(TEXT("Interpolated hold chance matches weakest contact and preset"),
				FMath::IsNearlyEqual(FitAt(S).HoldChance(Rules), Expected, .000001));
		}
	}
	const auto* Wall = RopeWall();
	if (!TestNotNull(TEXT("In game wall"), Wall)) return false;
	for (bool bAddBackupLater : {false, true})
	for (int32 Failures = 0; Failures <= 3; ++Failures)
	{
		FRopeRig Rig(*Wall);
		auto& Rope = Rig.Rope;
		auto& Rack = Rig.Rack;
		Rack.Rules = D::Preset(D::EMode::Custom);
		Rack.Rules.Worst = Rack.Rules.Yellow = 0;
		if (bAddBackupLater) Rig.Lead(710., 85.);
		for (int32 I = 0; I < 3; ++I)
		{
			const int32 J = 15 - I;
			if (I > 0)
			{
				Rig.Place(J, 747.7 - 80. * I);
				Rope.Clips.Add(J);
				Rack.Pieces[J].bClipped = true;
			}
			Rack.Pieces[J].Fit = FitAt(I < Failures ? .14 : .58);
		}
		if (!bAddBackupLater) Rig.Lead(710., 85.);
		Rig.Update();
		TestTrue(TEXT("No duplicate slack after clipping a backup"), Rope.Spans[16].Rest < 95.);
		const double Start = Rig.Motion.Origin.Z, InitialLength = Rope.LeadLength;
		const double FirstZ = Rope.Anchor.Z;
		EClimbTransition Next = EClimbTransition::None;
		int32 Snaps = 0;
		double LastSnap = Start;
		for (int32 I = 0; I < 320 && Next == EClimbTransition::None; ++I)
		{
			Next = Rig.Update(true);
			for (const auto& Sound : Rack.Sounds)
			{
				if (Sound.Type != EGearSound::Rip) continue;
				TestTrue(TEXT("Slack is paid out before each separate failure"),
					Rig.Tie().Z < FirstZ && Rig.Motion.Origin.Z < LastSnap - 75.);
				LastSnap = Rig.Motion.Origin.Z;
				const auto& Loose = Rack.Pieces[15-Snaps];
				TestTrue(TEXT("A ripped copy stays on the lead without guiding or holding it"),
					Loose.Location == ELocation::OnRope && Loose.bClipped && !Loose.Fit.bSeated &&
					!Rope.Clips.Contains(15-Snaps) && Rope.Spans[16-Snaps].Nodes.IsEmpty());
				++Snaps;
			}
		}
		TestEqual(TEXT("One snap per failed placement"), Snaps, Failures);
		TestEqual(TEXT("The remaining rope is still threaded"), Rope.Clips.Num(), 3 - Failures);
		if (Failures < 3)
		{
			TestTrue(TEXT("Highest surviving backup catches without a restart"),
				Next == EClimbTransition::None && Rope.bHanging && Rope.AnchorClip == 15 - Failures);
			TestTrue(TEXT("Payout includes the spans between pulled placements"),
				Rope.LeadLength >= InitialLength + 75. * Failures);
			for (int32 I = 0; I < Failures; ++I)
			{
				const auto& Piece = Rack.Pieces[15-I];
				const auto Draw = Piece.Draw();
				TestTrue(TEXT("The rope-side basket stops at the knot and the hardware hangs below"),
					Piece.Location == ELocation::OnRope && Piece.bClipped && Piece.Speed == 0. &&
					FVector::Dist(Draw.Basket(), Rig.Tie()) < 8. && Piece.Head.GetLocation().Z < Rig.Tie().Z - 24.);
				TestTrue(TEXT("Each attached quickdraw remains connected to its original piece"),
					Draw.Top.Equals(Piece.Head.TransformPosition(FQuickdraw::Eye), .001));
			}
		}
		else
		{
			TestTrue(TEXT("Only actual ground contact aborts a fall"),
				Next == EClimbTransition::ReturnToBase && Rope.AnchorClip == INDEX_NONE &&
				Rig.Motion.Origin.Z == Wall->GroundHeight(Rig.Motion.Origin + Rig.Head));
			TestEqual(TEXT("Ripping does not reset impact height"), Rig.Motion.FallStartZ, Start);
		}
		Rack.Reset(false);
		TestTrue(TEXT("Ripped gear is usable next attempt"), Rack.Pieces[15].Location == ELocation::Rack);
	}

	// Change the threshold while the spring oscillates to catch per-frame
	// re-rolls deterministically. A fresh load must use the new threshold.
	FRopeRig Once(*Wall);
	Once.Lead(520., 130.);
	Once.Rack.Rules = D::Preset(D::EMode::Custom);
	Once.Rack.Rules.Worst = Once.Rack.Rules.Yellow = 100;
	Once.Rack.Pieces[15].Fit = FitAt(.2);
	for (int32 I = 0; I < 180 && !Once.Rope.bHanging; ++I) Once.Update(true);
	Once.Rack.Rules.Worst = Once.Rack.Rules.Yellow = 0;
	for (int32 I = 0; I < 90; ++I) Once.Update(true);
	TestTrue(TEXT("The same load cannot reroll on a bounce"), Once.Rope.bHanging && Once.Rope.AnchorClip == 15);
	Once.Rope.Unload();
	for (int32 I = 0; I < 100 && Once.Rope.AnchorClip != INDEX_NONE; ++I) Once.Update(true);
	TestTrue(TEXT("A later load tests the placement again"), Once.Rack.Pieces[15].Location == ELocation::OnRope);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClimbRopeRipRecoveryTest, "TradDadVR.Climbing.Rope.RipRecovery",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FClimbRopeRipRecoveryTest::RunTest(const FString& Parameters)
{
	using namespace Protection;
	const auto* Wall = RopeWall();
	if (!TestNotNull(TEXT("In game wall"), Wall)) return false;
	{
		FRack Rack{TestRackKit()};
		const FVector Lead[] = {{0., 0., 0.}, {0., 0., 70.}, {0., 60., 70.}};
		auto& First = Rack.Pieces[15];
		auto& Second = Rack.Pieces[3];
		First.PullFree(110.);
		Second.PullFree(125.);
		Rack.SlideOnRope(Lead, FQuat::Identity, .1f);
		TestTrue(TEXT("A sliding basket follows the bend and stays threaded across its opening"),
			First.Draw().Basket().Equals(FVector(0., First.FromKnot - 70., 70.), .001) &&
			FMath::Abs((First.Draw().Pin(1.) - First.Draw().Pin(-1.)).Y) > 1.69);
		for (int32 Frame = 0; Frame < 90; ++Frame) Rack.SlideOnRope(Lead, FQuat::Identity, 1.f / 90.f);
		TestTrue(TEXT("The two baskets stop in order beyond the knot"),
			First.FromKnot > 0. && Second.FromKnot > First.FromKnot + 2. && Second.FromKnot < 7.);
		const FVector Before = Second.Head.GetLocation();
		First = {};
		for (int32 Frame = 0; Frame < 90; ++Frame) Rack.SlideOnRope(Lead, FQuat::Identity, 1.f / 90.f);
		TestTrue(TEXT("Removing the first draw lets the other settle on the same side"),
			Second.Head.GetLocation().Z < Before.Z && FVector::Dist(Before, Second.Head.GetLocation()) < 3.);
	}
	for (int32 Hz : {45, 90, 120})
	{
		FRopeRig Rig(*Wall);
		Rig.Dt = 1.f / Hz;
		auto& Rack = Rig.Rack;
		auto& Rope = Rig.Rope;
		Rack.Rules = FClimbDifficulty::Preset(FClimbDifficulty::EMode::TradDad);
		Rack.Rules.Worst = Rack.Rules.Yellow = 0;
		Rack.Loadout.Remove(0); // room for a cross-body return
		Rig.Lead(710., 85.);
		for (int32 J : {3, 13})
		{
			Rig.Place(J, J == 3 ? 667.7 : 587.7);
			Rope.Clips.Add(J);
			Rack.Pieces[J].bClipped = true;
		}
		for (int32 J : {15, 3, 13})
		{
			auto& Fit = Rack.Pieces[J].Fit;
			Fit.bSeated = true;
			Fit.Size = Fit.Contact = Fit.Depth = 1.;
			Fit.Alignment = J == 13 ? 1. : .14;
		}
		Rig.Update();
		int32 Sliding = 0;
		double Last = UE_DOUBLE_BIG_NUMBER;
		for (int32 Frame = 0; Frame < 3 * Hz; ++Frame)
		{
			if (Rig.Update(true) != EClimbTransition::None)
				return TestTrue(TEXT("The third placement catches the fall"), false);
			const auto& Cam = Rack.Pieces[15];
			if (Cam.Location != ELocation::OnRope) continue;
			if (Cam.FromKnot > 8. && Cam.FromKnot < Last) ++Sliding;
			Last = Cam.FromKnot;
		}
		const auto& Nut = Rack.Pieces[3];
		const auto& Cam = Rack.Pieces[15];
		if (!TestTrue(TEXT("The cam visibly travels down the lead before settling"), Sliding > Hz / 6 &&
			Cam.Location == ELocation::OnRope && Cam.bClipped && Nut.Location == ELocation::OnRope && Nut.bClipped &&
			FVector::Dist(Cam.Head.GetLocation(), Nut.Head.GetLocation()) > 7.)) return false;
		TestTrue(TEXT("Only the backup carries the climber"), Rope.bHanging && Rope.AnchorClip == 13 &&
			Rope.Clips.Num() == 1 && Rope.Clips[0] == 13);
		const double Paid = Rope.LeadLength;
		Rack.Reset(true, true);
		Rig.Motion.BodyRotation = FRotator(0., 48., 0.).Quaternion();
		for (int32 Frame = 0; Frame < Hz; ++Frame) Rig.Update();
		for (int32 J : {3, 15})
		{
			const auto& Piece = Rack.Pieces[J];
			TestTrue(TEXT("The same pieces follow the moving tie-in after a catch"),
				Piece.Location == ELocation::OnRope && FVector::Dist(Piece.Draw().Basket(), Rig.Tie()) < 7.);
		}
		Rig.Grip(0, Rig.Tie());
		Rig.Update(true);
		TestTrue(TEXT("The knot still supplies rope with two pieces hanging from it"),
			Rope.Hands[0].IsHolding() && !Rack.Hands[0].IsCarrying());
		Rig.Grip(0, Rig.Tie(), 0.f);
		Rig.Update(true);
		for (int32 I : {0, 1})
		{
			const int32 J = I ? 15 : 3;
			const auto& Piece = Rack.Pieces[J];
			const FVector Target = I ? Piece.Head.GetLocation() : Piece.Draw().UpperEye();
			Rig.Grip(I, Target, 0.f, 1.f);
			Rig.Update(true);
			TestTrue(TEXT("The trigger alone leaves the piece clipped"), Piece.bClipped && Rack.Hands[I].Near == J);
			Rig.Grip(I, Target);
			Rig.Update(true);
			if (!TestTrue(TEXT("Grip unclips the selected copy and leaves the lead alone"),
				Rack.Hands[I].Held == J && Piece.Hand == I && Piece.Location == ELocation::InHand &&
				!Piece.bClipped && !Rope.Hands[I].IsHolding() && Rope.AnchorClip == 13)) return false;
			const int32 Before = Rack.OnLoop(I);
			auto AtHip = [&]() { return Rig.Motion.Origin + Rig.Head +
				Rig.Motion.BodyRotation.RotateVector(FRack::LoopPoint(I, Before, .5)); };
			Rig.Grip(I, AtHip());
			Rig.Update(true);
			Rig.Grip(I, AtHip(), 0.f);
			Rig.Update(true);
			TestTrue(TEXT("Re-rack the recovered copy while hanging in Trad Dad"),
				Piece.Location == ELocation::Rack && !Rack.Hands[I].IsCarrying() &&
				Rack.OnLoop(I) == Before + 1 && Rack.Loadout[J].Side == I && Rack.Loadout[J].Size == J);
		}
		TestTrue(TEXT("Recovery never pays out extra slack or unloads the backup"), Rope.bHanging &&
			Rope.Clips.Num() == 1 && Rope.AnchorClip == 13 && FMath::IsNearlyEqual(Paid, Rope.LeadLength, .01));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClimbRopeFallTest, "TradDadVR.Climbing.Rope.Arrest",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FClimbRopeFallTest::RunTest(const FString& Parameters)
{
	auto* Wall = RopeWall();
	if (!TestNotNull(TEXT("In game wall"), Wall)) return false;
	double PreviousDepth = 0.;
	for (double Hz : {45., 90., 120.})
	{
		FRopeRig Rig(*Wall);
		Rig.Dt = 1.f / Hz;
		Rig.Lead(520., 150.);
		auto& Rope = Rig.Rope;
		const double Paid = Rope.LeadLength;
		const FVector Top = Rope.Anchor;
		double Fastest = 0., Deepest = 0., LargestStep = 0.;
		bool bCaught = false, bPassed = false;
		for (int32 J = 0; J < 4 * Hz; ++J)
		{
			const double Before = Rig.Tie().Z;
			if (Rig.Update(true) != EClimbTransition::None)
				return TestTrue(TEXT("Protected fall never starts a fade"), false);
			Deepest = FMath::Max(Deepest, Top.Z - Rig.Tie().Z);
			LargestStep = FMath::Max(LargestStep, FMath::Abs(Before - Rig.Tie().Z));
			Fastest = FMath::Max(Fastest, Rig.Motion.FallSpeed);
			bPassed |= Rig.Motion.IsFalling() && Rig.Tie().Z < Top.Z - 100.;
			bCaught |= Rope.bHanging && !Rig.Motion.IsFalling();
		}
		const double Depth = Top.Z - Rig.Tie().Z;
		TestTrue(TEXT("Free fall continues past the highest basket"), bPassed && Fastest > 620.);
		TestTrue(TEXT("Catch preserves the length already paid out"), bCaught && FMath::IsNearlyEqual(Paid, Rope.LeadLength, .01));
		TestFalse(TEXT("Hanging on the rope does not enable walking"), Rig.Motion.CanWalk());
		TestTrue(FString::Printf(TEXT("Catch depth %.1f, max %.1f, speed %.1f"), Depth, Deepest, Rope.Velocity.Size()),
			Depth >= 145. && Depth < 180. && Deepest > Depth + 5. && Deepest < 220. && Rope.Velocity.Size() < 5.);
		TestTrue(TEXT("No single frame warps the view to the draw"), LargestStep < 900. / Hz);
		if (PreviousDepth) TestTrue(TEXT("Similar settled length across frame rates"), FMath::Abs(PreviousDepth - Depth) < 2.);
		PreviousDepth = Depth;

		// Moving a loaded hand down takes in rope. A rebase must not hoist.
		const FVector Middle = Rope.Spans[0].Nodes[Rope.Spans[0].Nodes.Num() / 2].P;
		const FVector Start = Middle - Rig.Motion.Origin;
		Rig.Grip(0, Middle);
		Rig.Update(true);
		if (!TestTrue(TEXT("Grab after catch"), Rope.Hands[0].IsHolding())) return false;
		Rig.Motion.bRebaseGrips = true;
		Rig.Grip(0, Rig.Motion.Origin + Start - FVector(0., 0., 12.));
		Rig.Update(true);
		TestTrue(TEXT("Recenter does not pull"), FMath::IsNearlyEqual(Paid, Rope.LeadLength, .01));
		for (int32 J = 1; J <= 45; ++J)
		{
			Rig.Grip(0, Rig.Motion.Origin + Start - FVector(0., 0., 12. + J));
			Rig.Update(true);
		}
		Rig.Grip(0, Rig.Tie(), 0.f);
		for (int32 J = 0; J < 2 * Hz; ++J) Rig.Update(true);
		TestTrue(TEXT("A downward stroke raises the harness and persists after release"),
			Rig.Tie().Z > Top.Z - Depth + 38. && Rope.bHanging && !Rope.Hands[0].IsHolding());

		// A trigger pull cannot take weight off the rope. Reach into the
		// crack and use the grip for a hand or fist jam on the same pitch.
		const auto& Hold = Rig.Motion.Hands[1];
		const auto& Crack = FClimbCrack::Nearest(0., Wall->GetClimbLevel());
		for (int32 J = 0; J <= 22 && !Hold.IsHolding(); ++J)
		{
			const double Z = Rig.Motion.Origin.Z + 160. + J;
			const FVector Palm = Crack.Point(Z) + FVector(5., 0., 0.);
			const FVector2D Edges = Crack.Section(Palm.X - 3.5, Z);
			const bool bFist = Edges.Y - Edges.X >= FClimbContact::FistWidthCm;
			const FRotator Pose = bFist ? FRotator(70., 0., 0.) : FRotator(19., 0., 90.);
			Rig.Input[1] = {Palm - Rig.Motion.Origin, 0.f, true, Pose.Quaternion(), {}, 1.f};
			Rig.Update(true);
			TestTrue(TEXT("Trigger alone leaves the climber hanging"), !Hold.IsHolding() && Rope.bHanging);
			Rig.Input[1] = {Palm - Rig.Motion.Origin, 1.f, true, Pose.Quaternion()};
			Rig.Update(true);
		}
		TestTrue(TEXT("A real jam is available from the hanging stance"), Hold.IsHandOrFistJam());
		const double HangingZ = Rig.Motion.Origin.Z;
		Rig.Input[1].Palm.Z -= 12.;
		Rig.Update(true);
		TestTrue(TEXT("Rock support takes over and climbs from the hanging position"),
			!Rope.bLoaded && Hold.IsHolding() && Rig.Motion.Origin.Z >= HangingZ + 11.);
	}
	FRopeRig Slack(*Wall);
	Slack.Lead(520., 150.);
	Slack.Rope.LeadLength += 65.;
	Slack.Motion.UnheldTime = .32f;
	for (int32 J = 0; J < 360; ++J) Slack.Update(true);
	TestTrue(TEXT("A loop paid out before a fall adds to the arrest distance"),
		Slack.Rope.bHanging && Slack.Rope.Anchor.Z - Slack.Tie().Z > PreviousDepth + 55.);
	FRopeRig Shelf(*Wall);
	Shelf.Lead(1120., 120.);
	Shelf.Motion.Origin.X = Wall->StandingBase(0).X;
	Shelf.Motion.Origin.Y = Wall->StandingBase(0).Y;
	Shelf.Rope.LeadLength = 400.;
	Shelf.Motion.UnheldTime = .32f;
	EClimbTransition Landing = EClimbTransition::None;
	for (int32 I = 0; I < 200 && Landing == EClimbTransition::None; ++I) Landing = Shelf.Update(true);
	TestTrue(TEXT("A ledge still interrupts a protected fall"), Landing == EClimbTransition::Stand);
	FRopeRig Low(*Wall);
	Low.Lead(175., 130.);
	EClimbTransition Next = EClimbTransition::None;
	for (int32 I = 0; I < 200 && Next == EClimbTransition::None; ++I) Next = Low.Update(true);
	TestTrue(TEXT("Ground still intercepts a fall before the rope runs out"), Next == EClimbTransition::ReturnToBase);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClimbTopRopeTest, "TradDadVR.Climbing.Rope.TopRope",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FClimbTopRopeTest::RunTest(const FString& Parameters)
{
	auto* Wall = RopeWall();
	if (!TestNotNull(TEXT("In game wall"), Wall)) return false;
	const auto Previous = Wall->GetClimbLevel();
	auto* Probe = Wall->GetWorld()->SpawnActor<AActor>();
	ON_SCOPE_EXIT { Probe->Destroy(); Wall->SetClimbLevel(Previous); };
	auto* Root = NewObject<USceneComponent>(Probe);
	Probe->SetRootComponent(Root);
	Root->RegisterComponent();
	Wall->SetClimbLevel(EClimbLevel::BirchTutorial);
	for (int32 J : {0, 1})
	{
		const int32 Hz = J ? 90 : 45;
		FRopeRig Rig(*Wall);
		// Match the empty training harness. The regular lead test kit
		// has a carabiner in the device's right-hip pickup zone.
		Rig.Rack.Loadout = {};
		Rig.Dt = 1.f / Hz;
		auto& M = Rig.Motion;
		auto& Rope = Rig.Rope;
		if (!J)
		{
			auto* Sheath = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_Rope.M_Rope"));
			Rope.Initialize(Probe, LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_Protection.M_Protection")),
				Sheath, LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_Belay.M_Belay")));
			Rope.Mat.Initialize(Probe, LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_Camper.M_Camper")), Sheath);
			Rope.Mat.Metres = 20;
		}
		Rope.Untie();
		Rig.Grip(0, Rig.Tie());
		Rig.Update();
		TestTrue(TEXT("No invisible strand at the camper"), Rope.IsUntied() && Rope.Spans.IsEmpty() &&
			!Rope.Hands[0].IsHolding() && !Rope.StartTopRope(*Wall, INDEX_NONE));
		if (!TestTrue(TEXT("Rig from a real master"), Rope.StartTopRope(*Wall, J))) return false;
		const auto& Start = Wall->RouteStarts()[J];
		M.Origin = Start.Feet;
		M.GroundZ = M.Origin.Z;
		Rig.Grip(0, Rig.Tie(), 0.f);
		Rig.Update();
		const FVector Master = Wall->FinishClips()[J];
		if (!TestTrue(TEXT("Single continuous rope from harness through master to mat below"),
			Rope.Spans.Num() == 2 && Rope.Spans[0].Nodes[0].P.Equals(Rig.Tie(), .01) &&
			Rope.Spans[0].Nodes.Last().P.Equals(Master, .01) &&
			FVector::Dist(Rope.Spans[1].Nodes[0].P, Master) < 1. &&
			FVector::Dist2D(Rope.Spans[1].Nodes.Last().P, Start.Feed) < .01 &&
			FMath::Abs(Rope.GroundFeed.Y - Master.Y) < 1. && Rope.Clips.IsEmpty() && Rope.FinishIndex == INDEX_NONE))
			return false;
		double Clearance = UE_DOUBLE_BIG_NUMBER;
		for (double Height : {135., 163., 193.})
			Rope.Spans[1].Nearest(Start.Feet + FVector(0., 0., Height), Clearance);
		TestTrue(FString::Printf(TEXT("Route %d return strand clears the headset by %.1f cm"), J, Clearance),
			Clearance > 32.);
		if (!J) TestTrue(TEXT("Tied in with a rope mat"), Rope.Knot.Mesh->IsVisible() &&
			Rope.Line.Mesh->IsVisible() && Rope.Mat.Cloth.Mesh->IsVisible());
		Rig.Grip(0, Rig.Tie());
		Rig.Grip(1, M.Origin + Rig.Head + FRappelDevice::Hip);
		Rig.Update();
		TestTrue(TEXT("Climbing hands are free and the device stays stowed below the summit"),
			!Rope.Hands[0].IsHolding() && Rope.Device.Hand == INDEX_NONE);
		Rig.Grip(0, Rig.Tie(), 0.f);
		Rig.Grip(1, Rig.Tie(), 0.f);
		const double Length = Rope.LeadLength;
		M.Origin.Z += 245.;
		M.Fear = M.Panic = 1.f;
		Rig.Update(true);
		TestTrue(TEXT("A fast rise takes slack in immediately without exposure"),
			Length > Rope.LeadLength + 150. && M.Fear == 0.f && M.Panic == 0.f);
		const double TakenIn = Rope.LeadLength;
		const double High = M.Origin.Z;
		double Low = High;
		for (int32 Frame = 0; Frame < 2 * Hz; ++Frame)
		{
			if (Rig.Update(true) != EClimbTransition::None) return TestTrue(TEXT("No fall reset"), false);
			Low = FMath::Min(Low, M.Origin.Z);
		}
		TestTrue(FString::Printf(TEXT("Catch at %d Hz, %.1f cm of stretch"), Hz, High - Low),
			Rope.bHanging && High - Low > 2. && High - Low < 25. && FMath::Abs(Rope.Velocity.Z) < 1. &&
			FMath::IsNearlyEqual(Rope.LeadLength, TakenIn, .01));
		M.Origin.X -= 55.;
		for (int32 Frame = 0; Frame < 2 * Hz; ++Frame) Rig.Update(true);
		TestTrue(TEXT("An outward push still leaves the wall within reach"),
			Wall->FaceDepth(M.Origin + Rig.Head) - M.Origin.X - Rig.Head.X < 52. &&
			High - M.Origin.Z < 25.);
		Rope.Unload();
		M.Origin = Start.Feet + FVector(0., 0., 2.);
		for (int32 Frame = 0; Frame < Hz; ++Frame) Rig.Update(true);
		TestTrue(TEXT("Low slips keep the player tied in at the base"), M.CanWalk() && Rope.IsTopRope() && !Rope.bLoaded);
		const auto& Line = ClimbRoutes::For(Wall->GetClimbLevel())[J];
		const FVector Rim = Wall->RimAt(Line.Point(Line.Height()).Y);
		M.Landing = Rim + FVector(110., 0., 0.);
		M.Place(true);
		Rig.Update(true);
		if (J)
		{
			// Start at the edge, clear of the slot behind the landing.
			M.Origin = Rim + FVector(8., 0., 0.);
			M.Walk(*Wall, Rig.Head, FVector(-23., 0., 0.));
			Rig.Update(true);
			TestTrue(FString::Printf(TEXT("Catch before mounting at %.1f past rim"), Rim.X - M.Origin.X),
				Rope.bHanging && !M.bOnTop);
		}
		Rig.Grip(J, M.Origin + Rig.Head + FRappelDevice::Hip);
		Rig.Update(true);
		if (!TestEqual(TEXT("Grip picks up the hip device"), Rope.Device.Hand, J)) return false;
		Rig.Grip(J, M.Origin + Rig.Head + FRappelDevice::Loop, 0.f);
		Rig.Update(true);
		if (!TestTrue(TEXT("Either hand can mount after topping out"), Rope.Device.bMounted)) return false;
		Rig.Update(true);
		Rig.RightStickY = -1.f;
		for (int32 Frame = 0; Frame < 4 * Hz && M.Origin.Z > Rim.Z - 125.; ++Frame) Rig.Update(true);
		if (!TestTrue(TEXT("The rappel clears the cap and descends"), !M.bOnTop && M.Origin.Z < Rim.Z - 100.)) return false;
		Rig.RightStickY = 0.f;
		const double Brake = M.Origin.Z;
		for (int32 Frame = 0; Frame < Hz; ++Frame) Rig.Update(true);
		TestTrue(TEXT("Centring brakes on the face"), Rope.Device.Speed == 0. && FMath::Abs(Brake - M.Origin.Z) < 35.);
		Rig.RightStickY = -1.f;
		for (int32 Frame = 0; Frame < 4 * Hz && Rope.IsTopRope(); ++Frame)
			if (Rig.Update(true) != EClimbTransition::None) return TestTrue(TEXT("No fall transition on descent"), false);
		TestTrue(FString::Printf(TEXT("Landing %d Hz, walk %d untied %d hang %d mounted %d spans %d z %.3f floor %.3f"),
			Hz, M.CanWalk(), Rope.IsUntied(), Rope.bHanging, Rope.Device.bMounted, Rope.Spans.Num(), M.Origin.Z,
			Wall->GroundHeight(M.Origin)), M.CanWalk() && Rope.IsUntied() &&
			!Rope.bHanging && !Rope.Device.bMounted && Rope.Spans.IsEmpty() && M.Origin.Z == Wall->GroundHeight(M.Origin));
		if (!J) TestTrue(TEXT("Only the stowed device remains"), !Rope.Line.Mesh->IsVisible() &&
			!Rope.Knot.Mesh->IsVisible() && !Rope.Mat.Cloth.Mesh->IsVisible() && Rope.Tube.Mesh->IsVisible());
		Rope.Reset(false);
		Rig.Update();
		TestTrue(TEXT("Reset restores lead mode"), !Rope.IsTopRope() && !Rope.IsUntied() && !Rope.Spans.IsEmpty());
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClimbRappelTest, "TradDadVR.Climbing.Rope.Rappel",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FClimbRappelTest::RunTest(const FString& Parameters)
{
	FRappelDevice Brake;
	Brake.bMounted = true;
	const struct { float Axis; double Expected; } Rates[] =
		{{0.f, 0.}, {-.15f, 0.}, {-.37f, 67.5}, {-.58f, 135.}, {-.79f, 202.5}, {-1.f, 270.}};
	for (const auto& [Axis, Expected] : Rates)
	{
		Brake.Drive(Axis, true);
		for (int32 J = 0; J < 90; ++J) Brake.Payout(1. / 90.);
		TestTrue(FString::Printf(TEXT("Stick %.2f feeds %.1f cm/s"), Axis, Expected),
			FMath::IsNearlyEqual(Brake.Speed, Expected, .001));
	}
	Brake.Drive(0.f, true);
	double Coast = 0.;
	for (int32 J = 0; J < 90; ++J) Coast += Brake.Payout(1. / 90.);
	TestTrue(TEXT("Centering at top speed brakes within 12 cm of payout"), Brake.Speed == 0. && Coast < 12.);

	auto* Wall = RopeWall();
	if (!TestNotNull(TEXT("In game wall"), Wall)) return false;
	AActor* Probe = Wall->GetWorld()->SpawnActor<AActor>();
	if (!TestNotNull(TEXT("Rope mesh owner"), Probe)) return false;
	ON_SCOPE_EXIT { Probe->Destroy(); };
	auto* Root = NewObject<USceneComponent>(Probe);
	Probe->SetRootComponent(Root);
	Root->RegisterComponent();
	auto* Metal = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_Protection.M_Protection"));
	auto* Sheath = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_Rope.M_Rope"));
	auto* Bolt = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_Belay.M_Belay"));
	FRopeRig Rig(*Wall);
	auto& Rope = Rig.Rope;
	Rope.Initialize(Probe, Metal, Sheath, Bolt);
	auto& Device = Rope.Device;
	auto Reach = [&](int32 I, FVector Offset, float Squeeze, float Trigger = 0.f)
	{
		Rig.Grip(I, Rig.Motion.Origin + Rig.Head + Offset, Squeeze, Trigger);
		return Rig.Update(true);
	};
	const FVector Rear = FRappelDevice::Rear;
	const FVector Front = FRappelDevice::Front;
	const FVector Loop = FRappelDevice::Loop;
	Reach(1, Rear, 1.f);
	TestTrue(TEXT("Right grip takes the device from behind the harness"),
		Device.Hand == 1 && Rig.Input[1].bUsingGear && Rig.Input[1].Squeeze == 0.f);
	Reach(1, {33., 3., -65.}, 0.f);
	TestTrue(TEXT("Releasing away from the loop stows the device"), !Device.bMounted && Device.Hand == INDEX_NONE);
	TestTrue(TEXT("Failed threading makes no clip sound"), Rig.Rack.Sounds.IsEmpty());

	// The webbing accepts the locker even before protection is placed.
	Reach(1, Rear, 1.f);
	Reach(1, Loop, 0.f);
	TestTrue(TEXT("The brake replaces the figure eight without requiring a strand hit"),
		Device.bMounted && !Rope.Knot.Mesh->IsVisible() && Rope.Line.Mesh->IsVisible());
	const FVector Seat = Rope.Tube.Mesh->GetComponentTransform().TransformPosition(FRappelDevice::Basket);
	TestTrue(TEXT("The lower bar passes inside the upright harness loop"),
		Seat.Equals(Rig.Motion.Origin + Rig.Head + FVector(8., 0., -56.6), .01));
	Reach(1, Front, 1.f);
	Reach(1, Front + FVector(0., 25., 0.), 1.f);
	Reach(1, Front, 0.f);
	TestTrue(TEXT("Stowing re-ties the figure eight"), !Device.bMounted && Rope.Knot.Mesh->IsVisible());

	Rig.Lead(655., -85.);
	for (int32 J = 0; J < 180; ++J) Rig.Update(true);
	const bool bHanging = Rope.bHanging;
	Reach(0, Rear, 1.f);
	Reach(0, Loop, 1.f);
	TestTrue(TEXT("The mounting preview snaps to the front"), bHanging && Device.bReady &&
		Rope.Tube.Mesh->GetComponentLocation().Equals(Rig.Motion.Origin + Rig.Head + Front, .001));
	Rig.RightStickY = -1.f;
	Reach(0, Loop, 0.f);
	if (!TestTrue(TEXT("Release threads the device"), Device.bMounted && Device.Hand == INDEX_NONE)) return false;
	TestTrue(TEXT("Threading the rappel device produces one gate snap"),
		Rig.Rack.Sounds.Num() == 1 && Rig.Rack.Sounds[0].Type == Protection::EGearSound::Clip);
	TestTrue(TEXT("The visible lead exits the forward aperture"), Rope.Spans[0].Nodes[0].P.Equals(
		Rope.Tube.Mesh->GetComponentTransform().TransformPosition(FRappelDevice::Outlet), .001));
	for (int32 J = 0; J < 30; ++J) Rig.Update(true);
	TestEqual(TEXT("An already deflected stick cannot lower the climber"), Device.Speed, 0.);
	Rig.RightStickY = 0.f;
	Reach(1, Front, 1.f, 1.f);
	TestEqual(TEXT("The old trigger input no longer pays out rope"), Device.Feed, 0.);
	Reach(1, Front, 0.f);
	const double Start = Rig.Motion.Origin.Z;
	Rig.RightStickY = -.58f;
	for (int32 J = 0; J < 90; ++J) Rig.Update(true);
	const double Half = Rig.Motion.Origin.Z;
	const FVector Eyes = Rig.Motion.Origin + Rig.Head;
	const double Gap = Wall->RockFront(Rope.LeadStart(Eyes, Rig.Motion.BodyRotation)) - Eyes.X;
	TestTrue(FString::Printf(TEXT("Legs keep the climber %.1f cm off the face"), Gap), Gap > 82. && Gap < 118.);
	Rig.RightStickY = -1.f;
	for (int32 J = 0; J < 90; ++J) Rig.Update(true);
	const double Full = Rig.Motion.Origin.Z;
	TestFalse(TEXT("The sticks cannot take over walking during a rappel"), Rig.Motion.CanWalk());
	TestTrue(FString::Printf(TEXT("Analog descent %.1f then %.1f cm"), Start - Half, Half - Full),
		Start - Half > 75. && Start - Half < 150. && Half - Full > 195. && Half - Full < 285.);
	Rig.Input[1] = {};
	for (int32 J = 0; J < 90; ++J) Rig.Update(true);
	const double Braked = Rig.Motion.Origin.Z;
	Reach(1, Front, 0.f);
	for (int32 J = 0; J < 90; ++J) Rig.Update(true);
	TestTrue(TEXT("Tracking loss stops payout until the stick is centred"),
		Device.bMounted && Device.Speed == 0. && Full - Braked < 32. &&
		FMath::Abs(Rig.Motion.Origin.Z - Braked) < 1.);
	Rig.RightStickY = 0.f;
	Rig.Update(true);
	const auto& Nodes = Rope.Spans[0].Nodes;
	const FVector High = Nodes[Nodes.Num() / 4].P - Rig.Motion.Origin;
	for (int32 J = 0; J <= 38; ++J)
	{
		Rig.RightStickY = -1.f;
		Rig.Grip(0, Rig.Motion.Origin + High - FVector(0., 0., J));
		Rig.Update(true);
	}
	TestTrue(TEXT("Pulling the threaded strand climbs against a deflected stick"),
		Rope.Hands[0].IsHolding() && Device.Feed == 0. && Rig.Motion.Origin.Z > Braked + 21.);
	Rig.RightStickY = 0.f;
	Reach(0, Front, 0.f);
	Reach(1, Front, 1.f);
	Reach(1, Front + FVector(0., 25., 0.), 1.f);
	TestTrue(TEXT("A separate sideways grip stows it without dropping the climber"),
		!Device.bMounted && Device.Hand == INDEX_NONE && Rope.bHanging);
	Reach(1, Front, 0.f);
	Reach(1, Rear, 1.f);
	Reach(1, Loop, 0.f);
	Rig.Update(true);
	Rig.RightStickY = -1.f;
	const auto Overhead = Rig.Rack.Pieces[15];
	Rig.Rack.Pieces[2].KnockLoose();
	EClimbTransition Landing = EClimbTransition::None;
	for (int32 J = 0; J < 450 && Landing == EClimbTransition::None && Rig.Motion.Origin.Z > .01; ++J)
		Landing = Rig.Update(true);
	TestTrue(TEXT("A controlled landing recovers the rope without a fall reset"),
		Rig.Motion.Origin.Z <= .01 && Landing == EClimbTransition::None &&
		!Device.bMounted && !Rope.bLoaded && !Rig.Motion.IsFalling() && Rope.Clips.IsEmpty() &&
		Rope.AnchorClip == INDEX_NONE && Rope.Belay == INDEX_NONE && !Rope.bRappelLanded);
	TestTrue(TEXT("Both placed and lost copies are back on the harness"),
		Rig.Rack.Pieces[2].Location == Protection::ELocation::Rack &&
		Rig.Rack.Pieces[15].Location == Protection::ELocation::Rack && !Rig.Rack.Pieces[15].bClipped);
	TestTrue(TEXT("Walking resumes after touching down"), Rig.Motion.CanWalk());
	// Set up a fresh overhead line for the separate ground-hauling test.
	Rig.Rack.Pieces[15] = Overhead;
	Rope.Clips.Add(15);
	for (int32 J = 0; J < 30; ++J) Rig.Update(true);
	const auto& Lead = Rope.Spans[0].Nodes;
	const FVector ReachUp = Lead[Lead.Num() / 12].P - Rig.Motion.Origin;
	for (int32 J = 0; J <= 48; ++J)
	{
		Rig.Grip(0, Rig.Motion.Origin + ReachUp - FVector(0., 0., J));
		if (!TestTrue(TEXT("A pull at the base cannot trigger a fall reset"),
			Rig.Update(true) == EClimbTransition::None)) return false;
	}
	TestTrue(FString::Printf(TEXT("Pulling the overhead strand lifts %.1f cm after touchdown"), Rig.Motion.Origin.Z),
		Rope.bHanging && Rig.Motion.Origin.Z > 20. && !Rig.Motion.CanWalk());

	// Lower directly off the outgoing belay. The player should never have
	// to fall, or lean in room space, to get over the edge of a stance.
	FRopeRig Shelf(*Wall);
	Shelf.StandAt(0);
	if (!TestTrue(TEXT("Outgoing draw on the first stance"), Shelf.Rope.StartPitch(*Wall, 0))) return false;
	const FVector Base = Shelf.Motion.Origin;
	Shelf.Grip(1, Base + Shelf.Head + Rear);
	Shelf.Update(true);
	Shelf.Grip(1, Base + Shelf.Head + Loop, 0.f);
	Shelf.Update(true);
	Shelf.Update(true);
	Shelf.RightStickY = -1.f;
	for (int32 J = 0; J < 24; ++J) Shelf.Update(true);
	Shelf.RightStickY = 0.f;
	for (int32 J = 0; J < 30; ++J) Shelf.Update(true);
	TestTrue(TEXT("Centering partway across the stance stops on the ledge"),
		Shelf.Motion.bOnLedge && Shelf.Motion.Origin.X < Base.X - 10. && Shelf.Motion.Origin.Z == Base.Z);
	Shelf.RightStickY = -1.f;
	bool bFell = false;
	for (int32 J = 0; J < 200; ++J)
	{
		bFell |= Shelf.Update(true) != EClimbTransition::None || Shelf.Motion.IsFalling();
	}
	Shelf.RightStickY = 0.f;
	for (int32 J = 0; J < 90; ++J) Shelf.Update(true);
	const double Stop = Shelf.Motion.Origin.Z;
	for (int32 J = 0; J < 90; ++J) Shelf.Update(true);
	TestTrue(FString::Printf(TEXT("A belay rappel clears the ledge, descends %.1f cm and brakes"), Base.Z - Stop),
		!bFell && Shelf.Rope.bHanging && Shelf.Rope.OnBelayDraw() && Stop < Base.Z - 100. &&
		FMath::Abs(Shelf.Motion.Origin.Z - Stop) < 2.);
	const FVector ShelfEye = Shelf.Motion.Origin + Shelf.Head;
	const double ShelfGap = Wall->RockFront(Shelf.Rope.LeadStart(ShelfEye, Shelf.Motion.BodyRotation)) - ShelfEye.X;
	TestTrue(FString::Printf(TEXT("Legs extend below a station, gap %.1f cm"), ShelfGap),
		ShelfGap > 82. && ShelfGap < 118.);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClimbRappelRoofTest, "TradDadVR.Climbing.Rope.RappelRoof",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FClimbRappelRoofTest::RunTest(const FString& Parameters)
{
	auto* Wall = RopeWall();
	if (!TestNotNull(TEXT("In game wall"), Wall)) return false;
	const EClimbLevel Original = Wall->GetClimbLevel();
	ON_SCOPE_EXIT { Wall->SetClimbLevel(Original); };
	Wall->SetClimbLevel(EClimbLevel::ElCapitan);
	const auto& Roof = ElCap::GreatRoof;
	Wall->UpdateDetail(Roof.Z);
	const double Y = .5 * (Roof.FromY + Roof.ToY);
	FRopeRig Rig(*Wall);
	auto& Rope = Rig.Rope;
	Rope.bLoaded = Rope.bHanging = Rope.Device.bMounted = true;
	Rope.Anchor = {0., Y, Roof.Z + 480.};
	Rope.Anchor.X = Wall->RockFront(Rope.Anchor) - 7.;
	Rig.Motion.BodyRotation = FRotator(0., 25., 0.).Quaternion();
	auto Outlet = [&]() { return Rope.LeadStart(Rig.Motion.Origin + Rig.Head, Rig.Motion.BodyRotation); };
	const FVector Start(0., Y, Roof.Z + 158.);
	Rig.Motion.Origin = Start - Outlet() + FVector(Wall->RockFront(Start) - 23., 0., 0.);
	// The panel above the head can project farther than the rock at
	// harness height. Start with both the ATC and eyes in clear air.
	const FVector Eye = Rig.Motion.Origin + Rig.Head;
	Rig.Motion.Origin.X -= FMath::Max(0., Eye.X + 24. - Wall->RockFront(Eye));
	Rope.LeadLength = FVector::Dist(Rope.Anchor, Outlet());
	double MaxShift = 0.;
	FVector AtShift = Start;
	auto Run = [&](float Axis, int32 Frames)
	{
		Rope.Device.Drive(Axis, true);
		for (int32 J = 0; J < Frames; ++J)
		{
			const FVector Before = Outlet();
			Rope.Advance(Rig.Motion, *Wall, Rig.Input, Rig.Head, Rig.Dt);
			if (FMath::Abs(Outlet().X - Before.X) > MaxShift)
			{
				MaxShift = FMath::Abs(Outlet().X - Before.X);
				AtShift = Before;
			}
		}
	};
	Run(0.f, 90);
	const double Gap = Wall->RockFront(Outlet()) - Outlet().X;
	TestTrue(FString::Printf(TEXT("Brace above the roof with %.1f cm of reach"), Gap),
		Gap > 78. && Gap < 96. && FMath::Abs(Outlet().Z - Start.Z) < 12.);
	const double Locked = Outlet().Z;
	Rig.Motion.BodyRotation = FRotator(0., -25., 0.).Quaternion();
	Run(0.f, 90);
	TestTrue(TEXT("Turning on the brake preserves height"), FMath::Abs(Outlet().Z - Locked) < 1.);
	Run(-1.f, 135);
	Run(0.f, 150);
	const FVector Below = Outlet();
	double T;
	const double Push = Wall->RopeIntrusion(Rope.Anchor, FVector(Rope.Anchor.X, Y, Below.Z), T);
	const double Plumb = Rope.Anchor.X - Push;
	TestTrue(TEXT("A projecting lip separates the basket and unsupported drop"),
		Below.Z < Roof.Z && Push > 20. && Wall->RockFront(Below) - Plumb > 110.);
	TestTrue(FString::Printf(TEXT("Hang below the lip at X %.1f, outlet %.1f, largest frame shift %.2f cm at %s"),
		Plumb, Below.X, MaxShift, *AtShift.ToString()), FMath::Abs(Below.X - Plumb) < 3. &&
		FMath::Abs(Below.Y - Y) < 1. && MaxShift < 2.);
	Run(0.f, 90);
	TestTrue(TEXT("No creep after braking in free space"), Below.Equals(Outlet(), .5));

	// Route the actual grippable strand to the same basket. A vertical
	// harness position alone would still allow the mesh to cut the lip.
	auto& Piece = Rig.Rack.Pieces[15];
	Piece.Seat();
	Piece.bClipped = true;
	Piece.Head.AddToTranslation(Rope.Anchor - Piece.Draw().Pin(1.));
	Rope.AnchorClip = 15;
	Rope.Clips.Add(15);
	Rope.Update(Rig.Motion, Rig.Rack, *Wall, Rig.Head, Rig.Input, Rig.Dt);
	double Drift = 0., Overlap = 0.;
	const auto& Strand = Rope.Spans[0].Nodes;
	for (int32 I = 1; I < Strand.Num(); ++I)
	{
		const FVector P = Strand[I].P;
		if (P.Z < Roof.Z) Drift = FMath::Max(Drift, FVector::Dist2D(P, Below));
		Overlap = FMath::Max(Overlap, Wall->RopeIntrusion(Strand[I - 1].P, P, T));
	}
	TestTrue(FString::Printf(TEXT("Strand hangs plumb (%.2f cm drift), clears roof (%.2f cm intrusion)"),
		Drift, Overlap), Strand.Num() > 2 && Drift < 3. && Overlap < 1.);
	return true;
}
#endif
