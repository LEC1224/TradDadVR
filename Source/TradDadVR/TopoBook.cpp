#include "VanMenu.h"
#include "CampMesh.h"
#include "ClimbLedges.h"

#include "Components/WidgetComponent.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "Styling/CoreStyle.h"
#include "Widgets/SLeafWidget.h"

namespace
{
constexpr double PageWidth = 17., PageHeight = 23.8;
enum class EPrint { Title, Cliff, Notes };
using EChoice = FTopoBook::EChoice;
constexpr float ButtonOffset = 130.f, ButtonHeight = 186.f, ButtonWidth = 390.f;
constexpr FDestination Guidebook{EClimbLevel::BirchTutorial, TEXT("Climbing 101"), TEXT("Birch Slab"), 0xefab3b};

// Printed once on each physical cover and page. The route and the
// smaller fissures come from the same survey stations used by the hands.
class STopoPrint : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(STopoPrint) {}
	SLATE_END_ARGS()

	void Construct(const FArguments&, int32 InIndex, EPrint Side, EChoice Hover = EChoice::None)
	{
		Index = InIndex;
		PrintSide = Side;
		Choice = Hover;
	}

	virtual FVector2D ComputeDesiredSize(float) const override { return {500., 700.}; }

	virtual int32 OnPaint(const FPaintArgs&, const FGeometry& Geo, const FSlateRect&,
		FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle&, bool) const override
	{
		const bool bGuide = Index == FTopoBook::Tutorial;
		const auto& Crag = bGuide ? Guidebook : Destinations[Index];
		const double Height = FClimbCrack::Nearest(0., Crag.Level).Height;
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
		auto Print = [&](const FString& Text, float X, float Y, int32 Size, FLinearColor Color, float Anchor)
		{
			FSlateFontInfo Font = FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), Size);
			while (Size > 15 && Measure->Measure(Text, Font).X > 429.f) Font.Size = --Size;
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
				Print(Guidebook.Name, 250, 92, 40, Ink, .5f);
				Box(48, 150, 404, 8, Binding);
				Print(TEXT("Do you want"), 250, 265, 50, Ink, .5f);
				Print(TEXT("to enter the"), 250, 353, 50, Ink, .5f);
				Print(TEXT("tutorial?"), 250, 441, 50, Ink, .5f);
				Print(Guidebook.Style, 250, 613, 33, Dye(0x246256), .5f);
			}
			else
			{
				for (EChoice Button : {EChoice::Yes, EChoice::No})
				{
					const bool bYes = Button == EChoice::Yes;
					const float Y = 350.f + (bYes ? -ButtonOffset : ButtonOffset);
					const auto Fill = Choice == Button ? Binding : bYes ? Dye(0x16645a) : Ink;
					Box(250 - ButtonWidth / 2, Y - ButtonHeight / 2, ButtonWidth, ButtonHeight, Fill);
					++Layer;
					Print(bYes ? TEXT("Yes") : TEXT("No"), 250, Y, 66, Choice == Button ? Ink : Paper, .5f);
				}
			}
			return Layer;
		}
		if (PrintSide == EPrint::Notes)
		{
			// A magnified line of the main crack with actual stance and
			// landmark heights on the reverse of the front cover.
			Print(Crag.Style, 41, 66, 35, Binding, 0.f);
			Box(41, 111, 418, 4, Binding);
			const auto& Seam = FClimbCrack::Nearest(0., Crag.Level);
			TArray<FVector2f> Trace;
			for (int32 J = 0; J <= 128; ++J)
				Trace.Emplace(158.f + float(Seam.Point(Height * J / 128.).Y) * 1.45f, 621.f - 3.5f * J);
			Line(Trace, Binding, 8.f);
			auto Mark = [&](float Z, const TCHAR* Name)
			{
				const float Y = 621.f - float(448. * Z / Height);
				const float X = 158.f + float(Seam.Point(Z).Y) * 1.45f;
				Box(X, Y - 1, 268 - X, 2, Ink);
				Box(X - 9, Y - 9, 18, 18, Ink);
				Print(FString::Printf(TEXT("%.0f m"), Z / 100.f), 281, Y, 20, Binding, 0.f);
				Print(Name, 458, Y, 20, Ink, 1.f);
			};
			Mark(0.f, TEXT("Start"));
			Mark(Height, TEXT("Top"));
			if (Crag.Level == EClimbLevel::Hallinden)
				for (float Z : ClimbLedges::Heights) Mark(Z, TEXT("Belay"));
			if (Crag.Level == EClimbLevel::RavensEdge)
				for (float Z : {400.f, 800.f, 1600.f}) Mark(Z, TEXT("Fists"));
			return Layer;
		}
		Box(0, 0, 9, 700, Ink);
		Box(16, 0, 2, 700, bPage ? Dye(0xe4c491) : Paper);
		Box(37, 76, 434, 3, TextColor);
		Print(FString::Printf(TEXT("TOPO   /   %02d"), Index + 1), 37, 42, 23, TextColor, 0.f);
		Print(FString::Printf(TEXT("%.0f m"), Height / 100.), 470, 42, 24, TextColor, 1.f);
		Print(Crag.Name, 254, 133, 56, TextColor, .5f);
		Print(bPage ? TEXT("Pull trigger to climb") : Crag.Style, 254, 641, 27, TextColor, .5f);
		constexpr float Start = 37.f, Width = 434.f, Base = 586.f;
		Box(Start, 190, Width, Base - 190, bPage ? Dye(0x9cc3c2) : Paper);
		++Layer;
		const float Sun = Index == 1 ? 136.f : 370.f;
		for (int32 J = -47; J < 48; ++J)
		{
			const float R = FMath::Sqrt(48.f * 48.f - J * J);
			Box(Sun - R, 265.f + J, 2.f * R, 1.1f, Dye(0xf9aa44));
		}
		++Layer;
		const float Relief = Index == 1 ? 210.f : Index == 2 ? 288.f : 344.f;
		auto Map = [&](double Y, double Z)
		{
			return FVector2f(Start + Width * float(.5 + Y / 3480.), Base - Relief * float(Z / Height));
		};
		// Thin vertical strokes follow the change in depth along the rim.
		// Broad, quiet planes behind the small dark joints keep them legible.
		for (int32 X = 0; X < int32(Width); X += 2)
		{
			const double Y = (X / double(Width) - .5) * 3480.;
			const float Z = Map(Y, AClimbingCrag::Skyline(Y, Crag.Level)).Y;
			const float Facet = FMath::PerlinNoise1D(X * .046f + 32.f * Index);
			const float Shade = .47f + .045f * FMath::FloorToFloat(8.f * Facet);
			const auto Face = FMath::Lerp(bPage ? Dye(0x665f57) : Ink, bPage ? Dye(0xc3b192) : Binding, Shade);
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
		}
		++Layer;
		for (const auto& Crack : FClimbCrack::All(Crag.Level))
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
				const double Z = Crack.Height * J / 128.;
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
};
}

void FTopoBook::Initialize(AActor* Owner, UMaterialInterface* Surface, int32 Index, const FVector& Shelf)
{
	Home = (Index == Tutorial ? FTransform(FRotator(-90., -84., 0.), Shelf, FVector(1.45))
		: FTransform(FRotator(-6., -90., 0.), Shelf + FVector(21. * (Index - 1), 4., 0.))) * FVanMenu::Site;
	Pages.Initialize(Owner, Surface);
	Cover.Initialize(Owner, Surface);
	const auto Binding = FCampMesh::Paint(Index == Tutorial ? Guidebook.Ink : Destinations[Index].Ink);
	const auto Paper = FCampMesh::Paint(0xf8e5bb);
	FCampMesh Block, Board;
	Block.Block({.13, 0., 0.}, {1.94, PageWidth, PageHeight}, Paper);
	Block.Block({1.22, 0., 0.}, {.26, PageWidth + .4, PageHeight + .5}, Binding);
	Block.Cushion({0., -8.55, 0.}, {2.86, 1., PageHeight + .5}, .44, Binding);
	for (double Z : {-10., -9.5, 6., 10.}) Block.Block({0., -9.06, Z}, {2.28, .04, .27}, Paper);
	for (int32 I = 0; I <= Index; ++I) Block.Block({0., -9.06, 3. - I * 1.1}, {1.48, .04, .59}, Paper);
	Block.Upload(*Pages.Mesh.Get());
	Board.Block({0., 0., 0.}, {.29, PageWidth + .25, PageHeight + .36}, Binding);
	Board.Block({.152, 0., 0.}, {.015, PageWidth - .5, PageHeight - .5}, Paper);
	for (double Z : {-9.8, 9.8}) Board.Block({.18, 0., Z}, {.05, 14., .12}, Binding);
	Board.Upload(*Cover.Mesh.Get());

	auto Print = [&](EPrint Side)
	{
		auto* Panel = NewObject<UWidgetComponent>(Owner);
		Owner->AddInstanceComponent(Panel);
		Panel->SetupAttachment(Owner->GetRootComponent());
		Panel->SetAbsolute(true, true, true);
		Panel->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Panel->SetCastShadow(false);
		Panel->SetBlendMode(EWidgetBlendMode::Opaque);
		Panel->SetManuallyRedraw(true);
		Panel->SetDrawSize(FVector2D(500., 700.));
		Panel->SetVisibility(false);
		Panel->RegisterComponent();
		Panel->SetSlateWidget(SNew(STopoPrint, Index, Side));
		Panel->SetTickMode(ETickMode::Disabled);
		return Panel;
	};
	Title = Print(EPrint::Title);
	Topo = Print(EPrint::Cliff);
	Notes = Print(EPrint::Notes);
	Draw(Home, true);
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
	if (!bVisible) return;
	Pages.Mesh->SetWorldTransform(Frame);
	const FQuat Hinge(FVector::UpVector, FMath::DegreesToRadians(153. * FMath::SmoothStep(0.f, 1.f, Open)));
	const FVector Spine(-1.09, -.5 * PageWidth, 0.);
	const FTransform Front = FTransform(Hinge, Spine + Hinge.RotateVector({0., .5 * PageWidth, 0.})) * Frame;
	Cover.Mesh->SetWorldTransform(Front);
	const FQuat Facing = FRotator(0., 180., 0.).Quaternion();
	const FVector Scale(PageWidth / 500.);
	Title->SetWorldTransform(FTransform(Facing, {-.19, 0., 0.}, Scale) * Front);
	Notes->SetWorldTransform(FTransform(FQuat::Identity, {.21, 0., 0.}, Scale) * Front);
	Topo->SetWorldTransform(FTransform(Facing, {-.89, 0., 0.}, Scale) * Frame);
}

bool FTopoBook::InReach(const FVector& Palm) const
{
	const FVector P = Pose.InverseTransformPosition(Palm);
	return P.X > -24. && P.X < 7. && FMath::Abs(P.Y) <= 11. && FMath::Abs(P.Z) < 15.;
}

FTopoBook::EChoice FTopoBook::ChoiceAt(const FVector& Palm) const
{
	const FVector P = Pose.InverseTransformPosition(Palm);
	constexpr double Cm = PageWidth / 500.;
	if (Open < .98f || P.X < -16. || P.X > 5. || FMath::Abs(P.Y) > .5 * ButtonWidth * Cm + 1.) return EChoice::None;
	if (FMath::Abs(FMath::Abs(P.Z) - ButtonOffset * Cm) > .5 * ButtonHeight * Cm + .5) return EChoice::None;
	return P.Z > 0. ? EChoice::Yes : EChoice::No;
}

void FTopoBook::HighlightChoice(EChoice Choice)
{
	if (!Topo.IsValid() || Choice == Highlighted) return;
	Highlighted = Choice;
	Topo->SetSlateWidget(SNew(STopoPrint, Tutorial, EPrint::Cliff, Choice));
	if (Topo->IsVisible()) Topo->RequestRenderUpdate();
}
