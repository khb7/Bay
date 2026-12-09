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
