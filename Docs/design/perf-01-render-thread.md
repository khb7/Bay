# perf-01 게임 화면 프레임 — 렌더 스레드인가 GPU 인가 (2026-12-01)

> **결론: GPU 병목.** #96 의 "렌더 스레드 16.9 ms" 는 대부분 기다리는 시간이었다. GPU 를 혼자 쓴 p2 에서 렌더 스레드 16.4 ms/프레임 중 **12.5 ms 가 대기** (엔진의 occlusion fence 대기 9.6 + 우리 readback 링 대기 2.9), GPU Graphics 큐는 프레임의 **96 %** (격자 ~8.5 + 장면 ~7.1 ms) 를 썼다. 부하 실험도 같은 방향: 바깥 격자 340 → 12.8 m 에 16.44 → 11.84 ms, 해상도 50 % 에 → 14.84 ms. **다음 최적화 대상은 GPU — 격자 셰이더가 GPU 시간의 절반 이상.**
>
> p1 (첫 트레이스) 은 다른 세션의 스윕과 GPU 를 나눠 써 무효 — 아래에 기록만 남긴다.

## 왜 하나

로우 레벨 최적화를 시작하기 전에 지금 게임 화면 프레임을 무엇이 정하는지부터 확인한다. 병목이 어디냐에 따라 손댈 곳이 완전히 달라진다.

| 병목 | 손댈 곳 |
|---|---|
| GPU | 격자 셰이더 (`SandGrid.usf`) · 렌더 설정 (그림자 · 포스트프로세스 · 볼륨 구름) |
| 렌더 스레드 (CPU) | RDG 패스 구성 · CPU 쪽 계산 |

출발점: m3-log #96 게임 화면 (g96, 340 m 바깥 격자) — 평균 프레임 17.16 ms · 렌더 스레드 16.91 · 게임 스레드 1.45 · 격자 GPU 3.33 · "GPU 프레임" 0.03 ms.

## 배경 개념

### 스레드 구조

```
Game Thread  →  Render Thread  →  RHI Thread  →  GPU
(게임 로직)      (그릴 것 정리 · 명령 생성)  (D3D12 API 호출)   (실제 계산 · 그리기)
```

- **Game Thread** — 액터 Tick · 물리 · 입력. Unity 메인 스레드 (`Update`) 에 해당.
- **Render Thread** — 무엇을 어떤 순서로 그릴지 정리하고 GPU 명령을 만든다. 격자 계산 패스를 짜는 `SandGridRun` (`ENQUEUE_RENDER_COMMAND`) 도 여기서 돈다. Unity multithreaded rendering 의 렌더 스레드와 같은 개념.
- **GPU** — 셰이더 실행.

셋이 한 프레임씩 엇갈려 동시에 돌고, **가장 느린 단계가 프레임 시간을 정한다.** GPU 가 느리면 렌더 스레드는 기다린다.

### `stat unit` 의 값

| 표시 | 뜻 |
|---|---|
| Frame | 프레임 전체 벽시계 |
| Game | 게임 스레드가 일한 시간 (`GGameThreadTime`) |
| **Draw** | **렌더 스레드가 일한 시간** (`GRenderThreadTime`). 이름은 옛 "draw thread" 에서 왔다. 엔진이 아는 대기 (게임 스레드 기다림, GPU · present 기다림 등) 는 빼고 집계한다 |
| RHIT | RHI 스레드가 일한 시간 |
| GPU | GPU 가 한 프레임에 쓴 시간 (`RHIGetGPUFrameCycles`) |

Frame 과 가장 가까운 값이 병목이다. **Draw 는 엔진이 대기라고 아는 시간만 뺀다** — 우리 코드가 직접 돌리는 스핀 대기 (`FPlatformProcess::SleepNoStats`) 는 일한 시간으로 들어간다. 우리 로그의 "렌더 스레드" 는 이 Draw 값과 같은 `GRenderThreadTime` 이다 (`SandWaves.cpp` 의 T5 프레임 로그).

### 병목을 가려내는 순서

1. **`stat unit` 숫자 비교** — 대략 판단.
2. **부하 바꾸기 실험** — 확정. GPU 만 가볍게 (`r.ScreenPercentage 50`, 그림자 끔, 바깥 격자 340 → 12.8 m) 해서 프레임이 줄면 GPU 병목, CPU 만 가볍게 해서 줄면 CPU 병목.
3. **Insights 타임라인** — 무엇이 오래 걸리는지. GPU 큐가 빈틈없이 차 있고 CPU 스레드에 대기가 있으면 GPU 병목, GPU 큐에 빈틈이 있으면 CPU 가 일을 늦게 넘기는 것. 대기 구간에 이름 (계측 스코프) 이 있어야 읽힌다.

이 프로젝트에선 1 이 두 군데 어긋나 있다 (아래 "GPU 프레임" 값 · 스핀 대기) — 그래서 "렌더 스레드 병목" 처럼 보였다.

## "GPU 프레임" 0.02–0.03 ms 는 틀린 값

같은 실행 · 같은 프레임에서 우리 코드가 GPU 타임스탬프 쿼리 (`Ts0` → `Ts1`) 로 직접 잰 **안쪽 격자 하나만 3.33 ms**. 프레임 전체 GPU 시간이 그보다 짧을 수 없다 → `RHIGetGPUFrameCycles()` 값은 물리적으로 맞지 않는다.

원인은 미확인. 후보: (a) GPU 프레임 타이밍이 꺼진 `-game` 실행이라 갱신 안 됨, (b) UE 5.8 GPU 프로파일러 구조 변경으로 이 함수가 값을 안 줌. 확인: `-dpcvars=r.GPUStatsEnabled=1` 또는 `stat unit` 을 켜고 같은 값이 수 ms 로 나오는지.

## 측정 p1 (2026-12-01 12:51, **오염됨**)

- 명령: g96 조건 그대로 + 트레이스
  `-game -windowed -resx=1600 -resy=900 -sandwaves -nest -morph -sus -outly=340 -outdy=1 -wavesyn=1 -wavetc=3600 -trace=cpu,gpu,frame,bookmark -statnamedevents -tracefile=Saved/Traces/p1.utrace`
- T5 로그: 평균 20.80 ms · 렌더 스레드 20.49 · 게임 스레드 1.63 · 격자 GPU 3.89 (g96 의 17.16 · 16.91 보다 큼 — 트레이스 부하 + GPU 공유)
- 집계 구간: 트레이스 40–70 s (1439 프레임). 도구 [tools_insights.py](../research/tools_insights.py).

### 렌더 스레드 (ms/프레임)

| 항목 | 시간 | 비고 |
|---|---|---|
| SceneRenderBuilder_Render (장면) | 11.75 | |
| **SandGridRun** (×2, 바깥 · 안쪽) | **8.73** | 계측된 하위 (RDG 실행 · 컴파일 · 배리어) 는 **0.48 뿐** |
| 나머지 | < 0.4 | |

SandGridRun 호출 하나당 중앙값 3.1–3.8 ms, 2878 호출 중 1849 개가 3 ms 넘음. 계측 안 된 ~8.2 ms 의 후보는 [SandGridGpu.cpp:656](../../BeachSimulator/Source/SandGpu/Private/SandGridGpu.cpp) — readback 링 (3 칸) 이 차면 가장 오래된 것이 끝날 때까지 `SleepNoStats(0)` 로 스핀. 이 대기는 엔진이 대기로 모르므로 Draw (`GRenderThreadTime`) 에 들어간다.

### GPU Graphics 큐 (ms/프레임)

| 항목 | 시간 |
|---|---|
| 격자 계산 (SceneRender 밖 RenderGraphExecute) | ~10.0 (바깥 340 m ≈ 6.3 + 안쪽 ≈ 3.9 와 일치) |
| 장면 (Scene) | 7.22 — ShadowDepths 1.96 · PostProcessing 1.76 · VolumetricCloud 0.87 · BasePass 0.52 · DeferredLighting 0.46 · Translucency 0.43 · Velocities 0.25 · 기타 |
| EndDrawingViewport | 평균 1.57 (중앙값 0.19 — 스크린샷 프레임 튐) |

합 ~18.8 / 20.8 ms → Graphics 큐가 프레임의 ~92 % 를 씀. 격자 패스 개별 이름은 GPU 쪽에 없음 (`r.RDG.Events` 꺼짐).

### 왜 무효인가

트레이스 시작 2 분 전 (12:49) 부터 다른 세션 ([해변 추세 분석 및 검증]) 의 `SpikeSweep` 커맨드릿 (`-indy=0.05 -wavetag=cW0.05`, 900 s) 이 같은 GPU 를 쓰고 있었다. 그 실행도 트레이스 구간에서 시뮬 100 s 당 벽시계 68 → 124 s 로 느려짐 — 서로 GPU 를 다퉜다. 비율 · 구조는 참고, 절댓값은 버린다. 13:00 부터 다음 값 (`-indy=0.5`) 이 이어서 돌고 있다.

## 측정 p2 (2026-12-01 14:05, GPU 단독)

- 다른 Unreal 프로세스 없음 확인. 스핀 대기에 `TRACE_CPUPROFILER_EVENT_SCOPE(SandGridWaitRb)` 추가 후 빌드 ([SandGridGpu.cpp:656](../../BeachSimulator/Source/SandGpu/Private/SandGridGpu.cpp)).
- 명령: p1 과 같음 (`p2.utrace`). T5: 평균 16.53 ms · 렌더 스레드 16.22 · 게임 스레드 1.35 · 격자 GPU 4.12.
- 집계 구간: 트레이스 24–54 s (1831 프레임).

### 렌더 스레드 16.38 ms/프레임

| 항목 | 시간 | 성격 |
|---|---|---|
| SceneRender → `UpdatePrimitive` → `LaunchVisibilityTasks` → **`OcclusionSubmittedFence Wait`** (`WaitOnRHIThreadFence`) | **9.58** | 대기 — 지난 프레임 occlusion 쿼리 제출을 RHI 스레드에서 기다림 (GPU 가 밀려 RHI 도 밀림) |
| SceneRender 나머지 (Scene 1.42 등) | ~2.1 | 일 |
| SandGridRun → **`SandGridWaitRb`** | **2.91** | 대기 — readback 링 (3) 이 차서 GPU 완료를 스핀 |
| SandGridRun → RDG 실행 · 그래프 구성 | ~1.25 | 일 |
| WaitForTasks 등 | ~0.4 | |

→ 실제 일 ~4 ms, 대기 ~12.5 ms. 엔진은 두 대기 모두 `GRenderThreadTime` (Draw) 에 넣었다.

### GPU Graphics 큐

스코프가 덮는 시간 15.78 / 16.38 ms (**96 %**). 격자 (SceneRender 밖 RenderGraphExecute) **8.53** · 장면 (SceneRender) **7.12** · EndDrawingViewport 0.12.

## 측정 p3 — 부하 실험 (트레이스 없음, GPU 단독)

`-dpcvars=r.GPUStatsEnabled=1` 공통. 한 가지씩만 바꿈.

| 실행 | 바꾼 것 | 평균 프레임 | 렌더 스레드 | 격자 GPU (안쪽) |
|---|---|---|---|---|
| p3base | 기준 (바깥 340 m · dy 1 m) | **16.44** | 16.12 | 4.11 |
| p3o13 | 바깥 12.8 m (지금 기본값) | **11.84** (−4.60) | 11.53 | 3.77 |
| p3sp50 | `r.ScreenPercentage=50` | **14.84** (−1.60) | 14.52 | 4.13 |

- 기준은 g96 (17.16 / 16.91) 을 대체로 재현.
- GPU 부하만 줄였는데 프레임과 렌더 스레드가 같이 줄었다 → GPU 병목 확정. 렌더 스레드 수치는 GPU 를 따라 움직이는 대기.
- 바깥 격자 340 m 의 프레임 비용 ~4.6 ms. 해상도 비례 장면 비용은 ~1.6 ms (절반 해상도 기준) 로 작다.
- **"GPU 프레임" 은 `r.GPUStatsEnabled=1` 에서도 0.02–0.04** → 후보 (a) 는 아님 (단 이 cvar 적용 줄이 로그에 없어 적용은 간접 확인 — ScreenPercentage 는 프레임 변화로 적용 확인). 원인 미확인으로 남김. 프레임 GPU 시간은 Insights 로 본다.

## 측정 p4 — 격자 GPU 패스별 (2026-12-01 14:42, GPU 단독)

- p2 조건 + `-dpcvars=r.RDG.Events=3,r.GPUStatsEnabled=1` (`p4.utrace` 722 MB). T5: 평균 16.71 ms. 트레이스 40–45 s 만 내보냄 (285 프레임).
- CSV 에는 패스 이름이 "RDGEvent" 로만 나와 (#31 과 같음) `Run()` 의 AddPass 순서로 대응 — [tools_passmap.py](../research/tools_passmap.py). 바깥 = 복사 2 + 서브스텝 26 패스 × k + 꼬리 2, 안쪽 = 앞 4 + 21 × k + 꼬리 2 로 그래프 574 개 중 568 개가 정확히 맞음 (나머지 6 개는 RbW 등 가끔 붙는 패스로 건너뜀). 대응 가정은 durations 모양 (1 스레드 Dt ≈ 2 µs, Clear ≈ 1 µs 위치) 으로 확인.
- 격자 GPU: 바깥 **5.64** ms/프레임 (서브스텝 5.00) · 안쪽 **3.44** (서브스텝 8.14). 합 9.08 (p2 8.53 — 이벤트 부하).

| 패스 | ms/프레임 | 호출당 µs | 메모 |
|---|---|---|---|
| **O.SolveY** (분산 y 줄 풀이, 서브스텝 2 회) | **1.48** | 146 | 같은 칸 수의 SolveX (61 µs) 의 2.4 배. y 줄 340 칸에 1024 스레드 그룹 (`LINE_MAX` 1024 변형 — 64 변형은 ≤ 64 칸만) → 2/3 스레드 놂 · PCR 10 단계. 읽기는 NX 간격 (strided) |
| **I.SedCell** (바닥 적용 · BSort 재정렬) | **0.84** | 103 | 양봉: 72 % 호출이 > 50 µs (평균 141), 나머지 중앙값 4 µs → 재정렬이 거의 매 서브스텝 일어남 |
| **O.EddyY** (와점성 y 줄) | **0.66** | 131 | SolveY 와 같은 구조 (EddyX 55 µs 의 2.4 배) |
| O.SolveX | 0.62 | 61 | |
| O.Update | 0.56 | 55 | |
| O.Disp | 0.45 | 44 | |
| I.Update | 0.38 | 23 | |
| I.FaceX · I.FaceY | 0.35 · 0.34 | 22 · 21 | 합치기 후보 |
| O.FaceX · O.FaceY | 0.33 · 0.33 | 32 · 32 | 합치기 후보 |
| O.EddyX | 0.28 | 55 | |
| O.Break | 0.25 | 49 | |
| I.Level | 0.23 | 14 | case-01 이후 작음 — BSort 읽기 비용은 지금 크지 않음 |
| I.SedBed | 0.23 | 28 | |
| 나머지 25 개 | 각 < 0.2 | | Export 2 개 0.21, Dt · Clear · Inc · 복사 ≈ 1–3 µs |

- **y 방향 줄 풀이 (O.SolveY + O.EddyY) 2.15 ms 가 격자 GPU 의 24 %** — 메모리 후보 1 (strided y 줄) 과 그룹 크기 낭비가 겹친 곳. 바깥 340 m 확장 (#94) 으로 y 줄이 51 → 340 칸이 되며 64 변형에서 1024 변형으로 넘어갔다.
- **y 줄이 느린 원인 (코드 + 숫자 대조)**: `SolveCS` 는 줄 하나 = 그룹 하나 (1024 스레드). 바깥 NX ≈ 836 (길이 209 m / 0.25, fix-list F8 기준 — 로그로 직접 확인은 안 함), NY = 340.
  - x 줄: 그룹 340 개 × 1024 = 스레드 34.8 만, 일하는 스레드 836/1024 (82 %), PCR 10 단계
  - y 줄: 그룹 836 개 × 1024 = 스레드 85.6 만, 일하는 스레드 340/1024 (33 %), PCR 9 단계 + 주기 경계 Sherman–Morrison 장벽 2 개
  - 스레드 수 비 85.6 / 34.8 = **2.46** ↔ 측정 시간 비 146 / 61 = **2.39**. 노는 스레드도 PCR 루프 (단계마다 groupshared 읽기 10 회 · 장벽 2 회) 를 똑같이 돈다 → **시간은 줄 길이가 아니라 띄운 스레드 수에 비례**. strided 전역 읽기는 시작 · 끝에 한 번씩뿐 (중간은 groupshared) 이라 영향은 작은 것으로 본다 (미분리).
  - SM 당 상주 스레드 1536 이라 1024 그룹은 SM 에 하나만 올라감 → y 줄에선 SM 에서 일하는 스레드가 340 개.
- I.SedCell 0.84 ms — BSort 재정렬 문턱 (case-01 의 0.1 mm) 을 부유사 실행에서 거의 매번 넘는 것으로 보임 (미확인).
- FaceX + FaceY 합치기로 줄일 수 있는 건 두 격자 합 최대 ~0.6 ms 수준 (읽기 공유분만) — 위 두 항목보다 작다.

## 변경 c1 — 줄 풀이 512 스레드 변형 (2026-12-01)

- 코드: `GRID_SHADER64` → `GRID_SHADER_LM(클래스, 진입점, LINE_MAX)` 로 일반화, `FSandGridSolve512CS` · `FSandGridEddy512CS` 추가. 선택 순서 ≤ 64 → 64 · (x 줄 > 1024 또는 `-forcelong`) → Long · ≤ 512 → 512 · 나머지 1024 (Long 을 512 앞에 둬 `-forcelong` 동작 그대로). 셰이더 본문은 안 바꿈.
- **결과 동일성 ✔**: `SpikeSweep -gridwaves -nest -outly=340 -outdy=1 -morph -sus -wavesecs=60` 변경 전 (s512a) · 후 (s512b) 출력 8 개 (`waves_*.csv` · `_bed` · `_diag` · `_diago` · `_prof` · `_ry` · `_vort` · `_row.bin`) **바이트 단위로 같음**. 그룹 크기 밖 행은 단위 행이라 PCR 결과가 같아야 맞다.
- **비용 (`-puretime -wavesecs=30`, 같은 조건)**:

| | 변경 전 t512a | 후 t512b · t512b2 |
|---|---|---|
| 바깥 GPU ms/프레임 (서브스텝 5.1) | 6.41 | **5.14 · 5.17** (−1.25) |
| 안쪽 GPU | 2.35 | 2.42 · 2.37 |
| 프레임당 벽시계 | 9.23 | 7.95 · 7.99 |

  기대치: p4 의 O.SolveY + O.EddyY 2.15 ms 가 띄운 스레드 수에 비례하면 절반 → −1.07 ms. 측정 −1.25 로 비슷 (변경 전은 1 회만 측정).
- **게임 화면 (p3base 조건, 트레이스 없음)**: 평균 프레임 16.44 → **15.24 ms** (−1.20) · 렌더 스레드 16.12 → 14.92.
- 지금 기본값 (바깥 12.8 m, y 줄 51 칸) 은 64 변형 그대로라 영향 없음. 340 m 를 기본으로 쓸 때 효과.

## 측정 p6 — SedCell 재정렬은 몇 칸 · 어디서 (2026-12-01)

- 코드: `SedCellCS` 가 칸별 `(Δb ≠ 0 호출 수, BSort 재정렬 수)` 를 `SortCnt` (uint2) 에 셈 — `-seddiag` 일 때만. 커맨드릿이 끝에 `_sortcnt.csv` (x 열마다 처음 바닥 · 합) 와 로그 요약. 꺼져 있을 때 결과 바이트 동일 ✔ (s512b vs s512c, 출력 8 개).
- 실행: `-gridwaves -nest -outly=340 -outdy=1 -morph -seddiag -wavesecs=120`, 부유사 켬 (sc1) · 끔 (sc0). 서브스텝 합 ~58 500.

| | sc1 (부유사) | sc0 (소류사만) |
|---|---|---|
| 서브스텝당 Δb ≠ 0 칸 | 56 457 | 35 905 |
| **서브스텝당 재정렬 칸** | **250** (전체 172 032 의 0.15 %) | 48 |
| 한 번이라도 재정렬한 칸 | 109 357 | 108 892 |

재정렬 위치 (x 열의 처음 바닥 높이 구간별):

| b0 (m) | sc1 재정렬 | sc0 |
|---|---|---|
| −3 ~ −1 | 0.4 % | 1.3 % |
| −1 ~ −0.3 | 9.5 % | 16.2 % |
| **−0.3 ~ 0 (물가)** | **33.9 %** | 37.0 % |
| **0 ~ 0.5 (swash)** | **53.6 %** | 44.2 % |
| 0.5 ~ 1 | 2.6 % | 1.3 % |

- **재정렬 칸 수는 적다 (서브스텝당 250).** 그런데 p4 에서 SedCell 호출의 72 % 가 ~140 µs, 나머지는 ~4 µs. → 비용은 칸 수가 아니라 **재정렬 한 번의 지연**. GPU 패스 시간은 가장 늦은 warp 가 정하고 (case-01 의 LevelCS 와 같은 구조), 재정렬하는 스레드 하나가 64 표본을 처음부터 삽입 정렬 (평균 ~1000 번 이동) 하며 매번 GPU 메모리의 `BSort` 를 직접 읽고 쓴다 — 의존된 전역 메모리 접근이 줄줄이 이어져 ~140 µs.
- **재정렬의 88 % 가 물가 · swash (b0 −0.3 ~ 0.5 m)** — `LevelCS` 가 표를 실제로 쓰는 곳이고, 바닥이 가장 빨리 변하는 곳. 문턱 (0.1 mm) 을 키우면 정확히 그곳 정확도가 떨어진다 → 문턱 조정은 후순위.
- 재정렬 끈 하한은 따로 안 잼: p4 에서 재정렬 없는 호출이 ~4 µs 이므로 SedCell 하한 ≈ 0.03 ms/프레임 (지금 0.84).
- 방향: 재정렬 한 번을 빠르게 (결과 바이트 동일). 후보 ① 정렬을 groupshared 에서 (그룹 64 스레드 × 64 표본 = 16 KB) 하고 마지막에 한 번 씀 — 간단. ② 재정렬 칸 목록 + 칸 하나를 64 스레드가 순위 정렬 (각 스레드가 자기 표본보다 작은 개수를 세어 그 자리에 씀) — 더 빠르나 목록 · 간접 dispatch 가 필요.

## 변경 c2 — SedCell 재정렬을 groupshared 에서 (2026-12-01)

- 코드: `SedCellCS` 의 삽입 정렬을 `groupshared float SortS[64 * 64]` (스레드 t 의 표본 n = `SortS[n * 64 + t]`, 뱅크 분산) 에서 하고 끝에 `BSortRW` 로 64 개 한 번에 씀. 알고리즘 · 순서 그대로.
- **결과 동일성 ✔**: s512c vs s512d (60 s, 출력 8 개) 바이트 동일.
- **패스 (p7 트레이스, p4 와 같은 조건 · 같은 구간)**:

| | p4 (변경 전) | p7 (c1 + c2) |
|---|---|---|
| I.SedCell ms/프레임 | 0.84 | **0.56** (−0.28) |
| 재정렬 있는 호출 (> 15 µs) 비율 · 중앙값 | 72 % · 141 µs | 83 % · **77 µs** |
| 재정렬 없는 호출 중앙값 | 4.1 µs | **9.2 µs** (늘어남) |
| O.SolveY 호출당 (c1 확인) | 146 µs | **69 µs** |

  재정렬 한 번은 ~1.8 배 빨라졌지만, 재정렬 없는 경로가 느려졌다 — 그룹당 16 KB groupshared 로 SM 에 올라가는 그룹 수 (occupancy) 가 줄어든 탓으로 추정 (미확인).
- **전체 숫자로는 잘 안 보임**: `-puretime` 안쪽 GPU 2.42 · 2.37 → 2.36 · 2.35 ms (−0.04, 기대 ~−0.27 과 다름 — 원인 미확인). 게임 화면 (트레이스 없음) 평균 15.24 (p5) → 15.22 · 15.43 ms (차이 없음, 두 번 사이 변동 0.2), 안쪽 격자 GPU 4.39 → 4.03 · 4.04.
- 판단: 결과 동일 · 해당 패스는 줄었으므로 유지. 재정렬 한 번이 아직 77 µs 라 패스를 붙잡는 구조는 그대로 — 후보 ② (칸 하나를 64 스레드가 순위 정렬, SedCell 본 패스에서 groupshared 제거) 가 남음.

## 변경 c3 — SedCell 재정렬을 칸 목록 + 순위 정렬로 (2026-12-01)

- 코드: `SedCellCS` 는 재정렬할 칸의 표본 64 개를 **정렬 없이** 칸 자리 (`BSortRW[k·64 + n]`) 에 쓰고 칸 번호를 목록에 올림 (`InterlockedAdd` 개수 + `SortListRW`). 이어서 `AddIndirectArgsSetupCsPass1D` (그룹 수 = 개수) → `SortRankCS` 간접 dispatch: 칸 하나 = 그룹 하나 (64 스레드), 표본을 groupshared 로 읽고 장벽 뒤 각 스레드가 "자기보다 작은 수 + 같은 값 중 앞 번호 수" 자리에 씀 (안정 정렬 = 예전 삽입 정렬과 같은 배열). c2 의 groupshared 16 KB 는 걷어냄. 세 호출 자리 (스탬프 · 구조물 · 모래) 모두 `AddSedCell` 로.
- **처음 시도는 결과가 달랐다** (s512e: `waves.csv` · `_bed` · `_prof` DIFF). `SortRankCS` 가 표본 높이를 직접 계산했는데, 예전 코드는 n 이 상수로 펼쳐진 반복이라 계수 (1−u)(1−v) 등이 컴파일 때 정해짐 — 실행 중 계산과 비트가 다른 것으로 보고, 표본 계산을 SedCell 에 (예전 식 그대로) 남기고 SortRank 는 자리만 바꾸게 고침 → **s512f 출력 8 개 바이트 동일 ✔** (원인 가설이 맞았다는 확인이기도 함).
- **패스 (p9 트레이스, p4 · p7 과 같은 조건 · 구간)**:

| | p4 (원래) | p7 (c2) | p9 (c3) |
|---|---|---|---|
| SedCell 관련 합 ms/프레임 | 0.84 | 0.56 | **0.15** (SedCell 0.063 · SortRank 0.040 · 간접 인자 0.039 · 개수 지우기 0.009) |
| SedCell 호출당 | 103 µs | 66.5 µs | **7.5 µs** |
| 안쪽 그래프 ms/프레임 | 3.44 | 3.26 | **2.78** |

- `-puretime` 안쪽 GPU: 2.36 · 2.35 (c2) → 2.30 · 2.33 ms — 패스 측정만큼 안 줄어듦. 커맨드릿 (`-gridwaves`) 과 게임 화면의 파 조건이 달라 재정렬 빈도가 다를 수 있음 (미확인).
- **게임 화면 (트레이스 없음)**: 안쪽 격자 GPU 4.03 · 4.04 → **3.30 · 3.25 ms** (−0.75). 그런데 평균 프레임은 15.22 · 15.43 → **15.09 · 15.25** (−0.15, 측정 변동 0.2 안). → 안쪽 격자가 줄어든 만큼 프레임이 줄지 않는다. 프레임이 GPU 작업의 단순 합이 아니거나 (겹침 · 다른 대기), 격자 타임스탬프 구간에 다른 작업이 섞였을 수 있음 — **다음에 확인할 것**.
- 집계 도구: `tools_passmap.py --c3` (안쪽 서브스텝 24 패스).

## 확인 p11 — 격자 절감이 프레임에 이어지나 (2026-12-01)

- **GPU 는 여전히 95 % 바쁨** (p4 · p7 · p9 모두, 0.5 ms 넘는 빈틈은 프레임당 0.5 ms). 프레임은 GPU 작업 합을 따라간다.
- p7 → p9 GPU 항목별: 안쪽 격자 **−0.47** · 바깥 +0.03 · 장면 **+0.23** — 장면 증가는 PostProcessing 안 `CompositeDebugPrimitives` 0.21 ms (p4 · p7 은 0). 이건 **마우스가 모래 위에 있을 때 그려지는 브러시 커서 원** (`SandWaves.cpp` `DrawDebugCircle`, SDPG_Foreground). 자동 측정 중 마우스 위치에 따라 생겼다 없어지는 잡음이었다 — 클릭하면 도구가 물리까지 바꿀 수 있었음.
- 수정: 자동 측정 (`-sandwavesshot`) 에선 마우스를 보지 않음 (`UpdateTools` 의 마우스 분기를 `ShotPath.IsEmpty()` 일 때만).
- **깨끗한 비교** (마우스 무시 · 트레이스 없음 · 같은 조건 3 회씩, c2 는 셰이더와 `SandGridGpu.cpp` 만 f397f0b 로 잠시 되돌려 빌드):

| | 평균 프레임 ms | 평균 |
|---|---|---|
| c2 (q2a–c) | 15.58 · 15.61 · 15.58 | **15.59** |
| c3 (q3a–c) | 15.15 · 15.27 · 15.32 | **15.25** (−0.34) |

  → 격자 절감은 프레임에 이어진다 (패스 측정 −0.47 중 −0.34). 앞의 "−0.15 (변동 안)" 은 커서 잡음 탓.
- 덧: T5 로그의 "격자 GPU" 는 마지막 readback 한 값 (`LastGpuMs`) 이라 실행마다 3.66–4.01 처럼 흔들림 — 평균이 아님.

## 남은 일

1. ~~계측 스코프~~ (p2 완료) · ~~GPU 단독 재측정~~ (p2) · ~~부하 실험~~ (p3).
2. `GRenderThreadTime` 이 대기를 포함한다 → T5 로그의 "렌더 스레드" 는 병목 판정에 쓰지 않는다. 프레임 GPU 시간을 로그에 남길 방법 (`RHIGetGPUFrameCycles` 대체) 은 미정.
3. 격자 GPU ~8.5 ms 의 패스별 내역 — `r.RDG.Events=3` 로 GPU 패스 이름을 켜고 트레이스 (m3-log #31 방식).
4. 그다음 — Nsight Graphics GPU Trace 로 격자 셰이더 (occupancy · 메모리 대역폭) 와 장면 비용 (그림자 · 포스트프로세스 · 볼륨 구름).
5. 격자 셰이더 메모리 접근 후보 (코드 읽기로 찾음, 미측정 — 4 에서 패스별 메모리 처리량 · 캐시 적중률로 확인):

| 위치 | 의심 |
|---|---|
| y 방향 줄 풀이 (`SolveCS` · `EddyCS`, `LineAxis=1`) | 스레드 t 가 `Idx(Line, t)` → 옆 스레드끼리 NX 칸 간격 (strided) |
| `LevelCS` 의 `BSort` (`SandGrid.usf:174`) | 칸마다 표본 64 개 연속 → 반복 한 번에 옆 스레드끼리 256 B 간격. 안쪽 표 44 MB |
| `float4` 상태 (AoS) | `DrainCS` 처럼 `.x` 만 쓰는 패스도 16 B 를 읽음 |
| `BCell` 반복 계산 | 칸 하나에 `BCorner` 8 번, 여러 패스가 칸마다 다시 |
| 스텐실 패스 | groupshared 타일 없이 이웃을 매번 L1/L2 에서 |
| 패스 수 | 서브스텝마다 십여 개 패스가 각자 격자 전체를 읽고 씀 (fusion 후보) |

이미 하고 있는 것: 행 우선 `Idx = j·NX + i` + 8×8 그룹 (2D 패스 coalesced) · PCR 은 groupshared · `IncTab` half 압축 · 입사파 줄마다 한 번 (`IncCS`).

## 실행 기록 · 파일

- 트레이스: `BeachSimulator/Saved/Traces/p1.utrace` (92 MB) · 내보낸 CSV `p1_rt.csv` · `p1_rhi.csv` · `p1_gpu.csv` · `p1_gt.csv` · `p1_threads.csv` (Saved, git 밖)
- 로그: `BeachSimulator/Saved/Logs/p1.log`
- Insights 내보내기는 bash 에서 직접 부르면 명령이 실행되지 않음 — PowerShell `Start-Process -Wait` 로 불러야 파일이 생김.
