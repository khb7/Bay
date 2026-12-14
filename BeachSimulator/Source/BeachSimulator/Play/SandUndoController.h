// ui-02 t3 — 되돌리기 · 다시하기 10 단계 (설계 §3.2: 혼자일 때만). 고리 장부는 UI/BayUndo (월드 없이 -nettest 가 시험), 여기는 격자 슬롯 · 요청 · 켜짐 판정.
//   뜨기 순간 두 곳:
//   ① 도구 누르기 시작 (StrokeEdge — 이 프레임 스탬프를 넣기 전 · 시계 Advance 전): CaptureSlot 은 쌓인 스탬프가 있으면 거부하므로 스탬프보다 먼저.
//      앞 프레임 Advance 가 쌓인 것을 다 넣었으니 비어 있다. GPU 큐 (render 명령 · async 면 GSandJobs) 는 넣은 순서대로 돌므로 이 복사는
//      앞 프레임 Run 뒤 · 이 프레임 Run 앞 = 누르기 직전 상태. 격자 CPU 상태 (SetTide 값) · 시계도 앞 프레임 끝 값이라 같은 순간.
//   ② 되돌리기 · 다시하기 (Tick, Advance 직후): 지금 상태 (이 프레임 Run 뒤 · 이 프레임 시계) 를 빈 칸에 뜨고 → 칸 복원.
//   CPU 쪽 (손 재고 · 물가 · 시계) 은 ISandUndoHost 가 뜨고 되돌린다.
#pragma once

#include "CoreMinimal.h"
#include "../UI/BayUndo.h"

class FSandGridGpu;
class FSandNetSession;

/** 되돌리기가 바깥에 바라는 것 (USandWavesSubsystem 이 구현) */
class ISandUndoHost
{
public:
	virtual ~ISandUndoHost() = default;
	/** 지금 CPU 상태를 뜰 수 있나 (환경 시계가 있나) — 격자 슬롯을 덮기 전에 묻는다 */
	virtual bool CanCaptureUndoCpu() const = 0;
	/** 격자 슬롯을 뜬 직후 — 같은 순간의 CPU 상태 */
	virtual void CaptureUndoCpu(FBayUndoCpu& C) const = 0;
	/** 격자 슬롯을 복원한 직후 — CPU 상태 · 시계 되돌리기 (격자 시각에 묶인 값 다시 맞추기까지) */
	virtual void RestoreUndoCpu(const FBayUndoCpu& C) = 0;
	virtual bool IsParticleMode() const = 0;
	virtual const FSandNetSession* GetNetSession() const = 0;
	/** HUD 알림 (결과 · 안 된 이유) */
	virtual void PostUndoNote(const FText& T) = 0;
};

class FSandUndoController
{
public:
	/** 늘 (OnWorldBeginPlay 처음) — 켜짐 판정 · 알림이 묻는 곳. 슬롯을 안 잡는 실행도 "왜 안 되나" 는 답한다 */
	void BindHost(ISandUndoHost& InHost) { Host = &InHost; }
	/** 슬롯 잡기 (두 격자 같은 칸 수) · 손님 입장 시 비우기 연결. 측정 · 손님 · 입자 실행은 부르지 않음 (슬롯 0 = 꺼짐) */
	void Init(FSandGridGpu& InGrid, FSandGridGpu* InGridOuter, FSandNetSession* InNet);
	/** 슬롯 VRAM 놓기 · 연결 해제 (격자보다 먼저) */
	void Shutdown();

	bool CanUndo(FText& WhyNot) const;
	bool CanRedo(FText& WhyNot) const;
	/** 요청 — 다음 Tick 에 처리 */
	void RequestUndo() { Queue.Add(true); }
	void RequestRedo() { Queue.Add(false); }
	/** 도구 누름 상태 (스탬프 넣기 전마다). 누르기 시작이고 땅을 겨눴으면 한 번 뜬다 */
	void StrokeEdge(bool bHeld, bool bWillStamp);
	/** Advance 직후 — 쌓인 요청 처리 */
	void Tick(float SimTime);
	/** 상태를 통째로 바꿨을 때 (불러오기 적용) — 예전 기록은 다른 흐름 */
	void ClearHistory() { Ring.Clear(); Queue.Reset(); }

	bool IsToolHeld() const { return bToolHeld; }
	int32 UndoDepth() const { return Ring.UndoDepth(); }
	int32 RedoDepth() const { return Ring.RedoDepth(); }
	int32 MaxDepth() const { return Ring.MaxDepth(); }

private:
	FBayUndoGate Gate() const;
	bool CaptureSlot(int32 Slot);   // 두 격자 CaptureSlot + CPU
	void RestoreSlot(int32 Slot);   // 두 격자 RestoreSlot + CPU + 시계 · 조석

	FSandGridGpu* Grid = nullptr;
	FSandGridGpu* GridOuter = nullptr;
	FSandNetSession* Net = nullptr;
	ISandUndoHost* Host = nullptr;
	FBayUndoRing Ring;
	TArray<bool> Queue;          // true = 되돌리기
	bool bToolHeld = false, bStrokeCaptured = false;
	FDelegateHandle ClientJoinedHandle;
};
