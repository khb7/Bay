# NLSW (비선형 천수 방정식, NSWE)

> [← 용어집](../glossary.md) › [6. 수치해석 / 시뮬레이션 기법](../glossary.md#6-수치해석--시뮬레이션-기법)

Nonlinear Shallow Water equations. NSWE 라고도 쓴다. **물기둥을 깊이 평균한 두 값 (수심 h, 유속 u) 만 푼다.**

```
질량:    ∂h/∂t  + ∂(hu)/∂x              = 0
운동량:  ∂(hu)/∂t + ∂(hu² + ½gh²)/∂x    = −gh·∂b/∂x − τ_b/ρ
```
b 바닥 높이 · τ_b [바닥 전단응력](bed-shear-stress.md) (마찰).

- **Shallow Water**: 수심 ≪ 파장 가정. 연직 속도 분포 무시, 압력은 정수압 (ρgh).
- **Nonlinear**: hu² 를 남긴다 → 파가 가팔라지고 [bore](bore.md) (충격파) 가 생기고 물가 젖음 · 마름이 풀린다.

## 게임 개발자 관점
[하이트필드](heightfield.md) 물 · [가상 파이프](virtual-pipes.md) 는 NLSW 를 단순화한 것 (hu² 이류 항 생략에 가깝다). 칸마다 "높이 + 유량" 을 들고 높이차로 유량을 미는 구조가 같다.

## 장점
- bore 소산이 자동 → [swash](swash-zone.md) 처오름 · 속도를 잘 재현 (Raubenheimer 2002, 완만 해빈).
- 2D 격자 GPU 실시간 가능.

## 한계
| 한계 | 결과 | 우리 대응 |
|---|---|---|
| 분산 없음 | 깊은 곳에서 파가 너무 빨리 가팔라짐 | 바깥 격자는 Boussinesq, 쇄파대 안쪽만 NSWE |
| 깊이 평균 — 연직 구조 없음 | 경계층 · bore 난류 · 오름/내림 차이 못 담음 | T1 침식 뿌리 후보. `-susasym` 같은 경험 보정 |
| 물가 끝 과대 | 끝 근처 수심 · 속도 크게 나옴 (Kranenborg 2021, Zhu 2022) | 측정 비교는 h > 2–3 cm 만 |

**Boussinesq 와 차이**: Boussinesq = NLSW + 분산 항 (∂³ 항). 깊은 물 파 속도가 맞지만 쇄파를 스스로 못 한다. [분산 관계](dispersion-relation.md) 참고.

---

**관련 문서** — [bore (단파, 부서진 파)](bore.md) · [swash zone](swash-zone.md) · [가상 파이프 (virtual pipes)](virtual-pipes.md) · [바닥 전단응력 (bed shear stress, τ)](bed-shear-stress.md) · [분산 관계 (dispersion relation)](dispersion-relation.md) · [하이트필드 (heightfield) ★](heightfield.md)
