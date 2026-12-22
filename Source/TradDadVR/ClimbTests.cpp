#include "ClimbMotion.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "ClimbingPawn.h"
#include "Engine/Engine.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "EnhancedInputSubsystems.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "Misc/AutomationTest.h"
#include "ProceduralMeshComponent.h"
#include "Materials/MaterialInterface.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClimbControllerTest, "TradDadVR.Climbing.Controller",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FClimbControllerTest::RunTest(const FString& Parameters)
{
	for (const bool bLeft : {false, true})
	{
		const double Side = bLeft ? -1. : 1.;
		const FTransform Rig(FRotator(28., 53., -12.), FVector(39., 17., 145.));
		const FTransform Grip = FTransform(FRotator(90., 0., 0.), FVector::ZeroVector) * Rig;
		const FTransform Surface = FTransform(FVector(0., 1.55 * Side, 0.)) * Rig;
		for (const FTransform& Source : {Surface, Grip})
		{
			const FClimbInput Hand = FClimbInput::FromController(Grip, Source, bLeft, .7f);
			TestTrue(TEXT("Wrist lines up behind the open hand"),
				Hand.Wrist().Equals(Rig.TransformPosition(FVector(-4.75, Side * 3., 0.)), .001));
			TestTrue(TEXT("Thumb follows the handle"), (-Side * Hand.Rotation.GetAxisY()).Equals(Grip.GetUnitAxis(EAxis::X)));
			TestTrue(TEXT("Back of hand faces away from the handle"), Hand.Rotation.GetAxisZ().Equals(Side * Rig.GetUnitAxis(EAxis::Y)));
			TestTrue(TEXT("Pulls use the tracked grip centre"), (Hand.Palm + Hand.GripOffset).Equals(Grip.GetLocation()));
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClimbRouteTest, "TradDadVR.Climbing.Route",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FClimbRouteTest::RunTest(const FString& Parameters)
{
	UWorld* World = nullptr;
	for (const FWorldContext& Context : GEngine->GetWorldContexts())
	{
		if (Context.WorldType == EWorldType::Game)
		{
			World = Context.World();
			break;
		}
	}
	if (!TestNotNull(TEXT("Run in the game world"), World)) return false;
	TActorIterator<AClimbingCrag> Wall(World);
	TActorIterator<AClimbingPawn> Player(World);
	if (!TestTrue(TEXT("Wall and climber have spawned"), bool(Wall) && bool(Player))) return false;

	UInputMappingContext* Context = LoadObject<UInputMappingContext>(nullptr, TEXT("/Game/Input/IMC_Climb.IMC_Climb"));
	auto* InputSystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(World->GetFirstLocalPlayerFromController());
	if (!TestTrue(TEXT("XR actions active"), InputSystem && Context && InputSystem->HasMappingContext(Context))) return false;
	for (const TCHAR* Side : {TEXT("Left"), TEXT("Right")})
	{
		const FString ExpectedAction = FString::Printf(TEXT("IA_%sGrab"), Side);
		for (const TCHAR* Profile : {TEXT("OculusTouch"), TEXT("ValveIndex")})
		{
			for (const TCHAR* Control : {TEXT("Grip"), TEXT("Trigger")})
			{
				const FKey Key(*FString::Printf(TEXT("%s_%s_%s_Axis"), Profile, Side, Control));
				TestTrue(Key.ToString(), Context->GetMappings().ContainsByPredicate([&](const FEnhancedActionKeyMapping& M)
				{
					return M.Key == Key && M.Action && M.Action->GetName() == ExpectedAction &&
						M.Action->ValueType == EInputActionValueType::Axis1D;
				}));
			}
		}
	}

	// Exercise the actual mesh updates through the transitions as well as the
	// motion model. An update may move vertices but must keep their topology.
	for (const bool bLeft : {false, true})
	{
		AActor* Probe = World->SpawnActor<AActor>();
		USceneComponent* Parent = NewObject<USceneComponent>(Probe);
		Probe->SetRootComponent(Parent);
		Parent->RegisterComponent();
		FClimbingHand Hand;
		Hand.Initialize(Probe, Parent, LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_Hands.M_Hands")), bLeft);
		UProceduralMeshComponent* Mesh = Probe->FindComponentByClass<UProceduralMeshComponent>();
		if (!TestTrue(TEXT("Hand mesh has a material"), Mesh && Mesh->GetMaterial(0) && Mesh->GetNumSections() == 1)) return false;
		const FProcMeshSection* Surface = Mesh->GetProcMeshSection(0);
		const int32 VertexCount = Surface->ProcVertexBuffer.Num();
		TestTrue(TEXT("No out-of-range hand indices"), VertexCount > 0 && !Surface->ProcIndexBuffer.ContainsByPredicate(
			[VertexCount](uint32 I) { return I >= uint32(VertexCount); }));
		FClimbContact Contact;
		Contact.Point = FVector(0, 0, -1000);
		Contact.Normal = -FVector::ForwardVector;
		Contact.Tangent = FVector::UpVector;
		Contact.DepthCm = 2.f;
		Contact.TiltDegrees = -8.f;
		for (const auto Grip : {EClimbGrip::Free, EClimbGrip::Sloper, EClimbGrip::Ledge, EClimbGrip::HandJam,
			EClimbGrip::FistJam, EClimbGrip::FingerJam, EClimbGrip::Free})
		{
			for (int32 Frame = 0; Frame < 15; ++Frame)
			{
				Contact.Width = Grip == EClimbGrip::FistJam ? 7.f : Grip == EClimbGrip::FingerJam ? 2.3f : 4.f;
				Contact.bThumbDown = Grip == EClimbGrip::FingerJam;
				Hand.Update(FTransform(Contact.Point), Contact, Grip, 1.f / 90.f, float(Frame) / 14.f);
				Surface = Mesh->GetProcMeshSection(0);
				if (Surface->ProcVertexBuffer.Num() != VertexCount || Mesh->GetComponentTransform().ContainsNaN() ||
					Surface->ProcVertexBuffer.ContainsByPredicate([](const FProcMeshVertex& V)
					{
						return V.Position.ContainsNaN() || V.Normal.ContainsNaN() || V.Tangent.TangentX.ContainsNaN();
					}))
				{
					AddError(TEXT("Invalid hand geometry during pose transition"));
					return false;
				}
			}
		}
		// Inserting through the mouth must move the mesh into the slot
		// before squeezing. Loading a fully inserted hand must not snap it.
		Contact.Point = Wall->CrackPoint(260.f);
		Contact.Width = 7.f;
		Contact.bThumbDown = false;
		Contact.TiltDegrees = 0.f;
		const FTransform Free(FRotator(30., 0., bLeft ? -90. : 90.), Contact.Point - FVector(14., 0., 0.));
		for (int32 Frame = 0; Frame <= 24; ++Frame)
		{
			Contact.Insertion = Frame / 24.f;
			Hand.Update(Free, Contact, EClimbGrip::HandJam, 1.f / 90.f);
		}
		const FTransform Entered = Mesh->GetComponentTransform();
		TestTrue(TEXT("Palm inside before squeeze"), Entered.GetLocation().X > Contact.Point.X);
		Hand.Update(Free, Contact, EClimbGrip::HandJam, 1.f / 90.f);
		TestTrue(TEXT("No snap when the jam takes weight"), Mesh->GetComponentTransform().Equals(Entered));
		Probe->Destroy();
	}

	// Sample the surface used by the game. A blank patch, a crimp and a deep
	// resting edge must all exist without separate hold actors or triggers.
	FClimbContact Crimp, Rest, Hit;
	FVector BlankPalm, CrimpPalm;
	bool bFoundBlank = false;
	for (int32 Z = 40; Z <= 955; Z += 4)
	{
		for (int32 Y = -73; Y <= 73; Y += 4)
		{
			if (FMath::Abs(Y) < 16) continue;
			const FVector Palm(-6, Y, Z);
			if (!Wall->FindGrip(Palm, Hit))
			{
				if (Wall->FindSloper(Palm, Hit))
				{
					BlankPalm = Palm;
					bFoundBlank = true;
				}
				continue;
			}
			if (Hit.bLedge && (!Crimp.bLedge || Hit.Quality < Crimp.Quality))
			{
				Crimp = Hit;
				CrimpPalm = Palm;
			}
			if (Hit.bLedge && Hit.Quality > Rest.Quality) Rest = Hit;
		}
	}
	if (!TestTrue(TEXT("Bare rock and edges with distinct usable depths"), bFoundBlank && Crimp.bLedge &&
		Crimp.Quality < .25f && Rest.Quality > .85f && Rest.DepthCm > Crimp.DepthCm)) return false;
	FClimbMotion Motion;
	FClimbInput Samples[2] = {{CrimpPalm - Motion.Origin, 1.f, true}, {{}, 0.f, true}};
	auto Step = [&]() { return Motion.Step(**Wall, Samples, FVector(0., 0., 163.), 1.f / 90.f); };
	for (int32 I = 0; I < 90; ++I) Step();
	FClimbAnchor& Arm = Motion.Hands[0];
	TestTrue(TEXT("Crimp tires only the loaded arm"), Arm.Stamina < .9f && Motion.Hands[1].Stamina == 1.f);
	const float Tired = Arm.Stamina;
	FClimbAnchor Shared = Arm;
	Shared.Stamina = 1.f;
	Shared.UpdateStamina(true, 1.f);
	TestTrue(TEXT("Sharing load slows fatigue"), Shared.Stamina > Tired && Shared.Stamina < 1.f);
	Shared.Contact = Rest;
	Shared.UpdateStamina(false, 1.f);
	TestTrue(TEXT("A jug restores stamina under load"), Shared.Stamina > .96f && Shared.IsHolding());
	for (int32 I = 0; I < 1100; ++I) Step();
	TestTrue(TEXT("An exhausted hand slips and cannot auto-grab"), Arm.bNeedsRelease && !Arm.IsHolding());
	Samples[0].Squeeze = 0.f;
	for (int32 I = 0; I < 100; ++I) Step();
	Samples[0].Squeeze = 1.f;
	Step();
	TestTrue(TEXT("Released hand can recover and catch again"), Arm.Stamina >= .18f && Arm.IsHolding());
	Motion.Place(false);
	Samples[0] = {{44., -31., 130.}, 1.f, true};
	Samples[1] = {{44., 33., 166.}, 1.f, true};
	Step();
	TestTrue(TEXT("Both initial edges engage"), Motion.Hands[0].Grip == EClimbGrip::Ledge && Motion.Hands[1].Grip == EClimbGrip::Ledge);
	Samples[0].Palm.Z -= 7.;
	Samples[1].Palm.Z -= 7.;
	Step();
	TestEqual(TEXT("Two hands don't double the pull"), Motion.Origin.Z, 7.);
	Samples[0].Squeeze = 0.f;
	Samples[1].Squeeze = .4f;
	Step();
	TestTrue(TEXT("Hysteresis and smooth handoff"), !Motion.Hands[0].IsHolding() && Motion.Hands[1].IsHolding() && Motion.Origin.Z == 7.);
	Samples[1].bTracked = false;
	Step();
	Samples[1].Palm.Z -= 16.;
	Samples[1].bTracked = true;
	Step();
	TestEqual(TEXT("No jump after occlusion"), Motion.Origin.Z, 7.);
	Samples[1].Squeeze = 0.f;
	for (int32 Frame = 0; Frame < 20; ++Frame)
	{
		TestTrue(TEXT("Grace period after release"), Step() == EClimbTransition::None);
	}
	for (int32 Frame = 0; Frame < 9; ++Frame) Step();
	TestTrue(TEXT("Missed grab returns to ground"), Step() == EClimbTransition::ReturnToBase);

	Motion.Place(false);
	Samples[0] = {BlankPalm - Motion.Origin - FVector(25., 0., 0.), 1.f, true};
	Step();
	TestFalse(TEXT("No grip in midair"), Arm.IsHolding());
	Samples[0].Palm = BlankPalm - Motion.Origin;
	Step();
	TestFalse(TEXT("A closed hand moving past the face does not snag"), Arm.IsHolding());
	Samples[0].Squeeze = 0.f;
	Step();
	Samples[0].Squeeze = 1.f;
	Arm.Stamina = .6f;
	Step();
	if (!TestTrue(TEXT("A fresh squeeze on bare rock plants the palm"), Arm.Grip == EClimbGrip::Sloper)) return false;
	const FVector Patch = Arm.Contact.Point;
	const FVector Normal = Arm.Contact.Normal;
	Samples[0].Rotation = (Arm.Contact.Tangent - .268 * Normal).Rotation().Quaternion();
	for (int32 I = 0; I < 90; ++I) Step();
	TestTrue(TEXT("15 degrees barely holds"), Arm.Contact.Quality < .08f && Arm.Stamina < .47f);
	Samples[0].Rotation = (-Normal).Rotation().Quaternion();
	for (int32 I = 0; I < 90; ++I) Step();
	TestTrue(TEXT("90 degrees rests like a ledge without slipping across the face"),
		Arm.Contact.Point == Patch && Arm.Contact.Quality > .99f && Arm.Stamina > .57f);
	// Similar opening, but only one has a narrowing below the knuckles.
	FClimbContact Flare, Neck;
	if (!TestTrue(TEXT("Both finger placements are reachable"),
		Wall->FindGrip(Wall->CrackPoint(90.f), Flare) && Wall->FindGrip(Wall->CrackPoint(141.f), Neck))) return false;
	TestTrue(TEXT("A finger lock above a constriction costs less effort"),
		!Flare.bLedge && !Neck.bLedge && Neck.Width < FClimbContact::HandWidthCm &&
		FMath::Abs(Flare.Width - Neck.Width) < .05f && Neck.Quality > Flare.Quality);
	for (int32 I : {0, 1})
	{
		for (bool bDown : {false, true})
		{
			for (bool bFist : {false, true})
			{
				Motion.Place(false);
				Motion.Origin.Z = 60.;
				const FQuat Pose = bFist ? FRotator(75., 0., bDown ? 180. : 0.).Quaternion()
					: FRotator(30., 0., (I ? 90. : -90.) * (bDown ? -1. : 1.)).Quaternion();
				Samples[I] = {Wall->CrackPoint(260.f) - Motion.Origin - FVector(9, 0, 0), 0.f, true, Pose};
				Samples[1-I] = {{44., 40., 190.}, 0.f, true};
				Step();
				const EClimbGrip Expected = bFist ? EClimbGrip::FistJam : EClimbGrip::HandJam;
				FClimbAnchor& Jam = Motion.Hands[I];
				const float Entry = Jam.Contact.Insertion;
				TestTrue(TEXT("Open grip previews the selected jam"), !Jam.IsHolding() && Jam.Preview == Expected &&
					Jam.Contact.bThumbDown == bDown && Entry > 0.f);
				Samples[I].Rotation = FQuat::Identity;
				Step();
				TestTrue(TEXT("Ambiguous palm direction keeps preview stable"), Jam.Preview == Expected &&
					Jam.Contact.bThumbDown == bDown);
				Samples[I].Rotation = Pose;
				Samples[I].Palm.X += 7.;
				Step();
				TestTrue(TEXT("Pushing in seats the preview without pulling"), Jam.Contact.Insertion > Entry &&
					!Jam.IsHolding() && Motion.Origin.Z == 60.);
				Jam.Stamina = .7f;
				Samples[I].Squeeze = 1.f;
				Step();
				Step();
				TestTrue(TEXT("Grip follows preview"), Jam.Grip == Expected && Jam.Contact.bThumbDown == bDown);
				TestTrue(TEXT("Only thumbs up extends the other high reach"), Motion.Hands[1-I].ExtraReach == (bDown ? 0. : 6.));
				Samples[1-I].Palm.X = 12.;
				Step();
				TestEqual(TEXT("Wrist tracks one-to-one away from rock"), Motion.Hands[1-I].ExtraReach, 0.);
				TestTrue(TEXT("Hand rests like a jug and fist costs stamina"), bFist ? Jam.Stamina < .7f : Jam.Stamina > .7f);
				const float Hanging = Jam.Contact.Quality;
				Samples[I].Rotation = FRotator(75., 0., bDown ? 0. : 180.).Quaternion();
				Samples[I].Palm.Z -= 24.;
				Step();
				Samples[I].Palm.Z -= 24.;
				Step();
				TestTrue(TEXT("Pull raised the climber"), Motion.Origin.Z == 108.);
				TestTrue(TEXT("A planted jam never flips"), Jam.Grip == Expected && Jam.Contact.bThumbDown == bDown &&
					Jam.Contact.Point.Equals(Wall->CrackPoint(260.f)));
				TestTrue(TEXT("Straight-arm rest helps thumbs down"), bDown ? Hanging > Jam.Contact.Quality : Hanging == Jam.Contact.Quality);
				Motion.Place(false);
				Samples[I] = {Wall->CrackPoint(180.f) - Motion.Origin, 1.f, true, Pose};
				Step();
				TestTrue(TEXT("Narrow hands reject fists and keep thumb direction"), Jam.Grip == EClimbGrip::HandJam &&
					Jam.Contact.bThumbDown == bDown);
			}

			Motion.Place(false);
			Samples[1-I] = {};
			const FVector Slot = Wall->CrackPoint(115.f);
			const double Side = I ? 1. : -1.;
			const double Roll = Side * (bDown ? -90. : 90.);
			FClimbInput& Fingers = Samples[I];
			FClimbAnchor& Lock = Motion.Hands[I];
			Fingers = {Slot - Motion.Origin - FVector(7., 0., 0.), 1.f, true, FRotator(70., 0., 0.).Quaternion()};
			Step();
			TestTrue(TEXT("Cannot force a fist or sloper into a finger crack"),
				!Lock.IsHolding() && Lock.Preview == EClimbGrip::Free);
			Fingers.Rotation = FRotator(0., 0., Roll).Quaternion();
			Fingers.Squeeze = 0.f;
			Step();
			TestTrue(TEXT("Straight insertion in either thumb direction"), Lock.Preview == EClimbGrip::FingerJam &&
				Lock.Contact.bThumbDown == bDown && Lock.Contact.FingerLock == 0.f && !Lock.IsHolding());
			Fingers.Palm.X -= 10.;
			Step();
			TestTrue(TEXT("Pulling out cancels insertion"), Lock.Preview == EClimbGrip::Free && !Lock.IsHolding());
			Fingers.Palm.X += 10.;
			Fingers.Squeeze = 1.f;
			Step();
			Fingers.Palm.Z -= 5.;
			Step();
			TestTrue(TEXT("Squeeze and drop need torque"), Lock.Contact.FingerLock == 0.f && !Lock.IsHolding());
			Fingers.Palm.Z += 5.;
			Fingers.Rotation = FRotator(0., 0., Roll + Side * 30.).Quaternion();
			Step();
			TestTrue(TEXT("Torque needs a lowered wrist"), Lock.Contact.FingerLock == 0.f && !Lock.IsHolding());
			FClimbAnchor Shifted = Lock;
			Shifted.UpdateFingerLock(Fingers, Motion.Origin + Fingers.Palm - FVector(0., 0., 6.), true);
			TestFalse(TEXT("Losing reach cannot substitute for a physical wrist drop"), Shifted.IsHolding());
			Fingers.Palm.Z -= 2.;
			Step();
			TestTrue(TEXT("Fingers stay planted through a partial turn"), Lock.Contact.Point.Equals(Slot) &&
				Lock.Contact.FingerLock > 0.f && Lock.Contact.FingerLock < 1.f && !Lock.IsHolding());
			Fingers.Rotation = FRotator(45., 0., Roll + Side * 30.).Quaternion();
			if (bDown) Fingers.Squeeze = 0.f;
			Step();
			TestTrue(TEXT("Lock needs a squeeze to take weight"), Lock.IsHolding() == !bDown);
			Fingers.Squeeze = 1.f;
			Step();
			TestTrue(TEXT("Only a set finger lock takes weight, with crimp effort"), Lock.Grip == EClimbGrip::FingerJam &&
				Lock.Contact.bThumbDown == bDown && Lock.Contact.Quality < .25f && Lock.Contact.Point.Equals(Slot) &&
				Lock.Contact.FingerLock == 1.f && Motion.Origin.Z == 0.);
			Fingers.Palm.Z -= 5.;
			Step();
			TestTrue(TEXT("Only movement after the lock pulls"), Motion.Origin.Z == 5. && Lock.Contact.Point.Equals(Slot));
		}
	}
	Motion.Place(false);
	Samples[0] = Samples[1] = {};
	bool bFinger = false, bHand = false, bFist = false, bRim = false;
	EClimbTransition Result = EClimbTransition::None;
	for (int32 Move = 0; Move < 30 && Result == EClimbTransition::None; ++Move)
	{
		const int32 I = Move % 2;
		const double Reach = FMath::Min(180., FClimbMotion::Height - Motion.Origin.Z);
		Samples[I] = {Wall->CrackPoint(float(Motion.Origin.Z + Reach)) - Motion.Origin - FVector(6, 0, 0), 1.f, true,
			FRotator(75., 0., 180.).Quaternion()};
		Step();
		const FClimbAnchor& Anchor = Motion.Hands[I];
		if (!Anchor.IsHolding())
		{
			// A thin section must be entered straight before taking weight.
			const double Side = I ? 1. : -1.;
			Samples[I].Rotation = FRotator(0., 0., -90. * Side).Quaternion();
			Step();
			Samples[I].Rotation = FRotator(45., 0., -60. * Side).Quaternion();
			Samples[I].Palm.Z -= 2.;
			Step();
		}
		if (!TestTrue(FString::Printf(TEXT("Hand %d attaches at %.1f cm"), I, Motion.Origin.Z + Reach), Anchor.IsHolding())) return false;
		if (!Anchor.Contact.bLedge)
		{
			const float Gap = Anchor.Contact.Width;
			TestTrue(TEXT("Jam type fits the gap"), Gap >= 1.96f && Gap <= 7.51f &&
				(Anchor.Grip == EClimbGrip::FingerJam) == (Gap < FClimbContact::HandWidthCm) &&
				(Anchor.Grip == EClimbGrip::FistJam) == (Gap >= FClimbContact::FistWidthCm));
		}
		bFinger |= Anchor.Grip == EClimbGrip::FingerJam;
		bHand |= Anchor.Grip == EClimbGrip::HandJam;
		bFist |= Anchor.Grip == EClimbGrip::FistJam;
		bRim |= Anchor.Grip == EClimbGrip::Ledge && Anchor.Contact.Point.Z == FClimbMotion::Height;
		Samples[1-I].Squeeze = 0.f;
		const FVector Lock = Anchor.Contact.Point;
		for (int32 Frame = 0; Frame < 40 && Result == EClimbTransition::None; ++Frame)
		{
			Samples[I].Palm.Z -= 1.;
			Result = Step();
			if (Anchor.Contact.Point != Lock) return false;
		}
	}
	TestTrue(TEXT("Ascent used fingers, hands, fists and the rim"), bFinger && bHand && bFist && bRim);
	TestTrue(TEXT("Chest over lip completes the route"), Result == EClimbTransition::TopOut);
	Motion.Place(true);
	TestEqual(TEXT("Standing at ten metres"), Motion.Origin.Z, 1000.);
	Samples[0].Squeeze = Samples[1].Squeeze = 1.f;
	for (int32 Frame = 0; Frame < 92; ++Frame) Result = Step();
	TestTrue(TEXT("Holding through the mantle does not restart"), Result == EClimbTransition::None);
	Samples[0].Squeeze = Samples[1].Squeeze = 0.f;
	Step();
	Samples[0].Squeeze = Samples[1].Squeeze = 1.f;
	for (int32 Frame = 0; Frame < 92; ++Frame) Result = Step();
	TestTrue(TEXT("Two grips restart on the summit"), Result == EClimbTransition::ReturnToBase);
	return true;
}
#endif
