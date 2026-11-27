# swash 이해 순서 — 무엇부터 보나 (2026-11-27)

> 목표: [swash-overview.md](swash-overview.md) 와 T1 (윗 swash 침식) 논의를 따라갈 수 있게.
> 각 단계는 **이 질문에 답할 수 있으면 다음으로**. 용어는 [terms/](terms/) 문서로 바로 점프.

## 큰 그림 — 한 줄 사슬

```
파 (깊은 곳) → 천수 · 쇄파 → bore (surf zone) → swash 오름/내림 → 모래 수송 → 지형 변화
   1               2              2                  3                 4            5
                                                         ↑ 6. 이걸 숫자로 푸는 방법 (NLSW)
```
우리 문제 (T1) 는 3 → 4 의 연결이 틀린 것: **물 (3) 은 대체로 맞는데, 그 물이 옮기는 모래 (4) 가 바다쪽으로 치우친다.**

---

## 1단계 — 파의 기본 (반나절)
- [파고 · 주기 · 파장](terms/wave-height-period-length.md) · [유의파고 Hs](terms/significant-wave-height.md) · [분산 관계](terms/dispersion-relation.md) · [풍파 vs 너울](terms/wind-sea-vs-swell.md)
- ✔ 질문: 너울 (Tp 9.5 s) 과 풍파 (Tp 5 s) 는 해변에 왜 다르게 작용하나?

## 2단계 — 물가로 오는 동안 (반나절)
- [천수 변형](terms/shoaling.md) → [수심 제한 쇄파](terms/depth-limited-breaking.md) → [bore](terms/bore.md) → [wave setup](terms/wave-setup.md) · [장주기파 (IG)](terms/infragravity-wave.md)
- ✔ 질문: 왜 쇄파대에서 Hs/h 가 ~0.45 로 묶이나? (커밋 696ee6e 의 "Hs/0.45" 가 이것)

## 3단계 — swash 자체 (핵심, 하루)
- [swash zone (오름 / 내림)](terms/swash-zone.md) · [처오름 R2](terms/runup.md) · [Iribarren 수](terms/iribarren-number.md) · [reflective / dissipative](terms/reflective-dissipative.md)
- 그다음 [swash-overview.md](swash-overview.md) §1–2.
- ✔ 질문: 오름과 내림은 속도 · 두께 · 난류 · 지속이 각각 어떻게 다른가? Stockdon R2 1.0 × 가 무슨 뜻인가?

## 4단계 — 모래가 움직이는 법 (하루)
1. [바닥 전단응력](terms/bed-shear-stress.md) · [경계층](terms/boundary-layer.md) — 흐름이 바닥을 미는 힘
2. [Shields 파라미터](terms/shields-parameter.md) — 언제 움직이기 시작하나
3. [소류사 vs 부유사](terms/sediment-transport-modes.md) — MPM 식 · C_eq · [침강속도](terms/settling-velocity.md)
4. [energetics 수송식](terms/energetics-transport.md) — u³ · **Masselink & Hughes 1998 이 여기**
5. [침투 / 배어남](terms/infiltration-exfiltration.md) — swash 에서만 중요해지는 항
- ✔ 질문: 같은 u 인데 오름이 모래를 더 옮기는 이유 세 가지는?

## 5단계 — 지형이 바뀌는 법 (반나절)
- [Exner 식](terms/exner-equation.md) · [사주](terms/offshore-bar.md) · [엔진 vs 변속기](terms/engine-vs-transmission.md)
- [onshore-transport.md](onshore-transport.md) — 파가 모래를 육지쪽으로 되돌리는 메커니즘 후보들
- ✔ 질문: 순수송이 바다쪽이면 왜 berm 이 못 생기나? morfac 10 은 무엇을 가속하나?

## 6단계 — 이걸 시뮬레이션하는 법 (반나절, 익숙한 부분)
- [하이트필드](terms/heightfield.md) · [가상 파이프](terms/virtual-pipes.md) (이미 아는 것) → [NLSW](terms/nlsw.md) → Boussinesq 와 차이
- ✔ 질문: 깊이 평균 NLSW 가 오름/내림 수송 차이를 **원리적으로** 못 담는 이유는? (→ 그래서 `-susasym` 은 경험 보정)

## 7단계 — 우리 상태로 돌아오기
- [swash-overview.md](swash-overview.md) §3–5 → [fix-list.md](fix-list.md) T1 → trend-check "T1" 절
- 여기까지 오면 D-M7-33 의 선택지 (A 수송 비대칭 · B XBeach bermslope · C 현재 최선 유지) 를 판단할 수 있다.

---

## 바깥 읽을거리 (기억 기반 추천 — 서지 원문 미확인)

| 무엇 | 왜 | 단계 |
|---|---|---|
| Bosboom & Stive, *Coastal Dynamics* (TU Delft, 공개 교재) | 1–5 단계 전체를 한 책으로. 무료 | 1–5 |
| Masselink, Hughes & Knight, *Introduction to Coastal Processes and Geomorphology* | 그림 위주 입문. swash · 해변 단면 장 | 2–5 |
| Elfrink & Baldock (2002), Coastal Eng. — swash 리뷰 | swash 유체 + 수송 한 편 정리 | 3–4 |
| Butt & Russell (2000), J. Coastal Res. — swash 리뷰 | 현장 관측 중심. 침투 · 오름/내림 | 3–4 |
| Chardón-Maldonado et al. (2016), Coastal Eng. — swash 연구 동향 | 최신 (경계층 · 난류) — 우리 한계가 왜 생기는지 | 4, 6 |

> 읽고 나면 papers.md 에 ✓/△ 로 기록 (규칙: [README](README.md)).
