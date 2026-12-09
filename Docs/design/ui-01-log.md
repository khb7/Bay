# ui-01 작업 기록

## ui-01a t3 — UI 비용 (참고용 (동시 작업 중 측정, Task 7 에서 다시 잼))

> 같은 PC 에서 다른 세션이 GPU 시간 실험을 돌리는 중에 잰 값이라 흔들림이 크다. 판정 (≤ 0.3 ms, 반목표 "프레임 예산") 은 Task 7 에서 다시 잰 값으로 한다 (Ruling R6).

- 명령: `UnrealEditor.exe <uproject> -game -windowed -resx=1280 -resy=800 -sandwaves -nest [-noui] -uiscript=perf -log=perf-N.log`
- `-uiscript=perf`: 10 s 기다린 뒤 60 s 동안 프레임마다 `GGameThreadTime` · `RHIGetGPUFrameCycles()` 평균 → 로그 `UIPERF` 줄.
- 순서 UI 켬 / -noui 번갈아 2 번씩 (빌드 = t3 커밋 직전 작업 트리).
- -noui 쪽은 SandWaves 디버그 글자 (`Bay.DevHud` 자동 = 1) 가 켜져 있다 — "UI 켬 = HUD, 끔 = 예전 화면" 비교.

| # | 실행 | 프레임 | 벽 ms | 게임 스레드 ms | GPU ms |
|---|---|---|---|---|---|
| 1 | UI 켬 | 9429 | 6.363 | 1.295 | 5.475 |
| 2 | -noui | 9731 | 6.166 | 1.229 | 5.285 |
| 3 | UI 켬 | 9427 | 6.364 | 1.337 | 5.478 |
| 4 | -noui | 9390 | 6.389 | 1.292 | 5.506 |

- 평균: UI 켬 게임 스레드 1.316 + GPU 5.477 = 6.793 ms · -noui 1.261 + 5.396 = 6.656 ms → **차 +0.14 ms** (게임 스레드 +0.06 · GPU +0.08). -noui 두 번의 GPU 가 5.29 / 5.51 로 0.22 ms 흔들려 차보다 흔들림이 크다.

## ui-01a t7 — 최종 시험 (커밋 직전 빌드, 1280×800 창)

### 시험 결과

| 시험 | 결과 |
|---|---|
| `-run=SpikeSweep -uitest` | 13 항목 PASS · 실패 0 · exit 0 |
| `-uiscript=device` · `press` | 3/3 · 3/3 (`-sandwaves -nest`) |
| `-uiscript=tools` · `hud` · `wheel` | 4/4 · 5/5 · 5/5 |
| `-uiscript=pause` · `persist` | 10/10 · 2/2 (끝난 ini: TextScale 1.0 · bSeenCameraHint False) |
| `-uiscript=title` (플래그 없음) · `flagtitle` | 7/7 · 2/2 |
| 바이트 비교 (`-gridwaves -AllowCommandletRendering -nest -outly=340 -outdy=1 -morph -sus -wavesecs=60`) | MeshRuns 8/8 기준과 같음 |
| `-wavetooltest` "T6 도구" 줄 | `파냄 50.0 L · 쌓음 8.4 L · 손 41.6 L · 부은 물 24.1 L` — 기준과 글자 같음, 컨트롤러 = 보통 PlayerController |
| `-sandplay -sandplayshot` | 18 s 안에 스스로 종료, UI 루트 · HUD 로그 없음, 컨트롤러 = 보통 PlayerController (예전 폴링 경로), T5 줄 정상 |

- `device` · `press` 는 플래그 없이 돌리면 타이틀이 입력을 막아 FAIL — 해변 플래그를 붙여 돌린다 (시험 설계상 정상).
- 최종 빌드 전에 `BayToolWheel.cpp` 의 `SlotHasAvailable` 가 `BayHud.cpp` 와 이름이 겹쳐 (unity 빌드) 컴파일 오류가 났다 → `WheelSlotHasAvailable` 로 이름만 바꿈.
- 손 확인 (마우스 · 실제 패드) 은 사람 몫 — 아래 미결.

### UI 프레임 비용 (≤ 0.3 ms 판정) — 깨끗하게 쟀음

- 조건: 1280×800 창, `-game -sandwaves -nest -uiscript=perf` (10 s 뒤 60 s 평균), UI 켬 / `-noui -ExecCmds="Bay.DevHud 0"` 번갈아 2 번씩. 각 실행 앞뒤로 다른 UnrealEditor 프로세스 0 개 확인 (겹침 없음). 같은 빌드 · 같은 창.

| # | 실행 | 프레임 | 벽 ms | 게임 스레드 ms | GPU ms |
|---|---|---|---|---|---|
| 1 | UI 켬 | 9496 | 6.318 | 1.263 | 5.432 |
| 2 | -noui | 9607 | 6.245 | 1.116 | 5.393 |
| 3 | UI 켬 | 9695 | 6.188 | 1.299 | 5.300 |
| 4 | -noui | 9598 | 6.251 | 1.124 | 5.404 |

- 평균: UI 켬 게임 스레드 1.281 + GPU 5.366 = 6.647 ms · -noui 1.120 + 5.399 = 6.519 ms → **차 +0.13 ms** (게임 스레드 +0.16 · GPU −0.03). **판정 ≤ 0.3 ms: PASS.**
- 실행 간 흔들림: -noui 쪽 게임 스레드 0.008 · GPU 0.011 ms, UI 쪽 게임 스레드 0.036 · GPU 0.132 ms. 차 (+0.13) 는 -noui 흔들림보다 크고 UI 쪽 GPU 흔들림과 비슷하다 — 게임 스레드의 +0.16 이 실제 UI 비용 (HUD 틱 · 슬레이트) 으로 보이고 GPU 차는 잡음 안.
- t3 참고값 (+0.14, 동시 작업 중) 과 같은 자리.

### 스크린샷 (`.superpowers/sdd/ui-01-impl/shots-final/`, 1280×800)

title.png · hud_shovel.png · hud_form.png · wheel.png · pause.png · pause_pad.png · settings_scale150.png (글자 1.5 배) · settings_controls.png · confirm.png · hud_scale150.png · hud_remap_g.png · title_confirm.png · title_back.png · camera_hint.png · camera_hint_pad.png · camera_hint_gone.png · tools.png · device.png · hud_persist150.png

## 미결 (사람 · 다음 단계)

1. **손 확인 (마우스 · 실제 패드)** — 파기 · 쌓기 · 물, 가운데 끌기, 휠 반지름, 패드 스틱 · RT/LT · LB/RB · 원형 메뉴 (Y + 오른 스틱) 의 손맛. 자동 시험은 Slate 주입이라 실제 패드 데드존 · 감도는 못 본다. 키 배치 (특히 패드: 원형 메뉴 = Y, 빠르게 = L3, 브러시 = 십자 좌/우) 의견도 여기.
2. **원형 메뉴 마우스 감도는 임시값** — 짧은 변의 15% 가 길이 1 (800 에서 48 px). 손맛 판정 필요. 오른 스틱은 데드존 modifier 없이 0.4 문턱만.
3. **1280×800 레터박스** — SandWaves 카메라의 화면비 고정 때문에 위아래 검은 띠가 생기고 HUD 가 그 안쪽 (16:9) 에 붙는다. Deck 16:10 에서 HUD 가 띠 안에 들어옴. 카메라 쪽 결정 필요.
4. **멀티 일시정지 의미** — 멈춤 동안 `Net` 이 원격 도장을 계속 받고 카메라도 돈다 (시뮬 상태만 안 바뀜). 멀티에서 누가 멈추는지 정해야 함 (mp 쪽).
5. **`-game -sandsurfacetest`** 가 지금 타이틀 (입력 막음) 을 받는다 — `BayShouldShowUI` 제외 목록에 추가해야 함.
6. **조작 재지정**: 키 겹침 검사 없음 (같은 키를 두 동작에 줄 수 있음), 스틱의 디지털 방향도 묶을 수 있음, 재시작 뒤 재지정 읽기는 스크립트로 안 봄 (글자 크기만 persist 로 확인). Pause (Esc · Menu) 는 재지정 불가.
7. PIE 에서는 UI 가 안 뜬다 (`-game` 만). HUD 힌트의 재지정 글자는 짧은 이름 (그림 아이콘은 ui-03).
8. 알려진 작은 것들: 카메라 처음 안내가 hud · wheel · pause 스크린샷에 같이 찍힘, 패드 드리프트가 처음 안내를 꺼 버릴 수 있음 (Move 데드존), "새 해변" 은 플래그 실행의 장면 인자를 버림, 해변을 다시 열 때 `SyncPoint` ensure 가 찍힘 (이전부터), `-sandplay` 첫 실행은 worktree 마다 바닥 캐시 ~5 분 (회귀 아님).

## 최종 리뷰 수정

최종 리뷰 (`.superpowers/sdd/ui-01-impl/final-review-report.md`) 의 I1 · I2 · M1 · M3 · M4 · M7 를 고침.

- **I1**: `BayShouldShowUI` 에 `-sandsurfacetest` 제외 + 규칙 주석 ("월드 서브시스템이 명령줄 플래그로 켜지는 개발 경로는 UI 없음"). `-uitest` ShouldShowUI 표에 `-sandsurfacetest -sandsim` → false 행.
- **I2**: `BayGlyph` 에 `Back` 행 (Esc / B). `UBayWidget::SetCloseHint` 가 "{0} 닫기" 를 만들고 활성인 동안 `OnDeviceChanged` 로 다시 씀 (HUD 와 같은 경로). 일시정지 · 설정 화면에 적용 (키 잡기 안내는 그대로).
- **M1**: `ABayPlayerController::EndPlay` 에서 `UnregisterInputMappingContext(InputSet->Game)` — 등록과 짝.
- **M3**: 패드 Start (`Gamepad_Special_Right`) 가 일시정지 메뉴를 닫음 (`NativeOnPreviewKeyDown`, 반복 무시).
- **M4**: README 표 — L3 = 카메라만 (세기는 트리거 깊이), 도구 고르기를 "직접 (1–6)" / "차례로 (LB/RB)" 로 나눔.
- **M7**: `BayUIScript.h` FromAbs/ToAbs 주석 바로잡음, `BayHud.cpp` 생성자 주석 고침. 파일 분리는 안 함.
- 미결 5 (`-sandsurfacetest`) 는 I1 로 닫힘.

시험 (시나리오에 추가: `PauseHintKeyboard` · `PauseHintPad` · `PadStartCloses`)

| 항목 | 결과 |
|---|---|
| 빌드 | 성공 |
| `-uitest` | 전부 PASS (ShouldShowUI 새 행 포함), 실패 0 |
| `-uiscript` pause · title · hud · device · persist | 13/13 · 7/7 · 5/5 · 3/3 · 2/2 |
| 바이트 비교 (MeshRuns) | 8/8 기준과 같음 |
| `-wavetooltest` "T6 도구" 줄 | 기준과 글자 같음 |

ui-02 로 이월 (이번에 안 고침)
- **M2**: 재지정이 재시작 뒤에도 읽히는지 `persist` 시나리오에 추가 (1 회차 Primary→G 저장 / 2 회차 `BayCurrentKey == G`).
- **M5**: `GameUserSettingsClassName` 교체로 옛 `[/Script/Engine.GameUserSettings]` 값을 안 읽음 — 머지 뒤 master 에서 `-sandwavesshot` 한 번을 perf-01 기준과 대조.
- **M6**: `IBaySimSource` 날 포인터를 `TWeakObjectPtr` / `TWeakInterfacePtr` 로 (저장 · 불러오기가 월드 수명 밖 콜백을 만들기 전에).

## master 병합 (2026-12-09, b808b16)

ui-01a (+ 그 밑의 mp-01) 을 master (M5 E1 조석 · M5 T1 삽 모양 파기 · perf-01 까지) 에 합침. 충돌 4 곳 — 병합 커밋 메시지에 풀이.
- Tick: 일시정지 `bRun` 안에 E1 시계 Advance · SetTide → 메뉴가 떠 있는 동안 조석 시계도 멈춤.
- SandGridGpu 시간 버퍼: perf-01 넘김 (TimeAddCS) 경로 / 예전 복사 경로 어느 쪽이든 그 뒤에 늦은 접속 SetT 가 [2] 를 덮음.

| 시험 (병합 빌드) | 결과 |
|---|---|
| `-uitest` | 13/13 PASS |
| `-uiscript` device · press · tools · hud · wheel · pause · persist · flagtitle (`-sandwaves -nest`) · title | 3 · 3 · 4 · 5 · 5 · 13 · 2 · 2 · 7 — 전부 PASS |
| `-gridwaves -tidetest` | 물가 최대 6.55 m/h (6.58) · 평균 4.19 · 수위 1.3 mm — m5-log E1 과 같음 |
| `-wavetooltest` | 파냄 22.6 · 쌓음 8.4 · 손 14.2 · 물 24.1 L — m5-log T1 과 같음 |
| `-nettest -AllowCommandletRendering` | 20/20 PASS. 이 플래그 없이 돌리면 GPU 시험 (GpuBedRoundTrip) 에서 RHIContext 단언으로 죽음 — mp-01-impl 의 명령에 플래그 추가 |

- 안 돌린 것: 측정 출력 바이트 비교 8 개 (병합 전 master 빌드가 기준이라 따로), mp-01 V1–V4 (창 여러 개).

