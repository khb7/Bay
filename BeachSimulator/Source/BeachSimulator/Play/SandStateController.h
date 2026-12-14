// ui-02 t2 · t4 · t6 — 해변 상태 뜨기 · 적용 · 불러오기 (SandWaves 에서 분리, solid-01 후속 4).
//   격자 · 시계 부분은 UI/BayBeachState 자유 함수 (커맨드릿 -savetest 와 같은 길). 여기는 그 순서 · 대기열 · 불러오기 흐름.
//   뜨기: BeginCapture 가 Waiting 에 넣고, Tick (두 격자 Advance 직후) 이 요청 (InFlight) · 받기. 진행 중이면 그게 끝난 뒤 — 늘 부른 뒤의 상태.
//   불러오기: OnWorldBeginPlay 끝에서 세션 PendingLoadId 파일을 읽어 두고 (맵 불러오는 중), 첫 Tick 의 Advance 전에 적용 (기본 장면이 한 프레임도 안 흐름).
//   CPU 쪽 (손 · 통계 · 카메라 · 물가) 은 ISandStateHost 가 뜨고 되돌린다.
#pragma once

#include "CoreMinimal.h"
#include "UObject/WeakObjectPtrTemplates.h"
#include "../UI/BayBeachState.h"

class FSandGridGpu;
class FSandNetSession;
class UWorld;

/** ui-02 t4 불러오기 기록 (시험 · 로그) */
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

/** 상태 뜨기 · 적용이 바깥에 바라는 것 (USandWavesSubsystem 이 구현) */
class ISandStateHost
{
public:
	virtual ~ISandStateHost() = default;
	/** 지금 뜨기 · 적용이 되나 — 아니면 이유 (UI 없는 실행 · 입자 모드 · 손님) */
	virtual bool CanSaveState(FText& WhyNot) const = 0;
	/** 격자 요청 순간 — 같은 순간의 CPU 필드 */
	virtual void CaptureStateCpu(FBayBeachState& S) const = 0;
	/** 격자를 건드리기 전 — CPU 필드가 이 해변에 맞나 */
	virtual bool CheckStateCpu(const FBayBeachState& S, FText& Err) const = 0;
	/** 격자 적용 직후 — CPU 필드 · 격자 시각에 묶인 값 · 되돌리기 기록 */
	virtual void ApplyStateCpu(const FBayBeachState& S) = 0;
	/** HUD 알림 (불러오기 실패) */
	virtual void PostStateNote(const FText& T) = 0;
	/** 불러오기 적용 기록 · 로그용: 지금 Tick 번호 · 시뮬 시각 · 한 줄 요약 */
	virtual int32 GetTickFrame() const = 0;
	virtual float GetSimTime() const = 0;
	virtual FString DescribeAfterLoad() const = 0;
};

class FSandStateController
{
public:
	void BindHost(ISandStateHost& InHost) { Host = &InHost; }
	/** OnWorldBeginPlay — 격자 · 넷 · 이 해변의 실행 인자 (정규화) */
	void Init(UWorld* World, FSandGridGpu& Inner, FSandGridGpu* Outer, const FSandNetSession* Net, const FString& Args);
	/** Deinitialize — 기다리던 · 받던 뜨기를 실패 (nullptr) 로 끝내고 격자를 놓음 */
	void Shutdown();
	const FString& GetBeachArgs() const { return BeachArgs; }

	/** 뜨기 (비동기): 다음 Tick 에 요청, 다 오면 게임 스레드에서 Done (뜰 수 없거나 실패면 nullptr) */
	void BeginCapture(TFunction<void(TSharedPtr<FBayBeachState>)> Done);
	/** Tick — 두 격자 Advance 직후 (멈춤 중에도) */
	void Tick();
	/** 적용 — 판 · 실행 인자 · 격자 크기 · CPU 필드가 다르면 false + 이유 (해변 그대로) */
	bool Apply(const FBayBeachState& S, FText& Err);

	/** OnWorldBeginPlay 끝 — 세션이 정한 파일을 읽어 둠 */
	void BeginPendingLoad();
	/** 첫 Tick — 시계 · 격자 Advance 전 */
	void ApplyPendingLoad();
	const FBayLoadInfo& GetLoadInfo() const { return LoadInfo; }

private:
	void FailAll();
	UWorld* GetWorld() const { return World.Get(); }

	ISandStateHost* Host = nullptr;
	TWeakObjectPtr<UWorld> World;
	FSandGridGpu* Inner = nullptr;
	FSandGridGpu* Outer = nullptr;
	const FSandNetSession* Net = nullptr;
	FString BeachArgs;   // 이 해변의 실행 인자 (BayBeachCmd 정규화) — 상태 묶음 · 적용 검사
	FBayStateRequest Req;
	TArray<TFunction<void(TSharedPtr<FBayBeachState>)>> Waiting, InFlight;
	TSharedPtr<FBayBeachState> PendingLoad;
	FBayLoadInfo LoadInfo;
};
