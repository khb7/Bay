#include "BayGameUserSettings.h"
#include "BayStyle.h"
#include "Engine/Engine.h"

const float UBayGameUserSettings::TextScaleSteps[UBayGameUserSettings::NumTextScaleSteps] = { 0.8f, 1.0f, 1.25f, 1.5f };
const int32 UBayGameUserSettings::AutosaveSteps[UBayGameUserSettings::NumAutosaveSteps] = { 2, 5, 10, 15, 20, 30, 45, 60 };

int32 UBayGameUserSettings::StepAutosaveMinutes(int32 M, int32 Dir)
{
	M = FMath::Clamp(M, AutosaveMinutesMin, AutosaveMinutesMax);
	if (Dir > 0) { for (const int32 S : AutosaveSteps) { if (S > M) { return S; } } return AutosaveMinutesMax; }
	if (Dir < 0) { for (int32 k = NumAutosaveSteps - 1; k >= 0; --k) { if (AutosaveSteps[k] < M) { return AutosaveSteps[k]; } } return AutosaveMinutesMin; }
	return M;
}

UBayGameUserSettings::UBayGameUserSettings(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer)
{
}

UBayGameUserSettings* UBayGameUserSettings::Get()
{
	return GEngine ? Cast<UBayGameUserSettings>(GEngine->GetGameUserSettings()) : nullptr;
}

void UBayGameUserSettings::SetToDefaults()
{
	Super::SetToDefaults();
	TextScale = 1.f;
	ObserveColorScheme = 0;
	bAutosave = true;
	AutosaveMinutes = AutosaveMinutesDefault;
}

void UBayGameUserSettings::ValidateSettings()
{
	Super::ValidateSettings();
	TextScale = FMath::Clamp(TextScale, TextScaleMin, TextScaleMax);
	AutosaveMinutes = FMath::Clamp(AutosaveMinutes, AutosaveMinutesMin, AutosaveMinutesMax);
}

void UBayGameUserSettings::LoadSettings(bool bForceReload)
{
	Super::LoadSettings(bForceReload);
	TextScale = FMath::Clamp(TextScale, TextScaleMin, TextScaleMax);
	AutosaveMinutes = FMath::Clamp(AutosaveMinutes, AutosaveMinutesMin, AutosaveMinutesMax);   // ini 를 손으로 고쳐도 범위 안
	FBayStyle::SetTextScale(TextScale);   // 시작 때 저장된 배율 — 위젯이 만들어지기 전
}

void UBayGameUserSettings::ApplyNonResolutionSettings()
{
	Super::ApplyNonResolutionSettings();
	FBayStyle::SetTextScale(TextScale);   // 이미 만든 위젯은 다음 틱에 글꼴을 다시 씀 (UBayWidget)
}
