#include "RouteBook.h"
#include "Hallinden.h"

#include "CampMesh.h"
#include "ClimbRoutes.h"
#include "ElCap.h"

#include "Brushes/SlateRoundedBoxBrush.h"
#include "Components/WidgetComponent.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Materials/MaterialInterface.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "Styling/CoreStyle.h"
#include "Widgets/SLeafWidget.h"

namespace RouteGuide
{
using FSpread = FRouteBook::FSpread;
using FRoute = ClimbRoutes::FRoute;
enum class ELeaf { Cover, Map, List };

// The control and the print share these coordinates, in a 500 x 700 page.
constexpr float First = 88.f, End = 623.f;
float RowHeight(const FSpread& Spread) { return (End - First) / Spread.Rows.Num(); }

constexpr uint32 Binding = 0x123e40;
const auto Ink = FCampMesh::Paint(0x102e33, 1.f);
const auto Green = FCampMesh::Paint(Binding, 1.f);
const auto Tick = FCampMesh::Paint(0x00614d, 1.f);
const auto Paper = FCampMesh::Paint(0xfff0d2, 1.f);
const auto Border = FCampMesh::Paint(0xd0bea1, 1.f);
const auto Gold = FCampMesh::Paint(0xffbb4a, 1.f);
const auto Red = FCampMesh::Paint(0xb83019, 1.f);

struct FPrint
{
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

	void Number(float X, float Y, int32 Index, bool bSelected)
	{
		Box(X - 23, Y - 23, 46, 46, bSelected ? Red : Ink, true);
		++Layer;
		Text(X, Y, FString::FromInt(Index + 1), 24, Paper, 38, .5f);
	}

	void Cover(const FSpread& Spread)
	{
		Box(0, 0, 500, 700, Green);
		++Layer;
		Box(0, 0, 17, 700, Ink);
		Box(24, 0, 3, 700, Gold);
		Text(51, 61, TEXT("Route guide"), 36, Gold, 422);
		Box(51, 105, 422, 4, Paper);
		Text(51, 165, ClimbRoutes::CragName(Spread.Level), 53, Paper, 422);
		// Two granite ribs and a leader's rope stitched across the binding.
		Box(51, 228, 422, 352, FCampMesh::Paint(0x83babb, 1.f));
		++Layer;
		Box(332, 257, 99, 99, Gold, true);
		++Layer;
		for (int32 X = 51; X < 473; X += 2)
		{
			const float Variation = FMath::PerlinNoise1D(X * .046f);
			const float Crest = 277.f + FMath::Abs(X - 251.f) * .45f + 36.f * Variation;
			const float Rib = FMath::Clamp(396.f + (X - 240.f) * 2.8f - 18.f * Variation, Crest, 580.f);
			if (Rib > Crest) Box(X, Crest, 2.3f, Rib - Crest + .2f, Paper);
			if (Rib < 580.f) Box(X, Rib, 2.3f, 580.f - Rib, Ink);
		}
		++Layer;
		Line({{355, 580}, {330, 535}, {340, 488}, {300, 455}, {296, 419},
			{321, 395}, {298, 362}, {310, 335}, {276, 300}, {267, 266}}, Red, 11);
		for (const FVector2f P : {FVector2f(340, 488), FVector2f(296, 419), FVector2f(310, 335), FVector2f(267, 266)})
			Box(P.X - 10, P.Y - 10, 20, 20, Red, true);
		const int32 Count = ClimbRoutes::For(Spread.Level).Num();
		Text(51, 636, FString::Printf(TEXT("%d routes"), Count), 30, Paper, 187);
		Text(473, 636, FString::Printf(TEXT("%d complete"), FMath::CountBits(Spread.Completed)), 24, Gold, 215, 1.f);
	}

	void List(const FSpread& Spread)
	{
		const auto Routes = ClimbRoutes::For(Spread.Level);
		Text(25, 45, Spread.bShelf ? ClimbRoutes::CragName(Spread.Level) : TEXT("Choose a route"), 35, Ink, 330);
		Text(475, 45, FString::Printf(TEXT("%d / %d"), FMath::CountBits(Spread.Completed), Routes.Num()),
			23, Tick, 80, 1.f);
		Line({{365, 46}, {375, 56}, {392, 34}}, Tick, 6);
		const float H = RowHeight(Spread);
		for (int32 J = 0; J < Spread.Rows.Num(); ++J)
		{
			const auto& Row = Spread.Rows[J];
			const auto& Route = Routes[Row.Route];
			const bool bSelected = Spread.Selection == J;
			const bool bContinue = Row.Belay != INDEX_NONE;
			const bool bTicked = (Spread.Completed & (1u << Row.Route)) && !bContinue;
			const float Top = First + H * J;
			const float Mid = Top + H * .5f;
			const float Offset = FMath::Min(38.f, H * .205f);
			Box(21, Top, 458, 2, Border);
			const bool bLocked = !Row.Lock.IsEmpty();
			if (bLocked) Box(21, Top + 2, 458, H - 2, FLinearColor(.52f,.52f,.52f));
			else if (bSelected) Box(21, Top + 2, 458, H - 2, Gold);
			++Layer;
			if (bContinue)
			{
				Line({{46, Mid - 20}, {46, Mid + 4}, {75, Mid + 4}}, Ink, 5);
				Line({{61, Mid - 10}, {75, Mid + 4}, {61, Mid + 18}}, Ink, 5);
			}
			else Number(58, Mid, Row.Route, bSelected);
			const FString Title = bContinue ? FString::Printf(TEXT("Continue %s"), Route.Name) : FString(Route.Name);
			FString Detail;
			if (bContinue)
				Detail = FString::Printf(TEXT("Pitch %d   /   %.0f m"), Row.Belay + 2, ElCap::Top(Row.Belay) / 100.f);
			else if (IsElCap(Route.Level))
				Detail = FString::Printf(TEXT("%s   •   %d pitches from base"), Route.Grade, ElCap::PitchCount);
			else Detail = Route.Description();
			if (bLocked) Detail = Row.Lock;
			const FLinearColor Gray(.14f,.14f,.14f);
			const bool bTagged = !bContinue && (Route.IsBeginner() || Route.IsExpert());
			const float Width = bContinue ? 365.f : Row.Result == FCareer::EResult::Go ? 259.f : 308.f;
			const float Gap = FMath::Min(48.f, H * .307f);
			Text(97, Mid - (bTagged ? Gap : Offset), Title, H >= 130.f ? 32 : 25, bLocked ? Gray : Ink, Width);
			Text(97, Mid + (bTagged ? 0.f : Offset), Detail, H >= 130.f ? 24 : 20, bLocked ? Gray : Green, Width);
			if (bTagged)
			{
				const auto Color = bLocked ? Gray : Route.IsExpert() ? Red : Tick;
				Box(97, Mid + Gap - 10, 6, 20, Color);
				Text(110, Mid + Gap, Route.IsExpert() ? TEXT("Expert Climb") : TEXT("Beginner Climb"), 19, Color, Width - 13);
			}
			if (!bContinue)
			{
				Line({{418, Mid-21}, {462, Mid-21}, {462, Mid+21}, {418, Mid+21}, {418, Mid-21}}, Gray, 2);
				using R = FCareer::EResult;
				const auto Blue = FCampMesh::Paint(0x1548af, 1.f);
				if (Row.Result == R::Go)
				{
					Line({{382,Mid+8},{376,Mid+4},{367,Mid+11},{364,Mid+25},{370,Mid+30},{380,Mid+26},{382,Mid+18},{374,Mid+19}}, Blue, 4);
					Line({{397,Mid+3},{389,Mid+8},{386,Mid+22},{391,Mid+27},{400,Mid+22},{403,Mid+9},{397,Mid+3}}, Blue, 4);
				}
				if (bTicked) Line({{422, Mid}, {435, Mid + 13}, {466, Mid - 21}},
					Row.Result == R::Onsight ? FCampMesh::Paint(0xe19700, 1.f) :
					Row.Result == R::Redpoint ? Red : Row.Result == R::Go ? Blue : Tick, 7);
			}
		}
		Box(21, End, 458, 2, Border);
		const TCHAR* Hint = !Spread.Controls.bVR ? TEXT("Up / Down     Enter to select     Esc to close") :
			Spread.Controls.bClickToSelect ? TEXT("Trigger or click to select     Left menu to close") :
			TEXT("Trigger or A to select     B to close");
		Text(250, 660, Spread.bShelf ? TEXT("Select a route at the crag") : Hint, 21, Ink, 457, .5f);
	}

	// Fit the map to the playable lines. The wall shoulders continue beyond
	// the page, and the guide numbers stay next to the correct start points.
	void SmallCrag(TConstArrayView<FRoute> Routes, int32 Selected, const FSpread& Spread)
	{
		const auto& Route = Routes[Selected];
		constexpr int32 Steps = 112;
		double Min = UE_DOUBLE_BIG_NUMBER, Max = -Min, Height = 0.;
		for (const auto& LineRoute : Routes)
		{
			Height = FMath::Max(Height, double(LineRoute.Crack().Height));
			for (int32 J = 0; J <= Steps; ++J)
			{
				const double Y = LineRoute.Point(LineRoute.Height() * J / Steps).Y;
				Min = FMath::Min(Min, Y);
				Max = FMath::Max(Max, Y);
			}
		}
		const double Scale = 346. / FMath::Max(1., Max - Min);
		auto Along = [&](double Y) { return 77.f + float(Scale * (Y - Min)); };
		// Look obliquely across the Main Wall, with the right-hand
		// terrace above the meadow. Project the rock and lines together.
		const bool bMainWall = Route.Level == EClimbLevel::Hallinden;
		auto Up = [&](double Y, double Z)
		{
			const float Perspective = bMainWall ? .083f * (Along(Y) - 24.f) : 0.f;
			return 490.f - Perspective - float(337. * Z / Height);
		};
		Box(24, 98, 452, 392, FCampMesh::Paint(0x91c8cf, 1.f));
		++Layer;
		Box(bMainWall ? 76 : 365, 120, 72, 72, Gold, true);
		++Layer;
		const auto Granite = FCampMesh::Paint(0xc3ac91, 1.f);
		for (int32 X = 24; X < 476; X += 2)
		{
			const double Y = Min + (X - 77.) / Scale;
			const float Top = FMath::Clamp(Up(Y, AClimbingCrag::Skyline(Y, Route.Level)), 99.f, 489.f);
			const float Facet = FMath::PerlinNoise1D(.058f * X);
			const float Grain = FMath::PerlinNoise1D(.223f * X);
			const float Light = 1.f + .33f * Facet + .17f * Grain;
			Box(X, Top, 2.3f, 490.f - Top, FLinearColor(Granite.R * Light, Granite.G * Light, Granite.B * Light));
			if (bMainWall)
			{
				const float Toe = FMath::Min(490.f, Up(Y, Hallinden::Foot(Y)) + 6.f + 16.f * Facet + 9.f * Grain);
				const auto Meadow = FCampMesh::Paint(0x779369, 1.f);
				Box(X, Toe, 2.3f, 490.f - Toe, Meadow * (.95f + .27f * Facet + .17f * Grain));
			}
		}
		++Layer;
		Box(24, 487, 452, 4, Ink);
		auto Trace = [&](const FRoute& R, bool bSelected)
		{
			TArray<FVector2f> Points;
			Points.Reserve(Steps + 1);
			for (int32 J = 0; J <= Steps; ++J)
			{
				const double Z = R.Height() * J / Steps;
				const double Y = R.Point(Z).Y;
				Points.Emplace(Along(Y), Up(Y, Z + R.Crack().BaseZ));
			}
			const auto Lip = Points.Last();
			if (bSelected)
			{
				Line(Points, Paper, 17);
				++Layer;
			}
			const auto Color = !Spread.Rows[&R - Routes.GetData()].Lock.IsEmpty() ?
				FLinearColor(.32f,.32f,.32f) : bSelected ? Red : Ink;
			Line(MoveTemp(Points), Color, bSelected ? 9 : 4);
			Box(Lip.X - 9, Lip.Y - 9, 18, 18, Color, true);
		};
		for (int32 I = 0; I < Routes.Num(); ++I)
			if (I != Selected) Trace(Routes[I], false);
		++Layer;
		Trace(Route, true);
		++Layer;
		// Short breaks in the highlighted trace correspond to the same
		// sections the climber sees on the pause panel.
		const int32 Sections = Route.SectionCount();
		for (int32 I = 1; I < Sections; ++I)
		{
			const double Z = Route.Height() * I / Sections;
			const double Y = Route.Point(Z).Y;
			const float H = Up(Y, Z + Route.Crack().BaseZ);
			if (Route.HasMiddleBelay() && Z == Hallinden::CornerPitch)
			{
				Box(Along(Y) - 12, H - 12, 24, 24, Paper, true);
				Box(Along(Y) - 7, H - 7, 14, 14, Red, true);
				Text(Along(Y) - 18, H, TEXT("20 m"), 21, Ink, 81, 1.f);
			}
			else Box(Along(Y) - 8.f, H - 2.f, 16.f, 4.f, Paper);
		}
		for (int32 I = 0; I < Routes.Num(); ++I)
		{
			const float Start = Along(Routes[I].Point(0.).Y);
			// Spread out the badges where adjacent starts are close together.
			const float Badge = FMath::Lerp(Start, 72.f + I * 89.f, .5f);
			const float Base = Up(Routes[I].Point(0.).Y, Routes[I].Crack().BaseZ);
			Line({{Start, Base - 1.f}, {Badge, 520.f}}, I == Selected ? Red : Ink, 4);
			if (bMainWall) Box(Start - 7, Base - 7, 14, 14, I == Selected ? Red : Ink, true);
			Number(Badge, 525.f, I, I == Selected);
		}
		const double Offset = Route.Point(0.).Y / 100.;
		const FString Start = FMath::Abs(Offset) < .5 ? FString(TEXT("Centre start")) :
			FString::Printf(TEXT("Start %.1f m %s of centre"), FMath::Abs(Offset), Offset < 0. ? TEXT("left") : TEXT("right"));
		const int32 Draws = Route.FixedDraws();
		Text(250, 585, Draws ? Start + FString::Printf(TEXT("   /   %d fixed draw%s"), Draws,
			Draws > 1 ? TEXT("s") : TEXT("")) : Start, 25, Ink, 448, .5f);
	}

	void BigWall(const FRoute& Route, int32 Belay)
	{
		// The two faces stream separately. Draw the selected survey in its
		// own coordinates, and mark the actual elevation of every belay.
		constexpr int32 Steps = 320;
		double Min = UE_DOUBLE_BIG_NUMBER, Max = -Min;
		for (int32 J = 0; J <= Steps; ++J)
		{
			const double Y = Route.Point(Route.Height() * J / Steps).Y;
			Min = FMath::Min(Min, Y);
			Max = FMath::Max(Max, Y);
		}
		auto At = [&](double Z)
		{
			return FVector2f(44.f + float(103. * (Route.Point(Z).Y - Min) / FMath::Max(1., Max - Min)),
				543.f - float(429. * Z / Route.Height()));
		};
		TArray<FVector2f> LinePoints;
		for (int32 J = 0; J <= Steps; ++J) LinePoints.Add(At(Route.Height() * J / Steps));
		Line(MoveTemp(LinePoints), Red, 5.f);
		for (const float Z : ElCap::Belays)
		{
			const auto P = At(Z);
			Box(P.X - 5, P.Y - 5, 10, 10, Ink);
		}
		const bool bFreeRider = Route.Level == EClimbLevel::Freerider;
		int32 Labels[] = {19, 15, bFreeRider ? 11 : 12, 9, bFreeRider ? 2 : 4, 0};
		if (Belay != INDEX_NONE)
		{
			int32 Nearest = 0;
			for (int32 I = 1; I < UE_ARRAY_COUNT(Labels); ++I)
				if (FMath::Abs(Labels[I] - Belay - 1) < FMath::Abs(Labels[Nearest] - Belay - 1))
					Nearest = I;
			Labels[Nearest] = Belay + 1;
		}
		float Y = 127.f;
		for (int32 Pitch : Labels)
		{
			const bool bStart = Pitch == Belay + 1;
			const float Z = ElCap::Bottom(Pitch);
			const auto P = At(Z);
			Line({P, {190, Y}}, Ink, 2.f);
			if (bStart) Box(193, Y - 37, 288, 74, Gold);
			++Layer;
			Box(P.X - 9, P.Y - 9, 18, 18, bStart ? Red : Ink, true);
			FString Details = FString::Printf(TEXT("P%d  /  %.0f m"), Pitch + 1, Z / 100.f);
			if (const int32 Draws = Route.FixedDraws(Pitch))
				Details += FString::Printf(TEXT("  /  %d bolt%s"), Draws, Draws > 1 ? TEXT("s") : TEXT(""));
			Text(204, Y - 17, Details, 19, Green, 267);
			Text(204, Y + 15, ElCap::PitchName(Pitch, Route.Level), 22, Ink, 267);
			Y += 80.f;
		}
		Text(250, 589, Route.Style, 24, Ink, 450, .5f);
	}

	void Map(const FSpread& Spread)
	{
		const auto Routes = ClimbRoutes::For(Spread.Level);
		const auto& Row = Spread.Rows[Spread.Selection];
		const auto& Route = Routes[Row.Route];
		const bool bYosemite = IsElCap(Route.Level);
		Text(26, 46, Route.Name, 34, Ink, 326);
		const double Metres = Route.Height() / 100.;
		Text(475, 46, !FMath::IsNearlyEqual(Metres, FMath::RoundToDouble(Metres), .05) ? FString::Printf(TEXT("%.1f m"), Metres) :
			FString::Printf(TEXT("%.0f m"), Metres), 25, Green, 112, 1.f);
		Box(24, 82, 452, 4, Green);
		if (bYosemite) BigWall(Route, Row.Belay);
		else SmallCrag(Routes, Row.Route, Spread);
		Box(24, End, 452, 2, Border);
		const FString Rule = bYosemite ? FString(TEXT("Clip both draws at each belay")) :
			Route.HasMiddleBelay() ? FString(TEXT("Clip both draws on the ledge at 20 m")) :
			FString::Printf(TEXT("Climb all %d sections to the rim"), Route.SectionCount());
		Text(250, 660, Row.Lock.IsEmpty() ? Rule : Row.Lock, 22, Ink, 454, .5f);
	}
};

class SRoutePage : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SRoutePage) {}
	SLATE_END_ARGS()

	void Construct(const FArguments&, const FSpread& State, ELeaf Side)
	{
		Spread = State;
		Leaf = Side;
	}

	virtual FVector2D ComputeDesiredSize(float) const override { return {500., 700.}; }

	virtual int32 OnPaint(const FPaintArgs&, const FGeometry& Geo, const FSlateRect&,
		FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle&, bool) const override
	{
		FPrint Page{Geo, Out, Layer};
		if (Leaf == ELeaf::Cover) Page.Cover(Spread);
		else
		{
			Page.Box(0, 0, 500, 700, Paper);
			++Page.Layer;
			if (Leaf == ELeaf::List) Page.List(Spread);
			else Page.Map(Spread);
		}
		return Page.Layer;
	}

private:
	FSpread Spread;
	ELeaf Leaf = ELeaf::Cover;
};
}

FTransform FRouteBook::OnStand()
{
	return FTransform(FRotator(-19., 47., 0.), FVector(-30., -85., 39.), FVector(1.45)) *
		Protection::FGearMat::Approach;
}

const TCHAR* FRouteBook::ApproachHint() const
{
	if (!Spread.Controls.bVR) return TEXT("G   Choose route");
	if (Spread.Controls.bTrackpad) return TEXT("Click right pad   Choose route");
	if (Spread.Controls.bClickToSelect) return TEXT("Click right stick   Choose route");
	return TEXT("A   Choose route");
}

void FRouteBook::Initialize(AActor* Owner, UMaterialInterface* Surface)
{
	Book.Bind(Owner, Surface, OnStand(), RouteGuide::Binding);
	Stand.Initialize(Owner, Surface);
	// A folding metal rest on the bare end of the rack boulder. Its base
	// sits outside the mat, inside the existing walking obstruction.
	const auto& Mat = Protection::FGearMat::Approach;
	FTransform Rest = Book.Home.GetRelativeTransform(Mat);
	Rest.SetScale3D(FVector::OneVector);
	const auto Metal = FCampMesh::Paint(0x48545a, .72f);
	const auto Brass = FCampMesh::Paint(0xd5a054, .45f);
	const auto Wood = FCampMesh::Paint(0x9d613c);
	FCampMesh Rack;
	Rack.Cushion({-12., -80., 0.}, {17., 7., 2.}, .45, Metal);
	Rack.Cushion(Rest.TransformPosition({2.7, 0., -3.}), {1.35, 22., 28.}, .34, Wood, Rest.Rotator());
	Rack.Cushion(Rest.TransformPosition({0., 0., -18.25}), {6.9, 24., 1.3}, .34, Wood, Rest.Rotator());
	for (double Side : {-1., 1.})
	{
		const FVector Foot(-12. + Side * 6., -80., 1.);
		const FVector Joint = Rest.TransformPosition({3.6, Side * 8., -6.});
		Rack.Rod(Foot, Joint, .88, Metal);
		Rack.Rod(Joint, Rest.TransformPosition({2.8, Side * 8., -17.9}), .83, Metal);
		Rack.Rod(Foot, Foot + FVector(0., 0., 1.8), 1.24, Brass);
		Rack.Rod(Rest.TransformPosition({-2.85, Side * 9., -18.}),
			Rest.TransformPosition({-2.85, Side * 9., -15.}), .59, Brass);
	}
	Rack.Upload(*Stand.Mesh.Get());
	Stand.Mesh->SetWorldTransform(Mat);
	Hide();
}

void FRouteBook::WaitForRelease()
{
	bAccepting = bGripping[0] = bGripping[1] = bPressed[0] = bPressed[1] = true;
}

void FRouteBook::Hide()
{
	Spread.Rows.Reset();
	bReading = bResume = false;
	WaitForRelease();
	Book.Open = Travel = 0.f;
	Book.Draw(Book.Home, false);
	if (Stand.Mesh.IsValid()) Stand.Mesh->SetVisibility(false);
}

void FRouteBook::Show(EClimbLevel Level, int32 ActiveRoute, uint32 CompletedMask, bool bVR,
	int32 NoseBelay, int32 FreeBelay, const FCareer* Career)
{
	Hide();
	const auto Routes = ClimbRoutes::For(Level);
	if (Routes.IsEmpty()) return;
	Spread.Level = Level;
	Spread.Controls = FClimbControls::Detect(bVR);
	Spread.Completed = CompletedMask & ((1u << Routes.Num()) - 1);
	if (!Routes.IsValidIndex(ActiveRoute))
		ActiveRoute = IsElCap(Level) ? int32(Level == EClimbLevel::Freerider) : Routes.Num() / 2;
	for (int32 I = 0; I < Routes.Num(); ++I)
	{
		if (I == ActiveRoute) InitialRow = Spread.Rows.Num();
		Spread.Rows.Add({I});
		if (Career && Career->bActive)
		{
			Spread.Rows.Last().Lock = Career->Lock(Routes[I]);
			Spread.Rows.Last().Result = Career->Best[Routes[I].Id];
		}
		if (!IsElCap(Level)) continue;
		const int32 Belay = Routes[I].Level == EClimbLevel::Freerider ? FreeBelay : NoseBelay;
		if (Belay >= 0 && Belay < ElCap::PitchCount - 1) Spread.Rows.Add({I, Belay, Spread.Rows.Last().Lock});
	}
	Spread.Selection = InitialRow;
	if (Stand.Mesh.IsValid())
	{
		Stand.Highlight(FLinearColor::Transparent);
		Stand.Mesh->SetVisibility(true);
		FTopoBook::Print(*Book.Title, SNew(RouteGuide::SRoutePage, Spread, RouteGuide::ELeaf::Cover));
	}
	Book.Home = OnStand();
	Book.Draw(Book.Home, true);
}

void FRouteBook::PrintSpread()
{
	if (!Book.Topo.IsValid()) return;
	FTopoBook::Print(*Book.Notes, SNew(RouteGuide::SRoutePage, Spread, RouteGuide::ELeaf::Map));
	FTopoBook::Print(*Book.Topo, SNew(RouteGuide::SRoutePage, Spread, RouteGuide::ELeaf::List));
}

int32 FRouteBook::RowAt(const FVector& Palm, int32 Last) const
{
	const FVector P = Book.Pose.InverseTransformPosition(Palm);
	const double Y = 350. - P.Z / FTopoBook::CmPerPixel;
	if (P.X < -16. || P.X > 5. || FMath::Abs(P.Y) > 8.5 ||
		Y < RouteGuide::First || Y >= RouteGuide::End) return INDEX_NONE;
	const double H = RouteGuide::RowHeight(Spread);
	// A few mm of hysteresis keep the selection stable as the trigger closes.
	if (Last != INDEX_NONE && FMath::Abs(Y - RouteGuide::First - (Last + .5) * H) < H * .5 + 8.) return Last;
	return FMath::FloorToInt((Y - RouteGuide::First) / H);
}

int32 FRouteBook::Update(const FVector& Eye, const FQuat& Look, const FClimbMotion& Motion,
	const FClimbInput (&Input)[2], bool bAvailable, bool bAccept, bool bBack,
	float Axis, float Dt, bool bShortcut)
{
	if (Spread.Rows.IsEmpty()) return INDEX_NONE;
	const bool bFresh = bAccept && !bAccepting;
	bAccepting = bAccept;
	const bool bReady = bAvailable && Motion.CanWalk() && !Motion.bOnLedge && !Motion.bOnTop && !Motion.IsMantling();
	const bool bAtStand = FVector::DistSquared2D(Eye, Book.Home.GetLocation()) <= FMath::Square(240.);
	const bool bCanRead = bReading && Travel >= 1.f;
	bool bReach = false, bPickUp = false;
	int32 Focus = INDEX_NONE, Click = INDEX_NONE;
	for (int32 I : {0, 1})
	{
		const auto& Hand = Input[I];
		if (!Hand.bTracked)
		{
			bPressed[I] = bGripping[I] = true;
			Hover[I] = INDEX_NONE;
			continue;
		}
		const bool bPull = Hand.Trigger >= .56f && !bPressed[I];
		const bool bGrip = Hand.Squeeze >= .56f && !bGripping[I];
		bPressed[I] = Hand.Trigger >= (bPressed[I] ? .26f : .56f);
		bGripping[I] = Hand.Squeeze >= (bGripping[I] ? .26f : .56f);
		const FVector Palm = Motion.Origin + Hand.Palm;
		if (!IsOpen() && bReady && Book.InReach(Palm))
		{
			bReach = true;
			bPickUp |= bPull || bGrip;
		}
		const int32 Last = Hover[I];
		Hover[I] = bCanRead ? RowAt(Palm, Last) : INDEX_NONE;
		if (Hover[I] == INDEX_NONE) continue;
		// Moving a hand to another row takes focus. A resting hand must
		// not undo a stick or keyboard selection on the following frame.
		if (Hover[I] != Last) Focus = Hover[I];
		if (bPull || (bGrip && !Spread.Controls.bVR)) Click = Hover[I];
	}

	int32 Result = INDEX_NONE;
	if (!IsOpen())
	{
		Stand.Highlight(bReach ? FLinearColor(.32f, .22f, .06f, .14f) : FLinearColor::Transparent);
		if (!bReady || bBack || !(bPickUp || bShortcut || bFresh)) return INDEX_NONE;
		Stand.Highlight(FLinearColor::Transparent);
		bReading = true;
		bResume = false;
		Spread.Selection = InitialRow;
		const bool bVR = Spread.Controls.bVR;
		const FRotator Yaw(0., Look.Rotator().Yaw, 0.);
		const FVector Offset = bVR ? FVector(49., 12., -14.) : FVector(43., 13., -7.5);
		Reading = FTransform(FRotator(bVR ? -16. : -10., Yaw.Yaw + 13.5, 0.),
			Eye + Yaw.RotateVector(Offset), FVector(bVR ? 1.45 : 1.6));
		LiftFrom = Book.Home;
		// Calling up the guide at a distant start should not fly the book
		// through the reader's head. Bring it up from below their field of view.
		if (!bAtStand || ((Book.Home.GetLocation() - Eye) | Yaw.Vector()) < 12.)
			LiftFrom = FTransform(FRotator(-50., Yaw.Yaw, 0.), Eye + Yaw.RotateVector({28., 0., -69.}), FVector(1.45));
		if (Book.Topo.IsValid())
		{
			// A restart can put the reader closer to the wall than the length
			// of their arm. The pause menu's material stays visible through rock.
			const bool bOverlay = !bAtStand || Eye.X > -115.;
			auto* Material = bOverlay ? LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_ClimbMenu")) : nullptr;
			for (auto* Panel : {Book.Notes.Get(), Book.Topo.Get()})
				if ((Panel->OverrideMaterials.IsEmpty() ? nullptr : Panel->OverrideMaterials[0].Get()) != Material)
					Panel->SetMaterial(0, Material);
			PrintSpread();
		}
	}
	else if (!bReady || bBack) bReading = false;
	else if (bCanRead)
	{
		const int32 Last = Spread.Selection;
		if (FMath::Abs(Axis) < .3f) bCentered = true;
		const bool bStep = bCentered && FMath::Abs(Axis) > .6f;
		if (Click != INDEX_NONE) Spread.Selection = Click;
		else if (bStep)
		{
			const int32 Count = Spread.Rows.Num();
			Spread.Selection = (Last + Count + (Axis > 0.f ? -1 : 1)) % Count;
			bCentered = false;
		}
		else if (Focus != INDEX_NONE) Spread.Selection = Focus;
		if (Last != Spread.Selection) PrintSpread();
		if (Click != INDEX_NONE || (bFresh && !bStep))
		{
			const auto& Row = Spread.Rows[Spread.Selection];
			if (!Row.Lock.IsEmpty()) return INDEX_NONE;
			Result = Row.Route;
			bResume = Row.Belay != INDEX_NONE;
			bReading = false;
		}
	}
	if (!bCanRead) bCentered = FMath::Abs(Axis) < .3f;
	const float LastTravel = Travel;
	Travel = FMath::Clamp(Travel + Dt * (bReading ? 2.2f : -3.2f), 0.f, 1.f);
	if (Travel != LastTravel)
	{
		FTransform Frame;
		Frame.Blend(LiftFrom, Reading, FMath::SmoothStep(0.f, .76f, Travel));
		Book.Open = FMath::SmoothStep(.43f, 1.f, Travel);
		Book.Draw(Travel > 0.f ? Frame : Book.Home, true);
	}
	return Result;
}

namespace RouteGuide
{
class SCatalogPage : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SCatalogPage) {}
	SLATE_END_ARGS()
	TArray<FString> Rows;
	int32 Focus = INDEX_NONE;
	FString Heading;

	void Construct(const FArguments&, FString Title, TArray<FString> Lines, int32 Highlight)
	{
		Rows = MoveTemp(Lines);
		Heading = MoveTemp(Title);
		Focus = Highlight;
	}
	virtual FVector2D ComputeDesiredSize(float) const override { return {500.,700.}; }
	virtual int32 OnPaint(const FPaintArgs&, const FGeometry& Geo, const FSlateRect&,
		FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle&, bool) const override
	{
		FPrint P{Geo, Out, Layer};
		P.Box(0,0,500,700,Paper);
		P.Box(0,0,500,84,Green);
		++P.Layer;
		P.Text(250,42,Heading,32,Paper,450,.5f);
		for (int32 I = 0; I < Rows.Num(); ++I)
		{
			const float Y = 90 + I * 75;
			if (Focus == I) P.Box(15,Y,470,73,Gold);
			P.Box(24,Y+73,452,2,Border);
			++P.Layer;
			P.Text(30,Y+36,Rows[I],26,Ink,440);
		}
		return P.Layer;
	}
};
}

void FVanMenu::PrintCatalog()
{
	if (!Catalog.Title.IsValid()) return;
	using SPage = RouteGuide::SCatalogPage;
	const auto& C = Career;
	TArray<FString> Stats = {
		C.bActive ? TEXT("Career") : TEXT("Sandbox"),
		FString::Printf(TEXT("%d m rope"), C.Length()),
		FString::Printf(TEXT("%d pieces per side"), C.Limit())
	};
	if (C.bActive)
	{
		Stats.Add(FString::Printf(TEXT("$%d     /     %d XP"), C.Cash, C.XP));
		Stats.Add(FString::Printf(TEXT("Strength    %d / 5"), C.Strength));
		Stats.Add(FString::Printf(TEXT("Boldness   %d / 5"), C.Boldness));
		Stats.Add(TEXT("Train at the fingerboard"));
	}
	else
	{
		Stats.Add(TEXT("Unlimited nuts and cams"));
		Stats.Add(TEXT("Open to switch to Career"));
	}
	if (C.bDirty) Stats.Add(TEXT("Save failed"));
	FTopoBook::Print(*Catalog.Title, SNew(SPage, TEXT("Gear catalog"), Stats, INDEX_NONE));
	FTopoBook::Print(*Catalog.Notes, SNew(SPage, TEXT("Climber"), Stats, INDEX_NONE));
	TArray<FString> Rows;
	Rows.SetNum(8);
	Rows[7] = TEXT("Close");
	FString Title = TEXT("Gear catalog");
	if (bTraining)
	{
		Title = FString::Printf(TEXT("Training    /    %d XP"), C.XP);
		auto Training = [](int32 Level)
		{
			return Level >= FCareer::MaxLevel ? FString(TEXT("Max level")) :
				FString::Printf(TEXT("Level %d    %d XP"), Level + 1, FCareer::Cost(Level));
		};
		Rows[1] = TEXT("Strength    /    ") + Training(C.Strength);
		Rows[2] = TEXT("Hold on longer");
		Rows[4] = TEXT("Boldness    /    ") + Training(C.Boldness);
		Rows[5] = TEXT("Stay calmer above your last piece");
	}
	else
	{
		Rows[0] = C.bActive ? TEXT("Switch to Sandbox") : TEXT("Switch to Career");
		if (Page >= 6)
		{
			Title = FString::Printf(TEXT("Returns    %d / 5      $%d"), Page-5, C.Cash);
			Rows[0] = TEXT("Back to purchases");
			for (int32 I = 0; I < 5; ++I)
			{
				const int32 J = (Page - 6) * 5 + I;
				if (!C.Owned.IsValidIndex(J)) continue;
				const auto& Size = Protection::Catalogue()[J];
				const FString Action = C.CanReturn(J, Standard) ? FString::Printf(TEXT("Return +$%d"), C.Price(J+6)) :
					C.Owned[J] > int32(!Size.bCam) ? FString(TEXT("Unrack first")) : FString(TEXT("None to return"));
				Rows[I+1] = FString::Printf(TEXT("%s   %.1f mm    /    %s"), Size.bCam ? TEXT("Cam") : TEXT("Nut"), Size.Width*10., *Action);
			}
			Rows[6] = Page == 10 ? TEXT("Back to purchases") : TEXT("Next page  >");
		}
		else if (C.bActive)
		{
			Title = FString::Printf(TEXT("Gear    %d / 6      $%d"), Page+1, C.Cash);
			for (int32 I = 0; I < 5; ++I)
			{
				const int32 Item = 5 * Page + I;
				FString Name;
				if (Item < 4) Name = FString::Printf(TEXT("%d m rope"), FCareer::Ropes[Item+1]);
				else if (Item < 6) Name = FString::Printf(TEXT("Harness   %d per side"), 9 + 4*(Item-4));
				else
				{
					const int32 J = Item - 6;
					if (!C.Owned.IsValidIndex(J)) continue;
					const auto& Size = Protection::Catalogue()[J];
					Name = FString::Printf(TEXT("%s   %.1f mm    x%d"), Size.bCam ? TEXT("Cam") : TEXT("Nut"), Size.Width*10., C.Owned[J]);
				}
				const int32 Price = C.Price(Item);
				Rows[I+1] = Name + (Price ? FString::Printf(TEXT("    /    %s $%d"), Price > C.Cash ? TEXT("Need") : TEXT("Buy"), Price) : FString(TEXT("    /    Owned")));
			}
			Rows[6] = Page == 5 ? TEXT("Return unused gear  >") : TEXT("Next page  >");
		}
		else Rows[2] = TEXT("Career saves separately");
	}
	FTopoBook::Print(*Catalog.Topo, SNew(SPage, Title, Rows, Focus));
}

void FVanMenu::RefreshGuides()
{
	for (int32 J = 0; J < UE_ARRAY_COUNT(Books); ++J)
	{
		if (!Books[J].Notes.IsValid()) continue;
		FRouteBook::FSpread State;
		State.Level = Destinations[J].Level;
		State.Selection = INDEX_NONE;
		State.bShelf = true;
		for (const auto& R : ClimbRoutes::For(State.Level))
		{
			const int32 I = State.Rows.Num();
			const auto Result = Career.bActive ? Career.Best[R.Id] : FCareer::EResult::None;
			State.Rows.Add({I, INDEX_NONE, Career.Lock(R), Result});
			if (Result != FCareer::EResult::None) State.Completed |= 1u << I;
		}
		FTopoBook::Print(*Books[J].Notes, SNew(RouteGuide::SRoutePage, State, RouteGuide::ELeaf::List));
	}
}
