# bore (단파, 부서진 파)

> [← 용어집](../glossary.md) › [7. 파도](../glossary.md#7-파도)

쇄파 뒤 파 앞면이 **계단처럼 물 높이가 뚝 바뀌는 벽**이 되어 전진하는 것. "움직이는 도수 (hydraulic jump)".
흰 거품 띠 (surf zone 의 흰 물결) 가 바로 bore.

- **어디서**: [수심 제한 쇄파](depth-limited-breaking.md) 뒤 ~ 물가 사이 (surf zone).
- **에너지**: 앞면에서 난류로 소산 → 파고가 수심에 비례해 줄어든다 (Hs/h ≈ 0.4–0.5 로 포화).
- **물가에서**: 무너지며 [swash](swash-zone.md) 오름을 시작. 붕괴 난류 · 부유사를 오름물에 실어 올린다.

## 수치적으로

[NLSW](nlsw.md) 에서 bore 는 **충격파 (shock)** — 유한체적 + Riemann solver 가 저절로 잡고, 앞면의 에너지 손실도 자동으로 들어간다.
분산이 있는 Boussinesq 식은 bore 를 스스로 못 만들어서 쇄파 판정 · 와점성 ν 같은 보정이 필요 — 우리가 쇄파대 안쪽을 NSWE 로 바꾼 이유 (커밋 696ee6e).

---

**관련 문서** — [NLSW (비선형 천수 방정식, NSWE)](nlsw.md) · [swash zone](swash-zone.md) · [수심 제한 쇄파 ★](depth-limited-breaking.md)
