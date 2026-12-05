// mp-01 멀티 세션 — 모드 · bed Δ 송신 주기 · 통계 (Docs/design/mp-01-plan.md 5-1 · 5-3)
//   (없음) Net = null · -mploop 인코더만 (측정) · -mphost 방장 · -mpjoin 클라이언트
//   USandWavesSubsystem 이 소유. 격자보다 먼저 사라진다 (멤버 순서)

#pragma once

#include "CoreMinimal.h"
#include "SandNetCore.h"

class FSandGridGpu;
class ASandNetRelay;

enum class ESandNetMode : uint8 { Off, Loop, Host, Client };

class FSandNetSession
{
public:
	/** 플래그 (-mploop · -mphost · -mpjoin) 가 없으면 nullptr */
	static TUniquePtr<FSandNetSession> CreateFromCommandLine(const TCHAR* Cmd, FSandGridGpu& Grid, float Dx, float Dy, bool bPeriodicY);
	static bool IsRequested(const TCHAR* Cmd);
	FSandNetSession(ESandNetMode InMode, FSandGridGpu& InGrid, float InDx, float InDy, bool bInPeriodicY);

	ESandNetMode Mode() const { return NetMode; }
	/** Grid->Advance 뒤 매 프레임 — 5 Hz 리드백 → 인코드 → (Loop: 크기만 셈 · Host: 조각 대기열) */
	void Tick(float SimTime, float Dt);
	/** 로컬 도구 명령 (이미 로컬에 적용됨). 보낼 게 있으면 true. Loop 는 false */
	bool SubmitStamp(const FSandResolvedStamp& S);
	/** 클라이언트 Dt 배율. Host · Loop 는 1 */
	float TimeScale() const { return 1.f; }

private:
	void LogLoop(float SimTime);

	ESandNetMode NetMode;
	FSandGridGpu& Grid;
	float Dx, Dy;
	bool bPeriodicY;
	int32 NXc = 0, NYc = 0;

	FSandBedCodec Codec;
	bool bCodecReady = false, bBedRequested = false;
	float NextSend = 0.f;
	static constexpr float SendPeriod = 0.2f;   // 5 Hz

	// 통계 (Loop · Host)
	float NextLog = 1.f;
	int64 WinBytes = 0, TotBytes = 0; float TotStart = -1.f;
	float MaxKBs = 0.f;
	int32 LastTiles = 0, LastRaw = 0, LastPacked = 0;
};
