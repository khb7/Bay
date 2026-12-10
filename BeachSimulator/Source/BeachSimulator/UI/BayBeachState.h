// ui-02 t2 — 해변 상태 묶음 (ui-02-impl.md Task 2): 두 격자 상태 묶음 (FSandGridGpu RequestState / UploadState) + CPU 상태 (환경 시계 · 손 · 도구 누계 · 카메라 · 물가).
//   저장 파일 (Task 4) · 자동 저장 (Task 5) 이 쓴다. 뜨기 · 적용 논리는 월드 없이 도는 자유 함수 (커맨드릿 -savetest 가 같은 함수를 부른다, Ruling R2);
//   SandWaves 에만 있는 CPU 필드 (손 · 통계 · 카메라 · 물가) 는 SandWaves 가 앞뒤로 채우고 읽는다.

#pragma once

#include "CoreMinimal.h"
#include "SandGridGpu.h"   // ESandStatePoll

struct FEnvClock;

struct FBayBeachState
{
	static constexpr uint32 CurrentVersion = 1;
	uint32 Version = CurrentVersion;
	FString Args;                                   // 해변 실행 인자 (다르면 적용 거부)
	int32 NX = 0, NY = 0, OuterNX = 0, OuterNY = 0; // 바깥 없음 = 0
	double EnvSimTime = 0.0, EnvRealTime = 0.0;     // FEnvClock
	float HandM3 = 0.f, BrushR = 0.f, ToolWaterM3 = 0.f, DugM3 = 0.f, PiledM3 = 0.f;
	FVector CamPos = FVector::ZeroVector;
	float Yaw = 0.f, Pitch = 0.f;
	TArray<float> SwashLastDry;                     // FSwashZone::LastDry (안쪽 열마다 마지막 마른 시각, 격자 시각 s)
	TArray<uint8> Inner, Outer;                     // FSandGridGpu 상태 묶음 (Outer 는 -nest 일 때만)
};
FArchive& operator<<(FArchive& Ar, FBayBeachState& S);

/** FString << 와 같은 바이트. 읽을 때 길이 값을 먼저 보고 MaxChars · 남은 바이트를 넘으면 오류 (할당 · 엔진 오류 로그 없이) — ui-02 t4 */
void BaySerializeBoundedString(FArchive& Ar, FString& S, int32 MaxChars);

/** 진행 중인 뜨기 — 요청 순간의 시계 · 크기 · 인자가 State 에 들어가고, 격자 묶음은 Poll 에서 */
struct FBayStateRequest
{
	TSharedPtr<FBayBeachState> State;
	bool bInDone = false, bOutDone = false, bFailed = false;
	bool IsActive() const { return State.IsValid(); }
};

/** 두 격자 RequestState + 그 순간의 시계 · 크기 · 인자. 둘 다 받을 수 있을 때만 건다 (한쪽만 걸리는 일 없음). 뜨기는 그 프레임 Advance 직후에 (SetTide 와 Advance 사이 금지) */
bool BayRequestBeachState(FBayStateRequest& R, const FString& Args, FSandGridGpu& Inner, FSandGridGpu* Outer, const FEnvClock& Clock);
/** 두 격자가 다 끝나야 Ready / Failed (한쪽이 실패해도 다른 쪽 요청이 끝날 때까지 Pending — 다음 요청이 막히지 않게). 끝나면 R 비움 아님: 부르는 쪽이 State 를 가져간다 */
ESandStatePoll BayPollBeachState(FBayStateRequest& R, FSandGridGpu& Inner, FSandGridGpu* Outer);
/** 판 · 인자 · 격자 크기 · 두 묶음 머리를 먼저 다 검사한 뒤에만 올린다 (반만 적용되는 일 없음). 성공이면 두 격자 상태 · CPU 상태 + 시계 SimTime · RealTime + SetTide */
bool BayApplyBeachState(const FBayBeachState& S, const FString& Args, FSandGridGpu& Inner, FSandGridGpu* Outer, FEnvClock& Clock, FString& OutErr);
/** 시계 두 시각을 놓고 두 격자 조석 (SetTide) 을 그 시각 값으로 — 적용 · 되돌리기 (ui-02 t3) 가 같이 쓴다. 격자 상태를 바꾼 직후, 다음 Advance 전에 */
void BaySetBeachClock(FEnvClock& Clock, double EnvSimTime, double EnvRealTime, FSandGridGpu& Inner, FSandGridGpu* Outer);
