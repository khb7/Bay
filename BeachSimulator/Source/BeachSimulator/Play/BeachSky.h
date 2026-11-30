#pragma once

#include "CoreMinimal.h"

class UWorld;
class UObject;

/** 파도 장면 배경 (papers D-L1): 템플릿 Landscape (산) 를 숨기고 수평선까지 바다 · 뒤쪽 땅 평면, 구름은 fair-weather cumulus 값 */
struct FBeachSkyLayout
{
	FVector Base = FVector::ZeroVector;   // 격자 원점 (cm, 월드) — 수면 0 m = Base.Z
	double ShoreX = 0.0;                  // 수면 0 m 가 땅과 만나는 x (cm, Base 기준)
	double LandBackX = 0.0;               // 후빈 평지 끝 (음수, cm) — 그 뒤는 땅 평면
	double LandZ = 0.0;                   // 후빈 평지 높이 (cm)
	FBox2D Inner = FBox2D(ForceInit);     // 안쪽 격자 + 후빈 메시가 덮는 xy (cm, Base 기준)
	FBox2D Outer = FBox2D(ForceInit);     // 바깥 격자 메시가 덮는 xy
};

class FBeachSky
{
public:
	void Setup(UWorld& World, const TCHAR* Cmd, const FBeachSkyLayout& L, UObject* Outer);
	void Tick(UWorld& World, float Dt);

private:
	void HideLandscape(UWorld& World);
	void BuildPlanes(UWorld& World, const FBeachSkyLayout& L, UObject* Outer);
	void SetupClouds(UWorld& World, const TCHAR* Cmd, UObject* Outer);

	bool bActive = false;
	float HideTimer = 0.f;
	float Elapsed = 0.f;
	TWeakObjectPtr<class UMaterialInstanceDynamic> CloudMid;
	float Scale = 32.f;     // 구름 텍스처 한 장 (km)
	float WindMs = 5.f;     // 구름 흐름 (m/s) — 시드니 오후 지상 평균 ~5 m/s (BOM, D-L1)
	FVector2f Drift = FVector2f::ZeroVector;
};
