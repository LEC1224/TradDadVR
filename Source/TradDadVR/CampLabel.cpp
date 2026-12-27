#include "CampLabel.h"

#include "Brushes/SlateRoundedBoxBrush.h"
#include "Components/WidgetComponent.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Text/STextBlock.h"

void FCampLabel::Initialize(AActor* Owner)
{
	auto* Component = NewObject<UWidgetComponent>(Owner);
	Owner->AddInstanceComponent(Component);
	Component->SetupAttachment(Owner->GetRootComponent());
	Component->SetAbsolute(true, true, true);
	Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Component->SetCastShadow(false);
	Component->SetBlendMode(EWidgetBlendMode::Masked);
	Component->SetTickWhenOffscreen(true);
	Component->SetManuallyRedraw(true);
	Component->SetVisibility(false);
	Component->RegisterComponent();
	Component->SetTickMode(ETickMode::Disabled);
	Panel = Component;
}

void FCampLabel::SetMaterial(UMaterialInterface* Material)
{
	if (Panel.IsValid()) Panel->SetMaterial(0, Material);
}

void FCampLabel::Show(const FString& Text, const FVector& Position, const FVector& Eye, double Height)
{
	if (!Panel.IsValid()) return;
	const bool bRedraw = Last != Text || !Panel->IsVisible();
	if (Last != Text)
	{
		static const FSlateRoundedBoxBrush Paper(FLinearColor(.012f, .046f, .047f, .97f), 14.f);
		const auto Sign = SNew(SBorder)
			.BorderImage(&Paper)
			.Padding(FMargin(24.f, 11.f))
			.HAlign(HAlign_Center)
			.VAlign(VAlign_Center)
			[
				SNew(STextBlock)
				.Text(FText::FromString(Text))
				.Font(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 32))
				.ColorAndOpacity(FLinearColor(.99f, .88f, .64f))
			];
		Sign->SlatePrepass(1.f);
		Panel->SetDrawSize(Sign->GetDesiredSize() + FVector2D(4., 4.));
		Panel->SetSlateWidget(Sign);
		Last = Text;
	}
	Panel->SetWorldTransform(FTransform((Eye - Position).Rotation(), Position, FVector(Height / 80.)));
	Panel->SetVisibility(true);
	if (bRedraw) Panel->RequestRenderUpdate();
}

void FCampLabel::Hide()
{
	if (!Panel.IsValid() || !Panel->IsVisible()) return;
	Panel->SetVisibility(false);
	Panel->SetComponentTickEnabled(false);
}
