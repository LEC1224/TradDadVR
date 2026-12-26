#include "ClimbMenu.h"
#include "ElCap.h"
#include "VanMenu.h"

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
constexpr const TCHAR* Actions[] = {TEXT("Resume"), TEXT("Respawn"), TEXT("Return to van")};
constexpr int32 RowCount = UE_ARRAY_COUNT(Actions);

// Draw once per selection change into a stereo-visible world panel.
class SClimbMenu : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SClimbMenu) {}
	SLATE_END_ARGS()

	void Construct(const FArguments&, EClimbLevel InCurrent, int32 InSelection, bool bInVR, double AltitudeCm, int32 Belay)
	{
		Current = InCurrent;
		Selection = InSelection;
		bVR = bInVR;
		Climbed = FMath::Clamp(float(AltitudeCm), 0.f, ElCap::Height);
		if (Current == EClimbLevel::ElCapitan && Belay >= 0 && Belay < ElCap::PitchCount - 1)
			RespawnZ = ElCap::Top(Belay);
		if (bVR)
		{
			FString Profile;
			UHeadMountedDisplayFunctionLibrary::GetCurrentInteractionProfile(EControllerHand::Right, Profile);
			bTrackpad = Profile.Contains(TEXT("vive_controller"));
			bClickToSelect = bTrackpad || Profile.Contains(TEXT("motion_controller"));
		}
	}

	float ProgressSpace() const { return Current == EClimbLevel::ElCapitan ? 80.f : 0.f; }
	virtual FVector2D ComputeDesiredSize(float) const override { return {960., 594. + ProgressSpace()}; }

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

		const float Extra = ProgressSpace();
		Box(0, 0, 960, 594 + Extra, Ink);
		Box(50, 56, 13, 46, Amber);
		Box(75, 56, 13, 46, Amber);
		Text(113, 78, TEXT("Paused"), 44, Chalk, true);
		if (Current == EClimbLevel::BirchTutorial)
			Text(910, 80, TEXT("Climbing 101  /  Birch Slab"), 26, Muted, false, true);
		else for (const auto& Here : Destinations)
			if (Here.Level == Current) Text(910, 80, Here.Name, 26, Muted, false, true);

		if (Current == EClimbLevel::ElCapitan)
		{
			const int32 Pitch = ElCap::PitchAt(Climbed);
			Text(49, 146, FString::Printf(TEXT("Pitch %d / %d"), Pitch + 1, ElCap::PitchCount), 24, Amber, true);
			Text(303, 146, Climbed >= ElCap::Height ? TEXT("Summit") : ElCap::PitchName(Pitch), 24, Chalk);
			Text(910, 146, FString::Printf(TEXT("%d / %.0f m"), FMath::FloorToInt(Climbed / 100.f),
				ElCap::Height / 100.f), 24, Muted, false, true);
			// Each segment spans the actual rise to the next stance.
			const float Scale = 868.f / ElCap::Height;
			Box(46, 187, 868, 10, RowColor);
			if (Climbed > 0.f) Box(46, 187, Climbed * Scale, 10, Amber);
			for (float Z : ElCap::Belays) Box(44 + Z * Scale, 185, 4, 14, Ink);
		}

		for (int32 Row = 0; Row < RowCount; ++Row)
		{
			const bool bSelected = Row == Selection;
			const FLinearColor Primary = bSelected ? Ink : Chalk;
			const FLinearColor Detail = bSelected ? Ink : Muted;
			const float Y = 200.f + Extra + 116.f * Row;
			Box(46, Y - 50, 868, 100, bSelected ? Amber : RowColor);
			Text(90, Y, Actions[Row], 32, Primary, true);
			if (Row == 1) Text(802, Y, RespawnZ > 0.f ? FString::Printf(TEXT("Belay at %.0f m"), RespawnZ / 100.f) :
				FString(TEXT("Return to base")), 24, Detail, false, true);
			if (Row == 2) Text(802, Y, TEXT("End this climb"), 24, Detail, false, true);
			if (bSelected) Line({{849, Y - 16}, {866, Y}, {849, Y + 16}}, Primary);
		}
		auto Hint = [&](float X, const FString& Key, const TCHAR* Action)
		{
			const float W = Measure->Measure(Key, FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 22)).X;
			Box(X, 512 + Extra, W + 30, 48, RowColor);
			Text(X + 15, 536 + Extra, Key, 22, Chalk, true);
			Text(X + W + 45, 536 + Extra, Action, 23, Muted);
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
	float Climbed = 0.f;
	float RespawnZ = 0.f;
	bool bTrackpad = false;
	bool bClickToSelect = false;
};
}

FClimbMenu::EAction FClimbMenu::Update(bool bToggle, float Axis, bool bAccept)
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
			return static_cast<EAction>(Selection);
		}
	}
	return EAction::None;
}

void FClimbMenu::Draw(UWidgetComponent& Panel, EClimbLevel Current, bool bVR, double AltitudeCm, int32 Belay) const
{
	const auto Menu = SNew(SClimbMenu, Current, Selection, bVR, AltitudeCm, Belay);
	Panel.SetDrawSize(Menu->ComputeDesiredSize(1.f));
	Panel.SetSlateWidget(Menu);
	Panel.RequestRenderUpdate();
}
