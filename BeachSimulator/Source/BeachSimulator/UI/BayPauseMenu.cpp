#include "BayPauseMenu.h"
#include "BaySession.h"
#include "BaySettingsScreen.h"
#include "BayUISubsystem.h"
#include "BayConfirm.h"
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

void UBayPauseMenu::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	// ui-02 t4: 저장 단추 — 저장할 수 있을 때만 켬, 저장 중엔 글자 "저장 중…" (보이는 상태가 바뀔 때만 씀)
	if (UBayButton* B = Items[(int32)EBayPauseItem::Save])
	{
		const UBaySession* Ses = UBaySession::Get(this);
		FText Why;
		const int32 Want = Ses && Ses->IsSaving() ? 2 : Ses && Ses->CanSaveNow(Why) ? 1 : 0;
		if (Want != ShownSave)
		{
			ShownSave = Want;
			B->SetIsEnabled(Want == 1);
			if (B->Label) { B->Label->SetText(Want == 2 ? LOCTEXT("PauseSaving", "저장 중…") : LOCTEXT("PauseSave", "저장")); }
			B->SetToolTipText(Want == 0 ? Why : FText::GetEmpty());
		}
	}
	Super::NativeTick(MyGeometry, InDeltaTime);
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
		{ LOCTEXT("PauseSave", "저장"), false },          // ui-02 t4: NativeTick 이 CanSaveNow 로 켬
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
		else if (k == (int32)EBayPauseItem::Save)
		{
			Click = [this]() { if (UBaySession* Ses = UBaySession::Get(this)) { Ses->SaveNow(); } };   // 결과는 HUD 모서리 (저장 중 · 저장함 · 실패)
		}
		else if (k == (int32)EBayPauseItem::Title)
		{
			// ui-02 t4 세 갈래: 저장하고 나가기 (저장 못 하면 꺼짐) / 저장 안 하고 나가기 / 취소. 저장 실패면 한 번 더 묻는다
			Click = [this]()
			{
				UBayUISubsystem* Sub = UBayUISubsystem::Get(this);
				UBaySession* Ses = UBaySession::Get(this);
				if (!Sub || !Ses) { return; }
				FText Why;
				const bool bCanSave = Ses->CanSaveNow(Why);
				TWeakObjectPtr<UBaySession> WSes(Ses);
				Sub->Confirm3(LOCTEXT("PauseTitleConfirm", "저장하지 않은 변화는 사라집니다"), LOCTEXT("PauseTitleSave", "저장하고 나가기"), LOCTEXT("PauseTitleNoSave", "저장 안 하고 나가기"),
					LOCTEXT("PauseTitleCancel", "취소"), bCanSave, [WSes](EBayConfirmChoice C)
				{
					UBaySession* S = WSes.Get();
					if (!S || C == EBayConfirmChoice::No) { return; }
					if (C == EBayConfirmChoice::Alt) { S->ReturnToTitle(); return; }   // 다음 틱에 같은 맵을 다시 엶 → 시뮬 없음 → 타이틀 (저장 중이면 끝난 뒤)
					FText Why2;
					if (!S->IsSaving() && !S->CanSaveNow(Why2))
					{
						// 최종 리뷰 I2: 확인창이 떠 있는 사이 저장할 수 없게 됨 — 고른 건 "저장하고" 나가기라 저장 없이 나가지 않고 다시 묻는다
						UBayUISubsystem* Sub2 = S->GetGameInstance()->GetSubsystem<UBayUISubsystem>();
						if (!Sub2) { return; }
						Sub2->Confirm(FText::Format(LOCTEXT("PauseCantSaveLeave", "저장할 수 없음 — {0} · 저장 안 하고 나갈까요?"), Why2), [WSes](bool bYes) { if (bYes && WSes.IsValid()) { WSes->ReturnToTitle(); } });
						return;
					}
					S->SaveNow([WSes](bool bOk, const FText& Err)
					{
						UBaySession* S2 = WSes.Get();
						if (!S2) { return; }
						if (bOk) { S2->ReturnToTitle(); return; }
						UBayUISubsystem* Sub2 = S2->GetGameInstance()->GetSubsystem<UBayUISubsystem>();
						if (!Sub2) { return; }
						Sub2->Confirm(FText::Format(LOCTEXT("PauseSaveFailLeave", "저장 실패 — {0} · 저장 안 하고 나갈까요?"), Err), [WSes](bool bYes) { if (bYes && WSes.IsValid()) { WSes->ReturnToTitle(); } });
					});   // 위에서 CanSaveNow (또는 저장 중 — 그 저장에 붙음) 를 봤으니 늘 시작함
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
