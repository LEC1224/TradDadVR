#pragma once

#include "Brushes/SlateRoundedBoxBrush.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "Styling/CoreStyle.h"

// Page coordinates are in pixels. Text is anchored vertically at its centre.
struct FBookPrint
{
	FBookPrint(const FGeometry& Geometry, FSlateWindowElementList& Elements, int32 FirstLayer)
		: Geo(Geometry), Out(Elements), Layer(FirstLayer) {}

	const FGeometry& Geo;
	FSlateWindowElementList& Out;
	int32 Layer;
	TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();

	void Box(float X, float Y, float W, float H, FLinearColor Color, bool bRound = false) const
	{
		static const FSlateRoundedBoxBrush Round(FLinearColor::White);
		const FSlateBrush* Brush = bRound ? &Round : FCoreStyle::Get().GetBrush(TEXT("WhiteBrush"));
		FSlateDrawElement::MakeBox(Out, Layer, Geo.ToPaintGeometry(FVector2f(W, H),
			FSlateLayoutTransform(FVector2f(X, Y))), Brush, ESlateDrawEffect::None, Color);
	}

	void Line(TArray<FVector2f> Points, FLinearColor Color, float Thickness) const
	{
		FSlateDrawElement::MakeLines(Out, Layer, Geo.ToPaintGeometry(), MoveTemp(Points),
			ESlateDrawEffect::None, Color, true, Thickness);
	}

	void Text(float X, float Y, const FString& Label, int32 Size, FLinearColor Color,
		float Width, float Anchor = 0.f) const
	{
		FSlateFontInfo Font = FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), Size);
		while (Size > 15 && Measure->Measure(Label, Font).X > Width) Font.Size = --Size;
		const FVector2f Extent = Measure->Measure(Label, Font);
		FSlateDrawElement::MakeText(Out, Layer, Geo.ToPaintGeometry(Extent,
			FSlateLayoutTransform(FVector2f(X - Extent.X * Anchor, Y - Extent.Y * .5f))),
			Label, Font, ESlateDrawEffect::None, Color);
	}
};
