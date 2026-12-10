#include "BayAutosave.h"
#include "../Net/SandNetSession.h"

EBayAutosaveReason FBayAutosaveClock::Tick(double Dt, const FBayAutosaveInput& In)
{
	if (!In.bEnabled) { Reset(); return EBayAutosaveReason::None; }   // 끄면 간격 · 손님 퇴장 둘 다 — 켜는 순간 0 부터
	if (In.bSimRunning) { Elapsed += FMath::Max(Dt, 0.0); }        // 멈춤 메뉴 동안 안 셈
	if (bRetry)   // ui-02 t6: 실패 뒤 RetrySec (벽 시계 — 멈춤 중에도 셈, 저장은 멈춤 중에도 된다) 동안은 간격 · 손님 퇴장 모두 기다림
	{
		RetryIn = FMath::Max(RetryIn - FMath::Max(Dt, 0.0), 0.0);
		if (RetryIn < 1e-6) { RetryIn = 0.0; }   // 벽 시계 합의 반올림 (60 − 59.9 − 0.1)
		if (RetryIn > 0.0) { return EBayAutosaveReason::None; }
	}
	const bool bGuest = GuestLeft > 0 || bRetryGuest;
	if (!bGuest && !bRetry && Elapsed < In.IntervalSec) { return EBayAutosaveReason::None; }
	if (In.bToolHeld || !In.bCanSave) { return EBayAutosaveReason::None; }   // 때가 왔지만 기다림 (뗀 뒤 · 저장 끝난 뒤)
	Reset();   // 손님 여럿이 한꺼번에 나가도 한 번
	++NumFired;
	return bGuest ? EBayAutosaveReason::GuestLeft : EBayAutosaveReason::Interval;
}

void FBayAutosaveClock::OnFailed(EBayAutosaveReason R)
{
	if (R == EBayAutosaveReason::None) { return; }
	bRetry = true;
	RetryIn = RetrySec;
	bRetryGuest |= R == EBayAutosaveReason::GuestLeft;   // 손님 퇴장 저장 요청은 남김 (다시 할 때 이유도 손님 퇴장)
}

double BayAutosaveIntervalSec(float ConsoleSec, int32 SettingMinutes)
{
	return ConsoleSec > 0.f ? (double)ConsoleSec : 60.0 * SettingMinutes;
}

FDelegateHandle BayAutosaveOnGuestLeave(FSandNetSession& Net, TFunction<void()> Request)
{
	if (Net.Mode() != ESandNetMode::Host || !Request) { return FDelegateHandle(); }   // 손님은 저장 안 함 · 고리 (-mploop) 는 손님 없음
	return Net.OnClientLeft.AddLambda(MoveTemp(Request));
}
