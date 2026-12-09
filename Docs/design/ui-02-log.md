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
