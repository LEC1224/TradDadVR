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
		}
	}
	Entries.Sort([](const FEntry& A, const FEntry& B)
	{
		if (A.Game.Id == B.Game.Id) return A.Game.bCareer && !B.Game.bCareer;
		return A.Game.Id > B.Game.Id;
	});
	Selection = Entries.IsEmpty() ? 0 : 2;
	if (Current)
		for (int32 I = 0; I < Entries.Num(); ++I)
			if (Entries[I].Game == *Current) Selection = I + 2;
	First = FMath::Max(0, Selection - 1 - VisibleRows);
}

namespace CareerSetup
{
using D = FClimbDifficulty;
struct FSetting
{
	const TCHAR* Title;
	bool D::*Toggle;
	int32 D::*Value = nullptr;
	int32 Low = 0, High = 0, Step = 1;
	bool D::*Enabled = nullptr;
};
constexpr FSetting Rows[] = {
	{TEXT("Gear prices"), nullptr, &D::Prices, 50,150,5},
	{TEXT("XP per upgrade"), nullptr, &D::Training, 50,200,5},
	{TEXT("Hospital fees"), &D::bHospital},
	{TEXT("Fee per metre fallen"), nullptr, &D::FeePerMetre, 1,20,1,&D::bHospital},
	{TEXT("Fatal falls delete this save"), &D::bFatal},
	{TEXT("Fatal ground fall from"), nullptr, &D::FatalMetres, 1,50,1,&D::bFatal},
	{TEXT("Dropped gear stays down"), &D::bDrop},
	{TEXT("Weak gear can rip out"), &D::bRip},
	{TEXT("Worst red hold chance"), nullptr, &D::Worst, 0,100,1,&D::bRip},
	{TEXT("First yellow hold chance"), nullptr, &D::Yellow, 0,100,1,&D::bRip}
};
constexpr int32 Count = UE_ARRAY_COUNT(Rows);
constexpr float Left = 506.f, Width = 536.f;
constexpr int32 RowY(int32 Row) { return 94 + Row * 64; }

int32 Target(FVector2D P, bool bCustom)
{
	if (P.X < 48 || P.X >= 1232) return INDEX_NONE;
	if (P.Y >= 782 && P.Y < 854)
		return P.X < 350 ? (bCustom ? Count : 4) : bCustom && P.X >= 772 ? Count+1 : INDEX_NONE;
	if (bCustom)
	{
		for (int32 I=0; I<Count; ++I)
			if (P.Y >= RowY(I) && P.Y < RowY(I)+58) return I;
	}
	else for (int32 I=0; I<4; ++I)
		if (P.Y >= 104 + 166*I && P.Y < 258 + 166*I) return I;
	return INDEX_NONE;
}
}

bool FCareerSetup::Update(float Across, float Vertical, bool bAccept, bool bCancel, const FVector2D* Point,
	bool bHeld, bool& Changed)
{
	using namespace CareerSetup;
	const bool bCustom = Page == EPage::Custom;
	const int32 Back = bCustom ? Count : 4;
	const int32 Previous = Focus;
	int32 Direction = 0;
	if (!bHeld) Drag = INDEX_NONE;
	if (Point) Focus = Drag != INDEX_NONE ? Drag : Target(*Point,bCustom);
	else if (FMath::Max(FMath::Abs(Across),FMath::Abs(Vertical)) < .3f) bCentered = true;
	else if (bCentered && FMath::Max(FMath::Abs(Across),FMath::Abs(Vertical)) > .6f)
	{
		bCentered = false;
		if (FMath::Abs(Vertical) >= FMath::Abs(Across))
			Focus = FMath::Clamp(Focus + (Vertical > 0.f ? -1 : 1),0,Back + int32(bCustom));
		else if (bCustom && Focus >= Back) Focus = Across > 0.f ? Back + 1 : Back;
		else Direction = Across > 0.f ? 1 : -1;
	}
	Changed |= Focus != Previous;
	if (bCancel || (bAccept && Focus == Back))
	{
		*this = {};
		if (bCustom) { Page = EPage::Presets; Focus = 3; }
		Changed = true;
		return false;
	}
	if (Focus == INDEX_NONE) return false;
	if (bAccept && !bCustom)
	{
		Rules = D::Preset(D::EMode(Focus));
		if (Rules.Mode != D::EMode::Custom) return true;
		Page = EPage::Custom;
		Focus = 0;
		bCentered = false;
		Changed = true;
		return false;
	}
	if (!bCustom) return false;
	if (Focus >= Count) return bAccept && Focus == Count + 1;
	const auto& Row = Rows[Focus];
	if (Row.Enabled && !(Rules.*Row.Enabled)) return false;
	if (Row.Toggle)
	{
		if (bAccept || Direction)
		{
			bool& Flag = Rules.*Row.Toggle;
			Flag = Direction ? Direction > 0 : !Flag;
			Changed = true;
		}
	}
	else
	{
		int32& Value = Rules.*Row.Value;
		const int32 Before = Value;
		if (Point && bAccept && Point->X >= Left-30. && Point->X <= Left+Width+30.) Drag = Focus;
		if (Point && Drag == Focus && Point->X >= 0.)
			Value = Row.Low + Row.Step * FMath::RoundToInt((Point->X-Left)/Width * (Row.High-Row.Low)/Row.Step);
		else Value += Row.Step * Direction;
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
	if (P.Y>=108 && P.Y<188) return P.X<628 ? 0 : P.X>=652 ? 1 : INDEX_NONE;
	if (P.Y>=260 && P.Y<790)
	{
		const int32 Row = int32((P.Y-260)/106);
		if (P.Y<355+Row*106 && Entries.IsValidIndex(First+Row))
		{
			if (P.X >= TrashX) return Trash(First+Row);
			if (P.X < TrashX-12) return First+Row+2;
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
	Selection = Entries.IsEmpty() ? 0 : FMath::Min(Index,Entries.Num()-1)+2;
}

bool FSaveMenu::Update(float Across, float Vertical, bool bSelect, bool bBack, const FVector2D* Point, bool bDelete, bool bHeld)
{
	const bool bAccept = bSelect && !bSelected;
	const bool bCancel = bBack && !bClosing;
	bSelected = bSelect;
	bClosing = bBack;
	if (Setup.Page != FCareerSetup::EPage::Saves)
	{
		const bool bStart = Setup.Update(Across, Vertical, bAccept, bCancel, Point, bHeld, bChanged);
		bCentered = false;
		return bStart;
	}
	auto Choose = [&]()
	{
		if (Selection != 0) return Selection == 1 || !Entries[Selection-2].bUnreadable;
		Setup = {};
		Setup.Page = FCareerSetup::EPage::Presets;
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
	else if (bDelete && !Point && Entries.IsValidIndex(Selection-2)) AskDelete(Selection-2);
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
		if (FMath::Abs(Across) > FMath::Abs(Vertical))
			Selection = LastCreate = Across > 0.f ? 1 : 0;
		else if (Selection < 2)
		{
			if (!Entries.IsEmpty()) Selection = Vertical < 0.f ? 2 : Entries.Num() + 1;
		}
		else
		{
			Selection += Vertical > 0.f ? -1 : 1;
			if (Selection < 2 || Selection > Entries.Num() + 1) Selection = LastCreate;
		}
		First = FMath::Clamp(First, FMath::Max(0, Selection - 1 - VisibleRows), FMath::Max(0, Selection - 2));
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
		auto Label = [&](float X, float Y, FString String, int32 Size, FLinearColor Color, float Max = 560.f, bool bRight = false)
		{
			auto Font = FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), Size);
			while (Size > 15 && Measure->Measure(String, Font).X > Max) Font.Size = --Size;
			const FVector2f Extent = Measure->Measure(String, Font);
			FSlateDrawElement::MakeText(Out, Layer++, Geo.ToPaintGeometry(Extent,
				FSlateLayoutTransform(FVector2f(X - (bRight ? Extent.X : 0.f), Y - Extent.Y*.5f))),
				String, Font, ESlateDrawEffect::None, Color);
		};
		Box(0,0,1280,878,Ink);
		if (State.Setup.Page != FCareerSetup::EPage::Saves)
		{
			using namespace CareerSetup;
			const auto Red = FColor::FromHex(TEXT("FF8880"));
			const auto& Setup = State.Setup;
			const bool bCustom = Setup.Page == FCareerSetup::EPage::Custom;
			const int32 Back = bCustom ? Count : 4;
			Label(48,48,bCustom ? TEXT("Custom career") : TEXT("New career"),36,White);
			Label(1232,49,bCustom ? TEXT("Green, white and fixed draws always hold") :
				TEXT("Choose a difficulty for this save"),22,Mist,720,true);
			if (!bCustom)
			{
				const TCHAR* Title[] = {TEXT("Easy"), TEXT("Medium"), TEXT("Hard"), TEXT("Choose your own rules")};
				const TCHAR* Economy[] = {TEXT("Gear 80%    Training 75%"), TEXT("Gear 100%    Training 100%"),
					TEXT("Gear 110%    Training 125%"), TEXT("Prices, XP, falls and gear")};
				const TCHAR* Fall[] = {TEXT("Survive any ground fall without a hospital fee."),
					TEXT("Ground falls cost $4 per metre, up to your cash balance."),
					TEXT("A ground fall of 15 m or more permanently deletes this save."),
					TEXT("Set hospital fees and choose whether a fall can end your career.")};
				const TCHAR* Gear[] = {TEXT("All seated gear holds. Dropped pieces return to your harness."),
					TEXT("Dropped gear returns. Weak pieces have a 50–100% chance to hold."),
					TEXT("Shorter falls cost $4/m. Drops stay down. Weak pieces hold 33–100% of the time."),
					TEXT("Adjust drop recovery and how likely weak placements are to hold.")};
				for (int32 I=0; I<4; ++I)
				{
					const float Y = 104 + I*166;
					const bool bHere = Setup.Focus == I;
					const FLinearColor Accent = I == 0 ? Teal : I == 2 ? FLinearColor(Red) : Amber;
					Box(48,Y,1184,154,bHere ? Accent : Card);
					Label(72,Y+32,D::Name(D::EMode(I)),29,bHere ? Ink : Accent,324);
					Label(72,Y+76,Title[I],22,bHere ? Ink : White,324);
					Label(72,Y+117,Economy[I],19,bHere ? Ink : Mist,324);
					Label(418,Y+53,Fall[I],23,bHere ? Ink : I == 2 ? FLinearColor(Red) : White,787);
					Label(418,Y+104,Gear[I],21,bHere ? Ink : Mist,787);
				}
			}
			else
			{
				const auto& R = Setup.Rules;
				for (int32 I=0; I<Count; ++I)
				{
					const auto& Row = Rows[I];
					const bool bEnabled = !Row.Enabled || R.*Row.Enabled;
					const bool bHere = Setup.Focus == I;
					const float Y = RowY(I);
					const FLinearColor Color = !bEnabled ? Mist * .46f : bHere ? Ink : White;
					Box(48,Y,1184,58,bHere ? Teal : Card);
					Label(70,Y+29,Row.Title,23,Color,416);
					if (Row.Toggle)
					{
						const bool bOn = R.*Row.Toggle;
						Box(1056,Y+7,152,44,bOn ? (Row.Toggle == &D::bFatal ? FLinearColor(Red) : Teal) : Ink);
						Label(1159,Y+29,bOn ? TEXT("On") : TEXT("Off"),21,bOn ? Ink : White,122,true);
						Box(bOn ? 1171 : 1067,Y+14,26,30,bOn ? Ink : Mist);
						continue;
					}
					const int32 Value = R.*Row.Value;
					const float Length = Width * (Value - Row.Low) / (Row.High - Row.Low);
					Box(Left,Y+24,Width,10,Ink);
					if (Length > 0) Box(Left,Y+24,Length,10,bHere ? White : Teal);
					Box(Left+Length-11,Y+10,22,38,bHere ? Ink : Color);
					const FString Number = FString::FromInt(Value);
					const FString Amount = Row.Value == &D::FeePerMetre ? FString(TEXT("$")) + Number :
						Number + (Row.Value == &D::FatalMetres ? TEXT(" m") : TEXT("%"));
					Label(1202,Y+29,Amount,23,Color,133,true);
				}
				Box(772,782,460,72,Setup.Focus == Back+1 ? Amber : Card);
				Label(875,818,TEXT("Start career"),27,Setup.Focus == Back+1 ? Ink : White);
				Label(48,754,Controls.bVR ? TEXT("Pull the trigger to toggle or drag a slider") :
					TEXT("Up / Down to select     Left / Right to adjust     Enter to toggle or start"),19,Mist,1184);
			}
			Box(48,782,302,72,Setup.Focus == Back ? White : Card);
			Label(142,818,TEXT("Back"),26,Setup.Focus == Back ? Ink : White);
			if (!State.Error.IsEmpty()) Label(368,818,State.Error,19,Amber,390);
			return Layer;
		}

		Label(48,57,TEXT("Trad Dad VR"),42,White);
		Label(1232,60,TEXT("Select a save"),29,Mist,400,true);
		for (int32 I : {0, 1})
		{
			const int32 X = 48 + I*604;
			const bool bHere = State.Selection == I;
			Box(X,108,580,80,bHere ? I ? Teal : Amber : Card);
			Label(X+26,148,I ? TEXT("+   New sandbox") : TEXT("+   New career"),29,bHere ? Ink : White);
		}
		if (State.Entries.IsEmpty())
		{
			Label(48,301,TEXT("Career"),32,Amber);
			Label(48,363,TEXT("Start with nuts, a 20 m rope and five pieces per side."),27,White,1160);
			Label(48,411,TEXT("Earn money for climbs and spend XP at the fingerboard."),27,Mist,1160);
			Label(48,558,TEXT("Sandbox"),32,Teal);
			Label(48,620,TEXT("Climb any route with unlimited gear and an 80 m rope."),27,White,1160);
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
			const bool bHere = State.Selection == I+2;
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
			Label(70,Y+28,E.Game.bCareer ? FClimbDifficulty::Name(E.Mode) : TEXT("Sandbox"),25,bHere ? Ink : Accent,250);
			if (State.Current && *State.Current == E.Game) Label(330,Y+28,TEXT("In use"),19,Detail,105);
			Label(70,Y+69,E.Game.Label(),19,Detail,348);
			if (E.bUnreadable)
			{
				Label(460,Y+48,TEXT("Save unavailable"),25,Text);
				continue;
			}
			Label(458,Y+48,FString::Printf(TEXT("%d climb%s"), E.Climbs, E.Climbs == 1 ? TEXT("") : TEXT("s")),26,Text,145);
			if (E.Game.bCareer)
			{
				Label(620,Y+28,FString::Printf(TEXT("%d XP earned"), E.Earned),24,Text,385);
				Label(620,Y+68,FString::Printf(TEXT("Strength %d   Boldness %d   Technique %d"),
					E.Strength,E.Boldness,E.Technique),20,Detail,366);
				Label(1102,Y+48,FString::Printf(TEXT("$%d"), E.Cash),25,Text,106,true);
			}
			else Label(620,Y+48,TEXT("80 m rope   /   Unlimited gear"),24,Detail,477);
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
