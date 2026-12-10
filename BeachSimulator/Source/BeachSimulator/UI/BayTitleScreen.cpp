#include "BayTitleScreen.h"
#include "BaySession.h"
#include "BaySaveFiles.h"
#include "BayBeachList.h"
#include "BayNewBeach.h"
#include "BaySettingsScreen.h"
#include "BayUISubsystem.h"
#include "Blueprint/WidgetTree.h"
#include "CommonInputModeTypes.h"
#include "Components/Overlay.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Kismet/KismetSystemLibrary.h"

#define LOCTEXT_NAMESPACE "Bay"

TOptional<FUIInputConfig> UBayTitleScreen::GetDesiredInputConfig() const
{
	return FUIInputConfig(ECommonInputMode::Menu, EMouseCaptureMode::NoCapture, EMouseLockMode::DoNotLock, false);
}

UWidget* UBayTitleScreen::NativeGetDesiredFocusTarget() const
{
	return Items[(int32)EBayTitleItem::NewBeach];
}

void UBayTitleScreen::NativeOnActivated()
{
	Super::NativeOnActivated();
	if (UBayButton* C = Items[(int32)EBayTitleItem::Continue]) { C->SetIsEnabled(BaySaveFiles::HasAny()); }
}

void UBayTitleScreen::BuildTree()
{
	// bIsBackHandler 꺼짐 (기본) — Esc · B 로 타이틀이 닫히지 않는다
	UVerticalBox* V = WidgetTree->ConstructWidget<UVerticalBox>();
	UVerticalBoxSlot* TS = V->AddChildToVerticalBox(MakeText(FBayStyle::FontTitle, FBayStyle::Ink, LOCTEXT("TitleName", "해변 시뮬레이터")));
	TS->SetHorizontalAlignment(HAlign_Center);
	TS->SetPadding(FMargin(0.f, 0.f, 0.f, 14.f));

	struct FItem { FText Label; bool bEnabled; };
	const FItem Defs[(int32)EBayTitleItem::Count] = {
		{ LOCTEXT("TitleNewBeach", "새 해변"), true },
		{ LOCTEXT("TitleContinue", "이어하기"), BaySaveFiles::HasAny() },   // ui-02 t4: 저장이 하나 이상
		{ LOCTEXT("TitleSettings", "설정"), true },
		{ LOCTEXT("TitleQuit", "종료"), true },
	};
	for (int32 k = 0; k < (int32)EBayTitleItem::Count; ++k)
	{
		TFunction<void()> Click;
		switch ((EBayTitleItem)k)
		{
		case EBayTitleItem::NewBeach:
			Click = [this]() { if (UBayUISubsystem* Sub = UBayUISubsystem::Get(this)) { Sub->Push(EBayUILayer::Menu, UBayNewBeach::StaticClass()); } };   // ui-02 t4: 이름 · 시작
			break;
		case EBayTitleItem::Continue:
			Click = [this]() { if (UBayUISubsystem* Sub = UBayUISubsystem::Get(this)) { Sub->Push(EBayUILayer::Menu, UBayBeachList::StaticClass()); } };   // ui-02 t4: 해변 목록
			break;
		case EBayTitleItem::Settings:
			Click = [this]() { if (UBayUISubsystem* Sub = UBayUISubsystem::Get(this)) { Sub->Push(EBayUILayer::Menu, UBaySettingsScreen::StaticClass()); } };   // 같은 Menu 층 위로 — 닫으면 타이틀
			break;
		case EBayTitleItem::Quit:
			Click = [this]() { UKismetSystemLibrary::QuitGame(this, GetOwningPlayer(), EQuitPreference::Quit, false); };
			break;
		default: break;
		}
		Items[k] = MakeButton(Defs[k].Label, FBayStyle::FontBody, MoveTemp(Click), Defs[k].bEnabled);
		UVerticalBoxSlot* S = V->AddChildToVerticalBox(Items[k]);
		S->SetHorizontalAlignment(HAlign_Fill);
		S->SetPadding(FMargin(0.f, FBayStyle::Gap * 0.5f));
	}
	WidgetTree->RootWidget = MakeMenuFrame(V, 360.f);
}

#undef LOCTEXT_NAMESPACE
