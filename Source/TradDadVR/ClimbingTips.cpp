#include "VanMenu.h"
#include "BookArt.h"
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
const auto Rope = FCampMesh::Paint(0xe05018, 1.f);
const auto Stone = FCampMesh::Paint(0xb69c81, 1.f);
const auto Shade = FCampMesh::Paint(0x826b5c, 1.f);
const auto Light = FCampMesh::Paint(0xe5ca9e, 1.f);
const auto Sky = FCampMesh::Paint(0x99cad0, 1.f);
const auto Jacket = FCampMesh::Paint(0x009584, 1.f);
const auto Denim = FCampMesh::Paint(0x304966, 1.f);
const auto Skin = FCampMesh::Paint(0xe8945c, 1.f);
const auto SkinShadow = FCampMesh::Paint(0x883d24, 1.f);
const auto Steel = FCampMesh::Paint(0xacc7c7, 1.f);
constexpr float Margin = 32, ButtonTop = 574, ButtonWidth = 207, ButtonHeight = 94;

struct FTip
{
	const TCHAR* Title;
	const TCHAR* Example[2];
	const TCHAR* Text[8];
};

constexpr FTip Spreads[] = {
	{TEXT("Fear on lead"), {TEXT("Near the clip"), TEXT("Far above it")},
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

// The same side view and scale on both halves of the runout comparison.
// All body and wall coordinates are centimetres from the harness tie-in.
constexpr float LeadScale = 1.2f;
constexpr float NearCm = 60.f, HighCm = 300.f;
enum class EPose { Lead, Rest, Hang };

struct FPlate : FBookArt
{
	using FBookArt::FBookArt;

	void Hills(float Left, float Right, float Top, float Bottom)
	{
		const float W = Right - Left;
		const float H = Bottom - Top;
		const float Horizon = Bottom - H * .27f;
		const auto Mist = FCampMesh::Paint(0x71a1a0, 1.f);
		const auto Ridge = FCampMesh::Paint(0x446e6c, 1.f);
		Shape(Sky, {{Left,Top},{Right,Top},{Right,Bottom},{Left,Bottom}});
		Oval(Gold, {Left + 33, Top + 34}, 19, 19);
		Shape(Mist, {{Left,Horizon},{Left+W*.15f,Horizon-16},{Left+W*.24f,Horizon-10},
			{Left+W*.37f,Horizon+4},{Left+W*.6f,Horizon-25},{Right,Horizon},{Right,Bottom},{Left,Bottom}});
		Shape(Ridge, {{Left,Horizon+9},{Left+W*.23f,Horizon+27},{Left+W*.4f,Horizon+26},
			{Left+W*.7f,Horizon-1},{Right,Horizon},{Right,Bottom},{Left,Bottom}});
		// The dark foreground pines echo the crag covers.
		for (int32 I = 0; I < 6; ++I)
		{
			const float X = Left + 10 + 16 * I;
			const float Height = 33.f - I * 2.f - (I % 2) * 8.f;
			Shape(Ink, {{X-10,Bottom},{X-5,Bottom-Height*.35f},{X-8,Bottom-Height*.31f},
				{X,Bottom-Height},{X+7,Bottom-Height*.31f},{X+4,Bottom-Height*.35f},{X+12,Bottom}});
		}
	}

	// Irregular weathered banks. Keep the lips exactly under the fingers and shoes.
	void Cliff(EPose Pose, float Right, float Top, float Bottom)
	{
		const bool bTall = Bottom > 200;
		const bool bHang = Pose == EPose::Hang;
		TArray<FVector2f> Edge;
		if (bHang)
		{
			Edge = {{10,Top},{15,-123},{28,-119},{39,-109},{53,-108},{64,-101},
				{73,-84},{94,-70},{102,-38},{99,-10},{108,8},{105,13},{89,20},{88,39},{99,72},{95,Bottom}};
		}
		else
		{
			Edge = {{55,Top},{51,-108},{38,-108},{36,-104},{38,-100},{50,-97},
				{48,-85},{39,-81},{38,-76},{46,-73},{47,-62},{37,-59},{36,-55},
				{44,-51},{45,-41},{39,-24},{43,-5},{40,6},{45,20},{39,29},
				{27,32},{25,36},{34,40},{36,57},{41,67},{35,78}};
			if (Pose == EPose::Rest)
				Edge.Append({{26,89},{3,94},{-46,94},{-51,98},{-46,109},{-25,Bottom}});
			else
				Edge.Append({{30,85},{-2,89},{-4,94},{12,99},{31,98},{38,109}});
			if (bTall)
				Edge.Append({{42,121},{31,172},{37,185},{30,197},{33,218},{44,231},
					{41,249},{32,266},{34,287},{41,297},{35,318}});
			Edge.Add({bTall ? 27.f : 39.f, Bottom});
		}
		const int32 N = Edge.Num();
		Edge.Append({{Right,Bottom},{Right,Top}});
		Shape(Stone, Edge);
		// A strip of sunlight on the rounded outside edge, broken by the shadows under the flakes.
		Edge.SetNum(N);
		for (int32 I = N-1; I >= 0; --I) Edge.Add(Edge[I] + FVector2f(8 + (I*7)%11, 0));
		Shape(Light, Edge);
		if (bHang)
		{
			Shape(Shade, {{15,-123},{35,-123},{70,-113},{105,-81},{142,-71},{98,-60},
				{94,-70},{73,-84},{64,-101},{53,-108},{39,-109},{28,-119}});
			Shape(Shade, {{114,41},{151,-18},{Right,-39},{Right,-30},{154,-13}});
			Shape(Light, {{Right,13},{Right,Bottom},{166,Bottom},{191,68}});
			return;
		}
		Shape(Shade, {{37,-103},{61,-99},{76,-108},{59,-90},{49,-82},{50,-97}});
		Shape(Shade, {{37,-55},{59,-54},{80,-69},{57,-43},{54,-18},{49,-32},{45,-41},{44,-51}});
		Shape(Shade, {{25,36},{51,36},{69,24},{56,39},{41,42},{36,57},{34,40}});
		Shape(Shade, {{74,Top},{85,Top},{75,-80},{81,-36},{68,-6},{76,-38},{68,-77}});
		Shape(Shade, {{86,51},{65,74},{54,Bottom},{68,Bottom},{63,86}});
		if (bTall)
		{
			Shape(Shade, {{-4,94},{35,91},{48,85},{37,98},{12,99}});
			Shape(Shade, {{58,106},{39,176},{49,190},{50,204},{31,197},{37,185},{31,172}});
			Shape(Light, {{Right,107},{70,168},{78,207},{70,263},{Right,221}});
			Shape(Shade, {{43,230},{56,244},{37,272},{32,266},{41,249}});
			Shape(Shade, {{47,Bottom},{77,277},{Right,253},{Right,259},{82,279},{72,Bottom}});
		}
		else
		{
			Shape(Shade, {{Right,Top},{Right,Top+32},{119,-21},{103,18},{104,-16}});
			Shape(Light, {{Right,-35},{Right,3},{145,22},{101,84},{117,45}});
			if (Pose == EPose::Rest)
			{
				Shape(Shade, {{-51,98},{2,101},{42,95},{21,Bottom},{-25,Bottom},{-46,109}});
				Brush(Green, {{-43,94,3},{4,94,3},{27,90,2}});
			}
		}
	}

	void Head(float X, float Y)
	{
		// Profile under a vented yellow helmet. The chin strap and brim
		// stay dark enough to separate the face from the rock.
		Oval(Ink, {X-3,Y+1}, 13, 16);
		Oval(Skin, {X+2,Y}, 11, 13);
		Shape(Skin, {{X+10,Y-6},{X+17,Y+1},{X+12,Y+3},{X+11,Y+9},{X+3,Y+11}});
		Shape(Ink, {{X-3,Y+2},{X+5,Y+8},{X+13,Y+5},{X+11,Y+13},{X+3,Y+16},{X-7,Y+10}});
		Oval(Ink, {X+8,Y-2}, 1.6f, 1.9f);
		Oval(Skin, {X-5,Y+2}, 3, 4);
		Oval(Gold, {X-2,Y-9}, 16, 11);
		Brush(Gold, {{X-15,Y-2,3},{X+16,Y-8,2}});
		Brush(Ink, {{X-15,Y+1,1.8f},{X+16,Y-5,1.8f}});
		Brush(Ink, {{X-11,Y-8,1.6f},{X-8,Y-10,1.6f}});
		Brush(Ink, {{X-4,Y-10,1.6f},{X-1,Y-12,1.6f}});
	}

	void Boot(float X, float Y, float Drop)
	{
		Brush(Ink, {{X,Y,7},{X+9,Y+3+Drop,5},{X+18,Y+4+Drop,4}});
		Brush(Gold, {{X-3,Y-2,2.4f},{X+3,Y-1,3},{X+12,Y+2+Drop,1.8f}});
	}

	void Climber(EPose Pose)
	{
		const bool bLead = Pose == EPose::Lead, bHang = Pose == EPose::Hang;
		const float Shoulder = bLead ? 0.f : -8.f;
		// Far arm and leg in shadow, then the closer bent leg.
		if (bHang)
		{
			Brush(SkinShadow, {{-5,-51,8},{3,-83,6},{23,-120,4},{29,-124,5}});
			Brush(Ink, {{-5,4,13},{31,9,10},{26,48,6}});
			Boot(27,52,10);
			Brush(Denim, {{-12,5,14},{17,27,10},{7,36,9},{-8,58,6}});
			Boot(-9,62,12);
		}
		else if (bLead)
		{
			Brush(SkinShadow, {{1,-52,8},{15,-81,6},{37,-107,4},{42,-110,5}});
			Brush(Ink, {{-7,4,14},{28,-17,10},{19,3,8},{14,21,6}});
			Boot(14,24,0);
			Brush(Denim, {{-12,5,14},{-11,43,10},{-18,59,9},{-19,79,6}});
			Boot(-19,82,0);
		}
		else
		{
			Brush(SkinShadow, {{-3,-54,8},{21,-59,6},{39,-80,4},{43,-84,5}});
			Brush(Ink, {{-8,5,13},{9,44,10},{4,84,6}});
			Boot(4,86,0);
			Brush(Denim, {{-14,4,14},{-16,43,10},{-23,60,9},{-26,84,6}});
			Boot(-26,86,0);
		}
		Brush(Skin, {{Shoulder,-57,8},{Shoulder+2,-70,8}});
		Brush(Green, {{-10,-9,16},{Shoulder-3,-43,19},{Shoulder,-53,12}});
		Brush(Jacket, {{-4,-11,11},{Shoulder+3,-44,14},{Shoulder,-54,10}});
		Head(Shoulder+3, -73);
		if (bHang)
		{
			Brush(SkinShadow, {{16,-75,7},{45,-108,5.5f},{49,-112,6.5f}});
			Brush(Skin, {{-6,-53,8},{18,-77,6},{45,-108,4},{49,-112,5}});
			Brush(Ink, {{37,-105,2.4f},{45,-99,2.4f}});
			Brush(Green, {{-9,-52,10},{4,-66,8}});
		}
		else
		{
			Brush(SkinShadow, {{17,-37,7.5f},{27,-45,7.5f},{39,-58,5.5f},{43,-62,6.5f}});
			Brush(Skin, {{Shoulder-3,-52,8},{17,-37,6},{27,-45,6},{39,-58,4},{43,-62,5}});
			Brush(Ink, {{31,-56,2.4f},{39,-49,2.4f}});
			Brush(Green, {{Shoulder-5,-52,10},{Shoulder+7,-43,8}});
		}
		// Harness, leg loop, chalk bag and a single racked carabiner.
		Brush(Ink, {{-29,-5,6},{3,0,6}});
		Brush(Rope, {{-29,-5,3.8f},{3,0,3.8f}});
		Brush(Ink, {{-23,9,3},{-13,15,3},{-1,11,3}});
		Brush(Denim, {{-34,-4,7},{-35,7,6}});
		Brush(Paper, {{-41,-6,2},{-28,-5,2}});
		Brush(Steel, {{-21,-1,1.7f},{-25,9,1.7f},{-24,14,1.7f},{-18,13,1.7f},{-14,0,1.7f}});
	}

	// Pull the bight through the lower basket. Leave both rope ends visible
	// at the same scale, even when the last piece is several metres below.
	void Lead(float Distance, float Bottom)
	{
		Brush(Ink, {{47,Distance-22,6},{33,Distance-20,5},{21,Distance-9,5}});
		Brush(Steel, {{47,Distance-22,2},{33,Distance-20,2},{21,Distance-9,2}});
		Oval(Ink, {20,Distance-5}, 11, 14);
		Oval(Gold, {20,Distance-5}, 8, 11);
		Oval(Ink, {20,Distance-5}, 5, 7);
		Brush(Paper, {{0,0,4},{9,19,4},{18,Distance,4},{10,Distance+25,4},{4,Bottom-4,4}});
		Brush(Rope, {{0,0,2.7f},{9,19,2.7f},{18,Distance,2.7f},{10,Distance+25,2.7f},{4,Bottom-4,2.7f}});
		Brush(Gold, {{13,Distance+1,2},{18,Distance+4,2},{24,Distance+3,2}});
	}

	void Runout(FVector2f Tie, float Distance, FLinearColor Accent)
	{
		Place(Tie, LeadScale);
		Hills(-95,90,-120,340);
		Cliff(EPose::Lead,90,-120,340);
		Climber(EPose::Lead);
		Lead(Distance,340);
		// Measure the vertical difference from the harness to the clipped rope.
		Brush(Accent, {{-60,0,2},{-60,Distance,2}});
		for (float H : {0.f, Distance})
		{
			Brush(Accent, {{-70,H,2},{-50,H,2}});
			for (float X = -43; X < (H == HighCm ? 8 : -34); X += 10)
				Brush(Accent, {{X,H,1.3f},{X+3,H,1.3f}});
		}
	}

	void Stance(float Y, bool bRest)
	{
		const auto Pose = bRest ? EPose::Rest : EPose::Hang;
		const float Waist = bRest ? 119 : 138;
		Place({276,Y+Waist});
		Hills(-244,192,-Waist,234-Waist);
		Cliff(Pose,192,-Waist,234-Waist);
		Climber(Pose);
		// The same cuff bar as in the lesson, with the direction of change.
		Place({125,Y+106});
		Brush(Ink, {{-48,0,13},{48,0,13}});
		Brush(bRest ? FCampMesh::Paint(0x79e088,1) : Gold, {{-48,0,8},{bRest ? 48.f : -26.f,0,8}});
		const float D = bRest ? -1.f : 1.f;
		const auto Accent = bRest ? Green : Red;
		Brush(Accent, {{-20,49-15*D,4},{20,49+15*D,4}});
		Brush(Accent, {{-4,49+15*D,4},{20,49+15*D,4},{20,49-9*D,4}});
	}

	// Across a crack the two rock faces have independent weathering, but
	// the bearing surfaces still line up with the hardware profiles.
	void Banks(float Lip, float Base)
	{
		Shape(Sky, {{-218,0},{218,0},{218,234},{-218,234}});
		for (float S : {-1.f,1.f})
		{
			const float L = S * Lip, B = S * Base, Edge = S * 218;
			const float Shift = S * 14;
			Shape(Stone, {{Edge,0},{L+Shift,0},{L,33},{L,53},{B,176},{B,207},{B+Shift,234},{Edge,234}});
			Shape(Light, {{L+Shift,0},{L,33},{L,53},{B,176},{B,207},{B+Shift,234},
				{B+2*Shift,234},{B+Shift,172},{L+2*Shift,88},{L+Shift,41},{L+3*Shift,0}});
			Shape(Shade, {{Edge,56+Shift},{S*182,83+Shift},{S*155,83+Shift},{L+Shift,114+Shift},
				{S*150,106+Shift},{S*187,91+Shift},{Edge,90+Shift}});
			Shape(Shade, {{Edge,164+Shift},{S*193,153+Shift},{S*145,180+Shift},{S*183,172+Shift},
				{S*153,234},{Edge,234}});
			Shape(Light, {{S*145,0},{S*159,0},{S*147,46-Shift},{S*161,73-Shift},{S*139,52-Shift}});
			Brush(Shade, {{L+Shift,1,1},{L,33,2},{L,53,2},{B,176,2},{B,207,2},{B+Shift,233,1}});
		}
	}

	void Cam(bool bGood)
	{
		// The lobes use the game's actual spiral, seen along the axle.
		const auto& Size = Protection::Catalogue()[15];
		const double Pull = bGood ? .58 : .04;
		const double Scale = 184. / Size.Width;
		const float Gap = float(.5 * FMath::Lerp(Size.Width, Size.Closed(), Pull) * Scale);
		Banks(Gap, Gap);
		constexpr float Axis = 92;
		Brush(Ink, {{0,Axis,9},{0,225,9}});
		Brush(Steel, {{-2,Axis,4},{-2,230,4}});
		Brush(Ink, {{-31,208,6},{31,208,6}});
		for (int32 I : {0, 1})
		{
			const Protection::FLobe Lobe(Size, I, Pull);
			auto Map = [&](FVector P) { return FVector2f(float(Scale * P.Y), Axis - float(Scale * P.Z)); };
			const FVector2f Pivot = Map(Lobe.Pivot);
			TArray<FVector2f> Profile{Pivot};
			for (int32 J = 0; J <= Protection::FSize::ArcSteps; ++J)
				Profile.Add(Map(Lobe.Point(J)));
			Shape(Ink, Profile);
			const FVector2f Centre = .5f * (Pivot + Profile[Profile.Num()/2]);
			for (auto& P : Profile) P = FMath::Lerp(P, Centre, .10f);
			Shape(I ? Gold : Rope, Profile);
			Oval(Ink, Centre, 8, 8);
		}
		Brush(Ink, {{-24,Axis,9},{24,Axis,9}});
		for (float X : {-24.f, 24.f}) Oval(Paper, {X,Axis}, 5, 5);
	}

	void Nut(bool bGood, bool bInset = false)
	{
		const float Lip = bGood ? 66.f : 108.f;
		if (!bInset) Banks(Lip, 52);
		else
		{
			for (float S : {-1.f,1.f})
				Shape(Stone, {{S*Lip,53},{S*52,176},{S*89,176},{S*119,116},{S*119,53}});
		}
		Brush(Ink, {{-13,230,4},{-19,32,4},{-16,26,4},{16,26,4},{19,32,4},{13,230,4}});
		Shape(Ink, {{-69,50},{69,50},{55,179},{-55,179}});
		Shape(Gold, {{-63,56},{63,56},{49,173},{-49,173}});
		Shape(FCampMesh::Paint(0xda9125,1.f), {{30,56},{63,56},{49,173},{23,173}});
		Shape(Paper, {{-53,60},{-34,60},{-38,130}});
		for (float S : {-1.f,1.f})
		{
			if (bGood) Brush(Green, {{S*66,53,6},{S*52,176,6}});
			else Oval(Red, {S*52,176}, 11, 11);
		}
	}

	void Quality(float Y, bool bGood)
	{
		Place({260,Y+120});
		Hills(-228,208,-120,114);
		Cliff(EPose::Lead,208,-120,114);
		Brush(Ink, {{20,NearCm,2},{-66,NearCm,2},{-113,30,2}});
		Climber(EPose::Lead);
		Lead(NearCm,114);
		// Enlarge the nut and show its contact inside the flash colour.
		const auto Accent = bGood ? Green : Red;
		Oval(Accent, {39,NearCm-22}, 8, 8);
		Oval(Accent, {-136,-4}, 75, 75);
		Oval(Paper, {-136,-4}, 65, 65);
		Place({124,Y+64},.45f);
		Nut(bGood, true);
	}
};

struct FPrint : FBookPrint
{
	using FBookPrint::FBookPrint;

	void Examples(int32 Spread)
	{
		Box(0, 0, 500, 700, Paper);
		++Layer;
		FPlate Art(*this);
		for (int32 I : {0, 1})
		{
			const bool bGood = I == 0;
			const float Y = 32 + I * 328.f;
			switch (Spread)
			{
			case 0: Art.Runout({136+234.f*I,176}, bGood ? NearCm : HighCm, bGood ? Green : Red); break;
			case 1: Art.Stance(Y, bGood); break;
			case 2: Art.Quality(Y, bGood); break;
			case 3: Art.Place({250,Y}); Art.Cam(bGood); break;
			case 4: Art.Place({250,Y}); Art.Nut(bGood); break;
			}
		}
		Art.Print();
		for (int32 I : {0, 1})
		{
			const float X = Spread == 0 ? 28 + 234.f * I : 40;
			const float Mid = Spread == 0 ? 629 : 300 + I * 328.f;
			if (Spread == 0)
			{
				const float Distance = I == 0 ? NearCm : HighCm;
				const float Centre = 176 + .5f * LeadScale * Distance;
				const float Marker = 64 + 234.f * I;
				Box(Marker-39, Centre-20, 78, 40, I == 0 ? Green : Red, true);
				++Layer;
				Text(Marker, Centre, I == 0 ? TEXT("60 cm") : TEXT("3 m"), 26, Paper, 66, .5f);
			}
			if (I == 0) Line({{X, Mid}, {X+12, Mid+12}, {X+33, Mid-14}}, Green, 7);
			else
			{
				Line({{X+3, Mid-12}, {X+27, Mid+12}}, Red, 7);
				Line({{X+3, Mid+12}, {X+27, Mid-12}}, Red, 7);
			}
			Text(X+48, Mid, Spreads[Spread].Example[I], 25, Ink, Spread == 0 ? 164 : 380);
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
		FPlate Art(*this);
		Art.Place({250,113});
		Art.Cam(true);
		Art.Print();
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
