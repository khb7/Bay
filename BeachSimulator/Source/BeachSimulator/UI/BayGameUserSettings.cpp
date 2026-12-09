#include "BayGameUserSettings.h"
#include "BayStyle.h"
#include "Engine/Engine.h"

const float UBayGameUserSettings::TextScaleSteps[UBayGameUserSettings::NumTextScaleSteps] = { 0.8f, 1.0f, 1.25f, 1.5f };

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
}

void UBayGameUserSettings::ValidateSettings()
{
	Super::ValidateSettings();
	TextScale = FMath::Clamp(TextScale, TextScaleMin, TextScaleMax);
}

void UBayGameUserSettings::LoadSettings(bool bForceReload)
{
	Super::LoadSettings(bForceReload);
	TextScale = FMath::Clamp(TextScale, TextScaleMin, TextScaleMax);
	FBayStyle::SetTextScale(TextScale);   // 시작 때 저장된 배율 — 위젯이 만들어지기 전
}

void UBayGameUserSettings::ApplyNonResolutionSettings()
{
	Super::ApplyNonResolutionSettings();
	FBayStyle::SetTextScale(TextScale);   // 이미 만든 위젯은 다음 틱에 글꼴을 다시 씀 (UBayWidget)
}
