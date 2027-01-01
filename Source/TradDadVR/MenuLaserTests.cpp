#include "MenuLaser.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "ClimbMenu.h"
#include "SaveMenu.h"
#include "VanMenu.h"
#include "CatalogPage.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMenuLaserTest, "TradDadVR.Climbing.MenuLaser",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)
bool FMenuLaserTest::RunTest(const FString& Parameters)
{
	FMenuLaser::FRay Ray;
	FMenuLaser::FHit Hit;
	const FTransform Frame(FRotator(19.,-134.,6.), {147.,-190.,631.}, FVector(.0493));
	const FVector Origin = Frame.TransformPosition({900.,65.,-15.});
	const FVector Aim = Frame.TransformPosition({0.,-160.,-300.});
	const FTransform Point((Aim-Origin).Rotation(),Origin);
	const FTransform Grip(Origin+FVector(5.,3.,1.));
	Ray.Sample(Grip,Point,true,.8f,1.f/90.f);
	TestFalse(TEXT("Held trigger on acquire does not click"),Ray.bClicked);
	Ray.Sample(Grip,Point,true,.17f,1.f/90.f);
	Ray.Sample(Grip,Point,true,.7f,1.f/90.f);
	TestTrue(TEXT("A fresh pull clicks"),Ray.bClicked);
	TestTrue(TEXT("Aim hits a tilted, scaled, rotated catalog"),FMenuLaser::Intersect(Ray,Frame,{500,700},Hit));
	TestTrue(TEXT("Cursor touches exactly the printed button"),Hit.World.Equals(Aim,.001) &&
		Hit.Pixel.Equals({410.,650.},.001) && CatalogPage::Target(Hit.Pixel.X,Hit.Pixel.Y,false)==CatalogPage::Next);
	FClimbInput Hands[2];
	Hit.Hand=1;
	Hit.bClick=true;
	FMenuLaser::Project(Hands,Hit,Origin);
	TestTrue(TEXT("Projected trigger arrives at the page"),Hands[1].Trigger==1.f &&
		(Hands[1].Palm+Origin).Equals(Aim,.001));
	FMenuLaser::Project(Hands,{},Origin);
	TestEqual(TEXT("Missing the page cannot buy a nearby piece"),Hands[1].Trigger,0.f);
	Ray.Sample(Grip,Point,true,.7f,1.f/90.f);
	TestFalse(TEXT("Holding cannot buy again"),Ray.bClicked);
	Ray.Aim *= -1.;
	TestFalse(TEXT("No target behind controller"),FMenuLaser::Intersect(Ray,Frame,{500,700},Hit));
	Ray.Sample(Grip,Point,false,.0f,1.f/90.f);
	TestFalse(TEXT("Lost tracking drops pointer"),FMenuLaser::Intersect(Ray,Frame,{500,700},Hit));

	for (const int32 Hz : {45,90})
	{
		const float Dt = 1.f / Hz;
		FMenuLaser::FRay Filter;
		const FTransform Nudge(FRotator(0.,2.,0.), {0.,1.,0.});
		Filter.Sample(Grip,FTransform::Identity,true,0.f,Dt);
		Filter.Sample(Grip,Nudge,true,1.f,Dt);
		TestTrue(TEXT("Damp jitter without delaying trigger"),Filter.bClicked &&
			Filter.Aim.Y>0. && Filter.Aim.Y<Nudge.GetUnitAxis(EAxis::X).Y && Filter.Origin.Y>0. && Filter.Origin.Y<1.);
		for (int32 I=1; I<=Hz/10; ++I) Filter.Sample(Grip,Nudge,true,1.f,Dt);
		TestTrue(TEXT("Settled within a millimetre at two metres"),
			(Filter.Origin+Filter.Aim*200.).Equals(Nudge.TransformPosition({200.,0.,0.}),.1));
		Filter.Sample(Grip,Nudge,false,1.f,Dt);
		Filter.Sample(Grip,FTransform::Identity,true,1.f,Dt);
		TestTrue(TEXT("Tracking recovery starts at the new pose without a click"),
			Filter.Origin.IsZero() && Filter.Aim.Equals(FVector::ForwardVector) && !Filter.bClicked);
	}
	FMenuLaser Laser;
	const FTransform Van(FRotator(2.,-76.,1.),{-895.,25.,0.});
	const FBox& Body = FVanMenu::Exterior;
	const FVector Camera(0.,0.,3000.);
	const FVector Towards = (Van.TransformPosition(Body.GetCenter())-Camera).GetSafeNormal();
	const FTransform From(Towards.Rotation(),Camera);
	bool Free[] = {true,true};
	auto AimVan = [&]() { return Laser.PointBox(Van,Body,Free,Camera,Towards); };
	for (auto& R : Laser.Rays) R.Sample(From,From,true,0.f,.011f);
	TestTrue(TEXT("A real-size van is targetable from thirty metres away"),AimVan().IsValid());
	Laser.Rays[0].Sample(From,From,true,0.f,.011f,1.f);
	TestTrue(TEXT("Left grip takes priority over an idle right hand"),AimVan().Hand==0 && AimVan().bClick);
	Free[0]=false;
	TestFalse(TEXT("Busy grip cannot activate through another hand"),AimVan().bClick);
	Laser.Rays[1].Sample(From,From,true,1.f,.011f);
	TestTrue(TEXT("Right trigger can travel"),AimVan().bClick);
	TestFalse(TEXT("An unseen van behind the headset cannot be selected"),
		Laser.PointBox(Van,Body,Free,Camera,-Towards).IsValid());
	Laser.Rays[1].Sample(From,From,true,1.f,.011f);
	TestFalse(TEXT("A held trigger does not repeat"),AimVan().bClick);
	Laser.Rays[1].Sample(From,FTransform(Camera),true,1.f,.011f);
	TestFalse(TEXT("Missing the van clears focus"),AimVan().IsValid());

	// The van is still visible on the edge of the headset's field of view.
	const FVector SideView = Towards.RotateAngleAxis(70.,Towards.GetSafeNormal2D().RotateAngleAxis(90.,FVector::UpVector));
	Laser.Rays[1].Sample(From,From,true,0.f,.011f);
	TestTrue(TEXT("Peripheral sightline is not a gaze cursor"), Laser.PointBox(Van,Body,Free,Camera,SideView).IsValid());
	TestFalse(TEXT("Occluded camper cannot be selected"), Laser.PointBox(Van,Body,Free,Camera,Towards,1.25,
		[](const FVector&) { return false; }).IsValid());

	const FVector High = Van.TransformPosition(Body.GetCenter()) + FVector(0.,0.,90000.);
	const FTransform Distant(FRotator(-89.2,0.,0.),High);
	Laser.Rays[1].Sample(Distant,Distant,true,0.f,.011f);
	Laser.Rays[1].Sample(Distant,Distant,true,0.f,.011f,1.f);
	const auto FarHit = Laser.PointBox(Van,Body,Free,High,FVector::DownVector,1.25);
	TestTrue(TEXT("Small aiming errors at 900 m still land on the van"),
		FarHit.bClick && Body.ExpandBy(.1).IsInside(Van.InverseTransformPosition(FarHit.World)));

	FClimbMenu Pause;
	Pause.Update(true,0.f,false,INDEX_NONE);
	Pause.Update(false,-1.f,false,FClimbMenu::PointAt({480,280},true));
	TestEqual(TEXT("Stick cannot override laser"),Pause.Selection,0);
	Pause.Update(false,0.f,true,FClimbMenu::PointAt({5,200},false));
	TestTrue(TEXT("Miss leaves pause menu open"),Pause.bOpen);
	Pause.Update(false,0.f,false,INDEX_NONE);
	TestTrue(TEXT("Return to van with progress header"),Pause.Update(false,0.f,true,
		FClimbMenu::PointAt({480,396},true))==FClimbMenu::EAction::Van && !Pause.bOpen);
	TestEqual(TEXT("Van without progress header"),FClimbMenu::PointAt({870,316},false),1);

	const FVector Eye(-310., 46., 182.);
	for (const double Pitch : {-57., -9., 7., 35.})
	{
		const FRotator View(Pitch,138.,-26.);
		const FTransform Panel = FSaveMenu::PanelPose(Eye, View.Quaternion());
		const FVector Centre = Panel.GetLocation()-Eye;
		TestTrue(TEXT("Save rows are level and square to the eye"),
			FMath::IsNearlyZero(Panel.GetUnitAxis(EAxis::Y).Z) &&
			Centre.Equals(-120.*Panel.GetUnitAxis(EAxis::X),.001));
		TestTrue(TEXT("Follow the headset without capturing extreme startup pitch"),
			Centre.Rotation().Equals(FRotator(FMath::Clamp(Pitch,-30.,30.),138.,0.),.001));
	}
	FSaveMenu Menu;
	Menu.Discover({});
	auto AimAt = [&](FVector2D P, bool bClick)
	{
		return Menu.Update(1.f,-1.f,bClick,false,&P);
	};
	AimAt({200,148},false);
	TestTrue(TEXT("New save asks for rules before saving"), !AimAt({200,148},true) &&
		Menu.Setup.Page == FSaveSetup::EPage::Configure && Menu.Selection == 0);
	TestFalse(TEXT("A held trigger cannot create a save"),AimAt({1000,812},true));
	AimAt({824,256},false);
	TestTrue(TEXT("Preview Trad Dad"), !AimAt({824,256},true) && Menu.Setup.CareerRules().bFatal);
	AimAt({1000,140},false);
	TestTrue(TEXT("Change to Sandbox and retain difficulty"), !AimAt({1000,140},true) &&
		!Menu.Setup.bCareer && Menu.Setup.SandboxRules().Gear.bDrop && !Menu.Setup.SandboxRules().Gear.bFatal);
	AimAt({610,258},false);
	TestTrue(TEXT("Preview Sport Climber"), !AimAt({610,258},true) &&
		Menu.Setup.Difficulty == FClimbDifficulty::EMode::SportClimber);
	AimAt({970,812},false);
	TestTrue(TEXT("Create sandbox"),AimAt({970,812},true) && Menu.Selection==0 && !Menu.Setup.bCareer);
	Menu.Discover({});
	AimAt({970,198},false);
	Menu.Entries.SetNum(11);
	for (int32 I=0; I<2; ++I)
	{
		AimAt({1100,820},false);
		TestFalse(TEXT("Next pages without loading"),AimAt({1100,820},true));
	}
	TestEqual(TEXT("Every game is reachable"), Menu.First,10);
	AimAt({460,306},false);
	TestTrue(TEXT("Last game on incomplete page"),AimAt({460,306},true) && Menu.Selection==11);
	AimAt({460,410},false);
	TestFalse(TEXT("No phantom game on partial page"),AimAt({460,410},true));
	AimAt({90,820},false);
	AimAt({90,820},true);
	TestEqual(TEXT("Previous page"),Menu.First,5);
	return true;
}
#endif
