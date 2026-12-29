#include "ClimbMenu.h"
#include "Josemity.h"
#include "ElCap.h"
#include "ClimbLedges.h"

#include "Brushes/SlateRoundedBoxBrush.h"
#include "Components/WidgetComponent.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "HeadMountedDisplayFunctionLibrary.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "Styling/CoreStyle.h"
#include "Widgets/SLeafWidget.h"

FClimbControls FClimbControls::Detect(bool bInVR)
{
	if (!bInVR) return {};
	FString Profile;
	UHeadMountedDisplayFunctionLibrary::GetCurrentInteractionProfile(EControllerHand::Right, Profile);
	if (Profile.IsEmpty())
		UHeadMountedDisplayFunctionLibrary::GetCurrentInteractionProfile(EControllerHand::Left, Profile);
	const bool bPad = Profile.Contains(TEXT("vive_controller"));
	#if PLATFORM_ANDROID
	static FString LastProfile;
	if (Profile != LastProfile)
	{
		UE_LOG(LogTemp, Display, TEXT("Menu controller profile %s"), *Profile);
		LastProfile = Profile;
	}
#endif
	return {true, bPad, bPad || Profile.Contains(TEXT("motion_controller")), Profile.Contains(TEXT("index_controller"))};
}

namespace
{
constexpr const TCHAR* Actions[] = {TEXT("Resume"), TEXT("Return to van")};
constexpr int32 RowCount = UE_ARRAY_COUNT(Actions);

// Draw once per selection change into a stereo-visible world panel.
class SClimbMenu : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SClimbMenu) {}
		SLATE_ARGUMENT(FVector, Eye)
	SLATE_END_ARGS()

	void Construct(const FArguments& Args, EClimbLevel InCurrent, int32 InSelection, bool bInVR, double AltitudeCm,
		const ClimbRoutes::FAttempt& Attempt)
	{
		Current = InCurrent;
		Selection = InSelection;
		Controls = FClimbControls::Detect(bInVR);
		if (const auto* Route = Attempt.Line)
		{
			LineName = Route->Name;
			Height = Route->Length();
			Sections = Route->SectionCount();
			const bool bRoof = Current == EClimbLevel::Josemity && Args._Eye.Z >= Josemity::Heel - 60.;
			const double Out = bRoof ? FMath::Clamp(-Args._Eye.X, 0., double(Josemity::Run)) : 0.;
			Climbed = FMath::Clamp(float(AltitudeCm - Route->Crack().BaseZ + Out), 0.f, Height);
			if (Attempt.bComplete)
			{
				Climbed = Height;
				Status = TEXT("Route complete");
			}
			else if (Attempt.bFinished) Status = IsElCap(Current) || (Route->HasMiddleBelay() && Attempt.Belay < 0) ? TEXT("Missed belay") : TEXT("Off-route finish");
			else if (IsElCap(Current))
			{
				const int32 Pitch = ElCap::PitchAt(Climbed);
				Status = FString::Printf(TEXT("P%d   %s"), Pitch + 1, ElCap::PitchName(Pitch, Current));
				if (const int32 Draws = Route->FixedDraws(Pitch))
					Status += FString::Printf(TEXT("   /   %d fixed draw%s"), Draws, Draws > 1 ? TEXT("s") : TEXT(""));
			}
			else if (bRoof && Attempt.SectionsClimbed() < 2)
				Status = TEXT("Return to the flake for the missed section");
			else if (bRoof)
				Status = FString::Printf(TEXT("Roof   %.1f / 6 m     %d / %d sections"),
					Out / 100., Attempt.SectionsClimbed(), Sections);
			else if (Attempt.MissedSection(Args._Eye.Z))
				Status = FString::Printf(TEXT("Catch a hold below %.1f m"), (Attempt.NextHeight() - Route->Crack().BaseZ) / 100.);
			else if (Route->HasMiddleBelay() && Attempt.Belay < 0 && Climbed >= Route->FirstPitch() - 5.f)
				Status = TEXT("Clip both draws at 20 m");
			else if (Climbed <= 5.) Status = Route->Description();
			else
			{
				const double Delta = Route->OffsetFrom(Args._Eye);
				if (FMath::Abs(Delta) < 55.)
					Status = (Route->HasMiddleBelay() ? FString(Attempt.Belay < 0 ? TEXT("P1   ") : TEXT("P2   ")) : FString()) +
						FString::Printf(TEXT("%d / %d sections"), Attempt.SectionsClimbed(), Sections);
				else Status = FString::Printf(TEXT("Line %.1f m %s"), FMath::Abs(Delta) / 100.,
					Delta < 0. ? TEXT("left") : TEXT("right"));
			}
		}
	}

	float ProgressSpace() const { return LineName.IsEmpty() ? 0.f : 80.f; }
	virtual FVector2D ComputeDesiredSize(float) const override { return {960., 478. + ProgressSpace()}; }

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
			bool bBold = false, bool bRight = false, float MaxWidth = 0.f)
		{
			FSlateFontInfo Font = FCoreStyle::GetDefaultFontStyle(bBold ? TEXT("Bold") : TEXT("Regular"), Size);
			FVector2f Extent = Measure->Measure(Label, Font);
			while (MaxWidth > 0.f && Extent.X > MaxWidth && Size > 12)
			{
				Font.Size = --Size;
				Extent = Measure->Measure(Label, Font);
			}
			const FVector2f Pos(bRight ? X - Extent.X : X, Y - Extent.Y * .5f);
			FSlateDrawElement::MakeText(Out, Layer++, Geo.ToPaintGeometry(Extent, FSlateLayoutTransform(Pos)),
				Label, Font, ESlateDrawEffect::None, Color);
			return Extent.X;
		};
		auto Line = [&](TArray<FVector2f> Points, FLinearColor Color)
		{
			FSlateDrawElement::MakeLines(Out, Layer++, Geo.ToPaintGeometry(), MoveTemp(Points),
				ESlateDrawEffect::None, Color, true, 6.f);
		};

		const float Extra = ProgressSpace();
		Box(0, 0, 960, 478 + Extra, Ink);
		Box(50, 56, 13, 46, Amber);
		Box(75, 56, 13, 46, Amber);
		Text(113, 78, TEXT("Paused"), 44, Chalk, true);
		if (Current == EClimbLevel::BirchTutorial)
			Text(910, 80, TEXT("Climbing 101  /  Birch Slab"), 26, Muted, false, true);
		else Text(910, 80, ClimbRoutes::CragName(Current), 26, Muted, false, true);

		if (!LineName.IsEmpty())
		{
			const FString Elevation = IsElCap(Current) ?
				FString::Printf(TEXT("%d / 900 m"), FMath::FloorToInt(Climbed / 100.f)) :
				FString::Printf(TEXT("%.1f / %.1f m"), Climbed / 100.f, Height / 100.f);
			const float Right = 910.f - Text(910, 146, Elevation, 22, Muted, false, true);
			const float NameWidth = Text(49, 146, LineName, 23, Amber, true, false, 266.f);
			const float Start = FMath::Min(337.f, 49.f + NameWidth + 44.f);
			Text(Start, 146, Status, 20, Chalk, false, false, Right - Start - 22.f);
			const float Scale = 868.f / Height;
			Box(46, 187, 868, 10, RowColor);
			if (Climbed > 0.f) Box(46, 187, Climbed * Scale, 10, Amber);
			if (IsElCap(Current))
				for (float Z : ElCap::Belays) Box(44 + Z * Scale, 185, 4, 14, Ink);
			for (int32 I = 1; I < Sections; ++I) Box(44 + I * 868.f / Sections, 185, 4, 14, Ink);
		}

		for (int32 Row = 0; Row < RowCount; ++Row)
		{
			const bool bSelected = Row == Selection;
			const FLinearColor Primary = bSelected ? Ink : Chalk;
			const FLinearColor Detail = bSelected ? Ink : Muted;
			const float Y = 200.f + Extra + 116.f * Row;
			Box(46, Y - 50, 868, 100, bSelected ? Amber : RowColor);
			Text(90, Y, Actions[Row], 32, Primary, true);
			if (Row == 1) Text(802, Y, TEXT("End this climb"), 24, Detail, false, true);
			if (bSelected && !Controls.bVR) Line({{849, Y - 16}, {866, Y}, {849, Y + 16}}, Primary);
		}
		auto Hint = [&](float X, const FString& Key, const TCHAR* Action)
		{
			const float W = Measure->Measure(Key, FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 22)).X;
			Box(X, 396 + Extra, W + 30, 48, RowColor);
			Text(X + 15, 420 + Extra, Key, 22, Chalk, true);
			Text(X + W + 45, 420 + Extra, Action, 23, Muted);
		};
		if (Controls.bVR) Hint(46, TEXT("Trigger"), TEXT("Select"));
		else
		{
			Hint(46, TEXT("Up / Down"), TEXT("Move"));
			Hint(402, TEXT("Enter"), TEXT("Select"));
		}
		Hint(Controls.bIndex ? 621 : 710, Controls.bVR ? Controls.MenuKey() : TEXT("M"), TEXT("Close"));
		return Layer;
	}

private:
	EClimbLevel Current;
	int32 Selection;
	FClimbControls Controls;
	float Climbed = 0.f;
	float Height = 0.f;
	int32 Sections = 0;
	FString LineName, Status;
};
}

int32 FClimbMenu::PointAt(FVector2D P, bool bProgress)
{
	if (P.X<46 || P.X>=914) return INDEX_NONE;
	for (int32 Row=0; Row<RowCount; ++Row)
		if (FMath::Abs(P.Y-(200+(bProgress ? 80 : 0)+116*Row))<50.) return Row;
	return INDEX_NONE;
}

FClimbMenu::EAction FClimbMenu::Update(bool bToggle, float Axis, bool bAccept, TOptional<int32> Point)
{
	const bool bTogglePressed = bToggle && !bWasToggling;
	const bool bAcceptPressed = bAccept && !bWasAccepting;
	Observe(bToggle, bAccept);
	if (bTogglePressed)
	{
		bOpen = !bOpen;
		Selection = Point ? INDEX_NONE : 0;
		bStickCentered = FMath::Abs(Axis) < .3f;
	}
	else if (bOpen && Point)
	{
		Selection=*Point;
		if (bAcceptPressed && Selection>=0 && Selection<RowCount)
		{
			bOpen=false;
			return static_cast<EAction>(Selection);
		}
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

void FClimbMenu::Draw(UWidgetComponent& Panel, EClimbLevel Current, bool bVR, double AltitudeCm,
	const ClimbRoutes::FAttempt& Attempt, const FVector& Eye) const
{
	const auto Menu = SNew(SClimbMenu, Current, Selection, bVR, AltitudeCm, Attempt).Eye(Eye);
	Panel.SetDrawSize(Menu->ComputeDesiredSize(1.f));
	Panel.SetSlateWidget(Menu);
	Panel.RequestRenderUpdate();
}
