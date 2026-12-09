// ui-01a t3 — UI 가 시뮬에서 읽는 값 (HUD) · 멈춤. SandWaves 가 구현하고 UBayUISubsystem 에 등록한다 (OnWorldBeginPlay 끝 · Deinitialize 에서 해제)
#pragma once

#include "CoreMinimal.h"

struct FBayBeachState;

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
	// ui-02 t2 저장 쪽 (되돌리기는 Task 3). UI 가 뜨는 실행에서만 켜진다 (측정 경로는 그대로)
	/** 지금 뜰 수 있나 — 아니면 이유 (UI 없는 실행 · 입자 모드 · 손님) */
	virtual bool CanSave(FText& WhyNot) const = 0;
	/** 해변 상태 뜨기 (비동기): 두 격자 묶음이 다 오면 게임 스레드에서 Done (뜰 수 없거나 실패면 nullptr). 멈춤 중에도 */
	virtual void BeginCaptureState(TFunction<void(TSharedPtr<FBayBeachState>)> Done) = 0;
	/** 적용 — 판 · 실행 인자 · 격자 크기가 다르면 false + 이유 (해변 그대로). 멈춤 중에도 */
	virtual bool ApplyState(const FBayBeachState& S, FText& Err) = 0;
};
