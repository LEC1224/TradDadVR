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
constexpr int32 Return = UE_ARRAY_COUNT(Skills);
constexpr float HalfWidth = 152.f;
constexpr float Centre(int32 I) { return 176.f + 324.f * I; }

static int32 PointAt(double X, double Y)
{
	if (Y >= 461. && Y <= 526. && X >= 290. && X <= 710.) return Return;
	if (Y >= 105. && Y <= 435.)
		for (int32 I = 0; I < Return; ++I)
			if (FMath::Abs(X - Centre(I)) <= HalfWidth) return I;
	return INDEX_NONE;
}

class SBoard : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SBoard) {}
	SLATE_END_ARGS()

	void Construct(const FArguments&, const FCareer& C, int32 Choice)
	{
		XP = C.XP;
		Levels[0] = C.Strength;
		Levels[1] = C.Boldness;
		Levels[2] = C.Technique;
		Focus = Choice;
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
		auto Text = [&](float X, float Y, const FString& String, int32 Size, FLinearColor Color, float Width = 416.f)
		{
			auto Font = FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), Size);
			while (Size > 14 && Measure->Measure(String,Font).X > Width) Font.Size = --Size;
			const FVector2f Extent = Measure->Measure(String, Font);
			FSlateDrawElement::MakeText(Out, Layer++, Geo.ToPaintGeometry(Extent,
				FSlateLayoutTransform(FVector2f(X,Y) - Extent*.5f)), String, Font, ESlateDrawEffect::None, Color);
		};
		Box(0,0,1000,546,Ink);
		Text(254,51,TEXT("Training"),38,Paper);
		Text(746,51,bFailed ? FString(TEXT("Save failed")) : FString::Printf(TEXT("%d XP available"), XP),29,Aqua);
		const TCHAR* Names[] = {TEXT("Strength"), TEXT("Boldness"), TEXT("Technique")};
		const TCHAR* Stance[] = {TEXT(""), TEXT(""), TEXT("Rest on slab steps or"),
			TEXT("Rest on vertical walls"), TEXT("Rest on vertical walls"), TEXT("Rest on overhangs and roofs")};
		const TCHAR* Support[] = {TEXT(""), TEXT(""), TEXT("big vertical ledges"),
			TEXT("with two good holds"), TEXT("with any two holds"), TEXT("with two good holds")};
		for (int32 I : {0,1,2})
		{
			const int32 Level = Levels[I];
			const bool bMax = Level == FCareer::MaxLevel;
			const int32 Cost = FCareer::Cost(Level);
			const float X = Centre(I);
			const auto Accent = I == 0 ? Amber : I == 1 ? Aqua : FCampMesh::Paint(0xb4db86,1.f);
			const auto Label = I == Focus ? Ink : Paper;
			Box(X-HalfWidth,105,2*HalfWidth,330,I == Focus ? Accent : Slate);
			Text(X,bMax ? 148 : 136,Names[I],30,Label,282);
			const int32 Next = FMath::Min(Level + 1, FCareer::MaxLevel);
			if (!bMax) Text(X,174,TEXT("Next level"),17,I == Focus ? Ink : Accent);
			const TCHAR* Benefit = I == 0 ? TEXT("Hold on longer") : I == 1 ? TEXT("Stay calmer") :
				Stance[Next];
			const TCHAR* Detail = I == 0 ? TEXT("before slipping") : I == 1 ? TEXT("above your last clip") : Support[Next];
			Text(X,204,Benefit,19,Label,282);
			Text(X,232,Detail,19,Label,282);
			for (int32 J=0; J<FCareer::MaxLevel; ++J)
			{
				Box(X-126+J*52,263,44,19,Ink);
				if (J < Level) Box(X-123+J*52,266,38,13,Accent);
			}
			Text(X,315,FString::Printf(TEXT("Level %d / %d"), Level, FCareer::MaxLevel),21,Label);
			Box(X-139,350,278,62,Ink);
			const FString Action = bMax ? FString(TEXT("Maximum level")) : XP < Cost ?
				FString::Printf(TEXT("Need %d more XP"), Cost-XP) : FString::Printf(TEXT("Upgrade for %d XP"), Cost);
			Text(X,381,Action,20,XP >= Cost && !bMax ? Accent : Paper,262);
		}
		Box(290,461,420,65,Focus == Return ? Paper : Slate);
		Text(500,493,TEXT("Return to van"),28,Focus == Return ? Ink : Paper);
		return Layer;
	}
private:
	int32 XP = 0, Levels[3] = {}, Focus = INDEX_NONE;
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
	bool bAction = bAccept;
	if (FMath::Abs(Across) < .3f) bCentered = true;
	if (bCentered && FMath::Abs(Across) > .6f)
	{
		Focus = Focus == INDEX_NONE || Focus == Training::Return ? (Across > 0.f ? 0 : 2) :
			FMath::Clamp(Focus + (Across > 0.f ? 1 : -1), 0, 2);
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
		if (bPull) { bAction = true; break; }
	}
	if (bAction && Focus == Training::Return) return true;
	if (bAction && Focus != INDEX_NONE && Career.Train(Training::Skills[Focus])) Career.Save();
	if (Panel.IsValid() && (!bReady || bAction || Last != Focus))
		FTopoBook::Print(*Panel, SNew(Training::SBoard, Career, Focus));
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
	Hands[0].Palm = Gym.Site.TransformVector({45,-16,150});
	auto Step = [&](float Grip, float Trigger)
	{
		Hands[0].Squeeze = Grip;
		Hands[0].Trigger = Trigger;
		return Gym.Update(C, Eye, Hands, false, false, 0.f);
	};
	Step(1,0);
	TestEqual(TEXT("Entering with the board gripped cannot spend XP"), C.XP,750);
	Step(0,0);
	Step(1,0);
	Step(1,0);
	Step(0,0);
	TestTrue(TEXT("One grip buys one strength level"), C.XP == 550 && C.Strength == 1);
	Hands[0].Palm = Gym.Site.TransformVector({45,0,150});
	Step(0,1);
	Step(0,0);
	TestTrue(TEXT("Middle card trains boldness"), C.XP == 350 && C.Boldness == 1);
	Hands[0].Palm = Gym.Site.TransformVector({45,16,150});
	Step(0,1);
	FCareer Loaded;
	TestTrue(TEXT("Right card trains technique in the selected career"), Loaded.Load(File) &&
		Loaded.Boldness == 1 && Loaded.Strength == 1 && Loaded.Technique == 2 && Loaded.XP == 0 && Loaded.EarnedXP() == 750);
	TestTrue(TEXT("Blank space between cards cannot spend XP"),
		Training::PointAt(338., 337.) == INDEX_NONE && Training::PointAt(662., 337.) == INDEX_NONE);
	Step(0,0);
	Hands[0].Palm = Gym.Site.TransformVector({45,0,137});
	TestTrue(TEXT("Return to van"), Step(0,1));
	for (const TCHAR* Suffix : {TEXT("A"), TEXT("B")}) UGameplayStatics::DeleteGameInSlot(File + Suffix, 0);
	return true;
}
#endif
