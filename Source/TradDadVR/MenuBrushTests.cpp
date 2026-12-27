#include "MenuBrush.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "ClimbMenu.h"
#include "SaveMenu.h"
#include "CatalogPage.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMenuBrushTest, "TradDadVR.Climbing.MenuBrush",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)
bool FMenuBrushTest::RunTest(const FString& Parameters)
{
	FMenuBrush::FRay Ray;
	FMenuBrush::FHit Hit;
	const FTransform Frame(FRotator(19.,-134.,6.), {147.,-190.,631.}, FVector(.0493));
	const FVector Origin = Frame.TransformPosition({900.,65.,-15.});
	const FVector Aim = Frame.TransformPosition({0.,-160.,-300.});
	const FTransform Point((Aim-Origin).Rotation(),Origin);
	const FTransform Grip(Origin+FVector(5.,3.,1.));
	Ray.Sample(Grip,Point,true,.8f);
	TestFalse(TEXT("Held trigger on acquire does not click"),Ray.bClicked);
	Ray.Sample(Grip,Point,true,.17f);
	Ray.Sample(Grip,Point,true,.7f);
	TestTrue(TEXT("A fresh pull clicks"),Ray.bClicked);
	TestTrue(TEXT("Aim hits a tilted, scaled, rotated catalog"),FMenuBrush::Intersect(Ray,Frame,{500,700},Hit));
	TestTrue(TEXT("Bristles touch exactly the printed button"),Hit.World.Equals(Aim,.001) &&
		Hit.Pixel.Equals({410.,650.},.001) && CatalogPage::Target(Hit.Pixel.X,Hit.Pixel.Y,false)==CatalogPage::Next);
	FClimbInput Hands[2];
	Hit.Hand=1;
	Hit.bClick=true;
	FMenuBrush::Project(Hands,Hit,Origin);
	TestTrue(TEXT("Projected trigger arrives at the page"),Hands[1].Trigger==1.f &&
		(Hands[1].Palm+Origin).Equals(Aim,.001));
	FMenuBrush::Project(Hands,{},Origin);
	TestEqual(TEXT("Missing the page cannot buy a nearby piece"),Hands[1].Trigger,0.f);
	Ray.Sample(Grip,Point,true,.7f);
	TestFalse(TEXT("Holding cannot buy again"),Ray.bClicked);
	Ray.Aim *= -1.;
	TestFalse(TEXT("No target behind controller"),FMenuBrush::Intersect(Ray,Frame,{500,700},Hit));
	Ray.Sample(Grip,Point,false,.0f);
	TestFalse(TEXT("Lost tracking drops pointer"),FMenuBrush::Intersect(Ray,Frame,{500,700},Hit));

	FClimbMenu Pause;
	Pause.Update(true,0.f,false,INDEX_NONE);
	Pause.Update(false,-1.f,false,FClimbMenu::PointAt({480,280},true));
	TestEqual(TEXT("Stick cannot override brush"),Pause.Selection,0);
	Pause.Update(false,0.f,true,FClimbMenu::PointAt({5,200},false));
	TestTrue(TEXT("Miss leaves pause menu open"),Pause.bOpen);
	Pause.Update(false,0.f,false,INDEX_NONE);
	TestTrue(TEXT("Return to van with progress header"),Pause.Update(false,0.f,true,
		FClimbMenu::PointAt({480,396},true))==FClimbMenu::EAction::Van && !Pause.bOpen);
	TestEqual(TEXT("Van without progress header"),FClimbMenu::PointAt({870,316},false),1);

	FSaveMenu Menu;
	Menu.Discover({});
	auto AimAt = [&](FVector2D P, bool bClick)
	{
		return Menu.Update(1.f,-1.f,bClick,false,&P);
	};
	AimAt({200,148},false);
	TestTrue(TEXT("Create career"),AimAt({200,148},true) && Menu.Selection==0);
	AimAt({970,148},false);
	TestTrue(TEXT("Create sandbox"),AimAt({970,148},true) && Menu.Selection==1);
	Menu.Entries.SetNum(11);
	for (int32 I=0; I<2; ++I)
	{
		AimAt({1100,820},false);
		TestFalse(TEXT("Next pages without loading"),AimAt({1100,820},true));
	}
	TestEqual(TEXT("Every game is reachable"), Menu.First,10);
	AimAt({460,306},false);
	TestTrue(TEXT("Last game on incomplete page"),AimAt({460,306},true) && Menu.Selection==12);
	AimAt({460,410},false);
	TestFalse(TEXT("No phantom game on partial page"),AimAt({460,410},true));
	AimAt({90,820},false);
	AimAt({90,820},true);
	TestEqual(TEXT("Previous page"),Menu.First,5);
	return true;
}
#endif
