// ui-01a t3 — Game 층 HUD (설계 §5.3): 아래 가운데 도구 6 칸 · 그 위 현재 도구의 주 / 보조 힌트 · 오른쪽 아래 브러시 cm · 손 막대 ·
//   왼쪽 위 시계 (mm:ss) 와 조위 자리. 도구 · 힌트는 컨트롤러 알림 (OnToolChanged · OnDeviceChanged) 때만 다시 쓰고,
//   t6: 처음 해변에 들어가면 위 가운데에 카메라 조작 한 줄 (장치별 글자) — 처음 카메라를 움직이면 사라지고 bSeenCameraHint 저장 (설계 §5.6).
//   시뮬 값은 NativeTick 에서 GetHudData 로 읽되 보이는 값 (초 · cm · 막대) 이 바뀔 때만 글자를 만든다 (매 프레임 할당 없음)
#pragma once

#include "CoreMinimal.h"
#include "BayStyle.h"
#include "BayInput.h"
#include "BayToolModel.h"
#include "BayHud.generated.h"

class ABayPlayerController;
class UBorder;
class UImage;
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
	/** ui-03: 늘 보이는 부분 (시계 · 도구 칸 · 힌트 · 브러시 · 처음 안내) 이 숨겨져 있나. 알림 (되돌리기 · 저장) 은 숨김과 무관 */
	bool IsHudHidden() const { return bShownHidden; }
	int32 GetShownSec() const { return ShownSec; }
	int32 GetClockFontSize() const;
	/** t6 처음 안내 (카메라 조작 한 줄) 가 보이나 · 그 글자 */
	bool IsCameraHintShown() const;
	FText GetCameraHintText() const;
	/** ui-02 t3: 되돌리기 알림 ("되돌림 n/10" · 안 된 이유) — 보이는 동안 그 글자, 아니면 빈 글자 */
	FText GetUndoToast() const;
	/** ui-02 t4: 오른쪽 위 저장 표시 ("저장 중…" · "저장함" · 실패) — 보이면 그 글자, 아니면 빈 글자 */
	FText GetSaveMark() const;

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
	void RefreshTools();   // 도구 · 장치 · 재지정이 바뀔 때 (처음 안내 글자도)
	void SetCameraHint(bool bShow);
	UFUNCTION() void OnInputSettingsChanged(UEnhancedInputUserSettings* Settings) { RefreshTools(); }
	ABayPlayerController* BayPC() const;
	bool PCHidden() const;

	UPROPERTY() TObjectPtr<UBorder> SlotBox[(int32)EBayTool::Count];
	UPROPERTY() TObjectPtr<UImage> SlotIcon[(int32)EBayTool::Count];   // ui-03 그림 아이콘 (SVG)
	UPROPERTY() TObjectPtr<UBayText> Hint[2];
	UPROPERTY() TObjectPtr<UBayText> Clock = nullptr;
	UPROPERTY() TObjectPtr<UBayText> Tide = nullptr;
	UPROPERTY() TObjectPtr<UBayText> Brush = nullptr;
	UPROPERTY() TObjectPtr<UProgressBar> HandBar = nullptr;
	UPROPERTY() TObjectPtr<UBorder> CameraHintBox = nullptr;   // t6 처음 안내
	UPROPERTY() TObjectPtr<UBayText> CameraHint = nullptr;
	UPROPERTY() TObjectPtr<UBorder> UndoToastBox = nullptr;   // ui-02 t3 위 가운데 잠깐
	UPROPERTY() TObjectPtr<UBayText> UndoToast = nullptr;
	int32 ShownUndoSerial = 0;
	UPROPERTY() TObjectPtr<UBorder> SaveMarkBox = nullptr;   // ui-02 t4 오른쪽 위
	UPROPERTY() TObjectPtr<UBayText> SaveMark = nullptr;
	int32 ShownSaveSerial = -1; bool bShownSaving = false;
	double SaveMarkUntil = 0.0;
	double UndoToastUntil = 0.0;   // 실시간 (멈춤과 무관)

	EBayTool ShownTool = EBayTool::Shovel;
	EBayDevice ShownDevice = EBayDevice::MouseKeyboard;
	FText HintText[2];
	int32 ShownSec = -1, ShownBrushCm = -1, ShownTide = -1;
	float ShownFill = -1.f;
	UPROPERTY() TArray<TObjectPtr<UWidget>> Persistent;   // ui-03: 숨기기 대상
	bool bShownHidden = false;
	void ApplyHidden(bool bHidden);
	bool bCameraHint = false;   // 처음 안내를 보이는 중 (UBayGameUserSettings::bSeenCameraHint 가 거짓일 때 켜고, 처음 카메라를 움직이면 끄고 저장)
	FText CameraHintText;
	FDelegateHandle ToolHandle, DeviceHandle;
	TWeakObjectPtr<ABayPlayerController> BoundPC;
	TWeakObjectPtr<UEnhancedInputUserSettings> BoundUS;
};
