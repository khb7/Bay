// mp-01 멀티 세션 — 모드 · bed Δ 송신 · 명령 중계 · 시간 보정 (Docs/design/mp-01-plan.md 5)
//   (없음) Net = null · -mploop 인코더만 (측정) · -mphost 방장 · -mpjoin 클라이언트
//   USandWavesSubsystem 이 소유. 격자보다 먼저 사라진다 (멤버 순서). relay 는 Get() 으로 찾는다 (세션은 한 번에 하나)

#pragma once

#include "CoreMinimal.h"
#include "UObject/WeakObjectPtr.h"
#include "SandNetCore.h"

class FSandGridGpu;
class ASandNetRelay;
class AGameModeBase;
class APlayerController;
class AController;
class UWorld;

enum class ESandNetMode : uint8 { Off, Loop, Host, Client };

class FSandNetSession
{
public:
	/** 플래그 (-mploop · -mphost · -mpjoin) 가 없으면 nullptr */
	static TUniquePtr<FSandNetSession> CreateFromCommandLine(const TCHAR* Cmd, UWorld& World, FSandGridGpu& Grid, float Dx, float Dy, bool bPeriodicY, uint32 SceneHash, TFunction<void(const FSandResolvedStamp&)> Apply);
	static bool IsRequested(const TCHAR* Cmd);
	static bool IsClient(const TCHAR* Cmd);
	static FSandNetSession* Get() { return GActive; }
	FSandNetSession(ESandNetMode InMode, UWorld& InWorld, FSandGridGpu& InGrid, float InDx, float InDy, bool bInPeriodicY, uint32 InSceneHash, TFunction<void(const FSandResolvedStamp&)> InApply);
	~FSandNetSession();

	ESandNetMode Mode() const { return NetMode; }
	/** ui-02 t3: 방장에 접속한 손님 수 (준비 전 포함). 되돌리기 · 상태 적용은 0 일 때만 (설계 §3.2) */
	int32 NumClients() const { return Clients.Num(); }
	/** ui-02 t3: 손님이 들어온 순간 (방장) — SandWaves 가 되돌리기 고리를 비운다 */
	FSimpleMulticastDelegate OnClientJoined;
	/** ui-02 t5: 손님이 나간 순간 (방장, 나간 손님마다 한 번) — 세션이 자동 저장 한 번 (설계 §3.1) */
	FSimpleMulticastDelegate OnClientLeft;
	/** -nettest 전용: relay 없는 가짜 손님 하나 더하기 (OnClientJoined 알림) · 다 빼기 (ui-02 t5: 뺀 손님마다 OnClientLeft) */
	void TestAddFakeClient();
	void TestRemoveFakeClients();
	/** ui-02 t6 시험 전용: 손님 명령 하나가 도착한 것처럼 (HostOnStamps 와 같은 Apply 길) — 안쪽 격자 가운데 파기 Volume (m³) */
	void TestReceiveStamp(float Volume);
	/** Grid->Advance 뒤 매 프레임 — 5 Hz 리드백 → 인코드 → (Loop: 크기만 셈 · Host: 조각 송신) · 명령 묶음 송신 */
	void Tick(float SimTime, float Dt);
	/** 로컬 도구 명령 (이미 로컬에 적용됨). 보낼 게 있으면 true. Loop 는 false */
	bool SubmitStamp(const FSandResolvedStamp& S);
	/** 클라이언트 Dt 배율 (1 ± 2 %). Host · Loop 는 1 */
	float TimeScale() const;
	/** 클라이언트: 첫 pong 뒤 한 번, 방장과 0.5 s 넘게 다르면 true 와 맞출 시뮬 시간 (늦은 접속). 부르는 쪽이 격자 시간을 바꾼다 */
	bool TakeTimeJump(float& OutSimTime);
	/** 진단: 지금 bed 를 Saved/SpikeRuns/mpbed_<host|client>.bin 으로 (sandnet.dumpbed) */
	void DumpBed() const;

	// relay 가 부른다
	void OnLocalRelay(ASandNetRelay* R);
	void OnRelayGone(ASandNetRelay* R);
	void HostOnReady(ASandNetRelay* R);
	void HostOnStamps(ASandNetRelay* R, const TArray<uint8>& Packed);
	void HostOnPing(ASandNetRelay* R, uint32 Seq, double ClientWall);
	void ClientOnHello(uint32 HostHash, uint8 YourPlayer);
	void ClientOnStamps(const TArray<uint8>& Packed);
	void ClientOnBedChunk(uint32 MsgId, uint16 Idx, uint16 Count, uint32 AckSeq, const TArray<uint8>& Chunk);
	void ClientOnPong(uint32 Seq, double ClientWall, float HostSim);

private:
	void OnPostLogin(AGameModeBase* GM, APlayerController* PC);
	void OnLogout(AGameModeBase* GM, AController* C);
	void HostTick(float SimTime);
	void ClientTick(float SimTime);
	void HostSendChunks();
	void ClientApplyBed(uint32 AckSeq, const TArray<int32>& Tiles);
	void LogLoop(float SimTime);

	static FSandNetSession* GActive;
	ESandNetMode NetMode;
	TWeakObjectPtr<UWorld> World;
	FSandGridGpu& Grid;
	float Dx, Dy;
	bool bPeriodicY;
	int32 NXc = 0, NYc = 0;
	uint32 SceneHash = 0;
	TFunction<void(const FSandResolvedStamp&)> Apply;
	float Now = 0.f;   // 마지막 Tick 의 SimTime
	float DumpAt = -1.f;   // -mpdumpat=<s> — 이 SimTime 을 넘으면 DumpBed 한 번 (V4 자동)

	FSandBedCodec Codec;
	bool bCodecReady = false, bBedRequested = false;
	float NextSend = 0.f;
	static constexpr float SendPeriod = 0.2f;    // 5 Hz
	static constexpr int32 ChunkBytes = 16 * 1024;
	static constexpr int32 MaxChunksPerTick = 4;

	// 방장
	struct FOutMsg { uint32 MsgId = 0; uint32 AckSeq = 0; TArray<TArray<uint8>> Chunks; int32 Next = 0; };
	struct FClient
	{
		TWeakObjectPtr<ASandNetRelay> Relay;
		uint8 Player = 0;
		bool bReady = false, bNeedFull = false;
		uint32 LastSeq = 0;          // 이 클라이언트 명령 중 받아 적용한 마지막 seq
		uint32 AckAtRequest = 0;     // 지금 리드백 요청 때의 LastSeq (스냅숏에 들어간 것)
		uint32 AckSent = 0;          // 마지막으로 보낸 확인 번호
		TArray<FOutMsg> Out;
		TArray<FSandNetStamp> StampsOut;   // 남의 명령 중계
	};
	TArray<FClient> Clients;
	uint8 NextPlayer = 1;
	uint32 NextMsgId = 1;
	FDelegateHandle PostLoginHandle, LogoutHandle;

	// 클라이언트
	TWeakObjectPtr<ASandNetRelay> LocalRelay;
	bool bHello = false, bGotFull = false;
	uint8 MyPlayer = 0;
	uint32 NextSeq = 1;
	struct FPending { uint32 Seq = 0; TArray<int32> Tiles; };
	TArray<FPending> Pending;          // 확인 안 된 자기 명령
	TSet<int32> Deferred;              // 확인을 기다리며 업로드를 미룬 타일
	TArray<FSandNetStamp> StampsToHost;
	FSandNetReassembler Reasm;
	FSandNetClock Clock;
	uint32 PingSeq = 0;
	float NextClockLog = 0.f;
	double NextPingWall = 0.0, NextClockLogWall = 0.0;
	bool bJumpChecked = false;

	// 통계 (Loop · Host)
	float NextLog = 1.f;
	int64 WinBytes = 0, TotBytes = 0; float TotStart = -1.f;
	float MaxKBs = 0.f;
	int32 LastTiles = 0, LastRaw = 0, LastPacked = 0;
};
