// ui-01a t3 — UI 가 시뮬에서 읽는 값 (HUD) · 멈춤. SandWaves 가 구현하고 UBayUISubsystem 에 등록한다 (OnWorldBeginPlay 끝 · Deinitialize 에서 해제)
//   ui-02 t6 (ui-01a 이월 M6): UInterface — 등록처가 TWeakInterfacePtr 로 들고 있어 월드가 먼저 사라져도 (저장 콜백 · 맵 바뀜) 끊긴 포인터를 안 줌
#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "BaySimSource.generated.h"

struct FBayBeachState;

struct FBayHudData
{
	float SimTime = 0.f;       // s
	float HandFill01 = 0.f;    // 손 재고 / 손 용량
	float BrushRadiusM = 0.f;  // m
	bool bTideKnown = false;   // 조석은 M5 — 그 전엔 false (HUD 가 "조석 —" 을 흐리게)
	FText UndoNote;            // ui-02 t3: 되돌리기 · 다시하기 결과 ("되돌림 n/10") 또는 안 된 이유 — HUD 가 잠깐 보임
	int32 UndoNoteSerial = 0;  // 바뀌면 새 알림
};

UINTERFACE(meta = (CannotImplementInterfaceInBlueprint))
class UBaySimSource : public UInterface
{
	GENERATED_BODY()
};

class IBaySimSource
{
	GENERATED_BODY()

public:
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
	// ui-02 t3 되돌리기 · 다시하기 (혼자일 때만 — 손님 · 손님 있는 방장 · 입자 모드 · 도구 누르는 중 · 고리 빔이면 안 됨)
	virtual bool CanUndo(FText& WhyNot) const = 0;
	virtual bool CanRedo(FText& WhyNot) const = 0;
	/** 요청 — 다음 시뮬 Tick 에 처리 (안 되면 이유를 HUD 알림으로) */
	virtual void Undo() = 0;
	virtual void Redo() = 0;
	virtual int32 UndoDepth() const = 0;
	virtual int32 RedoDepth() const = 0;
	virtual int32 UndoMaxDepth() const = 0;   // 고리 칸 − 1 (VRAM 이 모자라면 10 보다 적음)
	/** ui-02 t5: 도구를 누르는 중 (멈춤 중은 아님) — 자동 저장은 뗀 뒤로 미룸 */
	virtual bool IsToolHeld() const = 0;
};
