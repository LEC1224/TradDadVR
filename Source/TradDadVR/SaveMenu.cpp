#include "SaveMenu.h"
#include "ClimbMenu.h"
#include "HAL/FileManager.h"
#include "Kismet/GameplayStatics.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Components/WidgetComponent.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "Widgets/SLeafWidget.h"

FClimberSave FClimberSave::Create(bool bCareer)
{
	return {bCareer, TEXT("Climber_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S_")) + FGuid::NewGuid().ToString()};
}

FString FClimberSave::Label() const
{
	if (Id.IsEmpty()) return TEXT("Original save");
	return FString::Printf(TEXT("%s-%s-%s   %s:%s    #%s"), *Id.Mid(8,4), *Id.Mid(12,2),
		*Id.Mid(14,2), *Id.Mid(17,2), *Id.Mid(19,2), *Id.Right(4));
}

bool FClimberSave::DeleteFiles() const
{
	// Original saves have no ID and share a directory. Only touch this mode's
	// exact slot names, including both copies used for interrupted writes.
	auto Remove = [](const FString& Slot)
	{
		if (!UGameplayStatics::DoesSaveGameExist(Slot, 0)) return true;
		return UGameplayStatics::DeleteGameInSlot(Slot, 0) && !UGameplayStatics::DoesSaveGameExist(Slot, 0);
	};
	auto Pair = [&](const FString& Slot)
	{
		return Remove(Slot + TEXT("_B")) && Remove(Slot);
	};
	if (bCareer)
		return Pair(RackName()) && Remove(CareerName() + TEXT("B")) && Remove(CareerName() + TEXT("A"));
	return Pair(Name(TEXT("FreeRider"))) && Pair(Name(TEXT("ElCapitan"))) &&
		Pair(Name(TEXT("RouteTicks"))) && Pair(RackName());
}

void FConfirmDialog::Open(FString Question, FString Info, FString Button)
{
	Title = MoveTemp(Question);
	Detail = MoveTemp(Info);
	Action = MoveTemp(Button);
	Focus = 0;
	bOpen = bDown = true;
	bCentered = false;
}

FConfirmDialog::EResult FConfirmDialog::Update(float Across, bool bSelect, bool bBack, const FVector2D* Point)
{
	const bool bPressed = bSelect && !bDown;
	bDown = bSelect;
	if (Point)
	{
		Focus = INDEX_NONE;
		if (Point->Y >= 202 && Point->Y < 298)
		{
			if (Point->X >= 48 && Point->X < 436) Focus = 0;
			if (Point->X >= 460 && Point->X < 848) Focus = 1;
		}
	}
	else if (FMath::Abs(Across) < .3f) bCentered = true;
	else if (bCentered && FMath::Abs(Across) > .6f)
	{
		Focus = Across > 0.f ? 1 : 0;
		bCentered = false;
	}
	if (!bBack && (!bPressed || Focus == INDEX_NONE)) return EResult::Waiting;
	bOpen = false;
	return bBack || Focus == 0 ? EResult::Cancel : EResult::Accept;
}

FTransform FSaveMenu::PanelPose(const FVector& Eye, const FQuat& View)
{
	// Opening during headset startup can capture a steep downward glance.
	// Keep the panel within a comfortable range and discard head roll.
	FRotator Look = View.Rotator();
	Look.Roll = 0.;
	Look.Pitch = FMath::Clamp(Look.Pitch, -30., 30.);
	const FQuat Facing = Look.Quaternion();
	return FTransform(Facing * FRotator(0.,180.,0.).Quaternion(), Eye + Facing.GetAxisX() * 120.);
}

void FSaveMenu::Open()
{
	TArray<FString> Files;
	IFileManager::Get().FindFiles(Files, *(FPaths::ProjectSavedDir() / TEXT("SaveGames")), TEXT("*.sav"));
	for (auto& File : Files) File = FPaths::GetBaseFilename(File);
	Discover(Files);
}

void FSaveMenu::Discover(const TArray<FString>& Files)
{
	bOpen = bChanged = bSelected = bClosing = true;
	Confirm = {};
	Setup = {};
	bCentered = false;
	Error.Reset();
	Entries.Reset();
	TSet<FString> Seen;
	// Discover either redundant copy. No index file needs to be updated
	// alongside the first write, including after an interrupted save.
	for (const FString& File : Files)
	{
		const bool bNewFormat = File.StartsWith(TEXT("Climber_"));
		constexpr int32 IdLength = 8 + 16 + 32;
		if (bNewFormat && (File.Len() <= IdLength || File[IdLength] != '_')) continue;
		const FString Key = bNewFormat ? File.Mid(IdLength + 1) : File;
		const bool bCareer = Key == TEXT("Career1A") || Key == TEXT("Career1B");
		if (!bCareer && Key != TEXT("StandardRack") && Key != TEXT("StandardRack_B") &&
			Key != TEXT("RouteTicks") && Key != TEXT("RouteTicks_B") && Key != TEXT("ElCapitan") &&
			Key != TEXT("ElCapitan_B") && Key != TEXT("FreeRider") && Key != TEXT("FreeRider_B")) continue;
		FClimberSave S{bCareer, bNewFormat ? File.Left(IdLength) : FString()};
		if (Seen.Contains(S.RackName())) continue;
		Seen.Add(S.RackName());
		auto& E = Entries.AddDefaulted_GetRef();
		E.Game = S;
		if (bCareer)
		{
			FCareer C;
			E.bUnreadable = !C.Load(S.CareerName());
			E.Mode = C.Difficulty.Mode;
			for (auto Result : C.Best) E.Climbs += Result != FCareer::EResult::None;
			E.Earned = C.EarnedXP();
			E.Strength = C.Strength;
			E.Boldness = C.Boldness;
			E.Technique = C.Technique;
			E.Cash = C.Cash;
		}
		else
		{
			ClimbRoutes::FLogbook Book;
			Book.Slot = S.Name(TEXT("RouteTicks"));
			Book.Load();
			E.Climbs = Book.Count();
			if (auto Settings = FSandboxSettings::ReadRack(S.RackName()))
			{
				E.Mode = Settings->Gear.Mode;
				E.Strength = Settings->Strength;
				E.Boldness = Settings->Boldness;
				E.Technique = Settings->Technique;
			}
			else E.bClassic = true;
		}
	}
	Entries.Sort([](const FEntry& A, const FEntry& B)
	{
		if (A.Game.Id == B.Game.Id) return A.Game.bCareer && !B.Game.bCareer;
		return A.Game.Id > B.Game.Id;
	});
	Selection = Entries.IsEmpty() ? 0 : 1;
	if (Current)
		for (int32 I = 0; I < Entries.Num(); ++I)
			if (Entries[I].Game == *Current) Selection = I + 1;
	First = FMath::Max(0, Selection - VisibleRows);
}

namespace SaveSetup
{
using D = FClimbDifficulty;
using S = FSandboxSettings;
using EPage = FSaveSetup::EPage;
enum EControl { Career, Sandbox, Easy, Medium, Hard, Custom, Back, Edit, Create };

struct FButton
{
	int32 X, Y, W, H;
	bool Contains(FVector2D P) const { return P.X >= X && P.X < X+W && P.Y >= Y && P.Y < Y+H; }
};
constexpr FButton Buttons[] = {
	{248,98,484,84}, {748,98,484,84},
	{248,202,234,112}, {498,202,234,112}, {748,202,234,112}, {998,202,234,112},
	{48,774,272,80}, {444,774,340,80}, {816,774,416,80}
};

struct FSetting
{
	const TCHAR* Title;
	bool D::*Toggle = nullptr;
	int32 D::*Value = nullptr;
	int32 Low = 0, High = 0, Step = 1;
	bool D::*Enabled = nullptr;
	int32 S::*Level = nullptr;
};
constexpr FSetting Economy[] = {
	{TEXT("Gear prices"), nullptr, &D::Prices, 50,150,5},
	{TEXT("XP per upgrade"), nullptr, &D::Training, 50,200,5},
	{TEXT("Hospital fees"), &D::bHospital},
	{TEXT("Fee per metre fallen"), nullptr, &D::FeePerMetre, 1,20,1,&D::bHospital},
	{TEXT("Fatal falls delete this save"), &D::bFatal},
	{TEXT("Fatal ground fall from"), nullptr, &D::FatalMetres, 1,50,1,&D::bFatal}
};
constexpr FSetting Skills[] = {
	{TEXT("Strength"), nullptr, nullptr, 0, FCareer::MaxLevel, 1, nullptr, &S::Strength},
	{TEXT("Boldness"), nullptr, nullptr, 0, FCareer::MaxLevel, 1, nullptr, &S::Boldness},
	{TEXT("Technique"), nullptr, nullptr, 1, FCareer::MaxLevel, 1, nullptr, &S::Technique}
};
constexpr FSetting Gear[] = {
	{TEXT("Dropped gear stays down"), &D::bDrop},
	{TEXT("Weak gear can rip out"), &D::bRip},
	{TEXT("Weakest red hold chance"), nullptr, &D::Worst, 0,100,1,&D::bRip},
	{TEXT("First yellow hold chance"), nullptr, &D::Yellow, 0,100,1,&D::bRip}
};
constexpr float Left = 506.f, Width = 536.f;

struct FRows
{
	bool bCareer;
	int32 FirstGear() const { return bCareer ? UE_ARRAY_COUNT(Economy) : UE_ARRAY_COUNT(Skills); }
	int32 Count() const { return FirstGear() + UE_ARRAY_COUNT(Gear); }
	const FSetting& operator[](int32 I) const
	{
		if (I >= FirstGear()) return Gear[I-FirstGear()];
		return bCareer ? Economy[I] : Skills[I];
	}
	bool IsEnabled(int32 I, const D& Rules) const
	{
		const auto Flag = (*this)[I].Enabled;
		return !Flag || Rules.*Flag;
	}
	FButton Bounds(int32 I) const
	{
		const int32 Step = bCareer ? 64 : 91;
		return {48,94 + I*Step,1184,Step-6};
	}
};

int32 Target(FVector2D P, const FSaveSetup& Setup)
{
	if (Setup.Page == EPage::Custom)
	{
		const FRows Rows{Setup.bCareer};
		for (int32 I=0; I<Rows.Count(); ++I)
			if (Rows.Bounds(I).Contains(P)) return I;
		if (Buttons[Back].Contains(P)) return Rows.Count();
		if (Buttons[Create].Contains(P)) return Rows.Count()+1;
	}
	else
	{
		for (int32 I=Career; I<=Create; ++I)
			if ((I != Edit || Setup.Difficulty == D::EMode::Custom) && Buttons[I].Contains(P)) return I;
	}
	return INDEX_NONE;
}
}

bool FSaveSetup::Update(float Across, float Vertical, bool bAccept, bool bCancel, const FVector2D* Point,
	bool bHeld, bool& Changed)
{
	using namespace SaveSetup;
	const int32 Previous = Focus;
	int32 X = 0, Y = 0;
	if (!bHeld) Drag = INDEX_NONE;
	if (Point) Focus = Drag != INDEX_NONE ? Drag : Target(*Point,*this);
	else if (FMath::Max(FMath::Abs(Across),FMath::Abs(Vertical)) < .3f) bCentered = true;
	else if (bCentered && FMath::Max(FMath::Abs(Across),FMath::Abs(Vertical)) > .6f)
	{
		bCentered = false;
		if (FMath::Abs(Vertical) >= FMath::Abs(Across)) Y = Vertical > 0.f ? -1 : 1;
		else X = Across > 0.f ? 1 : -1;
	}
	Changed |= Focus != Previous || X || Y || bAccept || bCancel;
	if (Page == EPage::Configure)
	{
		const int32 Mode = bCareer ? Career : Sandbox;
		const int32 Choice = Easy + int32(Difficulty);
		const bool bCustom = Choice == Custom;
		if (bCancel || (bAccept && Focus == Back))
		{
			*this = {};
			return false;
		}
		if (Y < 0) Focus = Focus >= Back ? Choice : Mode;
		if (Y > 0) Focus = Focus <= Sandbox ? Choice : Focus <= Custom ? (bCustom ? Edit : Create) : Focus;
		if (X && Focus >= Back)
		{
			if (bCustom) Focus = FMath::Clamp(Focus + X, int32(Back), int32(Create));
			else Focus = X > 0 ? Create : Back;
		}
		else if (X || bAccept)
		{
			if (Focus == INDEX_NONE) return false;
			if (Focus <= Sandbox)
			{
				if (X) Focus = X > 0 ? Sandbox : Career;
				bCareer = Focus == Career;
				if (bAccept && !Point) Focus = Choice;
			}
			else if (Focus <= Custom)
			{
				Focus = FMath::Clamp(Focus + X, int32(Easy), int32(Custom));
				Difficulty = EMode(Focus - Easy);
				if (bAccept && !Point) Focus = Focus == Custom ? Edit : Create;
			}
			else if (Focus == Edit && bCustom)
			{
				Page = EPage::Custom;
				Focus = 0;
				bCentered = false;
			}
			else if (Focus == Create) return true;
		}
		return false;
	}

	const FRows Rows{bCareer};
	auto& Rules = bCareer ? CustomCareer : CustomSandbox.Gear;
	const int32 Reset = Rows.Count(), Done = Reset + 1;
	if (Y)
	{
		do { Focus = FMath::Clamp(Focus + Y, 0, Done); }
		while (Focus > 0 && Focus < Reset && !Rows.IsEnabled(Focus, Rules));
	}
	if (X && Focus >= Reset) Focus = X > 0 ? Done : Reset;
	if (bCancel || (bAccept && Focus == Done))
	{
		Page = EPage::Configure;
		Focus = Edit;
		Drag = INDEX_NONE;
		bCentered = false;
		return false;
	}
	if (bAccept && Focus == Reset)
	{
		if (bCareer) CustomCareer = D::Preset(EMode::Custom);
		else CustomSandbox = S::Preset(EMode::Custom);
	}
	if (Focus < 0 || Focus >= Reset || !Rows.IsEnabled(Focus, Rules)) return false;
	const auto& Row = Rows[Focus];
	if (Row.Toggle)
	{
		bool& Flag = Rules.*Row.Toggle;
		if (bAccept || X) Flag = X ? X > 0 : !Flag;
	}
	else
	{
		int32& Value = Row.Level ? CustomSandbox.*Row.Level : Rules.*Row.Value;
		const int32 Before = Value;
		if (Point && bAccept && Point->X >= Left-30. && Point->X <= Left+Width+30.) Drag = Focus;
		if (Point && Drag == Focus && Point->X >= 0.)
			Value = Row.Low + Row.Step * FMath::RoundToInt((Point->X-Left)/Width * (Row.High-Row.Low)/Row.Step);
		else Value += Row.Step * X;
		Value = FMath::Clamp(Value,Row.Low,Row.High);
		if (Row.Value == &D::Worst) Value = FMath::Min(Value, Rules.Yellow);
		if (Row.Value == &D::Yellow) Value = FMath::Max(Value, Rules.Worst);
		Changed |= Value != Before;
	}
	return false;
}

int32 FSaveMenu::PointAt(FVector2D P) const
{
	if (P.X<48 || P.X>=1232) return INDEX_NONE;
	if (P.Y>=108 && P.Y<188) return 0;
	if (P.Y>=260 && P.Y<790)
	{
		const int32 Row = int32((P.Y-260)/106);
		if (P.Y<355+Row*106 && Entries.IsValidIndex(First+Row))
		{
			if (P.X >= TrashX) return Trash(First+Row);
			if (P.X < TrashX-12) return First+Row+1;
		}
	}
	if (P.Y>=795 && P.Y<862)
	{
		if (P.X<260 && First>0) return Previous;
		if (P.X>=1020 && First+VisibleRows<Entries.Num()) return Next;
	}
	return INDEX_NONE;
}

void FSaveMenu::AskDelete(int32 Index)
{
	PendingDelete = Entries[Index].Game;
	Confirm.Open(PendingDelete.bCareer ? TEXT("Delete this career?") : TEXT("Delete this sandbox?"),
		PendingDelete.Label() + TEXT("    ·    This cannot be undone."), TEXT("Delete"));
	Error.Reset();
	bChanged = true;
}

void FSaveMenu::DeleteConfirmed()
{
	// Use the original identity even if the list has changed since the click.
	const int32 Index = Entries.IndexOfByPredicate([&](const FEntry& E) { return E.Game == PendingDelete; });
	if (Index == INDEX_NONE) return;
	if (Current && *Current == PendingDelete) Current.Reset();
	if (!PendingDelete.DeleteFiles())
	{
		Entries[Index].bUnreadable = true;
		Error = TEXT("Could not remove all files. Select the bin to retry.");
		return;
	}
	Entries.RemoveAt(Index);
	First = FMath::Min(First,FMath::Max(0,Entries.Num()-VisibleRows));
	Selection = FMath::Min(Index+1,Entries.Num());
}

bool FSaveMenu::Update(float Across, float Vertical, bool bSelect, bool bBack, const FVector2D* Point, bool bDelete, bool bHeld)
{
	const bool bAccept = bSelect && !bSelected;
	const bool bCancel = bBack && !bClosing;
	bSelected = bSelect;
	bClosing = bBack;
	if (Setup.Page != FSaveSetup::EPage::Saves)
	{
		const bool bStart = Setup.Update(Across, Vertical, bAccept, bCancel, Point, bHeld, bChanged);
		bCentered = false;
		return bStart;
	}
	auto Choose = [&]()
	{
		if (Selection != 0) return Entries.IsValidIndex(Selection-1) && !Entries[Selection-1].bUnreadable;
		Setup = {};
		Setup.Page = FSaveSetup::EPage::Configure;
		Error.Reset();
		bChanged = true;
		return false;
	};
	if (Confirm.bOpen)
	{
		const int32 Last = Confirm.Focus;
		const auto Result = Confirm.Update(Across,bSelect,bCancel,Point);
		bChanged |= Last != Confirm.Focus || !Confirm.bOpen;
		bCentered = false;
		if (Result == FConfirmDialog::EResult::Accept) DeleteConfirmed();
		return false;
	}
	if (bCancel && Current) bOpen = false;
	else if (bDelete && !Point && Entries.IsValidIndex(Selection-1)) AskDelete(Selection-1);
	else if (Point)
	{
		const int32 Target = PointAt(*Point);
		bChanged |= Selection != Target;
		Selection = Target;
		if (bAccept && Target!=INDEX_NONE)
		{
			if (Target>=0) return Choose();
			if (Target <= Trash(0))
			{
				AskDelete(Trash(0)-Target);
				return false;
			}
			First += Target==Next ? VisibleRows : -VisibleRows;
			First = FMath::Max(0,First);
			Selection = INDEX_NONE;
			Error.Reset();
			bChanged = true;
		}
	}
	else if (bCentered && FMath::Max(FMath::Abs(Across), FMath::Abs(Vertical)) > .6f)
	{
		if (FMath::Abs(Across) > FMath::Abs(Vertical)) Selection = 0;
		else Selection = (Selection + (Vertical > 0.f ? Entries.Num() : 1)) % (Entries.Num()+1);
		First = FMath::Clamp(First, FMath::Max(0, Selection - VisibleRows), FMath::Max(0, Selection - 1));
		Error.Reset();
		bChanged = true;
		bCentered = false;
	}
	else if (bAccept && Selection >= 0) return Choose();
	else if (FMath::Max(FMath::Abs(Across), FMath::Abs(Vertical)) < .3f) bCentered = true;
	return false;
}

namespace
{
class SConfirmDialog : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SConfirmDialog) {}
	SLATE_END_ARGS()

	void Construct(const FArguments&, const FConfirmDialog& Dialog, bool bVR)
	{
		State = Dialog;
		bDesktop = !bVR;
	}
	virtual FVector2D ComputeDesiredSize(float) const override { return {896., bDesktop ? 389. : 346.}; }
	virtual int32 OnPaint(const FPaintArgs&, const FGeometry& Geo, const FSlateRect&,
		FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle&, bool) const override
	{
		const FLinearColor Ink = FColor::FromHex(TEXT("13272B")), White = FColor::FromHex(TEXT("FFF8E7")),
			Mist = FColor::FromHex(TEXT("B4D2CF")), Red = FColor::FromHex(TEXT("FF7770"));
		static const FSlateRoundedBoxBrush Round(FLinearColor::White, 12.f);
		const auto Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
		auto Text = [&](float X, float Y, const FString& Label, int32 Size, FLinearColor Color)
		{
			auto Font = FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), Size);
			while (Size > 15 && Measure->Measure(Label, Font).X > 800.f) --Font.Size;
			const FVector2f Extent = Measure->Measure(Label, Font);
			FSlateDrawElement::MakeText(Out, Layer++, Geo.ToPaintGeometry(Extent,
				FSlateLayoutTransform(FVector2f(X,Y) - Extent*.5f)), Label, Font, ESlateDrawEffect::None, Color);
		};
		FSlateDrawElement::MakeBox(Out, Layer++, Geo.ToPaintGeometry(), &Round, ESlateDrawEffect::None, Ink);
		Text(448,72,State.Title,40,White);
		Text(448,139,State.Detail,24,Mist);
		for (int32 I : {0,1})
		{
			const bool bHere = State.Focus == I;
			const FLinearColor Background = I ? FColor::FromHex(TEXT("582E30")) : FColor::FromHex(TEXT("254044"));
			const auto Accent = I ? Red : White;
			const float X = 48 + I*412;
			FSlateDrawElement::MakeBox(Out, Layer++, Geo.ToPaintGeometry(FVector2f(388,96),
				FSlateLayoutTransform(FVector2f(X,202))), &Round, ESlateDrawEffect::None, bHere ? Accent : Background);
			Text(X+194,250,I ? State.Action : FString(TEXT("Cancel")),30,bHere ? Ink : Accent);
		}
		if (bDesktop) Text(448,344,TEXT("Left / Right to choose     Enter to select     Esc to cancel"),21,Mist);
		return Layer;
	}
private:
	FConfirmDialog State;
	bool bDesktop = false;
};

class SClimberSaves : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SClimberSaves) {}
	SLATE_END_ARGS()

	void Construct(const FArguments&, const FSaveMenu& InState, bool bVR)
	{
		State = InState;
		Controls = FClimbControls::Detect(bVR);
	}
	virtual FVector2D ComputeDesiredSize(float) const override { return {1280., 878.}; }

	virtual int32 OnPaint(const FPaintArgs&, const FGeometry& Geo, const FSlateRect&,
		FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle&, bool) const override
	{
		const FLinearColor Ink = FColor::FromHex(TEXT("13272B")), Card = FColor::FromHex(TEXT("254044")),
			White = FColor::FromHex(TEXT("FFF8E7")), Mist = FColor::FromHex(TEXT("B4D2CF")),
			Amber = FColor::FromHex(TEXT("FFC66A")), Teal = FColor::FromHex(TEXT("79DDCB"));
		static const FSlateRoundedBoxBrush Round(FLinearColor::White, 12.f);
		auto Box = [&](float X, float Y, float W, float H, FLinearColor Color)
		{
			FSlateDrawElement::MakeBox(Out, Layer++, Geo.ToPaintGeometry(FVector2f(W,H),
				FSlateLayoutTransform(FVector2f(X,Y))), &Round, ESlateDrawEffect::None, Color);
		};
		const auto Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
		auto Label = [&](float X, float Y, FString String, int32 Size, FLinearColor Color,
			float Max = 560.f, bool bRight = false, bool bCenter = false)
		{
			auto Font = FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), Size);
			while (Size > 15 && Measure->Measure(String, Font).X > Max) Font.Size = --Size;
			const FVector2f Extent = Measure->Measure(String, Font);
			FSlateDrawElement::MakeText(Out, Layer++, Geo.ToPaintGeometry(Extent,
				FSlateLayoutTransform(FVector2f(X - (bRight ? Extent.X : bCenter ? Extent.X*.5f : 0.f), Y - Extent.Y*.5f))),
				String, Font, ESlateDrawEffect::None, Color);
		};
		Box(0,0,1280,878,Ink);
		if (State.Setup.Page != FSaveSetup::EPage::Saves)
		{
			using namespace SaveSetup;
			const FLinearColor Red = FColor::FromHex(TEXT("FF8880"));
			const auto& Setup = State.Setup;
			const bool bCareer = Setup.bCareer;
			const FLinearColor Accent = bCareer ? Amber : Teal;
			const bool bCustom = Setup.Difficulty == D::EMode::Custom;
			auto Button = [&](const FButton& B, int32 Id, const TCHAR* Text, bool bActive,
				const TCHAR* Subtitle = nullptr, FLinearColor SubColor = FLinearColor::White)
			{
				const bool bHere = Setup.Focus == Id;
				if (bHere) Box(B.X-4,B.Y-4,B.W+8,B.H+8,White);
				Box(B.X,B.Y,B.W,B.H,bActive ? Accent : bHere ? FLinearColor(FColor::FromHex(TEXT("386368"))) : Card);
				const float Middle = B.X + B.W*.5f;
				Label(Middle,B.Y + B.H*.5f - (Subtitle ? 17 : 0),Text,Subtitle ? 24 : 27,
					bActive ? Ink : White,B.W-24,false,true);
				if (Subtitle) Label(Middle,B.Y+81,Subtitle,20,bActive ? Ink : SubColor,B.W-24,false,true);
			};
			if (Setup.Page == FSaveSetup::EPage::Configure)
			{
				Label(48,49,TEXT("New save"),36,White);
				Label(1232,50,TEXT("Mode and difficulty stay with this save"),22,Mist,760,true);
				Label(48,140,TEXT("Mode"),24,Mist);
				Button(Buttons[Career], Career, TEXT("Career"), bCareer);
				Button(Buttons[Sandbox], Sandbox, TEXT("Sandbox"), !bCareer);
				Label(48,258,TEXT("Difficulty"),24,Mist);
				const TCHAR* Titles[] = {TEXT("Easy"),TEXT("Medium"),TEXT("Hard"),TEXT("Your rules")};
				const FLinearColor Colors[] = {Teal,Amber,Red,Mist};
				for (int32 I=0; I<4; ++I)
					Button(Buttons[Easy+I], Easy+I, D::Name(D::EMode(I)), int32(Setup.Difficulty)==I, Titles[I], Colors[I]);

				// Derive the preview from the same values SelectClimber saves.
				const auto Fixed = Setup.SandboxRules();
				const auto R = bCareer ? Setup.CareerRules() : Fixed.Gear;
				Box(48,337,1184,374,FColor::FromHex(TEXT("1B3337")));
				auto Line = [&](int32 I, const TCHAR* Title, const FString& Value, bool bWarn = false)
				{
					const int32 Y = 373 + I*60;
					Label(72,Y,Title,21,Accent,219);
					Label(309,Y,Value,23,bWarn ? Red : White,896);
				};
				Line(0,TEXT("Equipment"),bCareer ? TEXT("20 m rope, one set of nuts and 5 spaces per hip") :
					TEXT("80 m rope, unlimited gear and 13 spaces per hip"));
				if (bCareer)
				{
					Line(1,TEXT("Progress"),TEXT("Earn cash for finishes and spend climbing XP on skills."));
					Line(2,TEXT("Costs"),FString::Printf(TEXT("Gear prices  %d%%      XP per upgrade  %d%%"),R.Prices,R.Training));
				}
				else
				{
					Line(1,TEXT("Access"),TEXT("All routes open. Your logbook and belay progress are saved."));
					Line(2,TEXT("Fixed skills"),FString::Printf(TEXT("Strength  %d      Boldness  %d      Technique  %d"),
						Fixed.Strength,Fixed.Boldness,Fixed.Technique));
				}
				Line(3,TEXT("Dropped gear"),R.bDrop ? TEXT("Lost until you finish, reach the ground or restart.") :
					TEXT("Returns to your harness."));
				Line(4,TEXT("Gear reliability"),R.bRip ? FString::Printf(TEXT("Weakest red  %d%%     First yellow  %d%%     Green or better  100%%"),
					R.Worst,R.Yellow) : FString(TEXT("All seated pieces hold.")));
				FString Fall = TEXT("You survive and can retry without a penalty.");
				if (R.bFatal)
				{
					Fall = FString::Printf(TEXT("%d m or more permanently deletes this save."),R.FatalMetres);
					if (R.bHospital) Fall += FString::Printf(TEXT(" Shorter falls cost $%d/m."),R.FeePerMetre);
				}
				else if (R.bHospital) Fall = FString::Printf(TEXT("Hospital fee of $%d per metre, up to your cash balance."),R.FeePerMetre);
				Line(5,TEXT("Ground falls"),Fall,R.bFatal);
				Button(Buttons[Back],Back,TEXT("Back"),false);
				if (bCustom) Button(Buttons[Edit],Edit,TEXT("Edit rules"),false);
				Button(Buttons[Create],Create,TEXT("Create save"),true);
				if (!Controls.bVR && State.Error.IsEmpty())
					Label(48,742,TEXT("Up / Down to move     Left / Right to choose     Enter to select"),20,Mist,1184);
			}
			else
			{
				const FRows Rows{bCareer};
				const auto& R = bCareer ? Setup.CustomCareer : Setup.CustomSandbox.Gear;
				Label(48,48,bCareer ? TEXT("Custom career") : TEXT("Custom sandbox"),36,White);
				Label(1232,49,bCareer ? TEXT("Green, white and fixed draws always hold") :
					TEXT("Skill levels stay fixed after creation"),22,Mist,680,true);
				for (int32 I=0; I<Rows.Count(); ++I)
				{
					const auto& Row = Rows[I];
					const bool bEnabled = Rows.IsEnabled(I,R);
					const bool bHere = Setup.Focus == I;
					const auto B = Rows.Bounds(I);
					const int32 Y = B.Y + B.H/2;
					const FLinearColor Color = !bEnabled ? Mist * .46f : bHere ? Ink : White;
					Box(B.X,B.Y,B.W,B.H,bHere && bEnabled ? Teal : Card);
					Label(70,Y,Row.Title,23,Color,416);
					if (Row.Toggle)
					{
						const bool bOn = R.*Row.Toggle;
						Box(1056,Y-22,152,44,bOn ? (Row.Toggle == &D::bFatal ? Red : Teal) : Ink);
						Label(1159,Y,bOn ? TEXT("On") : TEXT("Off"),21,bOn ? Ink : White,122,true);
						Box(bOn ? 1171 : 1067,Y-15,26,30,bOn ? Ink : Mist);
						continue;
					}
					const int32 Value = Row.Level ? Setup.CustomSandbox.*Row.Level : R.*Row.Value;
					const float Length = Width * (Value - Row.Low) / (Row.High - Row.Low);
					Box(Left,Y-5,Width,10,Ink);
					if (Length > 0) Box(Left,Y-5,Length,10,bHere && bEnabled ? White : bEnabled ? Teal : Color);
					if (Row.Level)
						for (int32 Tick=Row.Low; Tick<=Row.High; ++Tick)
							Box(Left+Width*(Tick-Row.Low)/(Row.High-Row.Low)-2,Y-10,4,20,Color);
					Box(Left+Length-11,Y-19,22,38,bHere && bEnabled ? Ink : Color);
					const FString Number = FString::FromInt(Value);
					const FString Amount = Row.Level ? Number + FString::Printf(TEXT(" / %d"),Row.High) :
						Row.Value == &D::FeePerMetre ? FString(TEXT("$")) + Number :
						Number + (Row.Value == &D::FatalMetres ? TEXT(" m") : TEXT("%"));
					Label(1202,Y,Amount,23,Color,133,true);
				}
				Button(Buttons[Back],Rows.Count(),TEXT("Reset rules"),false);
				Button(Buttons[Create],Rows.Count()+1,TEXT("Done"),true);
				if (State.Error.IsEmpty()) Label(48,749,Controls.bVR ? TEXT("Pull the trigger to toggle or drag a slider") :
					TEXT("Up / Down to move     Left / Right to adjust     Enter to select"),19,Mist,1184);
			}
			if (!State.Error.IsEmpty()) Label(48,747,State.Error,20,Amber,1184);
			return Layer;
		}

		Label(48,57,TEXT("Trad Dad VR"),42,White);
		Label(1232,60,TEXT("Select a save"),29,Mist,400,true);
		const bool bNew = State.Selection == 0;
		Box(48,108,1184,80,bNew ? Amber : Card);
		Label(640,148,TEXT("+   New save"),29,bNew ? Ink : White,800,false,true);
		if (State.Entries.IsEmpty())
		{
			Label(48,301,TEXT("Career"),32,Amber);
			Label(48,363,TEXT("Start with nuts, a 20 m rope and five pieces per side."),27,White,1160);
			Label(48,411,TEXT("Earn money for climbs and spend XP at the fingerboard."),27,Mist,1160);
			Label(48,538,TEXT("Sandbox"),32,Teal);
			Label(48,600,TEXT("Climb any route with unlimited gear and an 80 m rope."),27,White,1160);
			Label(48,648,TEXT("Set your skill levels at the start. They stay fixed."),27,Mist,1160);
		}
		else
		{
			Label(48,228,TEXT("SAVED GAMES"),21,Mist);
			Label(1232,228,FString::Printf(TEXT("%d - %d   /   %d"), State.First+1,
				FMath::Min(State.First+State.VisibleRows,State.Entries.Num()), State.Entries.Num()),21,Mist,360,true);
		}
		for (int32 Row = 0; Row < State.VisibleRows && State.Entries.IsValidIndex(State.First+Row); ++Row)
		{
			const int32 I = State.First + Row;
			const auto& E = State.Entries[I];
			const float Y = 260 + Row * 106;
			const bool bHere = State.Selection == I+1;
			const auto Accent = E.Game.bCareer ? Amber : Teal;
			const auto Text = bHere ? Ink : White;
			const auto Detail = bHere ? Ink : Mist;
			Box(48,Y,State.TrashX-60,95,bHere ? Accent : Card);
			const bool bTrash = State.Selection == State.Trash(I);
			const FLinearColor Red = FColor::FromHex(TEXT("FF5358"));
			const auto Bin = bTrash ? White : Red;
			const float X = State.TrashX;
			Box(X,Y,96,95,bTrash ? FColor::FromHex(TEXT("B3222B")) : FColor::FromHex(TEXT("36282F")));
			// Draw a conventional outlined bin at the panel resolution. The lid
			// overhangs the sides and both ribs follow the taper of the body.
			const auto Icon = Geo.ToPaintGeometry(FVector2f(96,95), FSlateLayoutTransform(FVector2f(X,Y)));
			auto Stroke = [&](TArray<FVector2f> Points, float Width = 5.f)
			{
				FSlateDrawElement::MakeLines(Out, Layer++, Icon, MoveTemp(Points),
					ESlateDrawEffect::None, Bin, true, Width);
			};
			Stroke({{38,29},{38,22},{40,20},{56,20},{58,22},{58,29}});
			Stroke({{23,30},{73,30}},5.5f);
			Stroke({{29,31},{32,70},{35,74},{61,74},{64,70},{67,31}});
			Stroke({{41,41},{42,63}},4.5f);
			Stroke({{55,41},{54,63}},4.5f);
			const FString Mode = E.Game.bCareer ? TEXT("Career") : TEXT("Sandbox");
			const TCHAR* Difficulty = E.bClassic ? TEXT("Classic") : FClimbDifficulty::Name(E.Mode);
			Label(70,Y+28,Mode + TEXT("   /   ") + Difficulty,23,bHere ? Ink : Accent,366);
			Label(70,Y+69,E.Game.Label(),19,Detail,348);
			if (E.bUnreadable)
			{
				Label(460,Y+48,TEXT("Save unavailable"),25,Text);
				continue;
			}
			const bool bCurrent = State.Current && *State.Current == E.Game;
			Label(455,Y+(bCurrent ? 28 : 48),FString::Printf(TEXT("%d climb%s"), E.Climbs, E.Climbs == 1 ? TEXT("") : TEXT("s")),25,Text,145);
			if (bCurrent) Label(455,Y+68,TEXT("In use"),19,Detail,145);
			if (E.Game.bCareer)
			{
				Label(620,Y+28,FString::Printf(TEXT("%d XP earned"), E.Earned),24,Text,385);
				Label(1102,Y+48,FString::Printf(TEXT("$%d"), E.Cash),25,Text,106,true);
			}
			else Label(620,Y+(E.bClassic ? 48 : 28),TEXT("80 m rope   /   Unlimited gear"),23,Text,477);
			if (!E.bClassic) Label(620,Y+68,FString::Printf(TEXT("Strength %d   Boldness %d   Technique %d"),
				E.Strength,E.Boldness,E.Technique),20,Detail,E.Game.bCareer ? 366 : 477);
		}
		FString Hint = Controls.bVR ? TEXT("Pull the trigger to select") : TEXT("Arrow keys to move     Enter to select");
		if (!Controls.bVR && !State.Entries.IsEmpty()) Hint += TEXT("     Del to delete");
		if (State.Current.IsSet()) Hint += Controls.bVR ? FString::Printf(TEXT("     %s to return"), Controls.MenuKey()) : FString(TEXT("     Esc to return"));
		if (Controls.bVR && State.Entries.Num()>State.VisibleRows)
		{
			auto PageButton = [&](int32 X, int32 Choice, const TCHAR* Text)
			{
				const bool bHere = State.Selection==Choice;
				Box(X,795,212,67,bHere ? Amber : Card);
				Label(X+26,828,Text,24,bHere ? Ink : White,165);
			};
			if (State.First>0) PageButton(48,State.Previous,TEXT("Previous"));
			if (State.First+State.VisibleRows<State.Entries.Num()) PageButton(1020,State.Next,TEXT("Next"));
			Label(282,828,State.Error.IsEmpty() ? Hint : State.Error,22,State.Error.IsEmpty() ? Mist : Amber,712);
		}
		else Label(48,823,State.Error.IsEmpty() ? Hint : State.Error,24,State.Error.IsEmpty() ? Mist : Amber,1180);
		return Layer;
	}
private:
	FSaveMenu State;
	FClimbControls Controls;
};
}

void FConfirmDialog::Draw(UWidgetComponent& Panel, bool bVR) const
{
	const auto Page = SNew(SConfirmDialog, *this, bVR);
	Panel.SetDrawSize(Page->ComputeDesiredSize(1.f));
	Panel.SetSlateWidget(Page);
	Panel.RequestRenderUpdate();
}

void FSaveMenu::Draw(UWidgetComponent& Panel, bool bVR) const
{
	if (Confirm.bOpen)
	{
		Confirm.Draw(Panel, bVR);
		return;
	}
	const auto Page = SNew(SClimberSaves, *this, bVR);
	Panel.SetDrawSize(Page->ComputeDesiredSize(1.f));
	Panel.SetSlateWidget(Page);
	Panel.RequestRenderUpdate();
}
