#include "ClimbingPawn.h"

#include "Brushes/SlateRoundedBoxBrush.h"
#include "Components/WidgetComponent.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
// The first contact can be a face hold, including where a seam pinches
// out. Use the same lateral bounds and twin cracks as the route guide.
const ClimbRoutes::FRoute* RouteAtStart(EClimbLevel Level, const FClimbMotion& Motion)
{
	const ClimbRoutes::FRoute* Best = nullptr;
	double Nearest = UE_DOUBLE_BIG_NUMBER;
	for (const auto& Hand : Motion.Hands)
	{
		if (!Hand.IsHolding() || Hand.Contact.bOffRoute) continue;
		const FVector& Hold = Hand.Contact.Point;
		for (const auto& Route : ClimbRoutes::For(Level))
		{
			// The two Yosemite pages share a guide but load separate faces.
			if (Route.Level != Level) continue;
			const double Height = Hold.Z - Route.Crack().BaseZ;
			if (Height < 0. || Height > 275. || !Route.OnLine(Hold)) continue;
			const double Distance = FMath::Abs(Route.OffsetFrom(Hold));
			if (Distance < Nearest)
			{
				Best = &Route;
				Nearest = Distance;
			}
		}
	}
	return Best;
}

void DrawTitle(UWidgetComponent& Panel, const ClimbRoutes::FRoute& Route)
{
	static const FSlateRoundedBoxBrush Ink(FLinearColor(FColor::FromHex(TEXT("142328"))), 16.f);
	static const FSlateRoundedBoxBrush Amber(FLinearColor(FColor::FromHex(TEXT("FFC36C"))), 9.f);
	const auto Title = SNew(SBorder)
		.BorderImage(&Ink)
		.Padding(FMargin(26.f, 12.f, 12.f, 12.f))
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 22.f, 0.f)
			[
				SNew(STextBlock)
				.Text(FText::FromString(Route.Name))
				.Font(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 36))
				.ColorAndOpacity(FLinearColor(FColor::FromHex(TEXT("F6F4EA"))))
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(SBorder)
				.BorderImage(&Amber)
				.Padding(FMargin(14.f, 4.f))
				[
					SNew(STextBlock)
					.Text(FText::FromString(Route.Grade))
					.Font(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 32))
					.ColorAndOpacity(FLinearColor(FColor::FromHex(TEXT("142328"))))
				]
			]
		];
	Title->SlatePrepass(1.f);
	Panel.SetDrawSize(Title->GetDesiredSize() + FVector2D(2., 2.));
	Panel.SetSlateWidget(Title);
	Panel.SetVisibility(true);
	Panel.RequestRenderUpdate();
}
}

void AClimbingPawn::HideRouteTitle()
{
	if (!TitledRoute) return;
	TitledRoute = nullptr;
	TitleTime = 0.f;
	RoutePanel->SetVisibility(false);
	RoutePanel->SetComponentTickEnabled(false);
}

void AClimbingPawn::UpdateRouteTitle(bool bWasAtBase, float Dt)
{
	// Recognize walk-up starts independently of the selected logbook line.
	// A second hand or a mid-air regrab cannot start the timer again.
	constexpr float Duration = 2.5f;
	if (bWasAtBase && (Motion.Hands[0].IsHolding() || Motion.Hands[1].IsHolding()))
	{
		const auto* Route = RouteAtStart(Wall->GetClimbLevel(), Motion);
		if (Route != TitledRoute)
		{
			HideRouteTitle();
			if (!Route) return;
			TitledRoute = Route;
			TitleTime = Duration;
			DrawTitle(*RoutePanel, *Route);
		}
	}
	if (!TitledRoute) return;
	TitleTime -= Dt;
	if (TitleTime <= 0.f || Motion.bOnTop || Motion.bOnLedge || Motion.IsFalling())
	{
		HideRouteTitle();
		return;
	}
	// Fade the material, leaving the stereo panel's text texture unchanged.
	const float Alpha = FMath::SmoothStep(0.f, .12f, Duration - TitleTime) * FMath::SmoothStep(0.f, .35f, TitleTime);
	RoutePanel->SetTintColorAndOpacity(FLinearColor(1.f, 1.f, 1.f, Alpha));
}
