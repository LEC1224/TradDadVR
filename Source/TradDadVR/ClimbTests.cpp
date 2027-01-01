#include "ClimbMotion.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "BirchLesson.h"
#include "Camera/CameraComponent.h"
#include "ClimbCrack.h"
#include "ClimbLedges.h"
#include "ClimbRoutes.h"
#include "ElCap.h"
#include "Josemity.h"
#include "ClimbingPawn.h"
#include "CatalogPage.h"
#include "Components/StaticMeshComponent.h"
#include "Components/WidgetComponent.h"
#include "Engine/Engine.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "EnhancedInputSubsystems.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "Kismet/GameplayStatics.h"
#include "Math/Float16.h"
#include "UnrealClient.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "MotionControllerComponent.h"
#include "ProceduralMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialParameterCollection.h"
#include "Materials/MaterialParameterCollectionInstance.h"
#include "Tests/AutomationCommon.h"
#include <limits>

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

static UWorld* ClimbTestWorld()
{
	for (const FWorldContext& Context : GEngine->GetWorldContexts())
	{
		if (Context.WorldType == EWorldType::Game) return Context.World();
	}
	return nullptr;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRockGripInputTest, "TradDadVR.Climbing.RockGrip.Controls",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRockGripInputTest::RunTest(const FString& Parameters)
{
	UWorld* World = ClimbTestWorld();
	if (!TestNotNull(TEXT("Run in game world"), World)) return false;
	TActorIterator<AClimbingCrag> Wall(World);
	if (!TestTrue(TEXT("Wall spawned"), bool(Wall))) return false;
	const auto Level = Wall->GetClimbLevel();
	ON_SCOPE_EXIT { Wall->SetClimbLevel(Level); };
	Wall->SetClimbLevel(EClimbLevel::Hallinden);
	FClimbMotion Motion;
	Protection::FRack Gear;
	FClimbRope Rope;
	const FVector Head(0., 0., 163.);
	const FQuat Overhand = FRotator(59., 0., 0.).Quaternion();
	auto Step = [&](float Grip, float Trigger)
	{
		FClimbInput Input[] = {
			{{44., -31., 132.}, Grip, true, Overhand, {}, Trigger},
			{{40., 33., 158.}, Grip, true, Overhand, {}, Trigger}
		};
		Gear.Read(Motion, Head, Input);
		Rope.Read(Motion, Gear, Head, Input, 0.f);
		Motion.Step(**Wall, Input, Head, 1.f / 90.f);
	};
	Step(0.f, 1.f);
	for (const auto& Hand : Motion.Hands)
		TestTrue(TEXT("Trigger alone only previews a reachable edge"), !Hand.IsHolding() && Hand.Preview == EClimbGrip::Ledge);
	Step(0.f, 0.f);
	Step(.6f, 0.f);
	Step(.4f, 1.f);
	for (const auto& Hand : Motion.Hands)
		TestTrue(TEXT("The grip catches and stays closed through its dead band"), Hand.IsHolding());
	Step(.2f, 1.f);
	Step(0.f, 1.f);
	for (const auto& Hand : Motion.Hands)
		TestFalse(TEXT("Releasing grip lets go even with the trigger held"), Hand.IsHolding());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFullCrimpTest, "TradDadVR.Climbing.RockGrip.FullCrimp",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFullCrimpTest::RunTest(const FString& Parameters)
{
	UWorld* World = ClimbTestWorld();
	if (!TestNotNull(TEXT("Run in game world"), World)) return false;
	TActorIterator<AClimbingCrag> Wall(World);
	if (!TestTrue(TEXT("Wall spawned"), bool(Wall))) return false;
	const auto Level = Wall->GetClimbLevel();
	ON_SCOPE_EXIT { Wall->SetClimbLevel(Level); };
	Wall->SetClimbLevel(EClimbLevel::BirchTutorial);
	const FVector Head(0., 0., 163.);
	const FQuat Overhand = FRotator(59., 0., 0.).Quaternion();
	for (int32 I : {0, 1})
	{
		FClimbMotion Motion;
		Protection::FRack Gear;
		// First Step has a deep jug followed by a thin edge on each side.
		// Keep the feet level so automatic rests never mask fatigue.
		FVector Palm = BirchLesson::Palm(2 + I);
		Motion.Origin = Palm - FVector(45., I ? 24. : -24., 182.);
		Motion.GroundZ = Motion.Origin.Z;
		auto Step = [&](float Grip, float Trigger, bool bTracked = true)
		{
			FClimbInput Input[2] = {};
			Input[I] = {Palm - Motion.Origin, Grip, bTracked, Overhand, {}, Trigger};
			Input[1 - I] = {BirchLesson::Palm(3 - I) - Motion.Origin, 0.f, true, Overhand, {}, 1.f};
			Gear.Read(Motion, Head, Input);
			Motion.Step(**Wall, Input, Head, 1.f / 90.f);
		};
		const auto& Arm = Motion.Hands[I];
		Step(1.f, 1.f);
		Step(1.f, 1.f);
		if (!TestTrue(FString::Printf(TEXT("Hand %d catches in half crimp even with the trigger down (%.2f cm)"),
			I, Arm.Contact.DepthCm), Arm.Contact.IsCrimp(Arm.Grip) && !Arm.Contact.bFullCrimp)) return false;
		const FTransform Frame = Arm.PalmWorld;
		const FVector Pad = Arm.Contact.Pads[0];
		const double Limit = Arm.MaxOriginZ;
		Step(1.f, 0.f);
		Step(1.f, .4f);
		TestFalse(TEXT("A light touch or the other trigger leaves the thumb out"), Arm.Contact.bFullCrimp);
		Step(1.f, .8f);
		Step(1.f, .4f);
		TestTrue(TEXT("The thumb stays wrapped through the trigger dead band"), Arm.Contact.bFullCrimp);
		Step(1.f, 0.f, false);
		TestTrue(TEXT("A missing pose does not toggle the thumb"), Arm.Contact.bFullCrimp);
		Step(1.f, 0.f);
		TestTrue(TEXT("Easing off the trigger keeps the half crimp and its original reach"),
			!Arm.Contact.bFullCrimp && Arm.IsHolding() && Arm.PalmWorld.Equals(Frame) &&
			Arm.Contact.Pads[0] == Pad && Arm.MaxOriginZ == Limit);

		for (int32 Hz : {30, 90, 120})
		{
			auto Half = Motion, Full = Motion;
			float Seconds[2] = {};
			for (int32 Mode : {0, 1})
			{
				auto& Rig = Mode ? Full : Half;
				FClimbInput Input[2] = {};
				Input[I] = {Palm - Rig.Origin, 1.f, true, Overhand, {}, float(Mode)};
				int32 Frames = 0;
				while (Rig.Hands[I].IsHolding() && Frames < 60 * Hz)
				{
					Rig.Step(**Wall, Input, Head, 1.f / Hz);
					++Frames;
					if (Frames == Hz)
						TestTrue(TEXT("Only the loaded hand works"), Rig.Hands[1 - I].GripStrength == 1.f);
				}
				Seconds[Mode] = float(Frames) / Hz;
				TestTrue(TEXT("Even a full crimp eventually slips and needs a fresh grip"),
					Rig.Hands[I].bNeedsRelease && !Rig.Hands[I].Contact.bFullCrimp);
			}
			const float HalfRate = (Motion.Stamina - Half.Stamina) / Seconds[0];
			const float FullRate = (Motion.Stamina - Full.Stamina) / Seconds[1];
			AddInfo(FString::Printf(TEXT("Hand %d at %d Hz: %.2f vs %.2f seconds, %.2f vs %.2f stamina/s"),
				I, Hz, Seconds[0], Seconds[1], HalfRate, FullRate));
			TestTrue(TEXT("A full crimp lasts longer and costs more stamina per second"),
				Seconds[1] > Seconds[0] * 1.2f && FullRate > HalfRate * 1.3f);
		}
		Motion.bUnlimitedEndurance = true;
		Step(1.f, 1.f);
		TestTrue(TEXT("The lesson permits the technique without fatigue"),
			Arm.Contact.bFullCrimp && Arm.GripStrength == 1.f && Motion.StaminaFraction() == 1.f);
		Step(0.f, 1.f);
		TestTrue(TEXT("Releasing grip frees a full crimp"), !Arm.IsHolding() && !Arm.Contact.bFullCrimp);
		Step(1.f, 0.f);
		Step(1.f, 1.f);
		for (int32 FrameIndex = 0; FrameIndex < 20; ++FrameIndex) Step(1.f, 1.f, false);
		TestTrue(TEXT("Tracking timeout releases the thumb and the hold"), !Arm.IsHolding() && !Arm.Contact.bFullCrimp);
		Palm = BirchLesson::Palm(I);
		Step(0.f, 0.f);
		Step(1.f, 0.f);
		Step(1.f, 1.f);
		TestTrue(TEXT("A deep jug stays an ordinary grip"),
			Arm.Grip == EClimbGrip::Ledge && Arm.Contact.DepthCm > 2.7f && !Arm.Contact.bFullCrimp);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxSettingsTest, "TradDadVR.Climbing.Sandbox.Settings",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FSandboxSettingsTest::RunTest(const FString& Parameters)
{
	using M = FClimbDifficulty::EMode;
	const FClimberSave Game = FClimberSave::Create(false);
	UWorld* World = ClimbTestWorld();
	if (!TestNotNull(TEXT("Run in game world"), World)) return false;
	auto* Player = World->SpawnActor<AClimbingPawn>();
	if (!TestNotNull(TEXT("Test climber"), Player)) return false;
	ON_SCOPE_EXIT { Player->Destroy(); Game.DeleteFiles(); };
	auto& Camp = Player->Camp;
	auto& Motion = Player->Motion;
	auto& Rack = Player->Gear;
	Camp.LoadClimber(Game, FCareer{});
	Camp.Destination = EClimbLevel::Hallinden;
	auto Climb = [&]() { Camp.Enter(EPlayScene::Crag, Motion, Rack); };
	for (auto Mode : {M::BoulderBro, M::SportClimber, M::TradDad, M::Custom})
	{
		auto S = FSandboxSettings::Preset(Mode);
		const int32 Level = Mode == M::BoulderBro ? 5 : Mode == M::SportClimber ? 4 : 3;
		TestTrue(TEXT("Sandbox presets set all three skills"), S.Strength == Level && S.Boldness == Level && S.Technique == Level);
		if (Mode == M::Custom)
		{
			S.Strength = 0;
			S.Boldness = 5;
			S.Technique = 4;
			S.Gear.Worst = 7;
			S.Gear.Yellow = 82;
			S.Gear.bDrop = true;
		}
		Camp.Sandbox = S;
		TestTrue(TEXT("Save the fixed skills on an empty rack"), Camp.SaveStandard({}));
		Camp.LoadClimber(Game, FCareer{});
		Climb();
		TestTrue(TEXT("The selected game applies its fixed settings to the climber and rack"),
			Camp.Sandbox && *Camp.Sandbox == S && Rack.Rules == S.Gear && Motion.bUseSkills &&
			Motion.Technique == S.Technique && Motion.GripDuration == FCareer::GripDuration(S.Strength) &&
			Motion.bRunoutMastery == (Mode == M::BoulderBro));
		TestTrue(TEXT("Every sandbox keeps full equipment, no training or career penalties"),
			!Camp.Career.bActive && !Camp.Career.Train(FCareer::ESkill::Strength) && Rack.Mat.Owned.IsEmpty() &&
			Rack.Loadout.LoopLimit == 13 && Camp.Career.Length() == 80 && !Rack.Rules.bHospital && !Rack.Rules.bFatal);
	}
	const auto Custom = *Camp.Sandbox;
	Camp.Destination = EClimbLevel::BirchTutorial;
	Climb();
	TestTrue(TEXT("Tutorial keeps practice rules"), !Motion.bUseSkills && !Rack.Rules.bDrop && !Rack.Rules.bRip);
	Camp.Destination = EClimbLevel::Hallinden;
	Climb();
	TestTrue(TEXT("Tutorial cannot change the saved settings"), Motion.bUseSkills && Rack.Rules == Custom.Gear);
	TestTrue(TEXT("A rack change retains the rules"), Camp.SaveStandard(Protection::FLoadout::Starter()));
	Camp.LoadClimber(Game, FCareer{});
	TestTrue(TEXT("New rack and same rules"), Camp.Standard.Count(0) > 0 && Camp.Sandbox && *Camp.Sandbox == Custom);
	// The fifth write was to the primary. Damage its settings under the old checksum.
	TArray<uint8> Bytes;
	if (!TestTrue(TEXT("Read temporary rack"), UGameplayStatics::LoadDataFromSlot(Bytes, Game.RackName(), 0) &&
		Bytes.Num() > 5)) return false;
	Bytes[Bytes.Num()-5] ^= 1;
	TestTrue(TEXT("Damage latest rack"), UGameplayStatics::SaveDataToSlot(Bytes, Game.RackName(), 0));
	Camp.LoadClimber(Game, FCareer{});
	TestTrue(TEXT("Older copy recovers both settings and rack"), Camp.Standard.Count(0) == 0 &&
		Camp.Sandbox && *Camp.Sandbox == Custom && FSandboxSettings::ReadRack(Game.RackName()) == Camp.Sandbox);
	for (auto Mode : {M::SportClimber, M::TradDad})
	{
		auto Old = FSandboxSettings::Preset(Mode);
		Old.Strength = Old.Boldness = Old.Technique = Mode == M::SportClimber ? 3 : 1;
		Camp.Sandbox = Old;
		TestTrue(TEXT("Original preset survives a rack change"), Camp.SaveStandard(Protection::FLoadout::Starter()));
		Camp.LoadClimber(Game, FCareer{});
		Climb();
		TestTrue(TEXT("Earlier Sandbox retains its skills and gear rules"), Camp.Sandbox && *Camp.Sandbox == Old &&
			Motion.Technique == Old.Technique && Rack.Rules == Old.Gear);
		++Old.Boldness;
		TestFalse(TEXT("Mixed levels still require Custom"), Old.Valid());
	}
	const FClimberSave Legacy = FClimberSave::Create(false);
	ON_SCOPE_EXIT { Legacy.DeleteFiles(); };
	TestTrue(TEXT("Seed original sandbox"), UGameplayStatics::SaveDataToSlot({1, 8, 1}, Legacy.RackName(), 0));
	Camp.LoadClimber(Legacy, FCareer{});
	Climb();
	TestTrue(TEXT("Original sandbox keeps its rack and original practice rules"), !Camp.Sandbox &&
		!Motion.bUseSkills && !Rack.Rules.bDrop && !Rack.Rules.bRip && Camp.Standard[0].Size == 8);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxCreationTest, "TradDadVR.Climbing.Sandbox.Creation",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FSandboxCreationTest::RunTest(const FString& Parameters)
{
	UWorld* World = ClimbTestWorld();
	if (!TestNotNull(TEXT("Run in game world"), World)) return false;
	auto* Player = World->SpawnActor<AClimbingPawn>();
	if (!TestNotNull(TEXT("Test climber"), Player)) return false;
	TArray<FClimberSave> Created;
	ON_SCOPE_EXIT
	{
		Player->Destroy();
		for (const auto& Game : Created) Game.DeleteFiles();
	};
	auto& Menu = Player->Saves;
	auto& Camp = Player->Camp;
	Menu.Discover({});
	auto Click = [&](FVector2D P)
	{
		Menu.Update(0,0,false,false,&P);
		return Menu.Update(0,0,true,false,&P);
	};
	auto Create = [&]()
	{
		if (!Click({975,812}) || Menu.Selection != 0 || !Player->SelectClimber(0) || !Menu.Current) return false;
		Created.Add(*Menu.Current);
		return true;
	};
	Click({200,148});
	Click({1010,140});
	Click({1110,250});
	Click({600,816});
	Click({1042,130});
	Click({506,228});
	Click({506,319});
	Click({1090,410});
	Click({506,591});
	TestFalse(TEXT("Done only previews"), Click({975,812}));
	const auto Fixed = Menu.Setup.SandboxRules();
	TestTrue(TEXT("Custom skills and gear are editable"), Fixed.Strength == 5 && Fixed.Boldness == 0 &&
		Fixed.Technique == 1 && Fixed.Gear.bDrop && Fixed.Gear.Worst == 0 && !Menu.Current);
	Click({460,140});
	Click({600,816});
	Click({506,120});
	Click({975,812});
	TestTrue(TEXT("Separate career settings"), Menu.Setup.CareerRules().Prices == 50 && !Menu.Setup.CareerRules().bDrop);
	Click({1010,140});
	if (!TestTrue(TEXT("Create selected Sandbox"), Create())) return false;
	TestTrue(TEXT("Saved what was previewed"), !Camp.Career.bActive && Camp.Sandbox && *Camp.Sandbox == Fixed);
	Camp.Destination = EClimbLevel::Hallinden;
	Camp.Enter(EPlayScene::Crag, Player->Motion, Player->Gear);
	Player->Motion.FallStartZ = Player->Motion.Origin.Z + 2500.;
	Player->GroundFall();
	TestTrue(TEXT("No hospital or death in Sandbox"), Player->Injury.IsEmpty() && Menu.Current &&
		Player->Gear.Rules == Fixed.Gear && Player->Motion.GripDuration == FCareer::GripDuration(5));
	Menu.Discover({});
	Click({200,148});
	if (!TestTrue(TEXT("Create career on the same panel"), Create())) return false;
	TestTrue(TEXT("Fresh career uses default difficulty and progression"), !Camp.Sandbox && Camp.Career.bActive &&
		Camp.Career.Strength == 0 && Camp.Career.Difficulty == FClimbDifficulty{});
	Menu.Discover({Created[0].RackName(), Created[1].CareerName()+TEXT("A"), Created[1].CareerName()+TEXT("B")});
	const int32 I = Menu.Entries.IndexOfByPredicate([&](const auto& E) { return E.Game == Created[0]; });
	if (!TestTrue(TEXT("Both saved games listed"), Menu.Entries.Num() == 2 && I != INDEX_NONE)) return false;
	const auto& Entry = Menu.Entries[I];
	TestTrue(TEXT("List reflects actual custom skills"), !Entry.bClassic && Entry.Mode == Fixed.Gear.Mode &&
		Entry.Strength == 5 && Entry.Boldness == 0 && Entry.Technique == 1);
	TestTrue(TEXT("Reload Sandbox after changing mode"), Player->SelectClimber(I+1) && !Camp.Career.bActive &&
		Camp.Sandbox && *Camp.Sandbox == Fixed);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGroundFallTest, "TradDadVR.Climbing.Career.GroundFall",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FGroundFallTest::RunTest(const FString& Parameters)
{
	UWorld* World = ClimbTestWorld();
	if (!TestNotNull(TEXT("Run in game world"), World)) return false;
	auto* Player = World->SpawnActor<AClimbingPawn>();
	if (!TestNotNull(TEXT("Test climber"), Player)) return false;
	const FClimberSave Lost = FClimberSave::Create(true), Other = FClimberSave::Create(true);
	ON_SCOPE_EXIT { Player->Destroy(); Lost.DeleteFiles(); Other.DeleteFiles(); };

	using D = FClimbDifficulty;
	FCareer C;
	C.Load(Other.CareerName());
	C.bDirty = true;
	if (!TestTrue(TEXT("Independent career saved"), C.Save())) return false;
	C.Load(Lost.CareerName());
	C.Cash = 150;
	C.bDirty = true;
	if (!TestTrue(TEXT("Test career saved"), C.Save())) return false;
	Player->Camp.LoadClimber(Lost, C);
	Player->Saves.Current = Lost;
	TestTrue(TEXT("Saved both rack files"), Player->Camp.SaveStandard(Player->Camp.Standard) &&
		Player->Camp.SaveStandard(Player->Camp.Standard));
	auto& Active = Player->Camp.Career;
	auto& M = Player->Motion;
	M = {};
	M.Origin = FVector(-240., 0., 1050.);
	const FClimbInput Open[2] = {{{}, 0.f, true}, {}};
	EClimbTransition Next = EClimbTransition::None;
	for (int32 I = 0; I < 300 && Next == EClimbTransition::None; ++I)
		Next = M.Step(*Player->Wall, Open, FVector(0.,0.,163.), 1.f/90.f);
	TestTrue(TEXT("Free fall reaches terrain"), Next == EClimbTransition::ReturnToBase);
	TestEqual(TEXT("Drop starts after the release grace period"), M.FallStartZ, 1050.);
	Player->Camp.Destination = EClimbLevel::BirchTutorial;
	Player->Camp.Enter(EPlayScene::Crag, M, Player->Gear);
	TestTrue(TEXT("Tutorial keeps practice protection"), !M.bUseSkills && !Player->Gear.Rules.bRip);
	Player->GroundFall();
	TestEqual(TEXT("Tutorial has no fees"), Active.Cash, 150);
	Player->Camp.Destination = EClimbLevel::Hallinden;
	auto EnterCrag = [&](D::EMode Mode)
	{
		Active.Difficulty = D::Preset(Mode);
		Player->Camp.Enter(EPlayScene::Crag, M, Player->Gear);
		TestTrue(TEXT("The rack receives the selected career rules"), M.bUseSkills &&
			Player->Gear.Rules == Active.Difficulty);
	};
	EnterCrag(D::EMode::BoulderBro);
	M.FallStartZ = M.Origin.Z + 5000.;
	Player->GroundFall();
	TestEqual(TEXT("Boulder Bro survives without fees"), Active.Cash, 150);
	EnterCrag(D::EMode::SportClimber);
	M.FallStartZ = M.Origin.Z + 1650.;
	Player->GroundFall();
	TestTrue(TEXT("Sport Climber survives a long fall and pays per metre"),
		C.Load(Lost.CareerName()) && C.Cash == 84);
	EnterCrag(D::EMode::TradDad);
	M.FallStartZ = M.Origin.Z + 1499.;
	Player->GroundFall();
	TestTrue(TEXT("Just below the cutoff is survivable"), C.Load(Lost.CareerName()) && C.Cash == 24);
	TestEqual(TEXT("No hospital debt"), Active.Difficulty.HospitalFee(1200., Active.Cash), 24);
	M.FallStartZ = M.Origin.Z + 1500.;
	Player->GroundFall();
	TestTrue(TEXT("Fatal ground hit returns to save selection"), !Active.bActive && !Player->Saves.Current &&
		Player->Saves.bOpen && Player->PendingScene == EPlayScene::Cabin);
	Player->SaveProgress();
	TestFalse(TEXT("Progress cannot be recreated at shutdown"), C.Load(Lost.CareerName()));
	for (const FString& File : {Lost.CareerName()+TEXT("A"), Lost.CareerName()+TEXT("B"),
		Lost.RackName(), Lost.RackName()+TEXT("_B")})
		TestFalse(TEXT("Only the lost career files are removed"), UGameplayStatics::DoesSaveGameExist(File,0));
	TestTrue(TEXT("Other career survives"), C.Load(Other.CareerName()));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCrackGastonTest, "TradDadVR.Climbing.CrackGaston",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FCrackGastonTest::RunTest(const FString& Parameters)
{
	UWorld* World = ClimbTestWorld();
	if (!TestNotNull(TEXT("Run in game world"), World)) return false;
	TActorIterator<AClimbingCrag> Wall(World);
	if (!TestTrue(TEXT("Wall spawned"), bool(Wall))) return false;
	for (int32 I : {0, 1})
	{
		const double Side = I ? -1. : 1.;
		bool bCaught = false;
		for (double Z : {170., 200., 270.})
		for (double X : {-4., -6., -8.})
		for (double Across = 0.; Across < 12.; Across += 1.)
		{
			const FVector Palm = Wall->CrackPoint(Z) + FVector(X, -Across * Side, 0.);
			const FQuat Q = FRotator(0., 65. * Side, 90. * Side).Quaternion();
			FClimbMotion Motion;
			FClimbInput Samples[2] = {};
			Samples[I] = {Palm - Motion.Origin, 1.f, true, Q};
			Motion.Step(**Wall, Samples, FVector(0., 0., 163.), 1.f / 90.f);
			const FClimbAnchor& Hand = Motion.Hands[I];
			if (Hand.Grip != EClimbGrip::Gaston) continue;
			TestTrue(TEXT("Pads bear on the bank inside the crack"),
				Hand.Contact.Normal.Y * Side > .5 && Hand.Contact.Point.X > 0. && Hand.Contact.FingerCount >= 2);
			bCaught = true;
		}
		TestTrue(TEXT("Both hands can gaston the main crack"), bCaught);
	}
	for (float Quality : {.3f, .9f})
	{
		FClimbAnchor Sidepull;
		Sidepull.Grip = EClimbGrip::Sidepull;
		Sidepull.GripStrength = .8f;
		Sidepull.Contact.Quality = Quality;
		FClimbAnchor Gaston = Sidepull;
		Gaston.Grip = EClimbGrip::Gaston;
		Sidepull.UpdateGrip(false, 1.f, 1.f);
		Gaston.UpdateGrip(false, 1.f, 1.f);
		TestTrue(TEXT("A gaston costs more pump at equal depth even on a deep lip"),
			Gaston.GripStrength < Sidepull.GripStrength - .05f && Gaston.GripStrength < .8f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCrossGripTest, "TradDadVR.Climbing.HorizontalGrips",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FCrossGripTest::RunTest(const FString& Parameters)
{
	UWorld* World = ClimbTestWorld();
	if (!TestNotNull(TEXT("Run in game world"), World)) return false;
	TActorIterator<AClimbingCrag> Wall(World);
	if (!TestTrue(TEXT("Wall spawned"), bool(Wall))) return false;
	for (int32 I : {0, 1})
	{
		int32 Locks = 0, Jams = 0, Entered = 0;
		for (double Y = -80.; Y <= 60.; Y += 3.)
		for (double Height : {200., 299.})
		{
			const FClimbCrack* Cross = nullptr;
			for (double Z = Height - 24.; Z <= Height + 12. && !Cross; Z += 4.)
				Cross = Wall->CrossCrack({0., Y, Z});
			if (!Cross) continue;
			const double U = Y - Cross->Y;
			const FVector Mouth = Cross->Point(U);
			const FVector2D Gap = Cross->Section(Mouth.X + 1.5, U);
			const bool bThin = Gap.Y - Gap.X < FClimbContact::HandWidthCm;
			const FVector Along = Cross->Point(U + 4.) - Cross->Point(U - 4.);
			const FQuat Tilt = FRotationMatrix::MakeFromXZ(FVector::ForwardVector, Along).ToQuat();
			for (double Side : {-1., 1.})
			{
				FClimbMotion Motion;
				const FClimbAnchor& Hand = Motion.Hands[I];
				FClimbInput Samples[2] = {};
				const FVector P = Cross->Frame().TransformPosition(Mouth) + FVector(bThin ? -6. : 3., 0., 0.);
				auto Reach = [&](double Turn, double Drop)
				{
					const FQuat Q = Cross->Frame().GetRotation() * Tilt * FRotator(0., 0., 90. * Side + Turn).Quaternion();
					Samples[I] = {P - Motion.Origin - FVector::UpVector * Drop, 1.f, true, Q};
					Motion.Step(**Wall, Samples, FVector(0., 0., 163.), 1.f / 90.f);
				};
				Reach(0., 0.);
				if (Hand.Preview == EClimbGrip::FingerJam)
				{
					++Entered;
					Reach(26., 0.);
					Reach(26., 3.);
				}
				if (Hand.Contact.Cross != Cross) continue;
				Locks += Hand.Grip == EClimbGrip::FingerJam;
				Jams += Hand.Grip == EClimbGrip::HandJam;
			}
		}
		AddInfo(FString::Printf(TEXT("Horizontal hand %d, entries %d, locks %d, jams %d"), I, Entered, Locks, Jams));
		TestTrue(TEXT("Turn and lower the wrist to lock horizontal fingers"), Locks > 0);
		TestTrue(TEXT("A palm can wedge across the larger horizontal pod"), Jams > 0);
	}
	// Enter the same seam from above or below with a bent wrist. The pad
	// reach, lip slope and actual curl determine whether the edge can rest.
	bool bCrimp = false, bJug = false, bUnder = false;
	for (double Y : {20., 36., 50., -45., -66.})
	for (double Z = 274.; Z < 310.; Z += 4.)
	{
		const FClimbCrack* Cross = Wall->CrossCrack({0., Y, Z});
		if (!Cross) continue;
		const FVector Lip = Cross->Frame().TransformPosition(Cross->Point(Y - Cross->Y));
		for (double X : {-3., -5., -7., -9., -11.})
		for (double Drop = -2.; Drop < 10.; Drop += 1.)
		for (bool bBelow : {false, true})
		{
			const FVector Palm = Lip + FVector(X, 0., bBelow ? Drop : -Drop);
			const FQuat Q = (bBelow ? FRotator(-45., 0., 180.) : FRotator(59., 0., 0.)).Quaternion();
			FClimbMotion Motion;
			FClimbInput Samples[2] = {{Palm - Motion.Origin, 1.f, true, Q}, {}};
			Motion.Step(**Wall, Samples, FVector(0., 0., 163.), 1.f / 90.f);
			const FClimbAnchor& Hand = Motion.Hands[0];
			if (FMath::Abs(Hand.Contact.Point.Z - Lip.Z) > 4.) continue;
			bUnder |= bBelow && Hand.Grip == EClimbGrip::Undercling;
			bCrimp |= !bBelow && Hand.Grip == EClimbGrip::Ledge && Hand.Contact.Quality < .35f;
			bJug |= !bBelow && Hand.Grip == EClimbGrip::Ledge && Hand.Contact.Quality > .68f;
		}
		break;
	}
	TestTrue(TEXT("A shallow bite on the lower lip is a crimp"), bCrimp);
	TestTrue(TEXT("A deeper curl on the shelf makes a jug"), bJug);
	TestTrue(TEXT("Approaching the upper lip palm up gives an undercling"), bUnder);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClimbPullTest, "TradDadVR.Climbing.PullLimits",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FClimbPullTest::RunTest(const FString& Parameters)
{
	UWorld* World = ClimbTestWorld();
	if (!TestNotNull(TEXT("Run in game world"), World)) return false;
	TActorIterator<AClimbingCrag> Wall(World);
	if (!TestTrue(TEXT("Wall spawned"), bool(Wall))) return false;
	constexpr float Dt = 1.f / 90.f;
	const FVector Head(0., 0., 163.);

	// Compare the same physical pull and the same overhead catch across grips.
	auto Pull = [&](EClimbGrip Grip, bool bDown)
	{
		FClimbMotion Motion;
		FClimbAnchor& Support = Motion.Hands[0];
		Support.Grip = Grip;
		Support.Contact.bThumbDown = bDown;
		Support.Contact.Point = FVector(0., -25., 153.);
		Support.LastGrip = FVector(46., -25., 156.);
		Support.BeginPull(Motion.Origin.Z, -10.);
		FClimbInput Samples[2] = {{{46., -25., 153.}, 1.f, true}, {}};
		Samples[0].GripOffset.Z = 3.;
		const FVector High = Wall->CrackPoint(180.f) + FVector(5., 0., 0.);
		Samples[1] = {High - Motion.Origin, 0.f, true, FRotator(19., 0., 90.).Quaternion()};
		auto Step = [&]() { Motion.Step(**Wall, Samples, Head, Dt); };
		for (int32 Frame = 0; Frame < 20; ++Frame) Step();
		const FTransform Preview = Motion.Hands[1].PalmWorld;
		TestTrue(TEXT("Free palm follows its controller at the crack"), Preview.GetLocation().Equals(High));
		Samples[1].Squeeze = 1.f;
		Step();
		TestTrue(TEXT("The overhead catch matches the preview"), Motion.Hands[1].Grip == EClimbGrip::HandJam &&
			Motion.Hands[1].PalmWorld.Equals(Preview) && Motion.Origin.Z == 0.);
		Samples[1].Squeeze = 0.f;
		for (int32 Frame = 0; Frame < 6; ++Frame)
		{
			Samples[0].Palm.Z -= 10.;
			Step();
		}
		const double Rise = Motion.Origin.Z;
		Samples[0].Palm += FVector(5., -4., 10.);
		Step();
		TestTrue(TEXT("Reversing below the stop preserves height and horizontal movement"),
			Motion.Origin.Equals(FVector(-55., 4., Rise)));
		Samples[0].Palm.Z = 153. - Rise + 3.;
		Step();
		TestEqual(TEXT("Only motion back above the stop lowers the climber"), Motion.Origin.Z, Rise - 3.);
		return Rise;
	};
	for (EClimbGrip Grip : {EClimbGrip::HandJam, EClimbGrip::FistJam, EClimbGrip::ThumbFistStack})
	{
		TestEqual(TEXT("Thumbs down stops higher"), Pull(Grip, true), 26.);
		TestEqual(TEXT("Thumbs up pulls farther"), Pull(Grip, false), 48.);
	}
	for (bool bDown : {false, true})
		TestEqual(TEXT("Finger locks have equal travel either way up"), Pull(EClimbGrip::FingerJam, bDown), 42.);
	TestEqual(TEXT("An edge stops at the chest"), Pull(EClimbGrip::Ledge, false), 35.);
	TestEqual(TEXT("An undercling allows the deeper pull"), Pull(EClimbGrip::Undercling, false), 48.);

	// Pull on two real edges until the lower one stops the lift. The
	// other controller must not drag that hand down or bank a jump.
	FClimbMotion Motion;
	const FQuat Pose = FRotator(59., 0., 0.).Quaternion();
	FClimbInput Samples[2] = {{{44., -31., 132.}, 1.f, true, Pose}, {{40., 33., 158.}, 1.f, true, Pose}};
	auto Step = [&]() { Motion.Step(**Wall, Samples, Head, Dt); };
	Step();
	const FTransform Planted = Motion.Hands[0].PalmWorld;
	for (FClimbInput& Sample : Samples) Sample.Palm.Z -= 14.;
	Step();
	for (FClimbInput& Sample : Samples) Sample.Palm.Z -= 8.;
	Step();
	for (FClimbInput& Sample : Samples) Sample.Palm.Z += 8.;
	Step();
	TestEqual(TEXT("Moving both controllers past the stop and back cannot cause drift"), Motion.Origin.Z, 14.);
	Samples[1].Palm.Z -= 8.;
	Step();
	TestTrue(TEXT("The lower hand stays planted at its limit"),
		Motion.Hands[0].PalmWorld.Equals(Planted) && Motion.Origin.Z == 14.);
	Samples[0].Squeeze = 0.f;
	Step();
	TestEqual(TEXT("Releasing a limited grip cannot lift the rig"), Motion.Origin.Z, 14.);
	Samples[1].Palm.Z -= 5.;
	Step();
	TestEqual(TEXT("The higher grip can keep pulling"), Motion.Origin.Z, 19.);
	Motion.bRebaseGrips = true;
	Samples[1].Palm.Z -= 11.;
	Step();
	TestEqual(TEXT("Recentring preserves height"), Motion.Origin.Z, 19.);
	Samples[1].Palm.Z -= 19.;
	Step();
	TestEqual(TEXT("Recentring preserves remaining controller travel"), Motion.Origin.Z, 32.);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClimbFacingTest, "TradDadVR.Climbing.Facing.Rock",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FClimbFacingTest::RunTest(const FString& Parameters)
{
	UWorld* World = ClimbTestWorld();
	if (!TestNotNull(TEXT("Run in game world"), World)) return false;
	TActorIterator<AClimbingCrag> Wall(World);
	if (!TestTrue(TEXT("Wall spawned"), bool(Wall))) return false;
	const auto Level = Wall->GetClimbLevel();
	ON_SCOPE_EXIT { Wall->SetClimbLevel(Level); };
	Wall->SetClimbLevel(EClimbLevel::Hallinden);
	FClimbTracking Tracking;
	Tracking.Head = {0., 0., 163.};
	FClimbRope Rope;
	const FQuat Pose = FRotator(59., 0., 0.).Quaternion();
	FClimbMotion Motion;
	FClimbInput Samples[2] = {{{44., -31., 132.}, 0.f, true, Pose}, {{40., 33., 158.}, 0.f, true, Pose}};
	auto Step = [&](double Yaw)
	{
		Tracking.Climb(Motion, **Wall, Rope, Samples, FRotator(0., Yaw, 0.).Quaternion(), 1.f / 90.f);
	};
	Step(0.);
	const FVector Edge = Motion.Hands[0].Contact.Point;
	Step(180.);
	TestTrue(TEXT("Turning away preserves the same edge preview"),
		Motion.Hands[0].Preview == EClimbGrip::Ledge && Motion.Hands[0].Contact.Point.Equals(Edge));
	Motion.BodyRotation = FRotator(0., 180., 0.).Quaternion();
	Samples[0].Squeeze = 1.f;
	Step(180.);
	TestTrue(TEXT("A grip can catch behind the shoulder"), Motion.Hands[0].IsHolding());
	const FTransform Planted = Motion.Hands[0].PalmWorld;
	Samples[0].Palm.Z -= 6.;
	Samples[1].Palm.Z -= 6.;
	Samples[1].Squeeze = 1.f;
	Step(-165.);
	TestTrue(TEXT("Looking back allows a pull and a second catch"),
		Motion.Hands[0].IsHolding() && Motion.Hands[0].PalmWorld.Equals(Planted) &&
		Motion.Hands[1].IsHolding() && Motion.Origin.Z == 6.);
	Step(0.);
	TestEqual(TEXT("Turning back adds no stroke"), Motion.Origin.Z, 6.);
	Samples[0].Squeeze = 0.f;
	Step(180.);
	TestTrue(TEXT("Letting go frees just that hand"), !Motion.Hands[0].IsHolding() && Motion.Hands[1].IsHolding());

	// When the eyes pass vertical the headset yaw can flip by 180 degrees.
	Wall->SetClimbLevel(EClimbLevel::Josemity);
	const auto& Slot = Josemity::RoofSlot();
	const auto Frame = Slot.Frame();
	for (int32 I : {0, 1})
	{
		Motion = {};
		Motion.Origin = FVector(-408., -10., 780.) - Tracking.Head;
		Samples[1 - I] = {};
		Samples[I] = {Frame.TransformPosition(Slot.Point(434.) + FVector(5., 0., 0.)) - Motion.Origin,
			1.f, true, Frame.GetRotation() * FRotator(0., 0., I ? 90. : -90.).Quaternion()};
		Step(180.);
		const auto& Hand = Motion.Hands[I];
		TestTrue(TEXT("Either hand wedges while looking out under the roof"),
			Hand.Grip == EClimbGrip::HandJam && Hand.Contact.Cross == &Slot);
		const FVector Jam = Hand.Contact.Point;
		Samples[I].Palm.X += 5.;
		Step(180.);
		Step(0.);
		TestTrue(TEXT("Pull out on that jam without shifting the contact on a head turn"),
			FMath::IsNearlyEqual(Motion.Origin.X, -413.) && Hand.IsHolding() && Hand.Contact.Point.Equals(Jam));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClimbHarnessTest, "TradDadVR.Climbing.Facing.Harness",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FClimbHarnessTest::RunTest(const FString& Parameters)
{
	const FQuat Corner = FRotator(0., 90., 0.).Quaternion();
	for (int32 Hz : {30, 72, 90, 120})
	{
		const float Dt = 1.f / Hz;
		FClimbMotion Motion;
		Motion.FollowHead(Corner, 0., Dt);
		TestTrue(TEXT("Looking around on foot leaves the harness alone"), Motion.BodyRotation.IsIdentity());
		Motion.Hands[0].Grip = EClimbGrip::Ledge;
		for (int32 I = 0; I < Hz; ++I) Motion.FollowHead(Corner, 10., Dt);
		TestTrue(TEXT("The belt follows a quarter turn gradually at any refresh rate"),
			FMath::IsNearlyEqual(Motion.BodyRotation.Rotator().Yaw, 45., .01));
		const FQuat AtHip = Motion.BodyRotation;
		for (int32 I = 0; I < Hz; ++I) Motion.FollowHead(Corner.Inverse(), -55., Dt);
		TestTrue(TEXT("Looking down at either hip stops an unfinished turn"), Motion.BodyRotation.Equals(AtHip));
		for (int32 I = 0; I < 2 * Hz; ++I) Motion.FollowHead(Corner, 0., Dt);
		TestTrue(TEXT("Looking up brings the belt around to the next face"), Motion.BodyRotation.Equals(Corner, .001));
		Motion.BodyRotation = FRotator(0., 179., 0.).Quaternion();
		const FQuat Across = FRotator(0., -171., 0.).Quaternion();
		const double Gap = Motion.BodyRotation.AngularDistance(Across);
		Motion.FollowHead(Across, 0., Dt);
		TestTrue(TEXT("The belt takes the short way across the yaw seam"), Motion.BodyRotation.AngularDistance(Across) < Gap);
		Motion.Hands[0].Grip = EClimbGrip::Free;
		Motion.FallSpeed = 300.;
		const FQuat Before = Motion.BodyRotation;
		Motion.FollowHead(Corner, 0., Dt);
		TestTrue(TEXT("Looking around in free fall leaves the tie-in alone"), Motion.BodyRotation.Equals(Before));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClimbCatchTurnTest, "TradDadVR.Climbing.Facing.RopeCatch",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FClimbCatchTurnTest::RunTest(const FString& Parameters)
{
	UWorld* World = ClimbTestWorld();
	if (!TestNotNull(TEXT("Run in game world"), World)) return false;
	TActorIterator<AClimbingCrag> Wall(World);
	if (!TestTrue(TEXT("Wall spawned"), bool(Wall))) return false;
	constexpr float Dt = 1.f / 90.f;
	FClimbMotion Motion;
	FClimbTracking Tracking;
	FClimbRope Rope;
	const FVector Raw(36., -20., 163.);
	const FVector Lean = Raw + FVector(-8., 13., -4.);
	Tracking.Update(Motion, true, Raw, -35.);
	Tracking.Update(Motion, true, Lean, 135.);
	const FTransform Before = Tracking.Calibration;
	const FQuat HeadYaw = FRotator(0., 135., 0.).Quaternion();
	const FVector Palm = Lean + FVector(-37., 14., -32.);
	const FVector Grip = Palm + FVector(0., 3., 1.);
	const FVector Head = Tracking.Head;
	FClimbInput Samples[2] = {{Before.TransformPosition(Palm), 0.f, true, Before.GetRotation(),
		Before.TransformVector(Grip - Palm)}, {}};
	Motion.Origin.Z = 560.;
	Motion.UnheldTime = .32f;
	Rope.AnchorClip = 0;
	Rope.Anchor = FVector(-20., 0., 520.);
	Rope.LeadLength = 200.;
	for (int32 I = 0; I < 3 * 90 && !Rope.bHanging; ++I)
	{
		const auto Next = Tracking.Climb(Motion, **Wall, Rope, Samples, Before.GetRotation() * HeadYaw, Dt);
		if (!TestTrue(TEXT("Protected drop stays in play"), Next == EClimbTransition::None)) return false;
		if (!Rope.bHanging && !TestTrue(TEXT("No rotation during free fall, even after payout stops"),
			Motion.IsFalling() && Rope.bLoaded && Tracking.Calibration.Equals(Before))) return false;
	}
	if (!TestTrue(TEXT("Rope arrests the drop"), Rope.bHanging && !Motion.IsFalling())) return false;
	const FVector Face = Wall->IntoFace(Motion.Origin + Head);
	const FTransform Caught = Tracking.Calibration;
	TestTrue(TEXT("The calibrated view and the belt face the local wall on the catch frame"),
		(Caught.GetRotation() * HeadYaw).GetAxisX().Equals(Face, .001) &&
		Motion.BodyRotation.GetAxisX().Equals(Face, .001) && Face.X > 0.);
	TestTrue(TEXT("The eyes stay still and the hand matches its new tracking space immediately"),
		Caught.TransformPosition(Lean).Equals(Head, .001) &&
		Motion.Hands[0].PalmWorld.GetLocation().Equals(Motion.Origin + Caught.TransformPosition(Palm), .001) &&
		Samples[0].Rotation.Equals(Caught.GetRotation(), .001) &&
		(Samples[0].Palm + Samples[0].GripOffset).Equals(Caught.TransformPosition(Grip), .001));
	Tracking.Drive(Motion, **Wall, 0., {}, 1., false, false, Dt);
	Tracking.Climb(Motion, **Wall, Rope, Samples, Caught.GetRotation(), Dt);
	TestTrue(TEXT("Hanging leaves the view free to look around without stick turns or another snap"),
		Rope.bHanging && Tracking.Calibration.Equals(Caught));

	Rope.Unload();
	Rope.Device.bMounted = true;
	Motion.UnheldTime = .32f;
	Tracking.Climb(Motion, **Wall, Rope, Samples, Caught.GetRotation(), Dt);
	TestTrue(TEXT("Sitting back for a rappel does not turn the view"),
		Rope.bHanging && Tracking.Calibration.Equals(Caught));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClimbWalkTest, "TradDadVR.Climbing.Walking",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FClimbWalkTest::RunTest(const FString& Parameters)
{
	UWorld* World = ClimbTestWorld();
	if (!TestNotNull(TEXT("Run in game world"), World)) return false;
	TActorIterator<AClimbingCrag> Wall(World);
	if (!TestTrue(TEXT("Wall spawned"), bool(Wall))) return false;
	const EClimbLevel Original = Wall->GetClimbLevel();
	ON_SCOPE_EXIT { Wall->SetClimbLevel(Original); };
	const FVector Head(0., 0., 163.);
	const FClimbInput Open[2] = {{{}, 0.f, true}, {}};
	constexpr float Dt = 1.f / 90.f;

	for (int32 Hz : {30, 72, 90, 120})
	{
		FClimbMotion Motion;
		FClimbTracking Tracking;
		const FVector Raw(25., -18., 163.);
		Tracking.Update(Motion, true, Raw, -37.);
		for (int32 I = 0; I < Hz; ++I)
			Tracking.Drive(Motion, **Wall, -37., {1., -1.}, 0., false, false, 1.f / Hz);
		const FVector Delta = Motion.Origin - FClimbMotion::Base;
		TestTrue(TEXT("Full diagonal input follows the calibrated view at 2.25 m/s"),
			FMath::IsNearlyEqual(Delta.Size2D(), 225., .001) && FMath::IsNearlyEqual(Delta.X, -Delta.Y, .001));
		const FVector Lean = Raw + FVector(18., 22., -7.);
		Tracking.Update(Motion, true, Lean, -37.);
		const FVector Eye = Motion.Origin + Tracking.Head;
		const FVector Palm = Lean + FVector(40., 0., -30.);
		const FVector Before = Tracking.Calibration.TransformPosition(Palm) - Tracking.Head;
		Tracking.Drive(Motion, **Wall, -37., {}, .45, false, false, 1.f / Hz);
		TestTrue(TEXT("A small nudge does not turn"), Motion.BodyRotation.IsIdentity());
		for (int32 I = 0; I < Hz; ++I)
		{
			Tracking.Drive(Motion, **Wall, -37., {}, 1., false, false, 1.f / Hz);
			Tracking.Update(Motion, true, Lean, -37.);
		}
		const FVector After = Tracking.Calibration.TransformPosition(Palm) - Tracking.Head;
		const FQuat Snap = FRotator(0., 30., 0.).Quaternion();
		TestTrue(TEXT("Holding the stick pivots the hands and belt 30 degrees once about the tracked eyes"),
			(Motion.Origin + Tracking.Head).Equals(Eye, .001) &&
			After.Equals(Snap.RotateVector(Before), .001) && Motion.BodyRotation.Equals(Snap, .001));
		Tracking.Drive(Motion, **Wall, -37., {}, .3, false, false, Dt);
		Tracking.Drive(Motion, **Wall, -37., {}, .8, false, false, Dt);
		Tracking.Drive(Motion, **Wall, -37., {}, .1, false, false, Dt);
		Tracking.Drive(Motion, **Wall, -37., {}, -.8, false, false, Dt);
		TestTrue(TEXT("Only a return to center arms the next snap"), Motion.BodyRotation.IsIdentity(.001));
		Tracking.Drive(Motion, **Wall, -37., {}, 0., false, false, Dt);
		Tracking.Drive(Motion, **Wall, -37., {0., 1.}, 1., false, false, .1f);
		TestTrue(TEXT("Walking on the snap follows the new heading"),
			(Motion.Origin + Tracking.Head).Equals(Eye + Snap.GetAxisX() * 22.5, .001));
	}

	FClimbMotion Motion;
	FClimbTracking Tracking;
	Tracking.Update(Motion, true, Head, 0.);
	Tracking.Drive(Motion, **Wall, 0., {.1, .1}, -.1, false, false, Dt);
	Tracking.Drive(Motion, **Wall, 0., {1., -1.}, 1., true, true, Dt);
	Tracking.Drive(Motion, **Wall, 0., {1., -1.}, 1., false, false, Dt);
	TestTrue(TEXT("Drift and size selection cannot move the player even on gear release"),
		Motion.Origin.Equals(FClimbMotion::Base) && Motion.BodyRotation.IsIdentity());
	Tracking.Drive(Motion, **Wall, 0., {}, 0., false, false, Dt);
	// Sample the existing response curve over 100 ms, including the dead zone.
	auto CheckTravel = [&](double Stick, double ExpectedCm)
	{
		const FVector Start = Motion.Origin;
		Tracking.Drive(Motion, **Wall, 90., {0., Stick}, 0., false, false, .1f);
		TestTrue(FString::Printf(TEXT("%.2f stick moves %.3f cm along the view"), Stick, ExpectedCm),
			(Motion.Origin - Start).Equals(FVector(0., ExpectedCm, 0.), .001));
	};
	CheckTravel(.18, 0.);
	CheckTravel(.25, 1.130);
	CheckTravel(.5, 6.371);
	CheckTravel(.75, 13.494);
	CheckTravel(1., 22.5);
	Motion.Place(false);
	for (int32 I = 0; I < 60; ++I)
		Tracking.Drive(Motion, **Wall, 0., {0., 1.}, 0., false, false, Dt);
	TestTrue(TEXT("Walking respects eye clearance at the crack"), Motion.Origin.X <= -21. && Motion.Origin.X > -24.);
	const double Approach = Motion.Origin.X;
	Motion.Walk(**Wall, Head, FVector(8., 8., 0.));
	TestTrue(TEXT("Diagonal motion can slide along the rock"),
		Motion.Origin.X >= Approach && Motion.Origin.X <= -21. && Motion.Origin.Y > 7.);
	Motion.Place(false);
	FClimbInput Gripping[2] = {{{44., -31., 132.}, 1.f, true, FRotator(59., 0., 0.).Quaternion()}, {}};
	Motion.Step(**Wall, Gripping, Head, Dt);
	Tracking.Drive(Motion, **Wall, 0., {0., -1.}, 1., false, false, Dt);
	TestTrue(TEXT("A planted hand blocks walking and turning even at the base"),
		Motion.Hands[0].IsHolding() && Motion.Origin.Equals(FClimbMotion::Base) && Motion.BodyRotation.IsIdentity());
	Motion.Step(**Wall, Open, Head, Dt);
	Tracking.Drive(Motion, **Wall, 0., {0., -1.}, 1., false, false, Dt);
	TestTrue(TEXT("A stick held through release cannot queue a turn"),
		Motion.CanWalk() && Motion.Origin.Equals(FClimbMotion::Base) && Motion.BodyRotation.IsIdentity());
	Motion.Place(false);
	Motion.Origin.Z = 270.;
	Tracking.Drive(Motion, **Wall, 0., {}, 0., false, false, Dt);
	Tracking.Drive(Motion, **Wall, 0., {0., -1.}, 1., false, false, Dt);
	TestTrue(TEXT("No locomotion during a handoff"), Motion.Origin.X == -50. && Motion.BodyRotation.IsIdentity());
	Motion.Step(**Wall, Open, Head, .4f);
	const FVector Air = Motion.Origin;
	Tracking.Drive(Motion, **Wall, 0., {0., -1.}, 1., false, false, Dt);
	TestTrue(TEXT("Sticks have no effect in free fall"), Motion.IsFalling() && Motion.Origin.Equals(Air));
	Motion.Place(false);
	Motion.Landing = Wall->StandingBase(0);
	Motion.Stand();
	Tracking.Drive(Motion, **Wall, 0., {}, 0., false, false, Dt);
	Tracking.Drive(Motion, **Wall, 0., {0., -1.}, 0., false, false, .1f);
	TestTrue(TEXT("Full stick on a ledge moves at 67.5 cm/s"),
		(Motion.Origin - Motion.Landing).Equals(FVector(-6.75, 0., 0.), .001));
	for (int32 I = 0; I < 150; ++I)
	{
		Motion.Walk(**Wall, Head, FVector(-.5, 0., 0.));
		Motion.Step(**Wall, Open, Head, Dt);
	}
	TestTrue(TEXT("The stick stops on the lip without using the physical lean allowance"),
		Motion.bOnLedge && Motion.EdgeWarning > .18f &&
		FMath::IsNearlyZero(Wall->LedgeOverhang(Motion.Landing, Motion.Origin), .51));

	FCragWalk Obstacle;
	Obstacle.Block(FVector(-89., 85., 3.), 38.f);
	TestTrue(TEXT("Trunk clearance crosses cell boundaries"), Obstacle.Blocked(FVector(-106., 110., 0.)) &&
		!Obstacle.Blocked(FVector(-136., 110., 0.)));
	for (EClimbLevel Level : {EClimbLevel::Hallinden, EClimbLevel::BirchSlab, EClimbLevel::RavensEdge})
	{
		Wall->SetClimbLevel(Level);
		Motion.Place(false);
		Motion.Stamina = 10.f;
		double Excursion = 0.;
		for (int32 I = 0; I < 350; ++I)
		{
			Motion.Walk(**Wall, Head, FVector(-5., 0., 0.));
			Motion.Step(**Wall, Open, Head, 1.f / 30.f);
			Excursion = FMath::Max(Excursion, FMath::Abs(Motion.Origin.Z));
			if (!TestTrue(TEXT("Walking follows the valley without a fall or hover"),
				Motion.CanWalk() && FMath::IsNearlyEqual(Motion.Origin.Z, Wall->GroundHeight(Motion.Origin), .001)))
				return false;
		}
		TestTrue(TEXT("Walk 17.5 m down the open approach and recover on uneven ground"),
			Motion.Origin.X == -1800. && Excursion > 1. && Motion.Stamina > 75.f);
		const FVector Rest = Motion.Origin;
		Tracking.RequestRecenter();
		Tracking.Update(Motion, true, Head, 0.);
		Tracking.Update(Motion, true, Head, 45.);
		TestTrue(TEXT("Recentring on a slope keeps the walked position and support"),
			Motion.Origin.Equals(Rest) && Motion.CanWalk());
		for (int32 I = 0; I < 350; ++I) Motion.Walk(**Wall, Head, FVector(5., 0., 0.));
		TestTrue(TEXT("Walk back to the starting holds"), Motion.Origin.Equals(FClimbMotion::Base));
		Motion.Landing = Wall->RimAt(0.) + FVector(110., 0., 0.);
		Motion.Place(true);
		const FVector Summit = Motion.Origin;
		Tracking.OnPlacement();
		Tracking.Update(Motion, true, Head, 0.);
		TestTrue(TEXT("Headset calibration after topping out keeps the summit"), Motion.Origin.Equals(Summit));
		for (int32 I = 0; I < 30; ++I) Motion.Walk(**Wall, Head, FVector(2., 0., 0.));
		TestTrue(TEXT("The summit supports walking on the cap"),
			Motion.Origin.X > Summit.X + 50. && FMath::Abs(Motion.Origin.Z - Summit.Z) < 15.);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGripWarningTest, "TradDadVR.Climbing.GripWarning",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FGripWarningTest::RunTest(const FString& Parameters)
{
	for (int32 Hz : {30, 45, 90, 120})
	{
		const float Dt = 1.f / Hz;
		FGripWarning Left, Right;
		int32 Pulses = 0;
		bool bActive = false;
		for (int32 Frame = 0; Frame < Hz; ++Frame)
		{
			const auto Value = Left.Update(true, Frame ? .4f : .41f, .4f, Dt);
			const bool bOn = Value.Get(0.f) > 0.f;
			if (bOn && !bActive) ++Pulses;
			bActive = bOn;
		}
		TestTrue(TEXT("Exactly two pulses on crossing into two marks"), Pulses == 2 && !bActive);
		TestFalse(TEXT("Recovering through two marks has no warning"), Left.Update(true,.3f,.41f,Dt).IsSet());
		TestTrue(TEXT("Last mark overrides a heartbeat immediately"), Left.Update(true,.41f,.4f,Dt).IsSet() &&
			Left.Update(true,.4f,.2f,Dt).Get(0.f) > 0.f);
		for (int32 Frame = 0; Frame < 2 * Hz; ++Frame)
			if (Left.Update(true,.2f,.19f,Dt).Get(0.f) <= 0.f) return false;
		TestFalse(TEXT("The other hand stays quiet"), Right.Update(true,.8f,.7f,Dt).IsSet());
		TestFalse(TEXT("Losing the hold cancels the buzz"), Left.Update(false,.1f,0.f,Dt).IsSet());
		TestFalse(TEXT("A fresh grip has no stale pulse"), Left.Update(true,.7f,.7f,Dt).IsSet());
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClimbTechniqueTest, "TradDadVR.Climbing.RestTechnique",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FClimbTechniqueTest::RunTest(const FString& Parameters)
{
	UWorld* World = ClimbTestWorld();
	if (!TestNotNull(TEXT("Run in game world"), World)) return false;
	TActorIterator<AClimbingCrag> Wall(World);
	if (!TestTrue(TEXT("Wall spawned"), bool(Wall))) return false;
	const FVector Head(0., 0., 163.);
	auto Settle = [&](int32 Skill, float Terrain, float Quality, double Runout, float Courage, float Time,
		float OtherQuality = -1.f, double Reach = 52.)
	{
		FClimbMotion M;
		M.bUseSkills = true;
		M.Technique = Skill;
		M.SetBoldness(Courage);
		M.Place(false);
		M.Origin = {-200., 0., 850.};
		M.Stamina = 50.f;
		FClimbRope Rope;
		Rope.AnchorClip = 1;
		Rope.Confidence = 1.f;
		Rope.Anchor = FClimbRope::Tie(M.Origin + Head, M.BodyRotation) - FVector(0.,0.,Runout);
		FClimbInput Samples[2];
		for (int32 I : {0, 1})
		{
			auto& Arm = M.Hands[I];
			Arm.Grip = EClimbGrip::Ledge;
			Arm.LastGrip = {Reach, I ? 18. : -18., 160.};
			Arm.Contact.Quality = I && OtherQuality >= 0.f ? OtherQuality : Quality;
			Arm.TerrainLoad = Terrain;
			Arm.BeginPull(M.Origin.Z, -3.);
			Samples[I] = {Arm.LastGrip, 1.f, true};
		}
		for (int32 J = 0; J < FMath::RoundToInt(90.f * Time); ++J)
			M.Step(**Wall, Samples, Head, 1.f / 90.f, &Rope);
		const bool bRest = M.IsResting();
		if (bRest)
		{
			TestTrue(TEXT("Rest restores stamina without standing"), M.Stamina > 50.f && !M.HasFooting());
			Samples[0].Squeeze = 0.f;
			M.Step(**Wall, Samples, Head, 1.f / 90.f, &Rope);
			TestFalse(TEXT("Losing one hand ends a brace immediately"), M.IsResting());
		}
		return bRest;
	};
	for (int32 Skill = 1; Skill <= 5; ++Skill)
	{
		TestEqual(TEXT("Vertical jugs"), Settle(Skill, 1.f, .85f, 0., 1.f, 3.f), Skill >= 3);
		TestEqual(TEXT("Vertical crimps"), Settle(Skill, 1.f, .35f, 0., 1.f, 3.f), Skill >= 4);
		TestEqual(TEXT("Steep jugs"), Settle(Skill, 1.65f, .85f, 0., 1.f, 3.f), Skill == 5);
		TestFalse(TEXT("Poor roof holds"), Settle(Skill, 1.65f, .35f, 0., 1.f, 3.f));
	}
	TestTrue(TEXT("A great hold can offset a poor second grip"), Settle(3, 1.f, .95f, 0., 1.f, 3.f, .32f));
	TestFalse(TEXT("Locking off makes a marginal stance too tiring"), Settle(3, 1.f, .50f, 0., 1.f, 3.f, .50f, 28.));
	TestTrue(TEXT("Extending the same arms finds a rest"), Settle(3, 1.f, .50f, 0., 1.f, 3.f, .50f, 70.));
	TestTrue(TEXT("Good holds work on a gentle slab before vertical"), Settle(2, .70f, .85f, 0., 1.f, 3.f));
	TestTrue(TEXT("A moderate overhang can work before roofs"), Settle(4, 1.32f, .8f, 0., 1.f, 3.f));
	TestFalse(TEXT("Stress rules out marginal stances even after waiting"), Settle(3, 1.f, .65f, 400., 1.f, 5.f));
	TestFalse(TEXT("Stress delays a good rest"), Settle(5, 1.f, .85f, 400., 1.f, 1.6f));
	TestTrue(TEXT("Boldness settles earlier at the same height"), Settle(5, 1.f, .85f, 400., 2.f, 1.6f));
	TestFalse(TEXT("Panic prevents even expert rests"), Settle(5, 1.f, .85f, 1800., 2.f, 4.f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClimbFootTest, "TradDadVR.Climbing.FootRests",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FClimbFootTest::RunTest(const FString& Parameters)
{
	UWorld* World = ClimbTestWorld();
	if (!TestNotNull(TEXT("Run in game world"), World)) return false;
	TActorIterator<AClimbingCrag> Wall(World);
	if (!TestTrue(TEXT("Wall spawned"), bool(Wall))) return false;
	const auto Level = Wall->GetClimbLevel();
	ON_SCOPE_EXIT { Wall->SetClimbLevel(Level); };
	Wall->SetClimbLevel(EClimbLevel::Hallinden);
	const FVector Head(0., 0., 163.);
	constexpr float Dt = 1.f / 90.f;
	// Find both kinds of stance on the actual fine wall. Exercise the
	// motion solver without depending on a particular finger pose.
	bool Tried[3] = {}, bTestedHighStep = false;
	for (const auto& Line : FClimbCrack::All(EClimbLevel::Hallinden))
	{
		int32 Counts[4] = {};
		for (double H = Line.BaseZ + 280.; H < Line.Height - 300.; H += 20.)
		{
			FVector Feet = Line.Point(H) - FVector(46., 0., 0.);
			Feet.X = FMath::Min(Feet.X, Wall->FaceDepth(Feet + Head) - 25.);
			const auto Support = Wall->FootSupport(Feet);
			++Counts[int32(Support)];
			if (Wall->FootSupport(Feet, true) == EClimbRest::Brace)
			{
				++Counts[3];
				if (!bTestedHighStep && &Line == &FClimbCrack::All(EClimbLevel::Hallinden).Last())
				{
					FClimbMotion M;
					M.Origin = Feet;
					M.Stamina = 30.f;
					FClimbInput Samples[2];
					for (int32 I : {0, 1})
					{
						auto& Hand = M.Hands[I];
						Hand.Grip = EClimbGrip::HandJam;
						Hand.LastGrip = {42., 0., I ? 165. : 140.};
						Hand.Contact.Point = Line.Point(H + Hand.LastGrip.Z);
						Hand.Contact.Quality = Hand.Purchase = .78f;
						Hand.BeginPull(H, Hand.LastGrip.Z - Head.Z);
						Samples[I] = {Hand.LastGrip, 1.f, true};
					}
					for (int32 J = 0; J < 198; ++J)
					{
						const double Lean = J < 60 ? 10. * FMath::Sin(UE_PI * J / 60.) : 0.;
						M.Step(**Wall, Samples, Head + FVector(0., Lean, 0.), Dt);
						if (J == 80) TestTrue(TEXT("Looking around with two jams still settles on I Tredje Hand"), M.IsResting());
					}
					TestTrue(TEXT("A single good step and two jams refill the cuff"), M.Stamina > 34.f && !M.CanWalk());
					Samples[0].Squeeze = 0.f;
					M.Step(**Wall, Samples, Head, Dt);
					TestFalse(TEXT("Losing the second balancing hand ends a high step"), M.IsResting());
					bTestedHighStep = true;
				}
			}
			if (Tried[int32(Support)]) continue;
			Tried[int32(Support)] = true;
			if (Support != EClimbRest::None)
			{
				for (int32 Skill : {1,2})
				for (float Terrain : {.68f, 1.f, 1.65f})
				{
					FClimbMotion Balance;
					Balance.bUseSkills = true;
					Balance.Technique = Skill;
					Balance.Origin = Feet;
					FClimbRope Rope;
					Rope.AnchorClip = 0;
					Rope.Anchor = FClimbRope::Tie(Feet + Head, Balance.BodyRotation);
					Rope.Confidence = 1.f;
					auto& Arm = Balance.Hands[0];
					Arm.Grip = EClimbGrip::Ledge;
					Arm.TerrainLoad = Terrain;
					Arm.Contact.Quality = .9f;
					Arm.LastGrip = {50.,-18.,155.};
					Arm.BeginPull(H, -8.);
					FClimbInput Hold[2] = {{Arm.LastGrip,1.f,true},{}};
					for (int32 J = 0; J < 140; ++J) Balance.Step(**Wall, Hold, Head, Dt, &Rope);
					const bool bShelf = Support == EClimbRest::Shelf;
					TestEqual(TEXT("Technique and slope gate a real step"), Balance.IsResting(),
						Terrain < 1.f ? Skill >= 2 || bShelf : Terrain == 1.f && Skill >= 2 && bShelf);
				}
			}
			FClimbMotion M;
			M.Origin = Feet;
			M.Stamina = 52.f;
			auto& Hand = M.Hands[0];
			Hand.Grip = EClimbGrip::Ledge;
			Hand.LastGrip = {50., -18., 155.};
			Hand.Contact.Point = Feet + Hand.LastGrip;
			Hand.Contact.Quality = .92f;
			Hand.BeginPull(H, -8.);
			FClimbInput Samples[2] = {{Hand.LastGrip, 1.f, true}, {}};
			auto Step = [&]() { M.Step(**Wall, Samples, Head, Dt); };
			for (int32 J = 0; J < 90; ++J) Step();
			TestTrue(TEXT("No recovery while passing a ledge"), !M.IsResting() && M.Stamina < 52.f);
			const float Before = M.Stamina;
			for (int32 J = 0; J < 145; ++J) Step();
			if (Support == EClimbRest::None)
			{
				TestTrue(TEXT("A motionless hang still costs stamina"), !M.IsResting() && M.Stamina < Before);
				continue;
			}
			TestTrue(TEXT("Foot rests recharge after settling, without enabling a walk"),
				M.IsResting() && M.Stamina > Before + 3.f && !M.HasFooting());
			const auto Resting = M;
			Samples[0].Palm.Z -= 12.;
			Step();
			TestFalse(TEXT("Pulling off the stance ends recovery"), M.IsResting());
			M = Resting;
			Samples[0].Squeeze = 0.f;
			for (int32 J = 0; J < 39; ++J) Step();
			TestTrue(TEXT("Letting go of natural rests starts a fall"), !M.IsResting() && M.IsFalling());
		}
		AddInfo(FString::Printf(TEXT("Foot samples at %.0f: %d blank, %d shelf, %d opposing, %d extra with good hands"),
			Line.Y, Counts[0] - Counts[3], Counts[1], Counts[2], Counts[3]));
	}
	TestTrue(TEXT("Found a high step on I Tredje Hand"), bTestedHighStep);
	TestTrue(TEXT("Real blank rock, wide treads and paired edges"), Tried[0] && Tried[1] && Tried[2]);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClimbStaminaTest, "TradDadVR.Climbing.Stamina",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FClimbStaminaTest::RunTest(const FString& Parameters)
{
	UWorld* World = ClimbTestWorld();
	if (!TestNotNull(TEXT("Run in game world"), World)) return false;
	TActorIterator<AClimbingCrag> Wall(World);
	if (!TestTrue(TEXT("Wall spawned"), bool(Wall))) return false;
	const FVector Head(0., 0., 163.);
	constexpr float Dt = 1.f / 90.f;
	// Isolate each cost by starting with the same planted edge. Move the
	// controller down by the same total distance at two different speeds.
	auto Cost = [&](float Quality, double Reach, int32 Frames, double Travel, bool bRebase = false)
	{
		FClimbMotion Motion;
		Motion.Origin.Z = 180.;
		Motion.bRebaseGrips = bRebase;
		FClimbAnchor& Hand = Motion.Hands[0];
		Hand.Grip = EClimbGrip::Ledge;
		Hand.Contact.Point = FVector(0., -18., 350.);
		Hand.Contact.Quality = Quality;
		Hand.LastGrip = FVector(Reach, -18., 163. + Travel);
		Hand.BeginPull(Motion.Origin.Z, Travel);
		FClimbInput Samples[2] = {{Hand.LastGrip, 1.f, true}, {}};
		for (int32 I = 0; I < Frames; ++I)
		{
			Samples[0].Palm.Z -= Travel / Frames;
			Motion.Step(**Wall, Samples, Head, Dt);
		}
		return 100.f - Motion.Stamina;
	};
	TestTrue(TEXT("Extended arm saves stamina on the same hold"), Cost(.5f, 68., 90, 0.) < Cost(.5f, 27., 90, 0.));
	TestTrue(TEXT("Poor purchase costs more even when motionless"), Cost(.2f, 55., 90, 0.) > Cost(.9f, 55., 90, 0.));
	TestTrue(TEXT("Controlled pull costs less than a dynamic pull"), Cost(.5f, 50., 54, 36.) < Cost(.5f, 50., 15, 36.));
	TestTrue(TEXT("No burst from a recenter or a rejected tracking jump"),
		FMath::IsNearlyEqual(Cost(.5f, 68., 1, 15., true), Cost(.5f, 68., 1, 0.)) &&
		FMath::IsNearlyEqual(Cost(.5f, 68., 1, 40.), Cost(.5f, 68., 1, 0.)));

	FClimbMotion Rest;
	Rest.Stamina = 35.f;
	Rest.SetMaxStamina(160.f);
	TestTrue(TEXT("Capacity changes preserve the fraction"), FMath::IsNearlyEqual(Rest.Stamina, 56.f));
	Rest.SetMaxStamina(0.f);
	Rest.Place(false);
	TestEqual(TEXT("Respawn refills the configured capacity"), Rest.Stamina, 160.f);
	Rest.Stamina = 50.f;
	FClimbInput Free[2] = {{{}, 0.f, true}, {}};
	Rest.Origin.Z = 200.;
	Rest.Step(**Wall, Free, Head, .2f);
	TestEqual(TEXT("No stamina from the handoff grace period"), Rest.Stamina, 50.f);
	Rest.Origin.Z = 0.;
	Rest.Step(**Wall, Free, Head, 1.f);
	TestEqual(TEXT("Standing at the base replenishes points"), Rest.Stamina, 56.f);

	auto HoldTime = [](float Reserve, float Quality)
	{
		FClimbAnchor Hand;
		Hand.Grip = EClimbGrip::Ledge;
		Hand.Contact.Quality = Quality;
		int32 Frames = 0;
		while (Hand.IsHolding() && Frames < 1800)
		{
			Hand.UpdateGrip(false, Reserve, 1.f / 90.f);
			++Frames;
		}
		return Frames;
	};
	TestTrue(TEXT("Tired arms give out sooner on the same edge"), HoldTime(.2f, .22f) < HoldTime(1.f, .22f));
	TestTrue(TEXT("An empty reserve leaves time to act, but even a jug eventually slips"),
		HoldTime(0.f, 1.f) > 90 && HoldTime(0.f, 1.f) < 1800);

	// Catch on the real central seam of each crag, away from ledges.
	const EClimbLevel Original = Wall->GetClimbLevel();
	ON_SCOPE_EXIT { Wall->SetClimbLevel(Original); };
	auto Load = [&](EClimbLevel Level)
	{
		Wall->SetClimbLevel(Level);
		const FClimbCrack& Crack = FClimbCrack::Nearest(0., Level);
		for (double Z = 345.; Z <= 435.; Z += 5.)
		{
			const FVector Mouth = Crack.Point(Z);
			FClimbMotion Motion;
			Motion.Origin = Mouth - FVector(50., 0., 158.);
			const FVector2D Edges = Crack.Section(Mouth.X + 1.5, Z);
			const FRotator Pose = Edges.Y - Edges.X >= 6. ? FRotator(70., 0., 0.) : FRotator(19., 0., -90.);
			FClimbInput Samples[2] = {{{55., 0., 158.}, 1.f, true, Pose.Quaternion()}, {}};
			Motion.Step(**Wall, Samples, Head, Dt);
			if (Motion.Hands[0].IsHandOrFistJam()) return Motion.Hands[0].TerrainLoad;
		}
		AddError(TEXT("No jam for the terrain sample"));
		return 1.f;
	};
	const float Slab = Load(EClimbLevel::BirchSlab);
	const float Vertical = Load(EClimbLevel::Hallinden);
	const float Overhang = Load(EClimbLevel::RavensEdge);
	TestTrue(TEXT("Slab, vertical and overhang progressively load the arms"), Slab < Vertical && Vertical < Overhang);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClimbShakeOutTest, "TradDadVR.Climbing.ShakeOut",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FClimbShakeOutTest::RunTest(const FString& Parameters)
{
	UWorld* World = ClimbTestWorld();
	if (!TestNotNull(TEXT("Run in game world"), World)) return false;
	TActorIterator<AClimbingCrag> Wall(World);
	if (!TestTrue(TEXT("Wall spawned"), bool(Wall))) return false;
	const FVector Head(0., 0., 163.);

	// Shake one hand while hanging from the other. Compare with the
	// identical climb with a motionless free hand at the same height.
	for (int32 Hz : {30, 72, 90, 120})
	for (int32 I : {0, 1})
	{
		FClimbMotion Motion;
		Motion.Origin.Z = 180.;
		Motion.Hands[I].GripStrength = 0.f;
		FClimbAnchor& Support = Motion.Hands[1 - I];
		Support.Grip = EClimbGrip::Ledge;
		Support.Contact.Point = FVector(0., I ? -18. : 18., 350.);
		Support.Contact.Quality = .3f;
		Support.LastGrip = Support.Contact.Point - Motion.Origin;
		Support.BeginPull(Motion.Origin.Z, Support.LastGrip.Z - Head.Z);
		FClimbMotion Still = Motion;
		FClimbInput Samples[2];
		Samples[1 - I] = {Support.LastGrip, 1.f, true};
		const FVector Hip(10., I ? 24. : -24., 101.);
		const FVector Axis = I ? FVector::UpVector : FVector::RightVector;
		for (int32 Frame = 0; Frame < Hz; ++Frame)
		{
			Samples[I] = {Hip, 0.f, true};
			Still.Step(**Wall, Samples, Head, 1.f / Hz);
			Samples[I].Palm += Axis * (5. * FMath::Sin(6. * UE_DOUBLE_PI * Frame / Hz));
			Motion.Step(**Wall, Samples, Head, 1.f / Hz);
		}
		TestTrue(TEXT("A free hand recovers ten percent per second at rest"),
			FMath::IsNearlyEqual(Still.Hands[I].GripStrength, .10f, .001f));
		TestTrue(FString::Printf(TEXT("Low strokes on hand %d at %d Hz restore about 38%% in the first second"), I, Hz),
			Motion.Hands[I].ShakeOut.IsActive() && FMath::IsNearlyEqual(Motion.Hands[I].GripStrength, .38f, .025f));
		TestTrue(TEXT("Shaking changes neither support nor shared stamina"),
			Support.IsHolding() && Support.GripStrength == Still.Hands[1 - I].GripStrength &&
			Motion.Origin.Equals(Still.Origin) && Motion.Stamina == Still.Stamina);
	}

	constexpr float Dt = 1.f / 90.f;
	const FVector Low(10., -24., 101.);
	auto Exercise = [&](FClimbInput Hand, double Amplitude, double Hz, int32 Frames = 90)
	{
		FClimbMotion Motion;
		Motion.Hands[0].GripStrength = 0.f;
		for (int32 Frame = 0; Frame < Frames; ++Frame)
		{
			FClimbInput Samples[2] = {Hand, {}};
			Samples[0].Palm.Y += Amplitude * FMath::Sin(2. * UE_DOUBLE_PI * Hz * Frame * Dt);
			Motion.Step(**Wall, Samples, Head, Dt);
		}
		return Motion;
	};
	const FClimbInput Free{Low, 0.f, true};
	auto Passive = [&](FClimbInput Hand, double Amplitude, double Hz)
	{
		return FMath::IsNearlyEqual(Exercise(Hand, Amplitude, Hz).Hands[0].GripStrength, .10f, .001f);
	};
	FClimbInput Busy = Free;
	Busy.bUsingGear = true;
	TestTrue(TEXT("Tracking noise and slow movements give no bonus"),
		Passive(Free, .6, 9.) && Passive(Free, 18., .5));
	TestTrue(TEXT("One quick reach to the hip and back is insufficient"),
		FMath::IsNearlyEqual(Exercise(Free, 12., 3., 16).Hands[0].GripStrength, .10f * 16 * Dt, .001f));
	TestTrue(TEXT("Small repeated strokes restore a completely exhausted hand in under 2.5 seconds"),
		Exercise(Free, 2.5, 3., 220).Hands[0].GripStrength == 1.f);
	TestTrue(TEXT("Two shakes per second also sustain the boost"),
		Exercise(Free, 5., 2., 135).Hands[0].GripStrength > .5f);
	TestTrue(TEXT("No bonus at chest height, while squeezing, or while handling gear or rope"),
		Passive({Low + FVector(0., 0., 40.), 0.f, true}, 5., 3.) &&
		Passive({Low, 1.f, true}, 5., 3.) && Passive(Busy, 5., 3.));

	const FClimbMotion Active = Exercise(Free, 5., 3.);
	auto Interrupted = [&](FClimbInput Hand, bool bRebase = false)
	{
		FClimbMotion Motion = Active;
		Motion.bRebaseGrips = bRebase;
		FClimbInput Samples[2] = {Hand, {}};
		Motion.Step(**Wall, Samples, Head, Dt);
		return !Motion.Hands[0].ShakeOut.IsActive();
	};
	TestTrue(TEXT("Lifting the arm or picking up gear stops the boost immediately"),
		Interrupted({Low + FVector(0., 0., 25.), 0.f, true}) && Interrupted(Busy));
	TestTrue(TEXT("Tracking loss, jumps and recentering clear gesture history"),
		Interrupted({}) && Interrupted({Low + FVector(0., 36., 0.), 0.f, true}) && Interrupted(Free, true));
	FClimbMotion Rest = Active;
	FClimbInput Open[2] = {Free, {}};
	for (int32 Frame = 0; Frame < 30; ++Frame) Rest.Step(**Wall, Open, Head, Dt);
	TestFalse(TEXT("Holding the arm low without shaking loses the bonus"), Rest.Hands[0].ShakeOut.IsActive());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClimbFingerEntryTest, "TradDadVR.Climbing.FingerEntry",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FClimbFingerEntryTest::RunTest(const FString& Parameters)
{
	// Sweep real two- and four-finger sections, including an uphill approach
	// and a controller that is not quite edge-on to the slot.
	for (bool bLeft : {false, true})
	for (bool bDown : {false, true})
	{
		const double Side = bLeft ? -1. : 1.;
		const double Roll = Side * (bDown ? -90. : 90.);
		int32 Entered = 0, Attempts = 0;
		for (float Z : {115.f, 440.f, 765.f})
		for (double Pitch : {-10., 12., 32.})
		for (double Yaw : {-20., 0., 20.})
		for (double Tilt : {-24., 0., 24.})
		for (double Across : {-.9, 0., .9})
		{
			++Attempts;
			const FVector2D Edges = FClimbCrack::Nearest(0.).Section(1.5f, Z);
			const FVector Start(-6., .5 * (Edges.X + Edges.Y) + Across, Z);
			const FTransform Raw(FRotator(Pitch, Yaw, Roll + Tilt), Start);
			FTransform Palm = Raw;
			FClimbContact Hit;
			if (FClimbingHand::MeasureJam(Palm, bLeft, EClimbGrip::Free, Hit) != EClimbGrip::FingerJam) continue;
			const FVector Wrist(-FClimbingHand::WristToPalmCm, 0., 0.);
			TestTrue(TEXT("Insertion preserves the tracked wrist and thumb direction"),
				Palm.TransformPosition(Wrist).Equals(Raw.TransformPosition(Wrist), .001) &&
				Hit.bThumbDown == bDown && Hit.FingerCount >= 2 && Hit.DepthCm > 0.f);
			++Entered;
		}
		AddInfo(FString::Printf(TEXT("Finger entry left %d down %d: %d / %d"), bLeft, bDown, Entered, Attempts));
		TestTrue(TEXT("Most angled approaches can feed at least two fingers"), Entered >= Attempts * .95);
		const FVector2D Gap = FClimbCrack::Nearest(0.).Section(1.5f, 115.f);
		const FVector Centre(-6., .5 * (Gap.X + Gap.Y), 115.);
		FClimbContact Hit;
		FTransform Steep(FRotator(53., 5., Roll), Centre);
		TestTrue(TEXT("The wrist can flex into an uphill insertion"),
			FClimbingHand::MeasureJam(Steep, bLeft, EClimbGrip::Free, Hit) == EClimbGrip::FingerJam &&
			Hit.bThumbDown == bDown);
		for (FTransform Miss : {FTransform(FRotator(0., 0., 0.), Centre),
			FTransform(FRotator(0., 65., Roll), Centre),
			FTransform(FRotator(5., 0., Roll), Centre + FVector(0., 5., 0.)),
			FTransform(FRotator(5., 0., Roll), Centre - FVector(8., 0., 0.))})
		{
			const FTransform Raw = Miss;
			TestTrue(TEXT("A flat palm, sideways hand or distant miss cannot get drawn into the crack"),
				FClimbingHand::MeasureJam(Miss, bLeft, EClimbGrip::Free, Hit) == EClimbGrip::Free && Miss.Equals(Raw));
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClimbFingerLockTest, "TradDadVR.Climbing.FingerLock.Wall",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FClimbFingerLockTest::RunTest(const FString& Parameters)
{
	UWorld* World = ClimbTestWorld();
	if (!TestNotNull(TEXT("Run in the game world"), World)) return false;
	TActorIterator<AClimbingCrag> Wall(World);
	if (!TestTrue(TEXT("Wall has spawned"), bool(Wall))) return false;

	// Rotate the actual handle about its centre. The OpenXR palm offset
	// swings up or down even if the player keeps the grip perfectly level.
	for (int32 I : {0, 1})
	for (bool bDown : {false, true})
	{
		const double Side = I ? 1. : -1.;
		int32 Locks = 0, Attempts = 0, Premature = 0, Entered = 0, Turned = 0;
		for (float Z : {115.f, 440.f, 765.f})
		for (double Pitch : {-8., 14., 31.})
		for (double Yaw : {-17., 17.})
		for (double Tilt : {-22., 0., 22.})
		for (double Direction : {-1., 1.})
		{
			++Attempts;
			FClimbMotion Motion;
			FClimbInput Samples[2] = {};
			const FClimbAnchor& Hand = Motion.Hands[I];
			const FVector Start = Wall->CrackPoint(Z) - Motion.Origin + FVector(-5.8, .5 * Side, 0.);
			const double Roll = Side * (bDown ? -90. : 90.) + Tilt;
			const FQuat Initial = FRotator(Pitch, Yaw, Roll).Quaternion();
			const FVector Grip = Start - Initial.GetAxisZ() * 3.;
			auto Move = [&](double Turn, double Drop)
			{
				const FQuat Pose = FRotator(Pitch, Yaw, Roll + Direction * Turn).Quaternion();
				const FQuat Q = FRotationMatrix::MakeFromXY(-Side * Pose.GetAxisY(), Side * Pose.GetAxisZ()).ToQuat();
				const FTransform Controller(Q, Grip - FVector::UpVector * Drop);
				Samples[I] = FClimbInput::FromController(Controller, Controller, !I, 1.f);
				Motion.Step(**Wall, Samples, FVector(0., 0., Z), 1.f / 90.f);
			};
			Move(0., 0.);
			Entered += Hand.Preview == EClimbGrip::FingerJam && Hand.Contact.bThumbDown == bDown;
			const FQuat Inserted = Hand.PalmWorld.GetRotation();
			for (int32 Frame = 1; Frame <= 16; ++Frame) Move(2. * Frame, 0.);
			Premature += Hand.IsHolding();
			Turned += Hand.Contact.FingerTwist >= .95f && Hand.Contact.FingerLock == 0.f &&
				Inserted.AngularDistance(Hand.PalmWorld.GetRotation()) > FMath::DegreesToRadians(8.);
			for (int32 Frame = 1; Frame <= 16 && !Hand.IsHolding(); ++Frame) Move(32., .25 * Frame);
			Locks += Hand.Grip == EClimbGrip::FingerJam && Hand.Contact.bThumbDown == bDown && Motion.Origin.Z == 0.;
		}
		AddInfo(FString::Printf(TEXT("Finger lock left %d down %d: %d / %d (%d inserted, %d premature)"),
			!I, bDown, Locks, Attempts, Entered, Premature));
		TestTrue(TEXT("A visible twist and tactile cue precede the drop"), Turned >= Attempts * .95);
		TestTrue(TEXT("Controller motion sets both two- and four-finger locks"), Locks >= Attempts * .95);
		TestEqual(TEXT("Turning a level grip cannot fake a drop"), Premature, 0);

		// Follow the wrist continuously from outside the seam. A gentle
		// roll on the way in should still allow full insertion. Then drop
		// the elbow through a large arc with only incidental roll.
		FClimbMotion Motion;
		FClimbInput Samples[2] = {};
		const FClimbAnchor& Hand = Motion.Hands[I];
		const FVector Slot = Wall->CrackPoint(440.f) - Motion.Origin;
		const double Roll = Side * (bDown ? -90. : 90.);
		auto Reach = [&](double X, double Drop, double Pitch, double Turn)
		{
			Samples[I] = {Slot + FVector(X, 0., -Drop), 1.f, true, FRotator(Pitch, 0., Roll + Turn).Quaternion()};
			Motion.Step(**Wall, Samples, FVector(0., 0., 440.), 1.f / 90.f);
		};
		for (int32 Frame = 0; Frame <= 40; ++Frame)
			Reach(-14. + .21 * Frame, 0., 0., .45 * Frame);
		TestTrue(TEXT("Fingers slide past the lip during a gradual approach"), Hand.Preview == EClimbGrip::FingerJam &&
			Hand.Contact.DepthCm > 5. && Hand.Contact.bThumbDown == bDown && !Hand.IsHolding());
		Motion.Place(false);
		for (int32 Frame = 0; Frame <= 20; ++Frame)
			Reach(-5.8, .25 * Frame, 1.8 * Frame, .9 * Frame);
		TestTrue(TEXT("Lowering the elbow with incidental roll cannot give leverage"),
			Hand.Preview == EClimbGrip::FingerJam && !Hand.IsHolding() && Motion.Origin.Z == 0.);
		Reach(-5.8, 5., 36., 30.);
		TestTrue(TEXT("Finishing the twist while low can set the same fingers"),
			Hand.Grip == EClimbGrip::FingerJam && Hand.Contact.bThumbDown == bDown);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRoofFingerLockTest, "TradDadVR.Climbing.FingerLock.Roof",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRoofFingerLockTest::RunTest(const FString& Parameters)
{
	UWorld* World = ClimbTestWorld();
	if (!TestNotNull(TEXT("Run in game world"), World)) return false;
	TActorIterator<AClimbingCrag> Wall(World);
	if (!TestTrue(TEXT("Wall spawned"), bool(Wall))) return false;
	const auto Level = Wall->GetClimbLevel();
	ON_SCOPE_EXIT { Wall->SetClimbLevel(Level); };
	Wall->SetClimbLevel(EClimbLevel::Josemity);
	const auto& Slot = Josemity::RoofSlot();
	const auto Frame = Slot.Frame();
	const FVector Mouth = Frame.TransformPosition(Slot.Point(530.));
	const FVector Into = Frame.GetUnitAxis(EAxis::X);
	// Use the very same crack at different inclinations, including a slab.
	for (double Pitch : {-55., 0., 34.9, 35., 35.1, 90.})
	{
		const FTransform Slope(FRotator(Pitch, 0., 0.), FVector::ZeroVector);
		auto Tilted = Slot;
		Tilted.SlotFrame = &Slope;
		FClimbContact Pads;
		Pads.Cross = &Tilted;
		Pads.Point = Slope.TransformPosition(Tilted.Point(530.));
		TestEqual(TEXT("Only overhangs of at least 35 degrees skip the wrist drop"), Wall->IsSteepOverhang(Pads), Pitch >= 35.);
	}
	for (int32 I : {0, 1})
	for (bool bDown : {false, true})
	for (double Direction : {-1., 1.})
	for (int32 Hz : {30, 90, 120})
	{
		const double Side = I ? 1. : -1.;
		FClimbTracking Tracking;
		Tracking.Head = {0., 0., 163.};
		FClimbMotion Motion;
		FClimbRope Rope;
		Motion.Origin = Mouth - FVector(21., 0., 38.) - Tracking.Head;
		const FVector Start = Motion.Origin;
		const FQuat Insert = Frame.GetRotation() * FRotator(0., 0., Side * (bDown ? -90. : 90.)).Quaternion();
		// Hold the handle stationary in space. The palm moves around it.
		const FVector Grip = Mouth - Start - 6. * Into - 3. * Insert.GetAxisZ();
		FClimbInput Samples[2] = {};
		const auto& Hand = Motion.Hands[I];
		auto Turn = [&](double Roll, float Squeeze)
		{
			const FQuat Pose = Insert * FRotator(0., 0., Direction * Roll).Quaternion();
			const FQuat Handle = FRotationMatrix::MakeFromXY(-Side * Pose.GetAxisY(), Side * Pose.GetAxisZ()).ToQuat();
			const FTransform Controller(Handle, Grip);
			Samples[I] = FClimbInput::FromController(Controller, Controller, !I, Squeeze);
			const FQuat Look = FRotator(0., Roll < 10. ? 0. : 180., 0.).Quaternion();
			Tracking.Climb(Motion, **Wall, Rope, Samples, Look, 1.f / Hz);
		};
		for (double Roll : {0., 5., 12., 18., 24.9})
		{
			Turn(Roll, 1.f);
			if (!TestTrue(TEXT("Turning past vertical keeps the unweighted fingers in the same slot until 25 degrees"),
				!Hand.IsHolding() && Hand.Preview == EClimbGrip::FingerJam && Hand.Contact.Cross == &Slot)) return false;
		}
		if (Hz == 90)
		{
			Turn(25., 0.f);
			TestTrue(TEXT("A twisted preview without grip still cannot take weight"),
				!Hand.IsHolding() && Hand.Contact.FingerLock == 1.f);
		}
		Turn(25., 1.f);
		if (!TestTrue(TEXT("A 25 degree twist locks on the roof without lowering either wrist"),
			Hand.Grip == EClimbGrip::FingerJam && Hand.Contact.bThumbDown == bDown &&
			Hand.Contact.bLoaded && Hand.Contact.FingerCount >= 2 && Motion.Origin.Equals(Start, .001))) return false;
		const FVector Pads = Hand.Contact.Point;
		Samples[I].Palm.X += 5.;
		Tracking.Climb(Motion, **Wall, Rope, Samples, FRotator(0., 180., 0.).Quaternion(), 1.f / Hz);
		TestTrue(TEXT("The very next stroke traverses on the same lock"),
			Hand.IsHolding() && Hand.Contact.Point.Equals(Pads) && Motion.Origin.Equals(Start - FVector(5., 0., 0.), .001));
		Samples[I].Squeeze = 0.f;
		Tracking.Climb(Motion, **Wall, Rope, Samples, FQuat::Identity, 1.f / Hz);
		TestFalse(TEXT("Grip release frees the lock"), Hand.IsHolding());
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClimbOffRouteJamTest, "TradDadVR.Climbing.OffRouteJams",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FClimbOffRouteJamTest::RunTest(const FString& Parameters)
{
	UWorld* World = ClimbTestWorld();
	if (!TestNotNull(TEXT("Run in the game world"), World)) return false;
	TActorIterator<AClimbingCrag> Wall(World);
	if (!TestTrue(TEXT("Wall has spawned"), bool(Wall))) return false;

	int32 Cracks[2] = {};
	bool bLocked = false;
	for (const FClimbCrack& Crack : FClimbCrack::All())
	{
		if (Crack.Y == 0.f) continue;
		const int32 I = Crack.Y < 0.f ? 0 : 1;
		++Cracks[I];
		const double Side = I ? 1. : -1.;
		bool bJammed = false;
		// Choose the technique from the local width and start each placement
		// at arm's length, even when the mouth is far from the original slab.
		for (double Z = 100.; Z < Crack.Height - 20. && !(bJammed && bLocked); Z += 5.)
		{
			const FVector Mouth = Crack.Point(Z);
			const FVector2D Edges = Crack.Section(Mouth.X + 1.5, Z);
			const double Width = Edges.Y - Edges.X;
			const bool bThin = Width < FClimbContact::HandWidthCm;
			if (bThin ? bLocked : bJammed) continue;
			const bool bWide = Width >= FClimbContact::FistWidthCm;
			const FRotator Pose = bWide ? FRotator(73., 0., 0.) : FRotator(bThin ? 0. : 19., 0., Side * 90.);
			FClimbMotion Motion;
			Motion.Origin = Mouth - FVector(50., 0., FMath::Min(Z, 150.));
			// Crouch at the lowest cracks so the catch starts at shoulder height.
			const FVector Head(0., 0., FMath::Min(Z, 150.) + 13.);
			FClimbInput Samples[2] = {};
			Samples[I] = {Mouth - Motion.Origin + FVector(bThin ? -6. : 6., 0., 0.), 1.f, true, Pose.Quaternion()};
			const FClimbAnchor& Hand = Motion.Hands[I];
			auto Step = [&]() { Motion.Step(**Wall, Samples, Head, 1.f / 90.f); };
			Step();
			if (bThin)
			{
				if (Hand.Preview != EClimbGrip::FingerJam) continue;
				Samples[I].Rotation = FRotator(0., 0., Side * 120.).Quaternion();
				Step();
				Samples[I].Palm.Z -= 4.;
				Step();
			}
			if (bThin ? Hand.Grip != EClimbGrip::FingerJam : !Hand.IsHandOrFistJam()) continue;
			const FClimbContact& Hit = Hand.Contact;
			const FVector2D Faces = Crack.Section(Hit.Point.X, Hit.Point.Z);
			TestTrue(TEXT("A loaded jam measures insertion from its own mouth"),
				Hit.bLoaded && Hit.FingerCount >= 2 && Hit.DepthCm > 0.f &&
				FMath::IsNearlyEqual(Crack.Inset(Hit.Point), double(Hit.DepthCm), .001) &&
				Hit.Point.Y >= Faces.X && Hit.Point.Y <= Faces.Y);
			const FVector Contact = Hit.Point;
			const double Start = Motion.Origin.Z;
			Samples[I].Palm.Z -= 8.;
			Step();
			TestTrue(TEXT("Pulling on the local crack lifts the climber without moving the jam"),
				Hand.IsHolding() && Hit.Point.Equals(Contact) && Motion.Origin.Z == Start + 8.);
			Samples[I].Squeeze = 0.f;
			Samples[I].Palm.Y -= Side * 24.;
			Step();
			TestFalse(TEXT("The rock between cracks cannot accept a jam"), IsJam(Hand.Preview));
			if (bThin) bLocked = true;
			else bJammed = true;
		}
		TestTrue(FString::Printf(TEXT("Hand or fist can take weight at Y %.0f cm"), Crack.Y), bJammed);
	}
	TestTrue(TEXT("Both wings have multiple cracks"), Cracks[0] >= 2 && Cracks[1] >= 2);
	TestTrue(TEXT("An off-centre finger lock supports a pull"), bLocked);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClimbRecenterTest, "TradDadVR.Climbing.Recenter",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FClimbRecenterTest::RunTest(const FString& Parameters)
{
	UWorld* World = ClimbTestWorld();
	if (!TestNotNull(TEXT("Run in the game world"), World)) return false;
	TActorIterator<AClimbingPawn> Player(World);
	if (!TestTrue(TEXT("Player has spawned"), bool(Player))) return false;
	TInlineComponentArray<UMotionControllerComponent*> Sources(*Player);
	TestEqual(TEXT("Grip, palm and laser aim on each hand"), Sources.Num(), 6);
	TSet<FName> Bound;
	for (auto* Source : Sources) Bound.Add(Source->GetTrackingMotionSource());
	for (const TCHAR* Name : {TEXT("Left"),TEXT("Right"),TEXT("LeftPalm"),TEXT("RightPalm"),TEXT("LeftAim"),TEXT("RightAim")})
		TestTrue(FString::Printf(TEXT("Tracked pose %s"),Name),Bound.Contains(FName(Name)));
	for (const auto* Source : Sources)
		TestTrue(TEXT("Only childless pose sources skip render-thread polling"),
			Source->bDisableLowLatencyUpdate && Source->GetNumChildrenComponents() == 0);
	TActorIterator<AClimbingCrag> Wall(World);
	if (!TestTrue(TEXT("Wall has spawned"), bool(Wall))) return false;

	constexpr float Dt = 1.f / 90.f;
	FClimbMotion Motion;
	FClimbTracking Tracking;
	const FVector OldPose(36., -24., 171.);
	TestFalse(TEXT("The dashboard cannot set the starting pose"), Tracking.Update(Motion, false, {}, 0.));
	FVector Invalid = OldPose;
	Invalid.Z = std::numeric_limits<double>::quiet_NaN();
	TestFalse(TEXT("Ignore invalid head coordinates before calibration"), Tracking.Update(Motion, true, Invalid, 0.));
	TestFalse(TEXT("Ignore invalid yaw before calibration"), Tracking.Update(Motion, true, OldPose, Invalid.Z));
	TestTrue(TEXT("Lost poses leave calibration intact"), Tracking.Calibration.Equals(FTransform::Identity));
	Tracking.Update(Motion, true, OldPose, -33.);
	Motion.Origin = FVector(-74., 17., 0.);
	Motion.Hands[1].Preview = EClimbGrip::FingerJam;
	for (int32 I = 0; I < 3; ++I) Tracking.RequestRecenter();
	TestFalse(TEXT("Ignore the pose from the pending reset"), Tracking.Update(Motion, true, OldPose, -33.));
	TestFalse(TEXT("Wait for tracking to return"), Tracking.Update(Motion, false, {}, 0.));
	const FVector NewPose(-110., 20., 169.);
	TestTrue(TEXT("One fresh pose completes all resets"), Tracking.Update(Motion, true, NewPose, 90.));
	TestTrue(TEXT("Center at the base at actual eye height, facing the wall"),
		(Motion.Origin + Tracking.Head).Equals(FVector(-50., 0., 169.)) &&
		Tracking.Calibration.TransformVector(FVector::RightVector).Equals(FVector::ForwardVector));
	TestTrue(TEXT("No stale finger insertion in the new space"), Motion.Hands[1].Preview == EClimbGrip::Free);
	Tracking.Update(Motion, true, NewPose + FVector(-3., 5., -4.), 110.);
	TestTrue(TEXT("Leaning and turning do not move the wall"), Tracking.Head.Equals(FVector(5., 3., 165.)));

	const FQuat Overhand = FRotator(59., 0., 0.).Quaternion();
	FClimbInput Samples[2] = {{{44., -31., 132.}, 1.f, true, Overhand}, {}};
	Motion.Step(**Wall, Samples, Tracking.Head, Dt);
	if (!TestTrue(TEXT("Left hand caught the starting shelf"), Motion.Hands[0].IsHolding())) return false;
	Samples[0].Palm += FVector(10., 4., -12.);
	Motion.Step(**Wall, Samples, Tracking.Head, Dt);
	const FVector Eye = Motion.Origin + Tracking.Head;
	const FTransform Palm = Motion.Hands[0].PalmWorld;
	Tracking.RequestRecenter();
	Tracking.Update(Motion, true, NewPose, 110.);
	for (int32 I = 0; I < 90; ++I) Tracking.Update(Motion, false, {}, 0.);
	Tracking.Update(Motion, true, OldPose, -33.);
	// A small space change would pass the normal 30 cm tracking jump filter.
	Samples[0].Palm += FVector(9., 4., -3.);
	Motion.Step(**Wall, Samples, Tracking.Head, Dt);
	TestTrue(TEXT("Reset while hanging keeps the eye and loaded hand in place"),
		(Motion.Origin + Tracking.Head).Equals(Eye) && Motion.Hands[0].IsHolding() &&
		Motion.Hands[0].PalmWorld.Equals(Palm));
	Samples[0].Palm.X -= 8.;
	Motion.Step(**Wall, Samples, Tracking.Head, Dt);
	TestTrue(TEXT("The next pull uses the new grip baseline"),
		(Motion.Origin + Tracking.Head).Equals(Eye + FVector(8., 0., 0.)));
	for (int32 I = 0; I < 90; ++I) Tracking.Update(Motion, false, {}, 0.);
	Tracking.Update(Motion, true, OldPose, -33.);
	Samples[0].bTracked = false;
	Motion.Step(**Wall, Samples, Tracking.Head, Dt);
	TestTrue(TEXT("A controller can return a frame after dashboard focus"), Motion.Hands[0].IsHolding());

	const FVector Before = Motion.Origin + Tracking.Head;
	const FVector Controller = OldPose + FVector(-21., 34., -25.);
	const FVector WorldGrip = Motion.Origin + Tracking.Calibration.TransformPosition(Controller);
	const FQuat Facing = Tracking.Calibration.GetRotation();
	Tracking.CenterStance(Motion);
	Tracking.Update(Motion, true, OldPose, -33.);
	TestTrue(TEXT("Centering for a mantle preserves the tracked view and controllers"),
		Tracking.Head.Size2D() < .001 && (Motion.Origin + Tracking.Head).Equals(Before) &&
		(Motion.Origin + Tracking.Calibration.TransformPosition(Controller)).Equals(WorldGrip) &&
		Tracking.Calibration.GetRotation().Equals(Facing));

	Motion.Place(false);
	Motion.Landing = Wall->StandingBase(2);
	Motion.Stand();
	Tracking.OnPlacement();
	Tracking.Update(Motion, true, NewPose, 90.);
	Tracking.Update(Motion, true, NewPose + FVector(0., -80., -20.), -90.);
	const FClimbInput Free[2] = {{{-10., -20., 100.}, 0.f, true}, {}};
	Motion.Step(**Wall, Free, Tracking.Head, Dt);
	TestTrue(TEXT("Leaning out after turning around uses the calibrated lip"),
		Tracking.Head.Equals(FVector(-80., 0., 149.)) && Motion.bOnLedge && Motion.EdgeWarning > 0.f);
	Tracking.RequestRecenter();
	Tracking.Update(Motion, true, NewPose, -90.);
	Tracking.Update(Motion, true, OldPose, -33.);
	for (int32 I = 0; I < 75; ++I) Motion.Step(**Wall, Free, Tracking.Head, Dt);
	TestTrue(TEXT("Recentering on the ledge restores a steady resting view"),
		Motion.bOnLedge && Motion.Origin.Equals(Motion.Landing) && Motion.EdgeWarning == 0.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClimbMantleTest, "TradDadVR.Climbing.Mantle.ChestPull",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FClimbMantleTest::RunTest(const FString& Parameters)
{
	UWorld* World = ClimbTestWorld();
	if (!TestNotNull(TEXT("Run in game world"), World)) return false;
	TActorIterator<AClimbingCrag> Wall(World);
	if (!TestTrue(TEXT("Wall spawned"), bool(Wall))) return false;
	const auto Level = Wall->GetClimbLevel();
	ON_SCOPE_EXIT { Wall->SetClimbLevel(Level); };
	Wall->SetClimbLevel(EClimbLevel::Hallinden);
	const auto& Seam = FClimbCrack::Nearest(0.);
	const FVector Top = Seam.Point(Seam.Height);
	constexpr float Dt = 1.f / 90.f;

	for (int32 Side : {0, 1})
	{
		const FVector Head(0., 0., Side ? 184. : 144.);
		FClimbMotion Motion;
		Motion.Origin = Top - Head - FVector(50., 0., 20.);
		FClimbInput Input[2];
		auto Step = [&]() { return Motion.Step(**Wall, Input, Head, Dt); };
		// Seat both palms on the actual rim. Leave one still while the other
		// presses down, so the shared rig gains only half the hand travel.
		for (int32 I : {0, 1})
		{
			for (int32 Offset = 14; Offset <= 36; ++Offset)
			{
				const FVector Lip = Wall->RimAt(Top.Y + (I ? Offset : -Offset));
				Input[I] = {Lip - Motion.Origin - FVector(4., 0., 5.), 1.f, true, FRotator(70., 0., 0.).Quaternion()};
				FClimbMotion Trial = Motion;
				if (Trial.Step(**Wall, Input, Head, Dt) == EClimbTransition::None &&
					Trial.Hands[I].Grip == EClimbGrip::Ledge && Trial.Hands[I].Contact.Point.Z >= Lip.Z - 5.)
				{
					Motion = Trial;
					break;
				}
			}
			if (!TestTrue(TEXT("Catch both sides of the summit lip"), Motion.Hands[I].IsHolding())) return false;
		}
		const auto& Hand = Motion.Hands[Side];
		const FVector Rim = Wall->RimAt(Hand.Contact.Point.Y);
		auto& Press = Input[Side];
		if (Side == 1)
		{
			// A lower support has already reached its pull stop. There is
			// no more body travel available until the player lets it go.
			auto& Low = Motion.Hands[0];
			Input[0].Palm.Z = Head.Z - 45.;
			Low.LastGrip = Input[0].Palm;
			Low.Contact.Point = Motion.Origin + Low.LastGrip;
			Low.PalmWorld.SetLocation(Low.Contact.Point);
			Low.BeginPull(Motion.Origin.Z, -45.);
		}
		auto Result = EClimbTransition::None;
		while (Press.Palm.Z > Head.Z - 36. && Result == EClimbTransition::None)
		{
			Press.Palm.Z -= 1.;
			Result = Step();
			if (Press.Palm.Z > Head.Z - 25. && Result != EClimbTransition::None)
				return TestTrue(TEXT("Wait for a press down to the chest"), false);
		}
		TestTrue(TEXT("The pressing hand chooses the landing before the shared rig clears the rim"),
			Result == EClimbTransition::TopOut && Motion.Origin.Z + Head.Z < Rim.Z + 15. &&
			FMath::IsNearlyEqual(Motion.Landing.Y, Rim.Y, .01));
		if (Result != EClimbTransition::TopOut) continue;

		const FTransform Plant = Hand.PalmWorld;
		Motion.BeginMantle(true);
		Input[0].Squeeze = Input[1].Squeeze = 0.f;
		for (int32 Frame = 0; Frame < 270 && Motion.IsMantling(); ++Frame)
		{
			const FVector From = Motion.Origin;
			Input[Side].bTracked = Frame < 4 || Frame > 22;
			if (Step() != EClimbTransition::None || Motion.IsFalling() ||
				FVector::Dist(From, Motion.Origin) > 310. * Dt || (Motion.IsMantling() && Motion.CanWalk()))
				return TestTrue(TEXT("One continuous mantle even after release and tracking loss"), false);
			if (Frame == 15) TestTrue(TEXT("Palm stays planted for the press"), Hand.PalmWorld.Equals(Plant));
			if (From.X < Rim.X && Motion.Origin.X >= Rim.X)
				TestTrue(TEXT("Hips clear the edge before crossing"), Motion.Origin.Z > Rim.Z - 45.);
		}
		TestTrue(TEXT("Settle on the summit with tracked hands and walking enabled"),
			Motion.bOnTop && Motion.CanWalk() && Motion.Origin.Equals(Motion.Landing) &&
			Hand.PalmWorld.GetLocation().Equals(Motion.Origin + Press.Palm) && Step() == EClimbTransition::None);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClimbMantleIntentTest, "TradDadVR.Climbing.Mantle.Intent",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FClimbMantleIntentTest::RunTest(const FString& Parameters)
{
	UWorld* World = ClimbTestWorld();
	if (!TestNotNull(TEXT("Run in game world"), World)) return false;
	TActorIterator<AClimbingCrag> Wall(World);
	if (!TestTrue(TEXT("Wall spawned"), bool(Wall))) return false;
	const FVector Head(0., 0., 163.);
	const FVector Rim = Wall->RimAt(0.);
	// A last hold 18 cm below the rim cannot raise the eyes 31 cm above
	// it, even at full extension. Exercise the same grip under disruptions.
	FClimbMotion Catch;
	Catch.Origin = Rim - Head - FVector(46., 0., -6.);
	auto& Hand = Catch.Hands[0];
	Hand.Grip = EClimbGrip::Ledge;
	Hand.bSqueezing = true;
	Hand.Contact.Point = Rim - FVector(0., 0., 18.);
	Hand.LastGrip = Hand.Contact.Point - Catch.Origin;
	Hand.BeginPull(Catch.Origin.Z, Hand.LastGrip.Z - Head.Z);
	FClimbInput Input[2] = {{Hand.LastGrip, 1.f, true}, {{23., 20., 80.}, 0.f, true}};
	auto& Press = Input[0];
	auto Step = [&](FClimbMotion& M) { return M.Step(**Wall, Input, Head, 1.f / 90.f); };
	using E = EClimbTransition;
	TestTrue(TEXT("A low free hand cannot press for the gripping hand"), Step(Catch) == E::None);
	Press.Palm.Z -= 12.;
	Press.GripOffset.Z = 12.;
	TestTrue(TEXT("Moving the palm around a stationary controller is not a pull"), Step(Catch) == E::None);
	Press.GripOffset.Z = 0.;
	FClimbMotion Trial = Catch;
	TestTrue(TEXT("A high edge still works below the rim"), Step(Trial) == E::TopOut);
	Trial = Catch;
	Trial.Hands[0].GripStrength = .00001f;
	TestTrue(TEXT("A winning stroke can spend the last grip"), Step(Trial) == E::TopOut && Trial.Hands[0].GripStrength == 0.f);
	Trial = Catch;
	Trial.Hands[0].Contact.Point.Z -= 30.;
	TestTrue(TEXT("A lower hold cannot skip the lip"), Step(Trial) == E::None);
	Trial = Catch;
	Trial.bRebaseGrips = true;
	TestTrue(TEXT("Recentering cannot supply the stroke"), Step(Trial) == E::None);
	Trial = Catch;
	Press.bTracked = false;
	TestTrue(TEXT("No stroke during tracking loss"), Step(Trial) == E::None);
	Press.bTracked = true;
	TestTrue(TEXT("No stroke on reacquisition"), Step(Trial) == E::None);
	Press.Palm.Z -= 9.;
	TestTrue(TEXT("A fresh press works without regripping"), Step(Trial) == E::TopOut);
	Trial = Catch;
	Press.Palm.Z -= 30.;
	TestTrue(TEXT("A discontinuous pose cannot supply the stroke"), Step(Trial) == E::None);
	Trial = Catch;
	Press.Palm.Z = Hand.LastGrip.Z - 12.;
	Press.Squeeze = 0.f;
	TestTrue(TEXT("Releasing before the stroke cannot start a mantle"), Step(Trial) == E::None);
	return true;
}

// Finish real ascents on the same path the rig takes in play.
static bool FinishMantle(FAutomationTestBase& Test, const AClimbingCrag& Wall, FClimbMotion& Motion, bool bSummit)
{
	const FVector Start = Motion.Origin;
	const FVector Head(0., 0., 163.);
	const FClimbInput Samples[2] = {{{44., -25., 130.}, 1.f, true}, {{44., 25., 130.}, 1.f, true}};
	Motion.BeginMantle(bSummit);
	for (int32 Hz : {45, 90, 120})
	{
		FClimbMotion Trial = Motion;
		int32 Steps = 0;
		while (Trial.IsMantling() && Steps < 3 * Hz)
		{
			const FVector From = Trial.Origin;
			const auto Next = Trial.Step(Wall, Samples, Head, 1.f / Hz);
			++Steps;
			if (Next != EClimbTransition::None || Trial.IsFalling() || Trial.Origin.Z < From.Z ||
				FVector::Dist(Trial.Origin, From) > 310. / Hz || (Trial.IsMantling() && Trial.CanWalk()))
				return Test.TestTrue(TEXT("Continuous supported motion over the lip"), false);
			if (Steps == Hz / 5 && (Trial.Origin.Z <= Start.Z || Trial.Origin.X != Start.X))
				return Test.TestTrue(TEXT("Rise before moving onto the shelf"), false);
		}
		if (!Test.TestTrue(TEXT("Settle onto the exact landing with hands released"),
			Steps >= Hz && Trial.Origin.Equals(Motion.Landing) && Trial.CanWalk() &&
			Trial.bOnTop == bSummit && Trial.bOnLedge != bSummit)) return false;
		if (Hz == 120) Motion = Trial;
		if (bSummit)
		{
			// Rest on a copy so the ascent still tests holding through the lip.
			Trial.Fear = .06f;
			Trial.Stamina = 20.f;
			Trial.Hands[0].GripStrength = .4f;
			const FClimbInput Open[2] = {{{}, 0.f, true}, {{}, 0.f, true}};
			for (int32 I = 0; I < 3 * Hz; ++I) Trial.Step(Wall, Open, Head, 1.f / Hz);
			if (!Test.TestTrue(TEXT("Resting on the summit clears fear and restores stamina and grip"),
				Trial.Fear == 0.f && FMath::IsNearlyEqual(Trial.Stamina, 38.f, .01f) &&
				FMath::IsNearlyEqual(Trial.Hands[0].GripStrength, .7f, .001f))) return false;
		}
	}
	return true;
}

// Follow the seam from the current stance, changing to face holds where
// it dies out. The final hand takes the visible lip.
static bool ClimbPitch(FAutomationTestBase& Test, const AClimbingCrag& Wall, FClimbMotion& Motion, double Height)
{
	const FClimbCrack& Crack = FClimbCrack::Nearest(0., Wall.GetClimbLevel());
	const FVector Head(0., 0., 163.);
	const double Pitch = Height - Motion.Origin.Z - Head.Z;
	const FVector Centre = Crack.Point(Height);
	const bool bSummit = Height == Crack.Height;
	const bool bMixed = Wall.GetClimbLevel() == EClimbLevel::Hallinden;
	int32 Jams = 0, FaceHolds = 0;
	const double Start = Motion.Origin.Z;
	TArray<double> Transfers;
	FClimbInput Samples[2] = {};
	const int32 Moves = FMath::CeilToInt(Pitch / 40.);
	EClimbTransition Result = EClimbTransition::None;
	for (int32 Move = 0; Move <= Moves && Result == EClimbTransition::None; ++Move)
	{
		const int32 I = Move % 2;
		const double Side = I ? 1. : -1.;
		const bool bRim = Move == Moves;
		const double Rise = bRim ? 40. : Pitch / Moves;
		const double NextZ = Motion.Origin.Z + Rise;
		FClimbInput& Reach = Samples[I];
		const FClimbAnchor& Hand = Motion.Hands[I];
		auto TryGrip = [&](const FVector& Target, const FRotator& Pose, bool bEdge)
		{
			const FVector Local = Target - Motion.Origin;
			if (Local.X < 22. || Local.X > 68. || Local.Size2D() > 73.) return false;
			Reach = {Local, 1.f, true, Pose.Quaternion()};
			FClimbMotion Trial = Motion;
			if (Trial.Step(Wall, Samples, Head, 1.f / 90.f) != EClimbTransition::None) return false;
			const FClimbAnchor& Catch = Trial.Hands[I];
			if (bEdge ? Catch.Grip != EClimbGrip::Ledge : !Catch.IsHandOrFistJam()) return false;
			if (!bRim && Catch.MaxOriginZ < NextZ) return false;
			if (bEdge && !bRim && Catch.Contact.Quality < .15f) return false;
			Motion = Trial;
			return true;
		};
		// Try nearby jams, then reach over the lip beside the crack on the last move.
		for (int32 Offset = 0; Offset <= 22; ++Offset)
		{
			const double Z = Motion.Origin.Z + 160. + Offset;
			if (!bRim && !Crack.IsOpen(Z)) continue;
			const FVector Mouth = Crack.Point(Z);
			const FVector2D Edges = Crack.Section(Mouth.X + 1.5, Z);
			const bool bFist = Edges.Y - Edges.X >= FClimbContact::FistWidthCm;
			FVector Target = Mouth + FVector(5., 0., 0.);
			if (bRim)
			{
				const FVector Lip = Centre + FVector(0., Side * (14. + Offset), 0.);
				Target = (bSummit ? Wall.RimAt(Lip.Y) : Lip) - FVector(4., 0., 5.);
			}
			const FRotator Pose = bRim || bFist ? FRotator(70., 0., 0.) : FRotator(19., 0., Side * 90.);
			if (TryGrip(Target, Pose, bRim)) break;
		}
		if (bMixed && !bRim && !Hand.IsHolding())
		{
			// Probe both sides of the break on the rendered surface. Each
			// candidate still has to support a real squeeze beside the other hand.
			for (double Z = 199.; Z >= 150. && !Hand.IsHolding(); --Z)
			{
				const FVector Axis = Crack.Point(Motion.Origin.Z + Z);
				for (double Offset = 12.; Offset <= 52. && !Hand.IsHolding(); Offset += 4.)
				for (double Sign : {Side, -Side})
				{
					FClimbContact Surface;
					if (!Wall.FindSloper(Axis + FVector(0., Sign * Offset, 0.), Surface, true)) continue;
					if (TryGrip(Surface.Point - FVector(4., 0., 0.), FRotator(59., 0., 0.), true)) break;
				}
			}
		}
		if (!Test.TestTrue(FString::Printf(TEXT("Reachable handoff %d from %s towards %.0f cm lip (%d jams, %d face holds in gaps)"),
			Move, *Motion.Origin.ToString(), Height, Jams, FaceHolds), Hand.IsHolding())) return false;
		const bool bShelf = !bRim && Hand.Grip == EClimbGrip::Ledge;
		if (bShelf && !Crack.IsOpen(Hand.Contact.Point.Z))
		{
			++FaceHolds;
			Transfers.Add(Hand.Contact.Point.Z);
		}
		if (Hand.IsHandOrFistJam()) ++Jams;
		Samples[1 - I].Squeeze = 0.f;
		// Keep the torso near the line instead of swinging all the way
		// between opposite edges. A jam reaches farther into the rock.
		const double Across = Hand.Contact.Point.Y - Crack.Point(Hand.Contact.Point.Z).Y;
		const FVector End(bShelf ? 40. : 50., bShelf ? FMath::Clamp(Across, -26., 26.) : 0.,
			Reach.Palm.Z - Rise);
		const FVector Pull = (Reach.Palm - End) / 40.;
		for (int32 Frame = 0; Frame < 40 && Result == EClimbTransition::None; ++Frame)
		{
			Reach.Palm -= Pull;
			Result = Motion.Step(Wall, Samples, Head, 1.f / 90.f);
		}
		if (!Test.TestTrue(TEXT("The new hand supports the full pull"), Hand.IsHolding())) return false;
		if (!Test.TestTrue(TEXT("Each handoff gains the planned height"),
			bRim || FMath::IsNearlyEqual(Motion.Origin.Z, NextZ, .001))) return false;
		if (!Test.TestTrue(TEXT("No mantle below the lip"), bRim || Result == EClimbTransition::None)) return false;
	}
	if (!Test.TestTrue(TEXT("Pitch includes load-bearing jams"), Jams > 0)) return false;
	if (bMixed && !Test.TestTrue(TEXT("Face holds carry the climber through closed rock"), FaceHolds > 0)) return false;
	for (int32 I = 1; I < Crack.Openings.Num(); ++I)
	{
		const double Low = Crack.Openings[I - 1].Finish, High = Crack.Openings[I].Start;
		if (Low < Start || High > Height) continue;
		if (!Test.TestTrue(FString::Printf(TEXT("Weight on rock between cracks at %.0f to %.0f cm"), Low, High),
			Transfers.ContainsByPredicate([&](double Z) { return Z >= Low && Z <= High; }))) return false;
	}
	return Test.TestTrue(FString::Printf(TEXT("Mantle at %.0f cm"), Height),
		Result == (bSummit ? EClimbTransition::TopOut : EClimbTransition::Stand));
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClimbRouteTest, "TradDadVR.Climbing.Route",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FClimbRouteTest::RunTest(const FString& Parameters)
{
	UWorld* World = ClimbTestWorld();
	if (!TestNotNull(TEXT("Run in the game world"), World)) return false;
	TActorIterator<AClimbingCrag> Wall(World);
	TActorIterator<AClimbingPawn> Player(World);
	if (!TestTrue(TEXT("Wall and climber have spawned"), bool(Wall) && bool(Player))) return false;

	UInputMappingContext* Context = LoadObject<UInputMappingContext>(nullptr, TEXT("/Game/Input/IMC_Climb.IMC_Climb"));
	auto* InputSystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(World->GetFirstLocalPlayerFromController());
	if (!TestTrue(TEXT("XR actions active"), InputSystem && Context && InputSystem->HasMappingContext(Context))) return false;
	for (const TCHAR* Side : {TEXT("Left"), TEXT("Right")})
	{
		for (const TCHAR* Profile : {TEXT("OculusTouch"), TEXT("ValveIndex"), TEXT("Vive"), TEXT("MixedReality")})
		{
			const TCHAR* Stick = FCString::Strcmp(Profile, TEXT("Vive")) == 0 ? TEXT("Trackpad") : TEXT("Thumbstick");
			const FKey ForwardKey(*FString::Printf(TEXT("%s_Left_%s_Y"), Profile, Stick));
			if (FCString::Strcmp(Side, TEXT("Left")) == 0)
				TestTrue(ForwardKey.ToString(), Context->GetMappings().ContainsByPredicate([&](const FEnhancedActionKeyMapping& M)
				{
					return M.Key == ForwardKey && M.Action && M.Action->GetName() == TEXT("IA_WalkForward") &&
						M.Action->ValueType == EInputActionValueType::Axis1D;
				}));
			const FKey SizeKey(*FString::Printf(TEXT("%s_%s_%s_X"), Profile, Side, Stick));
			const FString SizeAction = FString::Printf(TEXT("IA_%sGearSize"), Side);
			TestTrue(SizeKey.ToString(), Context->GetMappings().ContainsByPredicate([&](const FEnhancedActionKeyMapping& M)
			{
				return M.Key == SizeKey && M.Action && M.Action->GetName() == SizeAction &&
					M.Action->ValueType == EInputActionValueType::Axis1D;
			}));
			if (FCString::Strcmp(Profile, TEXT("Vive")) == 0 || FCString::Strcmp(Profile, TEXT("MixedReality")) == 0)
				continue;
			for (const TCHAR* Control : {TEXT("Grip"), TEXT("Trigger")})
			{
				const FKey Key(*FString::Printf(TEXT("%s_%s_%s_Axis"), Profile, Side, Control));
				const FString ExpectedAction = FString::Printf(TEXT("IA_%s%s"), Side,
					FCString::Strcmp(Control, TEXT("Grip")) == 0 ? TEXT("Grab") : TEXT("Trigger"));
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
		auto Cuff = [&](float Stamina)
		{
			Hand.Update(FTransform::Identity, Contact, EClimbGrip::Free, 1.f / 90.f, .6f, Stamina);
			int32 Blue = 0;
			for (const FProcMeshVertex& V : Mesh->GetProcMeshSection(0)->ProcVertexBuffer)
				if (V.Position.X > -10.5 && V.Position.X < -8.7 && V.Color.B > 200) ++Blue;
			return Blue;
		};
		const int32 Full = Cuff(1.f);
		const int32 Half = Cuff(.5f);
		TestTrue(TEXT("Stamina above a stationary grip updates independently on both cuffs"),
			Full > Half && Half > 0 && Cuff(0.f) == 0);
		Contact.Point = FVector(0, 0, -1000);
		Contact.Normal = -FVector::ForwardVector;
		Contact.Tangent = FVector::UpVector;
		Contact.DepthCm = 2.f;

		for (const auto Grip : {EClimbGrip::Free, EClimbGrip::Sloper, EClimbGrip::Ledge, EClimbGrip::HandJam,
			EClimbGrip::FistJam, EClimbGrip::ThumbFistStack, EClimbGrip::FingerJam, EClimbGrip::Free})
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
		for (double X : {-2.15, -.4, 1.3, 5.65, 8.45})
		{
			FTransform Palm(FRotator(23., 0., bLeft ? -90. : 90.), Wall->CrackPoint(180.f) + FVector(X, .18, 0.));
			const EClimbGrip Jam = FClimbingHand::MeasureJam(Palm, bLeft, EClimbGrip::Free, Contact);
			Hand.Update(Palm, Contact, Jam, 1.f / 90.f);
			TestTrue(TEXT("Rendered wrist tracks the measured placement during entry"),
				Mesh->GetComponentTransform().Equals(Palm, .001));
		}
		Probe->Destroy();
	}

	// Locate actual catches on the rendered stone instead of using hold actors.
	FClimbContact Crimp, Rest, Hit;
	FVector BlankPalm, CrimpPalm;
	FQuat Press = FQuat::Identity;
	bool bFoundBlank = false;
	const FQuat Overhand = FRotator(59., 0., 0.).Quaternion();
	for (int32 Z = 40; Z <= 955; Z += 7)
	{
		for (int32 Y = -73; Y <= 73; Y += 6)
		{
			if (FMath::Abs(Y) < 18) continue;
			FVector Palm(-6, Y, Z);
			FClimbContact Patch;
			if (!Wall->FindSloper(Palm, Patch, true)) continue;
			Palm.X = Patch.Point.X - 1.5;
			if (!bFoundBlank)
			{
				FTransform Flat((-Patch.Normal).Rotation(), Palm);
				Press = Flat.GetRotation();
				if (Wall->SeatFaceGrip(Flat, true, Hit) == EClimbGrip::Sloper)
				{
					BlankPalm = Palm;
					bFoundBlank = true;
				}
			}
			FTransform Search(Overhand, Palm);
			const EClimbGrip Found = Wall->SeatFaceGrip(Search, true, Hit);
			if (Found != EClimbGrip::Ledge) continue;
			if (Crimp.FingerCount == 0 || Hit.Quality < Crimp.Quality)
			{
				Crimp = Hit;
				CrimpPalm = Palm;
			}
			if (Hit.Quality > Rest.Quality) Rest = Hit;
		}
	}
	if (!TestTrue(TEXT("Bare rock and edges with distinct usable depths"), bFoundBlank && Crimp.FingerCount > 0 &&
		Crimp.Quality < .25f && Rest.Quality > .85f && Rest.DepthCm > Crimp.DepthCm)) return false;
	FClimbMotion Motion;
	FClimbInput Samples[2] = {{CrimpPalm - Motion.Origin, 1.f, true, Overhand}, {{}, 0.f, true}};
	auto Step = [&]() { return Motion.Step(**Wall, Samples, FVector(0., 0., 163.), 1.f / 90.f); };
	for (int32 I = 0; I < 90; ++I) Step();
	FClimbAnchor& Arm = Motion.Hands[0];
	TestTrue(TEXT("Crimp tires only the loaded arm"), Arm.GripStrength < .9f && Motion.Hands[1].GripStrength == 1.f);
	const float Tired = Arm.GripStrength;
	FClimbAnchor Shared = Arm;
	Shared.GripStrength = 1.f;
	Shared.UpdateGrip(true, 1.f, 1.f);
	TestTrue(TEXT("Sharing load slows fatigue"), Shared.GripStrength > Tired && Shared.GripStrength < 1.f);
	Shared.Contact = Rest;
	const float BeforeRest = Shared.GripStrength;
	Shared.UpdateGrip(false, 1.f, 1.f);
	TestTrue(TEXT("A jug restores grip more slowly than a free hand"),
		Shared.GripStrength > BeforeRest && Shared.GripStrength <= BeforeRest + .06f && Shared.IsHolding());
	for (int32 I = 0; I < 1100; ++I) Step();
	TestTrue(TEXT("An exhausted hand slips and cannot auto-grab"), Arm.bNeedsRelease && !Arm.IsHolding());
	Samples[0].Squeeze = 0.f;
	for (int32 I = 0; I < 100; ++I) Step();
	Samples[0].Squeeze = 1.f;
	Step();
	TestTrue(TEXT("Released hand can recover and catch again"), Arm.GripStrength >= .18f && Arm.IsHolding());
	Motion.Place(false);
	Samples[0] = {{44., -31., 132.}, 1.f, true, Overhand};
	Samples[1] = {{40., 33., 158.}, 1.f, true, Overhand};
	Step();
	TestTrue(TEXT("Both initial edges engage"), Motion.Hands[0].Grip == EClimbGrip::Ledge && Motion.Hands[1].Grip == EClimbGrip::Ledge);
	Samples[0].Palm.Z -= 7.;
	Samples[1].Palm.Z -= 7.;
	Step();
	TestEqual(TEXT("Two hands don't double the pull"), Motion.Origin.Z, 7.);
	const FTransform RightPalm = Motion.Hands[1].PalmWorld;
	const FVector ContactPoint = Motion.Hands[1].Contact.Point;
	Samples[0].Palm.X += 20.;
	Samples[1].Palm.X += 20.;
	Step();
	TestEqual(TEXT("Extending both arms pushes away by the full distance"), Motion.Origin.X, -70.);
	Samples[0].Squeeze = 0.f;
	Samples[1].Squeeze = .4f;
	Step();
	TestTrue(TEXT("Hysteresis and smooth handoff"), !Motion.Hands[0].IsHolding() && Motion.Hands[1].IsHolding() && Motion.Origin.Z == 7.);
	TestEqual(TEXT("Handing off at full extension preserves depth"), Motion.Origin.X, -70.);
	Samples[1].Palm.X -= 20.;
	Step();
	TestEqual(TEXT("Bending one arm brings the climber back"), Motion.Origin.X, -50.);
	Samples[1].Palm.X -= 18.;
	Step();
	TestTrue(TEXT("Pulling close keeps the grip planted without changing height"),
		Motion.Origin.Equals(FVector(-32., 0., 7.)) && Motion.Hands[1].IsHolding() &&
		Motion.Hands[1].PalmWorld.Equals(RightPalm) && Motion.Hands[1].Contact.Point.Equals(ContactPoint));
	const FVector Lean(15., 0., 163.);
	Motion.Step(**Wall, Samples, Lean, 1.f / 90.f);
	TestEqual(TEXT("The head stops short of the rock when leaning in"), Motion.Origin.X + Lean.X, -21.);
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
	TestTrue(TEXT("Missed grab starts a drop"), Step() == EClimbTransition::None &&
		Motion.IsFalling() && Motion.Origin.Z > 0. && Motion.Origin.Z < 7.);
	EClimbTransition Impact = EClimbTransition::None;
	for (int32 Frame = 0; Frame < 12 && Impact == EClimbTransition::None; ++Frame) Impact = Step();
	TestTrue(TEXT("Even a short fall reaches the ground before respawn"),
		Impact == EClimbTransition::ReturnToBase && Motion.Origin.Z == 0.);

	Motion.Place(false);
	Samples[0] = {BlankPalm - Motion.Origin - FVector(25., 0., 0.), 1.f, true, Press};
	Step();
	TestFalse(TEXT("No grip in midair"), Arm.IsHolding());
	Samples[0].Palm = BlankPalm - Motion.Origin;
	Step();
	TestFalse(TEXT("A closed hand moving past the face does not snag"), Arm.IsHolding());
	Samples[0].Squeeze = 0.f;
	Step();
	Samples[0].Squeeze = 1.f;
	Arm.GripStrength = .6f;
	Step();
	if (!TestTrue(TEXT("A fresh squeeze on bare rock plants the palm"), Arm.Grip == EClimbGrip::Sloper)) return false;
	const FVector Patch = Arm.Contact.Point;
	const FVector Normal = Arm.Contact.Normal;
	const FVector Tangent = Arm.Contact.Tangent;
	TestTrue(TEXT("The palm lies against the supporting rock"),
		(Arm.PalmWorld.GetUnitAxis(EAxis::Z) | Normal) > .999 &&
		FVector::Dist(Arm.PalmWorld.GetLocation(), Patch) <= 1.31);
	TestEqual(TEXT("An outward wrist supplies no pressure"),
		Arm.Contact.SloperQuality(Normal.Rotation().Quaternion()), 0.f);
	TestEqual(TEXT("Rolling onto the blade of the hand loses purchase"),
		Arm.Contact.SloperQuality(FRotationMatrix::MakeFromXY(Tangent - Normal, Normal).ToQuat()), 0.f);
	Samples[0].Rotation = FRotationMatrix::MakeFromXY(-Normal, Normal ^ Tangent).ToQuat();
	for (int32 I = 0; I < 90; ++I) Step();
	TestTrue(TEXT("Normal pressure rests on a supported slope"),
		Arm.IsHolding() && Arm.Contact.Point == Patch && Arm.Contact.Quality > .99f && Arm.GripStrength > .65f);
	Samples[0].Rotation = FRotationMatrix::MakeFromXZ(Tangent - .268 * Normal, Normal).ToQuat();
	Samples[0].Palm.Z -= 6.;
	Step();
	TestTrue(TEXT("A 15 degree wrist slips before the same frame can lift the climber"),
		!Arm.IsHolding() && Arm.bNeedsRelease && Motion.Origin.Z == 0.);
	Samples[0].Palm = BlankPalm - Motion.Origin;
	Samples[0].Rotation = Press;
	Step();
	TestFalse(TEXT("Sliding off needs a fresh squeeze"), Arm.IsHolding());
	// The playtest showed the blade of the hand resting beside the crack.
	// Even a forceful press on one lip cannot take weight as a sloper.
	for (double Side : {-1., 1.})
	{
		Motion.Place(false);
		const FVector Rim = Wall->CrackPoint(156.f) + FVector(-1., Side * 3.2, 0.);
		Samples[0] = {Rim - Motion.Origin, 1.f, true, FRotator(60., 0., Side * 90.).Quaternion()};
		Step();
		TestFalse(TEXT("One side of an open crack cannot carry a grip"), Arm.IsHolding());
	}
	// Trace a continuous approach and a lateral adjustment. Grab and release
	// at several non-integer positions with the same input as the preview.
	for (int32 I : {0, 1})
	{
		const double Side = I ? 1. : -1.;
		for (bool bDown : {false, true})
		{
			for (float Z : {180.f, 240.f, 260.f})
			{
				Motion.Place(false);
				Samples[1-I] = {};
				const bool bFist = Z > 200.f;
				const FQuat Pose = bFist ? FRotator(73., 1., bDown ? 180. : 0.).Quaternion()
					: FRotator(19., 0., Side * (bDown ? -90. : 90.)).Quaternion();
				const auto Expected = !bFist ? EClimbGrip::HandJam :
					Z > 250.f ? EClimbGrip::ThumbFistStack : EClimbGrip::FistJam;
				FClimbAnchor& Jam = Motion.Hands[I];
				float LastQuality = 0.f;
				for (double Depth : {.33, 4.1, 6.1, 9.75})
				{
					const FVector Placed = Wall->CrackPoint(Z) + FVector(Depth, Side * .18, .35);
					Samples[I] = {Placed - Motion.Origin, 0.f, true, Pose};
					Step();
					const FTransform Preview = Jam.PalmWorld;
					TestTrue(TEXT("Preview follows the actual depth, offset and angle"), !Jam.IsHolding() &&
						Jam.Preview == Expected && Preview.Equals(FTransform(Pose, Placed)) && Jam.Contact.bThumbDown == bDown);
					const float Quality = Jam.Contact.Quality;
					const bool bOutside = bDown && bFist && Depth < 1.;
					if (bOutside)
						TestEqual(TEXT("An inverted fist still at the mouth has no purchase"), Quality, 0.f);
					else
						TestTrue(TEXT("Burying the knuckles and thumb improves purchase"), Quality > LastQuality);
					LastQuality = Quality;
					Samples[I].Squeeze = 1.f;
					Step();
					TestTrue(FString::Printf(TEXT("Catch preserves preview at %.0f cm depth %.2f left %d down %d"), Z, Depth, !I, bDown),
						Jam.Grip == (bOutside ? EClimbGrip::Free : Expected) && Jam.PalmWorld.Equals(Preview));
					Samples[I].Squeeze = 0.f;
					Step();
				}
				Jam.GripStrength = .7f;
				Samples[I].Squeeze = 1.f;
				Step();
				const float Hanging = Jam.Contact.Quality;
				TestTrue(TEXT("Good hand jam rests, fists and stacks tire"), bFist ? Jam.GripStrength < .7f : Jam.GripStrength > .7f);
				const FTransform Planted = Jam.PalmWorld;
				const double MaxLift = Samples[I].Palm.Z - 163. + (bDown ? 36. : 58.);
				Samples[I].Rotation = FQuat::Identity;
				for (int32 StepIndex = 0; StepIndex < 5; ++StepIndex)
				{
					Samples[I].Palm.Z -= 22.;
					Step();
				}
				TestTrue(TEXT("A loaded hand stays planted through a pull"), Jam.PalmWorld.Equals(Planted) &&
					Jam.Grip == Expected && Jam.Contact.bThumbDown == bDown &&
					FMath::IsNearlyEqual(Motion.Origin.Z, FMath::Min(110., MaxLift), .001));
				TestTrue(TEXT("Straight-arm rest helps thumbs down"), bDown ? Hanging > Jam.Contact.Quality : Hanging == Jam.Contact.Quality);
			}

			// Simulate a gradual, slightly misaligned VR twist in both directions.
			for (double Direction : {-1., 1.})
			{
				Motion.Place(false);
				Samples[1-I] = {};
				const double Roll = Side * (bDown ? -90. : 90.);
				Samples[I] = {Wall->CrackPoint(440.f) - Motion.Origin + FVector(6., .45, 0.), 1.f, true,
					FRotator(3., -4., Roll).Quaternion()};
				Step();
				const FVector Pads = Motion.Hands[I].Contact.Point;
				for (int32 Frame = 1; Frame <= 24; ++Frame)
				{
					Samples[I].Rotation = FRotator(3., -4., Roll + Frame * Direction).Quaternion();
					if (Frame > 6) Samples[I].Palm.Z -= .2;
					Step();
				}
				const auto& Lock = Motion.Hands[I];
				TestTrue(TEXT("Deep, gradual two-finger twist sets for either thumb"),
					Lock.Grip == EClimbGrip::FingerJam && Lock.Contact.bThumbDown == bDown &&
					FVector::Dist(Pads, Lock.Contact.Point) < .8);
			}
			for (float Z : {115.f, 440.f})
			{
				Motion.Place(false);
				Samples[1-I] = {};
				const FVector Slot = Wall->CrackPoint(Z);
				const double Roll = Side * (bDown ? -90. : 90.);
				FClimbInput& Fingers = Samples[I];
				FClimbAnchor& Lock = Motion.Hands[I];
				Fingers = {Slot - Motion.Origin - FVector(10.5, 0., 0.), 0.f, true, FRotator(0., 0., Roll).Quaternion()};
				Step();
				TestTrue(TEXT("Shallow entry contacts a subset of fingers"), Lock.Preview == EClimbGrip::FingerJam &&
					Lock.Contact.FingerCount >= 2 && Lock.Contact.FingerCount < 4);
				const float Shallow = Lock.Contact.Quality;
				Fingers.Palm.X += 4.5;
				Step();
				TestTrue(TEXT("Straight fingers can slide deeper before twisting"), Lock.Contact.Quality > Shallow &&
					Lock.Contact.FingerCount == (Z == 115.f ? 4 : 2) && Lock.Contact.bThumbDown == bDown &&
					Lock.Contact.DepthCm > 5. && !Lock.IsHolding());
				Fingers.Palm.X -= 10.;
				Step();
				TestTrue(TEXT("Pulling out cancels insertion"), Lock.Preview == EClimbGrip::Free && !Lock.IsHolding());
				Fingers.Palm.X += 10.;
				Fingers.Squeeze = 1.f;
				Step();
				const FVector Entry = Lock.Contact.Point;
				Fingers.Palm.Z -= 2.;
				Step();
				TestTrue(TEXT("Untwisted fingers slide down without taking weight"), !Lock.IsHolding() &&
					Lock.Contact.Point.Z < Entry.Z - 1.5);
				Fingers.Palm.Z += 2.;
				Step();
				Fingers.Rotation = FRotator(0., 0., Roll + Side * 30.).Quaternion();
				Step();
				TestTrue(TEXT("Torque needs a lowered wrist"), Lock.Contact.FingerLock == 0.f && !Lock.IsHolding());
				FClimbAnchor Shifted = Lock;
				Shifted.UpdateFingerLock(Fingers, Motion.Origin + Fingers.Palm - FVector(0., 0., 6.), I == 0);
				TestTrue(TEXT("Rig motion cannot simulate wrist drop"), Shifted.Contact.FingerLock == 0.f);
				Fingers.Palm.Z -= 2.;
				Step();
				TestTrue(TEXT("Partial turn is not yet a lock"), Lock.Contact.FingerLock > 0.f &&
					Lock.Contact.FingerLock < 1.f && !Lock.IsHolding());
				Fingers.Palm.Z -= 2.5;
				if (bDown) Fingers.Squeeze = 0.f;
				Step();
				TestTrue(TEXT("Lock needs a squeeze to take weight"), Lock.IsHolding() == !bDown);
				Fingers.Squeeze = 1.f;
				Step();
				TestTrue(TEXT("Set lock takes weight with crimp effort"), Lock.Grip == EClimbGrip::FingerJam &&
					Lock.Contact.bThumbDown == bDown && Lock.Contact.Quality < .31f && Motion.Origin.Z == 0.);
				Fingers.Palm.Z -= 5.;
				Step();
				TestTrue(TEXT("Only a lock above the pull stop can lift the climber"),
					Motion.Origin.Z == (Z == 115.f ? 0. : 5.) && Lock.IsHolding());
			}
		}
	}
	// Reproduce a sideways hand in the wide section where the playtest
	// recorded a zero-quality jam. Also try seating a fist against one wall.
	for (int32 I : {0, 1})
	{
		const double Side = I ? 1. : -1.;
		for (bool bDown : {false, true})
		for (bool bFist : {false, true})
		{
			Motion.Place(false);
			Samples[1-I] = {};
			const double Z = bFist ? 260. : 549.;
			const FVector Placed = Wall->CrackPoint(Z) + FVector(5., Side * (bFist ? 2. : 0.), 0.);
			const FRotator Rotation = bFist ? FRotator(73., 0., bDown ? 180. : 0.) :
				FRotator(17., 0., Side * (bDown ? -90. : 90.));
			Samples[I] = {Placed - Motion.Origin, 1.f, true, Rotation.Quaternion()};
			Step();
			const FClimbAnchor& Jam = Motion.Hands[I];
			TestTrue(TEXT("Insertion by itself does not make a jam"), IsJam(Jam.Preview) &&
				Jam.Contact.FingerCount >= 2 && Jam.Contact.Quality == 0.f && !Jam.IsHolding());
			Samples[I].Palm.Z -= 2.;
			Step();
			TestTrue(TEXT("One-sided placement gives no leverage"), !Jam.IsHolding() && Motion.Origin.Z == 0.);
		}
	}
	Motion.Place(false);
	Samples[0] = Samples[1] = {};
	const double FirstLedge = ClimbLedges::Heights[0];
	bool bFinger = false, bHand = false, bFist = false, bStack = false, bRim = false;
	EClimbTransition Result = EClimbTransition::None;
	for (int32 Move = 0; Move < 30 && Result == EClimbTransition::None; ++Move)
	{
		const int32 I = Move % 2;
		const double Side = I ? 1. : -1.;
		// Aim for a straight stretch that can take the knuckles, up to
		// 17 cm above the eyes. Keep enough room for a 40 cm pull.
		const FClimbCrack& Seam = FClimbCrack::Nearest(0., Wall->GetClimbLevel());
		float Z = float(FMath::Min(Motion.Origin.Z + 180., FirstLedge - 5.));
		while (Z > Motion.Origin.Z + 167. && FMath::Abs(Seam.Point(Z + 8.).Y - Seam.Point(Z).Y) > 1.) --Z;
		const FVector2D Edges = Seam.Section(1.5f, Z);
		const double Gap = Edges.Y - Edges.X;
		const bool bThin = Gap < FClimbContact::HandWidthCm;
		const bool bWide = Gap >= FClimbContact::FistWidthCm;
		const bool bTop = Z >= FirstLedge - 6.;
		const FVector Target = bTop ? FVector(-4., Side * 18., Z)
			: Wall->CrackPoint(Z) + FVector(bThin ? -6. : 5., 0., 0.);
		const FRotator Rotation = bTop ? FRotator(70., 0., 0.) : bWide ? FRotator(70., 0., 180.)
			: FRotator(bThin ? 0. : 18., 0., -90. * Side);
		Samples[I] = {Target - Motion.Origin, 1.f, true, Rotation.Quaternion()};
		Step();
		const FClimbAnchor& Anchor = Motion.Hands[I];
		if (bThin)
		{
			Samples[I].Rotation = FRotator(0., 0., -60. * Side).Quaternion();
			for (int32 Frame = 0; Frame < 30 && !Anchor.IsHolding(); ++Frame)
			{
				Samples[I].Palm.Z -= .5;
				Step();
			}
		}
		if (!TestTrue(FString::Printf(TEXT("Hand %d attaches at %.1f cm"), I, Z), Anchor.IsHolding())) return false;
		if (!bTop)
		{
			TestTrue(TEXT("Jam type fits the gap"), (Anchor.Grip == EClimbGrip::FingerJam) == bThin &&
				IsFist(Anchor.Grip) == bWide && IsJam(Anchor.Grip));
		}
		bFinger |= Anchor.Grip == EClimbGrip::FingerJam;
		bHand |= Anchor.Grip == EClimbGrip::HandJam;
		bFist |= Anchor.Grip == EClimbGrip::FistJam;
		bStack |= Anchor.Grip == EClimbGrip::ThumbFistStack;
		bRim |= Anchor.Grip == EClimbGrip::Ledge && Anchor.Contact.Point.Z >= FirstLedge - .1;
		Samples[1-I].Squeeze = 0.f;
		const FTransform Locked = Anchor.PalmWorld;
		for (int32 Frame = 0; Frame < 40 && Result == EClimbTransition::None; ++Frame)
		{
			Samples[I].Palm.Z -= 1.;
			Result = Step();
			if (!TestTrue(TEXT("Placement held through pull"), Anchor.PalmWorld.Equals(Locked))) return false;
		}
	}
	TestTrue(TEXT("First pitch used fingers, hands, fists, stacks and the lip"), bFinger && bHand && bFist && bStack && bRim);
	if (!TestTrue(TEXT("The old summit leads onto a ledge"), Result == EClimbTransition::Stand)) return false;

	constexpr double Summit = 6000.;
	const FClimbCrack& Crack = FClimbCrack::Nearest(0.);
	if (!TestTrue(TEXT("Lindhallen's central crack reaches the 60 m rim"), Crack.Height == Summit &&
		FMath::IsNearlyEqual(Wall->RimAt(Crack.Point(Summit).Y).Z, Summit, .01))) return false;
	constexpr int32 Ledges = UE_ARRAY_COUNT(ClimbLedges::Heights);
	for (int32 I = 0; I < Ledges; ++I)
	{
		const float GripStrength = Motion.Hands[0].GripStrength;
		const float Reserve = Motion.Stamina;
		if (!FinishMantle(*this, **Wall, Motion, false)) return false;
		const FVector Stance = Wall->StandingBase(I);
		if (!TestTrue(TEXT("Stand behind the ledge lip"), Motion.bOnLedge && !Motion.bOnTop &&
			Motion.Origin.Equals(Stance) && Stance.Z == ClimbLedges::Heights[I] &&
			Stance.X > Crack.MouthX(Stance.Z) && Stance.X < Crack.MouthX(Stance.Z + 1.))) return false;
		TestEqual(TEXT("Mantling preserves fatigue"), Motion.Hands[0].GripStrength, GripStrength);
		TestEqual(TEXT("Mantling preserves shared stamina"), Motion.Stamina, Reserve);
		// Hands are completely free well beyond the ordinary fall delay.
		Samples[0] = {{23., -22., 106.}, 0.f, true};
		Samples[1] = {{23., 22., 106.}, 0.f, true};
		for (int32 Frame = 0; Frame < 90; ++Frame)
		{
			if (!TestTrue(TEXT("Rest hands-free on the ledge"), Step() == EClimbTransition::None &&
				Motion.Origin.Equals(Stance) && !Motion.Hands[0].IsHolding() && !Motion.Hands[1].IsHolding())) return false;
		}
		TestTrue(TEXT("Free hands recover during the rest"),
			FMath::IsNearlyEqual(Motion.Hands[0].GripStrength, FMath::Min(1.f, GripStrength + .10f), .001f));
		TestTrue(TEXT("A ledge rest rebuilds shared stamina"), Motion.Stamina >= FMath::Min(100.f, Reserve + 5.9f));
		// Release just above the floor after trying the next grip.
		FClimbMotion Miss = Motion;
		Miss.Origin.Z += .1;
		const FVector Head(0., 0., 163.);
		for (int32 Frame = 0; Frame < 40; ++Frame) Result = Miss.Step(**Wall, Samples, Head, 1.f / 90.f);
		TestTrue(TEXT("A millimetre of controller drift settles onto the ledge"),
			Result == EClimbTransition::None && Miss.bOnLedge && Miss.Origin.Equals(Stance));
		Miss = Motion;
		Miss.Origin.Z += 3.1;
		for (int32 Frame = 0; Frame < 40 && Result == EClimbTransition::None; ++Frame)
			Result = Miss.Step(**Wall, Samples, Head, 1.f / 90.f);
		TestTrue(TEXT("A short slip above the shelf lands back on it"),
			Result == EClimbTransition::Stand && Miss.Origin.Z == Stance.Z && Miss.Landing.Equals(Stance));
		Miss.Stand();
		TestTrue(TEXT("Standing cancels downward velocity"), Miss.bOnLedge && !Miss.IsFalling());
		Miss = Motion;
		Miss.Origin.Y += ClimbLedges::HalfWidth + 10.;
		for (int32 Frame = 0; Frame < 40; ++Frame) Result = Miss.Step(**Wall, Samples, Head, 1.f / 90.f);
		TestTrue(TEXT("The ledge cannot support a climber beyond its end"),
			Result == EClimbTransition::None && Miss.IsFalling() && Miss.Origin.Z < Stance.Z);
		const double Next = I + 1 < Ledges ? ClimbLedges::Heights[I + 1] : Summit;
		if (!ClimbPitch(*this, **Wall, Motion, Next)) return false;
	}
	if (!FinishMantle(*this, **Wall, Motion, true)) return false;
	TestTrue(TEXT("Standing at sixty metres"), Motion.bOnTop && FMath::IsNearlyEqual(Motion.Origin.Z, Summit, .01));
	Samples[0].Squeeze = Samples[1].Squeeze = 1.f;
	for (int32 Frame = 0; Frame < 92; ++Frame) Result = Step();
	TestTrue(TEXT("Holding through the mantle does not restart"), Result == EClimbTransition::None);
	Samples[0].Squeeze = Samples[1].Squeeze = 0.f;
	Step();
	Samples[0].Squeeze = Samples[1].Squeeze = 1.f;
	for (int32 Frame = 0; Frame < 92; ++Frame) Result = Step();
	TestTrue(TEXT("Two grips leave the player free to clip the summit"), Result == EClimbTransition::None && Motion.bOnTop);
	Motion.Place(false);
	TestTrue(TEXT("Restart clears summit and ledge support"), Motion.Origin.Equals(FClimbMotion::Base) &&
		!Motion.bOnTop && !Motion.bOnLedge);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClimbDropTest, "TradDadVR.Climbing.ExposedEdges",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FClimbDropTest::RunTest(const FString& Parameters)
{
	UWorld* World = ClimbTestWorld();
	if (!TestNotNull(TEXT("Run in game world"), World)) return false;
	TActorIterator<AClimbingCrag> Wall(World);
	if (!TestTrue(TEXT("Wall has spawned"), bool(Wall))) return false;
	const auto Level = Wall->GetClimbLevel();
	ON_SCOPE_EXIT { Wall->SetClimbLevel(Level); };
	Wall->SetClimbLevel(EClimbLevel::Hallinden);
	const FClimbInput Free[2] = {{{}, 0.f, true}, {{}, 0.f, true}};
	const FVector Head(0., 0., 163.);
	for (double Y : {-3180., 20., 1190., 4540.})
	{
		FClimbMotion M;
		const FVector Rim = Wall->RimAt(Y);
		M.Landing = Rim + FVector(110., 0., 0.);
		M.Place(true);
		M.Origin.X = Rim.X + 9.;
		M.Step(**Wall, Free, {-24., 0., 155.}, .05f);
		TestTrue(TEXT("A brief look over the local rim warns without falling"), M.bOnTop && M.EdgeWarning > 0.f);
		auto Lean = M;
		Lean.Step(**Wall, Free, {-39., 0., 155.}, .05f);
		TestTrue(TEXT("Room-scale movement past the rim drops the climber"), Lean.IsFalling() && !Lean.bOnTop);
		M.Walk(**Wall, Head, {-16., 0., 0.});
		M.Step(**Wall, Free, Head, .05f);
		TestTrue(TEXT("No invisible summit barrier off route"), M.IsFalling() && M.Origin.Z < Rim.Z);
	}
	FClimbMotion M;
	M.Origin = {-343., 0., 0.};
	M.Walk(**Wall, Head, {0., 4920., 0.});
	TestTrue(FString::Printf(TEXT("Walk up the actual shelf to the last start %s"), *M.Origin.ToString()),
		M.Origin.Y == 4920. && FMath::IsNearlyEqual(M.Origin.Z, 1980., 1.));
	const double Drop = Wall->EdgeOverhang(M.Origin, false);
	if (!TestTrue(TEXT("Terrace lip near the start"), FMath::Abs(Drop) < 1500.)) return false;
	M.Origin.X += Drop + 6.;
	M.Origin.Z = M.GroundZ = Wall->GroundHeight(M.Origin);
	M.Step(**Wall, Free, {-39., 0., 150.}, .04f);
	TestTrue(TEXT("Physical step off eastern terrace drops into the field"), M.IsFalling());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClimbLeanTest, "TradDadVR.Climbing.LedgeLean",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FClimbLeanTest::RunTest(const FString& Parameters)
{
	UWorld* World = ClimbTestWorld();
	if (!TestNotNull(TEXT("Run in the game world"), World)) return false;
	TActorIterator<AClimbingCrag> Wall(World);
	if (!TestTrue(TEXT("Wall has spawned"), bool(Wall))) return false;
	const FClimbInput Free[2] = {{{-10., -20., 100.}, 0.f, true}, {{-10., 20., 100.}, 0.f, true}};
	for (int32 I = 0; I < ClimbLedges::For(Wall->GetClimbLevel()).Num(); ++I)
	{
		FClimbMotion Motion;
		const FVector Stance = Wall->StandingBase(I);
		Motion.Landing = Stance;
		Motion.Stand();
		const auto Look = [&](FVector Head, int32 Frames)
		{
			EClimbTransition Next = EClimbTransition::None;
			for (int32 Frame = 0; Frame < Frames && Next == EClimbTransition::None; ++Frame)
				Next = Motion.Step(**Wall, Free, Head, 1.f / 90.f);
			return Next;
		};
		const FVector Centre(0., 0., 163.);
		const FVector Lip(-ClimbLedges::Inset, 0., 145.);
		const FVector Limit = Lip - FVector(40., 0., 0.);
		const FVector Beyond = Limit - FVector(.1, 0., 0.);
		TestTrue(TEXT("Measure from the mouth, even over the recessed crack"),
			FMath::IsNearlyZero(Wall->LedgeOverhang(Stance, Stance + Lip), .001));
		Look(Centre, 2);
		TestEqual(TEXT("No warning in the resting position"), Motion.EdgeWarning, 0.f);
		Look(Lip + FVector(10., 0., 0.), 30);
		const float Approach = Motion.EdgeWarning;
		Look(Lip, 30);
		TestTrue(TEXT("Warning grows before crossing the lip"),
			Approach > 0.f && Approach < Motion.EdgeWarning && Motion.EdgeWarning < 1.f);
		const float AtLip = Motion.EdgeWarning;
		Look(Limit, 1);
		TestTrue(TEXT("An abrupt lean eases in"), Motion.EdgeWarning > AtLip && Motion.EdgeWarning < 1.f);
		TestTrue(TEXT("A sustained 40 cm lean leaves feet planted"),
			Look(Limit, 100) == EClimbTransition::None && Motion.bOnLedge && Motion.Origin.Equals(Stance) &&
			Motion.UnheldTime == 0.f);
		TestTrue(TEXT("One millimetre farther starts the grace period"),
			Look(Beyond, 25) == EClimbTransition::None && !Motion.bOnLedge && Motion.UnheldTime > .25f);
		TestEqual(TEXT("Warning stays at maximum during recovery"), Motion.EdgeWarning, 1.f);
		TestTrue(TEXT("Retreat restores support before the fall"),
			Look(Centre, 1) == EClimbTransition::None && Motion.bOnLedge && Motion.UnheldTime == 0.f);
		TestTrue(TEXT("Warning eases back after retreat"), Motion.EdgeWarning > 0.f && Motion.EdgeWarning < 1.f);
		Look(Centre, 75);
		TestEqual(TEXT("Retreat restores the original view"), Motion.EdgeWarning, 0.f);
		for (double Side : {-1., 1.})
		{
			// Find the corner from outside the rolled lip. Adjacent buttresses
			// can obstruct the head, so check the footprint separately.
			const FVector Outside(Limit.X, Side * ClimbLedges::HalfWidth, Limit.Z);
			const FVector Corner = Outside + FVector::ForwardVector * Wall->LedgeOverhang(Stance, Stance + Outside);
			const FVector Diagonal = Corner + FVector(-24., Side * 32., 0.);
			TestTrue(TEXT("Corners use one radial allowance"),
				FMath::IsNearlyEqual(Wall->LedgeOverhang(Stance, Stance + Diagonal), 40., .001) &&
				Wall->LedgeOverhang(Stance, Stance + Diagonal - FVector::ForwardVector) > 40.);
			if (Side < 0.)
				TestTrue(TEXT("Lean around the open left corner"),
					Look(Diagonal, 40) == EClimbTransition::None && Motion.bOnLedge);
		}
		Look(Centre, 1);
		TestTrue(TEXT("Staying beyond the limit starts a fall"),
			Look(Beyond, 30) == EClimbTransition::None && Motion.IsFalling() && Motion.Origin.Z < Stance.Z);
		TestTrue(TEXT("The departure shelf cannot catch a committed fall"),
			Look(Beyond, 45) == EClimbTransition::None && Motion.Origin.Z < Stance.Z - 100.);
		TestTrue(TEXT("A fall off the front reaches the ground beneath that route"),
			Look(Beyond, 300) == EClimbTransition::ReturnToBase &&
			Motion.Origin.Z == Wall->GroundHeight(Motion.Origin + Beyond) &&
			(I == ClimbLedges::CornerStation ? Motion.Origin.Z > 1700. : Motion.Origin.Z == 0.));
		Motion.Place(false);
		TestEqual(TEXT("Respawn clears the warning immediately"), Motion.EdgeWarning, 0.f);
		TestFalse(TEXT("Respawn stops the fall"), Motion.IsFalling());
		Motion.Landing = Stance;
		Motion.Stand();
		Motion.Origin.X -= ClimbLedges::Inset + 1.;
		TestTrue(TEXT("Pulling the stance off the front cannot grant another 40 cm"),
			Look(Centre, 30) == EClimbTransition::None && Motion.IsFalling());
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClimbFallTest, "TradDadVR.Climbing.Fall",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FClimbFallTest::RunTest(const FString& Parameters)
{
	UWorld* World = ClimbTestWorld();
	if (!TestNotNull(TEXT("Run in the game world"), World)) return false;
	TActorIterator<AClimbingCrag> Wall(World);
	if (!TestTrue(TEXT("Wall has spawned"), bool(Wall))) return false;
	const FVector Head(0., 0., 163.);
	const FClimbInput Open[2] = {{{32., -21., 145.}, 0.f, true}, {{40., 24., 155.}, 0.f, true}};
	for (int32 Hz : {30, 72, 90, 120})
	{
		const float Dt = 1.f / Hz;
		FClimbMotion Motion;
		Motion.Origin = FVector(-85., 0., 5800.);
		const FClimbInput Untracked[2] = {};
		for (int32 Frame = 0; Frame < Hz; ++Frame) Motion.Step(**Wall, Untracked, Head, Dt);
		TestTrue(TEXT("Controller loss alone cannot start a fall"),
			!Motion.IsFalling() && Motion.Origin.Z == 5800. && Motion.UnheldTime == 0.f);
		EClimbTransition Next = EClimbTransition::None;
		for (int32 Frame = 0; Frame < Hz; ++Frame)
		{
			Next = Motion.Step(**Wall, Open, Head, Dt);
			if (!TestTrue(TEXT("Grace and free fall stay in the current climb"), Next == EClimbTransition::None)) return false;
		}
		TestTrue(TEXT("First second includes 0.32 s of grace and 0.68 s of gravity"),
			FMath::IsNearlyEqual(Motion.FallSpeed, 981. * .68, .01) &&
			FMath::IsNearlyEqual(Motion.Origin.Z, 5800. - .5 * 981. * .68 * .68, .01));
		TestTrue(TEXT("Falling hands follow the tracked palms"),
			Motion.Hands[0].PalmWorld.GetLocation().Equals(Motion.Origin + Open[0].Palm) &&
			Motion.Hands[1].PalmWorld.GetLocation().Equals(Motion.Origin + Open[1].Palm));
		int32 Frames = Hz;
		while (Next == EClimbTransition::None && Frames < 5 * Hz)
		{
			const double Before = Motion.Origin.Z;
			Next = Motion.Step(**Wall, Open, Head, Dt);
			if (!TestTrue(TEXT("Height decreases without crossing the ground"),
				Motion.Origin.Z < Before && Motion.Origin.Z >= 0.)) return false;
			++Frames;
		}
		const double Flight = FMath::Sqrt(2. * 5800. / 981.);
		TestTrue(TEXT("Impact time scales with drop height across refresh rates"),
			Next == EClimbTransition::ReturnToBase && Motion.Origin.Z == 0. &&
			FMath::Abs(Frames * Dt - .32 - Flight) <= Dt &&
			FMath::IsNearlyEqual(Motion.FallSpeed, 981. * Flight, .01));
	}

	// A stalled frame can span the whole gap to a shelf. Only the part
	// of the trajectory directly over the tread should stop there.
	const FVector Shelf = Wall->StandingBase(1);
	for (bool bOverRock : {true, false})
	{
		FClimbMotion Motion;
		Motion.Origin = Shelf + FVector(bOverRock ? 0. : -35., 0., 30.);
		const EClimbTransition Hit = Motion.Step(**Wall, Open, Head, .75f);
		TestTrue(TEXT("Landing uses the footprint at the crossing without the lean allowance"),
			bOverRock ? Hit == EClimbTransition::Stand && Motion.Origin.Z == Shelf.Z :
			Hit == EClimbTransition::None && Motion.Origin.Z < Shelf.Z);
	}
	FClimbMotion Motion;
	Motion.Origin.Z = 390.;
	Motion.Step(**Wall, Open, Head, .45f);
	FClimbInput Grab[2] = {{}, {}};
	Grab[0] = {FVector(-6., -31., 132.) - Motion.Origin, 1.f, true, FRotator(59., 0., 0.).Quaternion()};
	Motion.Step(**Wall, Grab, Head, .01f);
	TestTrue(TEXT("Passing a hold in free fall cannot plant a hand"), Motion.IsFalling() &&
		!Motion.Hands[0].IsHolding() && Motion.Hands[0].Preview == EClimbGrip::Free);
	Motion.Place(false);
	TestTrue(TEXT("Manual respawn interrupts flight"), !Motion.IsFalling() && Motion.Origin.Equals(FClimbMotion::Base));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClimbLevelTest, "TradDadVR.Climbing.Levels",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FClimbLevelTest::RunTest(const FString& Parameters)
{
	UWorld* World = ClimbTestWorld();
	if (!TestNotNull(TEXT("Run in the game world"), World)) return false;
	TActorIterator<AClimbingCrag> Wall(World);
	if (!TestTrue(TEXT("Wall has spawned"), bool(Wall))) return false;
	ON_SCOPE_EXIT { Wall->SetClimbLevel(EClimbLevel::Hallinden); };

	for (const EClimbLevel Level : {EClimbLevel::BirchSlab, EClimbLevel::RavensEdge})
	{
		Wall->SetClimbLevel(Level);
		const FClimbCrack& Crack = FClimbCrack::Nearest(0., Level);
		const double Height = Level == EClimbLevel::BirchSlab ? 700. : 2000.;
		if (!TestTrue(TEXT("The selected wall and its seam reach the same summit"),
			Wall->GetClimbLevel() == Level && Crack.Height == Height &&
			FMath::IsNearlyEqual(Wall->RimAt(Crack.Point(Height).Y).Z, Height, .01))) return false;

		FClimbMotion Motion;
		if (!ClimbPitch(*this, **Wall, Motion, Height)) return false;
		if (!FinishMantle(*this, **Wall, Motion, true)) return false;
		TestTrue(TEXT("Standing at the selected summit"), FMath::IsNearlyEqual(Motion.Origin.Z, Height, .01));
		Motion.Place(false);
		TestTrue(TEXT("Respawn at the same wall with free hands"), Wall->GetClimbLevel() == Level &&
			Motion.Origin.Equals(FClimbMotion::Base) && !Motion.bOnTop &&
			!Motion.Hands[0].IsHolding() && !Motion.Hands[1].IsHolding());
		Motion.Origin.Z = Height - 100.;
		const FClimbInput Free[2] = {{{20., -20., 135.}, 0.f, true}, {}};
		const FVector Head(0., 0., 163.);
		TestTrue(TEXT("Falling at this crag starts above ground"),
			Motion.Step(**Wall, Free, Head, .5f) == EClimbTransition::None && Motion.IsFalling());
		TestTrue(TEXT("This crag also waits for impact before respawn"),
			Motion.Step(**Wall, Free, Head, 3.f) == EClimbTransition::ReturnToBase && Motion.Origin.Z == 0.);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVanControlsTest, "TradDadVR.Climbing.VanControls",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FVanControlsTest::RunTest(const FString& Parameters)
{
	FVanMenu Camp;
	FClimbMotion Motion;
	Protection::FRack Gear;
	Camp.Enter(EPlayScene::Cabin, Motion, Gear);
	FClimbTracking Tracking;
	Tracking.Update(Motion, true, {0., 0., 165.}, 35., FVanMenu::Site.Rotator().Yaw);
	const FVector Eye = Motion.Origin + Tracking.Head;
	FClimbInput Input[2];
	auto Reach = [&](FVector P, float Trigger, bool bBack = false)
	{
		Input[1].Palm = P - Motion.Origin;
		Input[1].bTracked = true;
		Input[1].Rotation = Motion.BodyRotation;
		Input[1].Trigger = Trigger;
		return Camp.Update(Eye, Motion.BodyRotation, Motion, Input, Gear, false, bBack, 1.f / 72.f);
	};
	const FVector Board = FVanMenu::Site.TransformPosition({9., 85., 191.});
	Reach(Board, 0.f);
	TestTrue(TEXT("Sandbox has no training costs"), !Reach(Board, 1.f) && Camp.Hover == FVanMenu::ETarget::None);
	Camp.Career.bActive = true;
	Reach(Board, 0.f);
	TestTrue(TEXT("Index trigger opens the gym directly"), Reach(Board, 1.f) == EPlayScene::Gym && !Camp.Catalog.IsOut());
	Reach(Board, 0.f);
	Input[1].Squeeze = 1.f;
	TestTrue(TEXT("Grabbing the physical board opens the gym"), Reach(Board, 0.f) == EPlayScene::Gym);
	Input[1].Squeeze = 0.f;
	Camp.Career.bActive = false;
	const FVector Catalog = FVanMenu::Site.TransformPosition(FVanMenu::Store);
	Reach(Catalog, 0.f);
	TestTrue(TEXT("Catalog available in Sandbox"), !Reach(Catalog, 1.f) && Camp.Catalog.bReading);
	for (int32 J = 0; J < 40; ++J) Reach(Catalog, 1.f);
	const FVector Finger = Motion.BodyRotation.RotateVector(FClimbingHand::PointingTip(false));
	auto Tap = [&](double X, double Y)
	{
		const auto Palm = Camp.Catalog.Pose.TransformPosition({-2., (X-250.) * FTopoBook::CmPerPixel,
			(350.-Y) * FTopoBook::CmPerPixel}) - Finger;
		Reach(Palm,0.f);
		Reach(Palm,1.f);
	};
	Tap(410.,650.);
	TestTrue(TEXT("Sandbox can browse the equipment"), Camp.Page==1 && !Camp.bReturns);
	Tap(400.,45.);
	TestFalse(TEXT("Sandbox has no returns"), Camp.bReturns);
	TSet<int32> Stock;
	for (int32 P=0; P<CatalogPage::Count(); ++P)
		for (int32 R=0; R<CatalogPage::Rows; ++R)
			if (const int32 Item=CatalogPage::Item(P,R); Item!=INDEX_NONE) Stock.Add(Item);
	TestEqual(TEXT("All upgrades and all sizes are in print"), Stock.Num(), 6+Protection::Catalogue().Num());
	const FString TestFile = TEXT("Shop_") + FGuid::NewGuid().ToString();
	Camp.Career.Load(TestFile);
	Camp.Career.bActive = true;
	Camp.Career.Cash = 120;
	Tap(80.,650.);
	TestEqual(TEXT("Previous turns one leaf"), Camp.Page,0);
	Tap(74.,650.);
	TestEqual(TEXT("Previous wraps to the largest cam"), Camp.Page,CatalogPage::Count()-1);
	const int32 Large = CatalogPage::Item(Camp.Page,5)-6;
	Tap(225.,558.);
	TestTrue(TEXT("Click on the illustrated cam buys the matching model"), Camp.Career.Cash==0 &&
		Camp.Career.Owned[Large]==1 && Protection::Catalogue()[Large].Width==15.);
	Tap(400.,45.);
	Tap(225.,558.);
	TestTrue(TEXT("Return a loose cam from the same row"), Camp.bReturns &&
		Camp.Career.Cash==120 && Camp.Career.Owned[Large]==0);
	const FVector Close = Camp.Catalog.Pose.TransformPosition(FTopoBook::CloseCentre) - Finger;
	Reach(Close, 0.f);
	TestTrue(TEXT("The X clears the catalog row highlight"), Camp.Hover == FVanMenu::ETarget::Close &&
		Camp.Focus == INDEX_NONE && Camp.IsPointing(1));
	Reach(Close, 1.f);
	TestFalse(TEXT("X closes the catalog"), Camp.Catalog.bReading);
	for (int32 J = 0; J < 26; ++J) Reach(Eye, 0.f);
	TestTrue(TEXT("Catalog returns to the kitchen"), Camp.CanOpenMenu() && Camp.Catalog.Pose.Equals(Camp.Catalog.Home));
	for (const TCHAR* Suffix : {TEXT("A"), TEXT("B")}) UGameplayStatics::DeleteGameInSlot(TestFile+Suffix,0);
	Camp.Career = FCareer{};
	const FVector Shelf = Camp.Books[1].Home.TransformPosition({-6., 0., 0.});
	Reach(Shelf, 0.f);
	TestTrue(TEXT("Reaching does not open a book"), Camp.CanOpenMenu() && Camp.Hover == FVanMenu::ETarget::Book);
	Input[1].Squeeze = 1.f;
	for (int32 I = 0; I < 40; ++I) Reach(Shelf, 0.f);
	TestTrue(TEXT("Grip lifts the Birch book"), Camp.Books[1].IsReady());
	for (const auto& Book : Camp.Books)
		if (&Book != &Camp.Books[1]) TestTrue(TEXT("Other volumes remain on the shelf"), Book.Pose.Equals(Book.Home));
	const FVector Map = Camp.Books[1].Pose.TransformPosition({-2., 0., 0.}) - Finger;
	TestTrue(TEXT("Holding the opening grip previews without travelling"), !Reach(Map, 0.f) &&
		Camp.IsPointing(1) && Camp.Books[1].Highlighted == FTopoBook::EChoice::Visit);
	// Aim at the middle of the angled left page, then the locked last row.
	auto RoutePalm = [&](double Z)
	{
		return Camp.Books[1].Pose.TransformPosition({-7., -16., Z}) - Finger;
	};
	TestTrue(TEXT("A held grip highlights the route without leaving the van"), !Reach(RoutePalm(0.), 0.f) &&
		Camp.Books[1].HighlightedRoute == 2 && Camp.Books[1].Highlighted == FTopoBook::EChoice::None);
	Input[1].Squeeze = 0.f;
	Reach(RoutePalm(0.), 0.f);
	TestTrue(TEXT("Trigger on the middle route in the van travels to Birch Slab"),
		Reach(RoutePalm(0.), 1.f) == EPlayScene::Crag && Camp.Destination == Destinations[1].Level &&
		Camp.ArrivalRoute == 2 && Camp.ResumeBelay == INDEX_NONE);
	Reach(RoutePalm(11.), 0.f);
	TestTrue(TEXT("A page heading clears the highlight and cannot start a route"),
		!Reach(RoutePalm(11.), 1.f) && Camp.Books[1].HighlightedRoute == INDEX_NONE);
	Camp.Career.bActive = true;
	Reach(RoutePalm(-7.4), 0.f);
	TestTrue(TEXT("A locked route cannot be chosen on a partially unlocked page"),
		!Reach(RoutePalm(-7.4), 1.f) && Camp.Books[1].HighlightedRoute == INDEX_NONE);
	Camp.Career.bActive = false;
	Reach(Map, 0.f);
	Input[1].Squeeze = 1.f;
	TestTrue(TEXT("A fresh grip on the map still chooses the approach"), Reach(Map, 0.f) == EPlayScene::Crag &&
		Camp.Destination == Destinations[1].Level && Camp.ArrivalRoute == INDEX_NONE);
	Input[1].Squeeze = 0.f;
	Reach(Map, 0.f, true);
	TestFalse(TEXT("Back closes the book"), Camp.Books[1].bReading);
	for (int32 I = 0; I < 32; ++I) Reach(Eye, 0.f);
	TestTrue(TEXT("The book returns to its own shelf position"),
		Camp.Books[1].Open == 0.f && Camp.Books[1].Pose.Equals(Camp.Books[1].Home));
	Input[0] = {FVanMenu::Site.TransformPosition(FVanMenu::Seat) - Motion.Origin, 0.f, true};
	Reach(Eye, 0.f);
	Input[0].Squeeze = 1.f;
	TestFalse(TEXT("Gripping the harness does not open racking"), Reach(Eye, 0.f).IsSet());
	Input[0].Squeeze = 0.f;
	Input[0].Trigger = 1.f;
	TestTrue(TEXT("The left trigger on the harness opens racking"), Reach(Eye, 0.f) == EPlayScene::Table);

	const FClimberSave Temp = FClimberSave::Create(false);
	Camp.LoadClimber(Temp, {});
	Camp.Enter(EPlayScene::Table, Motion, Gear);
	Input[0] = {{0.,0.,130.},0.f,true};
	Input[1] = {{0.,0.,130.},0.f,true};
	auto PointDoor = [&](int32 Hand)
	{
		return Camp.Update(Motion.Origin + Tracking.Head, Motion.BodyRotation, Motion, Input, Gear,
			false, false, 1.f / 72.f, 0.f, Hand);
	};
	PointDoor(1);
	Input[0].Trigger = 1.f;
	TestFalse(TEXT("The other hand cannot click the door"), PointDoor(1).IsSet());
	Input[0].Trigger = 0.f;
	Gear.Hands[1].Supply = 1;
	Input[1].Trigger = 1.f;
	TestTrue(TEXT("Gear in hand blocks door selection"), !PointDoor(1) && Camp.Hover == FVanMenu::ETarget::None);
	Gear.Hands[1].Supply = INDEX_NONE;
	TestFalse(TEXT("Releasing a piece cannot forward a held trigger"), PointDoor(1).IsSet());
	Input[1].Trigger = 0.f;
	Input[1].Palm = Gear.Mat.Frame.GetLocation() - Motion.Origin;
	PointDoor(1);
	Input[1].Squeeze = 1.f;
	TestFalse(TEXT("Grabbing from the mat takes priority over a remote door grip"), PointDoor(1).IsSet());
	Input[1].Squeeze = 0.f;
	Input[1].Palm = {0.,0.,130.};
	PointDoor(1);
	Input[1].Squeeze = 1.f;
	TestTrue(TEXT("A free hand can grip the distant door"), PointDoor(1) == EPlayScene::Cabin);
	Input[1].Squeeze = 0.f;
	PointDoor(0);
	Input[0].Trigger = 1.f;
	TestTrue(TEXT("The left trigger can also select the distant door"), PointDoor(0) == EPlayScene::Cabin);
	Input[0].Trigger = 0.f;
	Input[0].Palm = FVanMenu::Site.TransformPosition(FVanMenu::Door) - Motion.Origin;
	PointDoor(INDEX_NONE);
	Input[0].Trigger = 1.f;
	TestTrue(TEXT("Direct door reach is preserved"), PointDoor(INDEX_NONE) == EPlayScene::Cabin);
	TestTrue(TEXT("Clean up the disposable rack"), Temp.DeleteFiles());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBookInteractionTest, "TradDadVR.Climbing.Books.Interaction",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FBookInteractionTest::RunTest(const FString& Parameters)
{
	for (int32 Hz : {45, 90})
	{
		FVanMenu Camp;
		FClimbMotion Motion;
		Protection::FRack Gear;
		Camp.Enter(EPlayScene::Cabin, Motion, Gear);
		const FQuat Look = FVanMenu::Site.GetRotation() * FRotator(0., -90., 0.).Quaternion();
		FVector Head(0., 0., 163.);
		FClimbInput Input[2];
		auto Step = [&](int32 Frames = 1)
		{
			for (int32 I = 0; I < Frames; ++I)
				TestFalse(TEXT("No travel while handling books"),
					Camp.Update(Motion.Origin + Head, Look, Motion, Input, Gear, false, false, 1.f / Hz).IsSet());
		};
		auto Cover = [&](int32 I, const FTopoBook& Book)
		{
			Input[I] = {Book.Home.GetLocation() - Motion.Origin, 0.f, true, Look};
		};
		auto Point = [&](int32 I, const FTopoBook& Book, FVector Local)
		{
			Input[I].Palm = Book.Pose.TransformPosition(Local) - Motion.Origin
				- Look.RotateVector(FClimbingHand::PointingTip(I == 0));
		};
		Cover(0, Camp.Catalog);
		Step();
		Input[0].Squeeze = 1.f;
		Step(Hz / 2);
		TestTrue(TEXT("Left grip opens the catalog"), Camp.Catalog.IsReady());
		Point(0, Camp.Catalog, {-2., 6., -10.});
		Step();
		TestTrue(TEXT("Opening grip cannot turn a page"), Camp.Page == 0 &&
			Camp.Focus == CatalogPage::Next && Camp.IsPointing(0));
		Input[0].bTracked = false;
		Step(Hz * 2);
		TestTrue(TEXT("Lost hand tracking drops only the gesture"), !Camp.IsPointing(0) && Camp.Catalog.IsReady());
		Input[0].bTracked = true;
		Step();
		TestEqual(TEXT("Held grab cannot click on reacquisition"), Camp.Page, 0);
		Input[0].Squeeze = 0.f;
		Step();
		Input[0].Squeeze = 1.f;
		Step(3);
		TestEqual(TEXT("A fresh grip turns exactly one page"), Camp.Page, 1);
		Cover(1, Camp.Guide);
		Step();
		Input[1].Trigger = 1.f;
		Step();
		TestTrue(TEXT("Press on another cover takes priority over an idle fingertip"),
			Camp.Guide.bReading && !Camp.Catalog.bReading && !Camp.IsPointing(0));
		Step(Hz / 2);
		TestTrue(TEXT("Catalog returns home while Climbing 101 opens"), Camp.Guide.IsReady() &&
			Camp.Catalog.Pose.Equals(Camp.Catalog.Home));
		Input[0].Palm = Input[1].Palm = FVector::ZeroVector;
		Step(Hz * 2);
		TestTrue(TEXT("101 stays open while both hands rest"), Camp.Guide.IsReady());
		Point(1, Camp.Guide, {-2., 0., 4.4});
		Step();
		TestTrue(TEXT("Other hand can point while still holding the opening trigger"),
			Camp.IsPointing(1) && !Camp.IsPointing(0) && Camp.Guide.Highlighted == FTopoBook::EChoice::Yes);
		Input[1].Trigger = 0.f;
		Point(1, Camp.Guide, {-2., 0., 0.});
		Step();
		TestTrue(TEXT("Pointing between buttons clears the highlight"), Camp.IsPointing(1) &&
			Camp.Guide.Highlighted == FTopoBook::EChoice::None);
		Point(1, Camp.Guide, {-2., 0., -4.4});
		Step();
		Input[1].Squeeze = 1.f;
		Step(Hz / 2);
		TestTrue(TEXT("Grip selects No"), Camp.CanOpenMenu() && Camp.Guide.Pose.Equals(Camp.Guide.Home));

		auto& Tips = Camp.Tips;
		const FTransform Counter = Camp.Guide.Home;
		const FTransform Lower = Tips.Home.GetRelativeTransform(FVanMenu::Site);
		const double Bottom = Lower.TransformPosition({1.35, 0., -12.15}).Z;
		TestTrue(TEXT("102 stands cover out on the shelf below the topos"),
			FMath::IsWithinInclusive(Bottom, 94.4, 94.6) && Lower.TransformPosition({-1.35, 0., 12.15}).Z < 117.6 &&
			Lower.GetUnitAxis(EAxis::X).Y < -.97 && Lower.TransformPosition({1.43, 0., 12.15}).Y > -69.);
		Input[1] = {FVector::ZeroVector, 0.f, true, Look};
		for (double Edge : {-11., 0., 11.})
		{
			Input[0] = {Counter.TransformPosition({-3., 0., Edge}) - Motion.Origin, 0.f, true, Look};
			Step();
			TestTrue(TEXT("The counter book selects only 101 across its cover"), Camp.Hover == FVanMenu::ETarget::Tutorial);
			Input[0].Palm = Tips.Home.TransformPosition({-3., 0., Edge}) - Motion.Origin;
			Step();
			TestTrue(TEXT("The whole lower cover selects 102"), Camp.Hover == FVanMenu::ETarget::Tips);
		}
		Input[0].Squeeze = 1.f;
		Step(Hz / 2);
		TestTrue(TEXT("Lifting 102 leaves 101 on the counter"), Tips.IsReady() && !Camp.CanOpenMenu() &&
			Camp.Guide.Pose.Equals(Counter));
		Point(0, Tips, {-2., 4., -9.});
		Step();
		TestTrue(TEXT("The opening grip does not turn a page"), Tips.Turn == 1 && Tips.Spread == 0);
		for (int32 J = 1; J < FClimbingTips::Count; ++J)
		{
			Input[0].Squeeze = 0.f;
			Step();
			Input[0].Squeeze = 1.f;
			Step(3);
			TestEqual(TEXT("One tip per fresh grip"), Tips.Spread, J);
		}
		TestEqual(TEXT("The last spread has no Next button"), Tips.Turn, 0);
		Point(1, Tips, {-2., -4., -9.});
		Input[1].Trigger = 1.f;
		Step();
		TestEqual(TEXT("The other hand can turn back"), Tips.Spread, FClimbingTips::Count - 2);
		Input[0].Palm = Input[1].Palm = FVector::ZeroVector;
		Head = {0., -48., 89.};
		Step(Hz * 2);
		TestTrue(TEXT("A small step back and a crouch keep the same 102 spread"),
			Tips.IsReady() && Tips.Spread == FClimbingTips::Count - 2);
		Head = {0., 0., 163.};
		Input[1].Trigger = 0.f;
		Point(1, Tips, FTopoBook::CloseCentre);
		Step();
		Input[1].Trigger = 1.f;
		Step(Hz / 2);
		TestTrue(TEXT("The X returns 102 to the lower shelf"), Camp.CanOpenMenu() &&
			Tips.Pose.Equals(Tips.Home) && Camp.Guide.Pose.Equals(Counter));

		Cover(0, Camp.Books[0]);
		Step();
		Input[0].Trigger = 1.f;
		Step(Hz / 2);
		Point(0, Camp.Books[0], {-2., 0., 0.});
		Step();
		Cover(1, Camp.Books[1]);
		Step();
		Input[1].Squeeze = 1.f;
		Step(Hz / 2);
		TestTrue(TEXT("Changing topos puts the first volume back"), Camp.Books[1].IsReady() &&
			Camp.Books[0].Pose.Equals(Camp.Books[0].Home));
		Point(1, Camp.Books[1], {-2., 0., 0.});
		Input[0].Palm = FVector::ZeroVector;
		Step(Hz / 2);
		TestTrue(TEXT("One nearby hand keeps the book open"), Camp.Books[1].IsReady());
		Input[1].Palm = FVector::ZeroVector;
		Step(Hz * 2);
		TestTrue(TEXT("Lowering both hands stops pointing but leaves the topo open"),
			!Camp.IsPointing(1) && Camp.Books[1].IsReady());
		Head.Y = -85.;
		Step(Hz / 5);
		Head.Y = 0.;
		Step(Hz);
		TestTrue(TEXT("A momentary excursion does not shelve the book"), Camp.Books[1].IsReady());
		Head.Y = -85.;
		Step(Hz);
		TestTrue(TEXT("A physical walk away shelves the book and releases the menu"),
			Camp.CanOpenMenu() && Camp.Books[1].Pose.Equals(Camp.Books[1].Home));
		Head.Y = 0.;

		Cover(1, Tips);
		Step();
		Input[1].Squeeze = 1.f;
		Step(Hz / 2);
		Input[1].Squeeze = 0.f;
		Camp.Walk(Motion, FVanMenu::Site.TransformVector({65., 0., 0.}));
		Step(Hz);
		TestTrue(TEXT("Short locomotion keeps 102 open"), Tips.IsReady());
		Camp.Walk(Motion, FVanMenu::Site.TransformVector({100., 0., 0.}));
		Step(Hz);
		TestTrue(TEXT("Walking along the aisle shelves 102"), Camp.CanOpenMenu() && Tips.Pose.Equals(Tips.Home));

		Camp.Career.bActive = true;
		Cover(1, Camp.Books[0]);
		Step();
		Input[1].Squeeze = 1.f;
		Step(Hz / 2);
		Input[1].Squeeze = 0.f;
		Point(1, Camp.Books[0], {-2., 0., 0.});
		Step();
		Input[1].Trigger = 1.f;
		Step();
		TestTrue(TEXT("A locked crag can be read but cannot be visited"),
			Camp.Books[0].IsReady() && Camp.Books[0].Highlighted == FTopoBook::EChoice::Locked);
		Point(1, Camp.Books[0], FTopoBook::CloseCentre);
		Step();
		Input[0].Trigger = 0.f;
		Step();
		Input[0].Trigger = 1.f;
		Step();
		TestTrue(TEXT("An empty hand cannot click the other fingertip's X"), Camp.Books[0].IsReady());
		Input[1].Trigger = 0.f;
		Step();
		Input[1].Trigger = 1.f;
		Step(Hz / 2);
		TestTrue(TEXT("A locked topo still has a working X"), Camp.CanOpenMenu());
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClimbMenuTest, "TradDadVR.Climbing.Menu",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FClimbMenuTest::RunTest(const FString& Parameters)
{
	FClimbMenu Menu;
	Menu.Update(true, 0.f, false);
	Menu.Update(true, -1.f, false);
	Menu.Update(false, -.8f, false);
	TestTrue(TEXT("A held button and stick give a single step"), Menu.bOpen && Menu.Selection == 1);
	TestTrue(TEXT("Cancel preserves the climb"), Menu.Update(true, 0.f, false) == FClimbMenu::EAction::None && !Menu.bOpen);
	Menu.Update(false, 0.f, false);
	Menu.Update(true, 0.f, false);
	TestTrue(TEXT("Resume closes without respawning"), Menu.Update(false, 0.f, true) == FClimbMenu::EAction::None && !Menu.bOpen);
	Menu.Update(true, 0.f, false);
	Menu.Update(false, -1.f, false);
	TestTrue(TEXT("The only other pause action returns to the van"),
		Menu.Update(false, 0.f, true) == FClimbMenu::EAction::Van);

	UWorld* World = ClimbTestWorld();
	if (!TestNotNull(TEXT("Run in the game world"), World)) return false;
	TActorIterator<AClimbingPawn> Player(World);
	if (!TestTrue(TEXT("Climber has spawned"), bool(Player))) return false;
	AClimbingPawn* Pawn = *Player;
	auto* Input = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(World->GetFirstLocalPlayerFromController());
	const auto* Context = LoadObject<UInputMappingContext>(nullptr, TEXT("/Game/Input/IMC_Menu.IMC_Menu"));
	if (!TestTrue(TEXT("Menu inputs active"), Input && Context && Input->HasMappingContext(Context))) return false;
	for (const TCHAR* Profile : {TEXT("ValveIndex"), TEXT("OculusTouch")})
	{
		auto CheckKey = [&](const TCHAR* Button, const UInputAction* Action)
		{
			const FKey Key(*FString::Printf(TEXT("%s_%s"), Profile, Button));
			TestTrue(Key.ToString(), Context->GetMappings().ContainsByPredicate([&](const FEnhancedActionKeyMapping& M)
			{
				return M.Key == Key && M.Action == Action;
			}));
		};
		CheckKey(FCString::Strcmp(Profile,TEXT("ValveIndex"))==0 ? TEXT("Left_Thumbstick_Click") :
			TEXT("Left_Menu_Click"), Pawn->ToggleMenu);
		CheckKey(TEXT("Right_A_Click"), Pawn->SelectMenu);
		CheckKey(TEXT("Right_B_Click"), Pawn->CallTopo);
		CheckKey(TEXT("Right_Thumbstick_Y"), Pawn->NavigateMenu);
	}

	// Drive the pawn through Enhanced Input. Leave a neutral frame between
	// presses and wait for the real fade before checking each destination.
	auto Press = [Input](UInputAction* Action, FInputActionValue Value = true)
	{
		ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Input, Action, Value]()
		{
			Input->InjectInputForAction(Action, Value, {}, {});
		}, 0.f));
		ADD_LATENT_AUTOMATION_COMMAND(FWaitForEngineFramesCommand(3));
	};
	// Exercise the real world-space targets and SaveGame path without
	// reading back into, or overwriting, the player's standard rack.
	const auto Original = Pawn->Camp.Standard;
	const int32 OriginalBelay = Pawn->Camp.ElCapBelay();
	const FString Slot = Pawn->Camp.SaveSlot;
	Pawn->Camp.SaveSlot = TEXT("TestRack_") + FGuid::NewGuid().ToString();
	TestTrue(TEXT("Play starts inside the van"), Pawn->Camp.Scene == EPlayScene::Cabin &&
		Pawn->Camp.Van.Mesh->IsVisible() && !Pawn->Gear.Mat.bVisible && !Pawn->Rope.Knot.Mesh->IsVisible());
	const auto& Cabin = Pawn->Camp;
	double PreviousEdge = 3.5;
	for (const FTopoBook& Book : Cabin.Books)
	{
		const auto IntoVan = Book.Home.GetRelativeTransform(FVanMenu::Site);
		// Shelf uprights have inner faces at 3.5 and 78.5 cm.
		const double Left = IntoVan.TransformPosition({0., -9.1, 0.}).X;
		const double Right = IntoVan.TransformPosition({0., 8.7, 0.}).X;
		TestTrue(TEXT("Each binding clears its neighbours and the uprights"), Left > PreviousEdge && Right < 78.5);
		const double Bottom = IntoVan.TransformPosition({1.35, 0., -12.15}).Z;
		TestTrue(TEXT("Each closed book rests on the shelf"), FMath::IsWithinInclusive(Bottom, 120.35, 120.55));
		PreviousEdge = Right;
	}
	const auto* Bundle = Cabin.Van.Mesh->GetProcMeshSection(1);
	TestTrue(TEXT("The hanging rope uses the live lead's woven sheath"), Bundle &&
		!Bundle->ProcVertexBuffer.IsEmpty() && Cabin.Van.Mesh->GetMaterial(1) == Pawn->RopeMaterial);
	const auto* Harness = Cabin.Harness.Mesh->GetProcMeshSection(0);
	if (TestNotNull(TEXT("The seat harness has its own mesh"), Harness))
	{
		const FTransform IntoVan = Cabin.Harness.Mesh->GetComponentTransform().GetRelativeTransform(FVanMenu::Site);
		TestTrue(TEXT("The visible waist and leg loops are within the selection volume"),
			!Harness->ProcVertexBuffer.IsEmpty() && !Harness->ProcVertexBuffer.ContainsByPredicate([&](const FProcMeshVertex& V)
			{
				return !Cabin.HarnessReach.IsInside(IntoVan.TransformPosition(V.Position));
			}));
	}
	auto Key = [Pawn](FKey Button, bool bDown)
	{
		ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Pawn, Button, bDown]()
		{
			Pawn->GetWorld()->GetFirstPlayerController()->InputKey(
				FInputKeyEventArgs::CreateSimulated(Button,bDown ? IE_Pressed : IE_Released,bDown ? 1.f : 0.f));
		}, 0.f));
		ADD_LATENT_AUTOMATION_COMMAND(FWaitForEngineFramesCommand(3));
	};
	auto Shot = [this](FString Name)
	{
		if (!FParse::Param(FCommandLine::Get(), TEXT("VanShots"))) return;
		// Record intent even if the renderer never writes the file.
		AddInfo(FString::Printf(TEXT("Requested van capture %s.png"), *Name));
		ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Name]()
		{
			FScreenshotRequest::RequestScreenshot(Name, false, false);
		}, .25f));
		ADD_LATENT_AUTOMATION_COMMAND(FWaitForEngineFramesCommand(3));
	};
	if (FParse::Param(FCommandLine::Get(), TEXT("VanShots")))
	{
		ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Pawn]()
		{
			Pawn->Saves.Open();
		}, 0.f));
		Shot(TEXT("SaveMenu"));
		ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Pawn]()
		{
			Pawn->Saves.Setup.Page = FSaveSetup::EPage::Configure;
			Pawn->Saves.bChanged = true;
		}, 0.f));
		Shot(TEXT("CareerDifficulty"));
		ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Pawn]()
		{
			auto& Setup = Pawn->Saves.Setup;
			Setup.Page = FSaveSetup::EPage::Custom;
			Setup.Difficulty = FClimbDifficulty::EMode::Custom;
			Setup.CustomCareer.bFatal = true;
			Pawn->Saves.bChanged = true;
		}, 0.f));
		Shot(TEXT("CustomDifficulty"));
		ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Pawn]()
		{
			auto& Setup = Pawn->Saves.Setup;
			Setup.Page = FSaveSetup::EPage::Configure;
			Setup.Difficulty = FClimbDifficulty::EMode::TradDad;
			Setup.Focus = 4;
			Pawn->Saves.bChanged = true;
		}, 0.f));
		Shot(TEXT("HardCareer"));
		ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Pawn]()
		{
			Pawn->Saves.Setup.bCareer = false;
			Pawn->Saves.bChanged = true;
		}, 0.f));
		Shot(TEXT("SandboxDifficulty"));
		ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Pawn]()
		{
			auto& Setup = Pawn->Saves.Setup;
			Setup.Page = FSaveSetup::EPage::Custom;
			Setup.Difficulty = FClimbDifficulty::EMode::Custom;
			Setup.Focus = 1;
			Setup.CustomSandbox.Strength = 5;
			Setup.CustomSandbox.Boldness = 2;
			Setup.CustomSandbox.Gear.bDrop = true;
			Pawn->Saves.bChanged = true;
		}, 0.f));
		Shot(TEXT("SandboxCustom"));
		ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Pawn]()
		{
			Pawn->Saves.Setup.Page = FSaveSetup::EPage::Configure;
			Pawn->Saves.Setup.Focus = 7;
			Pawn->Saves.bChanged = true;
		}, 0.f));
		Shot(TEXT("SandboxPreview"));
		ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Pawn]()
		{
			// A full, scrolled page without touching any player files.
			auto& Menu = Pawn->Saves;
			Menu.Setup = {};
			Menu.Entries.Reset();
			for (int32 I=0; I<8; ++I)
			{
				auto& Row = Menu.Entries.AddDefaulted_GetRef();
				Row.Game = FClimberSave::Create(I%3!=0);
				Row.Mode = FClimbDifficulty::EMode(I%4);
				Row.bClassic = I == 6;
				Row.Climbs = I*2;
				Row.Earned = 415*I;
				Row.Strength = I%6;
				Row.Boldness = I/2;
				Row.Cash = I*130;
			}
			Menu.Selection = 7;
			Menu.First = 2;
			Menu.bChanged = true;
		}, 0.f));
		Shot(TEXT("SavedGames"));
		ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this,Pawn]()
		{
			// Aim through a real world widget with the desktop renderer.
			auto* Panel=Pawn->MenuPanel.Get();
			const FTransform Pose=Panel->GetComponentTransform();
			const FVector Goal=Pose.TransformPosition({0.,-195.,-75.});
			const FVector Grip=Pose.GetLocation()+Pose.GetRotation().RotateVector({82.,23.,-21.});
			auto Aim = [&](int32 I,float Pull)
			{
				Pawn->Laser.Rays[I].Sample(FTransform(Grip),FTransform((Goal-Grip).Rotation(),Grip),true,Pull,1.f/90.f);
			};
			Aim(0,0.f);
			Aim(1,0.f);
			const auto Hover=Pawn->Laser.Point(Panel);
			TestTrue(TEXT("Right laser reaches selected game"),Hover.Hand==1 && Hover.World.Equals(Goal,.01));
			Aim(0,1.f);
			const auto Hit=Pawn->Laser.Point(Panel);
			TestTrue(TEXT("Left trigger takes over"),Hit.Hand==0 && Hit.bClick);
			Pawn->Saves.Selection=Pawn->Saves.PointAt(Hit.Pixel);
			Pawn->Saves.Draw(*Panel,true);
		}, 0.f));
		Shot(TEXT("LaserPointer"));
		ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this,Pawn]()
		{
			for (auto* Part : {&Pawn->Laser.Beam,&Pawn->Laser.Dot})
			{
				auto* Mesh = Part->Mesh.Get();
				TestTrue(TEXT("Laser visible"), Mesh && Mesh->IsVisible() && !Mesh->bHiddenInGame);
				TestTrue(TEXT("Laser rendered over the panel"), Mesh && Mesh->WasRecentlyRendered(0.5f));
			}
			const auto Pose=Pawn->MenuPanel->GetComponentTransform();
			const FVector Goal=Pose.TransformPosition({0.,150.,160.});
			const FVector Grip=Pose.GetLocation()+Pose.GetRotation().RotateVector({78.,-55.,-19.});
			Pawn->Laser.Rays[0].bValid=false;
			Pawn->Laser.Rays[1].Sample(FTransform(Grip),FTransform((Goal-Grip).Rotation(),Grip),true,0.f,1.f/90.f);
			const auto Hit=Pawn->Laser.Point(Pawn->MenuPanel.Get());
			Pawn->Saves.Selection=Pawn->Saves.PointAt(Hit.Pixel);
			Pawn->Saves.Draw(*Pawn->MenuPanel,true);
		}, .65f));
		Shot(TEXT("ExtendedLaser"));
		ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this,Pawn]()
		{
			Pawn->Laser.Reset();
			const FVector2D Bin(1184.,307.);
			Pawn->Saves.Update(0,0,false,false,&Bin);
			Pawn->Saves.Update(0,0,true,false,&Bin);
			TestTrue(TEXT("Bin opens the confirmation screen"), Pawn->Saves.Confirm.bOpen);
		}, 0.f));
		Shot(TEXT("ConfirmDelete"));
		ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Pawn]()
		{
			Pawn->Saves.bOpen = false;
			Pawn->Laser.Reset();
			Pawn->MenuPanel->SetVisibility(false);
			auto& C = Pawn->Camp;
			C.Career.bActive = true;
			C.Career.XP = 138;
			C.Enter(EPlayScene::Gym, Pawn->Motion, Pawn->Gear);
		}, 0.f));
		Shot(TEXT("TrainingGym"));
		auto TrainingShot = [Pawn, &Shot](const TCHAR* Name, int32 Level, int32 XP, float Across)
		{
			ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Pawn, Level, XP, Across]()
			{
				auto& C = Pawn->Camp;
				C.Career.XP = XP;
				C.Career.Boldness = Level == 5 ? 5 : 0;
				C.Career.Technique = Level;
				FClimbInput Hands[2];
				const FVector Eye = Pawn->Motion.Origin + Pawn->Tracking.Head;
				C.Gym.Update(C.Career, Eye, Hands, false, false, 0.f);
				C.Gym.Update(C.Career, Eye, Hands, false, false, Across);
			}, 0.f));
			Shot(Name);
		};
		TrainingShot(TEXT("TrainingBoldness"),1,450,1.f);
		TrainingShot(TEXT("TrainingTechnique"),1,450,1.f);
		TrainingShot(TEXT("TrainingBoldnessMax"),5,450,-1.f);
		TrainingShot(TEXT("TrainingRoof"),5,450,1.f);
		ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Pawn]()
		{
			auto& C = Pawn->Camp;
			C.Career.Boldness = 0;
			C.Career.Technique = 1;
			C.Career.XP = 138;
			C.Enter(EPlayScene::Cabin, Pawn->Motion, Pawn->Gear);
			C.Career.Cash = 145;
			FClimbInput Hand[2];
			Hand[0].bTracked=true;
			Hand[0].Palm=FVanMenu::Site.TransformPosition(FVanMenu::Store) - Pawn->Motion.Origin;
			for (float T : {0.f,1.f})
			{
				Hand[0].Trigger=T;
				C.Update(Pawn->Motion.Origin+Pawn->Tracking.Head, Pawn->Motion.BodyRotation,
					Pawn->Motion, Hand, Pawn->Gear, false, false, .6f);
			}
			C.Page = CatalogPage::Count()-1;
			C.PrintCatalog();
		}, 0.f));
		Shot(TEXT("GearCatalog"));
		auto PointAtCatalog = [Pawn](FVector Point)
		{
			ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Pawn, Point]()
			{
				const FVector Goal = Pawn->Camp.Catalog.Pose.TransformPosition(Point);
				Pawn->DesktopPalm[1] = Pawn->Tracking.Calibration.InverseTransformPosition(Goal - Pawn->Motion.Origin)
					- FRotator(59., 0., 0.).RotateVector(FClimbingHand::PointingTip(false));
			}, 0.f));
		};
		PointAtCatalog({-2., -6., 1.5});
		Shot(TEXT("CatalogPoint"));
		PointAtCatalog(FTopoBook::CloseCentre + FVector(-1., 1., -.5));
		Shot(TEXT("BookClose"));
		Press(Pawn->SelectMenu);
		ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, Pawn]()
		{
			TestTrue(TEXT("Selecting the floating X returns the catalog"), Pawn->Camp.CanOpenMenu() &&
				!Pawn->Camp.Catalog.CloseButton->IsVisible());
			Pawn->Motion.BodyRotation = FVanMenu::Site.GetRotation() * FRotator(0., -90., 0.).Quaternion();
			Pawn->Tracking.Calibration.SetRotation(Pawn->Motion.BodyRotation);
			Pawn->DesktopPalm[1] = FVector(29., 22., 106.);
			Pawn->DesktopPalm[0] = Pawn->Tracking.Calibration.InverseTransformPosition(
				Pawn->Camp.Guide.Home.GetLocation() - Pawn->Motion.Origin);
		}, .4f));
		Press(Pawn->SelectMenu);
		ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Pawn]()
		{
			const FVector Goal = Pawn->Camp.Guide.Pose.TransformPosition({-2., -4., 4.4});
			Pawn->DesktopPalm[0] = Pawn->Tracking.Calibration.InverseTransformPosition(Goal - Pawn->Motion.Origin)
				- FRotator(59., 0., 0.).RotateVector(FClimbingHand::PointingTip(true));
		}, .55f));
		Shot(TEXT("Climbing101"));
		ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, Pawn]()
		{
			TestTrue(TEXT("101 is open before walking to the shelf"), Pawn->Camp.Guide.IsReady());
			Pawn->DesktopPalm[0] = FVector(29., -22., 106.);
		}, 0.f));
		Key(EKeys::NumPadSix, true);
		ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([](){}, .72f));
		Key(EKeys::NumPadSix, false);
		ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([](){}, .72f));
		Shot(TEXT("Climbing102Shelf"));
		ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, Pawn]()
		{
			TestTrue(TEXT("Walking down the aisle returns 101 beside the mug"), !Pawn->Camp.HasBookOut() &&
				FVanMenu::Site.InverseTransformPosition(Pawn->Motion.Origin).X > 20. &&
				Pawn->Camp.Guide.Pose.GetLocation().Equals(FVanMenu::Site.TransformPosition(FVanMenu::Kitchen)));
			Pawn->DesktopPalm[0] = Pawn->Tracking.Calibration.InverseTransformPosition(
				Pawn->Camp.Tips.Home.TransformPosition({-5., 0., 0.}) - Pawn->Motion.Origin);
		}, 0.f));
		ADD_LATENT_AUTOMATION_COMMAND(FWaitForEngineFramesCommand(3));
		Press(Pawn->SelectMenu);
		ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, Pawn]()
		{
			auto& Tips = Pawn->Camp.Tips;
			TestTrue(TEXT("Both 102 pages are open"), Tips.IsReady() && Tips.Notes->IsVisible() && Tips.Topo->IsVisible());
			const FVector Goal = Tips.Pose.TransformPosition({-2., 4., -9.});
			Pawn->DesktopPalm[0] = Pawn->Tracking.Calibration.InverseTransformPosition(Goal - Pawn->Motion.Origin)
				- FRotator(59., 0., 0.).RotateVector(FClimbingHand::PointingTip(true));
		}, .55f));
		for (int32 J = 0; J < FClimbingTips::Count; ++J)
		{
			if (J) Press(Pawn->SelectMenu);
			Shot(FString::Printf(TEXT("Climbing102_%d"), J+1));
		}
		ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Pawn]()
		{
			Pawn->DesktopPalm[0] = FVector(29., -22., 106.);
			Pawn->Camp.Career = FCareer{};
			Pawn->Camp.Enter(EPlayScene::Cabin, Pawn->Motion, Pawn->Gear);
			Pawn->Tracking.Calibration.SetRotation(Pawn->Motion.BodyRotation);
		}, 0.f));
	}
	Shot(TEXT("VanInterior"));
	auto Face = [Pawn](double Degrees, bool bForInput = false)
	{
		if (!bForInput && !FParse::Param(FCommandLine::Get(), TEXT("VanShots"))) return;
		ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Pawn, Degrees]()
		{
			const FQuat R = FVanMenu::Site.GetRotation() * FRotator(0., Degrees, 0.).Quaternion();
			Pawn->Tracking.Calibration.SetRotation(R);
			Pawn->Motion.BodyRotation = R;
		}, 0.f));
	};
	Face(-46.);
	Shot(TEXT("Kitchen"));
	Face(62.);
	Shot(TEXT("SideDoor"));
	Face(108.);
	Shot(TEXT("RopePeg"));
	Face(180.,true);
	Shot(TEXT("Bunk"));
	ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Pawn]()
	{
		Pawn->DesktopPalm[1] = FVector(16.,22.,90.);
	}, 0.f));
	Key(EKeys::T,true);
	ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this,Pawn]()
	{
		TestTrue(TEXT("Aiming from outside reach highlights only the bed"),
			Pawn->Camp.Hover == FVanMenu::ETarget::Bed && Pawn->Laser.Dot.Mesh->IsVisible() &&
			Pawn->Camp.Bed.Glow.R > .1f && Pawn->Camp.Van.Glow == FLinearColor::Transparent);
	}, 0.f));
	Shot(TEXT("BedTarget"));
	Key(EKeys::RightMouseButton,true);
	ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this,Pawn]()
	{
		const auto& Dialog = Pawn->Camp.Quit;
		TestTrue(TEXT("Clicking the bed opens Quit with Cancel focused"),
			Dialog.bOpen && !Pawn->Saves.bOpen && Pawn->MenuPanel->IsVisible() &&
			Dialog.Title == TEXT("Quit Trad Dad VR?") && Dialog.Focus == 0);
	}, 0.f));
	Shot(TEXT("ConfirmQuit"));
	Key(EKeys::RightMouseButton,false);
	Key(EKeys::T,false);
	Press(Pawn->ToggleMenu);
	ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this,Pawn]()
	{
		TestTrue(TEXT("Back cancels Quit without opening Saves"),
			!Pawn->Camp.Quit.bOpen && !Pawn->Saves.bOpen && !Pawn->MenuPanel->IsVisible());
		Pawn->DesktopPalm[1] = FVector(56.,22.,90.);
	}, 0.f));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForEngineFramesCommand(3));
	Press(Pawn->SelectMenu);
	ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this,Pawn]()
	{
		TestTrue(TEXT("Touching the mattress can also open Quit"), Pawn->Camp.Quit.bOpen);
	}, 0.f));
	Press(Pawn->SelectMenu);
	ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this,Pawn]()
	{
		TestTrue(TEXT("Choosing Cancel stays in the cabin"),
			!Pawn->Camp.Quit.bOpen && !Pawn->MenuPanel->IsVisible() && Pawn->Camp.Scene == EPlayScene::Cabin);
	}, 0.f));
	Face(0.,true);
	ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Pawn]()
	{
		Pawn->Camp.Walk(Pawn->Motion, FVanMenu::Site.TransformVector({140., 0., 0.}));
		Pawn->DesktopPalm[1] = FVector(64., 43., 79.);
	}, 0.f));
	Shot(TEXT("PassengerSeat"));
	Face(33.);
	Shot(TEXT("HarnessDetail"));
	if (FParse::Param(FCommandLine::Get(), TEXT("VanShots")))
	{
		ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Pawn]()
		{
			const FQuat Look = Pawn->Motion.BodyRotation * FRotator(-27.,0.,0.).Quaternion();
			const FVector Eye = Pawn->Tracking.Head;
			Pawn->Tracking.Calibration = FTransform(Look,Eye-Look.RotateVector(Eye));
		}, 0.f));
		Shot(TEXT("SeatClose"));
		ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Pawn]()
		{
			Pawn->Tracking.Calibration.SetLocation(FVector::ZeroVector);
		}, 0.f));
	}
	Face(0.);
	Press(Pawn->SelectMenu);
	ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, Pawn]()
	{
		TestTrue(TEXT("Harness opens the gear table"), Pawn->Camp.Scene == EPlayScene::Table &&
			Pawn->Gear.Mat.bVisible && Pawn->Gear.Mat.Table.Mesh->IsVisible() &&
			Pawn->Gear.Mat.Cloth.Mesh->IsVisible() && Pawn->Gear.Belt.Mesh->IsVisible());
		Pawn->Gear.Loadout = Protection::FLoadout::Starter();
		Pawn->Gear.Loadout.Add(15, 1);
	}, .55f));
	Shot(TEXT("VanTable"));
	Face(-90.,true);
	Shot(TEXT("VanExterior"));
	ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Pawn]()
	{
		Pawn->Camp.Walk(Pawn->Motion, FVanMenu::Site.TransformVector({0., 114., 0.}));
		Pawn->DesktopPalm[1] = FVector(32., 19., 130.);
	}, 0.f));
	Key(EKeys::T,true);
	ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this,Pawn]()
	{
		TestTrue(TEXT("Aiming from the far side of the table lights just the sliding door"),
			Pawn->Camp.Hover == FVanMenu::ETarget::Door && Pawn->Laser.Dot.Mesh->IsVisible() &&
			Pawn->Camp.SlidingDoor.Glow.G > .2f && Pawn->Camp.Van.Glow == FLinearColor::Transparent &&
			FVector::Dist(Pawn->Motion.Hands[1].PalmWorld.GetLocation(), FVanMenu::Site.TransformPosition(FVanMenu::Door)) > 150.);
	}, 0.f));
	Shot(TEXT("PointAtDoor"));
	Key(EKeys::RightMouseButton,true);
	Key(EKeys::RightMouseButton,false);
	Key(EKeys::T,false);
	ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, Pawn]()
	{
		FVanMenu Reload;
		Reload.SaveSlot = Pawn->Camp.SaveSlot;
		Reload.LoadStandard();
		TestTrue(TEXT("Sliding door returns and persists both red cams"), Pawn->Camp.Scene == EPlayScene::Cabin &&
			Reload.Standard.Count(1) == 7 && Reload.Standard[12].Size == 15 && Reload.Standard[12].Side == 1 &&
			Pawn->Camp.SlidingDoor.Glow == FLinearColor::Transparent && !Pawn->Laser.Dot.Mesh->IsVisible());
	}, .55f));
	auto AtBelay = [Pawn](int32 Belay)
	{
		return Pawn->Camp.Scene == EPlayScene::Crag && Pawn->Wall->GetClimbLevel() == EClimbLevel::ElCapitan &&
			Pawn->Rope.Belay == Belay && Pawn->Motion.bOnLedge && Pawn->Motion.CanWalk() &&
			Pawn->Motion.Origin.Equals(Pawn->Wall->StandingBase(Belay), .01);
	};
	auto ChooseBook = [this, Pawn, Press, Shot, AtBelay, Key](int32 J, int32 Belay = INDEX_NONE, int32 Route = INDEX_NONE)
	{
		ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, Pawn, J, Belay]()
		{
			TestTrue(TEXT("Ready to choose a book"), Pawn->Camp.Scene == EPlayScene::Cabin);
			// Supply a checkpoint to the menu only. Never write the player's save.
			if (Destinations[J].Level == EClimbLevel::ElCapitan) Pawn->Camp.SetElCapBelay(Belay);
			Pawn->Camp.Walk(Pawn->Motion, FVanMenu::Site.TransformVector({170., 0., 0.}));
			Pawn->Tracking.Calibration.SetRotation(FVanMenu::Site.GetRotation() * FRotator(0., -90., 0.).Quaternion());
			Pawn->DesktopPalm[0] = Pawn->Tracking.Calibration.InverseTransformPosition(
				Pawn->Camp.Books[J].Home.TransformPosition({-10., 0., 0.}) - Pawn->Motion.Origin);
		}, .55f));
		if (J == 0) Shot(TEXT("ShelfFocus"));
		Press(Pawn->SelectMenu);
		ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, Pawn, J]()
		{
			const auto& Book = Pawn->Camp.Books[J];
			TestTrue(TEXT("Only the chosen topo leaves the shelf"), Book.IsReady() &&
				!Book.Pose.Equals(Book.Home) && Book.Topo->IsVisible() && Book.CloseButton->IsVisible());
			for (const auto& Other : Pawn->Camp.Books)
				if (&Other != &Book) TestTrue(TEXT("Other covers remain in place"), Other.Pose.Equals(Other.Home));
			TestFalse(TEXT("The covered title stops ticking"), Book.Title->IsComponentTickEnabled());
			TestTrue(TEXT("The open page has a render target or a pending draw"),
				Book.Topo->GetRenderTarget() || Book.Topo->IsComponentTickEnabled());
			Pawn->DesktopPalm[0] = FVector(16., -32., 130.);
		}, .58f));
		if (Route != INDEX_NONE)
		{
			ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Pawn, J, Route]()
			{
				// Target the printed row in the widget's real angled coordinate system.
				const auto& Book = Pawn->Camp.Books[J];
				const int32 Count = ClimbRoutes::For(Destinations[J].Level).Num();
				const double Y = 88. + (Route + .5) * 535. / Count;
				const FVector Tip = Book.Notes->GetComponentTransform().TransformPosition({35., 0., 350. - Y});
				Pawn->DesktopPalm[0] = Pawn->Tracking.Calibration.InverseTransformPosition(Tip - Pawn->Motion.Origin)
					- FRotator(59., 0., 0.).RotateVector(FClimbingHand::PointingTip(true));
			}, 0.f));
			ADD_LATENT_AUTOMATION_COMMAND(FWaitForEngineFramesCommand(3));
			ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, Pawn, J, Route]()
			{
				TestTrue(TEXT("The left fingertip selects the printed route"), Pawn->Camp.IsPointing(0) &&
					Pawn->Camp.Books[J].HighlightedRoute == Route && Pawn->Camp.Hover == FVanMenu::ETarget::Route);
			}, 0.f));
			Shot(FString::Printf(TEXT("ShelfRoute%d"), J));
			Key(EKeys::LeftMouseButton, true);
			Key(EKeys::LeftMouseButton, false);
			ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, Pawn, J, Route, Belay]()
			{
				const auto& Line = ClimbRoutes::For(Destinations[J].Level)[Route];
				const auto* Start = Pawn->Wall->RouteStarts().FindByPredicate(
					[Route](const FRouteStart& Entry) { return Entry.Index == Route; });
				TestTrue(FString::Printf(TEXT("Arrive at the start of %s with the saved rack"), Line.Name),
					Pawn->Camp.Scene == EPlayScene::Crag && Pawn->Wall->GetClimbLevel() == Line.Level &&
					Pawn->Attempt.Line == &Line && Start && Pawn->Motion.Origin.Equals(Start->Feet, .01) &&
					Pawn->Gear.Mat.Frame.Equals(Start->Mat) && Pawn->Gear.Loadout.Count(1) == 7 &&
					!Pawn->Motion.bOnLedge && Pawn->Rope.Belay == INDEX_NONE && Pawn->Camp.ArrivalRoute == INDEX_NONE);
				if (Belay != INDEX_NONE) TestEqual(TEXT("Fresh start preserves the saved belay"), Pawn->Camp.ElCapBelay(), Belay);
			}, .56f));
			return;
		}
		if (Belay == INDEX_NONE) Shot(FString::Printf(TEXT("TopoOpen%d"), J));
		else Shot(TEXT("TopoContinue"));
		ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Pawn, J, Belay]()
		{
			const auto& Book = Pawn->Camp.Books[J];
			const FVector Goal = Book.Pose.TransformPosition({-2., 0., Belay == INDEX_NONE ? -3. : 4.4});
			Pawn->DesktopPalm[0] = Pawn->Tracking.Calibration.InverseTransformPosition(Goal - Pawn->Motion.Origin)
				- FRotator(59., 0., 0.).RotateVector(FClimbingHand::PointingTip(true));
		}, 0.f));
		ADD_LATENT_AUTOMATION_COMMAND(FWaitForEngineFramesCommand(3));
		ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, Pawn, J, Belay]()
		{
			TestTrue(TEXT("The fingertip lights the printed destination"), Pawn->Camp.IsPointing(0) &&
				Pawn->Camp.Books[J].Highlighted == (Belay == INDEX_NONE ? FTopoBook::EChoice::Visit : FTopoBook::EChoice::Yes));
		}, 0.f));
		if (Belay != INDEX_NONE) Shot(TEXT("TopoHighlighted"));
		else if (J == 0) Shot(TEXT("TopoVisit"));
		Press(Pawn->SelectMenu);
		ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, Pawn, J, Belay, AtBelay]()
		{
			if (Belay != INDEX_NONE)
			{
				TestTrue(TEXT("Continue restores the chosen station and the lead rope"), AtBelay(Belay));
				if (auto* Effects = Pawn->GetWorld()->GetParameterCollectionInstance(Pawn->LedgeEffects))
				{
					FClimbInput Palms[2]{};
					Palms[0].bTracked = true;
					for (double Z : {ElCap::Top(Belay) + 145.37, 65535.98, 89998.73, 90164.83})
					{
						TGuardValue<FTransform> Raised(Pawn->Motion.Hands[0].PalmWorld, FTransform(FVector(0., 0., Z)));
						Pawn->MoveRig(Palms);
						FLinearColor Left;
						TestTrue(TEXT("Palm height survives a half-precision round trip above the valley"),
							Effects->GetVectorParameterValue(TEXT("LeftPalm"), Left) && Left.A >= 1.f &&
							FMath::Abs(Z - 64. * float(FFloat16(Left.B)) - float(FFloat16(Left.A))) < .032);
					}
					Pawn->MoveRig();
				}
				return;
			}
			TestTrue(TEXT("Book starts a fresh climb with the saved configuration"), Pawn->Camp.Scene == EPlayScene::Crag &&
				Pawn->Wall->GetClimbLevel() == Destinations[J].Level && Pawn->Gear.Mat.bVisible &&
				Pawn->Gear.Mat.Cloth.Mesh->IsVisible() && !Pawn->Gear.Mat.Table.Mesh->IsVisible() &&
				!Pawn->Camp.Van.Mesh->IsVisible() && !Pawn->Camp.Harness.Mesh->IsVisible() &&
				!Pawn->Camp.Bulbs.Mesh->IsVisible() && Pawn->Gear.Loadout.Count(1) == 7 &&
				Pawn->Motion.Origin.Equals(FVanMenu::Approach));
			TestTrue(TEXT("The exterior is parked clear of the arrival stance"),
				Pawn->Camp.ParkedVan.Mesh->IsVisible() && Pawn->Camp.BlocksWalk(Pawn->Camp.Parking.GetLocation()) &&
				!Pawn->Camp.BlocksWalk(Pawn->Motion.Origin));
			for (double X : {-147.,153.})
			for (double Y : {-97.,97.})
			{
				const FVector P = Pawn->Camp.Parking.TransformPosition({X,Y,0.});
				TestTrue(TEXT("Each tyre meets the local ground"), FMath::Abs(P.Z-Pawn->Wall->GroundHeight(P)) < 5.);
			}
			for (const auto& Book : Pawn->Camp.Books)
				TestFalse(TEXT("Closed books do not tick during a climb"),
					Book.Title->IsComponentTickEnabled() || Book.Topo->IsComponentTickEnabled() ||
					Book.Notes->IsComponentTickEnabled() || Book.CloseButton->IsComponentTickEnabled());
			Pawn->Gear.Loadout.Add(15, 0);
			TestEqual(TEXT("Crag edits leave the standard alone"), Pawn->Camp.Standard.Count(0), 6);
		}, .56f));
	};
	ChooseBook(0);
	ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, Pawn]()
	{
		TestTrue(TEXT("Climbing effects loaded"), Pawn->LedgeEffects && Pawn->FearMaterial);
		if (auto* Effects = Pawn->GetWorld()->GetParameterCollectionInstance(Pawn->LedgeEffects))
		{
			FClimbInput Palms[2]{};
			Palms[0].bTracked = true;
			Palms[1].bTracked = false;
			const FVector P(-4., 25., 5998.73);
			TGuardValue<FTransform> Raised(Pawn->Motion.Hands[0].PalmWorld, FTransform(P));
			Pawn->MoveRig(Palms);
			FLinearColor Left, Right;
			TestTrue(TEXT("Only a visible palm shades the crag"),
				Effects->GetVectorParameterValue(TEXT("LeftPalm"), Left) &&
				Left.R == P.X && Left.G == P.Y && Left.A >= 1.f &&
				FMath::Abs(P.Z - float(FFloat16(Left.B)) - float(FFloat16(Left.A))) < .01 &&
				Effects->GetVectorParameterValue(TEXT("RightPalm"), Right) && Right == FLinearColor::Transparent);
			Pawn->MoveRig();
			TestTrue(TEXT("A rig reset clears the contact"),
				Effects->GetVectorParameterValue(TEXT("LeftPalm"), Left) && Left == FLinearColor::Transparent);
		}
		{
			TGuardValue<float> Fear(Pawn->Motion.Fear, 1.f);
			Pawn->MoveRig();
			TestTrue(TEXT("Fear dims the periphery"), Pawn->PeripheralMask->IsVisible());
			TGuardValue<TObjectPtr<UMaterialParameterCollection>> Ledge(Pawn->LedgeEffects, nullptr);
			TGuardValue<TObjectPtr<UMaterialInstanceDynamic>> Mask(Pawn->FearMaterial, nullptr);
			TGuardValue<FVector> Origin(Pawn->Motion.Origin, Pawn->Motion.Origin + FVector::UpVector);
			Pawn->MoveRig();
			TestFalse(TEXT("A missing fear material leaves the view clear"), Pawn->PeripheralMask->IsVisible());
			TestTrue(TEXT("Tracking continues without either effect"),
				Pawn->GetActorLocation().Equals(Pawn->Motion.Origin + Pawn->Tracking.Calibration.GetLocation()));
		}
		Pawn->MoveRig();
	}, 0.f));
	Shot(TEXT("Arrival"));
	Press(Pawn->WalkForward, -1.f);
	Press(Pawn->StickX[0], 1.f);
	Press(Pawn->StickX[1], 1.f);
	ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, Pawn]()
	{
		TestTrue(TEXT("Enhanced input moves, strafes and turns the rig"),
			Pawn->Motion.Origin.X < FClimbMotion::Base.X && Pawn->Motion.Origin.Y > 0. &&
			Pawn->Motion.BodyRotation.GetAxisX().Y > 0.);
	}, 0.f));
	Press(Pawn->ToggleMenu);
	ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, Pawn]()
	{
		TestTrue(TEXT("Menu opens with Resume selected"), Pawn->MenuPanel->IsVisible() && Pawn->Menu.Selection == 0);
		Pawn->Motion.Origin.Z = 350.;
		Pawn->Motion.Hands[0].Grip = EClimbGrip::Ledge;
		Pawn->Motion.Hands[0].GripStrength = .42f;
		Pawn->Motion.Stamina = 31.f;
	}, 0.f));
	Press(Pawn->NavigateMenu, -1.f);
	Press(Pawn->WalkForward, 1.f);
	Press(Pawn->StickX[1], -1.f);
	ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, Pawn]()
	{
		TestTrue(TEXT("Navigation freezes grip, height and stamina"), Pawn->Menu.Selection == 1 &&
			Pawn->Motion.Hands[0].IsHolding() && Pawn->Motion.Hands[0].GripStrength == .42f &&
			Pawn->Motion.Stamina == 31.f && Pawn->Motion.Origin.Z == 350.);
		TestTrue(TEXT("Walking and turning stay paused in the menu"),
			Pawn->Motion.Origin.X < FClimbMotion::Base.X && Pawn->Motion.BodyRotation.GetAxisX().Y > 0.);
	}, 0.f));
	// The desktop test shortcut still exercises fall and checkpoint recovery.
	auto ResetKey = [Pawn]()
	{
		ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Pawn]()
		{
			Pawn->GetWorld()->GetFirstPlayerController()->InputKey(
				FInputKeyEventArgs::CreateSimulated(EKeys::R, IE_Pressed, 1.f));
		}, 0.f));
		ADD_LATENT_AUTOMATION_COMMAND(FWaitForEngineFramesCommand(2));
		ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Pawn]()
		{
			Pawn->GetWorld()->GetFirstPlayerController()->InputKey(
				FInputKeyEventArgs::CreateSimulated(EKeys::R, IE_Released, 0.f));
		}, 0.f));
	};
	auto Confirm = [this, Pawn, ResetKey](EClimbLevel Expected)
	{
		ResetKey();
		ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, Pawn, Expected]()
		{
			TestTrue(TEXT("Back at the selected base with fresh hands"), !Pawn->MenuPanel->IsVisible() &&
				Pawn->Wall->GetClimbLevel() == Expected && Pawn->Motion.Origin.Equals(FClimbMotion::Base) &&
				Pawn->Motion.BodyRotation.IsIdentity() && Pawn->Tracking.Calibration.GetRotation().IsIdentity() &&
				!Pawn->Motion.bOnTop && !Pawn->Motion.Hands[0].IsHolding() && Pawn->Motion.Hands[0].GripStrength == 1.f &&
				Pawn->Motion.StaminaFraction() == 1.f);
		}, .5f));
	};
	Confirm(EClimbLevel::Hallinden);
	// Lose support with a piece in one hand. Exercise the live pawn's rack,
	// pause and manual respawn before it can hit the ground.
	ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Pawn]()
	{
		Pawn->Motion.Origin.Z = 3800.;
		Pawn->Motion.UnheldTime = .32f;
		Pawn->Gear.Pieces[0].Location = Protection::ELocation::Placed;
		Pawn->Gear.Pieces[1].Location = Protection::ELocation::InHand;
		Pawn->Gear.Pieces[1].Hand = 0;
		Pawn->Gear.Hands[0].Held = 1;
	}, 0.f));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForEngineFramesCommand(3));
	Press(Pawn->ToggleMenu);
	ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, Pawn]()
	{
		TestTrue(TEXT("A fall can be paused with the rack attached"), Pawn->Menu.bOpen &&
			Pawn->Motion.IsFalling() && Pawn->Motion.Origin.Z < 3800. &&
			Pawn->Gear.Pieces[0].Location == Protection::ELocation::Placed &&
			Pawn->Gear.Pieces[1].Location == Protection::ELocation::Rack && Pawn->Gear.Hands[0].Held == INDEX_NONE);
	}, 0.f));
	Press(Pawn->NavigateMenu, -1.f);
	Confirm(EClimbLevel::Hallinden);
	ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, Pawn]()
	{
		TestTrue(TEXT("Respawn ends the paused fall and restores the rack"), !Pawn->Motion.IsFalling() &&
			Pawn->Gear.Pieces[0].Location == Protection::ELocation::Rack);
	}, 0.f));
	auto SwitchBook = [&](int32 J, int32 Belay = INDEX_NONE, int32 Route = INDEX_NONE)
	{
		Press(Pawn->ToggleMenu);
		Press(Pawn->NavigateMenu, 1.f);
		Press(Pawn->SelectMenu);
		ChooseBook(J, Belay, Route);
	};
	for (int32 J = 1; J < UE_ARRAY_COUNT(Destinations); ++J) SwitchBook(J);
	constexpr int32 Checkpoint = 12;
	SwitchBook(6, INDEX_NONE, 0); // Virtual Reality, the only row on the page
	SwitchBook(0, INDEX_NONE, 4); // Elevated terrace
	SwitchBook(FVanMenu::ElCapBook, Checkpoint, 1); // Fresh start on the other face
	SwitchBook(FVanMenu::ElCapBook, Checkpoint);
	Press(Pawn->ToggleMenu);
	Press(Pawn->NavigateMenu, -1.f);
	Shot(TEXT("ElCapPause"));
	ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Pawn]()
	{
		Pawn->Motion.Origin.Z += 1100.;
		Pawn->Motion.Stamina = 23.f;
	}, 0.f));
	ResetKey();
	ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, Pawn, AtBelay]()
	{
		TestTrue(TEXT("Respawn returns to the current belay with fresh hands"),
			!Pawn->MenuPanel->IsVisible() && AtBelay(Checkpoint) && Pawn->Motion.StaminaFraction() == 1.f);
	}, .56f));
	Press(Pawn->CallTopo);
	ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, Pawn, AtBelay]()
	{
		TestTrue(TEXT("B brings the guide up at a Captain Rock belay without leaving it"),
			Pawn->Guide.IsOpen() && Pawn->Guide.UsesOverlay() && AtBelay(Checkpoint));
	}, .55f));
	Shot(TEXT("SummonedTopo"));
	Press(Pawn->CallTopo);
	ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, Pawn, AtBelay]()
	{
		TestTrue(TEXT("B puts the guide away without leaving the belay"), !Pawn->Guide.IsOpen() && AtBelay(Checkpoint));
	}, .55f));
	SwitchBook(0);
	ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Pawn]()
	{
		const FQuat Turn = FRotator(0.,180.,0.).Quaternion();
		Pawn->Tracking.Calibration.SetRotation(Turn);
		Pawn->Motion.BodyRotation = Turn;
	}, 0.f));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForEngineFramesCommand(3));
	Shot(TEXT("ParkedVan"));
	Key(EKeys::T,true);
	ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this,Pawn]()
	{
		TestTrue(TEXT("Pointing from the approach lights the camper green"),
			Pawn->Camp.ParkedVan.Glow.G > .3f && Pawn->Laser.Dot.Mesh->IsVisible());
	}, 0.f));
	Shot(TEXT("PointAtVan"));
	Key(EKeys::RightMouseButton,true);
	Key(EKeys::RightMouseButton,false);
	Key(EKeys::T,false);
	ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this,Pawn]()
	{
		TestTrue(TEXT("Grip travels to the cabin and clears the target"),
			Pawn->Camp.Scene == EPlayScene::Cabin && !Pawn->Camp.ParkedVan.Mesh->IsVisible() &&
			Pawn->Camp.Van.Mesh->IsVisible() && !Pawn->Laser.Dot.Mesh->IsVisible());
	}, .55f));
	if (FParse::Param(FCommandLine::Get(), TEXT("VanShots")))
	{
		ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Pawn]()
		{
			Pawn->Camp.Destination = EClimbLevel::BirchTutorial;
			Pawn->PendingScene = EPlayScene::Crag;
			Pawn->PlacePlayer(EClimbTransition::ReturnToBase);
		}, 0.f));
		Shot(TEXT("LessonArrival"));
		// Freeze only the simulated desktop pawn for the Frame copies of
		// these cards. The world widgets still draw through the game camera.
		using EHint = FClimbTutorial::EHint;
		auto FrameCard = [&](const TCHAR* Name, EHint Hint, const TCHAR* Text = TEXT(""))
		{
			ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Pawn, Hint, Text]()
			{
				Pawn->SetActorTickEnabled(false);
				auto& Lesson = Pawn->Tutorial;
				Lesson.bInVR = true;
				Lesson.ShowHint(Hint, Text);
			}, 0.f));
			Shot(Name);
			ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Pawn]()
			{
				Pawn->SetActorTickEnabled(true);
			}, 0.f));
		};
		FrameCard(TEXT("LessonFrameTopo"), EHint::FirstTopo);
		FrameCard(TEXT("LessonFrameWalk"), EHint::Walk, TEXT("Walk to Silver Birch"));
		FrameCard(TEXT("LessonFrameLower"), EHint::Lower);
		Key(EKeys::G, true);
		Key(EKeys::G, false);
		ADD_LATENT_AUTOMATION_COMMAND(FWaitForEngineFramesCommand(36));
		Shot(TEXT("LessonTopo"));
		for (int32 J : {0, 1, 2, 3})
		{
			ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Pawn, J]()
			{
				Pawn->PendingRoute = J;
				Pawn->PlacePlayer(EClimbTransition::ReturnToBase);
			}, 0.f));
			Shot(FString::Printf(TEXT("LessonStart%d"), J));
			if (J == 0)
			{
				// Compare the thumb against the same seated index from the same camera.
				const auto Camera = MakeShared<FTransform>();
				ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Pawn, Camera]()
				{
					*Camera = Pawn->Eyes->GetRelativeTransform();
					Pawn->SetActorTickEnabled(false);
					Pawn->Tutorial.Hide();
				}, 0.f));
				for (int32 I : {0, 1})
				for (bool bFull : {false, true})
				{
					ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, Pawn, I, bFull]()
					{
						FTransform Palm(FRotator(59., 0., 0.), BirchLesson::Palm(2 + I));
						FClimbContact Contact;
						const auto Grip = Pawn->Wall->SeatFaceGrip(Palm, I == 0, Contact);
						TestTrue(TEXT("Capture a shallow edge"), Contact.IsCrimp(Grip));
						Contact.bLoaded = true;
						Contact.bFullCrimp = bFull;
						Pawn->Hands[I].Update(Palm, Contact, Grip, .25f, 1.f, 1.f, EClimbLevel::BirchTutorial);
						const double Side = I ? -1. : 1.;
						const FVector Aim = Palm.TransformPosition({3., Side, 0.});
						const FVector Eye = Aim + FVector(-12., Side * 8., 5.);
						Pawn->Eyes->SetWorldLocationAndRotation(Eye, (Aim - Eye).Rotation());
					}, 0.f));
					Shot(FString::Printf(TEXT("%sCrimp%s"), bFull ? TEXT("Full") : TEXT("Half"), I ? TEXT("Right") : TEXT("Left")));
				}
				ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Pawn, Camera]()
				{
					Pawn->Eyes->SetRelativeTransform(*Camera);
					Pawn->SetActorTickEnabled(true);
				}, 0.f));
			}
			if (J == 2)
			{
				// Look up from the main crack, then across to the small seam.
				for (int32 Pinch : {1, BirchLesson::SideEntry})
				{
					ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Pawn, Pinch]()
					{
						Pawn->SetActorTickEnabled(false);
						auto& Lesson = Pawn->Tutorial;
						Lesson.Enter(FClimbTutorial::EStep::Lead);
						const FVector Entry = BirchLesson::NutSlot(Pinch).Point(BirchLesson::NutEntries[Pinch]);
						const FVector Eye = Entry - (Pinch == 1 ? FVector(47., 0., 40.) : FVector(47., 48., 16.));
						Lesson.View = FTransform((Entry - Eye).Rotation(), Eye);
						Pawn->SetActorTransform(Pawn->Eyes->GetRelativeTransform().Inverse() * Lesson.View);
						Lesson.GuideNuts(Pawn->Gear, Eye);
					}, 0.f));
					Shot(Pinch == 1 ? TEXT("LessonSecondNut") : TEXT("LessonSideSeam"));
				}
				ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Pawn]()
				{
					Pawn->SetActorTickEnabled(true);
				}, 0.f));
			}
			if (J == 3)
			{
				// Compare an empty harness with the usual kit from Double Take.
				ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Pawn]()
				{
					auto& Kit = Pawn->Gear.Loadout;
					Kit.Add(BirchLesson::Gold, 0);
					Kit.Add(BirchLesson::Grey, 1);
					Kit.Add(BirchLesson::BigBlue, 0);
					Kit.Add(BirchLesson::SmallBlue, 1);
					Kit.Add(BirchLesson::Gold, 0);
					Pawn->PendingRoute = FClimbTutorial::Nuts;
					Pawn->PlacePlayer(EClimbTransition::ReturnToBase);
				}, 0.f));
				// Look down at the marked replacement just after small blue returns.
				ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Pawn]()
				{
					Pawn->SetActorTickEnabled(false);
					auto& Lesson = Pawn->Tutorial;
					const FVector Eye = Pawn->Eyes->GetComponentLocation();
					Lesson.View = FTransform(FRotator(-67., -32., 0.), Eye);
					Pawn->SetActorTransform(Pawn->Eyes->GetRelativeTransform().Inverse() * Lesson.View);
					Lesson.NutReminder = 3.f;
					Lesson.TeachNutFit(Pawn->Gear, Eye, .01f);
				}, .2f));
				Shot(TEXT("LessonSmallBlue"));
				ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Pawn]()
				{
					Pawn->SetActorTickEnabled(true);
					Pawn->PendingRoute = FClimbTutorial::Cams;
					Pawn->PlacePlayer(EClimbTransition::ReturnToBase);
				}, 0.f));
				Shot(TEXT("LessonMixedRack"));
				ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Pawn]()
				{
					Pawn->SetActorTickEnabled(false);
					auto& Lesson = Pawn->Tutorial;
					Lesson.bInVR = true;
					const FTransform Palm = FTransform(FRotator(5., 18., -90.), FVector(39., -13., -16.)) * Lesson.View;
					Pawn->Hands[0].Update(Palm, {}, EClimbGrip::Gear, .3f);
					auto& Gear = Pawn->Gear;
					TGuardValue<Protection::FHand> Lift(Gear.Hands[0], Protection::FHand{});
					Gear.Hands[0].Supply = Lesson.RedCam;
					Gear.Hands[0].bGripping = true;
					Gear.Mat.Lifted[0].Preview(Lesson.RedCam, Gear.Tool(Palm, 0), 1.f, 0.);
					Lesson.TeachTrigger(Gear, .01f);
				}, 0.f));
				Shot(TEXT("LessonFrameTrigger"));
				ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Pawn]()
				{
					Pawn->SetActorTickEnabled(true);
				}, 0.f));
			}
		}
		ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Pawn]()
		{
			Pawn->Motion.Landing = Pawn->Wall->FinishClips()[3] - FVector(46., 0., 145.);
			Pawn->Motion.Place(true);
			Pawn->Rope.FinishIndex = 3;
		}, 0.f));
		ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([](){}, .3f));
		Shot(TEXT("LessonGraduation"));
		ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([](){}, 4.f));
		Shot(TEXT("LessonReturn"));
		Key(EKeys::T, true);
		Key(EKeys::RightMouseButton, true);
		Key(EKeys::RightMouseButton, false);
		Key(EKeys::T, false);
		ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, Pawn]()
		{
			TestTrue(TEXT("Point and click to finish Climbing 101"), Pawn->Camp.Scene == EPlayScene::Cabin);
		}, .55f));
	}
	ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Pawn, Original, OriginalBelay, Slot]()
	{
		UGameplayStatics::DeleteGameInSlot(Pawn->Camp.SaveSlot, 0);
		const FString OtherSlot = Pawn->Camp.SaveSlot + TEXT("_B");
		if (UGameplayStatics::DoesSaveGameExist(OtherSlot, 0)) UGameplayStatics::DeleteGameInSlot(OtherSlot, 0);
		Pawn->Camp.SaveSlot = Slot;
		Pawn->Camp.Standard = Original;
		Pawn->Camp.SetElCapBelay(OriginalBelay);
		Pawn->PendingScene = EPlayScene::Cabin;
		Pawn->PlacePlayer(EClimbTransition::ReturnToBase);
	}, 0.f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClimbTraverseTest, "TradDadVR.Climbing.Traverse",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FClimbTraverseTest::RunTest(const FString& Parameters)
{
	UWorld* World = ClimbTestWorld();
	if (!TestNotNull(TEXT("Run in the game world"), World)) return false;
	TActorIterator<AClimbingCrag> Wall(World);
	if (!TestTrue(TEXT("Wall has spawned"), bool(Wall))) return false;
	const FVector Head(0., 0., 163.);
	for (double Floor : {0., 300., 540.})
	for (int32 I : {0, 1})
	{
		const double Side = I ? 1. : -1.;
		FClimbMotion Motion;
		Motion.Origin.Z = Floor;
		FClimbInput Samples[2] = {};
		const FClimbAnchor& Hand = Motion.Hands[I];
		auto Step = [&]() { return Motion.Step(**Wall, Samples, Head, 1.f / 90.f); };

		// Traverse from the centre to the far shoulder by alternating real
		// ledges. Require reachable handoffs without resetting the rig.
		const FQuat Overhand = FRotator(59., 0., 0.).Quaternion();
		int32 Moves = 0;
		while (Side * Motion.Origin.Y < 420.)
		{
			const int32 Next = (I + Moves) % 2;
			const FClimbAnchor& Anchor = Motion.Hands[Next];
			FClimbInput& Reach = Samples[Next];
			bool bFound = false;
			for (double Y = 49.; Y >= 19. && !bFound; Y -= 3.)
			for (double Z = 155.; Z >= 100. && !bFound; Z -= 1.)
			{
				FClimbContact Patch;
				if (!Wall->FindSloper(Motion.Origin + FVector(0., Y * Side, Z), Patch, true)) continue;
				const FVector Palm = Patch.Point - FVector(4., 0., 0.);
				const FVector Local = Palm - Motion.Origin;
				if (Local.X < 22. || Local.X > 68. || Local.Size2D() > 73.) continue;
				FTransform Pose(Overhand, Palm);
				if (Wall->SeatFaceGrip(Pose, Next == 0, Patch) != EClimbGrip::Ledge || Patch.Quality < .15f) continue;
				Reach = {Local, 1.f, true, Overhand};
				bFound = true;
			}
			if (!TestTrue(FString::Printf(TEXT("Edge reachable from Y %.0f, floor %.0f"),
				Motion.Origin.Y, Motion.Origin.Z), bFound)) return false;
			Step();
			if (!TestTrue(TEXT("Next edge takes weight before release"), Anchor.Grip == EClimbGrip::Ledge)) return false;
			const FVector Planted = Anchor.Contact.Point;
			const FVector Pull = (Reach.Palm - FVector(46., 0., Reach.Palm.Z - 3.)) / 5.;
			const double EndY = Motion.Origin.Y + Reach.Palm.Y;
			Samples[1 - Next].Squeeze = 0.f;
			for (int32 Move = 0; Move < 5; ++Move)
			{
				Reach.Palm -= Pull;
				Step();
			}
			if (!TestTrue(TEXT("Full lateral pull leaves the anchor in place"),
				FMath::IsNearlyEqual(Motion.Origin.Y, EndY, .001) && Anchor.IsHolding() &&
				Anchor.Contact.Point.Equals(Planted))) return false;
			++Moves;
		}
		AddInfo(FString::Printf(TEXT("Traversed to Y %.0f cm in %d handoffs from floor %.0f cm"),
			Motion.Origin.Y, Moves, Floor));
		if (Floor != 0.) continue;
		Samples[1 - I] = {};

		// The outer rim is lower than the central summit on both sides.
		for (double Y = 340.; Y >= 150.; Y -= 4.)
		{
			Motion.Place(false);
			const FVector Rim = Wall->RimAt(Side * Y);
			Motion.Origin = Rim - FVector(50., 0., 163.);
			Samples[I] = {{46., 0., 158.}, 1.f, true, FRotator(70., 0., 0.).Quaternion()};
			Step();
			if (Hand.Grip == EClimbGrip::Ledge && Hand.Contact.Point.Z > Rim.Z - 5.) break;
			Motion.Place(false);
		}
		if (!TestTrue(TEXT("The outer rim takes weight"), Hand.Grip == EClimbGrip::Ledge)) return false;
		const FVector Exit = Wall->RimAt(Hand.Contact.Point.Y);
		Samples[I].Palm.Z -= 19.;
		TestTrue(TEXT("Stay on the wall until chest clears the lip"), Step() == EClimbTransition::None);
		Samples[I].Palm.Z -= 19.;
		TestTrue(TEXT("Mantle at the local rim"), Step() == EClimbTransition::TopOut);
		if (!FinishMantle(*this, **Wall, Motion, true)) return false;
		TestTrue(TEXT("Stand above the climb on the same shoulder"),
			Motion.Origin.Y == Exit.Y && Motion.Origin.Z == Exit.Z && Exit.Z < FClimbCrack::Nearest(0.).Height);
	}
	return true;
}
#endif
