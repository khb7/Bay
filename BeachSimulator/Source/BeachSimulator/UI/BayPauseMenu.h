// ui-01a t5 — 일시정지 메뉴 (Menu 층, 설계 §5.6). Esc · 메뉴 버튼으로 열고 Back (Esc · B) · "계속" 으로 닫는다.
//   항목: 계속 · 시간 건너뛰기 · 사진 모드 · 저장 (ui-02) · 설정 · 타이틀로 — 없는 기능은 보이되 비활성. "타이틀로" = 확인창 → UBaySession::ReturnToTitle (t6, Ruling R2)
//   떠 있는 동안 UBayUISubsystem 이 시뮬을 멈추고 Game 입력을 뺀다
//   ui-02 t4: 저장 = UBaySession::SaveNow (CanSaveNow 일 때만 켬 — 손님은 보이되 꺼짐 (손님 있는 방장은 켬, 최종 리뷰 I1), 저장 중엔 "저장 중…"). 타이틀로 = 세 갈래 확인창
#pragma once

#include "CoreMinimal.h"
#include "BayStyle.h"
#include "BayPauseMenu.generated.h"

enum class EBayPauseItem : uint8 { Resume, SkipTime, PhotoMode, Save, Settings, Title, Count };

UCLASS()
class UBayPauseMenu : public UBayWidget
{
	GENERATED_BODY()

public:
	UBayPauseMenu(const FObjectInitializer& ObjectInitializer);

	UBayButton* GetItem(EBayPauseItem I) const { return (uint8)I < (uint8)EBayPauseItem::Count ? Items[(int32)I].Get() : nullptr; }

protected:
	virtual void BuildTree() override;
	virtual UWidget* NativeGetDesiredFocusTarget() const override;
	virtual TOptional<FUIInputConfig> GetDesiredInputConfig() const override;
	virtual FReply NativeOnPreviewKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	UPROPERTY() TObjectPtr<UBayButton> Items[(int32)EBayPauseItem::Count];
	int32 ShownSave = -1;   // 저장 단추 겉 (0 꺼짐 · 1 켬 · 2 저장 중)
};
