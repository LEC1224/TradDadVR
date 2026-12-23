#include "ClimbMenu.h"

#include "Brushes/SlateRoundedBoxBrush.h"
#include "Components/WidgetComponent.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "HeadMountedDisplayFunctionLibrary.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "Styling/CoreStyle.h"
#include "Widgets/SLeafWidget.h"

namespace
{
struct FRoute
{
	EClimbLevel Level;
	const TCHAR* Name;
	const TCHAR* Style;
};

constexpr FRoute Routes[] = {
	{EClimbLevel::Hallinden, TEXT("Hallinden"), TEXT("Mixed cracks")},
	{EClimbLevel::BirchSlab, TEXT("Birch Slab"), TEXT("Hand jams")},
	{EClimbLevel::RavensEdge, TEXT("Raven's Edge"), TEXT("Hands and fists")}
};
constexpr int32 RowCount = 2 + UE_ARRAY_COUNT(Routes) - 1;

const FRoute& RouteAt(EClimbLevel Current, int32 Row)
{
	int32 Index = 2;
	for (const FRoute& Route : Routes)
	{
		if (Route.Level == Current)
		{
			if (Row < 2) return Route;
		}
		else if (Index++ == Row) return Route;
	}
	checkNoEntry();
	return Routes[0];
}

FString HeightOf(const FRoute& Route)
{
	return FString::Printf(TEXT("%.0f m"), FClimbCrack::Nearest(0., Route.Level).Height / 100.f);
}

// Draw once per selection change into a stereo-visible world panel.
class SClimbMenu : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SClimbMenu) {}
	SLATE_END_ARGS()

	void Construct(const FArguments&, EClimbLevel InCurrent, int32 InSelection, bool bInVR)
	{
		Current = InCurrent;
		Selection = InSelection;
		bVR = bInVR;
		if (bVR)
		{
			FString Profile;
			UHeadMountedDisplayFunctionLibrary::GetCurrentInteractionProfile(EControllerHand::Right, Profile);
			bTrackpad = Profile.Contains(TEXT("vive_controller"));
			bClickToSelect = bTrackpad || Profile.Contains(TEXT("motion_controller"));
		}
	}

	virtual FVector2D ComputeDesiredSize(float) const override { return {960., 864.}; }

	virtual int32 OnPaint(const FPaintArgs&, const FGeometry& Geo, const FSlateRect&,
		FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle&, bool) const override
	{
		const FLinearColor Ink = FColor::FromHex(TEXT("142328"));
		const FLinearColor RowColor = FColor::FromHex(TEXT("263A40"));
		const FLinearColor Chalk = FColor::FromHex(TEXT("F6F4EA"));
		const FLinearColor Muted = FColor::FromHex(TEXT("BDD1D2"));
		const FLinearColor Amber = FColor::FromHex(TEXT("FFC36C"));
		const FSlateRoundedBoxBrush Round(FLinearColor::White, 16.f);
		const FSlateRoundedBoxBrush Small(FLinearColor::White, 4.f);
		auto Box = [&](float X, float Y, float W, float H, FLinearColor Color)
		{
			FSlateDrawElement::MakeBox(Out, Layer++, Geo.ToPaintGeometry(FVector2f(W, H),
				FSlateLayoutTransform(FVector2f(X, Y))), H < 60.f ? &Small : &Round, ESlateDrawEffect::None, Color);
		};
		const auto Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
		auto Text = [&](float X, float Y, const FString& Label, int32 Size, FLinearColor Color,
			bool bBold = false, bool bRight = false)
		{
			const FSlateFontInfo Font = FCoreStyle::GetDefaultFontStyle(bBold ? TEXT("Bold") : TEXT("Regular"), Size);
			const FVector2f Extent = Measure->Measure(Label, Font);
			const FVector2f Pos(bRight ? X - Extent.X : X, Y - Extent.Y * .5f);
			FSlateDrawElement::MakeText(Out, Layer++, Geo.ToPaintGeometry(Extent, FSlateLayoutTransform(Pos)),
				Label, Font, ESlateDrawEffect::None, Color);
		};
		auto Line = [&](TArray<FVector2f> Points, FLinearColor Color)
		{
			FSlateDrawElement::MakeLines(Out, Layer++, Geo.ToPaintGeometry(), MoveTemp(Points),
				ESlateDrawEffect::None, Color, true, 6.f);
		};

		Box(0, 0, 960, 864, Ink);
		Box(50, 56, 13, 46, Amber);
		Box(75, 56, 13, 46, Amber);
		Text(113, 78, TEXT("Paused"), 44, Chalk, true);
		const FRoute& Here = RouteAt(Current, 0);
		Text(910, 80, FString(Here.Name) + TEXT("  /  ") + HeightOf(Here), 26, Muted, false, true);
		Text(50, 422, TEXT("Change level"), 28, Chalk, true);

		for (int32 Row = 0; Row < RowCount; ++Row)
		{
			const bool bSelected = Row == Selection;
			const FLinearColor Primary = bSelected ? Ink : Chalk;
			const FLinearColor Detail = bSelected ? Ink : Muted;
			const float Y = Row < 2 ? 200.f + 116.f * Row : 530.f + 147.f * (Row - 2);
			const float Half = Row < 2 ? 50.f : 65.f;
			Box(46, Y - Half, 868, 2 * Half, bSelected ? Amber : RowColor);
			if (Row < 2)
			{
				Text(90, Y, Row ? TEXT("Respawn") : TEXT("Resume"), 32, Primary, true);
				if (Row == 1) Text(802, Y, TEXT("Return to base"), 24, Detail, false, true);
			}
			else
			{
				const FRoute& Route = RouteAt(Current, Row);
				Text(90, Y - 23, Route.Name, 31, Primary, true);
				Text(90, Y + 27, Route.Style, 23, Detail);
				Text(802, Y, HeightOf(Route), 30, Primary, true, true);
			}
			if (bSelected) Line({{849, Y - 16}, {866, Y}, {849, Y + 16}}, Primary);
		}
		auto Hint = [&](float X, const FString& Key, const TCHAR* Action)
		{
			const float W = Measure->Measure(Key, FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 22)).X;
			Box(X, 776, W + 30, 48, RowColor);
			Text(X + 15, 800, Key, 22, Chalk, true);
			Text(X + W + 45, 800, Action, 23, Muted);
		};
		Hint(46, !bVR ? TEXT("Up / Down") : bTrackpad ? TEXT("Right pad") : TEXT("Right stick"), TEXT("Move"));
		Hint(402, !bVR ? TEXT("Enter") : bClickToSelect ? TEXT("Click") : TEXT("A"), TEXT("Select"));
		Hint(bClickToSelect ? 635 : 763, !bVR ? TEXT("M") : bClickToSelect ? TEXT("Left menu") : TEXT("B"), TEXT("Close"));
		return Layer;
	}

private:
	EClimbLevel Current;
	int32 Selection;
	bool bVR;
	bool bTrackpad = false;
	bool bClickToSelect = false;
};
}

TOptional<EClimbLevel> FClimbMenu::Update(EClimbLevel Current, bool bToggle, float Axis, bool bAccept)
{
	const bool bTogglePressed = bToggle && !bWasToggling;
	const bool bAcceptPressed = bAccept && !bWasAccepting;
	bWasToggling = bToggle;
	bWasAccepting = bAccept;
	if (bTogglePressed)
	{
		bOpen = !bOpen;
		Selection = 0;
		bStickCentered = FMath::Abs(Axis) < .3f;
	}
	else if (bOpen)
	{
		if (FMath::Abs(Axis) < .3f) bStickCentered = true;
		if (bStickCentered && FMath::Abs(Axis) > .6f)
		{
			Selection = (Selection + RowCount + (Axis > 0.f ? -1 : 1)) % RowCount;
			bStickCentered = false;
		}
		else if (bAcceptPressed)
		{
			bOpen = false;
			if (Selection != 0) return RouteAt(Current, Selection).Level;
		}
	}
	return {};
}

void FClimbMenu::Draw(UWidgetComponent& Panel, EClimbLevel Current, bool bVR) const
{
	const auto Menu = SNew(SClimbMenu, Current, Selection, bVR);
	Panel.SetDrawSize(Menu->ComputeDesiredSize(1.f));
	Panel.SetSlateWidget(Menu);
	Panel.RequestRenderUpdate();
}
