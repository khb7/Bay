// ui-02 t5 — 자동 저장 판단 (설계 §3.1: 일정 간격 · 손님이 나갈 때 · 방장만). 월드 · 파일 없이 -uitest · -nettest 가 시험한다.
//   UBaySession 이 매 틱 입력을 채워 Tick 을 부르고, 저장할 때라고 하면 SaveNow(…, bAllowWithGuests = true) 를 부른다.
//   - 간격은 실제 플레이 시간 (벽 시계) — 메뉴가 시뮬을 멈춘 동안은 안 셈
//   - 도구를 누르는 중이면 미룸 → 뗀 프레임에 저장 (설계 Review Focus 3)
//   - 손님이 나가면 한 번 (멈춤 중이어도 — 저장은 멈춤 중에도 된다)
//   - 끄면 둘 다 안 함 (간격 · 손님 퇴장). 저장할 수 없는 동안 (저장 중 · 손님 · 입자 · UI 없는 실행) 은 때가 와도 기다림
#pragma once

#include "CoreMinimal.h"
#include "Delegates/IDelegateInstance.h"

class FSandNetSession;

enum class EBayAutosaveReason : uint8 { None, Interval, GuestLeft };

struct FBayAutosaveInput
{
	bool bEnabled = true;        // 설정 자동 저장 켬
	double IntervalSec = 600.0;  // 설정 간격 (Bay.AutosaveSeconds > 0 이면 그 값)
	bool bSimRunning = true;     // 메뉴가 시뮬을 멈추지 않음
	bool bToolHeld = false;      // 도구 누르는 중
	bool bCanSave = true;        // UBaySession::CanSaveNow(…, bAllowWithGuests = true) — 저장 중이 아님 · 방장 · 혼자
};

class FBayAutosaveClock
{
public:
	/** Dt = 벽 시간 (s). 저장할 때면 이유 (그리고 시계 · 손님 퇴장 요청을 비움), 아니면 None */
	EBayAutosaveReason Tick(double Dt, const FBayAutosaveInput& In);
	/** 손님 하나 나감 (방장 FSandNetSession::OnClientLeft) — 다음 Tick 에 저장 (누르는 중이면 뗀 뒤) */
	void RequestGuestLeft() { ++GuestLeft; }
	/** 저장 하나가 끝남 (자동 · 수동) — 간격을 처음부터. 손님 퇴장 요청은 둔다 (뜬 뒤에 나갔을 수 있음) */
	void OnSaved() { Elapsed = 0.0; }
	/** 새 해변 · 맵 — 다 비움 */
	void Reset() { Elapsed = 0.0; GuestLeft = 0; }
	double GetElapsed() const { return Elapsed; }
	int32 GetPendingGuestLeft() const { return GuestLeft; }
	int32 GetNumFired() const { return NumFired; }

private:
	double Elapsed = 0.0;
	int32 GuestLeft = 0;
	int32 NumFired = 0;
};

/** 자동 저장 간격 (s): 시험 콘솔값 (> 0) 이 있으면 그 값, 아니면 설정 분 × 60 */
double BayAutosaveIntervalSec(float ConsoleSec, int32 SettingMinutes);
/** 방장 세션이면 손님 퇴장 → Request 연결 (손님 · 고리 · 혼자는 연결 안 함 — 빈 핸들). 부른 쪽이 세션보다 먼저 사라지면 OnClientLeft.Remove */
FDelegateHandle BayAutosaveOnGuestLeave(FSandNetSession& Net, TFunction<void()> Request);
