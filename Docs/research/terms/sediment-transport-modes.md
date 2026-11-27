# 소류사 vs 부유사 (bedload / suspended load)

> [← 용어집](../glossary.md) › [5. 해변](../glossary.md#5-해변)

물이 모래를 옮기는 두 방식.

| | 소류사 (bedload) | 부유사 (suspended load) |
|---|---|---|
| 모양 | 바닥을 구르고 튀며 이동 | 물속에 떠서 흐름과 같이 이동 |
| 반응 | 순간 유속에 즉시 | 늦다 — 뜨는 데 · 가라앉는 데 시간 ([침강속도](settling-velocity.md)) |
| 대표 식 | **MPM** (Meyer-Peter & Müller 1948) | 평형 농도 C_eq + 이류 · 침강 |

## 소류사 — MPM 식
```
q* = 8 (θ − θ_cr)^1.5     (θ > θ_cr 일 때)
```
θ = [Shields 파라미터](shields-parameter.md), θ_cr ≈ 0.047.
⚠ 여기 **MPM 은 Meyer-Peter & Müller**. 입자법 [MPM (Material Point Method)](mpm.md) 과 다르다.

## 부유사 — 평형 농도로 끌려가는 농도
```
∂(hC)/∂t + ∂(huC)/∂x = w_s · (C_eq − C)
```
- C_eq: 지금 흐름이 띄울 수 있는 농도. C < C_eq 면 바닥에서 연행 (침식), C > C_eq 면 침강 (퇴적).
- 이류 항 때문에 **어디서 뜬 모래가 다른 곳에 떨어진다** — 오름이 아래에서 띄운 모래를 위에 내려놓는 게 이것.
- 우리 `-susasym=2`: [swash](swash-zone.md) 내림에서만 C_eq ÷ 2.

## 바닥이 바뀌는 건
두 수송량의 공간 차이 → [Exner 식](exner-equation.md).

---

**관련 문서** — [Exner 식 (바닥 질량 보존)](exner-equation.md) · [MPM (Material Point Method)](mpm.md) · [Shields 파라미터](shields-parameter.md) · [energetics 수송식 (Bagnold · Bailard)](energetics-transport.md) · [swash zone](swash-zone.md) · [침강속도 (settling velocity, w_s)](settling-velocity.md)
