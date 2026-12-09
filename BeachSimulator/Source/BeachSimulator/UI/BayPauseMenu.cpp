#include "BayPauseMenu.h"
#include "BaySession.h"
#include "BaySettingsScreen.h"
#include "BayUISubsystem.h"
#include "Blueprint/WidgetTree.h"
#include "CommonInputModeTypes.h"
#include "Components/Overlay.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"

#define LOCTEXT_NAMESPACE "Bay"

UBayPauseMenu::UBayPauseMenu(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer)
{
	bIsBackHandler = true;   // Back (Esc · B) = 닫기 (기본 동작 DeactivateWidget)
}

TOptional<FUIInputConfig> UBayPauseMenu::GetDesiredInputConfig() const
{
	return FUIInputConfig(ECommonInputMode::Menu, EMouseCaptureMode::NoCapture, EMouseLockMode::DoNotLock, false);
}

FReply UBayPauseMenu::NativeOnPreviewKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	// 패드 메뉴 버튼 (Start) 도 연 버튼이라 닫는다 (Esc 와 같은 토글). CommonUI Back 은 Esc · B 뿐
	if (InKeyEvent.GetKey() == EKeys::Gamepad_Special_Right && !InKeyEvent.IsRepeat())
	{
		DeactivateWidget();
		return FReply::Handled();
	}
	return Super::NativeOnPreviewKeyDown(InGeometry, InKeyEvent);
}

UWidget* UBayPauseMenu::NativeGetDesiredFocusTarget() const
{
	return Items[(int32)EBayPauseItem::Resume];
}

void UBayPauseMenu::BuildTree()
{
	UVerticalBox* V = WidgetTree->ConstructWidget<UVerticalBox>();
	UVerticalBoxSlot* TS = V->AddChildToVerticalBox(MakeText(FBayStyle::FontTitle, FBayStyle::Ink, LOCTEXT("PauseTitle", "일시정지")));
	TS->SetHorizontalAlignment(HAlign_Center);
	TS->SetPadding(FMargin(0.f, 0.f, 0.f, 14.f));

	struct FItem { FText Label; bool bEnabled; };
	const FItem Defs[(int32)EBayPauseItem::Count] = {
		{ LOCTEXT("PauseResume", "계속"), true },
		{ LOCTEXT("PauseSkipTime", "시간 건너뛰기"), false },
		{ LOCTEXT("PausePhoto", "사진 모드"), false },
		{ LOCTEXT("PauseSave", "저장"), false },          // ui-02
		{ LOCTEXT("PauseSettings", "설정"), true },
		{ LOCTEXT("PauseTitleScreen", "타이틀로"), true },  // t6 (R2): 확인창 → 예 → UBaySession::ReturnToTitle
	};
	for (int32 k = 0; k < (int32)EBayPauseItem::Count; ++k)
	{
		TFunction<void()> Click;
		if (k == (int32)EBayPauseItem::Resume) { Click = [this]() { DeactivateWidget(); }; }
		else if (k == (int32)EBayPauseItem::Settings)
		{
			Click = [this]()
			{
				if (UBayUISubsystem* Sub = UBayUISubsystem::Get(this)) { Sub->Push(EBayUILayer::Menu, UBaySettingsScreen::StaticClass()); }   // 같은 Menu 층 위로 쌓임
			};
		}
		else if (k == (int32)EBayPauseItem::Title)
		{
			Click = [this]()
			{
				UBayUISubsystem* Sub = UBayUISubsystem::Get(this);
				if (!Sub) { return; }
				TWeakObjectPtr<UBayPauseMenu> Self(this);
				Sub->Confirm(LOCTEXT("PauseTitleConfirm", "저장하지 않은 변화는 사라집니다"), [Self](bool bYes)
				{
					UBaySession* Ses = bYes && Self.IsValid() ? UBaySession::Get(Self.Get()) : nullptr;
					if (Ses) { Ses->ReturnToTitle(); }   // 다음 틱에 같은 맵을 다시 엶 → 시뮬 없음 → 타이틀
				});
			};
		}
		Items[k] = MakeButton(Defs[k].Label, FBayStyle::FontBody, MoveTemp(Click), Defs[k].bEnabled);
		UVerticalBoxSlot* S = V->AddChildToVerticalBox(Items[k]);
		S->SetHorizontalAlignment(HAlign_Fill);
		S->SetPadding(FMargin(0.f, FBayStyle::Gap * 0.5f));
	}
	UBayText* Hint = MakeText(FBayStyle::FontSmall, FBayStyle::InkMuted);
	SetCloseHint(Hint, LOCTEXT("PauseHint", "{0} 닫기"));   // 장치별 Back 글자 (Esc / B)
	UVerticalBoxSlot* HS = V->AddChildToVerticalBox(Hint);
	HS->SetHorizontalAlignment(HAlign_Center);
	HS->SetPadding(FMargin(0.f, 12.f, 0.f, 0.f));
	WidgetTree->RootWidget = MakeMenuFrame(V, 360.f);
}

#undef LOCTEXT_NAMESPACE
