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
		const FTransform Contact(FVector(0, 0, -1000));
		for (const auto Grip : {EClimbGrip::Free, EClimbGrip::Jug, EClimbGrip::HandJam, EClimbGrip::FistJam, EClimbGrip::Free})
		{
			for (int32 Frame = 0; Frame < 15; ++Frame)
			{
				Hand.Update(Contact, Contact, Grip, Grip == EClimbGrip::FistJam ? 10.f : 6.f, 1.f / 90.f);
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
		Probe->Destroy();
	}

	FClimbMotion Motion;
	FClimbInput Samples[2] = {{{37., -31., 130.}, 1.f, true}, {{36., 33., 166.}, 1.f, true}};
	auto Step = [&]() { return Motion.Step(**Wall, Samples, FVector(0., 0., 163.), 1.f / 90.f); };
	Step();
	TestTrue(TEXT("Both initial jugs engage"), Motion.Hands[0].Grip == EClimbGrip::Jug && Motion.Hands[1].Grip == EClimbGrip::Jug);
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
	Samples[0] = {{40., 52., 172.}, 1.f, true};
	Step();
	TestFalse(TEXT("Solid face cannot be gripped"), Motion.Hands[0].IsHolding());
	bool bHand = false, bFist = false, bRim = false;
	EClimbTransition Result = EClimbTransition::None;
	for (int32 Move = 0; Move < 30 && Result == EClimbTransition::None; ++Move)
	{
		const int32 I = Move % 2;
		const double Reach = FMath::Min(180., FClimbMotion::Height - Motion.Origin.Z);
		Samples[I] = {{41., 0., Reach}, 1.f, true};
		Step();
		const FClimbAnchor& Anchor = Motion.Hands[I];
		if (!TestTrue(FString::Printf(TEXT("Hand %d attaches at %.1f cm"), I, Motion.Origin.Z + Reach), Anchor.IsHolding())) return false;
		bHand |= Anchor.Grip == EClimbGrip::HandJam;
		bFist |= Anchor.Grip == EClimbGrip::FistJam;
		bRim |= Anchor.Grip == EClimbGrip::Jug && Anchor.Contact.Point.Z == FClimbMotion::Height;
		Samples[1-I].Squeeze = 0.f;
		const FVector Lock = Anchor.Contact.Point;
		for (int32 Frame = 0; Frame < 40 && Result == EClimbTransition::None; ++Frame)
		{
			Samples[I].Palm.Z -= 1.;
			Result = Step();
			if (Anchor.Contact.Point != Lock) return false;
		}
	}
	TestTrue(TEXT("Ascent used hand jams, fists and the rim"), bHand && bFist && bRim);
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
