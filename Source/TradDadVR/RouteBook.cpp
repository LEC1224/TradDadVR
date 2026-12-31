#include "RouteBook.h"
#include "Haller.h"
#include "IndianCreekTopo.h"
#include "Josemity.h"
#include "Hallinden.h"

#include "CampMesh.h"
#include "CatalogPage.h"
#include "Engine/Texture2D.h"
#include "ClimbRoutes.h"
#include "ElCap.h"

#include "BookPrint.h"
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
constexpr float SingleTop = 261.f, SingleBottom = 450.f;
float RowHeight(int32 Count) { return (End - First) / Count; }

constexpr uint32 Binding = 0x123e40;
const auto Ink = FCampMesh::Paint(0x102e33, 1.f);
const auto Green = FCampMesh::Paint(Binding, 1.f);
const auto Tick = FCampMesh::Paint(0x00614d, 1.f);
const auto Paper = FCampMesh::Paint(0xfff0d2, 1.f);
const auto Border = FCampMesh::Paint(0xd0bea1, 1.f);
const auto Gold = FCampMesh::Paint(FTopoBook::Gold, 1.f);
const auto Red = FCampMesh::Paint(0xb83019, 1.f);

struct FPrint : FBookPrint
{
	using FBookPrint::FBookPrint;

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
		if (Spread.Level == EClimbLevel::IndianCreek)
		{
			using Panel = IndianCreek::FTopoPlate;
			Panel{51, 228, 422, 352}.Draw(*this, Panel::EDetail::Cover);
		}
		else
		{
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
		}
		const int32 Count = ClimbRoutes::For(Spread.Level).Num();
		Text(51, 636, Count == 1 ? FString(TEXT("1 route")) : FString::Printf(TEXT("%d routes"), Count), 30, Paper, 187);
		Text(473, 636, FString::Printf(TEXT("%d complete"), FMath::CountBits(Spread.Completed)), 24, Gold, 215, 1.f);
	}

	void List(const FSpread& Spread)
	{
		const auto Routes = ClimbRoutes::For(Spread.Level);
		const bool bLesson = Spread.LessonRoute != INDEX_NONE;
		Text(25, 45, bLesson ? TEXT("Climbing 101") :
			Spread.bShelf || Spread.bReadOnly ? ClimbRoutes::CragName(Spread.Level) : TEXT("Choose a route"), 35, Ink, 330);
		Text(475, 45, FString::Printf(TEXT("%d / %d"), FMath::CountBits(Spread.Completed), Routes.Num()),
			23, Tick, 80, 1.f);
		Line({{365, 46}, {375, 56}, {392, 34}}, Tick, 6);
		const bool bSingle = Spread.Rows.Num() == 1;
		const float H = RowHeight(Spread.Rows.Num());
		if (bSingle && Spread.Level == EClimbLevel::Josemity)
		{
			Text(39, 151, TEXT("LOWER MERCED CANYON"), 21, Green, 422);
			Text(39, 199, TEXT("Single pitch   /   15 m"), 26, Ink, 422);
			Text(39, 509, TEXT("Wide flake to a stance."), 21, Ink, 422);
			Text(39, 547, TEXT("Hand jams narrow to fingers."), 21, Ink, 422);
			Text(39, 585, TEXT("Reach the jug and mantle."), 21, Ink, 422);
		}
		// Seven lines leave space for two lines of type per route. Keep
		// the difficulty tag beside the name so it cannot cover the grade.
		const bool bCompact = H < 90.f;
		for (int32 J = 0; J < Spread.Rows.Num(); ++J)
		{
			const auto& Row = Spread.Rows[J];
			const auto& Route = Routes[Row.Route];
			const bool bSelected = Spread.bHighlight && Spread.Selection == J;
			const bool bContinue = Row.Belay != INDEX_NONE;
			const bool bTicked = (Spread.Completed & (1u << Row.Route)) && !bContinue;
			const float Top = bSingle ? SingleTop : First + H * J;
			const float Bottom = bSingle ? SingleBottom : Top + H;
			const float Mid = (Top + Bottom) * .5f;
			const float Offset = FMath::Min(38.f, H * (bCompact ? .22f : .205f));
			Box(21, Top, 458, 2, Border);
			const bool bLocked = !Row.Lock.IsEmpty();
			if (bLocked) Box(21, Top + 2, 458, Bottom - Top - 2, FLinearColor(.52f,.52f,.52f));
			else if (bSelected) Box(21, Top + 2, 458, Bottom - Top - 2, Gold);
			else if (bLesson) Box(21, Top + 2, 9, Bottom - Top - 2, Red);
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
			else if (Route.Level == EClimbLevel::IndianCreek && Route.HasMiddleBelay())
				Detail = FString::Printf(TEXT("%s   •   %.0f + %.0f m"), Route.Grade, Route.FirstPitch() / 100.,
					(Route.Height() - Route.FirstPitch()) / 100.);
			else Detail = Route.Description();
			if (bLocked) Detail = Row.Lock;
			const FLinearColor Gray(.14f,.14f,.14f);
			const bool bTagged = !bContinue && (bLesson || Route.IsBeginner() || Route.IsExpert());
			const float Width = bContinue ? 365.f : Row.Result == FCareer::EResult::Go ? 259.f : 308.f;
			const float Gap = FMath::Min(48.f, H * .307f);
			const bool bThirdLine = bTagged && !bCompact;
			const float TitleWidth = Width - (bTagged && bCompact ? 90.f : 0.f);
			Text(97, Mid - (bThirdLine ? Gap : Offset), Title, bCompact ? 22 : H >= 130.f ? 32 : 25, bLocked ? Gray : Ink, TitleWidth);
			Text(97, Mid + (bThirdLine ? 0.f : Offset), Detail, bCompact ? 18 : H >= 130.f ? 24 : 20, bLocked ? Gray : Green, Width);
			if (bTagged)
			{
				const auto Color = bLocked ? Gray : Route.IsExpert() ? Red : Tick;
				if (bCompact)
					Text(97 + Width, Mid - Offset, Route.IsExpert() ? TEXT("Expert") : TEXT("Beginner"), 16, Color, 85, 1.f);
				else
				{
					Box(97, Mid + Gap - 10, 6, 20, Color);
					const FString Tag = bLesson ?
						FString(bLocked ? *Route.Description() : Spread.bHighlight && bSelected ?
							(Spread.Controls.bVR ? TEXT("Squeeze to start") : TEXT("Enter to start")) :
							(Spread.Controls.bVR ? TEXT("Point here") : TEXT("Choose this route"))) :
						Route.Level == EClimbLevel::Greggered ?
						FString::Printf(TEXT("Beginner   •   %.0f m"), Route.Height() / 100.) :
						FString(Route.IsExpert() ? TEXT("Expert Climb") : TEXT("Beginner Climb"));
					Text(110, Mid + Gap, Tag, 19, Color, Width - 13);
				}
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
		Box(21, bSingle ? SingleBottom : End, 458, 2, Border);
		const TCHAR* Hint = bLesson && Spread.Controls.bVR ? TEXT("Point at the name, then squeeze grip or trigger") :
			Spread.bReadOnly ? TEXT("Choose a route at the base with free hands") :
			!Spread.Controls.bVR ? TEXT("Up / Down     Enter to select     Esc to close") :
			TEXT("Point and squeeze the grip or trigger");
		Text(250, 660, Spread.bShelf ? TEXT("Select a route to go to its start") : Hint, 21, Ink, 457, .5f);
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
		const bool bCreek = Route.Level == EClimbLevel::IndianCreek;
		constexpr IndianCreek::FTopoPlate CreekPlate{24, 98, 452, 392};
		auto Along = [&](double Y) { return bCreek ? CreekPlate.At(Y, 0).X : 77.f + float(Scale * (Y - Min)); };
		// Look obliquely across the Main Wall, with the right-hand
		// terrace above the meadow. Project the rock and lines together.
		const bool bMainWall = Route.Level == EClimbLevel::Hallinden;
		const bool bHaller = Route.Level == EClimbLevel::Haller;
		auto Up = [&](double Y, double Z)
		{
			if (bCreek) return CreekPlate.At(Y, Z).Y;
			const float Perspective = bMainWall ? .083f * (Along(Y) - 24.f) : 0.f;
			return 490.f - Perspective - float(337. * Z / Height);
		};
		if (bCreek) CreekPlate.Draw(*this, IndianCreek::FTopoPlate::EDetail::Rock);
		else
		{
			Box(24, 98, 452, 392, FCampMesh::Paint(0x91c8cf, 1.f));
			++Layer;
			Box(bMainWall ? 76 : 365, 120, 72, 72, Gold, true);
			++Layer;
			const auto Granite = FCampMesh::Paint(bHaller ? 0xc49983 : Route.Level == EClimbLevel::Greggered ? 0xb9b8b0 : 0xc3ac91, 1.f);
			for (int32 X = 24; X < 476; X += 2)
			{
				const double Y = Min + (X - 77.) / Scale;
				const float Top = FMath::Clamp(Up(Y, AClimbingCrag::Skyline(Y, Route.Level)), 99.f, 489.f);
				const float Facet = FMath::PerlinNoise1D(.058f * X);
				const float Grain = FMath::PerlinNoise1D(.223f * X);
				const float Light = 1.f + .33f * Facet + .17f * Grain;
				Box(X, Top, 2.3f, 490.f - Top, FLinearColor(Granite.R * Light, Granite.G * Light, Granite.B * Light));
				if (bMainWall || bHaller)
				{
					const double Foot = bHaller ? Haller::Foot(Y) : Hallinden::Foot(Y);
					const float Toe = FMath::Clamp(Up(Y, Foot) + 6.f + 16.f * Facet + 9.f * Grain, Top, 490.f);
					const auto Meadow = FCampMesh::Paint(0x779369, 1.f);
					Box(X, Toe, 2.3f, 490.f - Toe, Meadow * (.95f + .27f * Facet + .17f * Grain));
				}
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
			const double Z = Route.SectionHeight(I);
			const double Y = Route.Point(Z).Y;
			const float H = Up(Y, Z + Route.Crack().BaseZ);
			if (Route.HasMiddleBelay() && Z == Route.FirstPitch())
			{
				Box(Along(Y) - 12, H - 12, 24, 24, Paper, true);
				Box(Along(Y) - 7, H - 7, 14, 14, Red, true);
				// Keep the tower labels outside the neighboring splitters.
				if (bCreek)
				{
					const float X = Along(Y) < 250.f ? 49.f : 451.f;
					Box(X - 25, H - 15, 50, 30, Paper);
					Text(X, H, FString::Printf(TEXT("%.0fm"), Z / 100.), 17, Ink, 46, .5f);
				}
				else
				{
					const bool bRight = Along(Y) < 120.f;
					Text(Along(Y) + (bRight ? 18 : -18), H, FString::Printf(TEXT("%.0f m"), Z / 100.), 21, Ink, 81, bRight ? 0.f : 1.f);
				}
			}
			else Box(Along(Y) - 8.f, H - 2.f, 16.f, 4.f, Paper);
		}
		// The starts run left to right. Reserve at least the diameter of
		// a number plus a gutter even where two starts share a ledge.
		const float Spacing = 356.f / FMath::Max(1, Routes.Num() - 1);
		const float Range = FMath::Max(0.f, (Spacing - 54.f) * .5f);
		for (int32 I = 0; I < Routes.Num(); ++I)
		{
			const float Start = Along(Routes[I].Point(0.).Y);
			const float Centre = 72.f + I * Spacing;
			const float Badge = FMath::Clamp(Start, Centre - Range, Centre + Range);
			const float Base = Up(Routes[I].Point(0.).Y, Routes[I].Crack().BaseZ);
			Line({{Start, Base - 1.f}, {Badge, 520.f}}, I == Selected ? Red : Ink, 4);
			if (bMainWall || bHaller) Box(Start - 7, Base - 7, 14, 14, I == Selected ? Red : Ink, true);
			Number(Badge, 525.f, I, I == Selected);
		}
		const double Offset = Route.Point(0.).Y / 100.;
		const FString Start = FMath::Abs(Offset) < .5 ? FString(TEXT("Centre start")) :
			FString::Printf(TEXT("Start %.1f m %s of centre"), FMath::Abs(Offset), Offset < 0. ? TEXT("left") : TEXT("right"));
		const int32 Draws = Route.FixedDraws();
		const FString Rack = Draws ? Start + FString::Printf(TEXT("   /   %d fixed draw%s"), Draws,
			Draws > 1 ? TEXT("s") : TEXT("")) : Start;
		if (bCreek)
		{
			// The Wingate walls are parallel behind the lip. Use the same
			// aperture survey as the placement solver when planning the rack.
			double Narrow = UE_DOUBLE_BIG_NUMBER, Wide = 0.;
			const auto& Crack = Route.Crack();
			for (const auto& Station : Crack.Path)
			{
				const double Z = Crack.BaseZ + Station.Z;
				const auto Banks = Crack.Section(Crack.MouthX(Z) + 5., Z);
				Narrow = FMath::Min(Narrow, Banks.Y - Banks.X);
				Wide = FMath::Max(Wide, Banks.Y - Banks.X);
			}
			Text(250, 567, Rack, 21, Ink, 448, .5f);
			Text(250, 600, FString::Printf(TEXT("Crack width   %.0f–%.0f mm"), 10. * Narrow, 10. * Wide), 21, Green, 448, .5f);
			return;
		}
		Text(250, 585, Rack, 25, Ink, 448, .5f);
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
		const double Metres = Route.Length() / 100.;
		Text(475, 46, !FMath::IsNearlyEqual(Metres, FMath::RoundToDouble(Metres), .05) ? FString::Printf(TEXT("%.1f m"), Metres) :
			FString::Printf(TEXT("%.0f m"), Metres), 25, Green, 112, 1.f);
		Box(24, 82, 452, 4, Green);
		if (Route.Level == EClimbLevel::Josemity)
		{
			const auto Trace = Josemity::Profile(371, 566, .46f);
			const auto Granite = FCampMesh::Paint(0xc3b29a, 1.f);
			Box(367, 141, 98, 458, Granite);
			Box(102, 141, 268, 48, Granite);
			Box(190, 566, 189, 33, Granite);
			++Layer;
			Line(Trace, Ink, 13);
			Line(Trace, Red, 7);
			Text(107, 118, TEXT("Mantle"), 20, Green, 200);
			Text(213, 163, TEXT("6 m roof"), 20, Ink, 220);
			++Layer;
			for (int32 I = 1; I < Route.SectionCount(); ++I)
			{
				const FVector P = Route.Point(Route.SectionHeight(I));
				Box(360 + .46f * P.X, 555 - .46f * P.Z, 22, 22, Paper, true);
				Box(364 + .46f * P.X, 559 - .46f * P.Z, 14, 14, Ink, true);
			}
			Line({{111,195},{90,233},{64,233}}, Ink, 2);
			Text(45, 261, TEXT("Lip jug"), 21, Ink, 182);
			Text(308, 315, TEXT("Stance"), 21, Ink, 212, 1.f);
			Line({{267,290},{319,277},{345,277}}, Ink, 2);
			Text(281, 430, TEXT("Flake"), 21, Ink, 200, 1.f);
			Line({{291,430},{343,450}}, Ink, 2);
			Text(207, 581, TEXT("Start ledge"), 18, Ink, 169);
			Number(377, 565, Row.Route, true);
		}
		else if (bYosemite) BigWall(Route, Row.Belay);
		else SmallCrag(Routes, Row.Route, Spread);
		Box(24, End, 452, 2, Border);
		const FString Rule = Spread.LessonRoute != INDEX_NONE ?
			FString::Printf(TEXT("Choose %s on the right"), Routes[Spread.LessonRoute].Name) :
			bYosemite ? FString(TEXT("Clip both draws at each belay")) :
			Route.HasMiddleBelay() ? FString::Printf(TEXT("Clip both draws on the ledge at %.0f m"), Route.FirstPitch() / 100.) :
			FString::Printf(TEXT("Climb all %d sections to the rim"), Route.SectionCount());
		Text(250, 660, Spread.LessonRoute != INDEX_NONE || Row.Lock.IsEmpty() ? Rule : Row.Lock, 22, Ink, 454, .5f);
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

FTransform FRouteBook::OnStand(const FTransform& Mat)
{
	// The player approaches the original slab from the left. At the wall
	// they turn around and approach the other end of the mat first.
	const double Yaw = Mat.Equals(Protection::FGearMat::Approach) ? 47. : -36.;
	return FTransform(FRotator(-19., Yaw, 0.), FVector(-30., -85., 39.), FVector(1.45)) * Mat;
}

void FRouteBook::SetStand(const FTransform& Mat)
{
	Book.Home = OnStand(Mat);
	if (Stand.Mesh.IsValid())
	{
		if (!Stand.Mesh->GetNumSections() || !Mat.Equals(Stand.Mesh->GetComponentTransform()))
			BuildStand(Mat);
		Stand.Mesh->SetWorldTransform(Mat);
	}
	if (!IsOpen()) Book.Rest(!Spread.Rows.IsEmpty());
}

const TCHAR* FRouteBook::ApproachHint() const
{
	if (!Spread.Controls.bVR) return TEXT("G   Choose route");
	if (Spread.Controls.bTrackpad) return TEXT("Click right pad   Choose route");
	if (Spread.Controls.bClickToSelect) return TEXT("Click right stick   Choose route");
	return TEXT("B   Open topo");
}

void FRouteBook::Initialize(AActor* Owner, UMaterialInterface* Surface, UMaterialInterface* Print)
{
	Book.Bind(Owner, Surface, OnStand(), RouteGuide::Binding);
	// The mesh already follows the ledge effect. Its printed face is a
	// separate world widget and must deform with the rest of the binding.
	Book.Title->SetMaterial(0, Print);
	Stand.Initialize(Owner, Surface);
	Hide();
}

void FRouteBook::BuildStand(const FTransform& Mat)
{
	// A folding metal rest on the bare end of the rack boulder. Its base
	// sits outside the mat, inside the existing walking obstruction.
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
		const double Z = Protection::FGearMat::StoneZ(Mat, Foot.X, Foot.Y);
		const FVector Pad(Foot.X, Foot.Y, Z);
		Rack.Rod(Pad, Foot, .98, Metal);
		Rack.Rod(Pad - FVector::UpVector, Pad + FVector::UpVector, 2.1, Metal);
		const FVector Joint = Rest.TransformPosition({3.6, Side * 8., -6.});
		Rack.Rod(Foot, Joint, .88, Metal);
		Rack.Rod(Joint, Rest.TransformPosition({2.8, Side * 8., -17.9}), .83, Metal);
		Rack.Rod(Foot, Foot + FVector(0., 0., 1.8), 1.24, Brass);
		Rack.Rod(Rest.TransformPosition({-2.85, Side * 9., -18.}),
			Rest.TransformPosition({-2.85, Side * 9., -15.}), .59, Brass);
	}
	Rack.Upload(*Stand.Mesh.Get());
}

void FRouteBook::WaitForRelease()
{
	bAccepting = true;
	Hands[0] = Hands[1] = {};
	Hover[0] = Hover[1] = INDEX_NONE;
}

void FRouteBook::Hide()
{
	Spread.Rows.Reset();
	bResume = false;
	WaitForRelease();
	Book.Rest(false);
	if (Stand.Mesh.IsValid()) Stand.Mesh->SetVisibility(false);
}

void FRouteBook::Show(EClimbLevel Level, int32 ActiveRoute, uint32 CompletedMask, bool bVR,
	int32 NoseBelay, int32 FreeBelay, const FCareer* Career, const FTransform& Mat)
{
	Hide();
	const auto Routes = ClimbRoutes::For(Level);
	if (Routes.IsEmpty()) return;
	Spread.Level = Level;
	Spread.LessonRoute = Level == EClimbLevel::BirchTutorial ? ActiveRoute : INDEX_NONE;
	Spread.Controls = FClimbControls::Detect(bVR);
	Spread.Completed = CompletedMask & ((1u << Routes.Num()) - 1);
	if (!Routes.IsValidIndex(ActiveRoute))
		ActiveRoute = IsElCap(Level) ? int32(Level == EClimbLevel::Freerider) : Routes.Num() / 2;
	for (int32 I = 0; I < Routes.Num(); ++I)
	{
		if (I == ActiveRoute) InitialRow = Spread.Rows.Num();
		Spread.Rows.Add({I});
		if (Spread.LessonRoute != INDEX_NONE && I != ActiveRoute)
			Spread.Rows.Last().Lock = I < ActiveRoute ? TEXT("Completed") : TEXT("Later in the lesson");
		else if (Career && Career->bActive && Level != EClimbLevel::BirchTutorial)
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
		Book.PrintCover(SNew(RouteGuide::SRoutePage, Spread, RouteGuide::ELeaf::Cover));
	}
	SetStand(Mat);
}

void FRouteBook::PrintSpread()
{
	if (!Book.Topo.IsValid()) return;
	FTopoBook::Print(*Book.Notes, SNew(RouteGuide::SRoutePage, Spread, RouteGuide::ELeaf::Map));
	FTopoBook::Print(*Book.Topo, SNew(RouteGuide::SRoutePage, Spread, RouteGuide::ELeaf::List));
}

int32 FRouteBook::RowAt(const FVector2D& Page, int32 Count, int32 Last)
{
	const double Y = Page.Y;
	if (Count <= 0 || Page.X < 21. || Page.X >= 479. ||
		Y < RouteGuide::First || Y >= RouteGuide::End) return INDEX_NONE;
	if (Count == 1) return Y >= RouteGuide::SingleTop && Y < RouteGuide::SingleBottom ? 0 : INDEX_NONE;
	const double H = RouteGuide::RowHeight(Count);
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
	const bool bAtStand = NearStand(Eye);
	for (int32 I : {0, 1}) Hands[I].Read(Input[I], Motion.Origin, I == 0);
	Book.Aim(Hands, Eye, Dt);
	const bool bCanRead = Book.IsReady();
	bool bReach = false, bPickUp = false, bClose = false, bCloseClick = false;
	int32 Focus = INDEX_NONE, Click = INDEX_NONE;
	for (int32 I : {0, 1})
	{
		const auto& Hand = Hands[I];
		if (Hand.bTracked && bReady && Book.InReach(Hand.Palm))
		{
			bReach = true;
			bPickUp |= Hand.Clicked();
		}
		bClose |= Hand.bOnClose;
		bCloseClick |= Hand.bOnClose && Hand.Clicked();
		const int32 Last = Hover[I];
		Hover[I] = Hand.Page ? RowAt(*Hand.Page, Spread.Rows.Num(), Last) : INDEX_NONE;
		if (Hover[I] == INDEX_NONE) continue;
		// Moving to another row takes focus. A resting hand must not undo
		// a keyboard selection on the following frame.
		if (Hover[I] != Last) Focus = Hover[I];
		if (Hand.Clicked()) Click = Hover[I];
	}
	int32 Result = INDEX_NONE;
	if (!IsOpen())
	{
		Book.HighlightCover(bReach);
		Stand.Highlight(bReach ? FLinearColor(.32f, .22f, .06f, .14f) : FLinearColor::Transparent);
		// B and desktop G can bring the topo to a climber on the wall.
		// Looking at a line from a hold or belay must never restart the pitch.
		if (bBack || Motion.IsFalling() || Motion.IsMantling() ||
			!(bShortcut || (bReady && (bPickUp || bFresh)))) return INDEX_NONE;
		Spread.bReadOnly = !bReady;
		Stand.Highlight(FLinearColor::Transparent);
		bResume = false;
		Spread.Selection = InitialRow;
		bPointerFocus = bPickUp || Spread.Controls.bVR;
		Spread.bHighlight = !bPointerFocus;
		const bool bVR = Spread.Controls.bVR;
		const FRotator Yaw(0., Look.Rotator().Yaw, 0.);
		const FVector Offset = bVR ? FVector(49., 12., -14.) : FVector(43., 13., -7.5);
		const FTransform Reading(FRotator(bVR ? -16. : -10., Yaw.Yaw + 13.5, 0.),
			Eye + Yaw.RotateVector(Offset), FVector(bVR ? 1.45 : 1.6));
		FTransform LiftFrom = Book.Home;
		// Calling up the guide at a distant start should not fly the book
		// through the reader's head. Bring it up from below their field of view.
		if (bShortcut || !bAtStand || ((Book.Home.GetLocation() - Eye) | Yaw.Vector()) < 12.)
			LiftFrom = FTransform(FRotator(-50., Yaw.Yaw, 0.), Eye + Yaw.RotateVector({28., 0., -69.}), FVector(1.45));
		Book.Lift(Reading, Eye, LiftFrom);
		if (Book.Topo.IsValid())
		{
			// A restart can put the reader closer to the wall than the length
			// of their arm. The pause menu's material stays visible through rock.
			bOverlay = !bAtStand || Eye.X > -115. || !LiftFrom.Equals(Book.Home);
			auto* Material = bOverlay ? LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_ClimbMenu")) :
				Book.Title->GetMaterial(0);
			for (auto* Panel : {Book.Notes.Get(), Book.Topo.Get(), Book.CloseButton.Get()})
				if ((Panel->OverrideMaterials.IsEmpty() ? nullptr : Panel->OverrideMaterials[0].Get()) != Material)
					Panel->SetMaterial(0, Material);
			PrintSpread();
		}
	}
	else if (bBack || bShortcut || bCloseClick || (bClose && bFresh)) Book.bReading = false;
	else if (bCanRead)
	{
		const int32 Last = Spread.Selection;
		const bool bHighlighted = Spread.bHighlight;
		if (FMath::Abs(Axis) < .3f) bCentered = true;
		const bool bStep = bCentered && FMath::Abs(Axis) > .6f;
		if (Click != INDEX_NONE || (Focus != INDEX_NONE && !bStep))
		{
			Spread.Selection = Click != INDEX_NONE ? Click : Focus;
			bPointerFocus = true;
		}
		else if (bStep)
		{
			const int32 Count = Spread.Rows.Num();
			Spread.Selection = (Last + Count + (Axis > 0.f ? -1 : 1)) % Count;
			bCentered = false;
			bPointerFocus = false;
		}
		else if (bPointerFocus && Hover[0] != Last && Hover[1] != Last)
		{
			if (Hover[0] != INDEX_NONE) Spread.Selection = Hover[0];
			else if (Hover[1] != INDEX_NONE) Spread.Selection = Hover[1];
		}
		Book.HighlightClose(bClose && Click == INDEX_NONE);
		Spread.bHighlight = (!bClose || Click != INDEX_NONE) &&
			(!bPointerFocus || Hover[0] != INDEX_NONE || Hover[1] != INDEX_NONE);
		if (Last != Spread.Selection || bHighlighted != Spread.bHighlight) PrintSpread();
		if (bReady && !Spread.bReadOnly && (Click != INDEX_NONE || (bFresh && !bStep && Spread.bHighlight)))
		{
			const auto& Row = Spread.Rows[Spread.Selection];
			if (!Row.Lock.IsEmpty()) return INDEX_NONE;
			Result = Row.Route;
			bResume = Row.Belay != INDEX_NONE;
			Book.bReading = false;
		}
	}
	if (!bCanRead) bCentered = FMath::Abs(Axis) < .3f;
	if (!Book.bReading)
		for (auto& Hand : Hands) Hand.bPointing = false;
	Book.Animate(Dt);
	return Result;
}

namespace RouteGuide
{
struct FProduct
{
	FString Name, Detail, Action;
	int32 Tile = INDEX_NONE;
	bool bEnabled = false;
};

struct FIllustrations
{
	TWeakObjectPtr<UTexture2D> Photos;
	FProduct Items[CatalogPage::Rows];
	FString Heading, Account;
	int32 Highlight = INDEX_NONE;
	int32 Preview = 0;
	bool bCanReturn = false, bReturning = false;
};

class SCatalogPage : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SCatalogPage) {}
	SLATE_END_ARGS()
	FIllustrations Spread;
	ELeaf Side = ELeaf::Cover;

	void Construct(const FArguments&, const FIllustrations& State, ELeaf Leaf)
	{
		Spread = State;
		Side = Leaf;
	}
	virtual FVector2D ComputeDesiredSize(float) const override { return {500.,700.}; }
	virtual int32 OnPaint(const FPaintArgs&, const FGeometry& Geo, const FSlateRect&,
		FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle&, bool) const override
	{
		FPrint P{Geo, Out, Layer};
		const auto Photo = [&](int32 Tile, float X, float Y, float Size)
		{
			if (!Spread.Photos.IsValid() || Tile == INDEX_NONE) return;
			constexpr float Step = (2048 / 5) / 2048.f;
			const FVector2f Start(Tile%5 * Step, Tile/5 * Step);
			FSlateBrush Image;
			Image.SetResourceObject(Spread.Photos.Get());
			Image.DrawAs = ESlateBrushDrawType::Image;
			Image.SetUVRegion(FBox2f(Start, Start + FVector2f(Step, Step)));
			FSlateDrawElement::MakeBox(Out, ++P.Layer, Geo.ToPaintGeometry(FVector2f(Size, Size),
				FSlateLayoutTransform(FVector2f(X,Y))), &Image, ESlateDrawEffect::None, FLinearColor::White);
		};
		P.Box(0,0,500,700,Paper);
		++P.Layer;
		if (Side == ELeaf::Cover)
		{
			P.Box(0,0,500,175,Green);
			P.Box(0,610,500,90,Green);
			P.Box(0,175,500,9,Gold);
			P.Box(0,0,20,700,Ink);
			++P.Layer;
			P.Text(255,87,TEXT("Gear catalog"),56,Paper,435,.5f);
			Photo(0,6,205,345);
			Photo(1,151,280,324);
			Photo(18,282,181,160);
			return P.Layer;
		}
		P.Box(0,0,500,90,Green);
		++P.Layer;
		if (Side == ELeaf::Map)
		{
			P.Text(250,45,Spread.Account,31,Paper,450,.5f);
			const auto& Product = Spread.Items[Spread.Preview];
			Photo(Product.Tile,54,94,392);
			P.Box(35,490,430,3,Border);
			P.Text(250,531,Product.Name,34,Ink,445,.5f);
			P.Text(250,586,Product.Detail,23,Ink,450,.5f);
			P.Text(250,647,Product.Action,29,Product.bEnabled ? RouteGuide::Tick : Ink,450,.5f);
			return P.Layer;
		}
		const auto Button = [&](int32 Index, const TCHAR* Label, float X, float Y, float W)
		{
			const bool bFocus = Spread.Highlight==Index;
			P.Box(X+5,Y+10,W-10,70,bFocus ? Gold : Paper,true);
			++P.Layer;
			P.Text(X+W*.5f,Y+45,Label,25,Ink,W-32,.5f);
		};
		P.Text(23,45,Spread.Heading,30,Paper,Spread.bCanReturn ? 270 : 449);
		if (Spread.bCanReturn)
			Button(CatalogPage::Toggle, Spread.bReturning ? TEXT("Shop") : TEXT("Returns"),306,0,186);
		for (int32 I=0; I<CatalogPage::Rows; ++I)
		{
			const auto& Item = Spread.Items[I];
			if (Item.Tile==INDEX_NONE) continue;
			const float Y=CatalogPage::Start + I*CatalogPage::Height;
			if (I==Spread.Highlight) P.Box(5,Y,490,CatalogPage::Height,Gold);
			P.Box(18,Y+83,464,2,Border);
			Photo(Item.Tile,10,Y+1,82);
			P.Text(99,Y+41,Item.Name,23,Ink,215);
			P.Text(480,Y+41,Item.Action,22,Item.bEnabled ? RouteGuide::Tick : Ink,158,1.f);
		}
		P.Box(0,CatalogPage::Footer,500,100,Green);
		++P.Layer;
		Button(CatalogPage::Prev,TEXT("< Prev"),5,605,245);
		Button(CatalogPage::Next,TEXT("Next >"),250,605,245);
		return P.Layer;
	}
};
}

void FVanMenu::PrintCatalog()
{
	if (!Catalog.Title.IsValid()) return;
	using SPage = RouteGuide::SCatalogPage;
	using ELeaf = RouteGuide::ELeaf;
	RouteGuide::FIllustrations Spread;
	Spread.Photos = GearPrints;
	if (!Catalog.bReading)
	{
		Catalog.PrintCover(SNew(SPage, Spread, ELeaf::Cover));
		return;
	}
	const auto& C = Career;
	Spread.Highlight = Focus;
	Spread.bCanReturn = C.bActive && Page>0;
	Spread.bReturning = Spread.bCanReturn && bReturns;
	const TCHAR* Section = Page==0 ? TEXT("Upgrades") : Page<CatalogPage::CamPage ? TEXT("Nuts") : TEXT("Cams");
	Spread.Heading = FString::Printf(TEXT("%s   %d / %d"), Section, Page+1, CatalogPage::Count());
	Spread.Account = !C.bActive ? TEXT("Sandbox") : C.bDirty ? TEXT("Save failed") :
		FString::Printf(TEXT("%s    $%d"), Spread.bReturning ? TEXT("Returns") : TEXT("Balance"), C.Cash);
	for (int32 I=0; I<CatalogPage::Rows; ++I)
	{
		const int32 Item = CatalogPage::Item(Page,I);
		if (Item == INDEX_NONE) continue;
		if (Focus==I) Spread.Preview=I;
		auto& Row = Spread.Items[I];
		if (Item < 4)
		{
			Row.Tile=0;
			Row.Name=FString::Printf(TEXT("%d m rope"), FCareer::Ropes[Item+1]);
			Row.Detail=FString::Printf(TEXT("Current rope   %d m"), C.Length());
		}
		else if (Item < 6)
		{
			Row.Tile=1;
			Row.Name=FString::Printf(TEXT("Harness   %d / side"), 9 + 4*(Item-4));
			Row.Detail=FString::Printf(TEXT("Current harness   %d per side"), C.Limit());
		}
		else
		{
			const int32 J = Item-6;
			Row.Tile = J+2;
			const auto& Size = Protection::Catalogue()[J];
			Row.Name=FString::Printf(TEXT("%s   %.1f mm"), Size.bCam ? TEXT("Cam") : TEXT("Nut"), Size.Width*10.);
			Row.Detail=C.bActive ? FString::Printf(TEXT("Owned   %d"), C.Owned[J]) : FString(TEXT("Unlimited"));
		}
		if (!C.bActive) Row.Action=TEXT("Included");
		else if (Spread.bReturning)
		{
			const int32 Refund = C.Refund(Item-6, Standard);
			Row.bEnabled = Refund > 0;
			Row.Action = Row.bEnabled ? FString::Printf(TEXT("Return $%d"), Refund) :
				C.Owned[Item-6] > int32(Item-6<Protection::NutCount) ? FString(TEXT("Unrack first")) : FString(TEXT("None"));
		}
		else
		{
			const int32 Price = C.Price(Item);
			Row.bEnabled = Price>0 && Price<=C.Cash;
			Row.Action = !Price ? FString(TEXT("Owned")) :
				FString::Printf(TEXT("%s $%d"), Row.bEnabled ? TEXT("Buy") : TEXT("Need"), Price);
		}
	}
	FTopoBook::Print(*Catalog.Notes, SNew(SPage, Spread, ELeaf::Map));
	FTopoBook::Print(*Catalog.Topo, SNew(SPage, Spread, ELeaf::List));
}

void FVanMenu::RefreshGuides()
{
	for (auto& Book : Books) PrintGuide(Book, INDEX_NONE);
}

void FVanMenu::PrintGuide(FTopoBook& Book, int32 Highlight)
{
	Book.HighlightedRoute = Highlight;
	if (!Book.Notes.IsValid()) return;
	FRouteBook::FSpread State;
	State.Level = Destinations[Book.PageIndex].Level;
	State.Selection = Highlight;
	State.bShelf = true;
	if (!Career.bActive) State.Completed = SandboxTicks[Book.PageIndex];
	for (const auto& R : ClimbRoutes::For(State.Level))
	{
		const int32 I = State.Rows.Num();
		const auto Result = Career.bActive ? Career.Best[R.Id] : FCareer::EResult::None;
		State.Rows.Add({I, INDEX_NONE, Career.Lock(R), Result});
		if (Result != FCareer::EResult::None) State.Completed |= 1u << I;
	}
	FTopoBook::Print(*Book.Notes, SNew(RouteGuide::SRoutePage, State, RouteGuide::ELeaf::List));
}
