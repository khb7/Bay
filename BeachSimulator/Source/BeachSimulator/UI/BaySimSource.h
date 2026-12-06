// ui-01a t3 — UI 가 시뮬에서 읽는 값 (HUD) · 멈춤. SandWaves 가 구현하고 UBayUISubsystem 에 등록한다 (OnWorldBeginPlay 끝 · Deinitialize 에서 해제)
#pragma once

#include "CoreMinimal.h"

struct FBayHudData
{
	float SimTime = 0.f;       // s
	float HandFill01 = 0.f;    // 손 재고 / 손 용량
	float BrushRadiusM = 0.f;  // m
	bool bTideKnown = false;   // 조석은 M5 — 그 전엔 false (HUD 가 "조석 —" 을 흐리게)
};

class IBaySimSource
{
public:
	virtual ~IBaySimSource() = default;
	virtual void GetHudData(FBayHudData& Out) const = 0;
	virtual void SetSimPaused(bool b) = 0;
	virtual bool IsSimPaused() const = 0;
};
