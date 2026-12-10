// ui-01a t5 — 게임 사용자 설정 (UGameUserSettings 하위, DefaultEngine.ini GameUserSettingsClassName). GameUserSettings.ini 에 저장.
//   ui-02 t5: bAutosave · AutosaveMinutes (기본 켬 · 10 분, 2–60).
//   t6: bSeenCameraHint = 처음 안내를 봤나. TextScale = 글자 배율 (0.8 · 1.0 · 1.25 · 1.5, 기본 1) — 읽거나 적용할 때 FBayStyle::SetTextScale 로 밀어 넣는다. ObserveColorScheme = ui-03 자리
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameUserSettings.h"
#include "BayGameUserSettings.generated.h"

UCLASS()
class UBayGameUserSettings : public UGameUserSettings
{
	GENERATED_BODY()

public:
	UBayGameUserSettings(const FObjectInitializer& ObjectInitializer);

	/** 엔진의 설정 객체 (DefaultEngine.ini 가 이 클래스를 가리킬 때). 없으면 null */
	static UBayGameUserSettings* Get();

	static constexpr int32 NumTextScaleSteps = 4;
	static const float TextScaleSteps[NumTextScaleSteps];   // 0.8 · 1.0 · 1.25 · 1.5
	static constexpr float TextScaleMin = 0.8f, TextScaleMax = 1.5f;

	float GetTextScale() const { return TextScale; }
	void SetTextScale(float S) { TextScale = FMath::Clamp(S, TextScaleMin, TextScaleMax); }

	// ui-02 t5 자동 저장 (설계 §3.1: 기본 켬 · 10 분, 2–60 분). 설정 화면 "저장" 쪽 — 단추는 아래 단계를 오르내림
	static constexpr int32 AutosaveMinutesMin = 2, AutosaveMinutesMax = 60, AutosaveMinutesDefault = 10;
	static constexpr int32 NumAutosaveSteps = 8;
	static const int32 AutosaveSteps[NumAutosaveSteps];   // 2 · 5 · 10 · 15 · 20 · 30 · 45 · 60 분
	bool GetAutosave() const { return bAutosave; }
	void SetAutosave(bool b) { bAutosave = b; }
	int32 GetAutosaveMinutes() const { return AutosaveMinutes; }
	void SetAutosaveMinutes(int32 M) { AutosaveMinutes = FMath::Clamp(M, AutosaveMinutesMin, AutosaveMinutesMax); }
	/** 단계 위 · 아래 (Dir ±1). 단계 사이 값이면 그쪽 가까운 단계로 */
	static int32 StepAutosaveMinutes(int32 M, int32 Dir);

	virtual void SetToDefaults() override;
	virtual void ValidateSettings() override;
	virtual void LoadSettings(bool bForceReload = false) override;
	virtual void ApplyNonResolutionSettings() override;

	/** 관찰 모드 색 (ui-03 자리 — 설정 화면에선 비활성) */
	UPROPERTY(Config)
	int32 ObserveColorScheme = 0;

	/** ui-01a t6: 처음 안내 (카메라 조작 한 줄) 를 본 적 있음 — 해변에서 처음 카메라를 움직이면 참 + 저장. 설정 "기본값" 과 상관없는 진행 기록이라 SetToDefaults 가 안 건드림 */
	UPROPERTY(Config)
	bool bSeenCameraHint = false;

protected:
	UPROPERTY(Config)
	float TextScale = 1.f;

	UPROPERTY(Config)
	bool bAutosave = true;

	UPROPERTY(Config)
	int32 AutosaveMinutes = AutosaveMinutesDefault;
};
