#include "VanMenu.h"
#include "CampMesh.h"
#include "ClimbLedges.h"
#include "ClimbRoutes.h"
#include "ElCap.h"
#include "Haller.h"
#include "IndianCreekTopo.h"
#include "Josemity.h"
#include "Hallinden.h"

#include "BookPrint.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Components/WidgetComponent.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/SLeafWidget.h"
#include "Widgets/SOverlay.h"

namespace
{
constexpr double PageWidth = FTopoBook::CmPerPixel * 500., PageHeight = FTopoBook::CmPerPixel * 700.;
enum class EPrint { Title, Cliff, Notes };
using EChoice = FTopoBook::EChoice;
constexpr float ButtonOffset = 130.f, ButtonHeight = 186.f, ButtonWidth = 390.f;
constexpr float VisitLeft = 37.f, VisitTop = 190.f, VisitWidth = 434.f, VisitBottom = 680.f;
constexpr float CloseSize = 144.f;
constexpr double PageSurface = -.89, NotesSurface = .21;
constexpr FDestination Guidebook{EClimbLevel::BirchTutorial, TEXT("Climbing 101"), TEXT("Birch Slab"), 0xefab3b};

class SBookClose : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SBookClose) {}
	SLATE_END_ARGS()

	void Construct(const FArguments&, bool bHover) { bHighlighted = bHover; }
	virtual FVector2D ComputeDesiredSize(float) const override { return {CloseSize, CloseSize}; }

	virtual int32 OnPaint(const FPaintArgs&, const FGeometry& Geo, const FSlateRect&,
		FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle&, bool) const override
	{
		static const FSlateRoundedBoxBrush Circle(FLinearColor::White);
		const auto Ink = FCampMesh::Paint(0x102e33, 1.f);
		const auto Paper = FCampMesh::Paint(0xfff0d2, 1.f);
		const auto Fill = bHighlighted ? FCampMesh::Paint(FTopoBook::Gold, 1.f) : Ink;
		const auto Stroke = bHighlighted ? Ink : Paper;
		FSlateDrawElement::MakeBox(Out, Layer, Geo.ToPaintGeometry(), &Circle, ESlateDrawEffect::None, Stroke);
		FSlateDrawElement::MakeBox(Out, ++Layer, Geo.ToPaintGeometry(FVector2f(CloseSize - 10.f),
			FSlateLayoutTransform(FVector2f(5.f))), &Circle, ESlateDrawEffect::None, Fill);
		++Layer;
		for (float Sign : {-1.f, 1.f})
		{
			const FVector2f Centre(CloseSize * .5f), Arm(29.f, 29.f * Sign);
			FSlateDrawElement::MakeLines(Out, Layer, Geo.ToPaintGeometry(), {Centre - Arm, Centre + Arm},
				ESlateDrawEffect::None, Stroke, true, 12.f);
		}
		return Layer;
	}

private:
	bool bHighlighted = false;
};

FTransform FrontCover(float Open)
{
	const FQuat Hinge(FVector::UpVector, FMath::DegreesToRadians(153. * FMath::SmoothStep(0.f, 1.f, Open)));
	const FVector Spine(-1.09, -.5 * PageWidth, 0.);
	return FTransform(Hinge, Spine + Hinge.RotateVector({0., .5 * PageWidth, 0.}));
}

// Two faces meet along The Snout. The west wall is cool in the morning
// shadow, with the lighter southeast wall and a dark intrusion to its right.
void ElCapPlate(TFunctionRef<void(float, float, float, float, FLinearColor)> Box)
{
	static const FVector2f Brow[] = {
		{37, 415}, {72, 383}, {108, 371}, {129, 318}, {145, 301}, {170, 265}, {196, 253},
		{226, 238}, {250, 234}, {268, 236}, {284, 242}, {312, 255}, {318, 278}, {343, 292},
		{370, 340}, {379, 374}, {416, 401}, {443, 445}, {471, 457}
	};
	const auto West = FCampMesh::Paint(0x67718b, 1.f);
	const auto East = FCampMesh::Paint(0xe4cdb0, 1.f);
	const auto Diorite = FCampMesh::Paint(0x8c7977, 1.f);
	const auto Talus = FCampMesh::Paint(0x4c5a62, 1.f);
	int32 Next = 1;
	for (int32 X = 37; X < 471; X += 2)
	{
		while (X > Brow[Next].X) ++Next;
		const auto& A = Brow[Next - 1];
		const auto& B = Brow[Next];
		const float Ridge = FMath::Lerp(A.Y, B.Y, (X - A.X) / (B.X - A.X));
		const float Facet = FMath::PerlinNoise1D(X * .046f);
		const float Streak = FMath::PerlinNoise1D(X * .15f);
		const float Light = 1.f + .34f * Facet + .17f * Streak;
		auto Band = [&](float Start, float End, const FLinearColor& Hue)
		{
			if (Start < End)
				Box(X, Start, 2.2f, End - Start + .25f, FLinearColor(Hue.R * Light, Hue.G * Light, Hue.B * Light));
		};
		const float Top = Ridge + Facet * 5.f;
		const float Edge = 495.f - FMath::Abs(X - 265.f) * .24f + 19.f * Facet;
		const float Toe = FMath::Clamp(Edge + 75.f, Top, 586.f);
		const float Nose = FMath::Clamp(243.f + (X - 250.f) * 11.f + 19.f * Streak, Top, Toe);
		Band(Top, Nose, East);
		Band(Nose, Toe, West);
		const float Patch = 38.f - FMath::Abs(X - 332.f) + 10.f * Streak;
		if (Patch > 0.f) Band(FMath::Max(Top, 367.f - Patch * .86f), FMath::Min(Toe, 388.f + Patch * 1.94f), Diorite);
		Band(Toe, 586.f, Talus);
	}
}

// Printed once on each physical cover and page. The route and the
// smaller fissures come from the same survey stations used by the hands.
class STopoPrint : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(STopoPrint) {}
	SLATE_END_ARGS()

	void Construct(const FArguments&, int32 InIndex, EPrint Side, EChoice Hover = EChoice::None, int32 Belay = INDEX_NONE)
	{
		Index = InIndex;
		PrintSide = Side;
		Choice = Hover;
		SavedBelay = Belay;
	}

	virtual FVector2D ComputeDesiredSize(float) const override { return {500., 700.}; }

	virtual int32 OnPaint(const FPaintArgs&, const FGeometry& Geo, const FSlateRect&,
		FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle&, bool) const override
	{
		const bool bGuide = Index == FTopoBook::Tutorial;
		const auto& Crag = bGuide ? Guidebook : Destinations[Index];
		const bool bElCap = Crag.Level == EClimbLevel::ElCapitan;
		const bool bVisor = Crag.Level == EClimbLevel::Josemity;
		const bool bHaller = Crag.Level == EClimbLevel::Haller;
		const bool bGreggered = Crag.Level == EClimbLevel::Greggered;
		const bool bCreek = Crag.Level == EClimbLevel::IndianCreek;
		const double Height = bElCap ? ElCap::Height : bHaller ? Haller::HighPoint : FClimbCrack::Nearest(0., Crag.Level).Height;
		auto Dye = [](uint32 RGB) { return FCampMesh::Paint(RGB, 1.f); };
		const auto Paper = Dye(0xffefd0), Ink = Dye(0x152e34), Binding = Dye(Crag.Ink);
		const bool bPage = PrintSide != EPrint::Title;
		const auto TextColor = bPage ? Ink : Paper;
		const FSlateBrush* White = FCoreStyle::Get().GetBrush(TEXT("WhiteBrush"));
		auto Box = [&](float X, float Y, float W, float H, FLinearColor Color)
		{
			FSlateDrawElement::MakeBox(Out, Layer, Geo.ToPaintGeometry(FVector2f(W, H),
				FSlateLayoutTransform(FVector2f(X, Y))), White, ESlateDrawEffect::None, Color);
		};
		auto Line = [&](TArray<FVector2f> Points, FLinearColor Color, float Thickness)
		{
			FSlateDrawElement::MakeLines(Out, Layer, Geo.ToPaintGeometry(), MoveTemp(Points),
				ESlateDrawEffect::None, Color, true, Thickness);
		};
		const auto Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
		auto Print = [&](const FString& Text, float X, float Y, int32 Size, FLinearColor Color, float Anchor, float Width = 429.f)
		{
			FSlateFontInfo Font = FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), Size);
			while (Size > 15 && Measure->Measure(Text, Font).X > Width) Font.Size = --Size;
			const FVector2f Extent = Measure->Measure(Text, Font);
			FSlateDrawElement::MakeText(Out, Layer, Geo.ToPaintGeometry(Extent,
				FSlateLayoutTransform(FVector2f(X - Extent.X * Anchor, Y - Extent.Y * .5f))),
				Text, Font, ESlateDrawEffect::None, Color);
		};
		Box(0, 0, 500, 700, bPage ? Paper : Binding);
		++Layer;
		if (bGuide)
		{
			if (!bPage)
			{
				Box(0, 0, 26, 700, Ink);
				Box(47, 42, 431, 618, Ink);
				++Layer;
				Print(TEXT("Climbing"), 260, 145, 75, Paper, .5f);
				Print(TEXT("101"), 260, 303, 158, Binding, .5f);
				// Bent gate carabiner and a strand running through the basket.
				Line({{199, 516}, {182, 483}, {187, 459}, {206, 447}, {327, 432},
					{352, 440}, {364, 467}, {350, 496}, {239, 575}, {216, 569}, {199, 516}}, Paper, 17);
				Line({{208, 447}, {292, 436}}, Binding, 24);
				Line({{65, 570}, {148, 615}, {192, 603}, {223, 547}, {242, 533}, {262, 541},
					{286, 593}, {312, 608}, {345, 603}, {458, 540}}, Binding, 13);
			}
			else if (PrintSide == EPrint::Notes)
			{
				Print(Guidebook.Name, 250, 80, 46, Ink, .5f);
				Print(Guidebook.Style, 250, 155, 30, Dye(0x246256), .5f);
				Box(48, 206, 404, 8, Binding);
				Print(TEXT("Climb two routes"), 250, 286, 32, Ink, .5f);
				Print(TEXT("on top rope and rappel"), 250, 342, 32, Ink, .5f);
				Print(TEXT("down each one. Then"), 250, 398, 32, Ink, .5f);
				Print(TEXT("lead with nuts and cams."), 250, 454, 32, Ink, .5f);
				Print(TEXT("Start the tutorial?"), 250, 595, 38, Ink, .5f);
			}
			else
			{
				for (EChoice Button : {EChoice::Yes, EChoice::No})
				{
					const bool bYes = Button == EChoice::Yes;
					const float Y = 350.f + (bYes ? -ButtonOffset : ButtonOffset);
					const auto Fill = Choice == Button ? Dye(FTopoBook::Gold) : bYes ? Dye(0x16645a) : Ink;
					Box(250 - ButtonWidth / 2, Y - ButtonHeight / 2, ButtonWidth, ButtonHeight, Fill);
					++Layer;
					Print(bYes ? TEXT("Yes") : TEXT("No"), 250, Y, 66, Choice == Button ? Ink : Paper, .5f);
				}
			}
			return Layer;
		}
		const auto Routes = ClimbRoutes::For(Crag.Level);
		if (bElCap && PrintSide == EPrint::Cliff && SavedBelay != INDEX_NONE && Choice != EChoice::Locked)
		{
			Print(Crag.Name, 250, 64, 46, Ink, .5f);
			for (EChoice Button : {EChoice::Yes, EChoice::No})
			{
				const bool bContinue = Button == EChoice::Yes;
				const float Y = 350.f + (bContinue ? -ButtonOffset : ButtonOffset);
				const auto Fill = Choice == Button ? Dye(FTopoBook::Gold) : bContinue ? Binding : Ink;
				const auto Label = Choice == Button ? Ink : Paper;
				Box(250 - ButtonWidth / 2, Y - ButtonHeight / 2, ButtonWidth, ButtonHeight, Fill);
				++Layer;
				if (bContinue)
				{
					Print(FString::Printf(TEXT("Continue %s"), Routes[0].Name), 250, Y - 30.f, 34, Label, .5f, 350.f);
					Print(FString::Printf(TEXT("Pitch %d   /   %.0f m"), SavedBelay + 2,
						ElCap::Top(SavedBelay) / 100.f), 250, Y + 38.f, 28, Label, .5f, 350.f);
				}
				else Print(TEXT("Start at base"), 250, Y, 37, Label, .5f, 350.f);
			}
			Print(TEXT("Your highest belay"), 250, 611, 23, Ink, .5f);
			Print(TEXT("stays saved."), 250, 649, 23, Ink, .5f);
			return Layer;
		}
		if (bElCap && PrintSide == EPrint::Notes)
		{
			Print(Routes[0].Name, 41, 58, 34, Binding, 0.f);
			Print(TEXT("900 m"), 459, 58, 27, Ink, 1.f);
			Box(41, 99, 418, 4, Binding);
			const auto& Seam = FClimbCrack::Nearest(0., Crag.Level);
			auto Map = [&](double Z)
			{
				return FVector2f(107.f + .067f * float(Seam.Point(Z).Y), 620.f - 506.f * float(Z / Height));
			};
			TArray<FVector2f> Trace;
			for (int32 J = 0; J <= 240; ++J) Trace.Add(Map(Height * J / 240.));
			Line(MoveTemp(Trace), Binding, 5.f);
			for (float Z : ClimbLedges::For(Crag.Level))
			{
				const auto P = Map(Z);
				Box(P.X - 5, P.Y - 5, 10, 10, Ink);
			}
			// Work down from the rim, leaving two lines for each caption
			// even where the pitches near the summit bunch together.
			float CaptionY = 138.f;
			for (int32 Pitch : {19, 17, 15, 12, 9, 7, 3, 0})
			{
				const float Z = ElCap::Bottom(Pitch);
				const auto P = Map(Z);
				CaptionY = FMath::Max(CaptionY, P.Y);
				Line({P, {184.f, CaptionY}}, Ink, 2.f);
				Box(P.X - 8, P.Y - 8, 16, 16, Ink);
				Print(FString::Printf(TEXT("P%d   /   %.0f m"), Pitch + 1, Z / 100.f), 199, CaptionY - 15, 19, Binding, 0.f);
				Print(ElCap::PitchName(Pitch), 199, CaptionY + 15, 22, Ink, 0.f, 265.f);
				CaptionY += 66.f;
			}
			Print(FString::Printf(TEXT("Choose %s at the base"), Routes[1].Name), 250, 669, 22, Binding, .5f);
			if (SavedBelay != INDEX_NONE)
			{
				const auto P = Map(ElCap::Top(SavedBelay));
				++Layer;
				Box(P.X - 13, P.Y - 13, 26, 26, Paper);
				++Layer;
				Box(P.X - 10, P.Y - 10, 20, 20, Dye(0xbc391e));
			}
			return Layer;
		}
		if (PrintSide == EPrint::Notes)
		{
			// A magnified line of the main crack with actual stance and
			// landmark heights on the reverse of the front cover.
			Print(Routes[Routes.Num() / 2].Name, 276, 66, 35, Binding, .5f, 355.f);
			Box(41, 111, 418, 4, Binding);
			const auto& Seam = FClimbCrack::Nearest(0., Crag.Level);
			// Frame the whole line, including Sideways to Hell's long leftward finish.
			double MinY = -65., MaxY = 65.;
			for (int32 J = 0; J <= 128; ++J)
			{
				const double Y = Seam.Point(Height * J / 128.).Y;
				MinY = FMath::Min(MinY, Y);
				MaxY = FMath::Max(MaxY, Y);
			}
			auto Abscissa = [&](double Z) { return 64.f + float(188. * (Seam.Point(Z).Y - MinY) / (MaxY - MinY)); };
			TArray<FVector2f> Trace;
			for (int32 J = 0; J <= 128; ++J)
				Trace.Emplace(Abscissa(Height * J / 128.), 621.f - 3.5f * J);
			Line(Trace, Binding, 8.f);
			auto Mark = [&](float Z, const TCHAR* Name)
			{
				const float Y = 621.f - float(448. * Z / Height);
				const float X = Abscissa(Z);
				Box(X, Y - 1, 268 - X, 2, Ink);
				Box(X - 9, Y - 9, 18, 18, Ink);
				Print(FString::Printf(TEXT("%.0f m"), Z / 100.f), 281, Y, 20, Binding, 0.f);
				Print(Name, 458, Y, 20, Ink, 1.f);
			};
			Mark(0.f, TEXT("Start"));
			Mark(Height, TEXT("Top"));
			if (Crag.Level == EClimbLevel::Hallinden)
				for (float Z : ClimbLedges::Heights) Mark(Z, TEXT("Belay"));
			if (bHaller) Mark(Haller::TorBelay, TEXT("Belay"));
			if (Crag.Level == EClimbLevel::RavensEdge)
				for (float Z : {400.f, 800.f, 1600.f}) Mark(Z, TEXT("Fists"));
			return Layer;
		}
		Box(0, 0, 9, 700, Ink);
		Box(16, 0, 2, 700, bPage ? Dye(0xe4c491) : Paper);
		Box(37, 76, 434, 3, TextColor);
		const FString Region = bCreek ? FString(TEXT("UTAH")) : bVisor ? FString(TEXT("MERCED CANYON")) : bElCap ? FString(TEXT("YOSEMITE VALLEY")) :
			bGreggered ? FString(TEXT("GOTHENBURG")) : FString::Printf(TEXT("TOPO   /   %02d"), Index + 1);
		double Shortest = Height, Longest = Height;
		if (bGreggered || bCreek)
		{
			for (const auto& Route : Routes)
			{
				Shortest = FMath::Min(Shortest, Route.Length());
				Longest = FMath::Max(Longest, Route.Length());
			}
		}
		const FString Metres = bVisor ? FString::Printf(TEXT("%.0f m"), Routes[0].Length() / 100.) : Shortest < Longest ? FString::Printf(TEXT("%.0f–%.0f m"), Shortest / 100., Longest / 100.) :
			FString::Printf(TEXT("%.0f m"), Height / 100.);
		Print(Region, 37, 42, 23, TextColor, 0.f);
		Print(Metres, 470, 42, 24, TextColor, 1.f);
		Print(Crag.Name, 254, 133, 56, TextColor, .5f);
		constexpr float Start = VisitLeft, Width = VisitWidth, Base = 586.f;
		if (bPage)
		{
			const bool bHover = Choice == EChoice::Visit;
			const bool bLocked = Choice == EChoice::Locked;
			if (bHover)
				Box(Start - 7, VisitTop - 7, Width + 14, Base - VisitTop + 14, Dye(FTopoBook::Gold));
			Box(Start, 602, Width, VisitBottom - 602, bHover ? Dye(FTopoBook::Gold) : bLocked ? Dye(0xbdb7aa) : Ink);
			++Layer;
			Print(bLocked ? TEXT("Routes locked") : TEXT("Visit crag"), 254, 641, 30, bHover || bLocked ? Ink : Paper, .5f);
		}
		else if (bVisor) Print(Routes[0].Name, 254, 641, 27, TextColor, .5f);
		else Print(FString::Printf(TEXT("%d routes   /   %s"), Routes.Num(), Crag.Style), 254, 641, 27, TextColor, .5f);
		if (bCreek)
		{
			using Panel = IndianCreek::FTopoPlate;
			FBookPrint Page(Geo, Out, ++Layer);
			Panel{Start, VisitTop, Width, Base - VisitTop}.Draw(Page, bPage ? Panel::EDetail::Numbered : Panel::EDetail::Cover);
			return Page.Layer;
		}
		Box(Start, VisitTop, Width, Base - VisitTop, bElCap ? Dye(0xb9d3dc) : bPage ? Dye(0x9cc3c2) : Paper);
		++Layer;
		const float Sun = bVisor ? 117.f : Index == 1 ? 136.f : 370.f;
		for (int32 J = -47; J < 48; ++J)
		{
			const float R = FMath::Sqrt(48.f * 48.f - J * J);
			Box(Sun - R, 265.f + J, 2.f * R, 1.1f, Dye(0xf9aa44));
		}
		++Layer;
		if (bVisor)
		{
			const auto Stone = bPage ? Dye(0xb0987c) : Binding;
			const auto Trace = Josemity::Profile(372, 531, .337f);
			Box(367, 222, 90, 364, Stone);
			Box(173, 224, 204, 34, Stone);
			Box(216, 531, 155, 55, Stone);
			++Layer;
			Line(Trace, Ink, 13);
			Line(Trace, bPage ? Dye(0xffde80) : Paper, 6);
			if (bPage)
			{
				Print(TEXT("6 m roof"), 262, 292, 22, Ink, .5f, 179);
				Print(Routes[0].Grade, 192, 436, 32, Ink, .5f);
			}
			return Layer;
		}
		const float Relief = Index == 1 ? 210.f : Index == 2 ? 288.f : bGreggered ? 267.f : 344.f;
		const double LeftY = bHaller ? Haller::WestEnd : Crag.Level == EClimbLevel::Hallinden ? Hallinden::WestEnd : -1740.;
		const double RightY = bHaller ? Haller::EastEnd : Crag.Level == EClimbLevel::Hallinden ? Hallinden::EastEnd : 1740.;
		auto Map = [&](double Y, double Z)
		{
			return FVector2f(Start + Width * float((Y - LeftY) / (RightY - LeftY)), Base - Relief * float(Z / (Crag.Level == EClimbLevel::Hallinden ? 7850. : Height)));
		};
		// Thin vertical strokes follow the change in depth along the rim.
		// Broad, quiet planes behind the small dark joints keep them legible.
		const auto Shadow = bPage ? Dye(bHaller ? 0x68423a : bGreggered ? 0x4f5656 : 0x665f57) : Ink;
		const auto Highlight = bPage ? Dye(bHaller ? 0xe7b197 : bGreggered ? 0xc5c4ba : 0xc3b192) : Binding;
		if (bElCap) ElCapPlate(Box);
		else for (int32 X = 0; X < int32(Width); X += 2)
		{
			const double Y = FMath::Lerp(LeftY, RightY, X / double(Width));
			const float Z = Map(Y, AClimbingCrag::Skyline(Y, Crag.Level)).Y;
			const float Facet = FMath::PerlinNoise1D(X * .046f + 32.f * Index);
			const float Shade = .47f + .045f * FMath::FloorToFloat(8.f * Facet);
			const auto Face = FMath::Lerp(Shadow, Highlight, Shade);
			// Stagger the facets along dipping bands in the granite.
			float Top = Z;
			for (int32 Band = 1; Band <= 5; ++Band)
			{
				const float Bed = Base - Relief * (1.f - Band * .2f);
				const float Cut = Band == 5 ? Base : Bed + 25.f * FMath::PerlinNoise2D({X * .019f, Band * 4.5f});
				if (Cut <= Top) continue;
				const float Light = 1.27f - .105f * Band + .17f * FMath::PerlinNoise1D((X + Band * 31) * .056f);
				Box(Start + X, Top, 2.2f, Cut - Top + .35f, FLinearColor(Face.R * Light, Face.G * Light, Face.B * Light));
				Top = Cut;
			}
			if (bHaller)
			{
				const float Toe = Map(Y, Haller::Foot(Y)).Y;
				if (Toe < Base) Box(Start + X, Toe, 2.2f, Base - Toe, bPage ? Dye(0x799361) : Ink);
			}
		}
		++Layer;
		if (bElCap && bPage)
		{
			const auto& Seam = FClimbCrack::Nearest(0., Crag.Level);
			auto Prow = [&](double Z)
			{
				const float T = float(Z / Height);
				return FVector2f(264.f - 23.f * T + .025f * float(Seam.Point(Z).Y), 556.f - 318.f * T);
			};
			TArray<FVector2f> Trace;
			for (int32 J = 0; J <= 180; ++J) Trace.Add(Prow(Height * J / 180.));
			Line(Trace, Paper, 10.f);
			Line(MoveTemp(Trace), Dye(0xbc391e), 5.f);
			for (float Z : ClimbLedges::For(Crag.Level))
			{
				const auto P = Prow(Z);
				Box(P.X - 4, P.Y - 4, 8, 8, Ink);
			}
		}
		else if (!bElCap) for (const auto& Crack : FClimbCrack::All(Crag.Level))
		{
			const bool bMain = Crack.Y == 0.f;
			TArray<FVector2f> Path;
			auto Stroke = [&]()
			{
				if (Path.Num() >= 2)
				{
					if (bPage && bMain) Line(Path, Paper, 10.f);
					Line(Path, bMain ? (bPage ? Dye(0xcd351e) : Paper) : Ink, bMain ? 5.f : 2.4f);
				}
				Path.Reset();
			};
			for (int32 J = 0; J <= 128; ++J)
			{
				const double Z = Crack.BaseZ + (Crack.Height - Crack.BaseZ) * J / 128.;
				if (!bMain && !Crack.IsOpen(Z)) { Stroke(); continue; }
				Path.Add(Map(Crack.Point(Z).Y, Z));
			}
			Stroke();
		}
		++Layer;
		FRandomStream Random(804 + Index);
		for (int32 J = 0; J < 42; ++J)
		{
			const float X = Random.FRandRange(53.f, 455.f);
			const float H = Random.FRandRange(14.f, 99.f) * FMath::Abs(X - 254.f) / 210.f;
			Box(X - 1.5f, Base - H, 3, H, Ink);
			for (int32 K = 1; K < 8; ++K)
			{
				const float R = H * .022f * K;
				const float Top = Base - H + H * .104f * K;
				Line({{X - R, Top + R}, {X, Top}, {X + R, Top + R}}, Ink, 4.f);
			}
		}
		Box(Start, Base - 4, Width, 5, Ink);
		return Layer;
	}

private:
	int32 Index = 0;
	EPrint PrintSide = EPrint::Title;
	EChoice Choice = EChoice::None;
	int32 SavedBelay = INDEX_NONE;
};
}

FVanMenu::FVanMenu()
{
	Guide.Home = FTransform(FRotator(-90., -90., 0.), Kitchen, FVector(1.45)) * Site;
	// Lean the cover out toward the aisle, in front of the lower row of spines.
	Tips.Home = FTransform(FRotator(-7., -90., 0.), LowerShelf + FVector(0., 0., 10.3), FVector(.84)) * Site;
	Catalog.Home = FTransform(FRotator(-90., -94., 0.), Store, FVector(1.45)) * Site;
	// Fit the closed bindings between the uprights, allowing space for
	// the spine and a gap. OpenBook still lifts each to full reading size.
	constexpr double Spacing = 75. / UE_ARRAY_COUNT(Destinations);
	constexpr double Scale = Spacing / (PageWidth + 1.75);
	constexpr double HalfHeight = .5 * PageHeight + .35; // tilted bottom edge and cover
	for (int32 J = 0; J < UE_ARRAY_COUNT(Books); ++J)
	{
		const double Offset = J - .5 * (UE_ARRAY_COUNT(Books) - 1);
		Books[J].PageIndex = J;
		const FVector Centre = Shelf + FVector(Spacing * Offset, 0., HalfHeight * Scale);
		Books[J].Home = FTransform(FRotator(-6., -90., 0.), Centre, FVector(Scale)) * Site;
	}
}

void FTopoBook::Initialize(AActor* Owner, UMaterialInterface* Surface)
{
	const int32 Index = PageIndex;
	Bind(Owner, Surface, Home, Index == Tutorial ? Guidebook.Ink : Destinations[Index].Ink);
	PrintCover(SNew(STopoPrint, Index, EPrint::Title));
	Print(*Topo, SNew(STopoPrint, Index, EPrint::Cliff));
	Print(*Notes, SNew(STopoPrint, Index, EPrint::Notes));
	Draw(Home, true);
}

void FTopoBook::Bind(AActor* Owner, UMaterialInterface* Surface, const FTransform& Rest, uint32 Ink)
{
	Home = Rest;
	Pages.Initialize(Owner, Surface);
	Cover.Initialize(Owner, Surface);
	const auto Binding = FCampMesh::Paint(Ink);
	const auto Paper = FCampMesh::Paint(0xf8e5bb);
	FCampMesh Block, Board;
	Block.Block({.13, 0., 0.}, {1.94, PageWidth, PageHeight}, Paper);
	Block.Block({1.22, 0., 0.}, {.26, PageWidth + .4, PageHeight + .5}, Binding);
	Block.Cushion({0., -8.55, 0.}, {2.86, 1., PageHeight + .5}, .44, Binding);
	for (double Z : {-10., -9.5, 6., 10.}) Block.Block({0., -9.06, Z}, {2.28, .04, .27}, Paper);
	for (int32 I = 0; I <= PageIndex; ++I) Block.Block({0., -9.06, 3. - I * 1.1}, {1.48, .04, .59}, Paper);
	Block.Upload(*Pages.Mesh.Get());
	Board.Block({0., 0., 0.}, {.29, PageWidth + .25, PageHeight + .36}, Binding);
	Board.Block({.152, 0., 0.}, {.015, PageWidth - .5, PageHeight - .5}, Paper);
	for (double Z : {-9.8, 9.8}) Board.Block({.18, 0., Z}, {.05, 14., .12}, Binding);
	Board.Upload(*Cover.Mesh.Get());

	auto MakePage = [Owner](bool bClose = false)
	{
		auto* Panel = NewObject<UWidgetComponent>(Owner);
		Owner->AddInstanceComponent(Panel);
		Panel->SetupAttachment(Owner->GetRootComponent());
		Panel->SetAbsolute(true, true, true);
		Panel->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Panel->SetCastShadow(false);
		Panel->SetBlendMode(bClose ? EWidgetBlendMode::Masked : EWidgetBlendMode::Opaque);
		Panel->SetManuallyRedraw(true);
		Panel->SetDrawSize(bClose ? FVector2D(CloseSize, CloseSize) : FVector2D(500., 700.));
		Panel->SetVisibility(false);
		Panel->RegisterComponent();
		Panel->SetTickMode(ETickMode::Disabled);
		return Panel;
	};
	Title = MakePage();
	Topo = MakePage();
	Notes = MakePage();
	CloseButton = MakePage(true);
	HighlightClose(false);
}

void FTopoBook::Print(UWidgetComponent& Panel, const TSharedRef<SWidget>& Page)
{
	Panel.SetSlateWidget(Page);
	if (Panel.IsVisible()) Panel.RequestRenderUpdate();
	else Panel.SetComponentTickEnabled(false);
}

void FTopoBook::PrintCover(const TSharedRef<SWidget>& Art)
{
	static const FSlateRoundedBoxBrush Border(FLinearColor::Transparent, 0.f, FCampMesh::Paint(Gold, 1.f), 12.f);
	const auto Outline = SNew(SImage).Image(&Border).Visibility(EVisibility::Hidden);
	CoverOutline = Outline;
	Print(*Title, SNew(SOverlay) + SOverlay::Slot()[Art] + SOverlay::Slot()[Outline]);
}

void FTopoBook::HighlightCover(bool bHover)
{
	const auto Outline = CoverOutline.Pin();
	if (!Outline || Outline->GetVisibility().IsVisible() == bHover) return;
	Outline->SetVisibility(bHover ? EVisibility::Visible : EVisibility::Hidden);
	if (Title.IsValid() && Title->IsVisible()) Title->RequestRenderUpdate();
}

void FTopoBook::HighlightClose(bool bHover)
{
	if (!CloseButton.IsValid() || (bCloseHighlighted == bHover && CloseButton->GetSlateWidget().IsValid())) return;
	bCloseHighlighted = bHover;
	Print(*CloseButton, SNew(SBookClose, bHover).AccessibleText(FText::FromString(TEXT("Close book"))));
}

void FTopoBook::Draw(const FTransform& Frame, bool bVisible)
{
	Pose = Frame;
	if (!Pages.Mesh.IsValid()) return;
	Pages.Mesh->SetVisibility(bVisible);
	Cover.Mesh->SetVisibility(bVisible);
	// Manual redraw alone still ticks every hidden page. RequestRenderUpdate
	// wakes a disabled panel until it paints, including after a quick reopen.
	auto Show = [](UWidgetComponent& Panel, bool bShow)
	{
		if (Panel.IsVisible() == bShow) return;
		Panel.SetVisibility(bShow);
		if (bShow) Panel.RequestRenderUpdate();
		else Panel.SetComponentTickEnabled(false);
	};
	Show(*Title, bVisible && Open < .72f);
	Show(*Topo, bVisible && Open > .01f);
	Show(*Notes, bVisible && Open > .45f);
	Show(*CloseButton, bVisible && IsReady());
	if (!bVisible) return;
	Pages.Mesh->SetWorldTransform(Frame);
	const FTransform Front = FrontCover(Open) * Frame;
	Cover.Mesh->SetWorldTransform(Front);
	const FQuat Facing = FRotator(0., 180., 0.).Quaternion();
	const FVector Scale(CmPerPixel);
	Title->SetWorldTransform(FTransform(Facing, {-.19, 0., 0.}, Scale) * Front);
	Notes->SetWorldTransform(FTransform(FQuat::Identity, {NotesSurface, 0., 0.}, Scale) * Front);
	Topo->SetWorldTransform(FTransform(Facing, {PageSurface, 0., 0.}, Scale) * Frame);
	CloseButton->SetWorldTransform(FTransform(Facing, CloseCentre, Scale) * Frame);
}

void FBookHand::Read(const FClimbInput& Sample, const FVector& Origin, bool bLeft, bool bFree)
{
	bPointing = bOnClose = false;
	Depth = UE_DOUBLE_BIG_NUMBER;
	Page.Reset();
	Notes.Reset();
	bTracked = Sample.bTracked && bFree;
	bPull = bTracked && !bTriggerDown && Sample.Trigger >= .56f;
	bGrab = bTracked && !bGripDown && Sample.Squeeze >= .56f;
	bTriggerDown = !Sample.bTracked || Sample.Trigger >= (bTriggerDown ? .26f : .56f);
	bGripDown = !Sample.bTracked || Sample.Squeeze >= (bGripDown ? .26f : .56f);
	if (!bTracked) return;
	Palm = Origin + Sample.Palm;
	Tip = Palm + Sample.Rotation.RotateVector(FClimbingHand::PointingTip(bLeft));
}

void FTopoBook::Rest(bool bVisible)
{
	bReading = false;
	Open = Travel = 0.f;
	HighlightCover(false);
	Draw(Home, bVisible);
}

void FTopoBook::Lift(const FTransform& Goal, const FVector& Eye, const FTransform& From)
{
	bReading = true;
	Reading = Goal;
	LiftFrom = From;
	HighlightCover(false);
	HighlightClose(false);
	ReaderStart = Eye;
	AwayTime = 0.f;
}

void FTopoBook::Animate(float Dt, bool bFromShelf)
{
	const float Previous = Travel;
	Travel = FMath::Clamp(Travel + Dt * (bReading ? 2.2f : -3.2f), 0.f, 1.f);
	if (Travel == Previous) return;
	FTransform From = LiftFrom;
	if (bFromShelf)
	{
		// Clear the shelf above before rising and expanding to reading size.
		const float Slide = FMath::SmoothStep(0.f, .23f, Travel);
		From.AddToTranslation(-Home.GetUnitAxis(EAxis::X) * (12. * Slide));
	}
	FTransform Frame;
	Frame.Blend(From, Reading, FMath::SmoothStep(bFromShelf ? .23f : 0.f, .76f, Travel));
	Open = FMath::SmoothStep(.43f, 1.f, Travel);
	Draw(Travel > 0.f ? Frame : Home, true);
}

bool FTopoBook::InReach(const FVector& Palm) const
{
	if (IsOut()) return false;
	const FVector P = Home.InverseTransformPosition(Palm);
	const double Scale = Home.GetScale3D().X;
	return P.X * Scale >= -19. && P.X * Scale <= 6. &&
		(FMath::Abs(P.Y) - .5 * PageWidth) * Scale <= 3. &&
		(FMath::Abs(P.Z) - .5 * PageHeight) * Scale <= 3.;
}

void FTopoBook::Aim(FBookHand (&Hands)[2], const FVector& Eye, float Dt)
{
	if (!IsReady()) return;
	// World-space eyes include both room-scale steps and stick travel.
	// Allow a change of stance or a lean over either page. The spine is
	// the centre of the open spread. Crouching never changes this distance.
	const FVector Spine = Pose.TransformPosition({0., -.5 * PageWidth, 0.});
	const bool bAway = FVector::DistSquared2D(Eye, ReaderStart) > FMath::Square(60.) &&
		FVector::DistSquared2D(Eye, Spine) > FMath::Square(90.);
	AwayTime = bAway ? AwayTime + Dt : 0.f;
	if (AwayTime >= .35f)
	{
		bReading = false;
		return;
	}
	const double Scale = Pose.GetScale3D().X;
	const FTransform Left = FrontCover(Open);
	for (FBookHand& Hand : Hands)
	{
		if (!Hand.bTracked) continue;
		// Distance to either leaf, in world cm, including the angled front cover.
		const FVector Palm = Pose.InverseTransformPosition(Hand.Palm);
		auto Gap = [](FVector P, double Surface)
		{
			const FVector Nearest(Surface, FMath::Clamp(P.Y, -PageWidth * .5, PageWidth * .5),
				FMath::Clamp(P.Z, -PageHeight * .5, PageHeight * .5));
			return FVector::DistSquared(P, Nearest);
		};
		const double DistanceSq = Scale * Scale * FMath::Min(Gap(Palm, PageSurface),
			Gap(Left.InverseTransformPosition(Palm), NotesSurface));
		Hand.bPointing = DistanceSq <= FMath::Square(24.) && (Palm.X - PageSurface) * Scale <= 3.;
		if (!Hand.bPointing) continue;
		const FVector P = Pose.InverseTransformPosition(Hand.Tip);
		const FVector ToClose = P - CloseCentre;
		const double CloseDepth = ToClose.X * Scale;
		Hand.bOnClose = CloseDepth >= -9. && CloseDepth <= 3. && FMath::Square(ToClose.Y) + FMath::Square(ToClose.Z)
			<= FMath::Square(.5 * CloseSize * CmPerPixel);
		if (Hand.bOnClose)
		{
			Hand.Depth = FMath::Abs(CloseDepth);
			continue;
		}
		// The route list sits on the inside of the hinged cover. Both its
		// normal and its horizontal print axis face the opposite way.
		auto Project = [&](const FVector& Local, double Surface, double Side) -> TOptional<FVector2D>
		{
			const double Depth = Side * (Local.X - Surface) * Scale;
			if (Depth < -9. || Depth > 3. || FMath::Abs(Local.Y) > .5 * PageWidth ||
				FMath::Abs(Local.Z) > .5 * PageHeight) return {};
			Hand.Depth = FMath::Abs(Depth);
			return FVector2D(250. + Side * Local.Y / CmPerPixel, 350. - Local.Z / CmPerPixel);
		};
		Hand.Page = Project(P, PageSurface, 1.);
		if (!Hand.Page && PageIndex != Tutorial)
			Hand.Notes = Project(Left.InverseTransformPosition(P), NotesSurface, -1.);
	}
}

FTopoBook::EChoice FTopoBook::ChoiceAt(const FVector2D& Page) const
{
	if (Highlighted == EChoice::Locked) return EChoice::Locked;
	if (PageIndex != Tutorial && PrintedBelay == INDEX_NONE)
		return Page.X >= VisitLeft && Page.X <= VisitLeft + VisitWidth && Page.Y >= VisitTop &&
			Page.Y <= VisitBottom ? EChoice::Visit : EChoice::None;
	if (FMath::Abs(Page.X - 250.) > ButtonWidth * .5 ||
		FMath::Abs(FMath::Abs(Page.Y - 350.) - ButtonOffset) > ButtonHeight * .5) return EChoice::None;
	return Page.Y < 350. ? EChoice::Yes : EChoice::No;
}

void FTopoBook::HighlightChoice(EChoice Choice, int32 Belay)
{
	if (PrintedBelay == Belay && Choice == Highlighted) return;
	// The checkpoint changes only the map page. Keep the route list on the left.
	PrintedBelay = Belay;
	Highlighted = Choice;
	if (Topo.IsValid()) Print(*Topo, SNew(STopoPrint, PageIndex, EPrint::Cliff, Choice, Belay));
}
