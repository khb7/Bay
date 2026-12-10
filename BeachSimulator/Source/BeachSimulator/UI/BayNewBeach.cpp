#include "BayNewBeach.h"
#include "BaySaveFiles.h"
#include "BaySession.h"
#include "Blueprint/WidgetTree.h"
#include "CommonInputModeTypes.h"
#include "Components/EditableTextBox.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Overlay.h"
#include "Components/SizeBox.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Styling/SlateBrush.h"
#include "Brushes/SlateRoundedBoxBrush.h"

#define LOCTEXT_NAMESPACE "Bay"

UBayNewBeach::UBayNewBeach(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer)
{
	bIsBackHandler = true;   // Back = 닫기 (기본 동작 DeactivateWidget)
}

TOptional<FUIInputConfig> UBayNewBeach::GetDesiredInputConfig() const
{
	return FUIInputConfig(ECommonInputMode::Menu, EMouseCaptureMode::NoCapture, EMouseLockMode::DoNotLock, false);
}

FString UBayNewBeach::GetName() const
{
	return NameBox ? NameBox->GetText().ToString() : FString();
}

void UBayNewBeach::BuildTree()
{
	UVerticalBox* V = WidgetTree->ConstructWidget<UVerticalBox>();
	UVerticalBoxSlot* TS = V->AddChildToVerticalBox(MakeText(FBayStyle::FontTitle, FBayStyle::Ink, LOCTEXT("NewBeachTitle", "새 해변")));
	TS->SetHorizontalAlignment(HAlign_Center);
	TS->SetPadding(FMargin(0.f, 0.f, 0.f, 14.f));

	// 줄: 왼쪽 이름표 · 오른쪽 내용
	auto Row = [this, V](const FText& Label, UWidget* Content)
	{
		UHorizontalBox* H = WidgetTree->ConstructWidget<UHorizontalBox>();
		USizeBox* LB = WidgetTree->ConstructWidget<USizeBox>();
		LB->SetWidthOverride(150.f);
		LB->SetContent(MakeText(FBayStyle::FontBody, FBayStyle::Ink, Label));
		UHorizontalBoxSlot* LS = H->AddChildToHorizontalBox(LB);
		LS->SetVerticalAlignment(VAlign_Center);
		UHorizontalBoxSlot* CS = H->AddChildToHorizontalBox(Content);
		CS->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		CS->SetVerticalAlignment(VAlign_Center);
		UVerticalBoxSlot* S = V->AddChildToVerticalBox(H);
		S->SetHorizontalAlignment(HAlign_Fill);
		S->SetPadding(FMargin(0.f, FBayStyle::Gap));
	};
	NameBox = WidgetTree->ConstructWidget<UEditableTextBox>();
	NameBox->SetHintText(LOCTEXT("NewBeachNameHint", "해변 이름"));
	{
		// 기본 상자 (흰 바탕 · 회색 글) 는 어두운 판 위에서 이름이 흐리게 보임 — 메뉴 단추와 같은 어두운 바탕 · 밝은 글 · Bay 글꼴
		FEditableTextBoxStyle St = NameBox->GetWidgetStyle();
		const FLinearColor Edge(1.f, 1.f, 1.f, 0.25f);
		St.SetBackgroundImageNormal(FSlateRoundedBoxBrush(FLinearColor(0.06f, 0.07f, 0.08f, 0.95f), 6.f, Edge, 2.f));
		St.SetBackgroundImageHovered(FSlateRoundedBoxBrush(FLinearColor(0.08f, 0.09f, 0.10f, 0.95f), 6.f, FBayStyle::Accent, 2.f));
		St.SetBackgroundImageFocused(FSlateRoundedBoxBrush(FLinearColor(0.08f, 0.09f, 0.10f, 0.95f), 6.f, FBayStyle::Accent, 2.f));
		St.SetForegroundColor(FSlateColor(FBayStyle::Ink));
		St.SetFocusedForegroundColor(FSlateColor(FBayStyle::Ink));
		St.SetFont(FBayStyle::FontInfo(FBayStyle::FontBody));
		St.TextStyle.SetColorAndOpacity(FSlateColor(FBayStyle::Ink));
		St.SetPadding(FMargin(10.f, 6.f));
		NameBox->SetWidgetStyle(St);
	}
	NameBox->OnTextCommitted.AddDynamic(this, &UBayNewBeach::OnNameCommitted);   // ui-02 t6 (R7-3): 확정 때 자름 — 치는 중 SetText 는 한글 조합을 깸
	Row(LOCTEXT("NewBeachName", "이름"), NameBox);
	// 없는 기능은 보이되 꺼짐 (설계 §2)
	Region = MakeButton(LOCTEXT("NewBeachRegionNone", "기본 해변 (준비 중)"), FBayStyle::FontBody, nullptr, false);
	Row(LOCTEXT("NewBeachRegion", "지역 프리셋"), Region);
	Condition = MakeButton(LOCTEXT("NewBeachCondNone", "기본 (준비 중)"), FBayStyle::FontBody, nullptr, false);
	Row(LOCTEXT("NewBeachCond", "시작 조건"), Condition);

	Start = MakeButton(LOCTEXT("NewBeachStart", "시작"), FBayStyle::FontBody, [this]()
	{
		if (UBaySession* Ses = UBaySession::Get(this)) { Ses->StartNewBeach(GetName()); }
	});
	UVerticalBoxSlot* SS = V->AddChildToVerticalBox(Start);
	SS->SetHorizontalAlignment(HAlign_Fill);
	SS->SetPadding(FMargin(0.f, 14.f, 0.f, 0.f));
	UBayText* Hint = MakeText(FBayStyle::FontSmall, FBayStyle::InkMuted);
	SetCloseHint(Hint, LOCTEXT("NewBeachHint", "{0} 닫기"));
	UVerticalBoxSlot* HS = V->AddChildToVerticalBox(Hint);
	HS->SetHorizontalAlignment(HAlign_Center);
	HS->SetPadding(FMargin(0.f, 12.f, 0.f, 0.f));
	WidgetTree->RootWidget = MakeMenuFrame(V, 520.f);
}

void UBayNewBeach::OnNameCommitted(const FText& Text, ETextCommit::Type Method)
{
	const FString S = Text.ToString();
	if (!NameBox) { return; }
	const FString C = BayClampBeachName(S);   // 64 글자 · 앞뒤 공백 · 서로게이트 (StartNewBeach 와 같은 함수)
	if (C != S) { NameBox->SetText(FText::FromString(C)); }   // 확정 뒤 — 조합 중인 글자가 없음
}

void UBayNewBeach::TestSetName(const FString& S)
{
	if (!NameBox) { return; }
	NameBox->SetText(FText::FromString(S));
	NameBox->OnTextChanged.Broadcast(NameBox->GetText());   // 치는 것과 같은 알림 (Slate 가 글을 바꿀 때 HandleOnTextChanged → 이것)
}

void UBayNewBeach::TestCommitName()
{
	if (NameBox) { NameBox->OnTextCommitted.Broadcast(NameBox->GetText(), ETextCommit::OnEnter); }   // Enter 와 같은 알림
}

void UBayNewBeach::NativeOnActivated()
{
	Super::NativeOnActivated();
	if (NameBox) { NameBox->SetText(FText::FromString(BaySaveFiles::DefaultName())); }   // 열 때마다 (스택이 위젯을 다시 쓸 수 있음)
}

#undef LOCTEXT_NAMESPACE
