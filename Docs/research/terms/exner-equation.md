# Exner 식 (바닥 질량 보존)

> [← 용어집](../glossary.md) › [5. 해변](../glossary.md#5-해변)

**들어온 모래보다 나간 모래가 많으면 바닥이 낮아진다.** 지형 변화 (morphodynamics) 의 기본식.

```
(1 − p) · ∂b/∂t = −∂q/∂x
```
b 바닥 높이 · q 수송량 (m²/s, [소류 + 부유](sediment-transport-modes.md)) · p [공극률](porosity.md) (~0.4).

- q 가 바다쪽으로 갈수록 커지면 (∂q/∂x > 0, x+ = 바다쪽) → 그 자리는 깎인다.
- **수송량 자체가 아니라 기울기가 지형을 바꾼다** — 순수송이 바다쪽이어도 고르면 지형은 안 바뀐다.
- morfac: ∂b/∂t 에 배수를 곱해 긴 시간 변화를 짧게 돌리는 가속 (우리 기본 10).

게임 개발 관점: [hydraulic erosion](hydraulic-erosion.md) 의 "흙을 집고 내려놓기" 를 플럭스 차이로 쓴 것.

---

**관련 문서** — [공극률 φ (porosity) ★](porosity.md) · [소류사 vs 부유사 (bedload / suspended load)](sediment-transport-modes.md) · [수력 침식 (hydraulic erosion)](hydraulic-erosion.md)
