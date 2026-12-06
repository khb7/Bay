// ui-01a t3 — Game 층 HUD (설계 §5.3): 아래 가운데 도구 6 칸 · 그 위 현재 도구의 주 / 보조 힌트 · 오른쪽 아래 브러시 cm · 손 막대 ·
//   왼쪽 위 시계 (mm:ss) 와 조위 자리. 도구 · 힌트는 컨트롤러 알림 (OnToolChanged · OnDeviceChanged) 때만 다시 쓰고,
//   시뮬 값은 NativeTick 에서 GetHudData 로 읽되 보이는 값 (초 · cm · 막대) 이 바뀔 때만 글자를 만든다 (매 프레임 할당 없음)
#pragma once

#include "CoreMinimal.h"
#include "BayStyle.h"
#include "BayInput.h"
#include "BayToolModel.h"
#include "BayHud.generated.h"

class ABayPlayerController;
class UBorder;
class UProgressBar;
class UTextBlock;
class UEnhancedInputUserSettings;

UCLASS()
class UBayHud : public UBayWidget
{
	GENERATED_BODY()

public:
	UBayHud(const FObjectInitializer& ObjectInitializer);

	// 시험용 (보이는 상태)
	EBayTool GetShownTool() const { return ShownTool; }
	const FText& GetHintText(EBayAction A) const { return HintText[(int32)A]; }
	bool IsSlotMuted(EBayTool T) const;
	int32 GetShownSec() const { return ShownSec; }
	int32 GetClockFontSize() const;

	/** 놀이 중 입력 설정 (BeginPlay 의 FInputModeGameAndUI 와 같음: 마우스 누르는 동안만 가둠 · 커서 보임 · 안 가둠).
	 *  메뉴 · 원형 메뉴가 닫혀 Game 층만 남으면 UBayUISubsystem 이 이것으로 되돌린다 (HUD 는 포커스를 안 잡아 CommonUI 가 스스로는 안 고름) */
	static FUIInputConfig GameplayInputConfig();

protected:
	virtual void BuildTree() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual TOptional<FUIInputConfig> GetDesiredInputConfig() const override { return GameplayInputConfig(); }

private:
	void RefreshTools();   // 도구 · 장치 · 재지정이 바뀔 때
	UFUNCTION() void OnInputSettingsChanged(UEnhancedInputUserSettings* Settings) { RefreshTools(); }
	ABayPlayerController* BayPC() const;

	UPROPERTY() TObjectPtr<UBorder> SlotBox[(int32)EBayTool::Count];
	UPROPERTY() TObjectPtr<UBayText> SlotText[(int32)EBayTool::Count];
	UPROPERTY() TObjectPtr<UBayText> Hint[2];
	UPROPERTY() TObjectPtr<UBayText> Clock = nullptr;
	UPROPERTY() TObjectPtr<UBayText> Tide = nullptr;
	UPROPERTY() TObjectPtr<UBayText> Brush = nullptr;
	UPROPERTY() TObjectPtr<UProgressBar> HandBar = nullptr;

	EBayTool ShownTool = EBayTool::Shovel;
	EBayDevice ShownDevice = EBayDevice::MouseKeyboard;
	FText HintText[2];
	int32 ShownSec = -1, ShownBrushCm = -1, ShownTide = -1;
	float ShownFill = -1.f;
	FDelegateHandle ToolHandle, DeviceHandle;
	TWeakObjectPtr<ABayPlayerController> BoundPC;
	TWeakObjectPtr<UEnhancedInputUserSettings> BoundUS;
};
