#include "BayStyle.h"
#include "BayInput.h"
#include "BayPlayerController.h"
#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Components/Border.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "Styling/CoreStyle.h"

namespace
{
	float GTextScale = 1.f;
	int32 GTextScaleSerial = 0;
}

void FBayStyle::SetTextScale(float Scale)
{
	const float S = FMath::Clamp(Scale, 0.5f, 3.f);
	if (S != GTextScale) { GTextScale = S; ++GTextScaleSerial; }
}

float FBayStyle::GetTextScale() { return GTextScale; }

int32 FBayStyle::GetTextScaleSerial() { return GTextScaleSerial; }

int32 FBayStyle::Font(int32 Base)
{
	return FMath::Max(MinFont, FMath::RoundToInt(Base * GTextScale));
}

FSlateFontInfo FBayStyle::FontInfo(int32 Base)
{
	// 엔진 기본 글꼴 (한글은 엔진 대체 글꼴로) — 글꼴 에셋은 겉모습 단계
	return FCoreStyle::GetDefaultFontStyle("Regular", Font(Base));
}

// ---- 단추 ----

UBayButton::UBayButton(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer)
{
	OnClicked.AddDynamic(this, &UBayButton::HandleClicked);
}

void UBayButton::HandleClicked()
{
	if (OnClick) { OnClick(); }
}

void UBayButton::Restyle(bool bFocused)
{
	const bool bOn = GetIsEnabled();
	const int32 Want = !bOn ? 0 : bFocused ? 1 : bSelected ? 2 : 3;
	if (Want == ShownStyle) { return; }
	ShownStyle = Want;
	const FLinearColor Edge = Want == 1 ? FBayStyle::Accent : Want == 2 ? FBayStyle::Accent * FLinearColor(1.f, 1.f, 1.f, 0.55f) : FLinearColor(1.f, 1.f, 1.f, 0.12f);
	const FLinearColor Fill = Want == 1 ? FLinearColor(0.16f, 0.12f, 0.06f, 0.95f) : FBayStyle::Paper;
	const float Width = Want == 1 ? 3.f : 2.f;
	FButtonStyle S;
	S.SetNormal(FSlateRoundedBoxBrush(Fill, 6.f, Edge, Width));
	S.SetHovered(FSlateRoundedBoxBrush(FLinearColor(0.12f, 0.10f, 0.06f, 0.95f), 6.f, FBayStyle::Accent, Width));
	S.SetPressed(FSlateRoundedBoxBrush(FLinearColor(0.2f, 0.14f, 0.05f, 0.95f), 6.f, FBayStyle::Accent, 3.f));
	S.SetDisabled(FSlateRoundedBoxBrush(FLinearColor(0.02f, 0.02f, 0.02f, 0.4f), 6.f, FLinearColor(1.f, 1.f, 1.f, 0.06f), 2.f));
	S.SetNormalPadding(FMargin(14.f, 8.f));
	S.SetPressedPadding(FMargin(14.f, 9.f, 14.f, 7.f));
	SetStyle(S);
	if (Label) { Label->SetColorAndOpacity(FSlateColor(!bOn ? FBayStyle::InkMuted : (Want == 1 || Want == 2) ? FBayStyle::Accent : FBayStyle::Ink)); }
}

// ---- 위젯 바탕 ----

TSharedRef<SWidget> UBayWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget) { BuildTree(); }
	FontSerial = FBayStyle::GetTextScaleSerial();
	return Super::RebuildWidget();
}

void UBayWidget::RefreshFonts()
{
	FontSerial = FBayStyle::GetTextScaleSerial();
	if (!WidgetTree) { return; }
	WidgetTree->ForEachWidget([](UWidget* W) { if (UBayText* T = Cast<UBayText>(W)) { T->ApplyScale(); } });
}

int32 UBayWidget::GetFirstTextSize() const
{
	int32 Size = -1;
	if (WidgetTree)
	{
		WidgetTree->ForEachWidget([&Size](UWidget* W) { if (const UBayText* T = Cast<UBayText>(W); T && Size < 0) { Size = T->GetAppliedSize(); } });
	}
	return Size;
}

void UBayWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (FontSerial != FBayStyle::GetTextScaleSerial()) { RefreshFonts(); }
	for (UBayButton* B : Buttons)
	{
		if (B) { B->Restyle(B->HasKeyboardFocus()); }
	}
}

void UBayWidget::NativeOnActivated()
{
	Super::NativeOnActivated();
	if (FontSerial != FBayStyle::GetTextScaleSerial()) { RefreshFonts(); }   // 통에서 다시 꺼낸 위젯
	if (CloseHintText)
	{
		if (ABayPlayerController* PC = Cast<ABayPlayerController>(GetOwningPlayer()))
		{
			CloseHintPC = PC;
			CloseHintHandle = PC->OnDeviceChanged.AddWeakLambda(this, [this](EBayDevice) { RefreshCloseHint(); });
		}
		RefreshCloseHint();
	}
}

void UBayWidget::NativeOnDeactivated()
{
	if (ABayPlayerController* PC = CloseHintPC.Get()) { PC->OnDeviceChanged.Remove(CloseHintHandle); }
	CloseHintPC.Reset();
	CloseHintHandle.Reset();
	Super::NativeOnDeactivated();
}

void UBayWidget::SetCloseHint(UBayText* Text, const FText& Format)
{
	CloseHintText = Text;
	CloseHintFormat = Format;
	RefreshCloseHint();
}

void UBayWidget::RefreshCloseHint()
{
	if (!CloseHintText) { return; }
	const ABayPlayerController* PC = Cast<ABayPlayerController>(GetOwningPlayer());
	const EBayDevice D = PC ? PC->GetDevice() : EBayDevice::MouseKeyboard;
	CloseHintText->SetText(FText::Format(CloseHintFormat, BayGlyph(TEXT("Back"), D)));
}

FText UBayWidget::GetCloseHintText() const
{
	return CloseHintText ? CloseHintText->GetText() : FText::GetEmpty();
}

UBayText* UBayWidget::MakeText(int32 Size, const FLinearColor& Color, const FText& Content)
{
	UBayText* T = WidgetTree->ConstructWidget<UBayText>();
	T->BaseSize = Size;
	T->ApplyScale();
	T->SetColorAndOpacity(FSlateColor(Color));
	T->SetShadowOffset(FVector2D(1.0, 1.0));
	T->SetShadowColorAndOpacity(FBayStyle::Shadow);
	if (!Content.IsEmpty()) { T->SetText(Content); }
	return T;
}

UBayButton* UBayWidget::MakeButton(const FText& Content, int32 Size, TFunction<void()> OnClick, bool bEnabled)
{
	UBayButton* B = WidgetTree->ConstructWidget<UBayButton>();
	B->Label = MakeText(Size, FBayStyle::Ink, Content);
	B->Label->SetJustification(ETextJustify::Center);
	B->SetContent(B->Label);
	B->OnClick = MoveTemp(OnClick);
	B->SetIsEnabled(bEnabled);
	B->Restyle(false);
	Buttons.Add(B);
	return B;
}

UOverlay* UBayWidget::MakeMenuFrame(UWidget* PanelContent, float MinWidth)
{
	UOverlay* Root = WidgetTree->ConstructWidget<UOverlay>();
	UBorder* Dim = WidgetTree->ConstructWidget<UBorder>();
	Dim->SetBrushColor(FBayStyle::Dim);
	Dim->SetVisibility(ESlateVisibility::Visible);   // 뒤 (게임 뷰포트) 로 클릭이 안 감
	UOverlaySlot* DS = Root->AddChildToOverlay(Dim);
	DS->SetHorizontalAlignment(HAlign_Fill);
	DS->SetVerticalAlignment(VAlign_Fill);
	UBorder* Panel = WidgetTree->ConstructWidget<UBorder>();
	Panel->SetBrush(FSlateRoundedBoxBrush(FBayStyle::PaperSolid, 10.f, FLinearColor(1.f, 1.f, 1.f, 0.1f), 1.f));
	Panel->SetPadding(FMargin(28.f, 22.f));
	Panel->SetContent(PanelContent);
	USizeBox* Size = WidgetTree->ConstructWidget<USizeBox>();
	Size->SetMinDesiredWidth(MinWidth);
	Size->SetContent(Panel);
	UOverlaySlot* PS = Root->AddChildToOverlay(Size);
	PS->SetHorizontalAlignment(HAlign_Center);
	PS->SetVerticalAlignment(VAlign_Center);
	PS->SetPadding(FMargin(FBayStyle::Margin));
	return Root;
}
