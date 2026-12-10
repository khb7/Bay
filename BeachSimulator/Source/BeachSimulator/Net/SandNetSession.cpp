#include "SandNetSession.h"
#include "SandNetRelay.h"
#include "SandGridGpu.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"

DEFINE_LOG_CATEGORY_STATIC(LogSandNetSession, Log, All);

FSandNetSession* FSandNetSession::GActive = nullptr;

static FAutoConsoleCommand GSandNetDumpBed(TEXT("sandnet.dumpbed"), TEXT("mp-01: 지금 bed 를 Saved/SpikeRuns/mpbed_<host|client>.bin 으로 (V4 비교)"),
	FConsoleCommandDelegate::CreateLambda([]() { if (FSandNetSession* S = FSandNetSession::Get()) { S->DumpBed(); } }));

bool FSandNetSession::IsRequested(const TCHAR* Cmd)
{
	return FParse::Param(Cmd, TEXT("mploop")) || FParse::Param(Cmd, TEXT("mphost")) || FParse::Param(Cmd, TEXT("mpjoin"));
}

bool FSandNetSession::IsClient(const TCHAR* Cmd)
{
	return FParse::Param(Cmd, TEXT("mpjoin")) && !FParse::Param(Cmd, TEXT("mploop")) && !FParse::Param(Cmd, TEXT("mphost"));
}

TUniquePtr<FSandNetSession> FSandNetSession::CreateFromCommandLine(const TCHAR* Cmd, UWorld& World, FSandGridGpu& Grid, float Dx, float Dy, bool bPeriodicY, uint32 SceneHash, TFunction<void(const FSandResolvedStamp&)> Apply)
{
	ESandNetMode M = ESandNetMode::Off;
	if (FParse::Param(Cmd, TEXT("mploop"))) { M = ESandNetMode::Loop; }
	else if (FParse::Param(Cmd, TEXT("mphost"))) { M = ESandNetMode::Host; }
	else if (FParse::Param(Cmd, TEXT("mpjoin"))) { M = ESandNetMode::Client; }
	if (M == ESandNetMode::Off) { return nullptr; }
	UE_LOG(LogSandNetSession, Display, TEXT("MP 세션: %s · 장면 지문 %08x · 넷 모드 %d"), M == ESandNetMode::Loop ? TEXT("loop (측정, 네트워크 없음)") : M == ESandNetMode::Host ? TEXT("방장") : TEXT("클라이언트"), SceneHash, (int32)World.GetNetMode());
	TUniquePtr<FSandNetSession> S = MakeUnique<FSandNetSession>(M, World, Grid, Dx, Dy, bPeriodicY, SceneHash, MoveTemp(Apply));
	FParse::Value(Cmd, TEXT("mpdumpat="), S->DumpAt);
	return S;
}

FSandNetSession::FSandNetSession(ESandNetMode InMode, UWorld& InWorld, FSandGridGpu& InGrid, float InDx, float InDy, bool bInPeriodicY, uint32 InSceneHash, TFunction<void(const FSandResolvedStamp&)> InApply)
	: NetMode(InMode), World(&InWorld), Grid(InGrid), Dx(InDx), Dy(InDy), bPeriodicY(bInPeriodicY), SceneHash(InSceneHash), Apply(MoveTemp(InApply))
{
	NXc = Grid.GetNX() + 1; NYc = Grid.GetNY() + 1;
	check(GActive == nullptr);
	GActive = this;
	if (NetMode == ESandNetMode::Host)
	{
		PostLoginHandle = FGameModeEvents::GameModePostLoginEvent.AddRaw(this, &FSandNetSession::OnPostLogin);
		LogoutHandle = FGameModeEvents::GameModeLogoutEvent.AddRaw(this, &FSandNetSession::OnLogout);
	}
	if (NetMode == ESandNetMode::Client)
	{
		TArray<float> Zero; Zero.SetNumZeroed(NXc * NYc);
		Codec.Init(NXc, NYc, bPeriodicY, Zero);   // 방장의 전체 bed 가 오면 덮어씀
	}
}

FSandNetSession::~FSandNetSession()
{
	if (PostLoginHandle.IsValid()) { FGameModeEvents::GameModePostLoginEvent.Remove(PostLoginHandle); }
	if (LogoutHandle.IsValid()) { FGameModeEvents::GameModeLogoutEvent.Remove(LogoutHandle); }
	if (GActive == this) { GActive = nullptr; }
}

// ---------------------------------------------------------------- 공통
bool FSandNetSession::SubmitStamp(const FSandResolvedStamp& S)
{
	FSandNetStamp M; M.SimTime = Now; M.S = S;
	if (NetMode == ESandNetMode::Host)
	{
		M.Player = 0; M.Seq = NextSeq++;
		for (FClient& C : Clients) { if (C.bReady) { C.StampsOut.Add(M); } }
		return true;
	}
	if (NetMode == ESandNetMode::Client)
	{
		M.Player = MyPlayer; M.Seq = NextSeq++;
		StampsToHost.Add(M);
		FPending P; P.Seq = M.Seq;
		SandNetTilesUnder(S, Dx, Dy, NXc, NYc, bPeriodicY, P.Tiles);
		Pending.Add(MoveTemp(P));
		return true;
	}
	return false;
}

float FSandNetSession::TimeScale() const
{
	return NetMode == ESandNetMode::Client ? Clock.TimeScale(Now, FPlatformTime::Seconds()) : 1.f;
}

void FSandNetSession::Tick(float SimTime, float Dt)
{
	Now = SimTime;
	if (DumpAt >= 0.f && SimTime >= DumpAt) { DumpAt = -1.f; DumpBed(); }
	if (NetMode == ESandNetMode::Loop || NetMode == ESandNetMode::Host) { HostTick(SimTime); }
	else if (NetMode == ESandNetMode::Client) { ClientTick(SimTime); }
}

void FSandNetSession::DumpBed() const
{
	TArray<float> B; Grid.DownloadBed(B);
	const FString Path = FPaths::ProjectSavedDir() / TEXT("SpikeRuns") / (NetMode == ESandNetMode::Client ? TEXT("mpbed_client.bin") : TEXT("mpbed_host.bin"));
	FFileHelper::SaveArrayToFile(TArrayView<const uint8>((const uint8*)B.GetData(), B.Num() * sizeof(float)), *Path);
	UE_LOG(LogSandNetSession, Display, TEXT("MP dumpbed %.1fs: %s (%d×%d 꼭짓점)"), Now, *Path, NXc, NYc);
}

// ---------------------------------------------------------------- 방장 (Loop 도 이 길 — 송신만 뺌)
void FSandNetSession::OnPostLogin(AGameModeBase* GM, APlayerController* PC)
{
	UWorld* W = World.Get();
	if (!PC || PC->IsLocalController() || !W || PC->GetWorld() != W) { return; }
	FActorSpawnParameters P; P.Owner = PC;
	ASandNetRelay* R = W->SpawnActor<ASandNetRelay>(P);
	if (!R) { UE_LOG(LogSandNetSession, Error, TEXT("MP: relay spawn 실패")); return; }
	R->Player = NextPlayer++;
	FClient C; C.Relay = R; C.Player = R->Player;
	Clients.Add(MoveTemp(C));
	UE_LOG(LogSandNetSession, Display, TEXT("MP 방장: 플레이어 %d 접속 (%s)"), R->Player, *PC->GetName());
	OnClientJoined.Broadcast();   // ui-02 t3: 되돌리기 고리 비움
}

void FSandNetSession::TestAddFakeClient()
{
	FClient C; C.Player = NextPlayer++;
	Clients.Add(MoveTemp(C));
	OnClientJoined.Broadcast();
}

void FSandNetSession::TestReceiveStamp(float Volume)
{
	FSandResolvedStamp S;
	S.Kind = ESandTool::Dig;
	S.X = 0.5f * Dx * (NXc - 1); S.Y = 0.5f * Dy * (NYc - 1);
	S.Radius = 0.15f; S.Volume = -FMath::Abs(Volume);
	if (Apply) { Apply(S); }
}

void FSandNetSession::TestRemoveFakeClients()
{
	const int32 N = Clients.RemoveAll([](const FClient& C) { return !C.Relay.IsValid(); });
	for (int32 k = 0; k < N; ++k) { OnClientLeft.Broadcast(); }   // ui-02 t5: 나간 손님마다
}

void FSandNetSession::OnLogout(AGameModeBase* GM, AController* Ctl)
{
	for (int32 k = Clients.Num() - 1; k >= 0; --k)
	{
		ASandNetRelay* R = Clients[k].Relay.Get();
		if (!R || R->GetOwner() == Ctl)
		{
			UE_LOG(LogSandNetSession, Display, TEXT("MP 방장: 플레이어 %d 나감"), Clients[k].Player);
			Clients.RemoveAt(k);
			if (R) { R->Destroy(); }   // Destroy → EndPlay → OnRelayGone 이 Clients 를 또 지운다 — 먼저 빼 둔다
			k = FMath::Min(k, Clients.Num());
			OnClientLeft.Broadcast();   // ui-02 t5: 자동 저장 한 번 (설계 §3.1)
		}
	}
}

void FSandNetSession::OnRelayGone(ASandNetRelay* R)
{
	if (NetMode == ESandNetMode::Host)
	{
		const int32 N = Clients.RemoveAll([R](const FClient& C) { return C.Relay.Get() == R || !C.Relay.IsValid(); });
		for (int32 k = 0; k < N; ++k) { OnClientLeft.Broadcast(); }   // ui-02 t5: 로그아웃 없이 relay 만 사라짐 (연결 끊김) — OnLogout 이 먼저 뺐으면 0
	}
	if (NetMode == ESandNetMode::Client && LocalRelay.Get() == R) { LocalRelay.Reset(); UE_LOG(LogSandNetSession, Warning, TEXT("MP 클라이언트: relay 사라짐 (방장 연결 끊김?)")); }
}

void FSandNetSession::HostOnReady(ASandNetRelay* R)
{
	for (FClient& C : Clients)
	{
		if (C.Relay.Get() != R) { continue; }
		C.bReady = true; C.bNeedFull = true;
		R->ClientHello(SceneHash, C.Player);
		UE_LOG(LogSandNetSession, Display, TEXT("MP 방장: 플레이어 %d 준비 — 인사 · 전체 bed 보냄"), C.Player);
	}
}

void FSandNetSession::HostOnStamps(ASandNetRelay* R, const TArray<uint8>& Packed)
{
	FClient* From = Clients.FindByPredicate([R](const FClient& C) { return C.Relay.Get() == R; });
	TArray<FSandNetStamp> In;
	if (!From || !SandNetUnpackStamps(Packed, In)) { UE_LOG(LogSandNetSession, Warning, TEXT("MP 방장: 명령 묶음을 못 읽음")); return; }
	if (const int32 Bad = SandNetSanitizeStamps(In, Dx * (NXc - 1), Dy * (NYc - 1), FSandNetLimits::MaxPerPack); Bad > 0)
	{
		UE_LOG(LogSandNetSession, Warning, TEXT("MP 방장: 플레이어 %d 의 명령 %d 개를 버림 (범위 밖 · 수 아님 · 묶음 상한 %d)"), From->Player, Bad, FSandNetLimits::MaxPerPack);
	}
	for (FSandNetStamp& M : In)
	{
		M.Player = From->Player;   // 보낸 사람 번호는 믿지 않는다
		if (Apply) { Apply(M.S); }
		From->LastSeq = FMath::Max(From->LastSeq, M.Seq);
		for (FClient& C : Clients) { if (&C != From && C.bReady) { C.StampsOut.Add(M); } }
	}
}

void FSandNetSession::HostTick(float SimTime)
{
	const bool bHost = NetMode == ESandNetMode::Host;
	bool bBusy = false;   // 전 묶음 조각이 남았으면 새 묶음을 만들지 않는다 (Review Focus 2)
	for (const FClient& C : Clients) { bBusy |= C.Out.Num() > 0; }
	if (!bBedRequested && !bBusy && (!bCodecReady || SimTime >= NextSend))
	{
		Grid.RequestBed(); bBedRequested = true;
		NextSend = SimTime + SendPeriod;
		for (FClient& C : Clients) { C.AckAtRequest = C.LastSeq; }
	}
	TArray<float> Bed;
	if (bBedRequested && Grid.PollBed(Bed))
	{
		bBedRequested = false;
		if (!bCodecReady)
		{
			Codec.Init(NXc, NYc, bPeriodicY, Bed); bCodecReady = true; TotStart = SimTime;
			UE_LOG(LogSandNetSession, Display, TEXT("MP bed 기준 %d×%d 꼭짓점 · 타일 %d×%d"), NXc, NYc, Codec.NumTilesX(), Codec.NumTilesY());
		}
		else
		{
			TArray<uint8> Msg; TArray<int32> Tiles;
			Codec.Encode(Bed, false, Msg, &Tiles);
			LastTiles = Tiles.Num(); LastPacked = Msg.Num();
			LastRaw = 0; if (Msg.Num() >= 5) { uint32 Rn = 0; FMemory::Memcpy(&Rn, Msg.GetData() + 1, 4); LastRaw = (int32)Rn; }
			WinBytes += Msg.Num(); TotBytes += Msg.Num();
			if (bHost)
			{
				const uint32 Id = Msg.Num() > 0 ? NextMsgId++ : 0;
				for (FClient& C : Clients)
				{
					if (!C.bReady || C.bNeedFull) { continue; }
					if (Msg.Num() > 0)
					{
						FOutMsg& O = C.Out.AddDefaulted_GetRef(); O.MsgId = Id; O.AckSeq = C.AckAtRequest;
						SandNetSplit(Msg, ChunkBytes, O.Chunks);
						C.AckSent = C.AckAtRequest;
					}
					else if (C.AckAtRequest > C.AckSent)   // bed 가 안 바뀐 명령 (물 붓기 · 손 빈 파기) 도 확인해야 미룬 타일이 풀린다
					{
						FOutMsg& O = C.Out.AddDefaulted_GetRef(); O.MsgId = NextMsgId++; O.AckSeq = C.AckAtRequest;
						O.Chunks.AddDefaulted();   // 빈 조각 하나 = 확인만
						C.AckSent = C.AckAtRequest;
					}
				}
			}
		}
	}
	if (bHost && bCodecReady)
	{
		for (FClient& C : Clients)
		{
			if (!C.bReady || !C.bNeedFull) { continue; }
			TArray<uint8> Full; Codec.Encode(Codec.Baseline, true, Full, nullptr);
			FOutMsg& O = C.Out.AddDefaulted_GetRef(); O.MsgId = NextMsgId++; O.AckSeq = C.LastSeq; C.AckSent = C.LastSeq;
			SandNetSplit(Full, ChunkBytes, O.Chunks);
			C.bNeedFull = false;
			UE_LOG(LogSandNetSession, Display, TEXT("MP 방장: 플레이어 %d 에 전체 bed %d B (%d 조각)"), C.Player, Full.Num(), O.Chunks.Num());
		}
	}
	if (bHost)
	{
		HostSendChunks();
		for (FClient& C : Clients)
		{
			ASandNetRelay* R = C.Relay.Get();
			if (R && C.StampsOut.Num() > 0) { TArray<uint8> P; SandNetPackStamps(C.StampsOut, P); R->ClientStamps(P); }
			C.StampsOut.Reset();
		}
	}
	if (SimTime >= NextLog) { LogLoop(SimTime); NextLog = FMath::FloorToFloat(SimTime) + 1.f; }
}

void FSandNetSession::HostSendChunks()
{
	for (FClient& C : Clients)
	{
		ASandNetRelay* R = C.Relay.Get();
		if (!R) { C.Out.Reset(); continue; }
		int32 Budget = MaxChunksPerTick;
		while (Budget > 0 && C.Out.Num() > 0)
		{
			FOutMsg& O = C.Out[0];
			R->ClientBedChunk(O.MsgId, (uint16)O.Next, (uint16)O.Chunks.Num(), O.AckSeq, O.Chunks[O.Next]);
			--Budget;
			if (++O.Next >= O.Chunks.Num()) { C.Out.RemoveAt(0); }
		}
	}
}

void FSandNetSession::HostOnPing(ASandNetRelay* R, uint32 Seq, double ClientWall)
{
	if (R) { R->ClientPong(Seq, ClientWall, Now); }
}

void FSandNetSession::LogLoop(float SimTime)
{
	if (!bCodecReady) { return; }
	const float KBs = WinBytes / 1024.f;   // 지난 1 s (sim)
	MaxKBs = FMath::Max(MaxKBs, KBs);
	const float Span = FMath::Max(SimTime - TotStart, 1e-3f);
	UE_LOG(LogSandNetSession, Display, TEXT("MP %s %.0fs: 타일 %d / %d · 압축 전 %d B · 후 %d B · %.1f KB/s (지난 1 s) · 최대 %.1f · 평균 %.2f KB/s · 클라이언트 %d"),
		NetMode == ESandNetMode::Loop ? TEXT("loop") : TEXT("host"), SimTime, LastTiles, Codec.NumTilesX() * Codec.NumTilesY(), LastRaw, LastPacked, KBs, MaxKBs, TotBytes / 1024.f / Span, Clients.Num());
	WinBytes = 0;
}

// ---------------------------------------------------------------- 클라이언트
void FSandNetSession::OnLocalRelay(ASandNetRelay* R)
{
	if (NetMode != ESandNetMode::Client) { return; }
	LocalRelay = R;
	R->ServerReady();
	UE_LOG(LogSandNetSession, Display, TEXT("MP 클라이언트: relay 받음 — 준비 알림"));
}

void FSandNetSession::ClientOnHello(uint32 HostHash, uint8 YourPlayer)
{
	if (HostHash != SceneHash)
	{
		UE_LOG(LogSandNetSession, Error, TEXT("MP 클라이언트: 장면 지문이 다름 (방장 %08x · 나 %08x) — 같은 장면 플래그로 실행해야 한다. 연결을 끊는다"), HostHash, SceneHash);
		if (GEngine && World.IsValid()) { GEngine->Exec(World.Get(), TEXT("disconnect")); }
		return;
	}
	bHello = true; MyPlayer = YourPlayer;
	UE_LOG(LogSandNetSession, Display, TEXT("MP 클라이언트: 장면 지문 일치 %08x · 나는 플레이어 %d"), SceneHash, MyPlayer);
}

void FSandNetSession::ClientOnStamps(const TArray<uint8>& Packed)
{
	TArray<FSandNetStamp> In;
	if (!SandNetUnpackStamps(Packed, In)) { return; }
	for (const FSandNetStamp& M : In) { if (Apply) { Apply(M.S); } }   // 남의 명령 — 바로 보이게. bed 는 방장 Δ 가 덮어쓴다
}

void FSandNetSession::ClientOnBedChunk(uint32 MsgId, uint16 Idx, uint16 Count, uint32 AckSeq, const TArray<uint8>& Chunk)
{
	TArray<uint8> Msg;
	if (!Reasm.Add(MsgId, Idx, Count, Chunk, Msg)) { return; }
	if (Msg.Num() == 0) { if (bGotFull) { ClientApplyBed(AckSeq, TArray<int32>()); } return; }   // 확인만
	const bool bFull = Msg.Num() > 0 && Msg[0] == 1;
	if (!bFull && !bGotFull) { UE_LOG(LogSandNetSession, Warning, TEXT("MP 클라이언트: 전체 bed 전에 Δ 가 옴 — 버림")); return; }
	TArray<int32> Tiles;
	if (!Codec.Decode(Msg, Tiles)) { UE_LOG(LogSandNetSession, Error, TEXT("MP 클라이언트: bed 묶음 %u 을 못 풂"), MsgId); return; }
	if (bFull) { bGotFull = true; UE_LOG(LogSandNetSession, Display, TEXT("MP 클라이언트: 전체 bed 받음 (%d B)"), Msg.Num()); }
	ClientApplyBed(AckSeq, Tiles);
}

void FSandNetSession::ClientApplyBed(uint32 AckSeq, const TArray<int32>& Tiles)
{
	Pending.RemoveAll([AckSeq](const FPending& P) { return P.Seq <= AckSeq; });
	TSet<int32> Held;
	for (const FPending& P : Pending) { Held.Append(P.Tiles); }
	TArray<int32> Up;
	for (const int32 T : Tiles) { if (Held.Contains(T)) { Deferred.Add(T); } else { Up.Add(T); } }
	for (auto It = Deferred.CreateIterator(); It; ++It) { if (!Held.Contains(*It)) { Up.AddUnique(*It); It.RemoveCurrent(); } }
	if (Up.Num() > 0) { Grid.UploadBedPatch(Codec.Baseline, Up, FSandBedCodec::Tile); }
}

void FSandNetSession::ClientTick(float SimTime)
{
	ASandNetRelay* R = LocalRelay.Get();
	for (int32 k = 0; R && k < StampsToHost.Num(); k += FSandNetLimits::MaxPerPack)   // 방장 묶음 상한에 맞춰 나눔
	{
		TArray<FSandNetStamp> Part(StampsToHost.GetData() + k, FMath::Min(FSandNetLimits::MaxPerPack, StampsToHost.Num() - k));
		TArray<uint8> P; SandNetPackStamps(Part, P); R->ServerStamps(P);
	}
	if (R) { StampsToHost.Reset(); }
	const double Wall = FPlatformTime::Seconds();
	if (R && bHello && Wall >= NextPingWall) { R->ServerPing(++PingSeq, Wall); NextPingWall = Wall + 1.0; }   // 5-4: 1 s 마다
	if (bHello && Wall >= NextClockLogWall)
	{
		NextClockLogWall = Wall + 1.0;
		const float E = Clock.LastError();
		UE_LOG(LogSandNetSession, Display, TEXT("MP clock: e %+.3f s · RTT %.1f ms · scale %.4f"), E, 1000.f * Clock.LastRtt(), TimeScale());
		if (bJumpChecked && FMath::Abs(E) > 2.f) { UE_LOG(LogSandNetSession, Warning, TEXT("MP clock: 방장과 %.1f s 벌어짐 — 방장이나 이 PC 가 30 fps 아래? (±2 %% 로 못 따라감 · 파도 위상만 어긋남, 지형은 방장 것)"), E); }
	}
	if (SimTime >= NextClockLog)
	{
		NextClockLog = FMath::FloorToFloat(SimTime) + 5.f;
		UE_LOG(LogSandNetSession, Display, TEXT("MP client %.0fs: relay %d · 인사 %d · 전체 bed %d · 확인 안 된 명령 %d · 미룬 타일 %d"), SimTime, R != nullptr, bHello, bGotFull, Pending.Num(), Deferred.Num());
	}
}

void FSandNetSession::ClientOnPong(uint32 Seq, double ClientWall, float HostSim)
{
	Clock.OnPong(ClientWall, FPlatformTime::Seconds(), HostSim, Now);
}

bool FSandNetSession::TakeTimeJump(float& OutSimTime)
{
	if (NetMode != ESandNetMode::Client || bJumpChecked) { return false; }
	if (!Clock.HasPong()) { return false; }
	bJumpChecked = true;
	if (!Clock.TakeJump(Now, FPlatformTime::Seconds(), OutSimTime)) { return false; }
	UE_LOG(LogSandNetSession, Display, TEXT("MP clock: 방장 시간으로 한 번 뜀 %.2f → %.2f s (접속 · ±2 %% 로는 못 따라잡음)"), Now, OutSimTime);
	return true;
}
