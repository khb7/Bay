# ui-02 해변 저장 · 목록 · 되돌리기 — 구현 계획

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** 해변을 여러 개 저장하고 목록에서 골라 그대로 이어서 플레이하며, 혼자일 때 도구 사용을 10 단계까지 되돌린다. 멀티에서는 방장만 저장하고 자동 저장한다.

**Architecture:** `FSandGridGpu` 에 **상태 묶음** (진짜 상태 버퍼 목록 + 렌더 스레드 스칼라) 을 GPU 슬롯에 복사 · 복원하는 기능을 넣고, 같은 목록을 비동기로 내려받아 바이트 덩어리로 / 올려서 복원한다. `USandWavesSubsystem` 은 두 격자 + CPU 상태 (시계 · 손 · 통계 · 카메라 · 물가) 를 묶은 `FBayBeachState` 를 만들고, 파일 (`.bay`) 은 `UI/` 의 저장 모듈이 쓴다. 되돌리기는 GPU 슬롯 10 칸 고리. UI 는 `IBaySimSource` 에 추가한 저장 · 불러오기 · 되돌리기 호출만 안다.

**Tech Stack:** UE 5.8 C++ · RDG (`AddCopyBufferPass`, `FRHIGPUBufferReadback`) · CommonUI (C++ 위젯) · `FArchive` / `FFileHelper` · `IImageWrapper` (PNG 썸네일).

**Spec:** [ui-02-design.md](ui-02-design.md) (상위: [ui-01-design.md](ui-01-design.md) §5.4–5.6). 근거: [ui-references.md](../research/ui-references.md) §8.

## Global Constraints

- 작업은 git worktree `ui-02` (기준 = master 끝) 에서 한다. **master 에서 다른 세션 (M5) 이 `SandWaves.cpp` · `SandGridGpu.cpp` · `SandGrid.usf` 를 계속 고친다** — 이 계획이 고치는 곳은 새 함수 · 새 파일 위주로, 기존 함수 본문 변경은 최소 (호출 한 줄 추가 수준). 끝나고 master 병합 때 충돌을 푼다.
- **측정 경로 불변**: 커맨드릿 측정 출력 8 개 바이트 동일, `-wavetooltest` "T6 도구" 줄 글자 동일 (지금 기준 `파냄 22.6 L · 쌓음 8.4 L · 손 14.2 L · 부은 물 24.1 L`), `-tidetest` 결과 같음. 저장 · 되돌리기는 UI 가 뜨는 실행에서만 켜진다 (`BayShouldShowUI`).
- **정확 재개의 정의**: 같은 빌드에서, 고정 Δt (`bFixed`) 로 돈 격자를 시각 T 에 상태 묶음으로 떠서 → (다른 일을 한 뒤 / 새 격자에) 복원 → N 초 진행한 결과가, 뜨지 않고 그대로 N 초 진행한 결과와 **바이트 동일** (`Download` · `DownloadBed` · `DownloadGround` · `DownloadTime` 전부). 게임 실행은 벽시계 Δt · 비동기 K 라 재생 결정적이지 않으므로 이 정의는 커맨드릿에서만 판정한다.
- 상태 묶음에 넣는 GPU 버퍼 (조사 결과, `SandGridGpu.cpp` FState): `U0 · BCorner · SedDel · SCorner · Occ · Gw · Brk(현재) · Tke(현재) · Foam(현재) · WPrev · Wet · SusC(현재, -sus 때) · SedVPrev · SedAcc · FsPrev · FsT · NestA · NestB · Time · ReturnAcc · ReturnTot · Load · SortCnt · SusE · SedQ` + 렌더 스칼라 `bNestPrimed · bSedIntPrev · GwZaq`. **넣지 않음**: 스크래치 (`U1 · Level · FX · FY · Drain · AMax · Col* · Dst · UV* · Disp · Nu · GwQ · SedDB · Inc`) · 진단 (`SedDiag* · BrkDiag`) · Init 상수 (`SedB0 · Waves · IncTab · StructPos`). `BSort` (N × 64 float — 칸당 256 B, 묶음의 대부분) 는 **Task 1 에서 판정**: 복원 후 `BCorner` 에서 다시 만들 수 있고 그 결과가 바이트 동일이면 빼고, 아니면 넣는다.
- CPU 상태 (`FSandGridGpu`): `Params.SeaLevel · BoundaryDepth · FricX · GwFixL/R` · `TideBaseSea/Depth` · `LastAMax`. `PendingStamps` · `PendingBedPatch` · `PendingSetTime` 은 뜨기 전에 비어 있어야 한다 (뜨기는 `Run` 직후에만).
- 입자 (`-wavesand`) 는 기본 해변에 없다 → 이번 범위 밖. 입자가 켜진 실행에서는 저장 · 되돌리기를 비활성 (HUD 힌트 "입자 모드는 저장 안 됨").
- 멀티: 손님 (`FSandNetSession::Mode()==Client`) 은 저장 · 불러오기 · 되돌리기 비활성. 방장은 손님이 1 명 이상이면 되돌리기 비활성 + 손님 들어올 때 고리 비움 (설계 §3.2).
- 저장 파일: `FPaths::ProjectSavedDir()/SaveGames/Beaches/<id>.bay` (+ 직전 `<id>.bay.bak`). 쓰기 = `<id>.bay.tmp` 에 쓰고 → 기존을 `.bak` 으로 → `.tmp` 를 `.bay` 로 (이동). 파일 머리: 매직 `"BAYS"` · 포맷 버전 `1` · 빌드 지문 (격자 크기 · 실행 인자 문자열) · 이름 · 마지막 플레이 UTC · 시뮬 시각 · 썸네일 PNG (256×160) — 목록은 머리만 읽는다.
- 화면 문자열은 `LOCTEXT` (네임스페이스 `"Bay"`), 한국어. 위젯은 전부 C++. 없는 기능은 보이되 비활성.
- 커밋 메시지는 한국어, 형식 `ui-02 tN: …`.

**공통 명령** — ui-01-impl.md 와 같음 (빌드 · `-uitest` · `-uiscript` · 바이트 비교 · 도구 시험). 추가:

```
상태 묶음 시험:  UnrealEditor-Cmd.exe <uproject> -run=SpikeSweep -savetest -AllowCommandletRendering -log=savetest.log -unattended -nopause -nosplash
멀티 시험:      UnrealEditor-Cmd.exe <uproject> -run=SpikeSweep -nettest -AllowCommandletRendering ...
```

`-savetest` 는 항목마다 `SAVETEST <이름> PASS|FAIL <이유>`, 하나라도 FAIL 이면 1.

## Review Focus

1. **저장 도중 꺼짐 · 깨진 파일**: `.tmp` 만 남거나 `.bay` 가 잘려 있으면 목록은 그 해변을 `.bak` 으로 보여주고, 둘 다 깨졌으면 "열 수 없음" 으로 표시 (크래시 · 빈 목록 금지) → Task 4 `SaveFileTruncated` · `SaveFileFallbackBak`.
2. **다른 빌드 · 다른 격자 크기의 저장**: 지문이 다르면 불러오기 비활성 + "이 버전에서 열 수 없음" (엉뚱한 크기로 올리다 GPU 크래시 금지) → Task 4 `SaveFingerprintMismatch`.
3. **도구를 누른 채 되돌리기 · 저장**: 누르는 도중 Ctrl+Z 는 무시 (스냅숏은 누르기 시작 때 하나), 누르는 도중 자동 저장 시각이 오면 떼고 나서 → Task 3 `UndoWhileHeld` · Task 5 `AutosaveDefersWhileHeld`.
4. **일시정지 중 저장 · 되돌리기 뒤 재개**: 메뉴에서 저장해도 시각이 흐르지 않고, 되돌린 뒤 첫 프레임에 파도 경계 · 바깥 격자 · 조석 시계가 같은 시각 → Task 2 `RestoreClockConsistent`.
5. **손님 접속 중 되돌리기**: 비활성 · 힌트 표시, 손님 나간 뒤 다시 켜짐, 들어오기 전 시점으로는 못 돌아감 → Task 3 `UndoDisabledWithClient` (`-nettest` 에 단위 시험).

---

### Task 1: 격자 상태 묶음 — GPU 슬롯 복사 · 복원 · 내려받기 · 올리기

**Files:**
- Modify: `Source/SandGpu/Public/SandGridGpu.h` — 공개 API 추가
- Modify: `Source/SandGpu/Private/SandGridGpu.cpp` — 새 함수 (기존 `Run` 본문은 손대지 않음; 큐 순서만 `Run` 과 같은 경로 사용)
- Create: `Source/BeachSimulator/Grid/SandSaveTest.cpp` — `-savetest`
- Modify: `Source/BeachSimulator/Spike/SpikeSweepCommandlet.cpp` — `-savetest` 분기 (`-nettest` 옆)

**Interfaces — Produces:**
- `struct FSandGridSnapshotInfo { int32 NumBuffers; int64 Bytes; }`
- `int32 FSandGridGpu::AllocSnapshotSlots(int32 Count)` → 실제 잡은 칸 수 (VRAM 부족 시 적게). `void FreeSnapshotSlots()`
- `void FSandGridGpu::CaptureSlot(int32 Slot)` / `void RestoreSlot(int32 Slot)` — 렌더 스레드 큐에 GPU→GPU 복사. 같은 프레임 `Run` 뒤에 실행 (async 경로면 `GSandJobs` 에, 아니면 `Run` 과 같은 순서로).
- `void FSandGridGpu::RequestState()` / `bool PollState(TArray<uint8>& Out)` — 상태 묶음 비동기 내려받기 (여러 프레임 걸려도 됨, 게임 스레드 블록 금지). 내용 = 버퍼 순서표 + 각 버퍼 바이트 + 렌더 스칼라 + CPU 상태.
- `bool FSandGridGpu::UploadState(const TArray<uint8>& In, FString& OutErr)` — 크기 · 버퍼 수 검사 후 올림. 다음 `Run` 부터 그 상태.
- `FSandGridSnapshotInfo FSandGridGpu::SnapshotInfo() const`

- [ ] **Step 1: 실패하는 시험** — `SandSaveTest.cpp` 에 (`-gridwaves -nest` 기본 장면과 같은 Init 을 `BuildWaveScene` 로, `bFixed` Δt):
  - `SlotRoundTrip`: 10 s 진행 → `CaptureSlot(0)` → 5 s 진행 (결과 A = Download/Bed/Ground/Time 바이트) → `RestoreSlot(0)` → 5 s 진행 (B) → A == B.
  - `SlotRoundTripWithStamp`: 위와 같되 캡처 뒤 첫 5 s 동안 삽 스탬프 3 개 (복원 후 B 는 스탬프 없음) → B == 스탬프 없이 돈 별도 실행 C.
  - `FileRoundTrip`: 10 s 진행 → `RequestState/PollState` → 새 `FSandGridGpu` 를 같은 Init 으로 만들고 `UploadState` → 둘 다 5 s → 바이트 동일. 바깥 격자 (nest) 포함 두 격자 모두.
  - `UploadRejectsWrongSize`: NX 가 다른 격자 덩어리를 올리면 false + 이유, GPU 상태 불변.
  - `SnapshotBytes`: 안쪽 · 바깥 한 칸 바이트를 로그에 (VRAM 판단용).
- [ ] **Step 2: 빌드 · `-savetest` → FAIL (링크 오류)**
- [ ] **Step 3: 구현.** 버퍼 목록은 Global Constraints 표 그대로 한곳 (`static` 표: 이름 · FState 멤버 포인터 · 조건) 에 두고 캡처 · 복원 · 내려받기 · 올리기가 같은 표를 돈다. 핑퐁 (`Brk/Tke/Foam/SusC`) 은 그 순간의 "현재" 쪽을 복사. `BSort` 판정: 빼고 복원 뒤 다시 만드는 경로로 `FileRoundTrip` 이 바이트 동일이면 빼고, 아니면 표에 넣는다 — 결과를 m5 가 아니라 `ui-02-log.md` 에 기록.
- [ ] **Step 4: `-savetest` 전부 PASS · 바이트 비교 8 개 같음 · `-tidetest` 같음**
- [ ] **Step 5: 커밋** `ui-02 t1: 격자 상태 묶음 (슬롯 복사 · 복원 · 비동기 내려받기 · 올리기) · -savetest. 한 칸 안쪽 <MB> · 바깥 <MB>`

### Task 2: 해변 상태 `FBayBeachState` — 두 격자 + CPU 상태, 시뮬 원천에 연결

**Files:**
- Create: `Source/BeachSimulator/UI/BayBeachState.h/.cpp` — 묶음 구조체 · 직렬화 (`FArchive <<`)
- Modify: `Source/BeachSimulator/UI/BaySimSource.h` — 인터페이스 추가
- Modify: `Source/BeachSimulator/Play/SandWaves.h/.cpp` — 구현 (새 함수; `Tick` 에는 "대기 중인 캡처 · 복원 처리" 한 줄)
- Modify: `Source/BeachSimulator/Play/EnvironmentClock.h` — 시계 상태 읽기/쓰기
- Modify: `Source/BeachSimulator/Grid/SandSaveTest.cpp`

**Interfaces:**
- Consumes: Task 1 API.
- Produces:
  - `struct FBayBeachState { uint32 Version=1; FString Args; int32 NX, NY, OuterNX, OuterNY; double EnvSimTime, EnvRealTime; float HandM3, BrushR, ToolWaterM3, DugM3, PiledM3; FVector CamPos; float Yaw, Pitch; TArray<float> SwashLastDry; TArray<uint8> Inner, Outer; }` + `FArchive& operator<<`.
  - `IBaySimSource` 추가: `bool CanSave(FText& WhyNot) const` · `void BeginCaptureState(TFunction<void(TSharedPtr<FBayBeachState>)> Done)` (비동기, 다 모이면 게임 스레드에서 Done) · `bool ApplyState(const FBayBeachState&, FText& Err)` · `bool CanUndo(FText& WhyNot) const` · `void Undo()` · `void Redo()` · `int32 UndoDepth() const` · `int32 RedoDepth() const` (Task 3 이 채움; 이 Task 는 저장 쪽만).
- `ApplyState` 는 `Args` 가 현재 실행 인자와 다르거나 격자 크기가 다르면 false.

- [ ] **Step 1: 실패하는 시험** — `-savetest`:
  - `BeachStateArchive`: 채운 `FBayBeachState` → `FMemoryWriter` → `FMemoryReader` → 모든 필드 같음.
  - `RestoreClockConsistent`: 조석 켬 (`-tide`) 장면에서 T=600 s 캡처 → 1200 s 까지 진행 → 적용 → 환경 시계 · 안쪽 Time[2] · 바깥 Time[2] · `SeaLevel` 이 모두 600 s 값.
- [ ] **Step 2: FAIL 확인**
- [ ] **Step 3: 구현** — `SandWaves` 에 `BeginCaptureState` (두 격자 `RequestState` → 매 Tick `PollState` → 둘 다 오면 CPU 필드 채워 Done) · `ApplyState` (두 격자 `UploadState` + CPU 필드 + 시계 + `SetTide`). 일시정지 중에도 동작.
- [ ] **Step 4: PASS · 바이트 비교 · 도구 시험 같음**
- [ ] **Step 5: 커밋** `ui-02 t2: FBayBeachState (두 격자 + 시계 · 손 · 통계 · 카메라 · 물가) · IBaySimSource 저장 · 적용`

### Task 3: 되돌리기 10 단계 (혼자일 때만)

**Files:**
- Modify: `Source/BeachSimulator/Play/SandWaves.h/.cpp` — 고리 관리 (도구 누르기 시작 지점에 캡처 호출 한 줄)
- Modify: `Source/BeachSimulator/UI/BayInput.h/.cpp` — `IA_Undo` · `IA_Redo` (Game 컨텍스트: Ctrl+Z · Ctrl+Y; 패드: 십자 아래 = 되돌리기, 다시하기는 패드 없음 — 빌더가 더 나은 배치를 찾으면 바꾸고 ui-02-log 에 이유), 글리프 · 재지정 행 · 힌트 표
- Modify: `Source/BeachSimulator/UI/BayPlayerController.cpp` — 액션 읽기
- Modify: `Source/BeachSimulator/UI/BayHud.cpp` — 되돌리기 비활성 이유 힌트 · "되돌림 n/10" 잠깐 표시
- Modify: `Source/BeachSimulator/Net/SandNetSession.h/.cpp` — `int32 NumClients() const` · `FSimpleMulticastDelegate OnClientJoined`
- Modify: `UI/BayUITest.cpp` (`KeyMap` · `GlyphTable` · `RemapNames`), `UI/BayUIScript.cpp`, `Net/SandNetTest.cpp`

**Interfaces:**
- Consumes: Task 1 `AllocSnapshotSlots/CaptureSlot/RestoreSlot`, Task 2 `IBaySimSource` 되돌리기 함수 자리.
- 고리: 칸 수 = `AllocSnapshotSlots(10)` 결과 (두 격자 같은 수). 도구 누르기 시작 프레임에 캡처 (CPU 필드는 고리와 같은 인덱스의 CPU 배열에). 되돌리기 = 현재를 다시하기 칸으로 보내고 이전 칸 복원. 새 도구 사용이 다시하기 칸을 비움.
- 비활성 조건: 손님 · `NumClients()>0` · 입자 모드 · 도구 누르는 중 · 고리 비었음.

- [ ] **Step 1: 실패하는 시험**
  - `-uiscript=undo` (`-sandwaves -nest`): 삽 3 번 (각각 누르고 뗌) → `DugM3` 3 단계 기록 → Ctrl+Z 3 번 → `DugM3` == 0 · `HandM3` == 처음 · 시뮬 시각 == 첫 삽 직전 → Ctrl+Y 1 번 → `DugM3` == 첫 삽 뒤 값 → `UndoRestores` · `RedoRestores`. 11 번 삽 → Ctrl+Z 11 번 중 10 번만 적용 → `UndoRingTen`. 누르는 중 Ctrl+Z → 무시 → `UndoWhileHeld`.
  - `-nettest` `UndoDisabledWithClient`: 가짜 세션 손님 1 → `CanUndo` false + 이유, 고리 비움; 손님 0 → 새 캡처부터 true.
  - `-uitest` `KeyMap` · `GlyphTable` · `RemapNames` 에 Undo/Redo 행.
  - VRAM: 고리 할당 전후 `RHIGetGPUMemoryStats` (또는 칸 바이트 × 칸 수) 를 로그에.
- [ ] **Step 2–4:** FAIL → 구현 → PASS + 바이트 비교 · 도구 시험 같음
- [ ] **Step 5: 커밋** `ui-02 t3: 되돌리기 · 다시하기 10 단계 (GPU 고리, 혼자일 때만) · Ctrl+Z/Y · VRAM <MB>`

### Task 4: 저장 파일 · 해변 목록 · 새 해변 화면 · 불러오기

**Files:**
- Create: `Source/BeachSimulator/UI/BaySaveFiles.h/.cpp` — 파일 쓰기 (tmp → bak → 이동) · 머리 읽기 · 목록 · 삭제 · 썸네일 PNG
- Create: `Source/BeachSimulator/UI/BayBeachList.h/.cpp` — 해변 목록 화면 (썸네일 · 이름 · 마지막 플레이 · [새 해변] · [삭제] → 확인창)
- Create: `Source/BeachSimulator/UI/BayNewBeach.h/.cpp` — 이름 입력 (기본 "해변 N") · 지역 프리셋 (비활성) · 시작 조건 (비활성) · [시작]
- Modify: `UI/BaySession.h/.cpp` — `PendingLoadId` · `PendingName` · `StartNewBeach(Name)` · `LoadBeach(Id)` · `CurrentBeachId`
- Modify: `UI/BayTitleScreen.cpp` — [이어하기] 켬 (저장이 하나 이상일 때) → 목록, [새 해변] → 새 해변 화면
- Modify: `UI/BayPauseMenu.cpp` — [저장] 켬 (`CanSave`), 타이틀로 확인창 3 갈래 (저장하고 나가기 / 저장 안 하고 / 취소) — `BayConfirm` 에 세 번째 버튼 지원 추가
- Modify: `Play/SandWaves.cpp` — 시작 시 `PendingLoadId` 가 있으면 파일의 `Args` 로 장면을 만들고 첫 `Tick` 전에 `ApplyState`
- Modify: `UI/BayHud.cpp` — 저장 중 모서리 표시

**Interfaces:**
- `struct FBaySaveHeader { FString Id, Name; FDateTime LastPlayedUtc; double SimTime; FString Fingerprint; TArray<uint8> ThumbPng; bool bFromBak; bool bBroken; }`
- `namespace BaySaveFiles { TArray<FBaySaveHeader> List(); bool Write(const FString& Id, const FBaySaveHeader&, const FBayBeachState&, FString& Err); bool Read(const FString& Id, FBaySaveHeader&, FBayBeachState&, FString& Err); bool Delete(const FString& Id); FString CurrentFingerprint(const FBayBeachState&); FString Dir(); }`
- 썸네일: 저장 시점 화면을 256×160 PNG 로 (방법은 빌더 — 화면 캡처 콜백 또는 뷰포트 ReadPixels, 프레임 끊김 없게).

- [ ] **Step 1: 실패하는 시험**
  - `-uitest`: `SaveFileRoundTrip` (임시 폴더에 Write → Read → 머리 · 묶음 같음), `SaveFileTruncated` (파일 절반 자름 → List 가 `.bak` 으로 `bFromBak`, `.bak` 도 없으면 `bBroken`), `SaveFileFallbackBak`, `SaveFingerprintMismatch` (지문 다름 → 목록에서 불러오기 비활성 이유), `SaveWriteAtomic` (쓰기 중 실패 흉내 → 기존 `.bay` 그대로).
  - `-uiscript=save` (`-sandwaves -nest`): 삽 2 번 → 일시정지 → 저장 → 타이틀로 (저장 안 하고) → 이어하기 → 목록에 1 개 · 썸네일 있음 → 고름 → `DugM3` · 시뮬 시각 · 손 재고가 저장 때와 같음 → `SaveLoadResumes`; 스크린샷 `beach_list.png` · `new_beach.png`.
  - `-uiscript=title` 갱신: 저장 0 개면 [이어하기] 비활성, 1 개면 켜짐.
- [ ] **Step 2–4:** FAIL → 구현 → PASS + 바이트 비교 · 도구 시험 같음
- [ ] **Step 5: 커밋** `ui-02 t4: 저장 파일 (tmp → bak → 이동) · 해변 목록 · 새 해변 화면 · 이어하기 · 일시정지 저장`

### Task 5: 자동 저장 · 손님 퇴장 저장 · 설정

**Files:**
- Modify: `UI/BayGameUserSettings.h/.cpp` — `bAutosave` (true) · `AutosaveMinutes` (10, 범위 2–60)
- Modify: `UI/BaySettingsScreen.cpp` — 자동 저장 켬 · 간격 행
- Modify: `UI/BayUISubsystem.cpp` (또는 새 `UI/BayAutosave.h/.cpp`) — 타이머 (시뮬이 아니라 실제 플레이 시간 기준, 일시정지 중 멈춤) · 손님 퇴장 이벤트 (`OnLogout` → 델리게이트) · 도구 누르는 중이면 뗀 뒤로 미룸
- Modify: `Net/SandNetSession.h/.cpp` — `FSimpleMulticastDelegate OnClientLeft`
- Console: `Bay.AutosaveSeconds` (시험용, 0 = 설정값 사용)

- [ ] **Step 1: 실패하는 시험**
  - `-uiscript=autosave` (`-ExecCmds="Bay.AutosaveSeconds 5"`): 7 s 안에 파일 생김 → `AutosaveWrites`; 도구 누른 채 5 s 넘김 → 뗄 때까지 안 씀 → `AutosaveDefersWhileHeld`; 저장하는 동안 프레임 최대 시간 (벽 ms) 이 저장 없는 구간 최대 + 5 ms 이하 → `AutosaveNoHitch`.
  - `-uiscript=persist` 갱신: 자동 저장 설정이 재시작 뒤에도 읽힘 (ui-01a 이월 **M2** — 키 재지정도 같은 방식으로 2 회차 확인).
  - `-nettest` `ClientLeaveSaves`: 가짜 손님 퇴장 → 저장 요청 1 회.
- [ ] **Step 2–4:** FAIL → 구현 → PASS
- [ ] **Step 5: 커밋** `ui-02 t5: 자동 저장 (10 분 · 손님 퇴장 · 누르는 중 미룸) · 설정 · persist M2`

### Task 6: 정리 · 기록

**Files:**
- Modify: `UI/BaySimSource.h` 사용처 — `IBaySimSource` 날 포인터를 `TWeakInterfacePtr` 로 (ui-01a 이월 **M6** — 저장 콜백이 월드 수명 밖으로 나가므로)
- Create: `Docs/design/ui-02-log.md` — 시험 결과 · 한 칸 크기 · VRAM · BSort 판정 · 미결
- Modify: `README.md` — 조작표 (Ctrl+Z/Y, 패드), 저장 위치

- [ ] **Step 1:** 모든 `-uiscript` (ui-01a 것 + `undo` · `save` · `autosave`) · `-uitest` · `-savetest` · `-nettest` 전부 PASS
- [ ] **Step 2:** 바이트 비교 8 개 · 도구 시험 · `-tidetest` 같음, `-sandplay` 손 실행에 UI 없음
- [ ] **Step 3:** 스크린샷 (목록 · 새 해변 · 저장 표시) 을 사용자에게
- [ ] **Step 4: 커밋** `ui-02 t6: M6 약한 포인터 · 기록 · README. 전체 시험 PASS`
