# solid-01 — SOLID 점검 (2026-12-12)

대상: 게임 코드 (`Play` · `UI` · `Net` · `Mesh` · `Grid` · `SandGpu`). `Spike` (실험) · `*Test.cpp` · `BayUIScript.cpp` (시험 스크립트) 는 뺌.

## 찾은 것

| # | 원칙 | 위치 | 내용 | 이번 처리 |
|---|---|---|---|---|
| 1 | SRP | `Play/SandWaves.cpp` (2274 줄) | 한 파일에 ① 장면 만들기 (스펙트럼 · 해변 단면 · 경계) ② 게임 서브시스템 ③ 화면 없는 측정 (dam-break · 조석 · 파도 측정, 약 520 줄) | ① → `WaveScene.{h,cpp}`, ③ → `WaveMeasure.cpp`. SandWaves.cpp 1417 줄 |
| 2 | DIP | `UI/BaySaveFiles.cpp` · `Grid/SandSaveTest.cpp` → `Play/SandWaves.h` | `BuildWaveScene` 하나 쓰려고 게임 서브시스템 헤더 (UCLASS · 넷 · UI 헤더 묶음) 를 끌어옴 | `WaveScene.h` 만 포함 (CoreMinimal + SandGridGpu.h) |
| 3 | SRP · 중복 | `USandWavesSubsystem::UpdateCamera` · `USandPlaySubsystem::UpdateCamera` | 같은 자유 카메라 코드 두 벌 (속도만 다름) | `Play/FreeCamera.{h,cpp}` `FFreeCamera` 로 합침. 속도는 값 (Waves 200/600 · Play 100/300) |
| 4 | SRP | `USandWavesSubsystem` (멤버 약 100 개) | 격자 · 도구 (삽 · 손 재고) · 입자 모래 · 되돌리기 · 저장/불러오기 뜨기 · 넷 · 진단 (거품 · A/B cvar · wake · 세굴) · 자동 스크린샷이 한 클래스 | 1 단계 (진단) · 2 단계 (도구) · 3 단계 (되돌리기) · 4 단계 (상태 · ISP) 함 — 아래 |
| 5 | ISP | `UI/BaySimSource.h` `IBaySimSource` | HUD (GetHudData) · 멈춤 · 저장 · 되돌리기 · 도구 누름이 한 인터페이스. 쓰는 쪽은 각자 일부만 (HUD · 세션 · 컨트롤러) | **안 함** — 구현체가 하나라 이득이 작음. 4 를 할 때 같이 |

괜찮은 것: `IBaySimSource` 는 소비자 (UI) 쪽에 있고 `TWeakInterfacePtr` 로 등록 — 의존 방향은 맞음 (DIP). `FBayUndoRing` · `FBayAutosaveClock` · `BayBeachState` 자유 함수는 이미 판단과 실행이 갈려 있음.

## 검증

- 빌드: 성공 (경고 1 개 `SandGridTest.cpp:779` C4305 — 기존, 손 안 댐)
- 바이트 비교: 기준 (HEAD `40e07c6` 바이너리) · 새 빌드로 같은 측정
  `-run=SpikeSweep -gridwaves -nest -outly=340 -outdy=1 -morph -sus -wavesecs=60` + `-dambreak` → `Saved/MeshRuns` 출력 9 개 모두 같음
- `-uitest`: 26 PASS · 0 FAIL
- `-uiscript=` (새 빌드, 키 되돌린 뒤): persist 5/5 · state 8/8 · undo 7/7 · hud 8/8 · save 13/13 · device 3/3 · tools 4/4

## 곁에서 찾은 것 — 주 동작이 G 로 남음 (ui-03 미결의 원인)

`-uiscript=pause` 의 8 번 단계는 다음 실행 `-uiscript=persist` 가 저장 유지를 보도록 **주 동작을 G 로 바꿔 둔 채** 끝나고, `persist` 가 기본값으로 되돌린다.
ui-03 때 `pause` 만 돌리고 `persist` 를 안 돌려 `Saved/SaveGames/EnhancedInputUserSettings.sav` 에 G 가 남았다 →
주입한 좌클릭이 주 동작이 아님 (ui-03 미결 "device · tools 클릭 주입 안 먹음", 이번 undo 1/7 · save 11/13 · hud HudToolHint 'G 붓기'). HEAD 빌드에서도 같은 실패라 이번 변경과 무관.
`persist` 를 돌려 기본값으로 되돌림 → 위 시험 모두 통과 (ui-03 미결 해소). 앞으로 `pause` 를 돌리면 바로 `persist` 를 이어 돌릴 것.

## 후속 (4 · 5)

`USandWavesSubsystem` 을 나눌 순서 (결합 적은 것부터):
1. 진단 (거품 · A/B cvar · wake · 세굴 · 프레임 통계 · 자동 스크린샷) → `FWaveDiagnostics`
2. 도구 (삽 · 손 재고 · 스탬프 정하기/적용) → `FSandToolController`
3. 되돌리기 (`InitUndo` … `TickUndo`) · 상태 뜨기 (`TickStateJobs`) → 각자 클래스
4. 그때 `IBaySimSource` 를 HUD · 저장 · 되돌리기 셋으로
각 단계마다 위 바이트 비교 + uiscript 로 확인.

## 후속 1 단계 — 진단 분리 (2026-12-15)

`Play/WaveDiagnostics.{h,cpp}` `FWaveDiagnostics`: 자동 스크린샷 실행 (`-sandwavesshot` · `-sandwavesend`) · 거품 (`-foamdiag`) · A/B cvar (`-abcvar`) · 프레임 시간 · `-t6profile`.
서브시스템은 `Diag.Init(Cmd)` · Tick 앞 `BeginFrame` · Tick 끝 `EndFrame` (격자 · 도구 누계를 값으로 넘김) · `IsAutoRun()` 만 쓴다. 멤버 약 20 개가 빠짐.
입자 모래 안쪽 진단 (wake · 세굴 · 메시 통계) 은 입자 코드와 엉켜 있어 도구 · 모래 분리 때 같이.

곁: `LogSandWaves` 를 파일마다 `DEFINE_LOG_CATEGORY_STATIC` 으로 두면 unity 빌드가 두 파일을 묶을 때 겹친다 (C2011) → `Play/SandWavesLog.h` (EXTERN) · 정의는 SandWaves.cpp 한 곳.

검증
- 커맨드릿 측정 9 개: 앞 커밋 (`60609db`) 출력과 바이트 같음
- `-game` 자동 실행 (`-sandwavesshot -sandwavesend=65 -foamdiag -abcvar=r.SandWaves.ShadowMask -abv0=13 -abv1=12`): 스크린샷 4 장 · `_foam.csv` · `_foamrow(o).bin` · T5 · T6 · A/B 로그 모두 나옴, 거품 파일 크기 기준과 같음.
  **이 경로는 바이트 비교 불가** — 같은 바이너리로 두 번 돌려도 50 s 부터 물 부피가 0.2 % 쯤 다름 (화면 실행은 결정적이지 않음)
- `-uitest` 26/0 · uiscript state 8/8 · undo 7/7 · hud 8/8 · save 13/13


## 후속 2 단계 — 도구 분리 (2026-12-15)

`Play/SandToolController.{h,cpp}`:
- `FSandToolController` — 입력 → 스탬프 (입력 묶음 · 날 키 · `-wavetooltest`), 브러시 반지름, 삽질, 손 재고로 부피 정하기 (`ResolveStamp`), 격자에 넣기 (`ApplyResolved` — 넷 명령도), 커서 · 삽날 그리기, 디버그 글자.
- `FSandToolLedger` — 손 재고 · 용량 · 파냄 · 쌓음 · 부은 물. 저장 · 되돌리기 · HUD 가 이것만 읽고 씀.
- `ISandToolHost` (DIP) — 도구가 바깥에 바라는 것만: 스탬프 넣기 전 고리 (입자 쌓기 높이 비움 → 되돌리기 칸 뜨기 → 쌓인 넷 명령), 입자 쌓기, 넷 여부 · 중계, 디버그 글자 여부. `USandWavesSubsystem` 이 구현.
  혼자일 때 입자 쌓기를 `ResolveStamp` 보다 먼저 묻는다 (Resolve 가 손 재고를 바꿈) — 예전 `ApplyStamp` 순서 그대로.
- 서브시스템에서 도구 멤버 11 개 · 함수 6 개가 빠짐. `Deinitialize` 는 격자를 지우기 전에 도구 바인드를 비움 (끊긴 포인터 안 들게).

검증
- `-wavetooltest` (파기 → 쌓기 → 물, 자동): 기준 (HEAD 바이너리) 과 T6 누계 같음 — 격자 22.6 / 8.4 / 14.2 / 24.1 L, `-wavesand` 입자 쌓기 26.4 / 26.3 / 0.1 / 24.1 L
- 커맨드릿 측정 8 개 바이트 같음 · `-nettest` 23/0 · `-uitest` 26/0
- uiscript tools 4/4 · device 3/3 · undo 7/7 · save 13/13 · hud 8/8 · state 8/8 · title 10/10 · hostsave (`-mphost`) 10/10

곁: 실행마다 뜨던 D3D12 ensure (`Query->SyncPoint`, `SandGridGpu.cpp` readback) — 크래시 리포트 폴더 (`Saved/Crashes`) 가 실행마다 하나씩 쌓였다 (12-06 부터 77 개).
비동기 경로 (`bAsync`) 는 타임스탬프 쿼리를 기록하지 않는데 readback 이 그 쿼리 결과를 읽었음. 칸마다 `RbTsUsed` (기록했나) 를 들고 기록한 칸만 읽음.
비동기 경로의 "격자 GPU" 는 예전에도 0.00 ms 였으므로 보이는 값은 같음. 고친 뒤: 게임 · uiscript · 커맨드릿 ensure 0, 새 크래시 폴더 0, 측정 8 개 바이트 같음, T6 누계 같음.


## 후속 3 단계 — 되돌리기 분리 (2026-12-15)

`Play/SandUndoController.{h,cpp}`:
- `FSandUndoController` — 고리 (`FBayUndoRing`) · 요청 큐 · 누르는 중 / 획 뜨기 깃발 · 슬롯 잡기 · 놓기 · 두 격자 슬롯 뜨기 · 복원 · 켜짐 판정 (`CanUndo` · `CanRedo`) · 손님 입장 시 비우기.
- `ISandUndoHost` (DIP) — CPU 쪽 (손 재고 · 물가 · 시계) 뜨기 / 되돌리기, 입자 모드 · 넷 여부, HUD 알림. 서브시스템이 구현.
  `BindHost` 는 늘 (슬롯을 안 잡는 입자 · 손님 · 측정 실행도 "왜 안 되나" 를 답함), `Init` (슬롯) 은 켜는 조건일 때만 — 예전 `InitUndo` 조건 그대로.
  CPU 를 뜰 수 있나 (환경 시계) 를 격자 슬롯을 덮기 전에 묻는다 — 꽉 찬 고리면 덮는 칸이 가장 오래된 기록이라 순서가 중요.
- HUD 알림 (`PostUndoNote`) 은 불러오기 실패도 쓰므로 서브시스템에 남김.

검증: 측정 8 개 바이트 같음 · `-nettest` 23/0 · `-uitest` 26/0 · uiscript undo 7/7 · hud 8/8 · save 13/13 · state 8/8 · tools 4/4 · autosave 8/8 · savewait 8/8 · hostsave 10/10 · title 10/10.
`-wavesand` 에서 되돌리기 꺼짐 · 이유 "입자 모드는 되돌리기 안 됨" 그대로.

곁: 입자 모드 (`-wavesand`) 종료 · 맵 바꿀 때 렌더 스레드 크래시 (사용자 화면에서도 봄). `Deinitialize` 가 `Sand` 를 지운 뒤 격자 소멸자가 쌓인 async 격자 작업을 돌렸는데 그 작업이 입자 시뮬을 날 포인터로 쥐고 있었다.
`FSandGridGpu::FlushPendingJobs` 를 `Sand.Reset()` 앞에서 부름. HEAD 2/2 크래시 → 0/3 (별도 커밋).


## 창 없이 시험 (2026-12-15)

`bash BeachSimulator/Tools/run-tests.sh [시나리오…]` — 논리 시험 (`-uitest` · `-nettest`) + 화면 시나리오 전부를 창 없이. 빌드는 따로 (`Build.bat`).
- 화면 시나리오는 `-RenderOffscreen` — OS 창이 안 뜨고 마우스 · 포커스를 안 뺏음. 입력은 원래 Slate 로 주입 (`BayUIInject`) 이라 그대로 돎. 스크린샷도 나옴 (`Saved/RunTests/<이름>/`).
- `-ExecCmds="t.MaxFPS 60"` 필요: 창 실행은 vsync 로 ~16 ms 프레임인데 화면 밖은 제한 없이 ~4 ms. 시나리오 시간 제한이 프레임 수라 (state 의 멈춤 중 뜨기 600 프레임) GPU readback 을 다 못 기다리고, autosave 끊김 기준 (평균의 2 배) 도 흔들림.
- `BayNormalizeBeachArgs` 가 `renderoffscreen` 을 뺌 — 안 빼면 저장 인자에 남아 save 시험 (인자 비교) 실패.
- pause 를 고르면 persist 를 자동으로 뒤에 붙임 (주 동작 G 되돌림).

결과: uitest 26/0 · nettest 23/0 · 화면 13 개 (title · hud · wheel · device · tools · state · undo · save · savewait · autosave · hostsave · pause · persist) 모두 통과, 두 번 돌려 같음. 새 크래시 0.

## 후속 4 단계 — 상태 뜨기 · 불러오기 분리, IBaySimSource 나누기 (2026-12-15)

`Play/SandStateController.{h,cpp}`:
- `FSandStateController` — 뜨기 대기열 (Waiting → InFlight) · 요청 · 받기, 적용 검사 (넷 · 환경 시계 · 격자 묶음), 불러오기 (파일 읽기 → 첫 Tick 적용), 맵 바뀔 때 실패로 끝내기. `FBayLoadInfo` 도 여기로.
- `ISandStateHost` — 켜는 조건 (`CanSaveState`), CPU 필드 뜨기 · 검사 · 적용 (손 · 통계 · 카메라 · 물가 · 되돌리기 기록 비우기), HUD 알림, 로그용 Tick · 시각 · 요약.
- 부르는 순서는 그대로: OnWorldBeginPlay 끝 Init → BeginPendingLoad, Tick 첫머리 ApplyPendingLoad, Advance 직후 Tick, Deinitialize Shutdown.

`UI/BaySimSource.h` (ISP): 한 인터페이스에 HUD · 멈춤 · 저장 · 되돌리기가 다 있었다 → 역할 넷.
| 역할 | 쓰는 쪽 |
|---|---|
| `IBaySimHud` (GetHudData) | BayHud |
| `IBaySimPause` (Set/IsSimPaused) | BayUISubsystem (메뉴 → 멈춤) · BaySession (자동 저장 조건) |
| `IBaySimSave` (CanSave · BeginCaptureState · ApplyState · IsToolHeld) | BaySession |
| `IBaySimUndo` (CanUndo … UndoMaxDepth) | BayPlayerController |

`IBaySimSource` 는 UInterface 로 남겨 등록 손잡이 (`TWeakInterfacePtr` — 월드가 먼저 사라져도 끊긴 포인터 안 줌) + 역할 꺼내기 (`GetHud()` 등) 만. 쓰는 쪽은 `UBayUISubsystem::GetSimHud()` · `GetSimPause()` · `GetSimSave()` · `GetSimUndo()`.
UInterface 에 C++ 인터페이스를 부모로 다는 대신 꺼내기로 한 것은 UHT 가 I-클래스 부모를 제약하기 때문.

검증: 측정 8 개 바이트 같음 · `-savetest` 10/0 · `run-tests.sh` 전부 (논리 49 · 화면 13 시나리오) 통과 · 새 크래시 0. 불러오기 적용 로그 줄 그대로.

## 재점검 (2026-12-15, 후속 4 뒤)

크기: SandWaves.cpp 2274 → 979 줄, .h 214 → 160 줄. 떼어낸 쪽 합 ~1,800 줄 (WaveScene · WaveMeasure · WaveDiagnostics · Sand*Controller 셋).

SandWaves.cpp 함수 크기 (줄): OnWorldBeginPlay ~296 · UpdateSand ~224 · InitSand ~102 · Tick ~64 · WakeDiag ~34 · TryPileParticles ~31 · 나머지 각 10 줄 안팎.

남은 문제 (큰 순):
1. SRP — 입자 모드 (`-wavesand`) 가 아직 안에 있음: InitSand · UpdateSand · WakeDiag · TryPileParticles ~390 줄 + 필드 ~25 개 (Sand · SandComp · SandPos · PrevSandPos · PileStackCm · Scour* · Wake* · SandGpu* · Mesh* 카운터). 가장 큰 덩어리 → `FSandParticleMode` 로 떼기 후보.
2. SRP — OnWorldBeginPlay 안 장면 그리기 ~220 줄 (안쪽 메시 · 조각 · 타일, GridRt · 재질, 바깥 격자 메시, 후빈 메시, 조명 · 카메라). 생성 1 회라 위험은 낮지만 읽기 어려움 → `BuildWaveVisuals()` (WaveVisuals.cpp) 로 떼기 후보.
3. DIP — BayUIScript 가 `USandWavesSubsystem` 구체형을 직접 꺼냄 (GetToolTotals · GetHandM3 · TestDownloadBed · GetLoadInfo, 시험 전용). 작은 `IBaySimTestProbe` 로 바꾸면 UI 모듈이 Play 구체형을 몰라도 됨.
4. 작은 것: 호스트 인터페이스 셋 (ISandToolHost · ISandUndoHost · ISandStateHost) 을 서브시스템 하나가 다 구현 — 지금은 조정자 역할이라 허용. PostStateNote → PostUndoNote 이름 섞임 (`PostNote` 하나로).

SandWaves 밖 큰 파일 (참고, 이번 범위 아님): BayUIScript.cpp 2326 (시험 시나리오 모음) · SandGridGpu.cpp 2251 · SandSpike.cpp 2172 · SpikeSweepCommandlet.cpp 2000.

## 후속 5 단계 — 입자 모드 분리 (2026-12-15)

`Play/SandParticleMode.{h,cpp}` — `FSandParticleMode` (재점검 1 번):
- 옮긴 것: InitSand → `Init`, UpdateSand → `Update`, WakeDiag, TryPileParticles → `TryPile`, BedAt, 필드 ~25 개 (Sand · SandComp · SandPos · PrevSandPos · PileStackCm · Scour* · Wake* · 메시 · GPU 카운터). 본문은 글자 그대로 — 바뀐 것은 SimTime · 손 재고 · 손 용량 · 월드를 인자로 받는 것뿐.
- 격자 묶음 `FSandParticleGrid` (안쪽 격자 · 처음 바닥 · 크기 · 메시 원점) 를 생성자로 받음.
- `SandComp` 는 `TStrongObjectPtr` — 예전 UPROPERTY 처럼 GC 에서 붙잡음 (약한 포인터면 월드 정리 중 무효 표시가 먼저 와 `SetParticles({})` 를 건너뛸 수 있음).
- SandWaves 쪽: `TUniquePtr<FSandParticleMode> Particles` 하나. 있으면 입자 모드 (저장 · 되돌리기 끔 판정도 이것). 순서 그대로 — Deinitialize 에서 ReleaseSurface → 격자 async 작업 비움 → `Particles.Reset()`.
- `PilesAsParticles()` 는 입자 모드가 없을 때 예전 기본값 (true) 그대로.

크기: SandWaves.cpp 979 → 583 줄, .h 160 → 145 줄.

검증: 측정 8 개 바이트 같음 (solidJ) · 입자 모드 도구 시험 T6 26.4 / 26.3 / 0.1 / 24.1 L (전과 같음) · -wavesandtest -sandwakediag M4 로그 1452 줄 · 정상 종료 · run-tests.sh 전부 통과 (논리 49 · 화면 13) · 새 크래시 0.

## 후속 6 단계 — 장면 그리기 분리 (2026-12-15)

`Play/WaveVisuals.{h,cpp}` (재점검 2 번):
- `BuildWaveVisuals(World, Owner, Cmd, Scene, Grid, Out)` — OnWorldBeginPlay 에 있던 ~220 줄: 안쪽 메시 (조각 · 옆 장) · GridRt + 모래 · 물 재질 · 먼 바다 메시 + OuterRt · 후빈 · 해 방향 · 배경 배치 계산. 본문은 글자 그대로 (지역 참조로 이름 유지).
- `FWaveVisuals` (USTRUCT) — 만든 컴포넌트 · 렌더 타깃을 UPROPERTY 로 들고, 서브시스템이 `UPROPERTY() FWaveVisuals Visuals` 로 붙잡음 (예전 UPROPERTY 6 개와 같은 GC 처리). `SetCastShadowMask` 로 그림자 비트 1 · 2 · 4.
- SandWaves 에 남은 것: 격자 원점 받기 · 도구 격자 묶기 · `Sky.Setup` (배치는 Visuals 가 계산) · 카메라 · 입력 모드.
- 쓰지 않게 된 include 11 개 정리.

크기: SandWaves.cpp 583 → 349 줄, .h 145 → 135 줄 (분리 전 2274 / 214).

검증: 측정 8 개 바이트 같음 (solidK) · 화면 비교 (분리 전 빌드 vs 후, 기본 · 넓은 안쪽 340 m 두 장면 × 20 · 35 · 50 s) — 20 s 는 어긋난 픽셀 ~20 개로 같은 빌드 두 번 돈 차이와 같은 크기, 뒤 시각은 같은 빌드끼리도 수천 ~ 수만 픽셀 흔들림 (구름 · 파도 실행마다 다름) 이라 같은 범위 · 눈으로 같은 장면 · 안쪽 메시 조각 17 개 로그 같음 · 도구 시험 격자 22.6 / 8.4 / 14.2 / 24.1 · 입자 26.4 / 26.3 / 0.1 / 24.1 L (전과 같음) · run-tests.sh 전부 통과 · 새 크래시 0.

## 후속 7 단계 — 시험 접근 (DIP) · 알림 이름 (2026-12-15)

- `UI/BaySimSource.h` 에 `IBaySimTestProbe` (GetToolTotals · GetHandM3 · TestDownloadBed · GetLoadInfo, 화면 시험 전용) 와 `IBaySimSource::GetTestProbe()` (기본 nullptr). `FBayLoadInfo` 도 여기로 (Play/SandStateController.h 가 이걸 include).
- `UI/BayUIScript` 는 `USandWavesSubsystem` 을 더 이상 모름 (`../Play/SandWaves.h` include 없앰). `SimView(R)` 가 UI 서브시스템에 등록된 소스에서 역할 (HUD · 멈춤 · 저장 · 되돌리기 · 시험 probe) 을 모은 `FBaySimView` 를 줌 — 시나리오 본문의 호출 (`SW->GetToolTotals(...)` 등) 은 그대로, 찾는 곳 32 곳만 `GetSubsystem<USandWavesSubsystem>()` → `SimView(R)`.
  - 판정 차이: "서브시스템이 있나" → "UI 에 등록된 시뮬이 있나". 등록은 OnWorldBeginPlay 끝 · 해제는 Deinitialize 라 시나리오가 보는 순간엔 같음.
- `ISandUndoHost::PostUndoNote` · `ISandStateHost::PostStateNote` → 둘 다 `PostNote` — SandWaves 가 하나로 구현.
- 남은 구체형 사용: `BayUITest` 의 `SimSourceWeak` (UObject 가 버려지면 약한 포인터가 null 이 되는지 — 실제 구현 객체가 필요해서 그대로).

검증: run-tests.sh 전부 통과 (uitest 26 · nettest 23 · 화면 13 시나리오 — 바뀐 찾기 길을 모두 지남) · 새 크래시 0. 시뮬 코드 동작은 그대로 (이름 · include 만).
