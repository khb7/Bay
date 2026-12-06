// ui-01a t5 — 확인창 (Modal 층): 글 + 예 · 아니요. UBayUISubsystem::Confirm 이 띄운다. Back (Esc · B) = 아니요. 처음 포커스 = 아니요 (실수로 A 를 눌러도 안전)
#pragma once

#include "CoreMinimal.h"
#include "BayStyle.h"
#include "BayConfirm.generated.h"

UCLASS()
class UBayConfirm : public UBayWidget
{
	GENERATED_BODY()

public:
	UBayConfirm(const FObjectInitializer& ObjectInitializer);

	void Setup(const FText& Message, TFunction<void(bool)> InDone);
	UBayButton* GetYes() const { return Yes; }
	UBayButton* GetNo() const { return No; }
	FText GetMessage() const;

protected:
	virtual void BuildTree() override;
	virtual UWidget* NativeGetDesiredFocusTarget() const override { return No; }
	virtual TOptional<FUIInputConfig> GetDesiredInputConfig() const override;
	virtual bool NativeOnHandleBackAction() override;

private:
	/** 창을 닫고 (Deactivate) 그 다음 Done — Done 안에서 다른 창을 띄워도 됨 */
	void Finish(bool bYes);

	UPROPERTY() TObjectPtr<UBayText> Message = nullptr;
	UPROPERTY() TObjectPtr<UBayButton> Yes = nullptr;
	UPROPERTY() TObjectPtr<UBayButton> No = nullptr;
	TFunction<void(bool)> Done;
};
