#include "TrainingGym.h"

#include "VanMesh.h"
#include "VanMenu.h"
#include "Components/WidgetComponent.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "Widgets/SLeafWidget.h"

namespace Training
{
void BuildRoom(FVanMesh& M)
{
	const auto Ply = M.Wood(0xc9a374), Birch = M.Wood(0xe6be8f);
	const FLinearColor Grips[] = {M.Paint(0xe87732), M.Paint(0x207782), M.Paint(0xc14743), M.Paint(0xe0b649)};
	M.Block({0,0,-12},{640,858,14},M.Rubber);
	for (int32 I=-1; I<=1; ++I)
	for (int32 J=-2; J<=2; ++J)
		M.Cushion({I*212.,J*171.,-3.},{211.,170.,6.},2.4,M.Fabric((I+J)%2 ? 0x45535b : 0x404c53));
	M.Block({0,0,441},{640,860,10},M.Slate);
	for (double S : {-1.,1.})
	{
		M.Block({0,S*425,219},{640,15,444},M.Paint(0x305859));
		M.Block({316*S,0,219},{14,860,444},M.Walnut);
		for (int32 I=-2; I<=2; ++I)
		{
			M.Block({I*119.,S*413.,200},{8,10,405},M.Walnut);
			M.Block({I*119.,0,419},{9,840,30},M.Oak);
		}
		for (int32 J=-2; J<=2; ++J)
			M.Block({120*S,J*149.,398},{14,125,4},M.Paint(0xfff8d3));
	}

	// Modular bouldering panels, with a colour per problem and dark mounting bolts.
	FRandomStream Random(726);
	for (int32 I=-3; I<=3; ++I)
	{
		const double Y = 118.*I;
		M.Block({303,Y,215},{10,117,430}, I%2 ? Ply : Birch);
		for (int32 J=0; J<10; ++J)
		{
			for (int32 K=-2; K<=2; ++K)
				M.Disc({297.7,Y+21.*K,20.+41.*J},{0.,.9,0.},{0.,0.,.9},M.Slate,7);
			if (FMath::Abs(I)==1) continue;
			for (int32 K : {-1,1})
			{
				const double U = Y + K*26. + Random.FRandRange(-18.f,18.f);
				const double Z = 27. + 39.*J + Random.FRandRange(-9.f,9.f);
				const double Width = Random.FRandRange(13.f,30.f);
				const auto Color = Grips[(7+I+K)%4];
				const FRotator Tilt(0.,0.,Random.FRandRange(-58.f,58.f));
				M.Cushion({297.,U,Z-1.6},{3.,Width+2.,12.},1.,M.Shade(Ply,.5),Tilt);
				M.Cushion({291.7,U,Z},{12.,Width,10.},4.4,Color,Tilt);
				M.Rod({285.,U,Z},{286.,U,Z},1.1,M.Slate,8);
			}
		}
	}
	// Campus rungs on one side, a pair of wooden rings on the other.
	for (int32 I=0; I<12; ++I)
	{
		M.Cushion({291.,-118.,64.+24.*I},{15.,98.,8.},2.6,Birch);
		for (double S : {-1.,1.}) M.Rod({283.,-118.+S*42.,64.+24.*I},{284.,-118.+S*42.,64.+24.*I},.65,M.Slate);
	}
	for (double Y : {80.,141.})
	{
		M.Block({195.,Y,327.},{2.,5.,159.},M.Ink);
		M.Block({195.,Y,278.},{3.,7.,6.},M.Chrome);
		M.Ring({195.,Y,236.},{0.,12.,0.},{0.,0.,12.},1.6,Birch);
	}
}

void Upload(FVanMesh& M, Protection::FModel& Model)
{
	for (int32 I=0; I<M.P.Num(); ++I)
	{
		const FVector P = M.P[I], N = M.N[I];
		M.UV.Emplace((P.Y+.51*P.X)/127.,(P.Z+.33*P.X)/92.);
		const double Light = .77 + .21*N.Z - .13*N.X;
		auto& C = M.Colors[I];
		C = M.Shade(C.ReinterpretAsLinear(), Light).QuantizeRound();
	}
	M.Upload(*Model.Mesh.Get());
	Model.Mesh->SetVisibility(false);
}
}

namespace Training
{
constexpr FCareer::ESkill Skills[] = {FCareer::ESkill::Strength, FCareer::ESkill::Boldness, FCareer::ESkill::Technique};
constexpr int32 Upgrade = UE_ARRAY_COUNT(Skills);
constexpr int32 Return = Upgrade + 1;
constexpr float TabX(int32 I) { return 24.f + 322.f * I; }
constexpr float TabWidth = 308.f;
constexpr float FooterY = 451.f;

static int32 PointAt(double X, double Y)
{
	if (Y >= FooterY && Y <= FooterY + 72.)
	{
		if (X >= 24. && X <= 356.) return Return;
		if (X >= 386. && X <= 976.) return Upgrade;
	}
	if (Y >= 82. && Y <= 170.)
		for (int32 I = 0; I < Upgrade; ++I)
			if (X >= TabX(I) && X <= TabX(I) + TabWidth) return I;
	return INDEX_NONE;
}

static const TCHAR* const Names[] = {TEXT("Strength"), TEXT("Boldness"), TEXT("Technique")};
static const TCHAR* const Overview[] = {
	TEXT("Strength slows grip loss in each hand, giving you time to place gear or shake out a tired arm. Grip fades faster at low stamina."),
	TEXT("Boldness helps you stay calm farther above your last clip. When fear is lower, you spend less stamina and can settle into a rest sooner. A poor placement offers less reassurance."),
	TEXT("Technique helps you find rests and recover stamina faster. Straight arms, solid holds and good footing all help. Fear can make an otherwise comfortable stance too hard to rest in.")
};

static FString Benefit(FCareer::ESkill Skill, int32 Level)
{
	const bool bMax = Level == FCareer::MaxLevel;
	const int32 Next = bMax ? Level : Level + 1;
	if (Skill == FCareer::ESkill::Technique)
	{
		switch (Next)
		{
		case 2: return TEXT("Try smaller steps on slabs or wider ledges on vertical walls. A good handhold can help you balance on one foot while you shake out the other hand.");
		case 3: return TEXT("Try resting on two good holds on a vertical wall. A secure jam can make up for a weaker second grip, especially if you straighten your arms.");
		case 4: return TEXT("You can settle on smaller edges on vertical walls. On a gentle overhang, try hanging from two solid holds and letting your arms straighten.");
		default: return TEXT("You can find rests even under a roof. Look for two secure holds and straighten your arms. On steep rock your feet carry less weight, so a better grip helps more.");
		}
	}
	const bool bPower = Skill == FCareer::ESkill::Strength;
	FString Result;
	if (bPower)
	{
		const float Duration = 10.f * FCareer::GripDuration(Next) / FCareer::GripDuration(bMax ? 0 : Level);
		Result = bMax ? FString::Printf(TEXT("At the same effort, a grip that lasts 10 seconds at level 0 lasts about %.1f seconds for you."), Duration)
			: FString::Printf(TEXT("At the same effort, a grip that lasts 10 seconds now would last about %.1f seconds."), Duration);
	}
	else
	{
		const float Distance = 3.f * FCareer::FearTolerance(Next);
		Result = bMax ? FString::Printf(TEXT("At %.1f m above a solid clip, you feel about as much fear as a beginner does at 3 m."), Distance)
			: FString::Printf(TEXT("At %.1f m above a solid clip, you would feel about as much fear as you do now at %.1f m."), Distance, 3.f * FCareer::FearTolerance(Level));
	}
	if (Next == FCareer::MaxLevel)
		Result += TEXT(" With both Strength and Boldness at level 5, you lose less grip during long runouts.");
	else
		Result += bPower ? TEXT(" Pulling above protection also costs less stamina.") :
			TEXT(" Panic also sets in farther above your gear.");
	return Result;
}

class SBoard : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SBoard) {}
	SLATE_END_ARGS()

	void Construct(const FArguments&, const FCareer& C, int32 Choice, int32 Hover)
	{
		XP = C.XP;
		Levels[0] = C.Strength;
		Levels[1] = C.Boldness;
		Levels[2] = C.Technique;
		Selected = Choice;
		Focus = Hover;
		bFailed = C.bDirty;
	}
	virtual FVector2D ComputeDesiredSize(float) const override { return {1000., 546.}; }
	virtual int32 OnPaint(const FPaintArgs&, const FGeometry& Geo, const FSlateRect&,
		FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle&, bool) const override
	{
		const auto Ink = FCampMesh::Paint(0x14292c,1.f), Paper = FCampMesh::Paint(0xfff1d7,1.f),
			Amber = FCampMesh::Paint(0xffbe5b,1.f), Aqua = FCampMesh::Paint(0x79d5c6,1.f),
			Slate = FCampMesh::Paint(0x2a464a,1.f);
		static const FSlateRoundedBoxBrush Brush(FLinearColor::White, 8.f);
		auto Box = [&](float X, float Y, float W, float H, FLinearColor Color)
		{
			FSlateDrawElement::MakeBox(Out, Layer++, Geo.ToPaintGeometry(FVector2f(W,H),
				FSlateLayoutTransform(FVector2f(X,Y))), &Brush, ESlateDrawEffect::None, Color);
		};
		const auto Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
		auto Text = [&](float X, float Y, const FString& String, int32 Size, FLinearColor Color,
			float Align = 0.f, bool bBody = false)
		{
			const auto Font = FCoreStyle::GetDefaultFontStyle(bBody ? TEXT("Regular") : TEXT("Bold"), Size);
			const FVector2f Extent = Measure->Measure(String, Font);
			FSlateDrawElement::MakeText(Out, Layer++, Geo.ToPaintGeometry(Extent,
				FSlateLayoutTransform(FVector2f(X - Align * Extent.X,Y - .5f * Extent.Y))), String, Font, ESlateDrawEffect::None, Color);
		};
		// Each paragraph has room for three full lines at headset size.
		auto Paragraph = [&](float Y, const FString& Copy)
		{
			const auto Font = FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), 20);
			TArray<FString> Words;
			Copy.ParseIntoArrayWS(Words);
			FString Line;
			for (const auto& Word : Words)
			{
				if (!Line.IsEmpty() && Measure->Measure(Line + TEXT(" ") + Word, Font).X > 928.f)
				{
					Text(36,Y,Line,20,Paper,0.f,true);
					Line.Reset();
					Y += 32.f;
				}
				if (!Line.IsEmpty()) Line += TEXT(" ");
				Line += Word;
			}
			Text(36,Y,Line,20,Paper,0.f,true);
		};

		const FLinearColor Colors[] = {Amber, Aqua, FCampMesh::Paint(0xb4db86,1.f)};
		const auto Accent = Colors[Selected];
		Box(0,0,1000,546,Ink);
		Text(32,40,TEXT("Training"),32,Paper);
		Text(968,40,bFailed ? FString(TEXT("Save failed")) : FString::Printf(TEXT("%d XP available"), XP),25,Aqua,1.f);
		for (int32 I = 0; I < Upgrade; ++I)
		{
			const float X = TabX(I);
			const bool bHere = I == Selected;
			const auto Label = bHere ? Ink : Paper;
			if (Focus == I) Box(X-4,78,TabWidth+8,96,Paper);
			Box(X,82,TabWidth,88,bHere ? Colors[I] : Slate);
			Text(X+18,113,Names[I],24,Label);
			Text(X+290,113,FString::Printf(TEXT("%d / %d"), Levels[I], FCareer::MaxLevel),19,Label,1.f);
			for (int32 J=0; J<FCareer::MaxLevel; ++J)
				Box(X+18+J*56,142,48,11,J < Levels[I] ? (bHere ? Ink : Colors[I]) :
					(bHere ? FMath::Lerp(Colors[I],Ink,.45f) : Ink));
		}

		const int32 Level = Levels[Selected];
		const bool bMax = Level == FCareer::MaxLevel;
		const int32 Cost = FCareer::Cost(Level);
		Paragraph(205,Overview[Selected]);
		Box(36,293,928,2,Slate);
		Text(36,322,FString::Printf(TEXT("At level %d"), bMax ? Level : Level + 1),22,Accent);
		if (!bMax && XP < Cost) Text(964,322,FString::Printf(TEXT("%d XP"), Cost),22,Accent,1.f);
		Paragraph(361,Benefit(Skills[Selected], Level));

		Box(24,FooterY,332,72,Focus == Return ? Paper : Slate);
		Text(190,487,TEXT("Return to van"),23,Focus == Return ? Ink : Paper,.5f);
		const bool bAvailable = !bMax && XP >= Cost;
		const FString Action = bMax ? FString(TEXT("Maximum level")) : XP < Cost ?
			FString::Printf(TEXT("Need %d more XP"), Cost-XP) : FString::Printf(TEXT("Upgrade %s for %d XP"), Names[Selected], Cost);
		Box(386,FooterY,590,72,bAvailable ? (Focus == Upgrade ? Paper : Accent) : Slate);
		Text(681,487,Action,23,bAvailable ? Ink : Paper,.5f);
		return Layer;
	}
private:
	int32 XP = 0, Levels[3] = {}, Selected = 0, Focus = INDEX_NONE;
	bool bFailed = false;
};
}

void FTrainingGym::Initialize(AActor* Owner, UMaterialInterface* Trim)
{
	Room.Initialize(Owner, Trim);
	Stand.Initialize(Owner, Trim);
	FVanMesh Interior, Frame;
	Training::BuildRoom(Interior);
	Training::Upload(Interior,Room);
	Room.Mesh->SetWorldTransform(Site);
	Frame.Cushion({2.,0.,0.},{3.6,64.,36.},1.6,Frame.Birch);
	for (double S : {-1.,1.})
	{
		Frame.Block({7.,S*26.,-74.},{6.,5.,176.},Frame.Walnut);
		Frame.Cushion({0.,S*16.,21.},{7.,29.,6.},2.4,Frame.Oak);
		for (int32 J=0; J<3; ++J) Frame.Cushion({-3.1,S*(6.+J*10.),21.},{1.4,7.,2.8},.6,Frame.Walnut);
	}
	Training::Upload(Frame,Stand);
	Panel = NewObject<UWidgetComponent>(Owner);
	Owner->AddInstanceComponent(Panel.Get());
	Panel->SetupAttachment(Owner->GetRootComponent());
	Panel->SetAbsolute(true,true,true);
	Panel->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Panel->SetCastShadow(false);
	Panel->SetManuallyRedraw(true);
	Panel->SetBlendMode(EWidgetBlendMode::Opaque);
	Panel->SetDrawSize(FVector2D(1000.,546.));
	Panel->SetVisibility(false);
	Panel->RegisterComponent();
	Panel->SetTickMode(ETickMode::Disabled);
}

void FTrainingGym::Show(bool bVisible)
{
	bReady = bCentered = false;
	bPressed[0] = bPressed[1] = true;
	Selected = 0;
	Focus = INDEX_NONE;
	if (!Panel.IsValid()) return;
	Room.Mesh->SetVisibility(bVisible);
	Stand.Mesh->SetVisibility(false);
	Panel->SetVisibility(false);
	Panel->SetComponentTickEnabled(false);
}

bool FTrainingGym::Update(FCareer& Career, const FVector& Eye, const FClimbInput (&Input)[2],
	bool bAccept, bool bCancel, float Across)
{
	if (bCancel) return true;
	const int32 Last = Focus;
	const int32 Previous = Selected;
	Focus = INDEX_NONE;
	if (!bReady)
	{
		Board = FTransform(Site.GetRotation(), Eye + Site.TransformVector({52.,0.,-13.}));
		if (Panel.IsValid())
		{
			Stand.Mesh->SetWorldTransform(Board);
			Stand.Mesh->SetVisibility(true);
			Panel->SetWorldTransform(FTransform(FRotator(0.,180.,0.), FVector::ZeroVector, FVector(.06)) * Board);
			Panel->SetVisibility(true);
		}
	}
	int32 Press = bAccept ? Training::Upgrade : INDEX_NONE;
	if (FMath::Abs(Across) < .3f) bCentered = true;
	if (bCentered && FMath::Abs(Across) > .6f)
	{
		Selected = FMath::Clamp(Selected + (Across > 0.f ? 1 : -1), 0, Training::Upgrade - 1);
		bCentered = false;
	}
	for (int32 I : {0,1})
	{
		const auto& Hand = Input[I];
		if (!Hand.bTracked) continue;
		const float Squeeze = FMath::Max(Hand.Trigger,Hand.Squeeze);
		const bool bPull = Squeeze >= .56f && !bPressed[I];
		bPressed[I] = Squeeze >= (bPressed[I] ? .26f : .56f);
		const FVector P = Board.InverseTransformPosition(Site.GetLocation() + Hand.Palm);
		if (P.X < -15. || P.X > 5. || FMath::Abs(P.Y) > 30.) continue;
		const int32 Target = Training::PointAt(500. + P.Y / .06, 273. - P.Z / .06);
		if (Target == INDEX_NONE) continue;
		Focus = Target;
		if (bPull) { Press = Target; break; }
	}
	// Keep the description fixed while the laser crosses the board.
	if (Press == Training::Return) return true;
	if (Press >= 0 && Press < Training::Upgrade) Selected = Press;
	if (Press == Training::Upgrade && Career.Train(Training::Skills[Selected])) Career.Save();
	if (Panel.IsValid() && (!bReady || Press == Training::Upgrade || Last != Focus || Previous != Selected))
		FTopoBook::Print(*Panel, SNew(Training::SBoard, Career, Selected, Focus));
	bReady = true;
	return false;
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Kismet/GameplayStatics.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGymTest, "TradDadVR.Climbing.Career.Gym",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)
bool FGymTest::RunTest(const FString& Parameters)
{
	FTrainingGym Gym;
	Gym.Show(true);
	FCareer C;
	const FString File = TEXT("TrainingTest") + FGuid::NewGuid().ToString();
	C.Load(File);
	C.bActive = true;
	C.XP = 750;
	const auto Eye = Gym.Site.TransformPosition({0,0,163});
	FClimbInput Hands[2];
	Hands[0].bTracked = true;
	auto Point = [&](float X, float Y, float Grip, float Trigger)
	{
		Hands[0].Palm = Gym.Site.TransformVector({45., (X - 500.) * .06, 150. + (273. - Y) * .06});
		Hands[0].Squeeze = Grip;
		Hands[0].Trigger = Trigger;
		return Gym.Update(C, Eye, Hands, false, false, 0.f);
	};
	auto Click = [&](float X, float Y)
	{
		Point(X,Y,0,0);
		return Point(X,Y,0,1);
	};
	Point(680,487,1,0);
	TestEqual(TEXT("Entering with the board gripped cannot spend XP"), C.XP,750);
	Click(180,120);
	Click(500,120);
	Click(824,120);
	Click(500,320);
	TestEqual(TEXT("Reading every skill and touching the notes costs nothing"), C.XP,750);
	Click(180,120);
	Point(680,487,0,0);
	Point(680,487,1,0);
	Point(680,487,1,0);
	TestTrue(TEXT("One grip on Upgrade buys one strength level"), C.XP == 550 && C.Strength == 1);
	Click(500,120);
	Point(824,120,0,0);
	Click(680,487);
	TestTrue(TEXT("Hovering across another tab cannot redirect a purchase"), C.XP == 350 && C.Boldness == 1);
	Click(824,120);
	Click(680,487);
	FCareer Loaded;
	TestTrue(TEXT("Upgrade trains technique in the selected career"), Loaded.Load(File) &&
		Loaded.Boldness == 1 && Loaded.Strength == 1 && Loaded.Technique == 2 && Loaded.XP == 0 && Loaded.EarnedXP() == 750);
	Click(680,487);
	TestTrue(TEXT("Unaffordable upgrade leaves skill and XP unchanged"), C.Technique == 2 && C.XP == 0);
	TestTrue(TEXT("Space between tabs and between actions is inert"),
		Training::PointAt(339.,120.) == INDEX_NONE && Training::PointAt(370.,487.) == INDEX_NONE);
	TestTrue(TEXT("Return to van"), Click(190,487));
	Gym.Show(true);
	Hands[0].bTracked = false;
	C.XP = 350;
	Gym.Update(C, Eye, Hands, false, false, 0.f);
	Gym.Update(C, Eye, Hands, false, false, 1.f);
	TestEqual(TEXT("Desktop navigation only previews"), C.XP,350);
	Gym.Update(C, Eye, Hands, true, false, 0.f);
	TestTrue(TEXT("Enter trains the visible skill"), C.XP == 0 && C.Boldness == 2);
	for (const TCHAR* Suffix : {TEXT("A"), TEXT("B")}) UGameplayStatics::DeleteGameInSlot(File + Suffix, 0);
	return true;
}
#endif
