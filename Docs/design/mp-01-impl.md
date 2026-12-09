# mp-01 멀티플레이 뼈대 — 구현 계획

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** `-mphost` / `-mpjoin` / `-mploop` 플래그로만 켜지는 멀티플레이 뼈대 — 방장 권한 bed Δ 동기화 · 도구 명령 중계 · sim 시간 보정.

**Architecture:** 네트워크와 무관한 코어 (`Net/SandNetCore`) 를 커맨드릿 시험으로 먼저 굳힌다. 그 위에 GPU bed 리드백 · 업로드, `ApplyStamp` 분리, 측정 모드, UE 복제 액터 (`ASandNetRelay`) 를 차례로 얹는다. `SandWaves.cpp` 는 `if (Net)` 호출 몇 곳만 바뀐다.

**Tech Stack:** UE 5.8 C++ · RDG compute (`SandGpu` 모듈) · UE 복제 (listen server, RPC) · `FCompression` (Oodle).

**Spec:** [mp-01-plan.md](mp-01-plan.md) — 빌더는 이 문서를 같이 읽는다. 근거: [papers D-N1](../research/papers.md).

## Global Constraints

- 플래그 (`-mphost` · `-mpjoin` · `-mploop`) 가 없으면 `Net` = null. 리드백 · 액터 · 로그 · 추가 GPU 패스 모두 없음.
- 플래그 없이 커맨드릿 측정 출력 8 개가 **바이트 단위로 같아야** 한다 (기준 = worktree 를 만든 커밋).
- 양자화 0.5 mm (`QuantM = 0.0005f`), int16. 타일 = 16×16 꼭짓점. 송신 5 Hz. RPC 조각 ≤ 16 KB.
- 시간 보정 배율 1 ± 2 %. `min(DeltaTime, 1/30)` 을 건 **뒤에** 곱한다.
- `-mp*` 에서: 쌓기는 격자 모드 (`bPileParticles = false`), `-wavesand` 무시. `-mpjoin` 에서는 `G.bMorph = false` · `G.bSus = false`.
- 멀티 코드는 `Source/BeachSimulator/Net/` 에 둔다.
- 작업은 git worktree 에서 한다 (`superpowers:using-git-worktrees`). 다른 세션이 master 에서 `SandGridGpu.cpp` · `SandGrid.usf` 를 고치고 있다.
- 커밋 메시지는 한국어로 쓰고, 프로젝트 기존 형식 (`mp-01 tN: …`) 을 따른다.

**공통 명령**

```
빌드:  "D:\UE_5.8\Engine\Build\BatchFiles\Build.bat" BeachSimulatorEditor Win64 Development "-Project=<worktree>\BeachSimulator\BeachSimulator.uproject" -WaitMutex
시험:  "D:\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "<worktree>\BeachSimulator\BeachSimulator.uproject" -run=SpikeSweep -nettest -AllowCommandletRendering -log=nettest.log -unattended -nopause -nosplash
바이트 비교 (끈 상태):  같은 커맨드릿 -gridwaves -nest -outly=340 -outdy=1 -morph -sus -wavesecs=60 을 기준 빌드 · 새 빌드로 돌려 Saved/SpikeRuns 의 출력 8 개 (waves_*.csv · _bed · _diag · _diago · _prof · _ry · _vort · _row.bin) 를 fc /b
게임 끈 상태:  UnrealEditor.exe <uproject> -game -sandwaves -nest -wavetooltest -sandwavesshot=<경로>  → 로그 "T6 도구: 파냄 … 쌓음 … 손 … 부은 물" 이 기준 빌드와 같음
```

시험 판정: `-nettest` 는 시험마다 `NETTEST <이름> PASS` 또는 `NETTEST <이름> FAIL <이유>` 를 로그에 쓰고, 하나라도 FAIL 이면 커맨드릿이 1 을 돌려준다.

## Review Focus

1. **periodic y 경계:** 꼭짓점 줄 NY 는 줄 0 과 같은 값이다. 한쪽만 바뀐 타일을 업로드하면 두 줄이 어긋난다 → Task 1 `BedCodecPeriodicRow` 와 Task 2 `UploadPeriodicRow` 로 막는다.
2. **같은 틱에 조각이 여러 묶음에 걸침 · 순서 뒤바뀜:** reliable RPC 라 순서는 지켜진다. 다만 조각 상한 때문에 묶음 하나가 여러 틱에 걸친다. 그 사이에 다음 묶음을 만들면 baseline 이 앞서간다 → Task 1 `ChunkReassembleInterleave`. 정책: **이전 묶음 조각을 다 보내기 전엔 새 묶음을 만들지 않는다** (Task 4).
3. **늦게 들어온 사람:** 접속 즉시 전체 bed 를 보낸다 (≈ 170 KB → 압축 후 수십 KB, 조각 여러 개) → Task 5 V1 에서 두 번째 클라이언트를 120 s 뒤에 붙여 V4 를 본다.
4. **연결이 끊긴 클라이언트:** 액터가 사라지면 세션의 플레이어 목록에서 빠져야 한다. 안 그러면 null 접근 → Task 5 시험 단계 "클라이언트 창 닫기 → 방장 계속 돎".
5. **양자화 누적:** baseline 에 원 값이 아니라 양자화된 Δ 를 더해야 방장과 클라이언트가 비트 단위로 같다 → Task 1 `BedCodecNoDrift` (1000 번 작은 변화 뒤 방장 baseline == 디코드 결과, 비트 비교).

---

### Task 1: 네트워크 무관 코어 + `-nettest`

**Files:**
- Create: `BeachSimulator/Source/BeachSimulator/Net/SandNetCore.h` · `SandNetCore.cpp`
- Create: `BeachSimulator/Source/BeachSimulator/Net/SandNetTest.cpp` (`int32 RunSandNetTest(const FString& Params)`)
- Modify: `BeachSimulator/Source/BeachSimulator/Spike/SpikeSweepCommandlet.cpp` — `Main` 에 `-nettest` 분기 (`-gridtest` 옆, 선언은 그 파일의 기존 `RunSandGridTest` 선언 방식대로)

**Interfaces — Produces:**

```cpp
// 이미 정해진 부피의 도구 명령 (Task 3 의 ApplyResolved 입력)
struct FSandResolvedStamp { ESandTool Kind; float X, Y, Radius; float Volume; };   // Volume m³: 바닥 ± (쌓기 +, 파기 −) · 물 +
struct FSandNetStamp { uint8 Player = 0; uint32 Seq = 0; float SimTime = 0.f; FSandResolvedStamp S; };
FArchive& operator<<(FArchive& Ar, FSandNetStamp& M);   // 고정 길이 ~32 B

struct FSandBedCodec
{
	int32 NXc = 0, NYc = 0;            // 꼭짓점 수 (NX+1, NY+1)
	static constexpr int32 Tile = 16;
	static constexpr float QuantM = 0.0005f;
	TArray<float> Baseline;            // 마지막으로 보낸 / 받은 값 (양자화 누적)
	void Init(int32 InNXc, int32 InNYc, const TArray<float>& Initial);
	// 방장: |Bed − Baseline| > QuantM 인 점이 있는 타일만. 보낸 타일 번호를 OutTiles 에. Baseline 갱신. bAll = 전체 (접속 시)
	void Encode(const TArray<float>& Bed, bool bAll, TArray<uint8>& Out, TArray<int32>* OutTiles = nullptr);
	// 클라이언트: Baseline 에 더하고 바뀐 타일 번호를 돌려준다
	bool Decode(const TArray<uint8>& In, TArray<int32>& OutTiles);
	int32 NumTilesX() const; int32 NumTilesY() const;
};

// 조각 나누기 · 다시 붙이기
void SandNetSplit(const TArray<uint8>& Msg, int32 MaxBytes, TArray<TArray<uint8>>& OutChunks);
struct FSandNetReassembler { bool Add(uint32 MsgId, uint16 Idx, uint16 Count, const TArray<uint8>& Chunk, TArray<uint8>& OutMsg); };   // 다 모이면 true

// 시계 (클라이언트)
struct FSandNetClock
{
	void OnPong(double LocalSendWall, double LocalRecvWall, float HostSim, float LocalSimAtRecv);   // 목표 = HostSim + RTT/2
	float TimeScale(float LocalSim) const;   // 1 + clamp(K·e, ±0.02), e = 목표 − LocalSim (마지막 pong 뒤 흐른 벽시계만큼 목표도 전진)
	float LastError() const; float LastRtt() const;
	float K = 0.5f;   // 1/s — e 1 s 를 ~2 s 에 따라잡는 정도 (상한 2 % 에 먼저 걸림)
};

// 아직 확인 안 된 자기 명령이 걸친 타일 (깜빡임 막기)
void SandNetTilesUnder(const FSandResolvedStamp& S, float Dx, float Dy, int32 NXc, int32 NYc, bool bPeriodicY, TArray<int32>& OutTiles);   // 반지름 + 1 칸
```

인코드 형식 (Task 1 이 정하고 Task 4 · 5 가 그대로 씀): `[uint16 타일 수][(uint16 타일 번호, int16 × Tile²)…]` 를 `FCompression::CompressMemory(NAME_Oodle, …)` 로 압축한다. 앞에 압축 전 크기 (uint32) 를 붙인다. 가장자리 타일도 Tile² 칸을 쓰고, 격자 밖 점은 0 으로 채운다.

- [ ] **Step 1: 실패하는 시험을 쓴다** (`SandNetTest.cpp`, 시험마다 `NETTEST` 줄)
  - `StampRoundTrip` — 값을 채운 `FSandNetStamp` 를 `FMemoryWriter` → `FMemoryReader` 로 돌리면 모든 필드가 같음.
  - `BedCodecRoundTrip` — 129×65 꼭짓점, 방장 · 클라이언트 `Init` 같은 값 → 방장 bed 에 반지름 0.3 m 구덩이 (−5 cm) → `Encode` → `Decode` → 클라이언트 Baseline 과 방장 bed 의 최대 차 ≤ 0.00025 (반 칸) · `OutTiles` 가 방장 · 클라이언트에서 같음.
  - `BedCodecSkipsQuiet` — 전 점에 +0.0004 m (문턱 아래) → `Encode` 의 타일 수 0.
  - `BedCodecNoDrift` — 무작위 점에 ±0.0003 m 를 1000 번 → 매번 Encode/Decode → 방장 Baseline 과 클라이언트 Baseline 이 `FMemory::Memcmp` 로 같음.
  - `BedCodecPeriodicRow` — 꼭짓점 줄 0 만 바꾸고 줄 NY 는 같게 둔 입력 → 디코드 뒤 줄 0 == 줄 NY (인코더가 periodic 이면 줄 NY 를 줄 0 으로 맞춰서 보낸다. `Init` 에 `bool bPeriodicY` 추가).
  - `BedCodecAll` — `bAll = true` 는 변화 없이도 모든 타일을 보냄.
  - `ChunkReassemble` — 50 000 B 메시지 → 16 384 B 로 나눔 → 4 조각 → 순서대로 `Add` → 마지막에만 true · 원문과 같음.
  - `ChunkReassembleInterleave` — 메시지 A 의 조각 1 개 뒤에 메시지 B 의 첫 조각이 오면 `Add` 가 A 를 버리고 B 를 받음 (경고 로그). 정책상 일어나면 안 되는 일을 안전하게 처리.
  - `ClockConverges` — 가짜 시계: 방장은 1.0 배, 클라이언트는 0.99 배 속도로 sim, RTT 0.1 s · 1 s 마다 pong, 60 s 동안 `TimeScale` 을 곱함 → 마지막 10 s |e| < 0.05 s.
  - `ClockClamped` — e = 10 s 면 `TimeScale` == 1.02.
  - `TilesUnder` — 반지름 0.2 m, dx 0.05 → 타일 경계를 걸친 위치에서 두 타일이 나옴. periodic y 면 y = 0.01 에서 마지막 타일 줄도 나옴.
- [ ] **Step 2: 빌드 · `-nettest` 실행 → 링크 오류 또는 FAIL 확인**
- [ ] **Step 3: `SandNetCore.cpp` 를 구현한다** — 위 시그니처. 양자화는 `q = FMath::Clamp(RoundToInt((Bed − Baseline) / QuantM), −32767, 32767)` 이고, `Baseline += q · QuantM`. 방장 · 클라이언트가 같은 식으로 더해야 비트가 같다.
- [ ] **Step 4: `-nettest` → 전부 PASS**
- [ ] **Step 5: 커밋** `mp-01 t1: 멀티 코어 (명령 · bed Δ 코덱 · 조각 · 시계) + -nettest`

---

### Task 2: GPU bed 비동기 리드백 · 패치 업로드

**Files:**
- Modify: `BeachSimulator/Source/SandGpu/Public/SandGridGpu.h` · `Private/SandGridGpu.cpp` (필요하면 `Shaders/Private/SandGrid.usf`)
- Modify: `BeachSimulator/Source/BeachSimulator/Net/SandNetTest.cpp` (GPU 시험 추가)

**Interfaces — Produces:**

```cpp
void RequestBed();                                   // RequestW 와 같은 형식, 꼭짓점 bed (b + b_struct — mp 에선 b_struct = 0)
bool PollBed(TArray<float>& OutBCorner);             // 준비됐으면 true
void UploadBedPatch(const TArray<float>& BCorner, const TArray<int32>& Tiles, int32 Tile);   // 그 타일들의 꼭짓점만 덮어씀 → 다음 Advance 맨 앞에 반영
```

- `UploadBedPatch` 는 다음 `Run` 맨 앞에 (도구 stamp 반영과 같은 자리) 꼭짓점 값을 덮어쓴다. 그런 다음 **도구 stamp 로 bed 가 바뀌었을 때 다시 계산하는 파생 값을 똑같이 다시 계산한다.** 정확한 목록은 `QueueStamp` → `Run` 의 stamp 패스를 따라가 정한다 (설계 §8). 업로드할 것이 없으면 패스를 추가하지 않는다 (끈 상태 바이트 동일).

- [ ] **Step 1: 실패하는 시험을 쓴다**
  - `GpuBedRoundTrip` — 작은 격자 (64×32, 마른 경사 바닥, `bMorph = false`) `Init` → `RequestBed` → `Advance` 몇 번 돌며 `PollBed` → `DownloadBed` (동기) 와 같은지.
  - `UploadPatch` — 타일 하나의 꼭짓점을 +0.1 m 로 바꿔 `UploadBedPatch` → `Advance(1/60)` 한 번 → `DownloadBed` 의 그 타일 == 올린 값, 다른 타일 == 이전 값.
  - `UploadDerived` — 같은 상황에서, 같은 변화를 `QueueBedStamp` 로 냈을 때 다시 계산되는 파생 버퍼 (Step 3 에서 찾은 목록) 가 업로드 경로에서도 갱신됐는지 (예: 칸 bed → `Download` 의 수면 w 가 마른 칸에서 새 bed 와 같음).
  - `UploadPeriodicRow` — periodic y 격자에서 줄 0 이 걸친 타일 업로드 → 줄 NY 도 같은 값.
- [ ] **Step 2: 빌드 · 실행 → FAIL**
- [ ] **Step 3: 구현한다** — `RbW` / `RequestW` / `PollW` 를 본떠 `RbBed` 를 만든다. 업로드는 `PendingStamps` 처럼 CPU 대기열에 두고 `Run` 이 처리한다.
- [ ] **Step 4: `-nettest` PASS · 끈 상태 바이트 비교 8 개 같음**
- [ ] **Step 5: 커밋** `mp-01 t2: FSandGridGpu RequestBed/PollBed · UploadBedPatch. 끈 상태 출력 바이트 동일`

---

### Task 3: `ApplyStamp` 를 정하기 · 적용하기로 나눈다

**Files:**
- Modify: `BeachSimulator/Source/BeachSimulator/Play/SandWaves.h` · `SandWaves.cpp:722-773`

**Interfaces:**
- Consumes: `FSandResolvedStamp` (Task 1)
- Produces:
```cpp
bool ResolveStamp(const FSandToolStamp& T, FSandResolvedStamp& Out);   // 손 재고로 부피를 정하고 HandM3 를 바꿈. 적용할 게 없으면 false
void ApplyResolved(const FSandResolvedStamp& S);                       // QueueBedStamp / QueueWaterStamp + DugM3 · PiledM3 · ToolWaterM3
```
- `ApplyStamp(T)` 는 `if (ResolveStamp(T, R)) ApplyResolved(R);` 가 된다. 입자 쌓기 (`Sand && bPileParticles`) 경로는 지금 코드 그대로 `ApplyStamp` 안에 남긴다 (mp 에선 쓰이지 않음).
- 계산 순서 · float 식은 지금과 같아야 한다 (`T.Strength * Hemi` 등을 옮기기만).

- [ ] **Step 1: 기준 빌드에서 게임 끈 상태 명령 (`-wavetooltest`) 로그의 "T6 도구" 줄을 저장한다**
- [ ] **Step 2: 나눈다**
- [ ] **Step 3: 같은 명령 → "T6 도구" 줄이 글자 단위로 같음**
- [ ] **Step 4: 커밋** `mp-01 t3: ApplyStamp → ResolveStamp + ApplyResolved (손 재고 / 적용 분리). 도구 시험 부피 같음`

---

### Task 4: 세션 + `-mploop` 측정 모드

**Files:**
- Create: `BeachSimulator/Source/BeachSimulator/Net/SandNetSession.h` · `.cpp`
- Modify: `SandWaves.h` (`TUniquePtr<class FSandNetSession> Net;`) · `SandWaves.cpp` — 연결 두 곳: ④ `OnWorldBeginPlay` 끝에서 생성, ② `Grid->Advance` 뒤 `Net->Tick(SimTime, Dt)`

**Interfaces:**
- Consumes: `FSandBedCodec`, `SandNetSplit`, `RequestBed/PollBed`
- Produces:
```cpp
enum class ESandNetMode : uint8 { Off, Loop, Host, Client };
class FSandNetSession
{
public:
	static TUniquePtr<FSandNetSession> CreateFromCommandLine(const TCHAR* Cmd, FSandGridGpu& Grid, float Dx, float Dy, bool bPeriodicY);   // 플래그 없으면 nullptr
	ESandNetMode Mode() const;
	void Tick(float SimTime, float Dt);              // 5 Hz 리드백 → Encode → (Loop: 크기만 셈 · Host: 보낼 조각 대기열)
	bool SubmitStamp(const FSandResolvedStamp& S);   // Task 5. Loop 모드는 false (로컬 적용만)
	float TimeScale() const;                         // Task 6. Host · Loop 는 1
};
```
- 송신 정책: 전 묶음의 조각이 대기열에 남아 있으면 이번 5 Hz 차례의 리드백을 건너뛴다 (Review Focus 2).
- `-mploop` 로그 (1 s 마다): `MP loop %.0fs: 타일 %d / %d · 압축 전 %d B · 후 %d B · %.1f KB/s (지난 1 s) · 최대 %.1f KB/s`.

- [ ] **Step 1: 플래그 없이 게임 끈 상태 명령 → Task 3 의 "T6 도구" 줄 · T5 프레임 평균이 잡음 범위 안**
- [ ] **Step 2: `-mploop -wavetooltest` 120 s → 로그에 MP loop 줄이 나옴. 도구 구간 (20–33 s) 에 바뀐 타일 수가 늘고 그 뒤 줄어듦**
- [ ] **Step 3: 900 s `-mploop` 두 번 (도구 없음 / `-wavetooltest`) → 평균 · 최대 KB/s 를 mp-01-plan §7 V6 과 m3-log 에 적는다**
- [ ] **Step 4: 커밋** `mp-01 t4: FSandNetSession · -mploop — bed Δ 평균 X KB/s · 최대 Y KB/s (900 s)` (숫자는 측정값)

---

### Task 5: 복제 액터 · 방장/클라이언트 · 명령 중계 · bed Δ 전송

**Files:**
- Create: `BeachSimulator/Source/BeachSimulator/Net/SandNetRelay.h` · `.cpp`
- Modify: `SandNetSession.*`, `SandWaves.cpp` — 연결 ① (`UpdateTools` 의 `ApplyStamp` 자리: Net 이 있으면 `ResolveStamp` → `ApplyResolved` (로컬 예측) → `Net->SubmitStamp`), 그리고 `OnWorldBeginPlay` 의 `-mp*` 강제 (`bPileParticles = false` · `-wavesand` 무시 · Client 는 `bMorph = bSus = false`)
- Modify: `BeachSimulator/Config/DefaultEngine.ini` — `[/Script/Engine.Player] ConfiguredInternetSpeed=200000 · ConfiguredLanSpeed=200000`, `[/Script/OnlineSubsystemUtils.IpNetDriver] MaxClientRate=200000 · MaxInternetClientRate=200000`

**실행 형식 (설계 5-1 을 이렇게 구체화):**
```
방장:      UnrealEditor.exe <uproject> /Engine/Maps/Templates/OpenWorld?listen -game -sandwaves -nest -mphost
클라이언트: UnrealEditor.exe <uproject> <ip> -game -sandwaves -nest -mpjoin
```
`-mpjoin=<ip>` 대신 IP 를 맵 URL 자리에 둔다. 기본 맵을 먼저 열고 격자를 만든 다음 다시 이동하는 일을 피하려는 것이다.

**Interfaces — Produces (`ASandNetRelay : AActor`, `bReplicates = true`, `bOnlyRelevantToOwner = true`, Owner = 그 클라이언트의 PlayerController):**
```cpp
UFUNCTION(Server, Reliable) void ServerStamps(const TArray<uint8>& Packed);                 // FSandNetStamp 여러 개
UFUNCTION(Server, Reliable) void ServerPing(uint32 Seq, double ClientWall);
UFUNCTION(Client, Reliable) void ClientHello(uint32 SceneHash, uint8 YourPlayer);
UFUNCTION(Client, Reliable) void ClientStamps(const TArray<uint8>& Packed);                 // 남의 명령 중계
UFUNCTION(Client, Reliable) void ClientBedChunk(uint32 MsgId, uint16 Idx, uint16 Count, uint32 AckSeq, const TArray<uint8>& Chunk);
UFUNCTION(Client, Reliable) void ClientPong(uint32 Seq, double ClientWall, float HostSim);
```
- 방장은 `FGameModeEvents::GameModePostLoginEvent` 를 **`-mphost` 일 때만** 등록한다. 원격 PlayerController 마다 relay 를 spawn 하고, `ClientHello` 와 전체 bed (`Encode(bAll)`) 를 보낸다. 로그아웃 (`GameModeLogoutEvent`) 이나 액터가 사라지면 목록에서 뺀다. GameMode 설정은 바꾸지 않는다.
- 클라이언트 relay 의 `BeginPlay` 에서 소유자가 로컬이면 세션에 등록한다.
- `SceneHash = FCrc::StrCrc32(*Sc.Info)` 에 NX · NY · Dx · Dy 를 섞는다. 다르면 클라이언트가 `UE_LOG Error` 를 남기고 연결을 끊는다.
- 클라이언트의 bed 적용: 받은 묶음을 `Decode` → 타일 중 아직 확인 안 된 자기 명령 (`Seq > AckSeq`) 아래 타일은 보류한다. 나머지는 `UploadBedPatch`. 확인이 오면 보류 타일도 올린다.

- [ ] **Step 1: `-nettest` 에 `RelayPackStamps` 를 더한다 — 명령 3 개를 `Packed` 로 묶고 풀면 같음 (액터 없이 묶는 함수만)**
- [ ] **Step 2: 구현한다 · 빌드 · `-nettest` PASS**
- [ ] **Step 3: 끈 상태 — 게임 "T6 도구" 줄 같음 · 커맨드릿 바이트 8 개 같음**
- [ ] **Step 4: 수동 V1–V4 (같은 PC 창 두 개).** V1 접속 로그 · 장면 지문 일치. V2 클라이언트 파기 · 물붓기가 방장 화면에 보임. V3 방장 파기가 클라이언트에 보임. V4 120 s 뒤 도구를 멈추고 5 s 기다렸다가 양쪽에서 진단 콘솔 명령 `sandnet.dumpbed` 실행 (Task 5 에서 추가, `Saved/SpikeRuns/mpbed_<host|client>.bin`) → 파이썬 한 줄 비교로 최대 차 ≤ 0.5 mm. 늦은 접속: 120 s 뒤 클라이언트 하나를 더 붙여 V4. 클라이언트 창을 닫아도 방장이 계속 돎.
- [ ] **Step 5: 커밋** `mp-01 t5: ASandNetRelay — listen server 접속 · 명령 중계 · bed Δ 조각 전송 · 깜빡임 막기. V1–V4 결과`

---

### Task 6: 시간 보정

**Files:**
- Modify: `SandNetSession.*`, `SandNetRelay.cpp` (ping/pong 1 s), `SandWaves.cpp` 연결 ③ — `Dt` 줄 (지금 1252 행 근처) 바로 뒤 `if (Net) { Dt *= Net->TimeScale(); }`
- Consumes: `FSandNetClock` (Task 1), `ServerPing` / `ClientPong` (Task 5)

- [ ] **Step 1: 클라이언트 로그 (1 s 마다) `MP clock: e %+.3f s · RTT %.1f ms · scale %.4f`**
- [ ] **Step 2: 같은 PC 창 두 개 · 120 s → e 를 기록만 (V5 는 PC 두 대에서 판정)**
- [ ] **Step 3: 끈 상태 확인 (T6 도구 줄 · 바이트 8 개)**
- [ ] **Step 4: 커밋** `mp-01 t6: sim 시간 보정 (±2 %, RTT 보정 ping)`

---

### Task 7: 마무리 기록

- [ ] mp-01-plan.md 에 **§9 결과**를 추가한다 (V1–V6 결과 · 측정 숫자 · 남은 일: 입자 동기화 N1, Steam/EOS N2, V5 두 대 판정).
- [ ] `SandWaves.cpp` 에서 `Net` 이 나오는 곳이 설계 §5 의 연결 지점 (①–④ + `-mp*` 강제 한 곳) 뿐인지 grep 으로 확인하고 결과에 적는다.
- [ ] 커밋 `mp-01 결과: …`
