# swash zone

> [← 용어집](../glossary.md) › [5. 해변](../glossary.md#5-해변)

파도가 밀려왔다 빠지는 물가 구역. 부서진 파([bore](bore.md))가 물가에 닿은 뒤 모래 위로 얇게 올라갔다 내려오는 띠.
- **오름 (uprush)**: 밀려 올라감 — 물이 육지 쪽으로 가다 멈추는 순간 (반전) 까지
- **내림 (backwash)**: 빠져나감 — 반전 뒤 다시 바다 쪽으로 흘러내림

## 한 사이클

```
bore 붕괴 → 오름 (감속) → 반전 (u = 0, 처오름 최고점) → 내림 (가속) → 다음 bore 와 충돌
```

1. **bore 붕괴**: 물가에서 bore 가 무너지며 위치에너지 → 운동에너지. 속도 최대 (이론 끝 속도 2√(g·h_b), Shen & Meyer 1963).
2. **오름**: 중력 + 바닥 마찰로 계속 감속.
3. **반전**: 최고점 = [처오름 (runup)](runup.md).
4. **내림**: 중력으로 가속, 물은 점점 얇아짐 (끝에서 1–2 cm).

## 오름 vs 내림

| | 오름 | 내림 |
|---|---|---|
| 흐름 | **감속** | **가속** |
| 지속 | 짧음 | 김 (Tb/Tu ≈ 1–2) |
| 물 두께 | 앞이 두꺼운 bore 머리 | 얇아지는 sheet |
| 난류 | bore 붕괴 난류가 같이 올라옴 | 바닥 [경계층](boundary-layer.md) 에서만 |
| 부유사 | 이미 떠 있는 모래를 싣고 옴 (SSC 46–108 % 큼, Puleo) | 바닥에서 새로 일으켜야 함 |
| [침투](infiltration-exfiltration.md) | 스며들며 퇴적 | 남은 물이 줄어 약해짐 |

**같은 유속이라도 오름이 모래를 더 옮긴다** — Masselink & Hughes 1998: [energetics 수송식](energetics-transport.md) 비례상수 오름 ≈ 내림 × 2.
잔잔한 날엔 오름 우세 → 앞면이 가팔라지고 berm 이 쌓인다. 폭풍엔 내림 우세 → 깎인다.

## 우리 모델에서

- x+ = 바다쪽 → **hu < 0 오름 · hu > 0 내림**.
- [NLSW](nlsw.md) (깊이 평균) + 순간 u 기반 수송 → 같은 |u| 면 오름 = 내림 취급. 내림이 더 길어서 순수송 바다쪽 → 윗 swash 침식 (T1).
- 자세한 현황: [swash-overview.md](../swash-overview.md).

---

**관련 문서** — [NLSW (비선형 천수 방정식, NSWE)](nlsw.md) · [bore (단파, 부서진 파)](bore.md) · [energetics 수송식 (Bagnold · Bailard)](energetics-transport.md) · [경계층 (boundary layer)](boundary-layer.md) · [소류사 vs 부유사 (bedload / suspended load)](sediment-transport-modes.md) · [처오름 (runup, R) ★](runup.md) · [침투 / 유출 (infiltration / exfiltration)](infiltration-exfiltration.md)
