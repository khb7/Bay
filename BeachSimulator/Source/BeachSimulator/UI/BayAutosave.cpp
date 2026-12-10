#include "BayAutosave.h"
#include "../Net/SandNetSession.h"

EBayAutosaveReason FBayAutosaveClock::Tick(double Dt, const FBayAutosaveInput& In)
{
	if (!In.bEnabled) { Reset(); return EBayAutosaveReason::None; }   // 끄면 간격 · 손님 퇴장 둘 다 — 켜는 순간 0 부터
	if (In.bSimRunning) { Elapsed += FMath::Max(Dt, 0.0); }        // 멈춤 메뉴 동안 안 셈
	const bool bGuest = GuestLeft > 0;
	if (!bGuest && Elapsed < In.IntervalSec) { return EBayAutosaveReason::None; }
	if (In.bToolHeld || !In.bCanSave) { return EBayAutosaveReason::None; }   // 때가 왔지만 기다림 (뗀 뒤 · 저장 끝난 뒤)
	Reset();   // 손님 여럿이 한꺼번에 나가도 한 번
	++NumFired;
	return bGuest ? EBayAutosaveReason::GuestLeft : EBayAutosaveReason::Interval;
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
