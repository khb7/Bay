# ui-02 기록

## t1 격자 상태 묶음 (2026-12-09)

### 한 칸 (슬롯) 바이트 (MB = 2²⁰ B) — 기본 해변 `-nest` (+ `-morph -sus`)

| 격자 | 크기 | 버퍼 | 한 칸 | 그중 BSort |
|---|---|---|---|---|
| 안쪽 | 672×256 (5 cm) | 26 | 63.68 MB | 42.0 MB (칸당 256 B) |
| 바깥 | 835×51 (25 cm, 분산) | 23 | 16.11 MB | 10.4 MB |

- 되돌리기 10 칸 = 안쪽 637 MB + 바깥 161 MB ≈ **0.8 GB VRAM**. 예산 `r.SandGrid.SnapMB` (2048) 과 전용 VRAM 1/8 중 작은 쪽 (격자마다) → 8 GB 카드 10 칸, 4 GB 카드는 안쪽 8 칸.
- 저장 파일 묶음 (머리 포함): 안쪽 66,776,510 B · 바깥 16,888,907 B (압축 전).

### BSort — **넣음**

- 근거 (코드): `SedCellCS` 는 꼭짓점 Δb 를 `SedAcc` 에 쌓아 1e-4 m 넘을 때만 그 칸 BSort 를 다시 만든다 (게으름). 그래서 BSort 는 지금 BCorner 의 함수가 아니다.
- 근거 (측정, `-savetest` BSortCheck): 10 s 뒤 안쪽 묶음에서 바닥 바뀐 칸 72,792 개 **모두** BCorner 로 (Init 식, CPU) 다시 만든 BSort 와 비트가 다르다 (바닥 안 바뀐 칸은 0 개 다름). 그중 344 칸은 BSort 가 아직 처음 바닥 표본 그대로 (재정렬 전). → 빼고 다시 만들면 바이트 동일 재개가 안 된다.

### 표에서 Global Constraints 와 다른 점

- 핑퐁 4 쌍 (Brk/BrkB · Tke/Tke2 · Foam/Foam2 · SusC/SusC2) 은 **두 쪽 다** 넣음 (칸당 ≤ 20 B). `SusCS` · `BoreTkeCS` 는 마른 열 건너뛰기 (간접 dispatch) 로 젖은 열만 써서, 건너뛴 열은 두 버퍼 값이 다를 수 있다. 코드 근거 · 따로 측정 안 함.
- 조건부: Gw (지하수) · Brk/FsPrev/FsT (분산) · Tke (TKE 또는 bore k + 부유사, 분산 아님) · SusC (부유사) · NestA/B (nesting) · BSort (젖음/마름).

### `-savetest` 결과 (고정 Δt: 안쪽 1/960 s · 바깥 1/240 s, 1/60 s 프레임)

| 시험 | 결과 |
|---|---|
| SnapshotBytes | PASS — 위 표, 10 칸 요청 → 둘 다 10 |
| UploadRejectsWrongSize | PASS — NX 65 묶음 → "격자 크기 다름", 잘린 묶음 → "크기 다름", 격자 그대로 |
| SlotRoundTrip | PASS — 10 s 뜨기 · 5 s · 복원 · 5 s = 뜨기 없이 5 s, 두 격자 Download/Bed/Ground/Time 바이트 동일 |
| SlotRoundTripWithStamp | PASS — 삽 3 번 (꼭짓점 134 개 바뀜) 뒤 복원 · 5 s = 스탬프 없는 별도 15 s 실행과 바이트 동일 |
| FileRoundTrip | PASS — 비동기 내려받기 → 새 격자 쌍에 올림 → 5 s, 두 격자 바이트 동일 |

측정 경로 불변: `-gridwaves -nest -outly=340 -outdy=1 -morph -sus -wavesecs=60` 출력 8 개 `cmp` 같음 (기준 = 같은 worktree 의 4a49b55 빌드), `-tidetest` 물가 최대 6.55 m/h · 평균 4.19 · 수위 1.3 mm (tide csv 도 바이트 같음).

## t2 해변 상태 `FBayBeachState` (2026-12-09)

- 구조: `UI/BayBeachState.h/.cpp` — 묶음 구조체 + `FArchive <<` (다른 판은 읽기 오류) · 자유 함수 `BayRequestBeachState` / `BayPollBeachState` / `BayApplyBeachState` (월드 없이 — 커맨드릿 시험과 게임이 같은 함수). 손 · 통계 · 카메라 · 물가는 SandWaves 가 앞뒤로.
- 뜨기 순간: CPU 필드 (시계 · 격자 CPU 상태 · 손 · 카메라 · 물가) 는 **요청 때**, 격자 버퍼는 그 프레임 Run 뒤. 그래서 SandWaves `Tick` 의 두 격자 `Advance` 바로 뒤 한 줄 (`TickStateJobs`) 에서만 요청한다.
- 적용: 판 · 실행 인자 · 두 격자 크기 · 두 묶음 머리 (`FSandGridGpu::CheckState`) 를 다 본 뒤에만 올림 — 반만 적용 없음. 그다음 시계 `SetTimes` + 두 격자 `SetTide`.
- t1 넘김 (readback 세대): 복원 · 올리기가 `StGen` 을 올리고, Run 은 넣을 때 세대를 링 (`Rb[]`) · `RbW` · `RbBed` 에 붙여 다른 세대 결과를 버린다 (수면 · 바닥은 다시 요청). `UploadState` 는 게임 스레드에서 바로 `SimTimeSeen` · `AMaxSeen` = 묶음 값, `RestoreSlot` 은 `AMaxSeen` 바로 + 시각은 렌더 스레드가 뜨기 때 받아 둔 슬롯 Time (16 B readback) 으로.
- 측정 경로: 세대는 복원 · 올리기 때만 바뀜 → UI 없는 실행은 그대로.

| 시험 | 결과 |
|---|---|
| BeachStateArchive | PASS — 모든 필드 같음 (9,066 B), 잘린 바이트 → 읽기 오류 |
| SlotRestoreDropsStale | PASS — 5 s 뜨기 · 10 s 까지 · 복원 → `LastSimTime` 5.0002 (고치기 전 9.9493 그대로), 첫 프레임 뒤도 5.0002 |
| RestoreClockConsistent | PASS — `-nest -morph -sus -tide`, 600 s 뜨기 → 1200 s → 적용: 시계 600.0000 · 안쪽 / 바깥 Time[2] 599.9609 · SeaLevel 0.05474 (1200 s 는 0.10909) 가 적용 직후 (렌더 안 기다림) · GPU · 첫 프레임 뒤 모두 같음. 고치기 전: 적용 직후 안쪽 1200.4930, 첫 프레임 뒤 1200.5458 |
| `-uiscript=state` (게임, async) | 8/8 — 뜨기 (안쪽 61.1 MB · 바깥 16.1 MB) · 적용 직후 · 첫 프레임 · 멈춤 (Esc 메뉴) 중 뜨기 · 적용 · 시각 멈춤 유지 · 인자 다른 묶음 거부 |

- 시간 절약: RestoreClockConsistent 는 시계 · 두 격자 시각을 590 s · 1190 s 로 뛰고 (SetSimTime, 늦은 접속과 같은 길) 각 10 s 를 실제로 돈다.
- **발견 (고치지 않음)**: 안쪽 격자 시각 (GPU `Time[2]`, float) 이 1190 s 에서 고정 Δt 1/960 s × 9,600 서브스텝 = 10 s 진행 뒤 1200.49 s — **+4.9 %**. float 누적 반올림 (1200 s 근처 ulp 1.2e-4 s vs Δt 1.04e-3 s). 바깥 (Δt 1/240) 은 1199.96. 오래 놀면 격자 시각이 환경 시계보다 빨라진다 (입사파 위상 · 조석과 격자 시각 어긋남). M5 쪽 판단 필요.
- 측정 경로 불변: `-gridwaves … -wavesecs=60` 8 개 `cmp` 같음 · `-tidetest` 같음 (csv 바이트 같음, 6.55 / 4.19 m/h · 1.3 mm) · `-uitest` 13/13 · `-wavetooltest` T6 줄 3 번 중 2 번 기준과 글자 같음 (첫 번 `파냄 26.4 L · 손 18.0 L` — 게임 비동기 K 흔들림, 이 실행에선 새 코드가 안 돎).

## t3 되돌리기 · 다시하기 10 단계 (2026-12-09)

- 구조: 장부 `UI/BayUndo.h/.cpp` (`FBayUndoRing` — 슬롯 번호 · 슬롯별 CPU 값, `BayUndoAllowed` · `BayNetAllowsApply` · `BayClearUndoOnJoin`, 월드 없이 `-nettest` 가 시험) + SandWaves (두 격자 `CaptureSlot` / `RestoreSlot` · 손 · 통계 · 물가 · 시계). 입력: 컨트롤러가 `IBaySimSource::Undo/Redo` 요청만, 처리는 시뮬 Tick.
- **칸 수 11 = 되돌리기 10 + 빈 칸 1.** 되돌릴 때 지금 상태를 다시하기 쪽에 담을 칸이 따로 있어야 한다 — 10 칸이면 꽉 찬 고리 (10 개 기록) 에서 첫 되돌리기가 지금 상태를 둘 데가 없어 가장 오래된 기록을 버려야 하고 9 단계만 된다. 장부는 Undo + Redo ≤ 칸 − 1 을 지켜 빈 칸이 늘 하나 있다 (`UndoRingLogic`). 계획의 `AllocSnapshotSlots(10)` 대신 11 을 부른다 (VRAM 예산이 적으면 그 수 − 1 단계).
- **VRAM**: 기본 해변 (`-sandwaves -nest`, 게임) 한 칸 안쪽 61.1 MB + 바깥 16.1 MB → 11 칸 **848.8 MB** (로그 `ui-02 되돌리기 고리: 슬롯 11 (되돌리기 10 단계) · 한 칸 안쪽 61.1 MB + 바깥 16.1 MB → VRAM 848.8 MB · 전용 VRAM 7949 MB`). 칸 바이트 × 칸 수 (RHI 버퍼 메모리 통계는 이 엔진에 공개 함수가 없음 — `RHIGetTextureMemoryStats` 는 텍스처만이라 전용 VRAM 만 같이 남김). 8 GB 카드 예산 (1/8 = 993 MB / 격자) 안, 4 GB 카드는 안쪽 8 칸 → 7 단계.
- 잡는 때: `OnWorldBeginPlay` 끝 (불러오기 중이라 끊김 안 보임), UI 가 뜨는 실행 (`BayShouldShowUI`) · 입자 아님 · 손님 아님일 때만. 측정 · 스크린샷 · `-wavetooltest` 실행은 0 칸 → 그대로. `Deinitialize` 에서 해제.
- 뜨기 순간: 도구 누르기 시작 프레임의 `UpdateTools` 안, 이 프레임 스탬프를 넣기 **전** (`CaptureSlot` 은 쌓인 스탬프가 있으면 거부). 앞 프레임 Advance 가 쌓인 것을 다 넣었고, GPU 큐는 넣은 순서대로 (async 면 `GSandJobs` 에 이 프레임 Run 앞) 라 복사 = 앞 프레임 Run 뒤 = 누르기 직전. 시계 · 격자 CPU 상태도 앞 프레임 끝 값 (시계 Advance · SetTide 는 UpdateTools 뒤). 누른 동안 한 번 (땅을 안 겨누고 눌렀으면 처음 땅에 닿는 프레임).
- 되돌리기 처리: Tick 의 Advance 직후 (`TickUndo`, `TickStateJobs` 앞). 지금 상태를 빈 칸에 뜨고 → 칸 복원 → CPU (손 · 통계 · 물가) → 시계 + 조석은 저장 적용과 같은 `BaySetBeachClock` → `FlushRenderingCommands` 로 `RestoreSlot` 렌더 명령이 격자 시각 (`SimTimeSeen`) 을 칸 값으로 맞춘 뒤 `AfterStateReplaced` (적용과 같은 함수).
- 되돌리지 않는 것: 카메라 · 브러시 크기 (보는 자리 · 손 설정은 세계가 아님 — 되돌릴 때 화면이 튀지 않게).
- 비활성: 손님 · 손님 1 명 이상인 방장 · 입자 모드 · 도구 누르는 중 · 고리 빔 → HUD 위 가운데 알림 "되돌리기 안 됨 — <이유>" (2 s). 성공은 "되돌림 n/10" (n = 남은 단계). 손님이 들어오면 고리 비움 + 알림. **R4**: 손님 있는 방장은 `ApplyState` (불러오기) 도 거부 (`BayNetAllowsApply`).
- **패드 배치: 되돌리기 = X (면 버튼 왼쪽), 다시하기 패드 없음.** 계획의 십자 아래는 이미 `Move_PadDown` (카메라 아래로), 십자 좌우는 브러시 크기, 위는 카메라 위, Y 는 원형 메뉴, LB/RB 도구, RT/LT 주 · 보조, L3 빠르게, 메뉴 = 멈춤, B 는 CommonUI 뒤로 — 놀이 중 비어 있는 면 버튼은 A · X. A 는 메뉴 고르기 (Click) 와 같은 자리라 놀이 중 누름이 메뉴에서 버릇으로 이어질 수 있어 X.
- 키보드: Ctrl+Z · Ctrl+Y = `IA_Undo` · `IA_Redo` 의 Z · Y 매핑에 `UInputTriggerChordAction` (Ctrl = `IA_UndoChord`, System 컨텍스트 · 재지정 안 함). 재지정 표에 "되돌리기 (Ctrl+)" (Undo · Undo_Pad) · "다시하기 (Ctrl+)" (Redo).

| 시험 | 결과 |
|---|---|
| `-nettest` UndoRingLogic | PASS — 11 칸: 11 번 사용 → 깊이 10, 되돌리기 11 번 중 10, 다시하기 10, 새 사용이 다시하기 비움, 1 칸 = 꺼짐 |
| `-nettest` UndoDisabledWithClient | PASS — 가짜 방장 세션: 손님 1 → 되돌리기 · 적용 거부 + 이유, 고리 3 → 0 (들어올 때 비움 1 번), 손님 0 → 허용 · 예전 기록 안 돌아옴 · 새 뜨기 1. 손님 모드 → 거부 |
| `-uiscript=undo` (게임, async) | 7/7 — UndoRing (최대 10) · UndoThreeStrokes · UndoRestores (파냄 0 · 손 처음 · 시계 = 첫 삽 직전 값 정확히 · 격자 시각 ∈ [첫 삽 직전 HUD, +0.15 s] · 삽이 바꾼 꼭짓점 110 개 Σ|Δb| 4.35 m → 되돌린 뒤 0.0000) · RedoRestores (파냄 = 첫 삽 뒤) · UndoRingTen · UndoWhileHeld · UndoAfterRelease |
- 시각 판정의 시험 쪽 함정 (기록): 처음엔 되돌린 다음 단계에서 시계를 읽어 한 프레임 늦은 값 (1.4697 vs 1.4503) 이 나와 FAIL — 뜬 값 진단 로그로 뜨기 시계 = 첫 삽 직전 값이 맞음을 확인하고, 시험이 Ctrl+Z 를 누르는 같은 단계 안에서 깊이가 바뀐 그 프레임에 읽게 고침. 최종: 시계 1.5709 = 1.5709, 격자 시각 1.5709 (첫 삽 직전 HUD 1.5460 — readback 지연).
- 측정 경로 불변: `-gridwaves -nest -outly=340 -outdy=1 -morph -sus -wavesecs=60` 8 개 `cmp` 같음 · `-tidetest` csv 같음 (6.55 / 4.19 m/h · 1.3 mm) · `-wavetooltest` 3 번 모두 `T6 도구: 파냄 22.6 L · 쌓음 8.4 L · 손 14.2 L · 부은 물 24.1 L` (기준과 글자 같음) · 로그에 고리 줄 없음 (0 칸).
- 회귀 (b707498 + 진단 덧댐, 최종 바이너리): `-uitest` 13/13 · `-savetest` 실패 0 · `-uiscript` (`-sandwaves -nest`) device 3/3 · press 3/3 · tools 4/4 · hud 5/5 · wheel 5/5 · pause 13/13 · persist 2/2 · flagtitle 2/2 · title (플래그 없음, `-uishot` 붙임) 4 번 모두 7/7. b707498 때의 state 8/8 · undo 7/7 · 격자 · 조수 · 도구 비교는 그 바이너리 기준.
- **title 흔들림**: b707498 직전 바이너리에서 `-uishot` 붙인 title 두 번이 `BeachAgain` FAIL ("월드 바뀜 0 · 시뮬 소스 1 · SandWaves 1 · HUD 0", 시뮬은 정상 속도로 돎). 그 뒤 7/7 네 번은 같은 조건이 아니었다 — 한 번은 고리를 끈 임시 플래그 `-noundotmp`, 세 번은 `-uishot` 없이. (앞 기록의 "고리 켠 빌드로 3 번 연속 7/7" 은 이 차이를 빼먹었다.) 수정: 상태 덤프에 Game 층 스택 (위젯 수 · 맨 위 클래스 · `IsActivated` · 루트 화면 · 루트 월드) 과 현재 · 옛 `UWorld*` 주소를 넣음. 최종 바이너리에서 실패 때와 같은 플래그 (`-uiscript=title -uishot=… -windowed -resx=1280 -resy=800`) 로 4 번 → 4 번 모두 7/7, BeachAgain 에서 Game 층 "스택 1 · 맨 위 BayHud · 활성 1". 재현 안 됨 — 원인 미확정. "월드 바뀜 0" 이면서 시뮬 소스 · SandWaves 가 1 이었다는 건 새 해변 월드가 옛 타이틀 월드 주소를 다시 썼을 수 있다는 뜻 (시험이 `UWorld*` 를 주소로 비교). HUD 0 은 그걸로 설명 안 됨 — 다시 나면 새 덤프가 스택 · 활성을 보여 준다.

## t4 저장 파일 · 해변 목록 · 새 해변 · 불러오기 (2026-12-10)

- 파일: `UI/BaySaveFiles.h/.cpp`. `<Dir>/<id>.bay` (+ `.bak`). 쓰기 = `.tmp` 에 다 씀 → 머리 다시 읽어 확인 → 지금 `.bay` 가 멀쩡하면 `.bak` 으로 이동 (깨졌으면 버리고 예전 `.bak` 을 지킴) → `.tmp` → `.bay` 이동. 파일 쓰기는 일꾼 스레드 (77 MB, 142 ms), 끝나면 게임 스레드로.
- 머리: 매직 "BAYS" · 판 1 · 지문 · 정규화한 인자 · 이름 · 마지막 플레이 UTC · 격자 시각 · 썸네일 PNG · 몸 바이트 수 · 몸 CRC32. 목록은 머리만 (파일 크기 = 머리 + 몸 바이트 수 로 잘림 판정), 읽기는 몸 CRC 까지. 길이 값 (글 · 썸네일 · 몸 배열 · 격자 묶음 이름) 은 할당 전에 상한 · 남은 바이트를 본다 (`BaySerializeBoundedString` · `SerializeBounded` · `ReadStHead` 에 `ArMaxSerializeSize = 256`).
- 지문: `f<포맷> s<해변 상태 판> cl<엔진 CL> pv<프로젝트 판> t<격자 상태 표 해시> i<NX>x<NY> o<NX>x<NY> | <정규화 인자>`. 표 해시 = `FSandGridGpu::StateLayoutHash` (조건 버퍼 다 켠 1×1 격자의 (이름 · 칸당 바이트) 표 + 묶음 판). 목록은 파일 인자로 `BuildWaveScene` 을 돌려 지금 빌드의 지문을 만들고 (인자마다 한 번 캐시, 88 ms) 다르면 "이 버전에서 열 수 없음". 기본 해변: `f1 s1 cl55116800 pv1.0.0.0 t7ee6e8ff i672x256 o835x51 | -nest -sandwaves`.
- R5 인자 정규화 `BayNormalizeBeachArgs`: `-` 로 시작하는 낱말만, 키 소문자 · 정렬 · 중복 제거, 빼는 표 (엔진 · 창 · 로그 · 시험 · 진단 · 멀티 · `-ini:`). 모르는 플래그는 남김 (다른 해변으로 봄 — 안전한 쪽). SandWaves `BeachArgs` 도 이 값.
- **썸네일 방법**: 저장 순간 카메라 자리 (`PlayerCameraManager` 캐시 뷰 · FOV) 에 임시 `ASceneCapture2D` (`SCS_FinalColorLDR`, 256×160 `PF_B8G8R8A8` 렌더 타깃, `CaptureScene` 한 번) → 렌더 명령으로 `FRHIGPUTextureReadback` 복사 → 매 프레임 렌더 명령에서 `IsReady` 만 보고 (기다리지 않음) 준비되면 렌더 스레드가 픽셀 복사 → 게임 스레드에서 PNG (`FImageUtils::PNGCompressImageArray`, ~67 KB). UI 는 안 찍힘. 상태 뜨기와 같이 걸어 둘 다 끝나면 파일 쓰기. 측정 (save 시나리오): 썸네일 41 ms · 상태 뜨기 64 ms · 파일 142 ms (일꾼) · 저장 중 21 프레임 평균 6.9 ms · 최대 21.3 ms (끊김 없음, 기준 100 ms 미만).
- 불러오기: 목록 → `UBaySession::LoadBeach` (머리 · 지문 검사) → `PendingLoadId` · `PendingArgs` = 파일 인자 → 같은 맵 다시 → `USandWavesSubsystem::OnWorldBeginPlay` 끝 `BeginPendingLoad` (파일 읽기 70 ms — 맵 불러오는 중) → 첫 `Tick` 의 Advance 전에 `ApplyPendingLoad` (`ApplyState`). 기본 장면은 한 프레임도 안 흐름 (적용 전 시계 0 · 격자 0). 환경 시계도 세션 인자로 (`EnvironmentClock.cpp` 한 줄 — 장면과 같은 인자). 실패하면 세션이 그 id 를 잊고 (기본 장면이 파일을 덮지 않게) HUD 알림.
- 적용 (불러오기 포함) 은 되돌리기 고리 · 다시하기를 비운다 (`ApplyState` 끝).
- 저장 진입점 (Task 5 자동 저장용): `UBaySession::SaveNow(Done, bAllowWithGuests)` · `CanSaveNow(Why, bAllowWithGuests)`. 저장 중 다시 부르면 진행 중 저장에 Done 만 붙음. 저장 중 "타이틀로" 는 끝난 뒤.
- 멀티 (R4): 손님은 `CanSave` 거부 → 일시정지 "저장" 보이되 꺼짐 (툴팁에 이유). 손님 있는 방장도 수동 저장 꺼짐 (`BayNetAllowsApply`).
- 화면: 타이틀 이어하기 = `.bay`/`.bak` 하나라도 있으면 켬 → 해변 목록 (썸네일 128×80 표시 · 이름 · 마지막 플레이 (현지 시각) · 시뮬 시각 · 깨짐/다른 버전/직전 저장 표시 · [삭제] → 확인창 → `.bay` · `.bak` · `.tmp` 지움 · [새 해변]). 새 해변 화면: 이름 (기본 "해변 N" — 목록과 안 겹치는 가장 작은 N) · 지역 프리셋 · 시작 조건 (보이되 꺼짐) · [시작]. 일시정지 타이틀로 = 세 갈래 확인창 (저장하고 나가기 / 저장 안 하고 나가기 / 취소 — 처음 포커스 · Back = 취소, 저장 못 하면 첫 단추 꺼짐, 저장 실패면 한 번 더 물음). 세 갈래는 단추 칸을 글 너비대로 (Auto) — 같은 너비 (Fill) 면 "저장 안 하고 나가기" 가 넘침. HUD 오른쪽 위 "저장 중…" → "저장함" 2 s (실패 4 s).
- 시험은 사용자 저장을 안 건드림: `-uitest` 는 `Saved/UITestSaves/<guid>` 에 쓰고 지움, `-uiscript` 는 `-savedir=` 가 없으면 같은 식의 임시 폴더 (끝나면 지움).

| 시험 | 결과 |
|---|---|
| `-uitest` | 19/19 — 새: BeachArgsNormalize (8 경우 · 두 번 적용 같음) · SaveFileRoundTrip · SaveFileTruncated (잘린 .bay → .bak, 둘 다 → 깨짐, 깨진 .bay 가 .bak 을 안 덮음, 이름 길이 2^31 머리 · 배열 개수 2^31 몸 → 할당 없이 오류) · SaveFileFallbackBak (몸 CRC) · SaveFingerprintMismatch (격자 크기 · 빌드 지문 → "이 버전에서 열 수 없음", 순서) · SaveWriteAtomic (.tmp 도중 실패 → .bay 바이트 그대로, .bak 뒤 꺼짐 → 목록 .bak, 다시 쓰기, 지우기 3 종) |
| `-uiscript=save` | 12/12 — 삽 2 번 → 멈춤 → 저장 (HUD "저장 중…" → "저장함", 썸네일 256×160) · 제자리 적용이 되돌리기 2 → 0/0 · 타이틀로 (저장 안 하고) → 이어하기 → 목록 1 줄 · 새 해변 화면 ("해변 2") → 뒤로 → 고름 → Tick 1 에 적용 (적용 전 시계 · 격자 0) · 시뮬 시각 · 파냄 · 손 = 저장 때 · 되돌리기 0/0 → 2 s 뒤 흐름 |
| `-uiscript=title` (플래그 없음, `-uishot`) | 10/10 — 저장 0 개 이어하기 꺼짐 · 새 해변 화면 → 시작 · 세 갈래 "저장하고 나가기" → 이어하기 켜짐 (1 개 "해변 1") · 다시 새 해변 ("해변 2") |
- 회귀 (최종 바이너리): `-uiscript` (`-sandwaves -nest`) device 3/3 · press 3/3 · tools 4/4 · hud 5/5 · wheel 5/5 · pause 13/13 · persist 2/2 · flagtitle 2/2 · state 8/8 · undo 7/7 · `-savetest` 10 PASS · 실패 0 · `-nettest` 11/11 · 측정 `-gridwaves -nest -outly=340 -outdy=1 -morph -sus -wavesecs=60` 8 개 `cmp` 같음 · `-tidetest` csv 같음 (6.55 / 4.19 m/h · 1.3 mm) · `-wavetooltest` 3 번 모두 `파냄 22.6 L · 쌓음 8.4 L · 손 14.2 L · 부은 물 24.1 L` (고리 줄 0).
- 남은 것: 지문 계산 (`BuildWaveScene` 88 ms) 이 처음 목록 · 기본 이름을 만들 때 게임 스레드에서 한 번 (메뉴 · 플래그 실행의 첫 저장). 시험 임시 폴더의 부모 `Saved/UITestSaves` (빈 폴더) 는 남음.

## t5 자동 저장 · 설정 · persist M2 + R6 이월 (2026-12-10)

- R6 (2dca8f9): 기본 이름은 머리만 읽음 · 지문 캐시를 `OnWorldBeginPlay` 장면으로 미리 채움 (게임 중 저장은 `BuildWaveScene` 0 번) · SaveNoHitch 클릭 프레임 포함 ≤ 50 ms (고치기 전 91.3 ms FAIL → 15.9 ms) · 인자 정규화 같은 키는 첫 값 (`-tide` 와 `-tide=` 는 다른 키) · 이름 64 글자 (`BayClampBeachName`, 서로게이트 안 가름) · 짝 없는 `.tmp` 는 목록 때 지움 (쓰는 중 id 제외) · `PollState` 의 T0 · Display 로그 뺌 (Reserve 는 77 MB 재할당 막으려 남김).
- 자동 저장 (`UI/BayAutosave`): `FBayAutosaveClock` — 벽 시계 Δt (틱 1 s 상한) 를 시뮬이 돌 때만 셈 (멈춤 메뉴 = 안 셈) · 간격 다 되면 도구 누르는 중 · 저장 못 하는 때는 미루고 뗀 프레임에 바로 · 손님 퇴장 (`FSandNetSession::OnClientLeft`, 방장만 묶음) 은 한 번 요청 · 저장 하나 (자동 · 수동) 성공하면 간격 처음부터 · 맵 바뀌면 리셋. `UBaySession::TickAutosave` → `SaveNow(nullptr, bAllowWithGuests = true)` (손님은 `CanSaveNow` 거부라 안 함). 실패는 HUD "자동 저장 실패 — <이유>" (파일은 Task 4 의 tmp → bak → 이동 그대로 — 좋은 `.bay` 안 덮음). 콘솔 `Bay.AutosaveSeconds` (0 = 설정).
- 설정 '저장' 탭: 자동 저장 켬/끔 · 간격 2–60 분 (2 · 5 · 10 · 15 · 20 · 30 · 45 · 60, 기본 켬 · 10 분), 끄면 − / + 꺼짐. `GameUserSettings.ini` 의 `bAutosave` · `AutosaveMinutes`.
- **저장 끊김 고침** (AutosaveNoHitch 처음 FAIL: 저장 없는 최대 6.9 ms · 저장 중 16.2 ms). 프레임마다 게임 · 렌더 · GPU 시간을 찍어 원인 셋을 찾음:
  1. 상태 받기 77 MB 를 한 렌더 명령에서 memcpy (렌더 ~12 ms) + 한 번에 readback (GPU +6 ms) → 요청 순간 버퍼를 VRAM 에 복사해 얼린 뒤 (같은 순간 — savetest 바이트 같음) `PollState` 마다 8 MB 조각 readback (둘까지 걸어 둠). 받기 90 → 290 ms 로 늘지만 프레임은 안 끊김.
  2. 썸네일 장면 캡처 = 새 뷰 하나를 통째로 그림 (렌더 15.7 ms · GPU 11.5 ms; 그림자 · Lumen show flag 를 꺼도 그대로) → **썸네일 방법 바꿈**: 다음 게임 뷰 렌더 끝 (`PostRenderViewFamily_RenderThread`, UMG · HUD 그리기 전) 의 화면을 가운데 16:10 으로 잘라 GPU 에서 두 배씩 줄여 (`AddDrawTexturePass` 쌍선형) 256×160 readback. 추가 렌더 없음, UI 안 찍힘 (save_thumb.png 확인). 모듈 의존 `Renderer` 추가.
  3. PNG 압축 (게임 스레드) → 파일 쓰는 일꾼 스레드로.
  결과: 저장 중 최대 7.9 ms (저장 없는 최대 6.7 ms + 5 이하).

| 시험 | 결과 |
|---|---|
| `-uitest` | 실패 0 (24 PASS) — 새: AutosaveSettings · AutosaveClock · BeachArgsNormalize 확장 · SaveDefaultNameNoScene · SaveOrphanTmp · BeachNameCap |
| `-nettest` ClientLeaveSaves | PASS — 방장: 가짜 손님 2 명 퇴장 → 요청 · 누르는 중 미룸 → 뗌 → GuestLeft 한 번 · 멈춤 중 퇴장도 저장 · 손님 세션은 안 묶음 |
| `-uiscript=autosave` (`-ExecCmds="Bay.AutosaveSeconds 5"`) | 7/7 — AutosaveWrites (플레이 5.00 s 시작 · 파일 5.40 s ≤ 7) · AutosaveNoHitch (6.7 → 7.9 ms ≤ 11.7) · AutosaveHeldWaits · AutosaveDefersWhileHeld (뗀 뒤 12 ms · 1 프레임) · AutosavePausedStops (7 s 멈춤 동안 시계 그대로) · AutosaveFailVisible (쓰기 도중 실패 → HUD · `.bay` 바이트 그대로 · `.tmp` 0) |
| `-uiscript=pause` → `persist` | 17/17 → 5/5 — 저장 탭 끔 · 20 분 → 재시작 뒤 그대로 · M2: 주 동작 G 로 바꿔 끝냄 → 재시작 뒤 G (G → 주 1.00 · 좌클릭 0.00) → 기본으로 되돌림 |
| `-uiscript=save` | 12/12 — SaveNoHitch 최대 7.4 ms (클릭 프레임 포함, ≤ 50) |

- 회귀 (87155e9 최종 바이너리): `-uitest` 실패 0 · `-savetest` 10 PASS 실패 0 · `-nettest` 23 PASS 실패 0 · `-uiscript` (`-sandwaves -nest`) device 3/3 · press 3/3 · tools 4/4 · hud 5/5 · wheel 5/5 · pause 17/17 · persist 5/5 · flagtitle 2/2 · state 8/8 · undo 7/7 · save 12/12 · autosave 7/7 · title (플래그 없음, `-uishot`) 10/10.
- 측정 경로 불변: `-gridwaves -nest -outly=340 -outdy=1 -morph -sus -wavesecs=60` 8 개 `cmp` 같음 · `-tidetest` `tide_tide.csv` 같음 (6.55 / 4.19 m/h · 1.3 mm) · `-wavetooltest` 첫 번에 `T6 도구: 파냄 22.6 L · 쌓음 8.4 L · 손 14.2 L · 부은 물 24.1 L` (기준과 같음).

## t6 정리 · R7 이월 · 요약 (2026-12-10)

### 고친 것 (84c424f)

- **M6 (ui-01a 이월)**: `IBaySimSource` 를 `UINTERFACE` (`UBaySimSource`, 블루프린트 구현 없음) 로 바꾸고 등록처 `UBayUISubsystem` 이 `TWeakInterfacePtr` 로 든다. 등록처 밖 사용 (HUD · 컨트롤러 · 세션 · 시험) 은 모두 그 자리에서 `GetSimSource()` 를 불러 쓰고 들고 있지 않는다 — 들고 있는 곳은 이 하나. 소스 UObject 가 버려지면 null (`-uitest` SimSourceWeak).
- **R7-1 저장 중 맵 바꾸기**: `LoadBeach` · `StartNewBeach` 도 `ReturnToTitle` 처럼 저장이 끝난 뒤 (`AfterSave` — 마지막에 고른 것 하나, 성공 · 실패 모두). `LoadBeach` 는 지금 검사하고 true 를 돌려준 뒤, 끝나면 다시 검사해 연다 (같은 id 를 쓰는 중이었으면 새 파일로). 세션을 거치지 않고 맵이 바뀌면 (`OpenLevel` 직접 — 접속 끊김 같은 경우) SandWaves `Deinitialize` 가 기다리던 · 받던 상태 뜨기 콜백을 `nullptr` 로 끝낸다 (`FailStateJobs`) → 세션은 "저장 실패 — 해변 상태를 뜨지 못함" 으로 바로 끝 (예전: 60 s 시간 초과까지 '저장 중').
- **R7-2 자동 저장 실패 → 60 s 뒤 다시** (`FBayAutosaveClock::OnFailed`, `RetrySec = 60`). 기다리는 60 s 는 벽 시계 (멈춤 중에도 셈 — 저장은 멈춤 중에도 된다) 이고 그동안 간격 · 새 손님 퇴장 모두 기다림. 손님 퇴장 저장이 실패하면 요청이 남아 다시 할 때도 이유 = 손님 퇴장. 다른 저장 (자동 · 수동) 성공 · 끔 · 새 해변은 다시 할 차례를 비움.
- **R7-3 이름 상자**: `OnTextChanged` 안의 `SetText` (한글 조합 중 글자를 깸) → `OnTextCommitted` (Enter · 포커스 잃음) 에서 `BayClampBeachName`. [시작] 은 예전처럼 `StartNewBeach` 가 자름. 엔진 `UEditableTextBox` 에 최대 길이 속성은 없음.
- **R7-4 방장 + 손님 자동 저장 끝까지**: 아래 시험이 실제로 막힌 경우를 찾음 — **멈춤 중 (메뉴) 손님 퇴장 저장이 안 끝남**. 넷 명령 (방장: 손님 RPC · 손님: 방장 중계) 은 월드 틱 = SandWaves Tick 사이에 와서 바로 격자에 들어가 쌓인 스탬프가 됐고, 시뮬이 돌 때는 다음 Advance 가 넣어 버려 그 직후의 뜨기가 통과하지만, 멈춘 동안은 (멈추는 그 프레임에 온 것 포함) Advance 가 없어 `CanRequestState` 가 멈춤이 끝날 때까지 거짓 → 60 s 시간 초과로 실패. 고침: SandWaves 가 넷 명령을 `HeldRemote` 에 잡아 두고 시뮬이 도는 다음 Tick 처음 (로컬 도구 · Advance 앞) 에 넣는다 — 격자가 받는 때는 예전과 같은 다음 Advance, 순서도 같음 (통계 파냄 · 쌓음 · 물만 그 프레임으로 늦음). 멈춘 동안 온 명령도 빠지지 않음 (HostStampsNotLost).

### 시험 (빨강 → 초록, 같은 빌드에서 고친 것만 뺀 빨강)

| 시험 | 빨강 | 초록 |
|---|---|---|
| `-uitest` AutosaveRetry | FAIL — 실패 뒤 다시 할 차례 없음 · 손님 퇴장 요청 안 남음 · 새 손님 퇴장이 기다리지 않음 | PASS |
| `-uitest` SimSourceWeak | FAIL — 버린 소스가 그대로 나옴 (날 포인터) | PASS |
| `-uiscript=savewait` (새) | 3/4 — LoadWaitsForSave FAIL (저장 중 맵이 바뀌어 60 s 안에 저장이 안 끝남) | 8/8 — 저장 중 불러오기 · 새 해변 → 저장 끝난 뒤 맵 바뀜 · 저장 성공 · 적용 / 이름 맞음, OpenLevel 직접 → 콜백 1 번 (null) · 세션 저장 실패로 바로 끝 |
| `-uiscript=hostsave` (새, `-mphost`) | 4/5 — HostPausedGuestLeaveSave FAIL (20 s 안에 안 끝남) | 5/5 — 손님 2 + 매 프레임 손님 명령: 간격 저장 391 ms · 손님 퇴장 446 ms · 멈춤 중 손님 퇴장 368 ms · 파냄 누계 = 받은 명령 합 |
| `-uiscript=save` NameCapOnCommit | FAIL — 치는 중 64 글자로 잘림 | PASS — 치는 중 200 그대로 · 확정 뒤 64 |
| `-uiscript=autosave` AutosaveRetryArmed | (새 항목) | PASS — 쓰기 실패 뒤 다시 할 차례 60.0 s |

- hostsave 의 손님은 `-nettest` 와 같은 시험 고리 (`TestAddFakeClient` — relay 없음) 이고 명령은 `FSandNetSession::TestReceiveStamp` (HostOnStamps 와 같은 Apply 길) 로 넣는다. **남은 위험**: 실제 두 프로세스 (relay · RPC · 대역) 로는 안 돌림 — 명령이 SandWaves Tick 사이에 온다는 점은 같지만, 실제 손님은 bed 조각 · 확인 (`HostTick` 송신) 도 돌아 저장 중 프레임 시간이 더 들 수 있음 (저장 자체는 막히지 않음).

### 최종 회귀 (84c424f 바이너리 — 이 뒤 커밋은 문서만)

- `-uitest` 실패 0 (26 PASS) · `-savetest` 실패 0 (10 PASS) · `-nettest` 실패 0 (23 PASS).
- `-uiscript` (`-sandwaves -nest`): device 3/3 · press 3/3 · tools 4/4 · hud 5/5 · wheel 5/5 · pause 17/17 · persist 5/5 · flagtitle 2/2 · state 8/8 · undo 7/7 · save 13/13 · savewait 8/8 · autosave 8/8 (`-ExecCmds="Bay.AutosaveSeconds 5"`) · hostsave 5/5 (`-mphost` 더함) · title (플래그 없음, `-uishot`) 10/10.
- 측정 경로 불변: `-gridwaves -nest -outly=340 -outdy=1 -morph -sus -wavesecs=60` 8 개 `cmp` 같음 (기준 = t1 의 4a49b55 빌드 출력) · `-tidetest` `tide_tide.csv` 같음 (6.55 / 4.19 m/h · 수위 1.3 mm) · `-wavetooltest` 첫 번에 `T6 도구: 파냄 22.6 L · 쌓음 8.4 L · 손 14.2 L · 부은 물 24.1 L` · `-sandplay -sandplayshot` 스스로 끝남, UI 로그 (`LogBayUI` · UI 루트) 0 줄, T5 줄 정상.

## ui-02 요약

| 항목 | 값 |
|---|---|
| 한 칸 (슬롯) | 안쪽 672×256 63.68 MB (게임 61.1 MB) · 바깥 835×51 16.11 MB — 그중 BSort 42.0 / 10.4 MB |
| 되돌리기 VRAM | 11 칸 (10 단계 + 빈 칸) = **848.8 MB** (전용 7949 MB 카드). 예산 `r.SandGrid.SnapMB` · 전용 1/8 — 4 GB 카드는 7 단계. 저장 중 얼린 사본 +77 MB 더 |
| BSort | **넣음** — 게으른 재정렬이라 BCorner 의 함수가 아님 (바뀐 칸 72,792 개 모두 다시 만든 값과 비트 다름) |
| 저장 파일 | 기본 해변 약 84 MB (안쪽 66.8 + 바깥 16.9 MB + 머리 · 썸네일 PNG ~67 KB), `Saved/SaveGames/Beaches/<id>.bay` (+ `.bak`) |
| 저장 끊김 | 수동 저장 (클릭 프레임 포함) 최대 7.4 ms (≤ 50) · 자동 저장 중 최대 7.9 ms vs 저장 없는 최대 6.6 ms (≤ +5) · 상태 받기 ~290 ms (8 MB 조각) · 파일 쓰기 일꾼 스레드 |
| 자동 저장 | 기본 10 분 (2–60) · 손님 퇴장 한 번 · 누르는 중 미룸 · 멈춤 중 안 셈 · 실패하면 60 s 뒤 다시 |

### 남은 것 (미결)

- 실제 두 프로세스 멀티 (relay · RPC) 로 손님 퇴장 자동 저장을 돌려 보지 않음 — 가짜 손님 + 시험 명령 주입으로만 (위 R7-4).
- 안쪽 격자 시각 float 누적 (+0.49 s / 1200 s, t2 발견) — M5 판단.
- 썸네일은 그 프레임 게임 화면 (UMG 전) — HDR 출력이면 색이 틀릴 수 있음, 화면 후처리를 게임 뷰에 넣으면 썸네일에도 들어감.
- 저장 중 +77 MB (얼린 사본) 는 되돌리기 VRAM 예산에 안 셈. 바깥 격자 없는 장면의 지문 캐시는 바깥 0 으로 미리 채움.
- `SandGridGpu.cpp` RequestState/PollState 렌더 람다를 고쳐 씀 (t5) — master (M5) 병합 때 충돌 가능. SandWaves 에는 t6 에서 넷 명령 콜백 한 줄 · `Deinitialize` 한 줄 · Tick 한 줄 더함.
- 작은 것 (리뷰에서 미룸): 빈 획 (손 빈 쌓기) 도 되돌리기 한 단계 · 손님 있는 동안 HUD 에 되돌리기 꺼짐 표시가 늘 있지는 않음 (시도할 때만) · 패드 X 되돌리기는 uiscript 로 안 누름 · 시험 고리 (`TestAddFakeClient` · `TestReceiveStamp`) 가 출시 빌드 클래스에 있음 · `.bay` → `.bak` 이동 전 몸 CRC 는 안 봄 · 빈 `Saved/UITestSaves` 남음 · title 시험의 `UWorld*` 주소 비교 흔들림 (t3, 원인 미확정 — 이후 재현 없음).

## 최종 리뷰 수정 (2026-12-10)

- **I1 방장 수동 저장**: `UBaySession::CanSaveNow` 에서 `BayNetAllowsApply` 를 뺌 (`bAllowWithGuests` 인자도 없앰) — 설계 §3.1 "방장이 저장" 대로 손님이 있어도 수동 저장 · 저장하고 나가기 됨. 손님 · 입자 · UI 없는 실행은 `CanSave` 가 그대로 막고, 불러오기 · 적용 · 되돌리기만 혼자일 때 (`BayNetAllowsApply`).
- **I2 저장하고 나가기**: 확인창이 떠 있는 사이 저장할 수 없게 되면 저장 없이 나가지 않고 "저장할 수 없음 — {이유} · 저장 안 하고 나갈까요?" 로 다시 묻는다.
- **I3 상태 표 해시**: `StateLayoutHash` 가 CPU 상태 개수 (`GStNumCpu`) 와 이름 표 (`GStCpuNames`) 도 본다 (`static_assert` 로 `FSnapCpu::V` 크기 맞춤). 해시가 바뀌어 이 빌드 전에 쓴 `.bay` 는 목록에서 걸러짐 (ui-02 는 아직 출시 전).
- **M1**: `FSandGridGpu` 소멸자의 렌더 명령이 `delete` 전에 남은 `GSandJobs` · `GSandPost` 를 돌림 (`SandGridRunLate` 와 같은 길) — 장면을 안 그린 프레임 뒤 맵이 바뀌어도 날 포인터가 남지 않음.
- **M2**: `FlushHeldRemote` 를 Tick 처음에서 `UpdateTools` 의 되돌리기 칸 뜨기 바로 뒤 (로컬 스탬프 앞) 로 옮김 — 넷 명령이 오는 프레임에 누른 획도 뜬다. 그래도 못 뜨면 경고 로그 + 알림 "이 동작은 되돌릴 수 없음".
- **M5 (설계 §3.1 손님 손 재고)**: 결론 — **저장 안 함**. 방장 쪽에 손님별 손 재고가 없다 (`Net/` 에 손님별 상태 없음, 넷 명령 `FSandResolvedStamp` 는 손님이 정한 양만 실어 옴). 방장 저장에는 방장 손 재고 (`HandM3`) 만.

### M5 병합 점검표 (master 를 받을 때 반드시)

- `FSandGridGpu::FState` 에 새 지속 버퍼 (프레임을 넘어 값을 들고 가는 것) → `SnapList` 에 한 줄 (조건 포함) + `GStVersion` 올림.
- 새 격자 CPU 상태 (Run 이 다음 프레임에 읽는 멤버) → `SnapCpuIO` · `GStCpuNames` · `GStNumCpu` · `FSnapCpu::V` + `GStVersion` 올림.
- 병합 뒤 `-savetest` · `-uiscript=undo,save` (`-sandwaves -nest`) 필수 — 둘 다 통과해야 병합 끝.

### 시험 (`-uiscript=hostsave`, `-sandwaves -nest -mphost`)

| 항목 | 빨강 (M2 고침만 뺀 빌드) | 초록 |
|---|---|---|
| HostManualSaveWithGuest (I1, 새) | — | PASS — 손님 2 · 저장 됨 · 적용 안 됨 |
| HostPauseSaveEnabled (I1, 새) | — | PASS — 손님 2 · 메뉴 "저장" 켜짐 |
| SaveExitBlockedAsks · SaveExitBlockedNo (I2, 새) | — | PASS — 다시 물음 · 월드 그대로 · 아니오 → 메뉴 그대로 |
| HostUndoWithHeldRemote (M2, 새) | FAIL — 깊이 0 → 0 (+ 새 경고 "뜨지 못함") | PASS — 깊이 0 → 1, 그동안 넷 명령 13 개 |

I2 의 빨강은 돌리지 않음 (예전 코드는 `SaveNow` 가 false 면 바로 `ReturnToTitle` — 월드가 바뀌어 FAIL 할 자리). I3 는 시험 없음 (`static_assert` 만).

### 최종 회귀 (이 수정 바이너리)

- `-uitest` 실패 0 (26 PASS) · `-savetest` 실패 0 · `-nettest` 실패 0.
- `-uiscript`: save 13/13 · undo 7/7 · pause 17/17 · hostsave 10/10 · autosave 8/8 · title (플래그 없음, `-uishot`) 10/10.
  - 첫 묶음 실행에서 hostsave 9/10 (HostUndoWithHeldRemote) · autosave 6/8 (AutosaveHeldWaits · AutosaveDefersWhileHeld) 이 **누름 자체가 안 들어감** (autosave "누름 0", hostsave 는 뜨기 경고도 없음 = 누름을 못 봄) 으로 FAIL — 같은 바이너리로 다시 돌려 hostsave 10/10 두 번 · autosave 8/8. 주입 마우스 입력 흔들림 (창 포커스 추정), 코드 원인 아님으로 판단.
- 측정 경로 불변: `-gridwaves -nest -outly=340 -outdy=1 -morph -sus -wavesecs=60` 8 개 `cmp` 같음 · `-wavetooltest` 첫 번에 `T6 도구: 파냄 22.6 L · 쌓음 8.4 L · 손 14.2 L · 부은 물 24.1 L`.
- 그 뒤 LOCTEXT 키 하나만 바꿈 (`UndoCaptureFail` 겹침 → `UndoStrokeCaptureFail`) — 다시 빌드한 최종 바이너리로 hostsave 10/10 · undo 7/7.
