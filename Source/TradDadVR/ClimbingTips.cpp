#include "VanMenu.h"
#include "BookPrint.h"
#include "CampMesh.h"
#include "Components/WidgetComponent.h"
#include "Widgets/SLeafWidget.h"

namespace ClimbingTips
{
constexpr uint32 Binding = 0x106458;
const auto Green = FCampMesh::Paint(Binding, 1.f);
const auto Gold = FCampMesh::Paint(FTopoBook::Gold, 1.f);
const auto Paper = FCampMesh::Paint(0xffefd0, 1.f);
const auto Ink = FCampMesh::Paint(0x152e34, 1.f);
const auto Red = FCampMesh::Paint(0xb3341e, 1.f);
const auto Rope = FCampMesh::Paint(0xe66c1a, 1.f);
const auto Stone = FCampMesh::Paint(0xbbab96, 1.f);
const auto Sky = FCampMesh::Paint(0xd7e6db, 1.f);
constexpr float Margin = 32, ButtonTop = 574, ButtonWidth = 207, ButtonHeight = 94;

struct FTip
{
	const TCHAR* Title;
	const TCHAR* Example[2];
	const TCHAR* Text[8];
};

constexpr FTip Spreads[] = {
	{TEXT("Fear on lead"), {TEXT("Near the last clip"), TEXT("Far above the last clip")},
		{TEXT("The higher you climb"), TEXT("above your last clip,"), TEXT("the more your field"), TEXT("of view narrows."),
		 TEXT("Fear drains stamina"), TEXT("faster. Find a solid"), TEXT("placement and clip"), TEXT("the rope to it.")}},
	{TEXT("Standing rests"), {TEXT("Feet on a ledge"), TEXT("No support for your feet")},
		{TEXT("Find a ledge at your"), TEXT("feet. Take two good"), TEXT("handholds and keep"), TEXT("still for a moment."),
		 TEXT("Listen for an exhale."), TEXT("The stamina bar"), TEXT("turns green as you"), TEXT("recover.")}},
	{TEXT("Placement quality"), {TEXT("Good placement"), TEXT("Poor placement")},
		{TEXT("At the same height"), TEXT("above your last clip,"), TEXT("a poor fit makes fear"), TEXT("build faster."),
		 TEXT("Watch for the flash"), TEXT("when you set a piece."), TEXT("Green means a good fit."), TEXT("White is even better.")}},
	{TEXT("Cam range"), {TEXT("Even, midrange lobes"), TEXT("Almost fully open")},
		{TEXT("Release the trigger."), TEXT("Look for all four lobes"), TEXT("to touch the rock near"), TEXT("the middle of their range."),
		 TEXT("If the lobes are wide"), TEXT("open, try a larger cam."), TEXT("Check that the lobes"), TEXT("open evenly.")}},
	{TEXT("Nut contact"), {TEXT("Broad contact"), TEXT("Only the corners touch")},
		{TEXT("Draw the nut down"), TEXT("into a narrowing."), TEXT("Look for broad contact"), TEXT("on both sides."),
		 TEXT("If just the corners"), TEXT("touch, lift the nut out."), TEXT("Try turning it or pick"), TEXT("a different size.")}}
};
static_assert(UE_ARRAY_COUNT(Spreads) == FClimbingTips::Count);

struct FPrint : FBookPrint
{
	using FBookPrint::FBookPrint;

	// Side view. Change only the feature being compared in the two drawings.
	void Climber(float Y, int32 Spread, bool bGood)
	{
		const bool bRest = Spread == 1;
		const float Clip = Y + (Spread == 2 ? 181 : bGood ? 143 : 212);
		const auto Accent = bGood ? Green : Red;
		Box(347, Y, 121, 234, Stone);
		for (float H : {17.f, 52.f, 169.f})
			Box(311, Y + H, 54, 15, Stone, true);
		++Layer;
		if (bRest && bGood)
		{
			Box(238, Y + 208, 126, 26, Stone);
			Line({{238, Y+208}, {347, Y+208}}, Green, 6);
		}
		// Hands, helmet, jacket and two legs reaching toward the rock.
		Line({{242, Y+79}, {269, Y+44}, {319, Y+14}}, Ink, 15);
		Line({{229, Y+121}, {274, Y+156}, {265, Y+199}, {288, Y+199}}, Ink, 17);
		Line({{232, Y+123}, {260, Y+185}, {316, Y+163}}, Ink, 16);
		Box(226, Y+30, 42, 44, Ink, true);
		++Layer;
		Box(219, Y+24, 50, 29, Gold, true);
		Box(233, Y+46, 45, 7, Gold, true);
		Line({{245, Y+69}, {229, Y+121}}, Green, 37);
		++Layer;
		Line({{237, Y+78}, {281, Y+83}, {321, Y+49}}, Ink, 14);
		Line({{209, Y+107}, {251, Y+118}}, Gold, 11);
		if (bRest)
		{
			Box(56, Y+79, 120, 25, Ink, true);
			++Layer;
			Box(61, Y+84, bGood ? 109 : 33, 15, bGood ? FCampMesh::Paint(0x79e088, 1.f) : Gold, true);
			Line({{68, Y+156}, {111, Y+(bGood ? 123 : 189)}}, Accent, 8);
			const float Tip = Y + (bGood ? 123 : 189);
			Line({{82, Tip}, {111, Tip}, {111, Y+156}}, Accent, 8);
			return;
		}
		Line({{351, Clip-25}, {325, Clip-21}, {325, Clip}}, Ink, 8);
		Line({{250, Y+118}, {325, Clip}, {307, Y+234}}, Rope, 8);
		++Layer;
		Box(313, Clip-15, 23, 24, Ink, true);
		++Layer;
		Box(318, Clip-10, 13, 14, Spread == 2 ? Accent : Gold, true);
		if (Spread == 0)
		{
			Line({{194, Y+118}, {135, Y+118}, {135, Clip}, {194, Clip}}, Accent, 7);
		}
		else
		{
			// A magnified placement flash at the same clipping height.
			Line({{132, Y+168}, {163, Clip}, {302, Clip}}, Ink, 3);
			Box(56, Y+61, 130, 130, Accent, true);
			++Layer;
			Line({{108, Y+119}, {114, Y+164}, {127, Y+164}, {134, Y+119}}, Paper, 5);
			Box(94, Y+86, 54, 39, Gold);
			Line({{92, Y+86}, {98, Y+131}, {144, Y+131}, {150, Y+86}, {92, Y+86}}, Ink, 6);
		}
	}

	void Cam(float Y, bool bGood)
	{
		// Print the same spiral profiles as the live gear, looking along
		// the axle. The two rear lobes coincide with the front pair.
		const auto& Size = Protection::Catalogue()[15];
		const double Pull = bGood ? .58 : .04;
		const double Scale = 184. / Size.Width;
		const float Gap = float(.5 * FMath::Lerp(Size.Width, Size.Closed(), Pull) * Scale);
		const float Axis = Y+92;
		for (float S : {-1.f, 1.f})
		{
			const float X = 250 + S * Gap;
			Box(S < 0 ? 32 : X, Y, 218 - Gap, 234, Stone);
			Line({{X, Y}, {X, Y+234}}, Ink, 5);
		}
		Box(242, Axis, 16, 142, Ink);
		Box(217, Y+207, 66, 12, Ink, true);
		for (int32 I : {0, 1})
		{
			const Protection::FLobe Lobe(Size, I, Pull);
			auto Map = [&](FVector P) { return FVector2f(250.f + float(Scale * P.Y), Axis - float(Scale * P.Z)); };
			const FVector2f Pivot = Map(Lobe.Pivot);
			TArray<FVector2f> Profile{Pivot};
			++Layer;
			for (int32 J = 0; J <= Protection::FSize::ArcSteps; ++J)
			{
				const FVector2f P = Map(Lobe.Point(J));
				Profile.Add(P);
				Line({Pivot, P}, I ? Gold : Rope, 16);
			}
			Profile.Add(Pivot);
			++Layer;
			Line(MoveTemp(Profile), Ink, 6);
		}
		++Layer;
		Line({{226, Axis}, {274, Axis}}, Ink, 16);
		++Layer;
		for (float X : {226.f, 274.f}) Box(X-5, Axis-5, 10, 10, Paper, true);
	}

	void Nut(float Y, bool bGood)
	{
		for (float S : {-1.f, 1.f})
		{
			const float Side = 250 + S * 66;
			const float Base = 250 + S * 52;
			const float Lip = bGood ? Side : Side + S * 42;
			Box(S < 0 ? 32 : 369, Y, 99, 234, Stone);
			for (int32 Row = 0; Row < 234; Row += 2)
			{
				const float T = FMath::Clamp((Row - 53.f) / 123.f, 0.f, 1.f);
				const float Edge = FMath::Lerp(Lip, Base, T);
				Box(S < 0 ? 130 : Edge, Y + Row, 120 - FMath::Abs(Edge - 250), 2.2f, Stone);
			}
			Line({{Lip, Y}, {Lip, Y+53}, {Base, Y+176}, {Base, Y+234}}, Ink, 5);
			Line({{250+S*19, Y+26}, {250+S*12, Y+234}}, Ink, 7);
		}
		++Layer;
		Line({{231, Y+26}, {269, Y+26}}, Ink, 7);
		for (int32 Row = 0; Row < 123; Row += 2)
		{
			const float Half = 66 - 14 * Row / 123.f;
			Box(250-Half, Y+53+Row, 2*Half, 2.2f, Gold);
		}
		++Layer;
		Line({{184, Y+53}, {316, Y+53}, {302, Y+176}, {198, Y+176}, {184, Y+53}}, Ink, 6);
		++Layer;
		for (float S : {-1.f, 1.f})
		{
			const float Base = 250 + S * 52;
			if (bGood) Line({{250+S*66, Y+53}, {Base, Y+176}}, Green, 13);
			else Box(Base-10, Y+166, 20, 20, Red, true);
		}
	}

	void Examples(int32 Spread)
	{
		Box(0, 0, 500, 700, Paper);
		for (int32 I : {0, 1})
		{
			const float Y = 32 + I * 328.f;
			++Layer;
			Box(32, Y, 436, 234, Sky);
			++Layer;
			if (Spread == 3) Cam(Y, I == 0);
			else if (Spread == 4) Nut(Y, I == 0);
			else Climber(Y, Spread, I == 0);
			++Layer;
			const float Mid = Y+268;
			if (I == 0) Line({{42, Mid}, {54, Mid+12}, {75, Mid-14}}, Green, 7);
			else
			{
				Line({{45, Mid-12}, {69, Mid+12}}, Red, 7);
				Line({{45, Mid+12}, {69, Mid-12}}, Red, 7);
			}
			Text(91, Mid, Spreads[Spread].Example[I], 25, Ink, 380);
		}
	}

	void Advice(int32 Spread, int32 Turn)
	{
		Box(0, 0, 500, 700, Paper);
		++Layer;
		Text(Margin, 52, TEXT("CLIMBING 102"), 23, Green, 300);
		Text(468, 52, FString::Printf(TEXT("%d / %d"), Spread+1, FClimbingTips::Count), 24, Green, 100, 1.f);
		Box(Margin, 85, 436, 5, Green);
		Text(Margin, 140, Spreads[Spread].Title, 39, Ink, 436);
		int32 Size = 26;
		for (const TCHAR* Row : Spreads[Spread].Text)
			while (Size > 15 && Measure->Measure(Row, FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), Size)).X > 436)
				--Size;
		for (int32 I = 0; I < 8; ++I)
			Text(Margin, 214 + 42.f * I + (I >= 4 ? 21.f : 0.f), Spreads[Spread].Text[I], Size, Ink, 436);
		for (int32 D : {-1, 1})
		{
			if (Spread + D < 0 || Spread + D >= FClimbingTips::Count) continue;
			const float X = D < 0 ? Margin : 500 - Margin - ButtonWidth;
			Box(X, ButtonTop, ButtonWidth, ButtonHeight, Turn == D ? Gold : Green);
			++Layer;
			Text(X+ButtonWidth/2, ButtonTop+ButtonHeight/2, D < 0 ? TEXT("Previous") : TEXT("Next"),
				28, Turn == D ? Ink : Paper, ButtonWidth-18, .5f);
		}
	}

	void Cover()
	{
		Box(0, 0, 500, 700, Green);
		++Layer;
		Box(0, 0, 24, 700, Ink);
		Box(44, 37, 432, 395, Ink);
		++Layer;
		// A cam and an axle on the upper part of the binding. Keep the
		// complete title on the strip that remains visible under 101.
		Box(32, 113, 436, 234, Sky);
		++Layer;
		Cam(113, true);
		Text(258, 535, TEXT("Climbing 102"), 51, Paper, 433, .5f);
		Text(258, 623, TEXT("Advanced tips"), 31, Gold, 406, .5f);
	}
};

enum class ELeaf { Cover, Examples, Advice };
class SPage : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SPage) {}
	SLATE_END_ARGS()

	void Construct(const FArguments&, ELeaf Side, int32 Page = 0, int32 Focus = 0)
	{
		Leaf = Side;
		Spread = Page;
		Turn = Focus;
	}

	FVector2D ComputeDesiredSize(float) const override { return {500., 700.}; }
	int32 OnPaint(const FPaintArgs&, const FGeometry& Geo, const FSlateRect&,
		FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle&, bool) const override
	{
		FPrint Page{Geo, Out, Layer};
		if (Leaf == ELeaf::Cover) Page.Cover();
		else if (Leaf == ELeaf::Examples) Page.Examples(Spread);
		else Page.Advice(Spread, Turn);
		return Page.Layer;
	}

private:
	ELeaf Leaf = ELeaf::Cover;
	int32 Spread = 0, Turn = 0;
};
}

void FClimbingTips::BindTips(AActor* Owner, UMaterialInterface* Surface)
{
	Bind(Owner, Surface, Home, ClimbingTips::Binding);
	PrintCover(SNew(ClimbingTips::SPage, ClimbingTips::ELeaf::Cover));
	PrintSpread(true);
}

int32 FClimbingTips::TurnAt(FVector2D Pixel) const
{
	using namespace ClimbingTips;
	if (Pixel.Y < ButtonTop || Pixel.Y > ButtonTop + ButtonHeight) return 0;
	if (Spread > 0 && Pixel.X >= Margin && Pixel.X <= Margin + ButtonWidth) return -1;
	if (Spread < Count - 1 && Pixel.X >= 500 - Margin - ButtonWidth && Pixel.X <= 500 - Margin) return 1;
	return 0;
}

void FClimbingTips::Browse(int32 Direction, bool bActivate)
{
	const int32 Old = Spread;
	if (bActivate) Spread = FMath::Clamp(Spread + Direction, 0, Count - 1);
	if (Spread + Direction < 0 || Spread + Direction >= Count) Direction = 0;
	if (Old == Spread && Turn == Direction) return;
	Turn = Direction;
	PrintSpread(Old != Spread);
}

void FClimbingTips::PrintSpread(bool bBoth)
{
	if (!Topo.IsValid()) return;
	if (bBoth) Print(*Notes, SNew(ClimbingTips::SPage, ClimbingTips::ELeaf::Examples, Spread));
	Print(*Topo, SNew(ClimbingTips::SPage, ClimbingTips::ELeaf::Advice, Spread, Turn));
}
