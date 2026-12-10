// ui-01a t6 — 타이틀 (Menu 층, 설계 §5.6). 플래그 없이 실행하고 세션도 해변을 안 정했으면 (시뮬 소스 없음) UBayUISubsystem 이 올린다.
//   항목: 새 해변 (ui-02 t4 → 새 해변 화면) · 이어하기 (저장이 하나 이상이면 켬 → 해변 목록) · 설정 (Task 5 화면) · 종료. Back (Esc · B) 으로는 안 닫힌다
#pragma once

#include "CoreMinimal.h"
#include "BayStyle.h"
#include "BayTitleScreen.generated.h"

enum class EBayTitleItem : uint8 { NewBeach, Continue, Settings, Quit, Count };

UCLASS()
class UBayTitleScreen : public UBayWidget
{
	GENERATED_BODY()

public:
	UBayButton* GetItem(EBayTitleItem I) const { return (uint8)I < (uint8)EBayTitleItem::Count ? Items[(int32)I].Get() : nullptr; }

protected:
	virtual void BuildTree() override;
	virtual UWidget* NativeGetDesiredFocusTarget() const override;
	virtual TOptional<FUIInputConfig> GetDesiredInputConfig() const override;
	virtual void NativeOnActivated() override;   // ui-02 t4: 이어하기 켬 여부 (목록에서 지우고 돌아오면 다시 봄)

private:
	UPROPERTY() TObjectPtr<UBayButton> Items[(int32)EBayTitleItem::Count];
};
