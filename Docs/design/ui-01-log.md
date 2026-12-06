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
