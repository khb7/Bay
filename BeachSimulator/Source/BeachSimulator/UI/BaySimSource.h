// ui-01a t3 — UI 가 시뮬에서 읽는 값 (HUD) · 멈춤. SandWaves 가 구현하고 UBayUISubsystem 에 등록한다 (OnWorldBeginPlay 끝 · Deinitialize 에서 해제)
//   solid-01 후속 4 (ISP): 쓰는 쪽마다 필요한 역할만 — HUD (IBaySimHud) · 멈춤 (IBaySimPause) · 저장 (IBaySimSave) · 되돌리기 (IBaySimUndo).
//   IBaySimSource 는 등록 손잡이 (약한 포인터) 와 역할 꺼내기만. 쓰는 쪽은 UBayUISubsystem::GetSimHud() 등으로 받는다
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

/** HUD 가 읽는 값 */
class IBaySimHud
{
public:
	virtual ~IBaySimHud() = default;
	virtual void GetHudData(FBayHudData& Out) const = 0;
};

/** 메뉴가 뜨면 시뮬 멈춤 (UBayUISubsystem) */
class IBaySimPause
{
public:
	virtual ~IBaySimPause() = default;
	virtual void SetSimPaused(bool b) = 0;
	virtual bool IsSimPaused() const = 0;
};

/** ui-02 t2 저장 쪽 (세션 · 자동 저장). UI 가 뜨는 실행에서만 켜진다 (측정 경로는 그대로) */
class IBaySimSave
{
public:
	virtual ~IBaySimSave() = default;
	/** 지금 뜰 수 있나 — 아니면 이유 (UI 없는 실행 · 입자 모드 · 손님) */
	virtual bool CanSave(FText& WhyNot) const = 0;
	/** 해변 상태 뜨기 (비동기): 두 격자 묶음이 다 오면 게임 스레드에서 Done (뜰 수 없거나 실패면 nullptr). 멈춤 중에도 */
	virtual void BeginCaptureState(TFunction<void(TSharedPtr<FBayBeachState>)> Done) = 0;
	/** 적용 — 판 · 실행 인자 · 격자 크기가 다르면 false + 이유 (해변 그대로). 멈춤 중에도 */
	virtual bool ApplyState(const FBayBeachState& S, FText& Err) = 0;
	/** ui-02 t5: 도구를 누르는 중 (멈춤 중은 아님) — 자동 저장은 뗀 뒤로 미룸 */
	virtual bool IsToolHeld() const = 0;
};

/** ui-02 t3 되돌리기 · 다시하기 (혼자일 때만 — 손님 · 손님 있는 방장 · 입자 모드 · 도구 누르는 중 · 고리 빔이면 안 됨) */
class IBaySimUndo
{
public:
	virtual ~IBaySimUndo() = default;
	virtual bool CanUndo(FText& WhyNot) const = 0;
	virtual bool CanRedo(FText& WhyNot) const = 0;
	/** 요청 — 다음 시뮬 Tick 에 처리 (안 되면 이유를 HUD 알림으로) */
	virtual void Undo() = 0;
	virtual void Redo() = 0;
	virtual int32 UndoDepth() const = 0;
	virtual int32 RedoDepth() const = 0;
	virtual int32 UndoMaxDepth() const = 0;   // 고리 칸 − 1 (VRAM 이 모자라면 10 보다 적음)
};

/** ui-02 t4 불러오기 기록 (시험 · 로그) — Play/SandStateController 가 채움 */
struct FBayLoadInfo
{
	bool bTried = false, bApplied = false;
	FString Id, Err;
	double EnvBefore = -1.0;     // 적용 직전 환경 시계 — 0 이면 기본 장면이 한 번도 안 흘렀다
	float GridBefore = -1.f;     // 적용 직전 격자 시각 (readback) — 0 이면 Advance 전
	float SimTimeAfter = -1.f;   // 적용 직후 HUD 시각 (= 파일 격자 시각)
	double ReadMs = 0.0;         // 파일 읽기 (OnWorldBeginPlay — 맵 불러오는 중)
	int32 FrameApplied = -1;     // 적용한 Tick 번호 (1 = 첫 Tick)
};

/** 화면 시험 (-uiscript) 전용 — 시뮬 안쪽 값을 읽는다. 게임 코드는 쓰지 않는다 (solid-01 후속 7: 시험이 SandWaves 구체형을 몰라도 되게) */
class IBaySimTestProbe
{
public:
	virtual ~IBaySimTestProbe() = default;
	/** 도구 누계 (T6 줄과 같은 값, m³) */
	virtual void GetToolTotals(double& OutDug, double& OutPiled, float& OutWater) const = 0;
	/** 손 재고 (m³) */
	virtual float GetHandM3() const = 0;
	/** 안쪽 바닥 동기 내려받기 (꼭짓점 m) */
	virtual void TestDownloadBed(TArray<float>& Out) const = 0;
	/** 불러오기 기록 */
	virtual const FBayLoadInfo& GetLoadInfo() const = 0;
};

UINTERFACE(meta = (CannotImplementInterfaceInBlueprint))
class UBaySimSource : public UInterface
{
	GENERATED_BODY()
};

/** 등록 손잡이 — UBayUISubsystem 이 TWeakInterfacePtr 로 든다. 역할은 아래로 꺼냄 (구현이 없는 역할은 nullptr) */
class IBaySimSource
{
	GENERATED_BODY()

public:
	virtual IBaySimHud* GetHud() = 0;
	virtual IBaySimPause* GetPause() = 0;
	virtual IBaySimSave* GetSave() = 0;
	virtual IBaySimUndo* GetUndo() = 0;
	virtual IBaySimTestProbe* GetTestProbe() { return nullptr; }   // 화면 시험 전용
};
