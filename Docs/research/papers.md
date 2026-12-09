# 논문 조사

파도치는 모래사장 + 모래성 시뮬레이션 관련 문헌 정리.
용어는 [glossary.md](glossary.md), 구현 용어는 [glossary-impl.md](glossary-impl.md) 참조.
용어 하나당 개별 문서가 [terms/](terms/) 아래에 있다.

> ⚠️ 서지사항은 상당수 기억 기반이다. 실제로 찾아볼 때 연도·학회가 어긋날 수 있으니
> 만들어진 게임·데모(Sandcastle 2026, Niagara PBD 쇼케이스, Flex…)는 [references.md](references.md).
> 저자명 + 제목 키워드로 검색하는 것을 권한다. 특히 **F절(해변 [지하수면](terms/water-table.md))** 은 검증이 덜 됐다.

---

## 읽는 순서

```
A2 Klár 2016        모래의 물리 (기초)
 ↓
A1 Tampubolon 2017  + 물 = 젖은 모래
 ↓
B1 Pakpour 2012     실제 젖은 모래의 강도 곡선 (파라미터 근거)
 ↓
C1 Macklin 2014     실시간 근사 (PBD)
 ↓
D1 Mei 2007         하이트필드 GPU 침식  ← 가장 먼저 구현할 것
 ↓
E1 Or 2013          증발/건조 (논문 공백 메우기)
 ↓
F1 Horn 2002        해변 지하수면
```

---

## A. 모래의 물리 — MPM 연속체 계열

> 정확하지만 **오프라인**. 직접 구현하지 않고 **근거와 파라미터의 출처**로 사용한다.

### A2. Klár, Gast, Pradhana, Fu, Schroeder, Jiang, Teran (2016)
**"[Drucker-Prager](terms/drucker-prager.md) Elastoplasticity for Sand Animation"** — SIGGRAPH 2016, UCLA

모래를 [연속체](terms/continuum.md)로 보고 MPM으로 푼다. 핵심은 **소성 = 클램프**라는 구조.

```
탄성 변형을 계속 쌓다가, 허용 영역(항복면)을 벗어나면
경계로 끌어당기고(리턴 매핑) 잘라낸 만큼을 영구 변형으로 기록한다.
```

- 허용 영역이 **원뿔**(Drucker-Prager). 누르는 힘이 셀수록 더 잘 버팀 = 마찰 재료
- [SVD](terms/svd.md)로 회전을 버리고 스케일 3개만 남긴 뒤 로그([Hencky 변형](terms/hencky-strain.md))를 취하면
  원뿔 투영이 **닫힌 형태**로 풀림 → 반복 없이 `if/else` 3분기. GPU 친화적
  - 원뿔 안 → 탄성, 그대로
  - 꼭짓점 바깥(팽창) → 탄성 변형 전부 0으로. 알갱이가 서로 놓아버림
  - 옆면 바깥 → 수직 투영. 초과분만 소성으로
- **[경화](terms/hardening.md)(hardening)**: 부푼 정도를 누적해 [마찰각](terms/friction-angle.md)을 조절. 한 번 흩어진 모래는 다시 다져질 때까지 약함
- 검증: **[안식각](terms/angle-of-repose.md)(34°)이 파라미터가 아니라 결과로 나옴**

**한계 → A1로 이어짐**: 원뿔 꼭짓점이 원점에 붙어 있어 **인장을 0도 못 버팀**.
수직 벽·오버행 불가 = **모래성을 못 쌓는다**.

**가져올 것**: 안식각 34°가 마찰각 파라미터의 튜닝 기준점.

---

### A1. Tampubolon, Gast, Klár, Fu, Teran, Jiang, Museth (2017)
**"Multi-species Simulation of Porous Sand and Water Mixtures"** — SIGGRAPH 2017 (TOG 36-4), UCLA + DreamWorks

**이 주제의 정답지.** 모래와 물을 각각 연속체로 두고 같은 공간에 겹쳐 시뮬레이션한다.

| | 모래 상 | 물 상 |
|---|---|---|
| [구성 모델](terms/constitutive-model.md) | Drucker-Prager (A2) + **[점착력](terms/cohesion.md)** | [약압축성](terms/weakly-compressible.md) 유체 (상태방정식) |
| 격자 속도장 | v_s | v_w |
| 추가 상태 | [공극률 φ](terms/porosity.md), [포화도](terms/saturation.md) | [자유표면](terms/free-surface.md) 여부 |

**핵심 4가지**

1. **[Darcy](terms/darcy-law.md) 항력 결합** — 두 상은 충돌하지 않고 관통한다. 대신 상대속도에 비례하는 [항력](terms/drag.md):
   `f ∝ (1/k(φ)) · (v_w − v_s)`. [투과율 k](terms/permeability.md)가 낮으면 항력이 크다 = 물이 잘 못 지나간다.
   이 항이 매우 stiff해서 **두 속도장을 묶은 [대칭 선형계](terms/symmetric-linear-system.md)를 암시적으로 한 번에 푼다** (수치해석적 기여)
2. **포화도 → 점착력** — A2의 원뿔 꼭짓점을 인장 쪽으로 밀어낸다.
   `‖ε_dev‖ + α·tr(ε) ≤ c(saturation)`. c > 0이면 당김을 버팀 = **수직 벽 = 모래성**
3. **자유수 / 공극수 구분** — 모래 안이면 포화도에 기여, 밖이면 그냥 물.
   파도가 적시고 빠질 때 일부는 남고 일부는 배어나옴(exfiltration)
4. **공극률 추적** — 다져지면 물이 덜 스미고, 부풀면 잘 먹음

**결과 영상**: 모래성이 물에 녹아내림, 모래 더미에 물 붓기, 물속으로 모래 쏟기, 이류

**한계**
- 오프라인 전용 (프레임당 수십 초~분)
- 점착력 모델이 **[현상론적](terms/phenomenological.md)**. [모세관 다리](terms/capillary-bridge.md)를 물리적으로 모사하지 않음
  → 실제 젖은 모래의 비단조 강도 곡선(1% 최적)은 자동으로 안 나옴. **B1의 곡선을 직접 넣어야 함**
- **증발이 없다.** 물은 흘러서만 사라진다

**가져올 것**
- saturation을 1급 상태량으로 두는 설계
- 확산은 Darcy로: 이웃 간 이동량 ∝ 투과율 × 포화도 차
- saturation → (강도, 알베도, 러프니스, 붕괴 임계값) 커브 4개

---

### A. 보충 (필요시)

| 논문 | 내용 |
|---|---|
| Zhu & Bridson (2005), "Animating Sand as a Fluid", SIGGRAPH | 출발점. FLIP + 마찰 |
| Narain, Golas, Lin (2010), "Free-Flowing Granular Materials with Two-Way Solid Coupling", SIGGRAPH Asia | 단방향 비압축성 |
| Daviet & Bertails-Descoubes (2016), "A Semi-Implicit [MPM](terms/mpm.md) for the Continuum Simulation of Granular Materials", SIGGRAPH | 마찰을 정확히 푸는 쪽 |
| Yue et al. (2018), "Hybrid Grains", SIGGRAPH Asia | 연속체↔개별 입자 자동 전환. 덩어리가 낱알로 부서지는 표현 |
| **Gao et al. (2018), "Animating Fluid Sediment Mixture in Particle-Laden Flows", SIGGRAPH** | A1의 후속. 빽빽한 바닥~묽은 부유의 농도 전 범위. **운반 공식 없이 연행·퇴적이 물리에서 나옴** → **빌릴 것 3가지는 [D1-b](#d1-b--gao-2018에서-빌린-개선-3가지)** |
| **Fei, Guo, Wu, Huang, Gao (2021), "Revisiting Integration in the Material Point Method: A Scheme for Easier Separation and Less Dissipation", SIGGRAPH** | **MPM의 두 고질병을 고치는 논문** (아래 상세) |

#### Fei 2021 — MPM은 왜 안 떨어지는가 (우리가 PBD를 고른 근거)

**두 고질병**
```
① 인공 접착   떨어져야 할 재료가 엿가락처럼 늘어짐
② 수치 소산   에너지가 새어 모든 게 댐핑 걸린 듯 굼뜸
```

**원인이 같다 — 격자 커널이 재료보다 훨씬 넓다**
```
┌───┬───┬───┐
│   │   │   │   입자 하나가 주변 3×3 격자점에 기여
├───┼───┼───┤   (2차 B-스플라인 3칸, 3차 4칸)
│   │ ● │   │
├───┼───┼───┤   → 두 덩어리가 격자 두어 칸 안으로 오면
│   │   │   │      같은 격자점을 공유 → 운동량이 섞임 → 붙어버림
└───┴───┴───┘
```
사이에 빈 공간이 있는데 시뮬레이션은 붙어 있다고 본다.
그리고 P2G/G2P를 왕복할 때마다 커널로 뭉개지며 에너지가 샌다(②).

**논문의 각도 — 적분(구적) 문제로 본다**
표준 MPM은 **입자를 [응력](terms/stress.md) 적분의 표본점으로** 쓴다. `∫(응력)dV ≈ Σ(입자 응력 × 부피)`.
이게 나쁜 구적 규칙이다 — 입자가 뭉치거나 성겨져 표본 분포가 나빠지고,
실효 지지 영역이 커널 폭이라 **실제 재료 경계와 안 맞는다**(특히 자유표면).
적분 방식을 다시 설계해 재료가 실제 있는 곳을 반영하면 두 병이 같이 완화된다는 논지.
> ⚠ 구체적 기법은 원문 확인 필요. 문제 정의는 MPM에서 잘 알려진 것.

**왜 모래에서 치명적인가** — **모래의 정체성이 "분리"이기 때문.**
손에서 흘러내리며 흩어지는 것, 벽이 무너지며 덩어리가 툭 떨어지는 것,
파도에 튀어오르는 것 — 전부 떨어져 나가는 장면이다.
인공 접착이 있으면 모래가 아니라 **젖은 점토**처럼 보인다.

**★ 우리에게 의미 — 뜻밖에 우리 선택을 뒷받침한다**

| 계층 | 인공 접착 |
|---|---|
| MPM | **있음.** 격자를 공유하므로. Fei 2021이 고치려는 것 |
| **[PBD](terms/pbd.md) 입자 (우리 [B])** | **없음. 격자를 공유하지 않는다** |
| [하이트필드](terms/heightfield.md) (우리 [A]) | 애초에 분리가 **불가능** (오버행 없음) |

```
MPM:  입자 → 격자 → 입자    격자가 중개 → 안 닿아도 섞임
PBD:  입자 ↔ 입자           직접 접촉 → 안 닿으면 무관
```
**"모래 덩어리가 툭 떨어져 나가는 것"이 우리 핵심 비주얼인데,
PBD를 고른 것만으로 이미 해결돼 있다.**

> 단, ②(수치 소산)는 PBD도 자유롭지 않다. 위치를 강제로 옮기고 속도를 역산하므로
> 에너지가 샌다. 모래가 튀어야 할 때 축 처지면 → [XPBD](terms/xpbd.md)로 가고, 반복 횟수를 필요한
> 만큼만 쓰고, 필요하면 속도 보정 항을 명시적으로 넣는다.
| Lenaerts, Adams, Dutré (2008), "Porous Flow in Particle-Based Fluid Simulations", SIGGRAPH | MPM 이전 세대. SPH 기반 다공성 흡수 |
| Lenaerts & Dutré (2009), "Mixing Fluids and Granular Materials", Eurographics | 위의 확장 |
| Rungjiratananon et al. (2008), "Real-time Animation of Sand-Water Interaction", Pacific Graphics | DEM(모래) + SPH(물). 실시간 지향 |
| **Blatny & Gaume (2025), "Matter (v1): an open-source MPM solver for granular matter", Geoscientific Model Development 18, 9149** | **공개 코드.** 물 상은 없지만 **점착 연화·교정 절차**가 우리와 정면으로 겹친다 → 아래 상세 |

#### Matter 2025 — 공개 코드로 읽는 점착과 교정

[github.com/larsblatny/matter](https://github.com/larsblatny/matter) · C++/OpenMP + Python 바인딩 · **GPL-3.0**

**물 상이 없다.** 마른/점착성 granular 전용이라 A1의 sand-water 결합은 여기서 못 본다.
대신 그래픽스가 아니라 **지구과학 쪽 논문**이라 검증 절차가 꼼꼼하고, 그 부분이 M0와 겹친다.

| 읽을 것 | 내용 | 우리 쪽 |
|---|---|---|
| `q_cohesion [Pa]` | 점착은 **스칼라 하나**. [항복면](terms/yield-surface.md)의 q축 절편이고 꼭짓점은 `p_tip = −q_cohesion/M`. [모세관 다리](terms/capillary-bridge.md)에서 유도하지 않고 **거시 Pa 를 그냥 입력으로 받는다** | **§B-S2 결론의 방증** — 실물 솔버도 "물리에서 유도하지 말고 거시 목표값" 을 택했다 |
| **`DPSoft` — 점착 연화** | `p_tip = p_tip_orig · exp(−ξ · ε_pl_dev)`. 누적 [소성](terms/plasticity-as-clamp.md) 전단이 쌓이면 점착이 **지수적으로 사라지고 복구되지 않는다** | ★ [m0-spike §2-6 ⑦](../design/m0-spike.md) 에 없는 **연화 가지**. 파라미터 하나(`ξ`)짜리 선례 |
| µ(I) 기본값 | `mu_1 = 0.382`(≈21°) → `mu_2 = 0.644`(≈33°). 벌크 마찰이 **전단률에 의존**한다 | [m0-spike §3-0 "각도가 하나가 아니다"](../design/m0-spike.md) 의 참조 범위 |
| `examples/block_incline.py` | 경사면 블록을 해석해 `a = g(sinθ − μcosθ)` 와 **상대오차 %** 로 대조 | ★ [m0-ruler §2-8](../design/m0-ruler.md) 계기로 채택 |
| `examples/collapse.py` | 기둥 붕괴. `M = tan(30°)` — **안식각 34°가 아니라 내부마찰각을 넣는다** | §A-R "θr 은 재료 파라미터가 아니다" 와 일치 |
| `python/tests/test_regression.py` | 3프레임 미니 시나리오 + 단일 스레드 + 골든 `.npz` 동결 | [m0-spike §2-3 재현성](../design/m0-spike.md) |

**우리 코드로 안 넘어오는 것** — 오해 방지용으로 남긴다.

| | 왜 |
|---|---|
| `use_pradhana` | DP [항복면](terms/yield-surface.md) 투영이 만드는 **가짜 체적 팽창**을 억제하는 장치. 이름은 A1 1저자(Andre Pradhana Tampubolon) 것이고 A1이 도입한 정칙화다 (⚠ 코드에 인용 주석은 없어 **이름 근거의 추정**). [PBD](terms/pbd.md) 엔 그 실패 모드 자체가 없어 대응물이 없다 |
| p2g / g2p · [항복면](terms/yield-surface.md) 투영 | 연속체 기계장치. 입자 계층으로 옮겨가지 않는다 |

> ⚠ **GPL-3.0 — 코드를 옮기면 안 된다.** 읽고 배우는 것과 **참조 솔버**(같은 초기조건을 돌려
> 우리 결과를 대조하는 정답지)로 쓰는 것이 올바른 용도다.

---

## A-R. 안식각을 **어떻게 재는가** — 측정 프로토콜

M0에서 부딪혀 뒤늦게 찾은 절. **안식각은 값보다 측정법이 먼저다.**

### A-R1. Beakawi Al-Hashemi & Baghabra Al-Amoudi (2018)
**"A review on the angle of repose of granular materials"** — Powder Technology 330, 397-417

> *"Depending upon the method of measurement, the angle of repose value varies appreciably."*

| 방식 | 하는 일 |
|---|---|
| **tilting box** | 용기를 서서히 기울여 **사태가 시작되는 각**을 잰다 |
| fixed funnel | 깔때기로 부어 쌓은 더미의 옆면 각 |
| hollow cylinder | 원통을 들어올려 무너뜨린 뒤 옆면 각 |
| revolving cylinder | 회전 드럼에서 흐르는 표면의 각 |

정적 안식각(막 미끄러지려는 상태)과 동적 안식각(흐르는 중)도 구분한다.
**값을 적을 땐 측정법을 함께 적어야 하는 종류의 물리량이다.**

### A-R2. 기둥 붕괴는 안식각 측정법이 아니다

Lube 2004 / Lajeunesse 2004 계열은 **런아웃 거리와 최종 높이를 종횡비의 함수로** 특성화하는 실험이다.
후속 연구는 *"the angle at the base of the deposit"* 가 종횡비뿐 아니라
**기둥 반지름 / 입자 지름 비**에도 의존한다고 보고한다.

→ **퇴적물 경사 ≠ 재료의 안식각.** M0가 결정성 때문에 기둥 붕괴를 골랐는데(그 근거는 유효하다),
그걸로 μ를 교정하려던 것이 무리였다. ([m0-log.md](../design/m0-log.md) 실행 #6)

### A-R3. Zhou, Xu, Yu, Zulli (2002)
**"An experimental and numerical study of the angle of repose of coarse spheres"** — Powder Technology

DEM에서 안식각은 미끄럼 마찰·**구름 마찰**·형상·크기·밀도·반발계수에 함께 의존한다.
미끄럼 마찰이 지배적이고 구름 마찰이 그다음. **구형 입자는 미끄럼 마찰만으로는 한계가 있다.**

> 우리 입자는 **회전 자유도가 아예 없다.** 구름이 불가능하니 이 논의의 밖에 있고,
> 그게 유리한지 불리한지는 문헌으로 답이 안 나온다 — 실측이 필요한 지점.

**★ 이 칸은 이후 상당 부분 좁혀졌다** → [terms/dem-calibration.md](terms/dem-calibration.md).

| 질문 | 답이 나오나 |
|---|---|
| 회전 방해가 각을 올린다 | ✅ Estrada 2011 · Doan · Zhou 일치 |
| 얼마나 | ✅ `μ_r` ↔ 다각형 변의 수. **0.1 둥근 ~ 0.5 각진**, 그 위는 평탄 |
| 우리가 눈금 어디인가 | ✅ **`μ_r = μ/2`** (Estrada 2011 식 1, 등가 일). ∞ 가 아니다. `μ`=0.15 → `μ_r`=0.075 → **정오각형쯤**(식 3). 귀결인 선형성은 Bardet 1994 |
| 그걸 어떻게 확인하나 | ✅ **`tan θr` vs `μ` 선형성.** 절편이 곧 무작위 바닥+점착의 몫 — 지금 스윕으로 나온다 |
| 파괴 **형상** | ❌ 회전 억제는 국소화 패턴을 바꾼다 (Bardet 1994). [B-S5](#b-s5--전단대가-터널보다-크다--틀리는-방향은-과대-안정) 와 3-2 에 직결 |
| 막힘 임계에 미치는 영향 | ✅ 임계 개구폭이 오른다 → [B-S4](#b-s4--dd--6-은-하필-막힘이-시작되는-값이다) |
| **에너지 수지** | ❌ **여전히 문헌 밖.** 3-2 붕괴는 실측해야 한다 |

> ⚠ **지배 인자가 문헌마다 갈린다.** 이 논문(과 Materials 15:903)은 **미끄럼이 지배적**이라 하고,
> Doan et al.(젖은 모래 · 원통 인상)은 *"미끄럼의 영향은 구름·점착에 비해 미미하다"* 고 한다.
> 재료의 각짐 정도에 따라 갈리는 듯하다. **우리 스윕이 어느 쪽인지 직접 볼 것.**

### A-R4. ★★ 경사판이 재는 것은 안식각이 아니다

**Jaeger, Liu, Nagel (1989), "Relaxation at the Angle of Repose"** — PRL 62, 40

```
θm  최대안정각 (maximum angle of stability)   정지한 더미가 무너지기 시작하는 각
θr  안식각 (angle of repose)                  사태가 끝난 뒤 남은 표면의 각
                                              θm > θr,  통상 2~5° 의 이력(hysteresis)
```

**경사판은 정의상 `θm`을 잰다** — 정지 상태에서 기울여 개시를 보므로.
fixed funnel · hollow cylinder 는 쌓인 뒤의 표면이라 `θr`이다.

> ⚠ [A-R1](#a-r1-beakawi-al-hashemi--baghabra-al-amoudi-2018)의 **정적/동적 구분과 겹치지만 같지 않다.**
> 정적/동적은 "흐르는 중이냐"이고, `θm`/`θr`은 **같은 이력 곡선의 양 끝**이다.

**→ `params.md`의 `talusDry` 34°가 어느 쪽인지 확정해야 한다.**
`θr`이라면 경사판 측정은 **34°보다 높게** 나와야 정상이고,
그러면 관측된 음의 절편은 실제로 더 큰 오차라는 뜻이 된다.

**젖은 쪽으로 갈 때** — Albert et al. (1997), *"Maximum angle of stability in wet and dry
spherical granular media"*, PRE 56, R6271. 구형 입자의 `θm`을 **응집력의 함수로 계산**하고
젖은 입상체에 적용해 액체 함량 의존성을 도출, 실험과 맞춘다.
§B의 Hornbaker 1997(Nature)과 같은 그룹.
**경사판이 재는 바로 그 양을 `W`의 함수로 준다** — Pakpour 2012이 *기둥 높이* 축의 검증이라면
이건 *각도* 축의 검증이고, 우리는 이미 그 각도를 재는 계기를 갖고 있다.

### A-R5. ★★ 경사판에는 표준 프로토콜이 있다 — 두께 의존성

**Pouliquen (1999), "Scaling laws in granular flows down rough inclined planes"**
— Physics of Fluids 11(3), 542

```
θ_start(h)   두께 h 인 정지층이 흐르기 시작하는 각
θ_stop(h)    흐르던 층이 멈추는 각
             두 곡선은 모양이 같고 약 1° 떨어져 있다
```

**핵심은 둘 다 층 두께 `h`의 함수라는 것.** 서로 다른 표면 거칠기의 비드계도
`h/d`로 스케일하면 한 곡선으로 무너진다(`h_stop(θ)` 스케일링).

`θ_stop`은 `h`가 커질수록 낮아진다 → **더미 두께가 계통 오차의 후보 1번.**
두께를 축으로 스윕하면 절편이 상수인지 두께 함수인지 한 번에 갈린다.

> 부수 소득: 우리의 "각도마다 붙잡고 정지 여부를 묻는" 방식은 사실상 **`θ_start` 측정**이다.
> 자체 발명이라 생각한 절차가 이미 문헌 방식과 같은 것이었다.

**바닥 거칠기** — Goujon, Thomas, Dalloz-Dubrujeaud (2003),
*"Monodisperse dry granular flows on inclined planes: role of roughness"*, EPJ E 11, 147.
바닥 거칠기가 각에 **직접** 영향을 준다. Pouliquen의 rough plane도 같은 전제라 두 논문이 짝이다.
→ "바닥 한 층 고정"이 임의 선택이 아니라 **문헌이 요구하는 조건**이고,
동시에 **거칠기 정도가 결과에 들어간다**는 뜻이기도 하다.

### A-R6. 기울기 속도는 관성수로 정당화한다

**GDR MiDi (2004), "On dense granular flows"** — EPJ E 14, 341-365

```
I = γ̇·d / √(P/ρ)        관성수 (inertial number)
                          입자 재배치 시간 / 거시 변형 시간
준정적 regime            I ≲ 10⁻³
```

기울기 속도 1°/s 와 4°/s 가 11° 차이를 낸 것은 **이상현상이 아니라 준정적 조건 위반**이다.
`I`로 환산하면 "얼마나 천천히 기울여야 하는가"에 숫자로 답할 수 있고,
**각도 고정 방식의 정당화도 여기서 나온다** — 고정하면 `γ̇ = 0`이라 `I = 0`.

`μ(I)` 유동학은 [Drucker-Prager](terms/drucker-prager.md)·[임계상태](terms/critical-state.md)와도 이어진다.

### A-R7. 정지 판정 — 속도 임계에는 표준값이 없다

**절대 속도(cm/s)로 된 표준값은 문헌에 없고, 있을 수도 없다.**
"1.5 cm/s 이하면 정지"는 입자 크기·중력·더미 깊이가 바뀌면 의미가 달라진다 —
5cm 자갈에겐 거의 멈춘 것이지만 0.1mm 밀가루에겐 격렬한 흐름이다.

**문헌은 전부 무차원 비율로 쓴다.**

| 기준 | 표준값 | 정의 |
|---|---|---|
| **불평형력 비** (unbalanced force ratio) | `< 10⁻³` | 입자에 남은 합력 ÷ 평균 접촉력. **지반공학 DEM 표준** |
| 입자당 운동에너지 | `< 10⁻¹³ · m·g·R` | 남은 운동에너지를 `mgR`로 정규화 |
| **관성수 `I`** ([A-R6](#a-r6-기울기-속도는-관성수로-정당화한다)) | `< 10⁻³` | 알갱이 재배치 시간 ÷ 거시 변형 시간 |

[Pouliquen 1999](#a-r5--경사판에는-표준-프로토콜이-있다--두께-의존성)는 아예 수치 임계를 안 쓴다 —
흘려보낸 뒤 **남은 퇴적층 두께**로 정의한다.

#### §2-2 를 관성수로 환산하면

```
가정   입자 지름 5cm · 더미 깊이 27.5cm(6층) · 벌크밀도 1600 · 석영밀도 2650

바닥 압력   P = 1600 × 9.81 × 0.275 ≈ 4,300 Pa
√(P/ρ)                              ≈ 1.28 m/s

전단이 전체에 퍼지면   I ≈ 2 × 10⁻³
전단이 한 층에 몰리면   I ≈ 1.2 × 10⁻²
```

**준정적 기준 `10⁻³`보다 2~12배 위다.** 즉 지금 "멈췄다"고 판정하는 상태가
문헌 기준으로는 **아직 아주 느리게 흐르는 중**일 수 있다.
맞추려면 `0.01 × (r/dt)` → `0.001 × (r/dt)`, 1.5 cm/s → 0.15 cm/s.

> ⚠ 밀도는 가정값이고 전단 위치에 따라 6배가 갈린다. **자릿수만 유효하다.**
> [params.md](params.md)의 실제 값으로 다시 계산할 것.

#### XPBD 와의 대응

**불평형력 비가 우리 구조에 가장 잘 맞는다.** XPBD 는 이미 매 반복 **제약 잔차**를
계산하고 있고 그것이 곧 "아직 안 풀린 힘"이다. 새로 계산할 것이 거의 없다.

```
현재      평균 속도 < 1.5 cm/s            절대 속도. 근거 없음
문헌 방식  제약 잔차 / 접촉력 < 10⁻³        비율. 지반공학 DEM 표준
```

덤으로 **붕괴 판정("뒤 절반이 앞 절반보다 큰가")과 같은 양을 쓰게 된다** —
잔차가 죽어가면 버티는 것, 유지되면 무너지는 것. 두 판정이 하나로 통합된다.

> ⚠ **바꾸기 전에 계기부터.** §2-2 는 검증 4개(안식각·벽·터널·붕괴)가 **공유하는** 정의라
> 바꾸면 넷이 다 바뀌고 [m0-log.md](../design/m0-log.md)의 기존 실행과 비교가 끊긴다.
> 먼저 **현재 판정이 통과한 시점의 `I` 또는 잔차 비를 로그에 찍어** 실제로 얼마인지 볼 것.
> 그러면 "느슨하다"가 가정이 아니라 측정값이 된다.

> ⚠ 임계를 조이면 부작용 둘: ① 다지기 프레임이 늘어난다 ② **아예 도달 못 할 수 있다**
> (반복이 모자라면 스텝당 잔류 변위가 그 아래로 안 내려간다).
> **②가 나오면 그게 곧 크리프 가설의 직접 증거다.**

### A-R. 절차 세부 → 문헌 대응표

| 절차 | 근거 |
|---|---|
| 측정법으로 tilting box 선택 | A-R1 (Al-Hashemi 2018) |
| 기둥 붕괴 기각 | A-R2 (Lube/Lajeunesse 계열) |
| **재는 양이 `θm`이라는 것** | **A-R4 (Jaeger 1989)** |
| **각도 고정 · 기울기 속도** | **A-R6 (GDR MiDi 2004, 관성수)** |
| **판정 = 흐름 개시** | **A-R5 (Pouliquen 1999, `θ_start`)** |
| **바닥 한 층 고정** | **A-R5 (Goujon 2003)** |
| 용기 벽 · 크기 영향 | A-R3 (Zhou 2002) · Janssen 벽 마찰 |
| 회전 자유도 없음 | A-R3. **문헌 밖. 실측 필요** |
| **정지 판정 임계** | **A-R7. 속도로는 표준 없음. 무차원 비율로 바꾸면 있다** |
| 이분 탐색 · 변위 임계값 · 유지 시간 | **없음. 우리 설계** ⚠ 아래 |

> ⚠ **이분 탐색은 이력에 오염될 수 있다.** `θ_start`와 `θ_stop` 사이에 이력이 있으므로
> 각도를 위아래로 오가는 탐색은 **직전에 어느 방향에서 왔는가**에 결과가 달라진다.
> 매 시행마다 더미를 새로 초기화하지 않으면 계통 오차가 들어간다.

> ⚠ **"N초 붙잡고 변위"는 사태가 아니라 크리프를 잴 수 있다.** 반복 수가 유한한 XPBD는
> 임계 이하에서도 스텝당 미세 잔류 변위가 남고, 유지 시간이 길면 그것이 누적되어 임계를 넘는다.
> **유지 시간을 축으로 스윕(1s / 4s / 16s)해서 각도가 내려가면 크리프**이지 사태가 아니다.

---

## B. 젖은 모래의 실제 물리 — 강도 곡선의 근거

> 그래픽스가 아니라 **물리/재료 논문**. 파라미터 튜닝의 근거로 쓴다.

### B1. Pakpour, Habibi, Møller, Bonn (2012)
**"How to construct the perfect sandcastle"** — Scientific Reports

수분 함량과 모래 기둥 최대 높이의 관계를 실측. **약 1% 부근에서 최적**, 최대 높이가 반지름과
스케일 법칙으로 묶임.

```
 강도
  ↑      ╱▔▔▔▔▔▔▔▔▔╲
  │     ╱             ╲___
  │    ╱                   ╲
  └─┴──┴──────────────┴──────┴──→ 수분량
    0  ~1%           중간     과포화
    ↑   ↑              ↑        ↑
  즉시 최적강도    거의 안 떨어짐  골격이 뜸
  붕괴 (모래성)     (넓은 고원)   → 슬러리
```

**게임에 중요한 두 가지**
1. **왼쪽 절벽이 가파르다.** 모세관 다리가 끊어지는 순간이라 점진적이지 않음
   → 마르는 모래성은 **버티다 갑자기 무너진다.** 연출로 훨씬 좋음
2. **중간이 넓은 고원이다** (Scheel 2008). 튜닝은 양 끝만 신경 쓰면 됨

### B2. ★ Lian, Thornton, Adams (1993)
**"A theoretical study of the liquid bridge forces between two rigid spherical bodies"**
— J. Colloid Interface Sci. 161(1), 138

**물다리 하나가 얼마나 세게 당기고, 언제 끊어지는가.** `breakStretch` 를 물리에서 뽑는 유일한 경로.

다리 모양이 미지수라는 게 문제다 — 표면장력이 잘록하게 만들고, 잘록해지면 [Laplace](terms/capillary-bridge.md)
압력이 내려가고, 그럼 더 당기고, 그럼 모양이 또 바뀐다. 이 순환의 평형이 Young-Laplace 방정식이다.

**결과 ① 토로이드 근사가 충분히 좋다.** 다리 옆면을 원호로 치고 푼 닫힌 식이 수치 정확해와
힘에서 몇 % 안에 든다. **이후 모든 DEM 이 닫힌 식을 쓸 수 있게 된 근거.**

**결과 ② 힘의 크기 — 물의 양이 안 들어간다.**
```
F₀ = 2π R γ cos θ            닿아 있을 때. 다리를 키워도 거의 그대로
```
→ Scheel 2008 "넓은 고원"의 미시적 이유. 다리 하나의 힘이 안 변하니
**다리 개수**가 포화되면 강도가 평평해진다.

```
              모세관력 F       입자 무게 W      F / W
 d = 0.3mm     69 μN           0.37 μN         186 배      ← 뭉친다
 d = 5cm       11.4 mN         1.70 N          0.007 배    ← 안 뭉친다
```
`F ∝ d` 인데 `W ∝ d³` 이라 **끈끈함은 `1/d²` 로 죽는다** → B-S2.

**결과 ③ ★ 파단 거리**
```
 S_rupt / R  =  (1 + θ/2) · V*^(1/3)      V* = 다리 부피 / R³,  θ 접촉각(rad)
```
**세제곱근**이 핵심이다 — 물을 8배 부어도 파단 거리는 2배밖에 안 는다.

#### → `breakStretch` 로 번역

중심 거리 기준이므로 `breakStretch = 1 + (1+θ/2)·V*^(1/3) / 2`.

| `V*` | 상태 | `breakStretch` |
|---|---|---|
| 0.001 | 거의 안 젖음 | **1.05** |
| 0.01 | pendular 전형 | **1.11** |
| 0.05 | 꽤 젖음 | **1.18** |
| 0.2 | funicular 진입 | **1.29** |

> `V*` 는 대략 고체 부피 대비 액체 비율(입자당 다리 4개 기준).

**★ 지금 쓰는 `breakStretch = 1.3` 은 `V* ≈ 0.2`, 즉 물이 꽤 많은 상태다.**
상수로 두면 **모든 `W` 에서 "매우 젖음" 으로 취급**하게 되고, 틀리는 방향이 나쁘다.

```
마를수록 결합이 물리보다 오래 버틴다
  → 과대 안정.  §B-S5(전단대)의 과대 안정과 같은 방향으로 겹친다
  → ★ M0 3-2 "마른 성이 갑자기 무너지는가" 가 안 나올 위험
```

**지금 구조는 강도만 `W`를 따라가고 결합의 수명은 `W`와 무관한데, 물리는 둘 다 `W`가 정한다고 말한다.**
```cpp
// 지금
breakStretch = 1.3;                                            // 상수
// Lian 1993 대로면
breakStretch = 1 + 0.5 * (1 + theta/2) * pow(V(W), 1.0/3.0);
```

#### 한계

| 가정 | 우리와의 거리 |
|---|---|
| **강체 구** | 우리도 강체 구 → **그대로 맞는다** |
| 축대칭 다리 **하나** | 다리가 합쳐지는 funicular 영역은 범위 밖 → `W_optEnd` 위쪽 |
| 준정적 | 빠른 하중엔 점성 항이 더 붙는다 — **더 세게 버티는 쪽**. M4 파도 충격에서 볼 것. → **Pitois, Moucheront, Chateau (2000), "Liquid bridge between two moving spheres: an experimental study of viscosity effects", JCIS 231, 26** |
| 부피 보존 | 증발·재분배 없음 → `V(W)` 매핑은 우리가 정해야 한다 |

**짝 논문: Willett, Adams, Johnson, Seville (2000), Langmuir 16** — 힘을 간극·부피의 닫힌 식으로 준다.
**Lian이 "언제 끊어지나", Willett이 "그때까지 얼마로 당기나"** 다.
둘을 합치면 `cohesion(W)` 와 `breakStretch(W)` 가 **같은 `V*(W)` 하나에서** 나온다 — 서로 어긋나지 않는다.

### B3. ★★ Radjaï & Richefeu (2009)
**"Bond anisotropy and cohesion of wet granular materials"** — Phil. Trans. R. Soc. A 367, 5123

**Rumpf 가 못 주는 것을 준다 — 인장 `σ_t` 가 아니라 전단 점착력 `c`.**

```
Rumpf 가 주는 것    σ_t   덩어리를 똑바로 잡아 뜯는 힘 [인장]
우리가 쓰는 것       c     Drucker-Prager 꼭짓점 이동량 [전단]
```

**모래성은 잡아 뜯겨서 무너지지 않고 미끄러져서 무너진다.** Rumpf 는 전단에 대해 아무 말도 안 한다.

#### 기계 — SFF 를 젖은 계로 확장한다

응력-힘-조직 관계 자체는 [구조 이방성 / 조직](terms/anisotropy-fabric.md)에 ①~⑤로 정리했다.
**이 논문의 기여는 거기에 두 줄을 고친 것**이다.

```
① 결합의 정의를 넓힌다
     마른 계   결합 = 닿은 쌍                 f > 0 만
     젖은 계   결합 = 파단 거리 안의 쌍        f < 0 도 포함  ← 안 닿아도 결합

② f₀ 가 음수 기여를 갖는다
     p = p_외부 + p_모세관
                   ↑ 외부에서 아무것도 안 눌러도 남는 자기응력
```

그리고 `p_외부 = 0`(아무도 안 누름)에서 `q` 를 구하면 **그게 곧 점착력**이다 — 버틸 수 있는 최대 전단이니까.

```
        ⎧ 얼마나 촘촘한가 ⎫   ⎧ 결합 하나가 세나 ⎫   ⎧ 얼마나 쏠렸나 ⎫
 c  ∝   ⎩   φ · z        ⎭ · ⎩     f₀ / d²      ⎭ · ⎩  (a_c+a_n+a_t) ⎭
```

**앞 두 묶음은 Rumpf 와 같다. 세 번째가 새로 붙은 것이다.**

| | Rumpf (1962) | Radjaï & Richefeu (2009) |
|---|---|---|
| 주는 양 | `σ_t` (인장) | **`c` (전단)** ← 우리가 쓰는 것 |
| 구조 | `(1-ε)/ε · F/d²` | `φ·z·f₀/d²` **× 이방성** |
| 결합의 정의 | 닿은 것만 | **떨어진 다리도 포함** (파단 거리까지) |
| 검증 | 이론 | **DEM + 젖은 유리구슬 실험** |

> ★★ **`σ_t ∝ 1/d` 는 살아남는다.** `params.md` 의 `cohesionMax ∝ 1/d`, B-S2 의 "5cm 로 키우면
> 강도가 죽는다"는 이 논문에서도 그대로다. **바뀌는 건 앞의 상수뿐.**

#### 왜 이방성이 점착을 만드는가

```
              마른 모래              젖은 모래

  누르는 축    접촉 정렬 → 밀어냄     접촉 정렬 → 밀어냄        ← 둘 다
  벌어지는 축  접촉 끊김 → 없음       ★ 물다리가 남음 → 붙잡음   ← 젖은 것만
```

마른 모래는 **미는 것만** 한다. 젖은 모래는 반대쪽에서 **당겨서도** 버틴다.
Rumpf 는 결합이 등방으로 흩어져 있다고 보므로 **이 두 번째 정렬이 통째로 사라진다** (B-S2 한계 ③).

#### 우리 프로젝트에 주는 것 넷

**① `breakStretch` 가 강도를 정한다** ← 가장 실용적
결합은 닿은 쌍이 아니라 **파단 거리 안의 쌍**이므로, 늘리면 `z`(배위수)가 커지고 `c` 가 직접 오른다.
```
breakStretch ↑  →  결합으로 세는 쌍이 늘어남  →  z ↑  →  c ↑
```
**M0 실패 분기의 `1.3 → 1.5` 는 "파단 조건 완화"가 아니라 "재료를 강하게 만드는 것"이다.**

**② 다지기가 강해지는 두 번째 경로** — 공극률만이 아니라 **결합 방향의 정렬**도 강도를 올린다.
→ M6 형틀 도구의 물리적 근거.

**③ 고원의 설명** — `f₀` 는 액체 부피에 둔감하므로(B2), `z` 가 포화되면 `c` 가 평평해진다.
Scheel 2008 의 넓은 고원, `cohesion(W)` 의 `W_optEnd = 0.70` 구간.

**④ ⚠ 우리에게 `a_t` 가 없다** — 접선력 이방성은 알갱이가 회전해야 쌓이는데
**우리 입자는 회전 자유도가 없다** (A-R3). 셋 중 하나가 빠진 채 도는 셈이라 **강도를 과소평가**한다.
```
a_t 없음        → 과소평가
B-S4 기하 아칭   → 과대평가
B-S5 전단대     → 과대평가
상쇄되는지는 문헌으로 답이 안 나온다. c[Pa] 실측(3-3-B)이 유일한 답
```

#### ⚠ 한계 — 재결합 전제가 우리와 다르다

| 가정 | 우리와의 거리 |
|---|---|
| 준정적 (아주 느린 전단) | 붕괴 순간은 동적 → 그 순간엔 안 맞는다 |
| 구형·단분산 | 우리도 구형 → **오히려 잘 맞는다** |
| pendular 영역 | `W_sat` 근처 슬러리는 범위 밖 |
| **결합 재생성 허용** | **우리는 [자발적 재결합 없음](../design/system-design.md)** |

마지막이 설계 차이라 중요하다.
```
논문   끊김률 = 생성률   →  정상상태에서 c 가 유지된다
우리   생성률 = 0        →  만질수록 z ↓ → c ↓ (되돌리는 건 도구뿐)
```
**논문의 `c` 를 그대로 가져오면 과대 추정이고, 우리 쪽이 더 취성이다.**
후자는 게임적으로 원하는 방향이라 그대로 두되,
**`c[Pa]` 실측은 결합이 한 번도 안 끊긴 새 벽에서 재야 한다** — 만지작거린 뒤엔 이미 약해진 재료다.

#### 읽는 법

```
§2 모형          건너뛰어도 된다 (contact dynamics 세부)
§3 SFF 관계      ★ 본론
§4 이방성의 진화  전단 중 a 가 어떻게 변하는가 — 다지기 근거(②)
§5 c 의 표현식    ★ 가져다 쓸 식
```

**선행 논문 Richefeu, El Youssoufi, Radjaï (2006), PRE 73, 051304 을 먼저 볼 것** —
실험 데이터와 `c(W)` 실측이 거기 있고, 2009 는 **왜 그런지 설명하는** 후속이다.

### B. 보충

| 논문 | 내용 |
|---|---|
| Hornbaker, Albert, Albert, Barabási, Schiffer (1997), "What keeps sandcastles standing?", Nature 387 | **모세관 다리(capillary bridge)** 가 모래성이 서는 진짜 이유 |
| **Albert, Albert, Hornbaker, Schiffer, Barabási (1997), "Maximum angle of stability in wet and dry spherical granular media", PRE 56, R6271** | **θm 을 응집력의 함수로.** 경사판이 재는 양을 그대로 `W`의 함수로 준다 → [A-R4](#a-r4--경사판이-재는-것은-안식각이-아니다) |
| Scheel et al. (2008), "Morphological clues to wet granular pile stability", Nature Materials | 물 형태가 pendular→funicular→capillary로 바뀌어도 **강도는 거의 일정**. 고원의 근거 |
| Mitarai & Nori (2006), "Wet granular materials", Advances in Physics | 젖은 입상체 종합 리뷰 |

> ★ **이 값들은 전부 0.3mm 모래의 것이다.** 지름 5cm 입자로 옮기는 문제는
> [B-S](#b-s-점착을-5cm-입자로-옮기는-법--입자-크기--해상도) — 강도가 `1/d` 로 죽으므로 그대로 쓰면 안 된다.

---

## B-S. 점착을 5cm 입자로 옮기는 법 — 입자 크기 = 해상도

> A-R이 **"안식각을 어떻게 재는가"** 라면 여기는 **"점착을 어떻게 옮기는가"** 다.
> B절이 실제 모래(0.3mm)의 강도를 주면, 이 절은 그걸 **지름 5cm 입자**로 옮길 때
> 무엇이 보존되고 무엇이 깨지는지를 다룬다.
>
> ⚠ 서지 확신도는 B-S2·B-S4·B-S5가 높고, B-S7의 연도는 확인이 덜 됐다.

### B-S1. ★★ "5cm 입자로 30cm 터널이 서는가"는 두 질문이다

[milestones.md](../design/milestones.md)의 불확실 항목 1번은 사실 둘이 붙어 있고,
**위험은 두 번째에만 있다.**

| | 질문 | 상태 |
|---|---|---|
| Q1 | **실물** 젖은 모래에서 30cm 터널이 서는가 | 문헌 + 손계산으로 **코드 없이 답 나옴** |
| Q2 | **6입자 폭**으로 그 결과를 재현하는가 | ★ 진짜 미검증 |

**Q1은 지금 답한다.** 천장을 양단 고정 보로 보면

```
σ = γL² / 2t        γ = 1600 × 9.8 = 15,700 N/m³,  L = t = 0.3 m
  ≈ 2.4 kPa
```

젖은 모래의 인장강도는 문헌상 **0.5 ~ 3 kPa**(Pierrat & Caram 1997, Richefeu 2006, Scheel 2008).
→ **사각 단면은 아슬아슬, 원형 아치는 압축이라 여유.**
[m0-spike.md](../design/m0-spike.md) 3-1의 "아치는 서고 사각만 무너짐" 분기가
**물리적으로 예상되는 정답**이라는 뜻이다. 시뮬이 사각을 여유롭게 통과시키면 오히려 의심할 것.

### B-S2. ★★ σ_t ∝ 1/d — 모세관 물리를 그대로 키우면 안 된다

**Rumpf (1962), "The strength of granules and agglomerates"**, in *Agglomeration* (Knepper 편), Interscience

[모세관 다리](terms/capillary-bridge.md)로 붙은 덩어리의 거시 인장강도를 **입자 하나의 결합력에서** 유도한다.

```
σ_t = C · (1-ε)/ε · F / d²        ε 공극률,  F 결합력 하나,  d 입자 지름
                                   C ≈ 1 (배위수 ≈ π/ε 가정에서 나옴)
```

**모세관력은 F ∝ γ_lv · d 이므로 이걸 대입하면**

```
σ_t ∝ 1/d           ← ★ 입자를 키우면 강도가 반비례로 죽는다
```

지름을 0.3mm → 5cm 로 키우면 **강도가 약 150배 사라진다.**
실물 5cm 자갈은 물을 부어도 아무것도 안 선다 — 우리 입자를 "큰 모래알"로 생각하면 안 된다는 뜻.

> **결론: 점착 파라미터는 물리에서 유도하지 말고 거시 목표값에서 역산한다.**
> ```
> σ_t 1.5 kPa 목표,  d = 5cm,  ε = 0.4  →  (1-ε)/ε = 1.5
>   F = σ_t · d² · ε/(1-ε)  =  1500 × 0.0025 / 1.5  ≈  2.5 N
>   입자 하나 무게 (석영, 지름 5cm)                    ≈  1.7 N
>   →  결합 하나가 자기 무게의 약 1.5배를 버텨야 한다
> ```
> 이 **"1.5배"** 가 [컴플라이언스](terms/compliance.md)·`breakStretch` 의 출발점이자 검산 지표다.
> ([결합 슬롯](../design/system-design.md) 12개면 입자 하나가 최대 18배까지 매달릴 수 있다.)

> **★ 무게 대비로 보면 더 극적이다** — 실제 모세관력은 `F = 2πRγ` (Lian 1993).
> ```
>              모세관력 F        입자 무게 W       F / W
>   d = 0.3mm   69 μN            0.37 μN          186 배     ← 뭉친다
>   d = 5cm     11.4 mN          1.70 N           0.007 배   ← 안 뭉친다
> ```
> `F ∝ d` 인데 `W ∝ d³` 이라 **끈끈함은 `1/d²` 로 죽는다.** 167배 키우면 28,000배 차이.
> 필요한 2.5 N 은 실제 11.4 mN 의 **약 220배** — 그만큼 부풀린 값을 넣는 것이고,
> 그게 "5cm 입자는 큰 모래알이 아니다"의 정확한 정도다.

#### ★ Rumpf 식의 한계와 대응 문헌

이 식은 **1962년의 1차 근사**다. 어디가 왜 틀리는지가 이후 60년의 문헌이다.

| # | 가정 | 실제 | 대응 문헌 |
|---|---|---|---|
| ① | 파단면의 결합이 **동시에** 끊어진다 | [순차 파단](terms/progressive-failure.md) — 균열이 지퍼처럼 번진다. **σ_t 2~5배 과대** | **Kendall (1988), "Agglomerate strength", Powder Metallurgy 31** — Rumpf 정면 반론. 강도는 결합력의 합이 아니라 **결함 크기**가 정한다 (`σ_f ∝ K_IC/√c`) · Thornton, Ciomocos, Adams (2004), Powder Technology 140 — DEM 압축시험으로 확인 |
| ② | 모든 결합이 하중을 **고르게** 나눠 짊어진다 | **힘사슬** — 접촉의 40% 정도가 대부분을 짊어지고 나머지는 놀고 있다 | **Radjaï, Wolf, Jean, Moreau (1998), "Bimodal character of stress transmission in granular packings", PRL 80, 61** · Mueth, Jaeger, Nagel (1998), "Force distribution in a granular medium", PRE 57 — 힘 분포가 지수꼬리 |
| ③ | 결합 방향이 **등방 랜덤** | 다지면 이방성이 생긴다. 그리고 점착은 인장이 아니라 **전단**으로 진다 | **Radjaï & Richefeu (2009), "Bond anisotropy and cohesion of wet granular materials", Phil. Trans. R. Soc. A 367, 5123** — Rumpf 를 **조직 이방성 항으로 일반화**해 전단 `c` 로 준다 |
| ④ | 결합력 `F ∝ γ_lv·d` | 실제 다리 힘은 액체량·접촉각·**입자 간 거리**의 함수 | **Willett, Adams, Johnson, Seville (2000), "Capillary bridges between two spherical bodies", Langmuir 16** — 닫힌 해 · **Lian, Thornton, Adams (1993), J. Colloid Interface Sci. 161** — **파단 거리** `d_rupt ≈ (1+θ/2)·V^(1/3)` |
| ⑤ | 액체량과 무관 (pendular 영역만) | funicular·capillary 로 넘어가면 식이 달라진다 | **Schubert (1975), "Tensile strength of agglomerates", Powder Technology 11, 107** — 포화 영역별 확장. Scheel 2008 의 "고원"이 여기서 설명된다 |
| ⑥ | 크기 효과 없음 (강도가 시편 크기와 무관) | 클수록 취성 | **Bažant (1984), "Size effect in blunt fracture", J. Eng. Mech. 110** — J-7 제곱-세제곱과 **별개의 두 번째 크기 효과** |

> **우리에게 실무적으로 가장 값진 둘**
> ```
> Lian 1993 (④)          파단 거리 → breakStretch 를 물리에서 뽑는 유일한 경로.
>                        지금은 "1.3" 이 근거 없는 초기값이다
> Radjaï & Richefeu 2009 (③)  인장 σ_t → 전단 c 로 옮겨주는 보정.
>                        우리가 실제로 필요한 건 c 인데 Rumpf 는 σ_t 만 준다
> ```

①은 **고칠 게 아니라 살려야 하는 것**이라는 점에서 특이하다 — 순차 파단이 곧 ★덩어리 붕괴다
(→ [terms/progressive-failure.md](terms/progressive-failure.md)).
그래서 이 절의 결론은 "Rumpf 를 정확한 식으로 대체하자"가 아니라 **"Rumpf 는 상한으로만 쓰고
실제 값은 `H_c` 역산으로 교정한다"** 이다.

### B-S3. 점착에는 자가 없다 — `cohesion(W)` 를 Pa 로

마찰에는 34°라는 자가 있는데(A-R), **점착에는 없다.** `α = 1/cohesion(W)` 는 솔버 내부 숫자일 뿐이라
터널 결과를 문헌과 대조할 수 없다. 환산 경로는 이미 M0 안에 있다 — **수직 벽 검증이 그 자다.**

```
H_c = 4c/γ · tan(45° + φ/2)         Terzaghi 임계 절토고 (→ J-5)
→ 벽이 무너지기 시작한 높이에서 c[Pa] 를 역산
→ B-S1 의 2.4 kPa · B-S2 의 1.5 kPa 목표와 직접 비교
```

**정보성이던 벽 검증이 이걸로 점착의 교정 실험이 된다** — 3-0(경사판)이 마찰에 대해 하는 일과 같다.

| 문헌 | 내용 |
|---|---|
| **Richefeu, El Youssoufi, Radjaï (2006), "Shear strength properties of wet granular materials", PRE 73, 051304** | ★ **가장 직접적.** DEM + 실험으로 `c(W, d)` 를 준다. Rumpf 스케일을 입상체에서 검증 |
| Pierrat & Caram (1997), "Tensile strength of wet granular materials", Powder Technology 91 | σ_t 실측값. B-S1 의 2.4 kPa 대조용 |
| **Potyondy & Cundall (2004), "A bonded-particle model for rock", IJRMMS 41** | 결합 입자 모델의 거시강도 교정 표준. **결합 슬롯·`breakStretch` 설계에 직결** |
| Soulié et al. (2006), "Influence of liquid bridges on the mechanical behaviour of polydisperse granular materials" | 다분산일 때의 결합력 분포 |

### B-S4. ★★ D/d = 6 은 하필 **막힘이 시작되는** 값이다

터널 30cm ÷ 입자 5cm = **6**. 이 숫자가 사일로 아칭의 임계 부근이다.

| 문헌 | 내용 |
|---|---|
| **Zuriguel, Garcimartín, Maza, Pugnaloni, Pastor (2005), "Jamming during the discharge of granular matter from a silo", PRE 71, 051303** | 배출구/입자 비가 **5 부근에서 막힘 확률이 발산** |
| **To, Lai, Pak (2001), "Jamming of granular flow in a two-dimensional hopper", PRL 86, 71** | 같은 현상의 2D 원전. 아치가 저절로 생긴다 |

| **Magalhães, Atman, Combe, Moreira (2014), "Jamming transition in a two-dimensional open granular pile with rolling resistance", Papers in Physics 6, 060007** | ★★ **회전 저항이 임계 개구폭을 올린다.** 그림 6 실측: 회전마찰 없음 전이 **4~6d**, 있음 **7~9d** |

```
점착이 0이어도 6입자 폭 구멍은 기하학적으로 막힌다.
```

**★ 회전 저항이 들어가면 임계가 7~9d 로 올라간다 — 우리 6d 는 막힘 영역 안쪽이다.**
우리 입자는 회전 자유도가 없어 [구름 저항이 항상 켜져 있는 셈](terms/dem-calibration.md)이므로,
**터널이 서는 것이 점착이 아니라 회전 없음이 만든 아치일 수 있다.**
[B-S5](#b-s5--전단대가-터널보다-크다--틀리는-방향은-과대-안정) 의 "과대 안정" 경고에 **메커니즘과 숫자가 붙었다.**

> ⚠ 2D 원반 · 바닥 오리피스라 3D 터널 천장과 기하가 다르다. **자릿수와 방향만** 유효하다.

→ 그래서 아래 무점착 대조군이 **선택이 아니라 필수**다. `W = 0` 이 안 무너지면 그게 이 신호다.

→ **무점착 대조군 없이 통과한 터널은 맞는 답을 틀린 이유로 낸 것이다.**
`W = 0` 으로 같은 터널을 뚫었을 때 **무너져야** 3-1의 통과가 의미를 갖는다.

### B-S5. ★★ 전단대가 터널보다 크다 — 틀리는 방향은 **과대 안정**

**Mühlhaus & Vardoulakis (1987), "The thickness of shear bands in granular materials"** — Géotechnique 37(3), 271

```
전단대 두께 ≈ 8 ~ 16 · d50
d = 5cm  →  40 ~ 80 cm  >  터널 지름 30cm
```

**붕괴 메커니즘 자체가 격자에 안 들어간다.** 그리고 이 오차는 방향이 정해져 있다 —
파괴면을 만들 자리가 없으니 **안 무너지는 쪽으로** 틀린다.

> ⚠ **이 40~80cm 은 우리 숫자가 아닐 수 있다.** Mühlhaus & Vardoulakis 는 **Cosserat 연속체**이고,
> 전단대에 유한한 두께를 주는 **내부 길이 척도가 입자 회전(couple stress)에서 나온다** —
> 고전 연속체는 두께가 0 이다. **우리 입자는 그 변수를 갖고 있지 않다.**
> Iwashita & Oda (1998) 도 구름 저항 없는 원형 입자로는 *"뚜렷한 전단대가 생기지 않는다"* 고 한다.
>
> **결론(과대 안정)은 살아남을 것 같다** — Bardet (1994) 가 회전 억제 시 `φ > φ_μ` 라 했으니 방향은 같다.
> **다만 근거가 바뀌면 처방이 바뀐다.**
>
> | 이유 | 처방 |
> |---|---|
> | 전단대가 터널보다 커서 안 들어간다 | **해상도로 해결.** 입자를 반으로 줄이면 띠도 반이 된다 |
> | 회전이 없어 띠가 실험과 다르다 | **해상도로 해결 안 됨.** 반으로 줄여도 회전은 여전히 없다 |
>
> → 두께를 **실측**해야 한다. 근거 → [terms/dem-calibration.md](terms/dem-calibration.md)

> ★ **그래서 M0의 진짜 차단 위험은 3-1(터널)이 아니라 3-2(덩어리 붕괴)다.**
> 과대 안정한 시뮬은 터널을 쉽게 통과시키고, 그 다음 **마른 성이 안 무너져서** 게임의 정체성을 죽인다.
> [milestones.md](../design/milestones.md)의 "실패하면 성 15채가 1.9채로"는 위험을 **거꾸로** 적은 것.

### B-S6. 업스케일 입자 — 무엇을 스케일해야 등가인가

| 문헌 | 내용 |
|---|---|
| **Feng & Owen (2014), "Discrete element modelling of large scale particle systems—I: exact scaling laws", Computational Particle Mechanics 1, 159** | 입자를 키울 때 **정확히 등가가 되는 스케일 법칙**. 우리가 하려는 일 그 자체 |
| **Coetzee (2017), "Review: Calibration of the discrete element method", Powder Technology 310, 104** | DEM 교정 종합 리뷰. **형상/입경 비의 수렴 조건**(대체로 10~20 이상 요구) |
| Roessler & Katterfeld (2018), "Scaling of the angle of repose test and its influence on the calibration of DEM parameters using upscaled particles", Powder Technology 330 | 업스케일 입자로 **안식각**을 맞출 때 생기는 왜곡 → 3-0 과 직결 |
| Ding et al. (2014), "Effect of model scale and particle size distribution on PFC3D simulation results", Rock Mech. Rock Eng. 47 | 입경이 거시 강도를 바꾼다는 정량 결과 |

**공통 결론: 특성 길이 / 입경 비가 10 미만이면 결과는 물성이 아니라 해상도가 정한다.**
우리는 **6**이다. 그래서 이진 판정으로는 원인을 못 가른다 → B-S8.

### B-S7. 터널 안정 그 자체 (지반공학)

| 문헌 | 내용 |
|---|---|
| **Davis, Gunn, Mair, Seneviratne (1980), "The stability of shallow tunnels and underground openings in cohesive material", Géotechnique 30(4), 397** | ★ **문자 그대로 이 질문의 논문.** 안정수 `N = γ(C + D/2)/c` 와 피복비 `C/D` 로 무지보 터널 성립 조건 |
| Iglesia, Einstein, Whitman (2014), "Investigation of soil arching with centrifuge tests", JGGE 140(2) | 트랩도어 아칭 — 폭 대비 언제 아치가 서는가. Terzaghi (1943) 의 현대 실험판 |
| Heyman (1966), "The stone skeleton" | K-4의 `t/R ≈ 0.106`. **해석해가 있는 유일한 눈금자** |

### B-S8. → M0 에 무엇을 바꾸는가

```
① 벽 검증을 정보성 → 점착 교정으로 승격.  H_c 에서 c[Pa] 역산      B-S3
② 무점착 대조군 추가.  W=0 터널은 무너져야 한다                    B-S4
③ 이진 판정 → D_crit(d) 스윕.  무너지는 지름을 잰다                B-S6
④ 아치 t/R = 0.106 재현으로 기하 해상도를 검증                     B-S7
⑤ breakStretch 를 상수 → W 의 함수로.  1.3 은 "매우 젖음" 값이다   B2
```

### B-S9. 용어 문서에만 있는 문헌 — 역참조

개념을 읽을 때 필요한 것이라 **내용은 `terms/` 에 두고 여기서는 소재만** 가리킨다.

| 문헌 | 무엇 | 어디 |
|---|---|---|
| **Skempton (1964)**, "Long-term stability of clay slopes", Géotechnique 14 | 지반공학 **순차 파단의 원전**. 첨두가 아니라 잔류강도로 무너진다 | [terms/progressive-failure.md](terms/progressive-failure.md) |
| Bishop (1967), "Progressive failure — with special reference to the mechanism causing it" | 메커니즘 정리. **J-11 의 Bishop 1955(절편법)와 다른 논문** | 〃 |
| Griffith (1921), Phil. Trans. R. Soc. A 221 | 균열이 번지느냐 멈추느냐는 힘이 아니라 **에너지**가 정한다 | 〃 |
| Satake (1982) | 조직 텐서(fabric tensor) 개념 | [terms/anisotropy-fabric.md](terms/anisotropy-fabric.md) |
| **Rothenburg & Bathurst (1989)**, Géotechnique 39 | **SFF 관계의 원전** (2D) | 〃 |
| Ouadfel & Rothenburg (2001), Mechanics of Materials 33 | 3D 확장. `q/p = (2/5)Σa` 의 `2/5` | 〃 |
| **Roessler, Richter, Katterfeld, Will (2019)**, "…part I: Solving the problem of ambiguous parameter combinations", Powder Technology 343 | **교정 모호성의 원전.** 실험 하나로는 파라미터 조합이 안 정해진다 | [terms/dem-calibration.md](terms/dem-calibration.md) |
| **Roessler & Katterfeld (2018)**, Powder Technology 330 | 업스케일 입자에서 **전단 상자가 크기 불변 + 빠르다.** B-S6 에도 있다 | 〃 |
| **Wensrich & Katterfeld (2012)**, "Rolling friction as a technique for modelling particle shape in DEM", Powder Technology | 구름 마찰 = 모양의 대역. **A-R3 의 "회전 없음은 문헌 밖"에 부분적 답** | 〃 |
| Coetzee & Scheffler (2023), Processes 11(1), 5 | 점착 재료 교정은 아직 미성숙 — B-S3 을 문헌 쪽에서 확인 | 〃 |
| **Chen, Ly, Wojtan (2025), "Numerical Homogenization of Sand from Grain-level Simulations", SIGGRAPH Asia / TOG (DOI 10.1145/3763344)** | **알갱이 형태 → 거시 거동**을 알갱이 DEM 에서 접는다. 구 → dolos → hexapod → dodecafang 순으로 마찰·얽힘이 커지고 **물 없이 형태만으로 더미가 응집**한다. 코드·데이터 공개 | #25·#34 의 "회전 잠금 구의 기하 맞물림 = μ 위의 ~25°" 의 학술판. 우리 μ 0.15 유효값은 이 형태 축을 μ 하나로 접은 것. 회전 자유도를 넣을지 말지의 근거 ([references.md §4](references.md)) |
| Roessler & Katterfeld (2019), Particuology | **젖은 모래** 교정 절차. 원통 인상 + 인상 속도 축 | 〃 |
| **Richter et al. (2022)**, "Shear lid motion in DEM shear calibration…", Powder Technology | 전단 뚜껑의 수직 자유도가 내부마찰각을 바꾼다 | [terms/shear-box.md](terms/shear-box.md) |
| ASTM D3080 / D6528 | 전단 상자-입경 비 표준 (`W/d ≥ 10`). DEM REV 는 `> 12.5` + 3,000 입자 | 〃 |

**③이 판정의 핵심이다.**

```
D_crit 이 cm 로 수렴 (2.5cm · 1.25cm 두 해상도에서)  → 물리를 풀고 있다. 5cm 채택
D_crit ∝ d (항상 6입자 근처)                        → 해상도가 답을 정한 것. 30cm는 의미 없음
```

> ⚠ **거짓 통과 분기가 있다.** 회전 자유도 부재는 **`d` 와 무관한 오차**라 입자를 반으로 줄여도 똑같이 틀린다
> → **`D_crit` 이 cm 로 수렴한다** → 위 판정이 "물리를 풀고 있다" 로 읽는다.
> **틀린 값으로 수렴한 것을 맞았다고 읽는 것이다.**
>
> → 세 번째 분기: **cm 로 수렴하되 그 값이 [B-S7](#b-s7-터널-안정-그-자체-지반공학) Davis 1980 의
> 안정수 `N` 예측과 어긋나면** 해상도가 아니라 **모델(회전 부재)** 이다. → [B-S5](#b-s5--전단대가-터널보다-크다--틀리는-방향은-과대-안정)

기존 실패 분기의 "1.25cm 진단 1회"가 이미 이 구조의 절반이다.
**한 점이 아니라 두 곡선으로 만들면 판정이 훨씬 강해지고 비용은 거의 같다** — 무너지는 큰 구멍은 빨리 끝난다.

---

## C. 실시간 근사 — PBD 입자

### C1. Macklin, Müller, Chentanez, Kim (2014)
**"Unified Particle Physics for Real-Time Applications"** — SIGGRAPH 2014, NVIDIA
→ 이후 **NVIDIA Flex**가 됨

**모든 물체를 같은 반지름의 입자로 만들면 상호작용이 공짜가 된다.**

**전제: PBD (Position Based Dynamics)**
```csharp
v += gravity * dt;
Vector3 p = x + v * dt;                        // 1. 제약 무시하고 예측

for (int i = 0; i < iterations; i++)
    foreach (var c in constraints) c.Project(ref p);   // 2. 위치를 직접 밀어 제약 만족

v = (p - x) / dt;                              // 3. 속도는 위치 변화에서 역산
x = p;
```
힘을 계산하지 않고 위치를 옮긴다 → **절대 폭발하지 않음(무조건 안정)**.
대가는 물리적 정확성 — [강성](terms/stiffness.md)이 반복 횟수와 dt에 의존.
→ **실제 구현은 XPBD (Macklin et al. 2016)를 쓸 것.** 강성을 물리 단위로 지정 가능

**통일 표현**

| 재료 | [제약](terms/constraint.md) |
|---|---|
| 강체 | [shape matching](terms/shape-matching.md) |
| 변형체 | 느슨한 shape matching |
| 천 / 밧줄 | 거리 + 굽힘 제약 |
| 유체 | 밀도 제약 (= Position Based Fluids) |
| **입상체(모래)** | **접촉 제약 + 마찰** |

→ 충돌 판정이 전부 구-구 하나로 통일. **파도와 모래의 양방향 상호작용이 거저 나옴**

**★ 실측표 (Table 1, GTX 680, 프레임 16 ms 고정) — 2026-09-14 원문 확인**
```
Bunny Pile    44k 입자   서브스텝 2 × 반복  2    3.8 ms
Sandcastle    73k        서브스텝 2 × 반복 12   10.2 ms     ← 마른 더미 + 위치 마찰, 결합 없음 (Fig. 11)
Water Balloons 29k       서브스텝 3 × 반복 12   12.1 ms
```
Sandcastle = 초당 1.7억 입자·반복. 우리 20만 × 120 × 60fps = 14.4억 → **GTX 680 의 8.4배** ([m0b-spike §2-2-a](../design/m0b-spike.md) 사전 추정의 기준점 — Green 의 DEM 반복 1 보다 이쪽이 같은 구조다).
Fig. 11: "위치 마찰은 300프레임 뒤에도 가파른 더미를 유지, 옛 PBD 마찰은 거의 다 무너짐" — 우리 #24 크리프 그림. §4.5 **입자 슬리핑**: "스텝 끝에 제약이 다 안 맞으면 드리프트 → 속도가 문턱 아래면 얼린다" — 업계의 크리프 처방은 얼리기, 우리는 워밍(#24).
§6.1 은 **"마찰 강도가 반복 수에 다소 의존한다"** 를 한계로 명시한다.

**GPU를 위한 장치**: Gauss-Seidel(순차) 대신 Jacobi(병렬) + **제약 평균화** + **SOR**.
한 입자에 제약 N개가 동시에 밀어 과보정하는 걸 개수로 나눠 막고, 1보다 큰 계수로 수렴 회복.

**마찰** (모래가 되는 지점): 힘이 아니라 위치 보정으로.
```
법선 보정량 Δn 계산 → 접선 상대이동 Δt를 되돌림, 단 μ·|Δn| 로 클램프
```
완전히 되돌림 = 정지 마찰 / 클램프됨 = 운동 마찰. **A2의 [리턴 매핑](terms/return-mapping.md)과 같은 구조.**
이 마찰만 제대로 넣으면 안식각이 나온다.

> ⚠ **이 클램프는 반복마다 예산이 새로 주어진다.** 반복이 많으면 접선 변위를 결국 전부 지워
> **반복 횟수가 마찰 계수 역할을 한다** — μ는 도달점이 아니라 도달 시점만 바꾼다.
> M0에서 실측으로 확인했다(각 22.7→55.8°, 반복 16↑에서 마른 기둥이 수직으로 섬).
> → 해결은 **C2**. ([m0-log.md](../design/m0-log.md) 실행 #4)

**cohesion / adhesion 파라미터** — 여기가 우리 지렛대.
```csharp
particle.cohesion = cohesionCurve.Evaluate(saturation);
particle.friction = frictionCurve.Evaluate(saturation);
```
A1의 결론을 실시간 가격에 사는 방법. 포화도가 계산되어 나오는 게 아니라 우리가 칠해 넣는다.

**언리얼 현실**
- Flex의 UE4 브랜치는 있었으나 **UE5에는 없음**. NVIDIA가 GameWorks UE 브랜치를 접었고 UE5는 Chaos를 씀
- **(A) Niagara로 직접 구현 ← 가장 현실적**
  - `Simulation Stages` → PBD 반복 루프
  - `Neighbor Grid3D` → 입자 [이웃 탐색](terms/neighbor-search.md) (논문의 균일 격자 구조 그대로)
  - Niagara Fluids 예제가 이 구조로 돼 있어 뼈대를 재사용 가능
- (B) PhysX 5 (오픈소스, PBD 파티클 내장) 직접 연동 — 통합 비용 큼

### C2. Müller, Macklin, Chentanez, Jeschke, Kim (2020)
**"Detailed Rigid Body Simulation with Extended Position Based Dynamics"** — SCA 2020 / CGF 39(8)
→ **C1의 마찰을 XPBD 승수로 다시 쓴 판.** M0에서 원문 대조함 (§3.5–3.6)

**접촉마다 승수 두 개를 0으로 초기화한다** — `λn`(법선) · `λt`(접선). 서브스텝마다 새로.

```
법선      침투 d = (p1−p2)·n,  d ≤ 0 이면 건너뜀
          Δx = d·n 을 α = 0 과 λn 으로 적용            ← λn 누적

정지마찰  Δp   = (p1−p̄1) − (p2−p̄2)                   p̄ = 서브스텝 적분 전 위치
          Δp_t = Δp − (Δp·n)n
          Δx = Δp_t,  단 λt < μs·λn 일 때만            ← ★ 게이트. 전부 아니면 전무
```

**정지마찰은 위치, 동마찰은 속도.** 위치 풀이가 끝난 뒤 속도 패스를 따로 돈다.

```
Δv ← −(v_t/|v_t|) · min(h·μd·|f_n|, |v_t|)        f_n = λn / h²   ← 실제 법선력
```

`min`이 "보정이 속도 자체를 못 넘는다"를 보장 → **무조건 안정**이라고 명시.
같은 패스에서 반발도 처리하는데, **떨림 방지로 `|v_n| ≤ 2|g|h` 면 `e = 0`**.

| 우리에게 중요한 것 | |
|---|---|
| `f_n = λn/h²` | 하중이 마찰에 정직하게 들어온다. C1의 침투량 근사가 못 하던 것 |
| **반복은 1회** | 표 1이 전부 `iters/substep = 1`. substep 10~40 × 반복 1 |
| 브로드페이즈 | **프레임당 1회** (AABB를 `k·Δt·v`로 부풀림, `k=2`). 좁은 판정만 서브스텝마다 |
| 입자에 적용 시 | 회전이 없어 `r1·r2`·관성텐서가 사라짐. `p̄ = PrevPos`, 질량 동일이라 `Δλ = d/2` |

### C3. Guendelman, Bridson, Fedkiw (2003)
**"Nonconvex Rigid Bodies with Stacking"** — SIGGRAPH 2003 / TOG 22(3), 871–878
→ **깊은 더미에서 하중이 바닥까지 안 가는 문제의 정본.** 처방보다 **진단과 경고**가 값지다.

**진단이 우리와 같다.** 접촉을 전파 모델로 풀면 스택에서 반복이 많이 필요하고,
모자라면 큐브가 서로 파고들기 시작한다(논문 Figure 6 중앙).
= Jacobi 한 스윕에 접촉 한 칸씩만 정보가 가는 문제.

**§8.1 접촉 그래프**
- 물체를 **하나씩 따로** 중력에 떨어뜨려(나머지 고정) `Δt`(스텝 정도) 동안 간섭을 기록 →
  **떨어진 쪽으로 향하는 유향 간선**
- DFS 두 번으로 강결합 성분을 접어 **DAG**
- 큐브 스택 → 바닥에서 위로 한 칸씩. **원형으로 늘어선 도미노 → 전부 한 레벨**
- 레벨 `i` 처리 = 레벨 내부 접촉 + **하위 레벨과의 접촉**을 리스트로 모아 여러 번 반복
- 전체 레벨을 **여러 번** 훑는다

**§8.2 shock propagation** — **마지막 스윕에서만**
```
레벨 0 처리 → 레벨 0 전체를 무한 질량 (K 행렬 = 0)
레벨 1 처리 → 레벨 1도 무한 질량
...                                  ← 전 레벨을 딱 한 번만 훑는다
```
무한 질량이 된 물체는 위 레벨의 임펄스에 안 밀리므로 **위쪽이 비켜나야 한다.**
같은 레벨끼리는 둘 다 아직 유한 질량이라 평범한 접촉 처리와 같다 →
**느린 수렴이 강결합 성분이라는 작은 그룹 안으로 국소화된다.** 이게 실제 이득이다.

**★ 논문이 직접 경고한 것 — shock은 반복의 대체가 아니다**

시소 위에 무거운 블록과 가벼운 블록을 올리는 실험(Figure 7):

> shock propagation만 돌리면(접촉 전파 단계를 빼면) 시소가 **가만히 있거나 아주 천천히 기운다
> — 무거운 블록의 무게를 느끼지 못하기 때문이다.**

```
접촉 전파 여러 스윕   ← 무게를 느끼게 하는 단계 (반복이 많이 필요한 바로 그것)
      ↓
shock 스윕 1회        ← 수렴을 강제로 끝내는 마무리
```
실사용값: **충돌 5회 / 접촉 10회 / shock 1회.** 물리를 만드는 건 접촉 반복 10회다.

> ⚠ **`λn`이 하중을 못 받는 상태에서 shock을 걸면 그 상태를 그대로 굳힌다.**
> 더미는 안 가라앉지만 여전히 무게를 모르고 `μ·λn` 예산은 비어 있다.
> 증상만 사라지고 **μ 무반응은 그대로 남는다.**

**우리에게 옮길 때의 벽 3개**

| 벽 | 내용 |
|---|---|
| 접촉 그래프 비용 | "하나씩 떨어뜨려보기 + DFS 2회"는 링 500개엔 되지만 **20만 입자엔 불가.** 근사는 지형 위 높이 — 하이트필드 조회가 O(1)이고 [정렬 기반 공간 해시](terms/spatial-hash.md)에 높이를 키로 넣으면 밴드가 공짜 |
| **★ 근사가 깨지는 곳이 하필 터널·아치** | 원형 도미노가 한 레벨로 묶이는 경우가 **정확히 아치**다. 키스톤은 같은 높이의 양옆이 받치고, 터널 천장 아래는 빈 공간이다. **타협 불가 요구사항이 근사의 실패 지점에 있다** |
| 무한 질량이 모래엔 과함 | 강체는 관통만 막으면 되지만 모래는 아래층도 재배치·다져짐이 일어나야 한다. 얼리면 더미가 인위적으로 단단해져 **[안식각](terms/angle-of-repose.md)이 높게 측정된다** — 솔버 교정 실험이 오염된다. → 무한 질량 대신 **질량 스케일링**(Tonge et al. 2012) |

**결론 — 우리 순서**
```
1. λn(깊이) 프로파일을 ρgh 와 대조          ← 진단
2. 접촉 반복을 늘려 수렴 지점을 찾는다        ← 논문도 10회. 이게 물리를 만든다
3. 워밍 스타트로 그 반복 수를 되돌려 받는다    ← 정지 더미는 λn이 이미 맞은 상태로 시작
4. shock 은 마지막 1회 마무리로만            ← 아치 예외를 다룰 수 있게 된 뒤에
```
**3번이 우리에겐 shock보다 잘 맞는다.** 워밍 스타트는 "무게를 느끼는 상태"를 프레임 간에
**보존**하는 것이라 논문이 걱정한 부작용이 없다. shock은 그걸 **버리고 굳히는** 쪽이다.

원문: [PDF](https://www.cs.ubc.ca/~rbridson/docs/rigid_bodies.pdf) · [ACM DL](https://dl.acm.org/doi/10.1145/882262.882358)

### C4. Frâncu & Moldoveanu (2014) ★★
**"An Improved Jacobi Solver for Particle Simulation"** — VRIPHYS 2014, 125–134
→ **적층 하중 전달 문제에 가장 직접적인 논문.** 입자 + Jacobi + 마찰이 정확히 우리 설정이다.

**핵심은 항 하나**
```
평범한 Jacobi   λ^{l+1} = proj( λ^l − (ω/dᵢ)·r^l )
개선된 Jacobi   λ^{l+1} = proj( λ^l − (ω/dᵢ)·r^l − β_l·Δλ^l )      (38)
                                              ^^^^^^^^^^^^^ 직전 반복의 보정량
```
Conjugate Residuals의 하강 방향에서 유도했지만 결과는 **모멘텀(heavy-ball) 항**이다.
`β`는 전역 내적이 필요한 진짜 CR 공식 대신 스케줄로 근사한다.
```
β_l = min( a·(l/l_max)^b , 1 )        권장 a=1, b=0.6, ω=0.5      (36)
```
> ⚠ **CG/CR을 그대로 쓰는 게 아니다.** 전역 내적이 빠졌으므로 **정보는 여전히 반복당 한 칸씩** 간다.
> 효과는 다른 경로 — 깊은 스택은 조건수가 나쁜 계이고, heavy-ball 가속이 정확히 그런 계의
> 수렴 상수를 개선한다. 결과적으로 **GS급 수렴**(양방향 제약에선 종종 더 나음).
> 단방향(접촉)에서는 "항상 GS보다 낫지는 않았고 `a=2`로 조정"이 필요했다고 명시.

비용은 **제약당 float 하나(직전 `Δλ`) + 곱셈-덧셈 한 번.** XPBD가 이미 `λ`를 들고 있으니 필드 하나.
측정: 입자 시나리오 GS 5.2ms vs IJ 6.5ms (단일 스레드). 반복당 25% 비싸지만 **병렬화된다.**

**★ 우리 실험을 이미 했다** — §8.1 / Figure 3
입자 3000개를 떨어뜨려 만든 더미, `μ` = 0.1 / 0.2 / 0.3 / 0.4, **반복 15 · 서브스텝 1 · 60Hz · γ=0.5**.
> "마찰 계수 값이 커질수록 **안식각이 커지는 것에 주목하라.**"

**★★ §6 Sequential Positions (Algorithm 1) — 위치 마찰의 에너지 주입을 끊는 구조**

논문이 PBD 마찰의 병을 두 개로 진단한다.
1. 계산된 임펄스가 대개 **과도**하다 (높은 충돌 허용오차 없이는)
2. 마찰력이 **솔버가 끝난 뒤에 매우 거칠게 근사**된다

그리고 처방이 이것이다 — **"마찰을 PBD 솔버 안에 넣으려면 매 반복마다 속도를 명시적으로 갱신해야 한다."**
(Müller 2007은 끝에서 유한차분으로 근사하고, Jakobsen 2001은 Verlet에 맡긴다.)

```
for l = 0 .. lmax-1:
    β(l) ← (36)
    for each constraint Cᵢ:
        δ = Cᵢ(x)          위치 오차
        Jᵢ = ∇Cᵢ(x)        제약 방향
        ν  = Jᵢ v          속도 오차
        α  = ω·mₑ,   mₑ = 1/dᵢ
        r  = kv·ν + (kc/h)·δ                   ← ★ 속도·위치 오차를 섞는다
        Δλᵢ ← (38) 로 계산
        λᵢ  ← proj(λᵢ + Δλᵢ);  Δλᵢ = λᵢ − λ̄ᵢ    ← 누적 후 클램프 (Catto 2005)
    v = v +   W Jᵀ Δλ
    x = x + h·W Jᵀ Δλ                          ← ★★ 같은 임펄스로 v 와 x 를 함께 갱신
```

| 설정 | 결과 |
|---|---|
| `kv=0, kc=1` | 순수 PBD |
| `kv=1, kc=γ` | 일종의 비선형 VTS |
| **`kv=0.1`** | **PBD의 충격을 부드럽게** — 권장 출발점 |

> **★ 마지막 두 줄이 요점이다.** PBD는 위치를 밀고 나중에 `v = (p−x)/h`로 **속도를 역산**한다 —
> 위치 보정이 곧 속도가 되므로 GS 스윕 안에서 마찰 보정이 다음 접촉의 입력이 되는 **고리**가 생긴다.
> SP는 반대로 **임펄스 하나에서 `v`와 `x`를 함께** 낸다(`x`는 정확히 `h`배). 역산이 없으므로
> 마찰이 에너지를 주입할 경로가 원천 차단된다.

**§5 마찰** — Catto의 단순화(법선 푸시 상수)를 **일부러 안 썼다**. 정확한 결합을 위해.
사각뿔 모델(접촉당 접선 제약 2개) 또는 CCP 원뿔 투영(Tonge 2012).
> 마찰 최적화의 최후 수단은 **마지막에 한 번의 반복으로 후처리**하는 것인데(Müller 2007식),
> 이 방식은 **대개 약하고 비현실적인 마찰력을 만든다.**

**§3.4.1** — "임펄스를 그 물체에 붙은 제약 수 `n_bi`로 나누고 `ω`를 아예 빼도 된다."
= 우리가 겪은 **Jacobi 평균 모드**를 논문이 직접 언급한다. §4.3이 그 처방.

**§7 워밍 스타트** — "도움은 되지만 **GS에서만큼 극적이지는 않다.**" Jacobi 계열에선 기대치를 낮출 것.
그리고 이어지는 문장(2026-09-14 원문 재확인): **"직전 승수의 더 낮은 비율을 써야 했고, 떨림·불안정을 막으려 IJ 파라미터를 손봐야 했다."**
= Jacobi 에서 워밍은 **부분 워밍**(λ 의 일부만 이어받기)이 기본이다. 우리 `WarmStart` 가 이미 비율 파라미터라 축은 있다.

**§7 병렬 구현** — "Jacobi 의 직접적인 복제 + (37)의 개선". C++/OpenCL. 두 패스: ① 제약을 돌며 임펄스 계산 ② 입자를 돌며 인접 리스트로 모아 적용.
"멀티코어를 활용해 더 많은 입자를 실시간으로 — **다만 충돌 검출은 여전히 병목**." Tonge 블록 솔버 결합은 "could be" — 논문이 해본 것이 아니다.
**입자가 자기 것만 쓰는 gather 구조**라 [Niagara의 쓰기 제약](terms/simulation-stages.md)에도 안 걸린다.
논문 자신의 제안: **Tonge 2012 블록 솔버와 결합** — 워크그룹 안은 로컬 메모리로 GS,
워크그룹 사이는 개선된 Jacobi. **전파 깊이를 블록 크기만큼 한 번에 건너뛴다.**

**§9 결과** — Figure 7에서 GS / SOR(ω=1.2) / IJ를 비교하고 **IJ가 이긴다** → 단순 SOR 튜닝은 열등.
> ⚠ **논문의 SP 결과는 전부 "Sequential Positions using GS" 다** (Fig. 8 · Fig. 10 범례). SP 를 IJ(Jacobi) 형으로 돌린 결과는 논문에 없다 —
> 우리 M0-b 3-1 의 조합(SP + gather)은 **논문 밖**이다. 접촉 단독 IJ 는 "GS 와 비슷하되 항상 더 낫진 않다(a=2 로 조정)".
> "SP 는 VTS 보다 잘 수렴하지만 **반복이 충분할 때만**" (Fig. 10 은 반복 60) — #35 의 하한 120 과 같은 방향.
GS의 단점을 "제약 순서 편향 + 병렬화를 위한 배칭(그래프 컬러링)"으로 명시하고,
**IJ는 그 배칭을 불필요하게 만드는 것이 목적**이라고 위치 짓는다.
반복 수가 아주 낮으면 `ω`와 `b`를 더 낮출 것. 속도가 빠르고 물체가 작으면
**반복을 늘려도 안 되고 dt를 줄여야(서브스텝) 한다** — 서브스텝과 반복은 서로 다른 병을 고친다.

**★ 구조적 분기 — 이 논문을 채택하면 반복으로 돌아가야 한다**

| | Frâncu 2014 | Müller 2020 (C2) |
|---|---|---|
| 서브스텝 | **1** | 10~40 |
| 반복 | **15** | **1** |
| 마찰 | 접선 제약 2개 / CCP 원뿔 | λt 게이트 |

`β_l`이 반복 인덱스 `l`의 함수라 **반복 1회에서는 모멘텀이 생기지 않는다.**
그리고 SP는 `λn`·`λt`를 **같은 범위에서 누적하고 직접 클램프**한다(Catto 2005) —
누적 범위가 어긋나면 반복이 예산만 부풀리는 현상이 생긴다.

원문: [EG diglib](https://diglib.eg.org/handle/10.2312/vriphys.20141231.125-134)

### C. 보충

| 논문 | 내용 |
|---|---|
| Macklin & Müller (2013), "Position Based Fluids", SIGGRAPH | 유체의 밀도 제약. C1의 전제 |
| Müller et al. (2007), "Position Based Dynamics" | PBD 원조 |
| **Macklin et al. (2016), "XPBD: Position-Based Simulation of Compliant Constrained Dynamics"** | **실제로 쓸 버전.** 강성이 반복 횟수에 안 휘둘림. 단 **탄성 제약만** — 마찰은 다루지 않는다 |
| **Macklin et al. (2019), "Small Steps in Physics Simulation"** | 같은 예산이면 반복보다 서브스텝. **"반복 1회" 관행의 출처** — C1 마찰의 반복 의존이 안 보이게 된 이유이기도 하다 |
| Gao et al. (2018), "GPU Optimization of Material Point Methods", SIGGRAPH Asia | MPM을 GPU로 |
| Wang et al. (2020), "A Massively Parallel and Scalable Multi-GPU Material Point Method", SIGGRAPH | 위의 확장 |

---

### C5. GPU 병렬 솔버 — M0-b 의 갈림길 (2026-09-14)

> M0-a 의 솔버는 SP(C4 §6 Algorithm 1)를 **순차(GS) 순서로** 돌린다 — 제약마다 즉시 적용한다 (`SolveContactsSP`).
> GPU 는 그 순서를 못 지킨다. 세 갈래가 있고, **A 가 지금 코드에서 가장 가깝다.** 절차는 [m0b-spike.md](../design/m0b-spike.md).

| 갈래 | 논문 | 무엇 | 우리 쪽 |
|---|---|---|---|
| **A. Jacobi + 모멘텀 (gather)** | **C4 Frâncu 2014 §7** | 두 패스: ① 제약을 돌며 Δλ 계산 ② 입자를 돌며 인접 목록으로 **모아서** 적용. β 모멘텀이 GS 급 수렴. 워밍은 "GS 만큼 극적이진 않다" | ★ **1순위.** IJ 항(`PrevDLambdaN/Tan`)이 이미 있다 — 적용 시점만 바꾼다. **순서 무관 = 결정성 공짜** |
| **A′. 질량 분할** | **Tonge, Benevolenski, Voroshilov (2012), "Mass Splitting for Jitter-Free Parallel Rigid Body Simulation", SIGGRAPH / TOG 31(4)** | Jacobi 의 **유효 질량은 접촉 수로 나누되 임펄스는 전체 질량으로** 적용. 낮은 반복에서 떨림 없음. GPU 5000 강체 60fps | A 의 과보정(#4 "Jacobi 평균 모드")의 정식 처방. Frâncu §3.4.1 의 `n_bi` 나누기와 **같은 자리, 다른 수식** — 그쪽은 전체 질량으로 푼 임펄스를 뒤에서 N 으로 나누고(우리 #4), 이쪽은 **질량을 N 으로 쪼갠 가상 부분체에 대해 정확히 풀고** 합친다. 접촉 수가 다른 두 입자(12 대 1)를 각자 무게로 다루므로 수렴이 살아남는다. LCP 해로의 수렴 증명 있음. A 가 흔들리면 첫 손질. ⚠ 본문 미열람(저자 사이트 차단) — 초록 + Frâncu 의 인용으로 정리 |
| **A″. 블록 솔버 (지역 GS + 경계 Jacobi)** | C4 Frâncu §7 말미 ("could be") · ~~Tonge 2012~~ (⚠ 2026-10-07 정정: Tonge 의 "블록"은 **물체 쌍의 접촉 패치**이고 블록 사이는 전부 질량 분할 Jacobi 다 — 공간 블록 GS + 경계 Jacobi 는 우리 발명이지 Tonge 가 아니다. 아래 C5 Tonge 읽기) | 정렬 해시의 연속 구간을 **워크그룹 하나 = 블록**으로 `groupshared` 에 올려 블록 안은 GS 로 여러 번, 블록 경계 접촉만 외부 반복마다 Jacobi. **전파 깊이가 접촉 한 칸 → 블록 한 변**. 블록 안 순차 + 블록 간 Jacobi 라 결정성도 유지 | ★ 256 입자 ≈ 30cm 블록 = **터널 아치 경로 길이**. #35 가 반복 120 을 요구한 아치가 블록 하나에 들어간다. 대가: 경계 입자 비율 · 결합이 블록을 가로지를 때 12슬롯 재배치 · 구현 난도. **B 의 대안** — 컬러링은 전역, 블록은 지역이라 문제 크기가 블록 크기와 같은 우리 쪽이 더 맞는다 |
| **A″-b. 클러스터 컬러링** | **Ton-That, Kry, Andrews (2023), "Parallel Block Neo-Hookean XPBD using Graph Clustering", Computers & Graphics 110** ([프리프린트](http://profs.etsmtl.ca/sandrews/pdf/xpbdBlockNeo_MIG22_preprint.pdf)) | XPBD 제약 그래프를 **작은 클러스터(K_s=5)로 묶고 클러스터 그래프를 컬러링**. 클러스터 안은 순차(GS), 같은 색 클러스터는 병렬, 색은 순차. 색 수 40~104 → 17~26. 클러스터링은 **전처리**(BFS 탐욕) | A″ 와 B 의 중간이고 **XPBD 라 우리 수식 그대로**. ⚠ 결론에 명시: "동적 제약(접촉)은 다루지 않았다 — 매 프레임 슈퍼노드 그래프에 넣을 효율적 알고리즘이 필요". 그런데 **우리 결합은 정적**(영구 목록, `FormBonds` 때만 생김) → 결합은 클러스터 컬러링, 접촉은 gather 로 **가르는** 설계가 자연스럽다. #35 의 접촉/결합 예산 분리와 같은 절단선 |
| **B. 그래프 컬러링 GS** | **Fratarcangeli, Tibaldo, Pellacini (2016), "Vivace: a Practical Gauss-Seidel Method for Stable Soft Body Dynamics", SIGGRAPH Asia / TOG 35(6)** | 매 프레임 **무작위 컬러링**으로 제약을 색별 배치. 색 안은 병렬, 색 사이는 순차 → GS 수렴을 그대로 가져간다. ms 예산의 게임 전제 | A 가 34°·터널을 못 지키면. 비용 = 컬러링 패스 + 색 수만큼의 동기화. 결정성은 색 배정이 결정적이어야 한다 |
| **C. 순서로 전파 앞당기기** | **Erleben (2007), "Velocity-based Shock Propagation for Multibody Dynamics Animation", TOG 26(2)** · C3 Guendelman 접촉 그래프 | GS 는 접촉 하나당 반복 하나씩만 정보가 가므로 **쌓인 높이만큼 반복이 필요** — 바닥→위 레벨 순서로 한 스윕에 스택을 관통시킨다 | 반복 120(#35)의 **근본 원인**(경로 길이)을 치는 카드. A/B 위에 얹는다. **⚠ C3 의 벽 셋이 그대로 적용된다** — 접촉 그래프 비용 · **아치가 근사의 실패 지점** · 무한 질량은 모래에 과함. C3 결론(워밍 스타트가 shock 보다 낫다)을 M0-a #24 가 실증했으므로 Erleben 은 **안 읽어도 된다** — "경로 길이만큼 반복" 진단은 C3 §8.1 에 이미 있다. 결합을 클러스터 컬러링으로 가르면(A″-b) 이 카드의 필요성도 같이 내려간다 |

**워밍 스타트의 GPU 형태** — **Catto (2005), "Iterative Dynamics with Temporal Coherence", GDC.** 접촉에 ID 를 붙여 λ 를 프레임 간 이어 붙이는 원전.
정렬 해시가 매 프레임 입자를 재배치하므로 λ 는 **쌍 ID `(min i, max j)` 해시 슬롯**으로 찾아야 한다.
⚠ 충돌하는 두 실측: M0-a #24 "워밍 없으면 크리프 0.08 cm/s" vs Frâncu §7 "Jacobi 에선 워밍이 GS 만큼 극적이지 않다" → M0-b ② 가 잰다.

**블록 솔버 계보** — Tonge 2012 초록 "접촉을 블록 단위로 풀어 PGS 급 성능"(본문 미열람) · Harada (2011), "A Parallel Constraint Solver for a Rigid-Body Simulation", SIGGRAPH Asia Sketches — GPU 배칭의 초기 형태(Frâncu 의 [Har09] 계열) ·
Kale & Kry (2024), "Distributed Simulation of Large Multi-body Systems", arXiv 2403.17261 — 파티션 경계 물체를 **겹치게 두고 블렌딩**(Schwarz 식), CPU/네트워크, 안은 PGS. 우리 GPU 워크그룹엔 안 맞지만 "경계 입자를 두 블록이 같이 갖는다"는 처리는 A″ 의 경계 문제에 참고.

**Tonge 2012 읽기 (2026-10-07, 특허 US10776532 본문 + 초록. 논문 PDF 는 못 열었다)**
- **문제 설정**: 낮은 반복에서 PGS 는 잔차를 "마지막에 푼 접촉은 깨끗, 먼저 푼 접촉은 오차"로 순서에 따라 나눠 주고, 그 분포가 프레임마다 바뀌면 정지 물체가 떤다(jitter). 병렬에서 PGS 순서를 지키기는 "매우 어렵다". Jacobi 는 순서 무관이지만 느리다.
- **스칼라 방법**: 각 물체를 접촉 수 n 만큼 부분체로 쪼갠다 — 부분체 하나에 접촉 하나. 유효 질량에서 질량 항을 n 으로 나누고(= 부분체 질량), 임펄스는 전체 질량으로 적용. 부분체들을 "고정 조인트"로 묶고 반복마다 **속도를 평균**해 하나로 되돌린다. 접촉당 스레드 하나, 컬러링 불필요. **LCP 해로 수렴함을 증명.**
- **블록 방법**: 블록 = **같은 물체 쌍 사이의 접촉 묶음**(충돌 검출이 한 쌍에 접촉점 여러 개를 내므로 "자연스러운 선택"). 블록 안은 PGS(한 스레드가 순차), 블록 사이는 Jacobi — 이때 질량은 접촉 수가 아니라 **물체가 속한 쌍(블록) 수** 로 나눈다. 블록당 스레드 하나.
- **결과**: GPU 5000 강체 더미, 떨림 없이 60 fps 이상. 반복 수·SOR 은 특허에 없음.
- **우리에게 뜻하는 것**
  - 입자는 쌍마다 접촉이 하나라 Tonge 의 블록 = 접촉 하나 → **블록 방법이 스칼라 방법으로 퇴화**한다. 즉 우리 "전부 gather + 질량 분할"(#36 1단계·2단계, 더미 통과 크리프 0.003)이 **Tonge 그대로**이고, 그가 증명한 수렴이 그 경로의 뒷배다.
  - **공간 블록 안 GS + 경계 Jacobi(①-b·②)는 Tonge 에 없다.** Frâncu §7 의 "could be" 한 줄에서 우리가 만든 조합이고, #38 의 더미 크리프가 그 조합의 첫 실측이다. papers 의 A″ 행에 "Tonge 가 원전" 이라 적은 것은 틀렸다 — 정정.
  - Tonge 가 Jacobi 를 택한 이유가 "병렬에서 PGS 순서 유지가 매우 어렵다" 인데, Harada 는 같은 해에 체스판으로 그걸 했다. 두 길의 차이는 **런치 수**(Harada 8배)와 **결정성/순서 의존**(Tonge 무관)이다.
  - 우리 결합 시험이 전부 gather 에서 깨진 것(#36 ④)은 Tonge 의 틀 밖이다 — 그는 접촉만 다뤘고, 양방향 컴플라이언스 결합 + 단방향 접촉이 섞인 그물의 Jacobi 수렴은 다루지 않았다.

**A 안의 원전 — Harada 의 2단계 배칭 (2026-10-07 확인, m0-log #38)**
- **Harada (2011), "A Parallel Constraint Solver for a Rigid Body Simulation", SIGGRAPH Asia 2011 Sketches 22:1–2** — 스케치 초록은 ACM 벽에 막혀 못 읽었다. 내용은 아래 둘로 확인.
- **Harada (2014), "Two-Level Constraint Solver and Pipelined Local Batching for Rigid Body Simulation on GPUs", GPU Pro 5, pp. 451–468** — 제목이 곧 방법이다: **1단계 공간 셀 배칭 · 2단계 셀 안 로컬 배칭**.
- **Bullet 3 OpenCL 파이프라인 (Harada 작성, AMD 2012, zlib)** — `src/Bullet3OpenCL/RigidBody/b3Solver.cpp` · `b3Solver.h` · `kernels/batchingKernels.cl`. 코드가 곧 원전:
  - 공간을 `N_SPLIT 8×4×8 = 256` 셀로 자르고, **`B3_SOLVER_N_BATCHES = 8`** — 반복마다 셀을 8단계로 나눠 `x,y,z 홀짝`(`cellBatch & 1`, `& 2`, `& 4`)이 같은 셀끼리만 동시에 푼다. **3D 체스판 8색이 그대로 있다.**
  - 접촉 쌍은 **bodyA 의 위치**가 든 셀에 소속. 셀 하나 = 워크그룹 하나.
  - 셀 안: `batchingKernels.cl` 이 "사용 중인 물체" 비트마스크(`ldsFixedBuffer`, `atom_or`)로 greedy 배칭 — 두 물체가 다 비어 있는 접촉만 같은 배치에. 정적 물체는 항상 비어 있는 것으로. 배치 최대 `B3_MAX_NUM_BATCHES 128`, 워크그룹 64.
  - 반복 루프: `for iter: for cellBatch 0..7: 그 색의 셀들을 커널로` — 접촉 패스와 마찰 패스를 따로 두 번.
- **Harada 2011 스케치 슬라이드 읽기 (2026-10-07, SlideShare 원본 슬라이드. GPU Pro 5 챕터 본문은 O'Reilly·T&F 벽)**
  - 동기: PGS 는 "제약 사이의 의존" 때문에 병렬이 안 되고, **"한 번에 만드는 병렬 배치는 실패한다"**(충돌 X 표시 그림).
  - **전역 분할**: "쌍을 공간으로 나눈다 — 쌍의 셀 번호 계산 → GPU radix sort 로 셀 순서 재배열". "각 셀은 독립 — 인접 셀만 빼고" → 2011 슬라이드는 **4색(green·orange·red·blue), 디스패치 4회** (2D 격자). 2012 Bullet3 코드에서 3D 8색이 됐다.
  - **로컬 배칭**: 셀 하나 = SIMD(64) 하나. "독립 배치를 어떻게 뽑아 SIMD 를 채우나" → **반복적 병렬 배치 생성**: LDS 에서 모든 스레드가 동시에 자기 쌍을 배치에 넣어 보고 충돌하면 다음 반복으로. "한 번에 안 돼도 몇 번 돌리면 좋아진다 · 몇 반복 뒤엔 단일 스레드 배칭보다 배치 품질이 좋다".
  - **파이프라이닝 = 스트리밍**: 셀의 쌍이 LDS 에 안 들어가면(슬라이드: "셀 하나에 100만 쌍") 로컬 버퍼를 채우고 → 배치 생성 → 전역 메모리로 내보내기를 창(window)처럼 흘린다. 그리고 "배치 관리가 전부 CPU 에 있던 것"을 **GPU 가 스스로 디스패치**하도록 옮겼다 — CPU 디스패치 수 감소.
  - 결론 슬라이드: "2단계 배치 생성 · CPU 디스패치 수 감소 · GPU 가 스스로 디스패치".
- **Coumans GDC 2013 슬라이드 읽기** — "쌍 제약은 GS 식으로 **순차**로 풀어야 최신 속도를 쓴다 · **Jacobi 는 GS 만큼 수렴하지 않는다**" → 배칭(= 그래프 컬러링)으로 쓰기 충돌을 피한다. "1단계: 균일 격자로 쪼개 **이웃하지 않는 셀**을 독립 컴퓨트 유닛에 · 2단계: 유닛 안 배칭". **"보통 반복 4~10, 반복마다 배치 10~15개"**. 성능 수치는 "예비"라 인용 안 함.
- **우리에게 뜻하는 것**: ① 블록 안 컬러링은 Harada 의 "반복적 병렬 배치 생성"을 groupshared 에서 그대로 하면 된다 — 색(배치) 10~15개가 실측 기준점. ② 그들은 반복 4~10 이라 8색 × 15배치 가 싸다. 우리 120 이면 **반복당 8 디스패치 × 120 = 960, 배리어 라운드 15 × 120 = 1800** — A 안은 C 안(접촉 반복 30) 없이는 못 선다. ③ "GPU 가 스스로 디스패치"는 우리 RDG 740패스/프레임(3000개에서 21 ms 바닥)의 처방 후보 — 간접 디스패치 + 패스 병합.
- **Coumans (2013), "GPU Rigid Body Simulation", GDC 2013** ([GDC Vault](https://gdcvault.com/play/1017756/GPU-Rigid-Body)) — 위 파이프라인의 발표. "10만 활성 강체 · 안정 적층 · 실시간".
- **Tonge 2012** 초록의 "block-based contact solving" 도 같은 계보 — 질량 분할은 그 블록의 **경계**를 Jacobi 로 두기 위한 장치였다. 우리 ①-b/② 가 그 변형이고, #38 이 그 경계가 마른 더미를 못 받친다고 쟀다.
  (⚠ Tonge 의 NVIDIA 특허 US11256835 는 "물체를 접촉 수만큼 부분체로 쪼개 접촉당 스레드 하나" — 질량 분할의 특허판이고 격자 배칭은 아니다.)
- **Fratarcangeli & Pellacini (2015), "Scalable Partitioning for Parallel Position Based Dynamics", CGF 34(2) 405–413** — 제약 그래프 greedy 컬러링을 GPU 커널 호출 수 줄이기용으로 (phantom 제약을 넣어 q-색으로). 블록 안 2단계의 PBD 판. Vivace(2016)가 접촉까지 확장.
- 우리 A 안 = Harada 의 2단계 그대로 + 셀 안 배칭을 Fratarcangeli 식 컬러링으로. 다른 점: 입자라 "물체 위치" 가 입자 중심이고, 블록 한 변(30cm) ≥ 탐색 반경(≤10cm) 이 체스판 조건. Harada 가 8색을 쓰고도 Flex 가 Jacobi 로 간 이유(런치 비용 × 반복 수)는 #38 C 안(접촉 30 반복)이 답해야 한다.

**D′ 후보 — APGD (Nesterov 가속 투영 경사법) 읽기 (2026-10-07)**
- **Mazhar, Heyn, Negrut, Tasora (2015), "Using Nesterov's Method to Accelerate Multibody Dynamics with Friction and Contact", ACM TOG 34(3), DOI 10.1145/2735627** — 본문 PDF 는 Parma 저장소가 Cloudflare 벽. 초록: "GS 대비 **1~2자릿수** 빠르고, GS 와 달리 **쉽게 병렬화**되어 수백만 물체". Chrono 엔진의 기본 솔버(`ChSolverAPGD`, 입상체용).
- **Heyn (2013), PhD thesis, UW-Madison, Ch.4 "Iterative Methods for DVI Formulation"** ([PDF](https://sbel.wisc.edu/wp-content/uploads/sites/569/2018/05/TobyHeynThesis_PhDfinal.pdf)) — APGD 의 원출처. 읽은 것:
  - 문제: 접촉·마찰을 **원뿔 상보성 문제(CCP, Anitescu·Tasora 의 볼록 완화)** 로 두고, 한 스텝의 임펄스 γ 를 `min ½γᵀNγ + rᵀγ s.t. γ ∈ 마찰 원뿔` 로 푼다. N = DᵀM⁻¹D (접촉 야코비안·질량), r = 자유 속도.
  - Jacobi·GS 는 이 QP 의 투영 Jacobi/GS 다 (§4.1). "GS 가 보통 낫다, 특히 **중복 접촉**에서. Jacobi 는 병렬이 쉽다. Jacobi 는 ω 1.0 에서 자주 실패해 **ω 0.3** 을 썼다" — 우리 #4 "Jacobi 평균 모드" 와 같은 관찰.
  - **APGD 알고리즘 (§4.4.4)**: y₀=γ₀, θ₀=1, L 초기 추정 → 반복마다 `g = Ny − r` · `γₖ₊₁ = Π_K(y − g/L)` · 백트래킹(충분 감소 안 되면 L 두 배) · Nesterov 모멘텀 `θₖ₊₁ = (−θ² + θ√(θ²+4))/2`, `β = θ(1−θ)/(θ²+θₖ₊₁)`, `y = γₖ₊₁ + β(γₖ₊₁ − γₖ)` · **적응 재시작**(gᵀ(γₖ₊₁−γₖ) > 0 이면 모멘텀 리셋) · **fall-back**(잔차 최소 해를 기억해 돌려준다 — 조기 종료 안전) · L ← 0.9L 로 스텝 키우기. 수렴 O(1/k²) (투영 경사 O(1/k)).
  - **실측 (§4.7)**: 1000 구 더미 5초 유동 — JACOBI 49356 s · SOR 11580 s · **APGD 2403 s** (SOR 의 4.8배, Jacobi 의 20배). 4000 구 적층에선 "Jacobi 가 SOR 만큼 빠르고 APGD 가 둘의 9배". **더 높은 더미일수록, μ 가 클수록 APGD 의 이득이 커진다** — Jacobi 가 가장 빨리 망가진다. 동적(접촉 매 스텝 변함)에서도 준정적과 같거나 더 좋다.
  - 반복당 비용 = **Ny 곱 하나** = 모든 접촉에서 상대속도 한 번 계산 — Jacobi 한 스윕과 같은 완전 병렬 패스 2개(gather 임펄스 → 속도, 속도 → 접촉 잔차). 순서 무관 → 결정성 공짜.
- **우리에게 뜻하는 것**
  - #38 의 메모리 바닥(반복당 ≈1 ms @15만)은 패스 구조가 아니라 **반복 수**로만 깎인다. APGD 가 GS 의 1/5~1/10 반복이면 120 → 15~25. **A 안(8색)이 못 건드리는 바닥을 건드리는 유일한 후보.**
  - 구조가 우리 "전부 gather"(Tonge 식 Jacobi) 와 같은 패스 꼴이라 **지금 GPU 코드에 모멘텀·투영·백트래킹만 얹으면 된다** — 블록·컬러링·8 디스패치가 다 필요 없다. 결정성(3-3)도 그대로.
  - 결합: 양방향 컴플라이언스 결합은 N 의 대각에 α/h² 가 붙은 정규화 항(XPBD 와 같은 꼴), 인장만(λ ≤ 0)·고원(−λmax) 은 상자 투영 — 같은 QP 안에 들어간다. 파단은 밖에서(지금과 같다).
  - 대가·불확실: ① 속도 수준 CCP 라 우리 SP(Frâncu: 속도+위치 잔차 섞음)의 위치 항(Kc/h·gap)을 r 에 넣는 꼴로 바꿔야 한다 — 수식은 같은 선형계라 가능하지만 검증 필요. ② 볼록 완화의 알려진 부작용(미끄러질 때 법선 방향 미세 들림) — Chrono 가 입상체에 표준으로 쓰므로 모래엔 수용 범위일 것. ③ 백트래킹의 `½γᵀNγ` 평가는 리덕션(전역 합) → 반복당 리드백 또는 GPU 리덕션 1회. ④ 워밍 스타트와의 궁합(Chrono 는 지원).
  - **다음 실험 (CPU, 하루)**: `FSandSpike` 에 APGD 반복을 넣고(-apgd) 더미(크리프)·터널·램프·절토를 반복 {20, 30, 60} 으로 돌려 GS 120 과 비교. 통과하면 GPU 는 gather 경로 그대로 + 모멘텀.

**공간 해시의 GPU 원전** — **Green (2010), "Particle Simulation using CUDA", NVIDIA whitepaper** (정렬 기반 균일 격자: 셀 키 → 정렬 → 셀 시작 테이블 → 27칸 순회) ·
**Hoetzlein (2014), "Fast Fixed-Radius Nearest Neighbors: Interactive Million-Particle Fluids", GTC** (counting sort 격자, 수백만 입자). system-design §4 의 4단계가 이것이다.
읽은 뒤(2026-09-14): **radix 가 아니라 counting sort** — "셀 순서만 필요하고 셀 안 순서는 무의미하니 자릿수가 아니라 셀 ID 로 1-radix" → 커널 15 → 4, 8M 점 4억 질의/초(Titan).
Green 은 셀 크기 = 지름 · loose grid(중심 셀 하나) · 27칸 · **정렬 순서로 데이터 재배치 시 45% 이득** · 65k 입자 175 fps (GTX 280, 반복 1) — [m0b-spike §2-2-a](../design/m0b-spike.md) 의 사전 추정 기준점.

### C6. Macklin, Storey, Lu, Terdiman, Chentanez, Jeschke, Müller (2019) ★★

**"Small Steps in Physics Simulation"** — SCA 2019, NVIDIA. 원문 읽음 (2026-10-25, m0-log #44 의 "깊은 더미가 안 멈춘다" 때문에).

**한 줄**: 같은 일량이면 **"큰 스텝 1번 × 반복 n" 보다 "작은 스텝 n번 × 반복 1"** 이 훨씬 잘 수렴한다. PGS 의 최적은 그 끝(반복 1)이다.

**왜** — 외력의 위치 효과가 `Δt²` 에 비례한다 (x̃ = x + Δt·v + Δt²·M⁻¹f). 스텝을 반으로 → 한 스텝의 위치 오차 1/4. 반복은 같은 큰 오차를 국소 전파로 천천히 줄일 뿐이다 (GS 의 국소성 = "오차 보정 전파가 느리다", 깊은 더미에서 치명적).

**알고리즘 (Alg. 1)**
```
충돌 판정 1회 / 프레임  (x, v 로 프레임 전체 궤적을 예측해 margin 안 쌍을 모은다)
for s in substeps:  Δts = Δtf / n
    예측 x̃ = x + Δts·v + Δts²·M⁻¹f
    제약 전부 1 회 (XPBD, λ 초기값 0 → Δλ = −C / (∇C M⁻¹ ∇Cᵀ + α̃))
    v = (x − x_prev) / Δts
```
- 접촉 집합은 프레임 동안 재사용 (우리 #3.5 와 같다). margin 으로 놓침을 줄이고, 놓친 건 다음 프레임.
- 감쇠: 수치 감쇠가 줄어들므로 **명시적 감쇠를 넣어야 한다** (XPBD β, 식 8).
- **접촉 침투 → 서브스텝이 작을수록 분리 속도 `d₀/Δts` 가 커져 "튕김"**. 처방: 서브스텝당 최대 분리 속도 v_max 로 깊이를 자른다 (식 10). 침투 없으면 단단한 부등식 그대로.
- 마찰: Δλf ≤ μ·Δλn 클램프 (C2 와 같은 계열).
- 3D 예는 **Jacobi** 병렬. GS 도 되지만 순서 의존성이 남는다 (SSOR 로 완화 가능).
- 한계: 속도 의존 항(감쇠)의 오차는 Δt 에만 비례 — 점성 재료는 따로. 서브스텝이 아주 많으면 float32 정밀도 한계 (큰 좌표 + 작은 Δx).

**실측**
```
매달린 사슬 + 질량비 1:10⁵    반복 100: 오차 322 m   / 서브스텝 100: 3.2 m       (100 배)
잔차 (Fig 4)                   같은 수에서 서브스텝이 ~2 자릿수 낮음
천 15만 입자                    1×30: 12.4 ms 늘어남 / 30×1: 13.5 ms 덜 늘어남     (비용 +9%)
캔틸레버 FEM                    1×100: 4 ms 무너짐 / 100×1: 6 ms 섬 / PCG 100: 12 ms
강체 사슬 1:1000                1×100 4 ms 벌어짐 / 1×500 17 ms 여전히 / 100×1 6 ms 단단
★ 캡슐 더미 위 무거운 상자 (Fig 9)  1×100: 금방 무너짐 / 100×1: 선다 (충돌 판정 프레임당 1회)
유체 (100층 이상 깊이)          큰 스텝은 감쇠·불안정, 서브스텝은 완전 정지
```
- 서브스텝당 고정비(적분)는 제약 풀이에 비해 작다 — 같은 총 횟수면 비용 +10~50%.

**우리에게**
- #44 의 증상(깊은 기둥이 반복 120 에서도 끓음, 2만은 120 이면 멈추고 60 이면 안 멈춤)이 이 논문의 "깊은 스택 / 무거운 상자" 문제와 같은 꼴이다. 반복을 늘리는 건 논문이 지는 쪽이다.
- 우리 접촉은 위치 XPBD 가 아니라 **속도 임펄스(Kv·ν + Kc/h·gap, Frâncu C4)** 다. Δt² 논리는 그대로 성립한다 — 서브스텝 하나에서 중력이 만드는 침투가 Δts² 로 준다. 단 `Kc/h · gap` 의 h 는 서브스텝 Δts 가 되어야 하고, 그만큼 분리 속도가 커진다 → 식 10 의 v_max 와 같은 문제를 우리도 겪을 수 있다.
- **워밍 1.0 은 서브스텝 사이에도** 이어야 한다 (#36: 마른 더미 크리프). 논문은 λ 를 매 서브스텝 0 에서 시작하지만, 그건 반복 1 에서 크리프를 신경 쓰지 않는 장면이라서다 — 우리 CPU 경로는 이미 서브스텝마다 워밍한다 (`SandSpike.cpp` Step, λ 범위 = 서브스텝).
- 결합(XPBD)은 α̃ = α/Δts² — 서브스텝마다 다시 계산.
- 계획: [m0b-plan-substep.md](../design/m0b-plan-substep.md).

### C7. Wang, Servin, Berglund (2015) — PGS 워밍 스타트 · 입상체 ★★

**"Warm starting the projected Gauss-Seidel algorithm for granular matter simulation"** — Computational Particle Mechanics (arXiv 1509.04042). 원문 읽음 (2026-10-25, #46~47 의 기둥 진동 때문에). AGX Dynamics(Algoryx)의 NDEM.
원래 찾던 **Servin, Wang, Lacoursière, Bodin (2014), "Examining the smooth and nonsmooth DEM approaches to granular matter", IJNME 97:878** 은 유료라 못 읽었다 — 아래 ★ 문장이 그 결론을 인용한다.

**★ 우리 "기둥 진동" 의 이름이 여기 있다**
> PGS 는 각 접촉은 정확히 풀지만 전체 해에는 **확산적으로** 다가간다. 남은 오차는 **인공 탄성**으로 나타나고, 그 유효 음속은 `v_PGS = √N_it · d / Δt`.
> 필요한 반복 수는 접촉망의 크기, **특히 중력(하중) 방향 접촉 수**와 함께 는다. 아치(Janssen 효과)로 포화될 수는 있다.

- 반복이 모자란 기둥 = **√N_it 에 비례하는 음속을 가진 탄성 기둥**. 그래서 스프링처럼 출렁인다 (#46 ①). 반복 60 → 120 은 음속 √2 배.
- 1D 기둥: 오차 1~5% 에 필요한 반복이 **입자 수(층)에 거의 선형**. 워밍(history)이면 콜드의 1/3.
- 3363 개 더미(높이 15d): 높이 오차 5% 에 워밍으로도 반복 ~50 수준, 반복이 적으면 "더미가 한 층으로 녹아내린다".

**SPOOK 안정화 (Lacoursière 2007)** — 우리 `Kv·ν + Kc/h·gap` 과 같은 자리의 식:
```
목표 법선 속도:  q_n = −(4/Δt)·Υ·g + Υ·G·v_old,     Υ = 1 / (1 + 4τ/Δt),   τ = n_s·Δt,  n_s = 2  →  Υ = 1/9
```
- **침투는 τ (2 스텝) 에 걸쳐 나눠 고친다** (`4Υ ≈ 0.44` — 우리 Kc = 1 은 한 스텝에 전부).
- 정규화 Σ (컴플라이언스 ε, 감쇠 γ) 로 접촉 탄성을 실제 재료(Hertz)에 맞춘다.

**워밍**: 지난 스텝 λ 의 **β = 0.85** 가 최적 (우리 1.0, #36 크리프 때문). 워밍 임펄스를 속도에 반영 안 하면 콜드보다 나쁘다 (우리는 반영한다). 정지·준정지에서 2~5 배, 빠른 흐름에서는 효과 없음. 법선만 워밍하면 효과 거의 없다 — 마찰까지 해야 한다.

### C8. Catto — Soft Step (Box2D v3, 2024) · Soft Constraints (GDC 2011) ★★

**"Solver2D"** 블로그 (box2d.org/posts/2024/02/solver2d) · Box2D v3 소스 (`types.c` · `solver.c` · `contact_solver.c`) 확인 (2026-10-25).

**Soft Step = 소프트 제약 + 서브스텝 + 워밍 + relax**. Box2D v3 의 기본 솔버.
```
for substep (기본 4):
    속도 적분 → 워밍 → 풀이 (bias 켬, 반복 1) → 위치 적분 → relax (bias 끔, 반복 1)
반발 · 임펄스 저장은 서브스텝 밖
```
- **소프트 접촉 (질량-스프링-댐퍼로 매개화)** — ζ 감쇠비, ω = 2π·hertz, h:
  ```
  a1 = 2ζ + hω,  a2 = hω·a1,  a3 = 1/(1+a2)
  biasRate = ω/a1,  massCoeff = a2·a3,  impulseCoeff = a3
  Δλ = −massCoeff · m_eff · (vn + biasRate·sep) − impulseCoeff · λ_acc
  ```
- **기본값 (`b2DefaultWorldDef`)**: `contactHertz = 30` · **`contactDampingRatio = 10` (강한 과감쇠)** · `contactSpeed`(최대 밀어내기 속도) = **3 m/s**. 60 Hz · 서브스텝 4. "60 Hz 스텝이면 30 Hz 이하 (나이퀴스트)".
- 침투(sep < 0)의 위치 보정은 **별도 push 패스에서 소프트하게, `−contactSpeed` 로 하한** (= C6 식 10). 다가오지 않는 간격(sep > 0)은 speculative.
- **relax**: 위치 적분 뒤 bias 를 끄고 한 번 더 풀어, 소프트 bias 가 속도에 넣은 에너지를 지운다 — "비싸지만 품질을 극적으로 올린다".

**★ 우리 값과 비교 (서브스텝 4 · h = 1/240 s 로 계산)**
```
                   속도 오차를 지우는 비율      침투를 지우는 비율 (스텝당)
Box2D v3           massCoeff ≈ 0.94            biasRate·h ≈ 0.04
SPOOK (C7)         ≈ 1 (속도 제약)              4Υ ≈ 0.44 (2 스텝에 걸쳐)
우리 Kv 0.1/Kc 1    0.1                          1.0          ← 정반대: 위치는 세게, 속도는 약하게
우리 Kv 0.6 (#47)  0.6                          1.0
```
- 두 산업 솔버 모두 **속도는 거의 다 지우고 침투는 천천히** 고친다. 우리 기본값은 Frâncu 의 "PBD 쪽" 끝(Kv 0.1)이라 침투를 한 번에 분리 속도로 바꾼다 → 튕김(#46 ②)과 탄성 진동(①). **#47 의 Kv 0.6 은 이 방향으로 반쯤 간 것** — 경험값이 아니라 문헌이 받친다.
- 다음 손잡이: **Kv → 1, Kc → 0.05~0.4** (Box2D~SPOOK 범위) + vmax (Box2D 3 m/s = 300 cm/s, 우리 30 은 훨씬 보수적).

### C9. Servin & Wang (2015) — 입상체 적응 모델 축소 (재우기의 입상체판) ★★

**"Adaptive model reduction for nonsmooth discrete element simulation"** — arXiv 1510.01507 (Comp. Part. Mech. 2016). 원문 읽음 (2026-10-25, C안 재우기 준비).

**한 줄**: 같이 움직이는(=정지한) 입자 덩어리를 **강체 하나로 합쳐(merge)** 풀이에서 빼고, 충격·분리·센서로 다시 **쪼갠다(split)**. 축소율 70~95% 에서 **5~50 배**.

**합치기 조건** (접촉망을 훑어 상대 운동이 문턱 아래인 접촉으로 연결된 덩어리) — 표 2:
```
법선 상대 속도 (다가옴/멀어짐)   ≤ 2.5 mm/s
접선 상대 속도                    ≤ 2.5 mm/s
구름 상대 각속도                  ≤ 0.5 rad/s
상대 가속도 (법선·접선)            ≤ 5 m/s²
```
- 힘망이 아니라 **연결망**(접촉 판정이 이미 만든 것)만 쓴다 — 추가 풀이 없음.

**쪼개기 (세 방법)**
1. **접촉 사건**: 덩어리에 들어오는 충격 상대 속도 > **0.15 m/s** (접선도 0.15) → 그 접촉에서 **깊이 2** 까지 쪼갠다. 분리 사건 문턱은 "조금만 바꿔도 무반응 ↔ 전체 연쇄" 라 **결국 안 썼다**.
2. **배경 시험 풀이**: 덩어리를 입자로 풀어 본(반복 50~100) 힘 불균형이 문턱(0.15~0.25) 넘으면 쪼갠다. **힘 균형 조건만으로 충분**, 토크·속도 추가는 이득 없음.
3. **센서**: 도구·경계처럼 "여기는 반드시 깨어야" 하는 곳에 기하 영역을 둔다.

**실측 (AGX, Δt 5 ms, 반복 150, 4천~9만 입자)**
```
컨베이어 더미 9만    축소율 85% 지속 · 안식각 40.3° (참조 41.5 / 반복 150 참조 40.6)
붕괴                 축소율 50~100% · 각 34~38° (참조 36°) — 마지막 작은 사태를 못 풀고 굳는다
회전 드럼            시험 풀이 쪼개기 44±3° (참조 44±3) / 접촉+센서 49±5° (인공 구조)
```
- **약점**: 충격이 없으면 덩어리는 영원히 굳는다 → 준정지 사면의 마지막 이완(작은 사태)과 느린 크리프를 잃는다. 접촉 사건만으로는 부족, 시험 풀이나 센서가 필요.

**업계 문턱 (참고)**: Box2D v3 `sleepThreshold = 0.05 m/s` (강체 섬 단위, `types.c` 확인) — 모래엔 20 배 느슨하다. Flex(C1 §4.5)는 입자별 속도 문턱으로 얼린다.

**우리에게 (C안)**
- 단위 환산: 2.5 mm/s = **0.25 cm/s**. 우리 정지 더미 크리프 0.002~0.005 cm/s 의 50~100 배 위 → 정지 더미는 넉넉히 잠든다. 다짐 중(|v| 수십 cm/s)은 안 잔다 → **다짐 중 성능(41~57 ms)은 재우기로 안 준다**. 재우기가 덜어 주는 건 "대부분 정지 + 일부 조작" 장면.
- 우리 단위는 **강체 합치기가 아니라 타일(블록 15cm) 얼리기**가 쉽다 — 블록 안 모든 입자가 문턱 아래 N 프레임이면 그 블록의 접촉을 반복에서 뺀다 (8색 블록 구조 그대로). 강체로 합치지 않으므로 질량·관성 계산이 없다. 대신 잠든 블록은 **고정 입자처럼(무한 질량) 이웃 블록을 받친다** — 깨어 있는 블록과의 경계 접촉은 깬 쪽만 움직인다.
- 깨우기: (1) 도구·센서 영역 (2) 이웃 깬 블록에서 들어오는 상대 속도 > 0.15 m/s = 15 cm/s (깊이 2 블록) (3) 결합 파단 사건. 분리 문턱은 C9 처럼 쓰지 않는다.
- 위험: C9 의 "굳어서 마지막 사태를 못 푼다" — 안식각 · 절토 · 터널 판정이 잠든 블록 때문에 달라지는지 관문으로 본다. 대책은 [m0b-plan-sleep.md §1-5](../design/m0b-plan-sleep.md) (W1 시험 풀이 · W2 경사 · W3 주기).

**굳음을 근본적으로 피하는 다른 길 (기록만)** — **Yue, Smith, Chen, Chantharayukhonthorn, Kamrin, Grinspun (2018), "Hybrid Grains: Adaptive Coupling of Discrete and Continuum Simulations of Granular Media", SIGGRAPH Asia / TOG 37(6).** 검색 요약으로만 확인 (원문 미독). 자유 표면은 입자(DEM), 내부는 연속체로 풀고, 오라클이 실행 중 어느 쪽을 쓸지 정하며, 겹치는 전이 구간으로 둘을 맞춘다. 강체 토끼 예에서 입자 88% 감소 · 6.84 배. 내부가 굳지 않고 연속체로 계속 변형된다. 관련: Chantharayukhonthorn (2019) MIT 석사논문 (Kamrin 지도, MPM 연속체). 우리에겐 연속체 솔버가 하나 더 필요해 M0 범위 밖.

### C10. 결정성 · 재현성 — 3-3 의 근거 (2026-10-26 조사)

**결론: GPU 입상체 시뮬레이션의 "같은 입력 반복 실행" 흩어짐을 정량화한 논문은 찾지 못했다.** 허용 오차는 m0b-spike §2-1 (아래 Yeh 2009 근거, 시드 산포 ±1°) 을 그대로 쓴다.

- **Saomoto & Irazábal (2023), "Round robin test on angle of repose: DEM simulation results collected from 16 groups around the world", Soils and Foundations 63(1):101272.** 16 개 그룹 · 여러 DEM 코드가 같은 안식각 문제를 풀었다 — 대부분 실험 평균과 **몇 도** 안, 산포 정도도 그룹끼리 비슷 (요약만 확인, 본문 수치 미독). → 안식각에는 코드 · 분석자 수준에서 수 도의 자연 산포가 있다. 우리 ±1° 는 그보다 엄격하다.
- **Chrono DEM-Engine (2023), arXiv 2311.04648** — 이중 GPU DEM. 본문에 결정성 · 재현성 논의 없음 (확인, 2026-10-26).
- 우리 실측 (조사 중): 같은 설정 반복에서 최대 속도 575 ↔ 94 (#57), 더미 각 33.1~34.8° (시드 · 설정 혼재). GPU 원자적 합산 순서 → 부동소수 끝자리 → 혼돈적 증폭 (m0b-spike §2-1 이 이미 비트 재현을 포기한 이유).

### C11. 단계별 성능 측정 — 3-4 의 근거 (2026-10-26 조사)

**결론: "단계별 ms" 를 나눠 보고한 GPU 입자 솔버 원전은 적다. 단계 구분과 측정 방법은 우리 패스 구조 · M1 필요로 정하고, 엔진은 RHI 타임스탬프로 직접 잰다.**

| 자료 | 단계별 보고 | 확인 (2026-10-26) |
|---|---|---|
| **Green (2010)** NVIDIA 백서 | **없음** — 전체만: 65k 입자 175 fps (GTX 280) · 460 fps (GTX 480). 정성: 정렬 방식이 원자 방식보다 빠르다(메모리 일관성 · 워프 분기), 텍스처 캐시로 최대 45% | 원문 읽음 |
| **Chrono DEM-Engine (2023)** arXiv 2311.04648 | **스레드별 비율** (Fig. 14, 6-구 클럼프 믹서 최대 규모): 운동학 스레드 = 접촉 탐지 61% · 갱신 풀기 11% · 동역학 스레드로 전송 26% · 대기 3% / 동역학 스레드 = 물리 진행 99% · 전송 < 1%. 보고 단위는 **"백만 스텝당 백만 구"** 시간 (0.26~0.55 시간, A100 두 장), 1.5억 구까지 선형 | 원문 읽음 |
| Hoetzlein (2014) GTC | 원문 못 찾음 (검색 실패) | — |
| Macklin (2014) Flex — C1 | 장면별 전체 ms 만 (Table 1: 44k 3.8 ms · 73k 10.2 ms …) | 이미 정리 |

- Chrono 의 **"active box"** (§6.4.2): 바퀴 주변 상자 안만 시뮬레이션, 밖은 고정 · 접촉 탐지 제외 — 결과 차이 없음, 비용 큰 폭 감소. 우리 재우기 v2 센서(도구 AABB)와 같은 생각의 실사용 예.
- 측정 단위로 "스텝당 입자당 시간" (µs/입자·스텝) 을 같이 기록하면 입자 수가 다른 결과와 비교할 수 있다 (Chrono 식).

**UE 5.8 의 GPU 시간 측정 (엔진 소스 확인)**
- 옛 GPU 프로파일러는 5.8 에서 **제거**됐다 — `RDG_GPU_STAT_SCOPE` 는 비권장 · 아무것도 안 함 (`RenderGraphEvent.h:520`). 새 방식은 `RDG_EVENT_SCOPE_STAT` → `stat GPU` · `ProfileGPU` · Unreal Insights (5.6 새 프로파일러). 뷰포트 · 트레이스 기반이라 **커맨드릿 배치 측정엔 불편**.
- RHI 타임스탬프 쿼리 `RQT_AbsoluteTime` 은 있다 (`RHIDefinitions.h:257`, 지원 여부 `GRHISupportsTimestampRenderQueries` 계열) → **패스 경계마다 타임스탬프를 직접 찍어 커맨드릿 로그로** 내는 것이 우리 배치에 맞다.

### C12. 입자 → 표면 재구성 — M1 메시화의 근거 (2026-10-26, 세 편 원문 읽음)

**① Yu & Turk (2010), "Reconstructing Surfaces of Particle-Based Fluids Using Anisotropic Kernels", SCA.** system-design §6-2 의 기준 방법.
```
1. 커널 중심 다듬기 (라플라시안 1회)    x̄_i = (1−λ)·x_i + λ·Σ w_ij x_j / Σ w_ij,   λ = 0.9 ~ 1
2. 가중 PCA                              w_ij = 1 − (|x_i−x_j|/r_i)³ (r_i 안),  r_i = 2·h_i
                                         C_i = Σ w_ij (x_j − x_i^w)(x_j − x_i^w)ᵀ / Σ w_ij  → SVD C = R Σ Rᵀ
3. 이방성 행렬                           σ̃_k = max(σ_k, σ_1/k_r)  (축비 상한 k_r)
                                         Σ̃ = k_s·diag(σ_1, σ̃_2, σ̃_3)  if N > N_ε,  else k_n·I  (이웃 적으면 구로)
                                         G_i = (1/h_i) · R Σ̃⁻¹ Rᵀ
4. 장                                    φ(x) = Σ_j (m_j/ρ_j) · W(x − x̄_j, G_j),  W(r,G) = σ‖G‖P(‖G r‖)  (B-cubic spline)
5. 등위면                                Marching Cubes
논문값: k_r = 4 · k_s = 1400 · k_n = 0.5 · N_ε = 25 · λ = 0.9 · r_i = 2h_i
```
- 비교 (Fig 5, 14만 입자 이중 댐 붕괴): 등방 = "받아들일 수 없게 울퉁불퉁", Zhu & Bridson = 더 매끈하지만 혹이 보임, Adams 2007 = 더 매끈, **이방성 = 가장 매끈 · 얇은 막이 안 끊김**.
- 비용 (Table 1, 230×190×350 격자): 등방 0.39 · Z&B 0.50 · 이방성 0.96 분/프레임 — **등방의 약 2 배**.
- 한계: 중심 다듬기 때문에 **부피가 약간 준다** (평면 근처 입자가 커널 반경의 일부만큼 안으로, 부록 A: ≤ 9λr/28). 확대하면 작은 혹이 남는다 → 메시 평활화 권장.
- **우리 값으로**: 입자 지름 5cm · 간격 ≈ 5cm → h ≈ 5cm, r_i ≈ 10cm. 그 반경 안 이웃 수 ≈ 충전율 0.6 × (2d/d)³ × 8 ≈ 38 (내부) → N_ε 25 는 "표면 · 모서리" 와 "내부" 를 가르는 값으로 맞다. k_s 는 ‖k_s C‖ ≈ 1 이 되게 우리 간격에 맞춰 다시 정해야 한다 (논문 1400 은 그들의 단위).

**② Zhu & Bridson (2005), "Animating Sand as a Fluid", SIGGRAPH — 모래 쪽 원전** (§5)
```
φ(x) = |x − x̄| − r̄,   x̄ = Σ w_i x_i,  r̄ = Σ w_i r_i,  w_i = k(|x−x_i|/R) / Σ_j k(|x−x_j|/R)
k(s) = max(0, (1 − s²)³),  R = 평균 입자 간격의 2 배
```
- 원리: **고립 입자 하나의 부호 거리장을 정확히 재현** (`|x − x0| − r0`) — 부스러기가 자연히 구가 된다.
- 문제: **오목한 곳에 가짜 덩어리** (x̄ 가 표면 밖으로) → 고해상도 격자 + 간단 평활화로 제거. 반지름을 표면까지 거리로 정확히 못 정해 상수로 두고, "φ 를 줄이는 쪽으로만" 격자 평활화를 조금.
- 비용: 250³ 전체 격자 40~50 초/프레임 (최적화 안 함, 대부분 I/O). 프레임마다 독립 → 병렬.
- 모래 렌더링은 표면 위에 **입자를 따라 흐르는 볼륨 텍스처**를 섞었다 (§6).

**③ Akinci, Ihmsen, Akinci, Teschner (2012), "Parallel Surface Reconstruction for Particle-Based Fluids", CGF 31(6)** — 좁은 띠 · 병렬
- **표면 입자만으로 띠를 정한다**: 이웃 25 개 미만 = 표면 입자 (Yu & Turk N_ε 와 같은 수). 표면 입자 가까운 격자점만 장을 계산 → 비용이 부피가 아니라 **표면적에 비례**.
- 격자 셀 크기가 품질을 정한다: 2r · r · r/2 (r = 입자 평형 거리) 비교 — 작을수록 깨끗하지만 비싸다. 멀티코어 CPU 에서 거의 선형, GPU 는 기존 대비 최대 50 배.

**우리에게**
- **Yu & Turk 를 기본으로** 간다 (평면 · 얇은 벽 · 부스러기 셋을 다 겨냥, 비용은 등방의 2 배). Zhu & Bridson 은 더 단순하지만 평면 혹이 남고 오목부 가짜 덩어리 처리가 필요하다 — **비교 기준선**으로 같이 구현한다 (같은 띠 · 같은 격자, 장 함수만 다름).
- 띠: Akinci 식 표면 입자(이웃 < 25) 주변만. 우리 정지 더미는 표면 입자가 적어 이득이 크다.
- 격자: system-design 의 2.5cm(= r) 는 Akinci 의 "중간" 해상도. 품질이 모자라면 r/2.
- 등위면: 논문들은 Marching Cubes, 우리는 계획대로 Surface Nets (삼각형 적고 모서리 덜 뭉갬).
- 잠든 입자는 커널(G, x̄)을 캐시할 수 있다 (system-design §6-2) — 우리 재우기와 맞물린다.

### C13. 가중 라플라시안 평활화 · splashsurf — M1 예산의 근거 (2026-10-26)

**Löschner, Böttcher, Jeske, Bender (2023), "Weighted Laplacian Smoothing for Surface Reconstruction of Particle-based Fluids", VMV 2023.** 원문 PDF 는 서버가 응답하지 않아 못 받았다 — 초록 + **저자들의 공개 구현 `splashsurf` 소스**(GitHub InteractiveComputerGraphics/splashsurf, `reconstruct.rs` · `postprocessing.rs`)로 확인.

**한 줄**: **등방 마칭 큐브 메시를 만든 뒤, 입자 이웃 수로 가중한 라플라시안 평활화**를 한다 — 평평한 곳은 매끈하게, 물보라 · 고립 입자는 평활화에서 빼서 덩어리로 남긴다. 이방성 커널(Yu & Turk) 없이 비슷한 효과.

```
입자 가중 이웃 수   wnn_i = Σ_j (1 − |x_i − x_j|² / r²)      r = 커널 지지 반경 (2h)
정점으로 보간        wnn(v) = SPH 보간 (입자 → 정점)
가중                x = clamp(wnn(v) / 13, 0, 1)   →   w = 6x⁵ − 15x⁴ + 10x³  (smoothstep)    정규화 13 = 기본값
평활화 (반복 ~25)    v ← (1 − β·w)·v + β·w · mean(이웃 정점),   β = 1
정리                "barnacle" (정점 차수 4 / [5,5,5,6,6] 패턴) 병합 · 정점 이동 정리 · 법선 평활화
```
- **고립 입자 보존이 가중의 목적**: 이웃이 적으면 w ≈ 0 → 안 움직인다. 우리 등방 방식의 문제(고립 입자 소멸)와는 별개 — 그건 등위값 문제라 여전히 처리 필요.

**splashsurf 기본 · 성능 (README)**
- 커널 지지 = 2 × 평활 길이, 평활 길이 ≈ 2 × 입자 반경 (→ 지지 4R). 등위값 0.6~0.7. **셀 크기 0.5~1.0 × 입자 반경**, 1.0 넘으면 결함.
- 64³ 셀 부분 영역으로 나눠 병렬 삼각화 후 이어 붙임. 성긴 영역은 해시맵.
- **1335만 입자 → 2.47 초 (Apple M4 Pro 14 코어, 셀 1.5R, 607만 삼각형)** ≈ **0.185 µs/입자**. 우리 2만이면 ≈ 3.7 ms 수준 — **우리 구현(셀 2.5cm = 1R 에서 55~87 ms, 1.25cm 에서 355 ms)은 15~100 배 느리다** → 알고리즘이 아니라 구현 효율 문제.
- 수천 입자 이하는 영역 분할을 끄는 편이 빠르다.

**우리에게**
- 예산 문제는 **구현**부터: 부분 영역 병렬 · 성긴 격자 · 이웃 단계 재사용. splashsurf 가 같은 일(띠 · MC)을 우리보다 수십 배 빠르게 한다.
- 품질 경로 대안: **등방 + 가중 라플라시안 평활화 (+ 고립 입자는 등위값/작은 커널로 따로)** — 이방성 커널(PCA · SVD 입자마다)을 뺄 수 있다. 셀 2.5cm 에서 품질이 버티는지가 관건.
- 원문에서 확인 못 한 것: 평활화 후 부피 변화 수치, 이방성 대비 비용 · 품질 표. (Akinci VRIPHYS 2012 파이프라인 · Ihmsen 2014 STAR 는 이번에 안 읽었다.)

**지각 문턱** — **Yeh, Reinman, Patel, Faloutsos (2009), "Fool Me Twice: Exploring and Exploiting Error Tolerance in Physics-Based Animation", TOG 29(1).** GPU 가 CPU 와 다른 답을 낼 때 "얼마나 달라도 되나"의 근거. #35 의 예산 스윕이 쓴 기준(시드 산포 ±1°)을 지각 쪽에서 받친다.


### C14. 표면 입자 판정 · splashsurf 부분 영역 세부 — M1 효율 계획의 근거 (2026-10-26)

**문제**: 이웃 수 < 25 (Akinci 2012 · Yu & Turk N_ε) 만으로는 조밀하게 다져진 표면 입자를 놓친다 (m1-log #3 기둥 구멍).

**Barecasco, Terissa, Naa (2013), "Simple free-surface detection in two and three-dimensional SPH solver", arXiv:1309.4290** (ISCS 2013)
- 입자를 구로 보고 구면이 이웃에 다 덮이지 않으면 표면. 판정은 **이웃 방향 단위벡터의 합** — 내부는 사방에서 와서 합 ≈ 0, 표면은 한쪽으로 쏠린다.
- = 우리가 생각한 "이웃 무게중심 치우침" 의 원형. 이웃 목록이 이미 있으면 추가 비용은 이웃 루프 한 번. (초록만 확인 — 문턱 수치는 원문 미확인.)

**Liu 외 (2022), "High-accuracy three-dimensional surface detection in SPH for free-surface flows", arXiv:2205.02742** — 방법 비교
- **위치 발산** ∇·r (반준기하 1단계): 표면 1.874, 표면 두 층 1.874~2.571 → **< 1.8 표면 · > 2.8 내부 · 사이는 원뿔 검사**. 문턱은 h/Δx · 커널에 따라 바뀜 → **우리 장면에서 다시 재야 한다.**
- **원뿔 검사**: 반경 2.5Δx, 원뿔 45° 안에 이웃이 없으면 표면. 오목면까지 잡음.
- Marrone 2010 (재정규화 행렬 최소 고윳값 + 법선 방향 스캔) · Haque (구면 덮임, 오목면 놓침).
- 비용 (100만 입자): Haque 140 s · Marrone 4.0 s · Wang 0.65 s · 원뿔 3.3 s. 정확도 비교는 원뿔 방법 자신의 출력을 기준으로 해 원뿔이 1.0 — 할인해서 읽을 것.
- 실패: 법선 기반(Marrone · Wang)은 입자가 무질서할 때 법선이 틀려 오판. 원뿔 각이 작으면 내부를 표면으로.

**우리에게** — 한 가지 판정만 쓰지 않고 2 단계로:
1. 이웃 수 < BandNEps → 표면 (지금처럼).
2. 나머지 중 **치우침** |Σ (x_j − x_i)| / (N · r_i) > 문턱 → 표면. 문턱은 판(위층 = 정답)과 기둥에서 히스토그램으로 정한다. 이웃 정보는 이미 있어 추가 비용 작음.
- 모호한 경우만 원뿔 검사(Liu)를 쓸지는 1·2 로 기둥 구멍이 안 닫힐 때 결정.

**splashsurf 소스 재확인** (`dense_subdomains.rs` · `reconstruct.rs`)
- 부분 영역 = **64³ MC 셀** (CLI 기본, "도메인이 작으면 자동으로 끔").
- 유령 입자 여백 = ceil(지지 반경 / 셀) × 셀 × 1.01. 이웃 탐색 AABB 는 여백 × 1.5.
- 성긴 영역: 입자 ≤ max(최대 영역 입자 / 20, 100) → 등위면 근처 셀만 해시로.
- 이어 붙이기: 영역 내부 정점 · 삼각형은 접두합 오프셋으로 복사, **경계 모서리 정점만** 전역 모서리 색인 해시로 중복 제거.
- SIMD: f32 일 때만 AVX2+FMA 8 레인 (런타임 감지), 성긴 경로는 스칼라.
- ⚠ 정정: `extract_narrow_band`(표면 입자 + 이웃 고리 2) 는 `#[allow(unused)]` — **splashsurf 기본 경로는 띠를 쓰지 않고 영역 안 입자 전부를 조밀 격자에 뿌린다.** m1-log #3 의 "띠를 입자 단위로 고른다" 는 기본 동작이 아니다. 빠른 이유는 띠가 아니라 조밀 격자(원자 · 검사 없음) + SIMD.


### C15. GPU 메시화 — 표면 재구성 GPU 방법 · UE5 에서 GPU 생성 메시 그리기 (2026-10-27)

**왜 보나**: m1-log #9 — 실제 규모(입자 3 천 · 띠 22만 · 계산 650만)에서 CPU 26~28 ms, 예산 2.5 ms 의 10 배. milestones 실패 분기(3 단계 경로의 3 단계) 검토.

**표면 재구성 GPU 방법**
- **Akinci, Ihmsen, Akinci, Teschner (2012), "Parallel Surface Reconstruction for Particle-Based Fluids", CGF 31(6)** — (C12 에서 띠 개념으로 이미 씀) 띠 안에서만 장을 만들어 비용 · 메모리가 표면에 비례. 멀티코어 거의 선형, **GPU 에서 원래 장 구성 대비 최대 50 배**. 구체 ms 는 초록에 없음 (원문 미확인).
- **Akinci 외 (2013), 다층 격자 적응형 재구성, WSCG** — 3 단계 격자로 거친 곳은 성기게. PDF 는 받았으나 본문 추출 실패 (미확인).
- **Du & Kanai, "GPU-based Adaptive Surface Reconstruction for Real-time SPH Fluids"** — Akinci 2013 3 단계 격자를 GPU 로, 해상도 경계의 **균열을 패턴 기반으로 메움**. MC 와 거의 같은 품질에 시간 · 메모리 크게 감소 (초록 수준, 수치 미확인).
- **Wu 외 (SC16 포스터)** — Akinci 띠 + 2 단계 격자 + **병렬 cuckoo 해시**로 메모리 절감, CUDA. 포스터라 상세 미확인.
- **Dyken, Ziegler, Theobalt, Seidel (2008), "High-speed Marching Cubes using HistoPyramids", CGF 27(8)** — MC 를 **압축(활성 셀 고르기) + 확장(셀당 삼각형 수만큼 출력)** 문제로 보고 히스토그램 피라미드로 푼다. 성긴 · 큰 볼륨에서 당시 다른 GPU 등위면 추출보다 빠름. 오늘날엔 같은 일을 **접두합(prefix sum) 압축**으로 한다 — Surface Nets 도 "활성 셀 압축 → 정점 번호 → 면" 이라 같은 틀 (우리 CPU 의 띠 점 목록 · 덩어리 접두합과 동일 구조, m1-log #6).
- 정리: 핵심 기법(띠 · 압축 · 해시 격자)은 우리가 CPU 에서 이미 쓴 것과 같다. **GPU 로 옮겨도 알고리즘은 그대로**, 뿌리기의 원자 덧셈은 GPU 에선 흔한 방식(공유 메모리 타일 누적 후 전역 기록)으로 처리.

**UE5 에서 GPU 생성 메시 그리기 (엔진 소스 확인, UE 5.8)**
- `FMeshBatchElement::IndirectArgsBuffer` — **NumPrimitives = 0 이면 이 버퍼(GPU 가 쓴 그리기 인자)로 그린다** (`MeshBatch.h`). 엔진 정식 경로.
- 실제 사용처 11 곳: **Niagara 리본** (`NiagaraRendererRibbons.cpp` — GPU 컴퓨트로 색인 버퍼 생성 `FNiagaraRibbonGenerateIndices` + 간접 그리기), Niagara 스프라이트 · 메시, **VirtualHeightfieldMesh** (`VirtualHeightfieldMeshSceneProxy.cpp` — RDG 컴퓨트로 쿼드 목록 · `RWIndirectArgsBuffer` 작성 → 간접 그리기, 커스텀 SceneProxy + VertexFactory), Water 메시, HairStrands.
- → system-design 의 "최대 리스크" 는 **엔진 안에 같은 패턴의 견본이 있다**. VirtualHeightfieldMesh 가 가장 가깝다 (컴퓨트가 기하 생성 → 간접 인자 → 커스텀 프록시 · VF, 플러그인 하나 분량).
- 남는 위험: 커스텀 VertexFactory 셰이더 바인딩 · 머티리얼 호환, 그림자 · 루멘 · 레이트레이싱 패스 지원 (Niagara 리본은 RT 용 별도 경로 `UseIndexBufferForRayTracing` 이 있다), 우리 시뮬 버퍼(SandGpuSolver)와 같은 프레임 RDG 에서 이어 붙이기.

**우리에게**
- GPU 메시화 = (a) 우리 CPU 파이프라인을 컴퓨트 셰이더로 옮김 — 알고리즘 검증은 이미 CPU 에서 끝남 (CPU 결과를 정답으로 비교 가능) (b) VirtualHeightfieldMesh 식 프록시 · VF · 간접 그리기.
- 원문 수치 확보 못 한 것: GPU 재구성의 입자 수 대비 ms (Akinci 2012 · Du & Kanai). 우리 GPU 로 직접 재는 게 가장 확실.

---

### C16. 입자 사이 액체다리 부피 — 입자별 W 의 쌍 점착 근거 (2026-10-27)

**Shi & McCarthy (2008), "Numerical simulation of liquid transfer between particles", Powder Technology 184(1), 64–75**
- 다리 부피는 두 입자가 각자 내는 액체의 합이고, 각자 몫은 자기 액체량과 반지름으로 정해진다. 벽과 닿으면 입자가 전부 낸다.
- 끊어질 때 재분배: EDEM 은 Schmelzle & Nirschl 방식, LIGGGHTS/CFDEM 은 반반 나눔.
- 파단 거리 ∝ 다리 부피^(1/3) (Lian 1993 과 같은 꼴).
- 출처 확인: [EDEM Liquid Bridge Model](https://help.altair.com/edem/topics/creator_tree_physics/liquid_bridge_model_r.htm) · [CFDEM gran cohesion easo/capillary/viscous](https://www.cfdem.com/media/DEM/docu/gran_cohesion_easo_capillary_viscous.html). 원문 수식은 아직 직접 안 읽음.

**우리 적용**: 입자 반지름이 모두 같으므로 쌍의 W = 두 입자 W 의 평균 → cohesion(W_pair). W 가 시간에 따라 바뀌지 않는 동안은 재분배가 필요 없다 (M5 에서 다시). → [m1-plan-wet.md](../design/m1-plan-wet.md)

### C17. 액체다리가 언제 생기나 — 결합 생성 규칙 (2026-10-27, M2 T2)

**Mani, Kadau, Herrmann (2012/2013), "Liquid migration in sheared unsaturated granular media", Granular Matter** · **Roy, Luding, Weinhart (2018), "Liquid re-distribution in sheared wet granular media", PRE** (원문 직접 읽음)
- **생성**: 두 입자가 **닿으면(겹치면)** 두 입자의 막 액체로 다리가 생긴다. 막 부피가 갇힌 양 V_min 이상이어야 한다. 다리 부피 `V_b = min(V_f,i + V_f,j, V_max)`, `V_max = β·r³` (β 0.058 — pendular 유지).
- **파단**: 간격 > `S_c = (1 + θ/2)·V_b^(1/3)` (Lian 1993, B2). 다리 액체는 두 입자의 다른 접촉 다리로 나뉜다 (넘치면 막으로). **액체 총량 보존**.
- **처음 적실 때**: 평형 시간이 길면 흡입압으로 **파단 거리 안의 쌍까지** 다리가 찬다 (Roy 초기 조건 B). 닿은 쌍만이 아니다.
- 이력: 닿아야 생기고 멀리서 끊긴다 (Herminghaus 계열 "최소 모세관 모델" 과 같은 이력).
- 출처: [Roy 2018 사전 인쇄본](https://www2.msm.ctw.utwente.nl/weinhartt/papers_pre/RoyLudingWeinhart2018.pdf) · [Mani 2012 arXiv](https://arxiv.org/abs/1206.5638)

**우리와 다른 점** — 이 모델들은 움직이는 동안 닿을 때마다 다리가 **다시 생긴다** (생성률 = 끊김률 정상 상태). 우리는 m0-spike ① "자발적 재결합 없음" (위 B3 표 마지막 줄의 설계 차이 — 만질수록 약해지는 취성).
**우리 적용 (M2)**: 생성 기준은 문헌 그대로 — **닿음(거리 < D·BondFormStretch) · 양쪽 W > W_dry · 슬롯 남음**. 언제 그 검사를 돌리느냐가 결정 사항 → [m2-plan.md](../design/m2-plan.md).

## D. 하이트필드 GPU 침식 ← 가장 먼저 구현할 것

### D1. Mei, Decaudin, Hu (2007)
**"Fast Hydraulic Erosion Simulation and Visualization on GPU"** — Pacific Graphics 2007

지형을 높이 텍스처로 두고 그 위에 물을 얹는다. 이웃 4칸만 보므로 완전 병렬.

**상태 (텍스처 채널)**

| 기호 | 의미 |
|---|---|
| `b` | 지형 높이 |
| `d` | 물 깊이 (`b+d` = 수면 높이) |
| `s` | 물에 뜬 모래 양 (탁도) |
| `f` | 4방향 유출량 |
| `v` | 속도 (u, v) |

**[가상 파이프](terms/virtual-pipes.md) (virtual pipes)** — 인접 두 칸이 파이프로 연결됐다고 본다.
```csharp
float dh = (b + d) - (b_n + d_n);            // 수면 높이 차 = 압력
f_n = max(0, f_n + dt * A * g * dh / l);     // ← "=" 가 아니라 "+=" : 흐름에 관성이 있다
```
**관성이 있어서 물이 확산되는 게 아니라 넘실거린다. 즉 파도가 이 모델로 표현된다.**

```csharp
// 있는 물보다 많이 못 뺀다 — 또 클램프
float K = min(1, (d * cellArea) / ((f_L+f_R+f_T+f_B) * dt));
f_L *= K; f_R *= K; f_T *= K; f_B *= K;
```

**[패스](terms/pass.md) 5개**
1. 물 추가 (비 / **파도 주입**)
2. 가상 파이프 흐름 → `d` 갱신 → `v` 산출
3. **침식/퇴적**
   ```csharp
   float C = Kc * sin(경사각) * length(v);      // 운반 능력
   if (C > s) { float a = Ks*(C-s); b -= a; s += a; }   // 깎아서 태움
   else       { float a = Kd*(s-C); b += a; s -= a; }   // 내려놓음
   ```
4. 모래 이류 — `s_new(x) = s_old(x - v*dt)` ([반라그랑주](terms/semi-lagrangian-advection.md), 텍스처 샘플 1회)
5. 증발 — `d *= (1 - Ke*dt)` ← **자유수만. 스민 수분이 아님. 이걸로 건조를 표현할 수 없다**

**한계**
- 하이트필드 → **오버행/터널 불가.** 모래성 터널 못 뚫음
- 덩어리째 무너지는 걸 못 함. 위에서부터 스르륵 녹음
- 운반 능력 공식이 경험식. 파라미터 4개(Kc, Ks, Kd, Ke) 수동 튜닝
- 아주 얕은 물(= 파도 끝자락)에서 수치가 지저분함

**해변용 수정 (필수)**

| 문제 | 수정 |
|---|---|
| 평평한 해변은 `sin α ≈ 0` → 침식이 아예 안 일어남 | `max(sin α, minSlope)`, minSlope ≈ 0.05~0.15 |
| 파도가 없음 | 바다쪽 경계 셀의 수면 높이를 파형 함수로 강제. 파이프 관성이 안쪽으로 전파 → uprush/backwash 자동 |
| **안식각/모래성 없음** | **[열침식](terms/thermal-erosion.md) 추가** (아래) |
| 스민 수분 개념 없음 | `W` 채널 추가 (침투/배수/증발/모세관) |

**열침식(thermal erosion) — 모래성을 서게 하는 지점** (Jákó & Tóth 2011)
```csharp
if ((b - b_neighbor) / cellSize > tan(talusAngle))
    아래쪽으로_모래를_조금_옮긴다();

float talusAngle = lerp(34f, 90f, wetness);   // ★ 젖으면 더 가파른 각도를 버틴다
```
**A1의 "포화도 → 점착력 → [항복면](terms/yield-surface.md) 이동"의 하이트필드 버전. 비용은 1/1000.**

> ### ⚠ 90°는 물리 한계가 아니라 하이트필드의 표현 한계다
>
> **실제 젖은 모래는 90°를 훌쩍 넘는다.** 오버행·아치·터널이 다 된다.
> [점착력](terms/cohesion.md)이 생기면 **"각도 한계"라는 개념 자체가 사라지기** 때문이다.
>
> | | 마른 모래 | 젖은 모래 |
> |---|---|---|
> | 버티는 방식 | 마찰만 | 마찰 + 점착력 |
> | **한계의 종류** | **각도 한계 (34°)** | **크기(응력) 한계** |
> | 90° 초과 | 절대 불가 | **가능** |
>
> 마른 모래는 크기와 무관하게 34°를 못 넘는다(각도 문제).
> 젖은 모래는 각도 제한이 없고 **자기 무게를 못 견디면** 무너진다(크기 문제).
> ```
> 수직 절토 한계:  H_c ≈ (4c/γ)·tan(45° + φ/2)    ← 각도가 아니라 높이가 한계
> 젖은 해변 모래(c ~ 수 kPa) → 대략 1m 안팎
> ```
> **B1(Pakpour 2012)의 `h ∝ R^(2/3)` 가 정확히 이 얘기다** — 각도가 아니라 크기의 문제.
>
> 하이트필드는 `(x,z)` 하나에 높이 하나라 **물리가 120°를 버텨도 그릴 방법이 없다.**
>
> #### ★ 그래서 [A]/[B] 전환 기준이 여기서 나온다
> ```
> [A] 하이트필드   34° ~ 90°     평범한 둔덕, 벽, 계단
> [B] 입자         90° 초과      오버행, 아치, 터널
> ```
> ```csharp
> if (localSlope > 80f || 플레이어가_터널을_판다)
>     ConvertToParticles(region);
> ```
> **플레이어가 오버행·터널을 만들려는 순간이 곧 입자화 시점.**
> 임의 반경이 아니라 **표현이 필요해지는 지점**이 기준이 된다.
> 평범한 둔덕은 싸게, 공들인 구조물만 비싸게 시뮬레이션한다.
>
> #### [B]에서는 각도를 쓰지 말 것
> `lerp(34, 90, W)`는 **하이트필드 전용 대용품**이다. 입자 계층엔 점착력을 직접 넣는다.
> ```csharp
> // [A] 하이트필드 — 각도로 (표현 한계 안에서만 유효)
> float talusAngle = lerp(34f, 90f, W);
>
> // [B] 입자 — 각도가 아니라 점착력으로
> particle.cohesion = cohesionMax(grainSize) * cohesionCurve.Evaluate(W);
> ```
> 인장력 < 점착력이면 붙어 있고 크면 떨어진다 → **오버행이 저절로 되고,
> 크기 한계도 저절로 나오고, Pakpour의 스케일 법칙이 결과로 나온다.**
>
> #### 덤 — 아치가 오버행보다 훨씬 잘 버틴다
> ```
>  오버행/캔틸레버            아치
>  ████▄                  ▄███████▄
>  ████ ▔▔▔╲              ██       ██
>  ↑ 윗면이 당겨짐(인장)     ↑ 전체가 눌림(압축)
>  → 점착력이 꼭 필요        → 점착력이 거의 불필요
>  → 약함                   → 강함
> ```
> 돌 아치가 접착제 없이 서 있는 것과 같은 원리. **같은 폭이면 아치가 훨씬 안정적.**
> → **"구조를 이해하면 더 대담한 형상을 만들 수 있다"가 물리적으로 성립한다.**
> 그리고 **마르면 아치가 먼저 간다** — 얇고 표면적이 커서 건조 전선이 빨리 관통.

### D1-a. ★★ 왜 침식률 지수를 3으로 올리는가 (Mei 원논문은 1)

> **"물이 모래를 미는 걸 시뮬레이션하는데 왜 공식이 필요한가?"** 에 대한 답.
> 나중에 반드시 다시 묻게 될 결정이라 근거를 남긴다.

#### 우리 시뮬에는 알갱이가 없다
```
b, d, v, s  ←  전부 텍스처의 숫자. 알갱이도, 물이 알갱이를 미는 장면도 없다
```
**"물이 빠르면 모래가 더 많이 움직인다"를 시뮬이 알 방법이 없다.** 우리가 알려줘야 한다.

| 계층 | 무엇을 공식으로 넣나 | 비용 |
|---|---|---|
| DNS + DEM (알갱이 하나씩) | 거의 없음 (뉴턴 역학만) | **계산 불가능** |
| MPM 2상 (A1, [D1-b](#d1-b-★-gao-2018에서-빌린-개선-3가지)) | 구성 모델 | 프레임당 수십 초 |
| PBD 입자 (C1) | 접촉·마찰 제약 | 실시간(좁은 영역) |
| **하이트필드 (D1) ← 우리** | **운반 능력 공식** | 실시간(전체) |

**"공식 없이 저절로" 되는 계층은 맨 위뿐이고 계산이 불가능하다.**
우리는 **"싼 계층 + 공식"** 을 골랐다. 그게 하이브리드 결정의 실체다.

#### u³는 임의의 숫자가 아니다 — 유도된다 (Bagnold 에너지론)
```
바닥 전단응력        τ = ρ·Cf·u²
바닥에 전달되는 일률  P = τ·u = ρ·Cf·u³
운반량 ∝ 가용 일률    q ∝ u³
```
실측 확인: Bagnold(1941 바람 / 1966 물), Bailard(1981 해변).
Meyer-Peter–Müller의 소류사 공식 `q ∝ (τ−τc)^1.5` 도 `τ ∝ u²`를 넣으면 **u³로 수렴**한다.
**바람과 물에서 같은 지수가 나오는 게 우연이 아니다** — 같은 에너지론이다.

#### ★ 진짜 이유: 지수가 1이면 해변 회복이 수학적으로 불가능하다
[G-5b의 파랑 비대칭](#g-5b-★★-폭풍이-쓸어간-모래는-어떻게-돌아오나)을 지수별로 계산하면:
```
육지 방향: u=1.0, 지속 1   /   바다 방향: u=0.5, 지속 2
```
| 지수 | 육지 | 바다 | 순 이동 |
|---|---|---|---|
| **1 (Mei 원논문)** | 1.0 | 1.0 | **0** ← 정확히 상쇄 |
| 2 | 1.0 | 0.5 | +0.5 |
| **3** | **1.0** | **0.25** | **+0.75** |

**지수 1이면 순 이동이 정확히 0이다.** `운반 ∝ u × 시간`을 다 더하면 그게 바로
**물의 순 이동량**이고 질량 보존으로 0이다. **튜닝 문제가 아니라 수학적으로 0.**
```
지수 1 → 파랑 비대칭이 아무것도 못 만듦 → 해변이 영원히 회복 안 됨
지수 3 → 빠른 쪽이 이김                → 회복이 나옴
```
**폭풍 이벤트가 영구 파괴가 되느냐 순환이 되느냐가 이 지수 하나에 달렸다.**

#### 지수가 바꾸는 다른 것
```
지수 1 → 속도가 조금만 있어도 계속 조금씩 깎임 → 항상 뭉근하게 침식, 밋밋
지수 3 → 느린 곳은 거의 안 깎이고 빠른 곳만 확 → 문턱을 넘는 느낌

지수 1 → 어디나 비슷하게 깎임 → 무늬가 안 생김
지수 3 → 물이 모이는 곳이 압도적으로 깎임 → 물길이 파이고 깊어짐 → 물이 더 모임
        (양의 되먹임)  ← 침식 지형의 무늬는 전부 이 비선형에서 나온다
```

#### 임계값도 같이 넣어야 한다
```
Mei 원논문:  C = Kc·sinα·|v|     ← 임계가 없다. 속도가 있으면 무조건 깎임
필요한 것:   q ∝ (u − u_c)³      ← u_c 아래면 아무 일도 안 일어남 (Shields)
```
임계가 있어야 **안전 구역과 위험 구역이 선명하게 갈리고**,
잔잔할 때 **지형이 가만히 있는다.** 임계가 없으면 아무리 잔잔해도 계속 조금씩 깎여
결국 다 평평해진다 — **플레이어가 쌓아놓은 게 유지되어야 하므로 이게 중요하다.**

### D1-b. ★ Gao 2018에서 빌린 개선 3가지

Gao et al. (2018), "Animating Fluid Sediment Mixture in Particle-Laden Flows" (SIGGRAPH)는
A1의 후속으로, **빽빽한 바닥 ~ 묽은 부유**의 농도 전 범위를 하나로 잇는다.
농도가 유변학을 결정하고(마찰 지배 → 점성 지배로 연속 전이), 연행·퇴적이
**운반 공식 없이 물리에서 나온다.** ← 앞 질문의 "저절로 되는 계층"이 바로 이 논문이다.

우리는 구현하지 않고 **논리만 빌린다.**

**① `s`(뜬 모래)가 물에 영향을 주게 한다** — 지금 설계에서 `s`는 수동적이다
```csharp
float density   = 1000f + s * (2650f - 1000f);   // 탁한 물은 무겁다
float viscosity = baseViscosity * ViscosityFactor(s);
```
하이트필드에서는 밀도가 압력항에 들어가므로 **가상 파이프 유량에 그대로 반영**된다.
→ **탁류가 무겁게 바닥을 따라 깔림**(밀도류). backwash가 모래를 싣고 내려가는 실제 거동.

**② ★ 퇴적을 [침강속도](terms/settling-velocity.md) 기반으로 — 가장 값진 개선**
```csharp
// Mei 원래 (경험식):  if (C < s) { a = Kd*(s-C); b += a; s -= a; }

// 침강속도 기반: dt 동안 바닥에 도달하는 비율 = 침강거리 / 물 깊이
float ws = SettlingVelocity(grainSize[x][z]);      // ← 입도 필드에서 파생
float deposit = s * min(1f, ws * dt / waterDepth);
b += deposit;  s -= deposit;
```
**여기서 [입도 필드](#h-6--구역별-입도-cross-shore-sorting)와 만난다.**
```
굵은 모래 → 침강 빠름 (1mm ≈ 10cm/s) → 가까이 쌓임
고운 모래 → 침강 느림 (0.2mm ≈ 2cm/s) → 멀리 간다
```
→ **구역별 입도 분급(H-6의 메커니즘 ② 선택적 퇴적)이 이 한 줄에서 공짜로 나온다.**

**③ 연행과 퇴적을 분리한다 (평형 → 비평형 모델)**
```csharp
// 연행 — 임계를 넘는 만큼만
float excess = max(0f, shearStress - CriticalShear(grainSize[x][z]));
float pickup = Ke * pow(excess, 1.5f);

// 퇴적 — 침강속도가 결정 (②와 동일)
float deposit = s * min(1f, ws * dt / waterDepth);

b -= (pickup - deposit) * dt;
s += (pickup - deposit) * dt;
```
Mei의 운반능력 `C` 하나로 둘을 동시에 정하는 건 **평형 모델** — 모래가 즉시 평형에
도달한다고 가정한다. 실제로는 **떠올랐다가 한참 실려 가서 딴 데 가라앉는다.**
그 지연이 해변에서 중요하다:
```
backwash가 실어 내려가 아래쪽에 쌓음 / uprush가 실어 올라가 위쪽에 쌓음
평형 모델이면 그 자리에서 바로 쌓여버려 이 이동이 안 생긴다
```

**렌더링에 공짜로 딸려오는 것**

| 채널 | 용도 |
|---|---|
| `W` | 알베도 어둡게 + 러프니스 낮춤 (H1 Jensen 1999) |
| `s` | 파도 끝자락의 탁한 갈색 물 |
| `v` | **[플로우맵](terms/flow-map.md)** — 물 왜곡, 거품 줄무늬, 젖은 모래의 흐른 자국 |
| `d` | 물 투명도, 깊이별 색, [굴절](terms/refraction.md) |
| `\|v\|` 큰 곳 | 포말 생성 마스크 |
| `b` 변화량 | 파도가 지나간 자리의 ripple 노멀 |

**언리얼 구현 경로**
1. Niagara `Grid2D` 데이터 인터페이스로 채널 할당
2. `Simulation Stages`로 패스 5~7개 배치
3. Render Target으로 export
4. 테셀레이션 평면 + [WPO](terms/wpo.md), 또는 [Virtual Heightfield Mesh](terms/virtual-heightfield-mesh.md)로 `b` 변위
5. 같은 텍스처를 머티리얼에서 소비
6. **프로토타입은 256×256으로 시작**

### D. 보충

| 논문 | 내용 |
|---|---|
| **Jákó & Tóth (2011), "Fast Hydraulic and Thermal Erosion on GPU"** | **열침식 = 안식각. 반드시 필요** |
| Šťava et al. (2008), "Interactive Terrain Modeling Using Hydraulic Erosion" | 다층(regolith) 확장 |
| Musgrave, Kolb, Mace (1989), "The Synthesis and Rendering of Eroded Fractal Terrains", SIGGRAPH | [수력 침식](terms/hydraulic-erosion.md)의 원조. 운반 능력 공식의 출처 |
| Sumner, O'Brien, Hodgins (1999), "Animating Sand, Mud, and Snow", CGF | 하이트필드 발자국 [변형](terms/strain.md). 지금도 게임에서 쓰는 방식 |
| Krištof et al. (2009), "Hydraulic Erosion Using Smoothed Particle Hydrodynamics" | SPH 버전 |

---

## D-M3. M3 결정의 근거 — 물 풀이 · 격자 구현 · swash 모래 운반 (2026-10-28 조사)

> 결정은 논문으로 (사용자, 2026-10-28). ✓ = 원문 · 공식 기록 · 엔진 소스에서 직접 확인. △ = 2차 자료 · 초록만 확인.

### D-M3-1. ★★ 가상 파이프는 swash 에 맞지 않는다 → 보존형 얕은 물 풀이 (KP07)
- **Kurganov & Petrova (2007)**, "A Second-Order Well-Balanced Positivity Preserving Central-Upwind Scheme for the Saint-Venant System", *Commun. Math. Sci.* 5(1) 133–160. DOI 10.4310/CMS.2007.v5.n1.a6 ✓ (원문 [PDF](https://www.math.umd.edu/~tadmor/centpack/publications/files/KT%20positive%20SW%20CMS2007-centpack.pdf))
  - 정지 수면 유지(well-balanced, 경사 지형에서 lake at rest)와 수심 ≥ 0 (positivity)을 **둘 다** 2 차로 — 2002 판은 둘 중 하나만.
  - 2D 양수성 조건 CFL `a·Δt/Δx ≤ 1/4` (정리 3.1). SSP-RK 는 전진 오일러의 볼록 결합이라 그대로 성립 (실험은 SSP-RK3).
  - 마른 칸 속도 `u = hu/h` 는 h⁴ 꼴 식 (2.17) 로 특이점 제거 — 단순 `h/(h²+ε)` 는 작은 h 에서 u 가 폭주해 계산이 멈춘다고 명시.
  - 마른 곳으로 물이 흘러 들어가 정지하는 시험(4 장)을 직접 보여 준다 — swash 의 젖음/마름 경계가 바로 이 상황.
- **Brodtkorb, Sætra, Altinakar (2012)**, "Efficient shallow water simulations on GPUs: Implementation, visualization, verification, and validation", *Computers & Fluids* 55, 1–12 ✓ (SINTEF 기록)
  - KP07 계열을 GPU 로. 마른 상태 지원 · **단정밀도면 실제 계산에 충분** · Malpasset 댐 붕괴 48 만 칸 평균 530 Mcell/s.
  - → 1024² (1M 칸) 한 스텝 ≈ 2ms (2012 GPU 기준, 4060 Ti 에선 더 빠를 것) — 실측으로 확인.
- 가상 파이프 (Mei 2007 · O'Brien & Hodgins 1995): 유량을 수위차로 가속하고 남은 물로 자른다. **운동량 이류 항이 없다** → 파봉이 가팔라지지 않아 bore(부서진 파도가 밀려오는 물벽)가 안 생기고, 처오름 · 되돌림이 보존 법칙을 따르지 않는다. △ (모델 식에서 직접 읽히는 성질. 별도 문헌 확인은 못 함)
- **Chentanez & Müller (2010)**, "Real-time Simulation of Large Bodies of Water with Small Scale Details", SCA 2010, DOI 10.2312/SCA/SCA10/197-206 ✓ (초록)
  - 게임 쪽 선례: 높이장 얕은 물 + 젖음/마름 추적 + 부서지는 파도 · 폭포를 입자(물보라 · 거품)로 바꿔 질량 · 운동량을 주고받는다. M4 결합의 참고.

### D-M3-2. ★ 처오름 검증 — 표준 시험이 있다
- **Synolakis et al. (2008)**, "Validation and Verification of Tsunami Numerical Models", *Pure Appl. Geophys.* 165, 2197–2228 ✓ (원문 [PDF](https://nctr.pmel.noaa.gov/Pdf/PAGEOPH_Synolakis_etal_2008.pdf)) — NOAA 의 처오름 코드 검증 기준.
  - **검증은 주기파가 아니라 단일파(solitary · N-wave)로** 해야 한다 — 주기파는 반사 위상이 맞아 보이게 숨긴다 (Carrier–Greenspan 사인파는 맞고 고립파는 틀린 예전 코드들).
  - 비쇄파 최대 처오름 **R/d = 2.831·√(cot β)·(H/d)^(5/4)** (Synolakis 1987, JFM 185:523–545).
  - 가장 많이 쓰는 실험: **1:19.85 경사, H/d = 0.0185 (안 부서짐) · 0.3 (부서짐)** — 시간별 수면 자료가 있다.
  - 쇄파 판정 (처오름 중) H/d < 0.82·(tan β)^(10/9) 이면 안 부서짐 △ (arXiv 1411.5514 인용)

### D-M3-3. swash 모래 운반 — u³ 와 Exner
- **Kelly & Dodd (2010)**, "Beach-face evolution in the swash zone", *J. Fluid Mech.* 661, 316–340 ✓ (초록) — 1D 얕은 물 + Exner (`(1−p)∂z/∂t + ∂q/∂x = 0`) 완전 결합, 운반량 **q = A·u³**. 결합하면 비결합보다 해변면에서 빠져나가는 순 운반이 크게 준다 (위쪽 1/3 에서 가장).
- **Pritchard & Hogg (2005)**, "On the transport of suspended sediment by a swash event on a plane beach", *Coastal Eng.* 52, 1–23 ✓ (초록) — bore 붕괴로 뜬 모래: 오르내림 비대칭은 바다 쪽으로, **침강 지연(settling lag)은 약한 육지 쪽 이동** → 뜬 모래 `s` 를 이류하는 Mei 구조가 이 메커니즘을 담는다.
- Masselink & Puleo (2006), "Swash-zone morphodynamics", *Cont. Shelf Res.* 26(5) 661–680 ✓ (서지) — 리뷰.
- 주의 △: "Limitations of empirical sediment transport formulas for shallow water and their consequences for swash zone modelling" ([arXiv 1608.06710](https://arxiv.org/pdf/1608.06710)) — u³ 경험식의 한계를 다룬다. 계수는 튜닝 대상으로 둔다.
- (조사 에이전트 메모 △, 원문 미확인) 침투(infiltration)가 되돌림을 약하게 해 둔덕(berm)을 쌓는다 — Turner & Masselink 1998, Masselink & Li 2001 (F 절과 같은 이야기). 해변 잔물결 파장(cm~dm)은 격자 5cm 와 같은 크기라 격자에서 창발시키기 어렵다 → 렌더 세부로.

### D-M3-5. 바다 쪽 경계 — 파도를 넣으면서 반사파는 내보낸다 (T3, 2026-10-29)
- **리만 불변량 경계** — 얕은 물의 두 특성 R± = u ± 2√(gh) (속도 u ± √(gh)). 경계에서 **나가는 쪽은 안쪽에서 외삽, 들어오는 쪽은 입사파로 지정** → h = ((R⁺ − R⁻)/4)²/g, u = (R⁺ + R⁻)/2. 반사파는 나가는 특성으로 빠져나간다.
  - van Dongeren & Svendsen (1997), "Absorbing-generating boundary condition for shallow-water models", *J. Waterway Port Coastal Ocean Eng.* 123(6) △ (서지 · 2차 요약): 2D 비선형 얕은 물, 입사 · 반사의 국소 중첩 가정, Sommerfeld 방사 조건보다 반사 오차가 훨씬 작다 (비스듬한 파도에서 특히).
  - Incelli, Briganti & Dodd (2015), "Absorbing–generating seaward boundary conditions for fully-coupled hydro-morphodynamical solvers", *Coastal Eng.* △ (초록): 얕은 물 + Exner 결합에서 리만 방정식 기반 입사 생성 · 반사 흡수 — **우리 M3 와 같은 구성** (T4 침식이 들어가도 그대로).
  - Boussinesq 쪽 비교 ([arXiv 2402.03859](https://arxiv.org/pdf/2402.03859)) △: 수위나 유량을 강제하는 것보다 **들어오는 리만 불변량을 강제하는 쪽이 오차가 한 자릿수 작다**.
- 감쇠층 (Larsen & Dancy 1983 · Zhang et al. 2014 Coastal Eng. 84) △: 경계 밖에 띠를 두고 매 스텝 수면 · 유량을 거리별로 줄인다. 구현은 쉽지만 띠 칸 수만큼 비용, 큰 진폭 흡수가 약하다는 보고 (arXiv 2312.15251).
- **결정**: 리만 불변량 경계 (선형 입사 u_i = η_i·√(g/h₀) 가정). 장주기파 · 큰 반사가 남으면 바깥 감쇠층을 덧댄다.

### D-M3-6. 시험 해변 · 경계 파고 (T3, 2026-10-29)
- **Dean 평형 단면** h = A·x^(2/3), A = 0.21·D^0.48 → 모래 0.2mm 에서 A ≈ 0.1 m^⅓ ✓ (2차 자료: [Bosboom & Stive, Coastal Dynamics 7.2.2](https://geo.libretexts.org/Bookshelves/Oceanography/Coastal_Dynamics_(Bosboom_and_Stive)/07%3A_Cross-shore_transport_and_profile_development/7.02%3A_Equilibrium_shorface_profile/7.2.2%3A_(Semi-)_empirical_derivations) · USGS). 물가에서 기울기가 무한이라 물 위는 1:15 직선 (해변면).
- **쇄파대 안쪽 파고 포화** H_rms = 0.42·h — Thornton & Guza (1982), "Energy saturation and phase speeds measured on a natural beach", *JGR* 87(C12) 9499–9508 ✓ (초록). 격자 영역(26~51m)이 쇄파대 전체를 못 담으므로 경계는 쇄파대 안 → 경계 유의파고 Hs ≈ √2·0.42·h₀.

### D-M3-7. ★ 장주기파 (IG) — 우리 경계에는 없다 (2026-10-29)
- **얼마나 큰가 (관측)**:
  - Ruessink, Kleinhans & van den Beukel (1998), "Observations of swash under highly dissipative conditions", *JGR* 103(C2) 3111–3118 ✓ (초록): Iribarren < 0.2 해변에서 swash 높이의 **85% 가 장주기 (0.004–0.05 Hz)**, IG swash ≈ 먼바다 파고의 30%. 높은 IG 주파수도 포화.
  - Guza & Thornton (1982), "Swash oscillations on a natural beach", *JGR* 87(C1) 483 ✓ (초록): 파도 주파수 처오름 에너지는 **입사 파고와 무관 (포화, f⁻³)**, 장주기 처오름 에너지는 입사 에너지에 **선형으로 늘어난다**.
  - Stockdon et al. (2006) △ (원문 PDF 못 받음 — 계수 미확인): swash 를 입사 · IG 대역으로 나눠 따로 맞춤. IG swash 는 **해변 경사와 무관**, 먼바다 H₀ · L₀ 로만 (S_IG ≈ 0.06·√(H₀L₀) 로 흔히 인용). 입사 swash ∝ β·√(H₀L₀).
  - → 우리 기본 장면 (1:15, H₀ ~1m · T 12s 가정): Iribarren ≈ 1.0 (중간형). 흔히 인용되는 계수로 S_inc ≈ 0.75 · S_IG ≈ 0.9 m — **같은 크기. 무시할 수 없다.**
- **왜 우리 경계엔 없나**: 경계가 쇄파대 안 (수심 0.6m). 장주기파는 ① 파군에 묶인 장주기파 (bound, Longuet-Higgins & Stewart 1962) 가 쇄파점에서 풀려나는 것 ② 쇄파점이 파군 따라 오가며 만드는 것 — 둘 다 **경계 바깥(쇄파점)에서 생긴다**. 선형 성분 합 (0.04–0.40 Hz) 에는 IG 대역이 아예 없다. (G-6b 의 "성분 합에서 장주기파가 저절로 나온다" 는 틀렸다 — 파군은 나오지만 장주기파는 아니다.)
- **해안 모델은 어떻게 넣나**:
  - XBeach ([매뉴얼](https://xbeach.readthedocs.io/en/latest/xbeach_manual.html)) ✓: 경계를 **쇄파대 밖**에 두고, 입사 파도 시계열에서 묶인 장주기파를 Longuet-Higgins & Stewart (1964) 로 계산해 넣는다. 반사파는 van Dongeren & Svendsen (1997) 특성선 경계 (`abs2d`, 기본값 — 우리 D-M3-5 와 같다).
  - SWASH — Rijnsdorp, Smit & Zijlema (2014), *Coastal Eng.* ✓ (초록): 쇄파대 밖 경계에서 **2 차 파이론 묶인 IG** 생성 경계.
  - 주의 △: 경계에서 국소 평형(묶인 파 이론)을 가정하면 경사 바닥에선 IG 를 **과대** 추정한다 (TU Delft 학위논문 · van Dongeren et al. SHORECIRC: 실제 장주기파는 평형 이론보다 느리게 자란다).
  - 묶인 파 식은 얕은 물에서 분모 (gh − c_g²) → 0 이라 **쇄파대 안 경계(우리)에서는 쓸 수 없다**.
- **선택지**:
  - A. 경계를 쇄파대 밖으로 (영역 +40~60m, 경계 수심 ~1.5m) + 묶인 IG 경계 (XBeach · SWASH 방식). 단, **얕은 물은 분산이 없어 쇄파 전 짧은 파를 잘못 변형한다** (m3-log #4: 쇄파 전 수면 11~12% 오차) — SWASH 는 비정수압(분산)이라 된다. 우리에겐 비정수압 확장이 필요할 수 있다.
  - B. 경계는 쇄파대 안 그대로 + **풀려난 장주기파를 자유파로 입사** — 진폭은 관측 관계 (Guza & Thornton 1982 선형 · Ruessink 1998 · Stockdon IG swash) 로, 시간 모양은 입사 파군 포락선에서. 게임 근사 — 방법 자체의 문헌 근거는 약하다.

### D-M3-8. 장주기파 검증 기준의 근거 (2026-10-29)
- **Stockdon et al. (2006)** 식 — 원문 PDF 는 못 받음. 여러 2차 자료 (coastalwiki · nhess 2017 보충 · 검색 요약) 가 **같은 계수** △:
  - setup η̄ = 0.35·β·√(H₀L₀) · 입사 swash S_inc = 0.75·β·√(H₀L₀) · **IG swash S_IG = 0.06·√(H₀L₀) (경사 무관)**
  - R2% = 1.1·(η̄ + ½√(S_inc² + S_IG²)) (ξ ≥ 0.3) · 매우 완만 (ξ < 0.3) 은 R2% = 0.043·√(H₀L₀). 1.1 = 처오름 분포가 정규가 아님. 현장 오차 편향 −17cm · RMS 38cm.
  - H₀ = 먼바다로 **역천수** 한 유의파고, L₀ = gT²/2π (T = 첨두 주기), β = 전면 해변 경사 (setup ± 2σ 구간).
- **측정 방법** — Stockdon & Holman, USGS Data Series 602 설명서 ✓ ([readme](https://pubs.usgs.gov/ds/602/readme.pdf)): 물가 수위 시계열의 PSD 로 유의 swash = 4√(Σ PSD·df), **입사 = 0.05 Hz 위, IG = 0.05 Hz 아래**. R2% = 개별 처오름 최댓값의 2% 초과값. setup = 수위 시계열 평균 (정지 수위 기준). 자료 자체도 공개 (10 개 현장).
- **반사** — Battjes, Bakkenes, Janssen & van Dongeren (2004), "Shoaling of subharmonic gravity waves", *JGR* 109 ✓ (초록): 낮은 IG 주파수는 물가에서 **거의 다 반사**, 높은 주파수는 swash 근처 좁은 띠에서 소산. 주파수 의존성을 **정규화 바닥 경사** 하나로 (완만 / 가파름 영역). van Dongeren et al. (2007), *JGR* 112 C02011 ✓ (초록): 들어오는 장주기파 성장 지수 0.25~2.5 가 이 경사에 따라. (식 β_b = (h_x/ω)·√(g/h) 와 문턱값은 원문 확인 필요 △)
  - 들어오는 / 나가는 분리: 선형 얕은 물 η± = ½(η ± √(h/g)·u) (Guza, Thornton & Holman 1984 방식으로 흔히 인용 △) — 우리 리만 불변량 경계와 같은 식.
- **위상** — Janssen, Battjes & van Dongeren (2003), "Long waves induced by short-wave groups over a sloping bottom", *JGR* 108 ✓ (초록): 묶인 장주기파는 **파군 포락선보다 늦게** 오고, 그 지연은 **얕을수록 커진다** (경사가 만드는 위상 이동 — 1 차 선형 모형이 관측과 맞음). 물가에서 풀려나 반사되어 자유파로 나간다.
- **스펙트럼 포화** — Ruessink et al. (1998) (D-M3-7): ξ ≲ 0.27 에서 높은 IG 주파수 포화. 우리 기본 해변 (ξ ≈ 1) 은 해당 없음 → 기준 8 은 완만한 프리셋에서만.

### D-M3-9. ★★ A 안의 분산 — Celeris (KP07 + Boussinesq) (2026-10-29)
- **Tavakkol & Lynett (2017), "Celeris: A GPU-accelerated open source software with a Boussinesq-type wave solver for real-time, interactive simulation and visualization", *Computer Physics Communications* 217, 117–127** ✓ (원문 [arXiv 1611.05984](https://arxiv.org/abs/1611.05984)) — GPL (코드는 베끼지 않고 방법만):
  - 방정식: **Madsen & Sørensen (1992) 확장 Boussinesq** (Coast. Eng. 18, 183–204) — 개선된 선형 분산.
  - 이류 · 바닥 경사 항 = **KP07** (우리와 같은 central-upwind, minmod, 단정밀도로 충분), 나머지 분산 항 = 중앙 차분. 시간 = 3 차 Adams–Bashforth 예측 (+ 선택 4 차 Adams–Moulton 보정).
  - 분산 항 때문에 행 · 열마다 **삼중대각 연립** → GPU 에서 **cyclic reduction** (Zhang, Cohen & Owens 2010, "Fast tridiagonal solvers on the GPU", PPoPP).
  - **쇄파 모델 없음** — minmod 제한자의 수치 소산이 쇄파 소산을 흉내 낸다; 처오름(얕은 곳)은 자동으로 비선형 얕은 물로 바뀐다. 경계 = 사인파 생성 · 감쇠층 · 벽 (불규칙 방향 파는 다음 판).
  - 검증: Synolakis 처오름 (0.005 < H/d < 0.5, 쇄파 · 비쇄파) · Whalin 반원 천퇴 (분산 · 고조파) · Briggs 원뿔 섬. 234×201 격자를 Quadro K600 에서 15 s (Fuhrman & Madsen 은 CPU 3.3 시간).
- 다른 길 (참고): 비정수압 1 층 (Stelling & Zijlema 2003 → SWASH; Escalante et al. GPU) — 얕은 물의 약 2 배 비용, 타원형 압력 풀이 (2차 자료 △).
- **결정 (A 안)**: Celeris 방식 — 지금의 KP07 위에 MS92 분산 항 + 행/열 삼중대각 (cyclic reduction). 우리 코드 대부분을 그대로 쓴다. 쇄파 처리 · 바깥 경계 입사 (불규칙 + 묶인 IG) 는 다음 조사.

### D-M3-10. ★★ 바깥 경계 입사 — 묶인 IG · 흡수 · 경계 수심 (c4 조사, 2026-10-29)
- **묶인 장주기파 (2 차, Hasselmann 1962 · Herbers et al. 1994)** — XBeach 문서 [Numerical implementation, "Description second order waves"](https://xbeach.readthedocs.io/en/latest/numerical_implementation.html) ✓:
  - 성분 쌍 (ω₁, k⃗₁), (ω₂, k⃗₂) → 차 주파수 ω₃ = ω₁ − ω₂, k₃ = |k⃗₁ − k⃗₂| = √(k₁² + k₂² − 2k₁k₂cosΔθ), 방향 θ₃ = atan((k₂sinθ₂ − k₁sinθ₁)/(k₂cosθ₂ − k₁cosθ₁)).
  - 상호작용 계수 D(ω₁, ω₂, Δθ) = −g·k₁k₂cosΔθ/(2ω₁ω₂) + (ω₁+ω₂)²/(2g) + {(ω₁+ω₂)[(ω₁ω₂)²/g² − k₁k₂cosΔθ] − ½(ω₁k₂²/cosh(k₂d) + ω₂k₁²/cosh(k₁d))} · g(ω₁+ω₂)/{[g·k₃·tanh(k₃d) − (ω₁+ω₂)²](ω₁+ω₂)}. 차 주파수는 **D(ω₁, −ω₂, Δθ+π)**. E₃ = ∫ D²·E₁E₂, A₃ = √(2E₃df)·sgn(D), η₃ = A₃cos(k⃗₃·x⃗ − ω₃t + φ₃) — 결정론적 성분 합에선 **η₃ = D·a₁a₂·cos(Δφ + Δk⃗·x⃗ − Δω·t)**.
  - △ 문서의 cosh 가 1 승 (Herbers 원식은 cosh² 로 기억) — **얕은 물 극한에서 Longuet-Higgins & Stewart (1962) 평형 해와 수치로 맞춰 확정**한다.
  - 경계 유속: 묶인 파는 군속도로 간다 → u₃ = η₃·ω₃/(k₃h) (연속식). (XBeach 문서는 식 없음 △)
- **경계 수심 — Deltares (2020), "Boundary condition guidelines for XBeach simulations"** ([Rijkswaterstaat BOI](https://open.rijkswaterstaat.nl/publish/pages/183980/boi_zw_deltares_2020_boundary_condition_guidelines_for_xbeach_simulations.pdf)) ✓:
  - 묶인 파 이론은 평형(평평한 바닥) 가정 → 얕은 경계에선 IG 를 **과대** (50% 넘게). 규칙: 경계 수심에서 **Hm0/d < 0.3 그리고 n = c_g/c < 0.9** → 98% 경우 IG 오차 < 10%.
  - **방향 분산이 있으면 얕은 경계에서도 과대는 몇 % 뿐** (profile 모드 대비). 우리 장면은 방향 분산 15°/40° 있음.
  - 지형 자료가 없으면 경계 쪽에 **인공 급경사 1/10** (n < 0.9 & Hm0/d > 0.3, 또는 n > 0.9 & Hm0/d < 0.3 구간), 1/50 (n > 0.9 & Hm0/d > 0.3) 로 영역을 줄여도 된다. 경계 IG 에 감소 계수를 곱하는 건 해결이 안 됐다.
  - 우리 숫자 (H₀ 1 m, T_p 12 s): Hm0/d < 0.3 → d ≥ 3.3 m. n < 0.9 → kd ≳ 0.6 → d ≈ 11~13 m (너울 12 s 가 길어서). Dean 단면 (A 0.1) 으로 3.3 m 까지 **약 190 m**, 그 뒤 1/10 로 11 m 까지 +80 m.
- **흡수 · 생성 방식** — Vasarmidis, Stratigaki, Suzuki, Zijlema & Troch (2021), *Ocean Eng.* 219, 108303 ✓ (원문):
  - 약반사 경계 (SWASH · 우리 리만 불변량과 같은 족): 반사 계수 R = (c·cosθ − c₀)/(c·cosθ + c₀), c₀ = √(gd). kd 와 입사각이 커질수록 커진다 (kd 4.5 에서 37%). **얕은 경계 (kd < 0.6) 에선 몇 %** — 우리 수심이면 리만 경계로 충분.
  - 내부 생성 (Wei, Kirby & Sinha 1999 원천 함수: 연속식에 가우스 모양 질량 원천 f = g(x)·D·cos(ωt − k_y y), D = 2Ce cosθ/(ωI)… + 뒤에 감쇠층) 은 분산 · 비스듬한 파도 반사를 없앤다. 감쇠층 두께는 경우마다 조정 (보통 2~3 파장).
  - 입사 유속은 분산 위상속도로: u = η·c/h (c = ω/k), 얕은 물 √(gh) 대신.
- **방향 분산 · IG 에너지**: 1D (방향 무시) 로 묶인 IG 를 구하면 방향 적분 2D 보다 약 3 배 크다 (Lange et al. 2024, JGR Oceans △ 초록). IG 는 짧은 파보다 방향이 훨씬 넓다 (|k⃗₂ − k⃗₁| 이 작아서, Herbers et al. 1995 · Bertin et al. 2018 리뷰 ✓). **[2026-11-30 정정: "약 3 배" 는 재조사에서 원문 확인 안 됨 — Lange et al. 2024 (JGR Oceans 129 e2023JC020378) 초록은 10–15 m 입사 IG 가 free 우세, bound 는 중간 에너지에서 < 30 % (D-M7-49)]**
- **경사 위 묶인 파**: 평형 아님 → 파군보다 늦어지며 성장 (h^−¼ ~ h^−5/2 사이), 완만 영역은 정규화 경사 β_b < 0.3 (Battjes et al. 2004 · Bertin et al. 2018 ✓). → 경계는 깊게, 그 사이 변형은 **모델이 풀게** 하는 것이 정석.
- **결론 (c4 설계에 쓸 것)**:
  1. 경계 수심 ≥ 3.3 m (Hm0/d < 0.3), 방향 분산이 있으니 n < 0.9 는 완화 (Deltares). 영역은 해안에서 약 190 m (Dean) — **지금 5 cm · 512 칸 (26 m) 으로는 안 된다**.
  2. 경계 = 지금 리만 불변량 + 입사 η = 선형 성분 + 묶인 IG (쌍 합), u = 분산 위상속도 / 묶인 파 u₃ = η₃ω₃/(k₃h).
  3. 분산 항은 열린 경계 쪽 몇 칸에서 줄인다 (경계 셀은 얕은 물 · 리만 경계와 맞게), 주기 y 는 삼중대각을 순환형 (Sherman–Morrison) 으로.
  4. 영역 크기 해결 → 사용자 결정 (m3-plan c4).

### D-M3-11. ★ setup 과대 원인 후보 (c5 뒤 조사, 2026-10-30)
- **측정 문턱 (Holland, Raubenheimer, Guza & Holman 1995, JGR 100, doi 10.1029/94JC02664 △ 초록)**: 전선 · 비디오 비교 — 문턱이 낮을수록 (센서가 바닥에 가까울수록) setup · 연직 swash 가 **커지고**, 비디오가 가장 크다 (긴 처오름 혀). Holman & Guza (1984, CE 8): 문턱 몇 cm 차로 swash 분산 25% 차, setup 은 거의 같음. → 우리 2 cm 문턱은 비디오 (Stockdon) 보다 **낮게** 잴 방향 — 과대를 설명하지 못한다. 단, 침투가 없어 물러난 뒤 얇은 막이 남는 건 실제 해변과 다른 물리 (m3-log #7).
- **바닥 마찰 (Apotsos, Raubenheimer, Elgar, Guza & Smith 2007, JGR △)**: 바닥 응력을 빼면 관측 setup 을 모든 수심에서 **과소** 예측, 물가에서 가장 크게 → 마찰은 setup 을 **키운다**. roller 효과는 작다. → Manning 0.025 가 과하면 과대의 원인일 수 있다.
- **roller (Lashley et al. 2018 △)**: 비정수압 XBeach 는 roller 가 없어 setup **과소** → 우리 과대와 반대 방향, 원인 아님.
- **Stockdon 의 β 의존**: setup 0.35β√(H₀L₀) 의 β 는 전안 (foreshore) 경사 — 실제 해변에선 쇄파대 경사와 같이 움직인다. 우리 시험은 **물 위 경사만 바꾸고 쇄파대 (Dean) 는 그대로** → 계산 setup 이 경사에 거의 무관 (0.45~0.49 m) 한 건 이 설계 때문이고, "완만할수록 과대" 는 일부가 시험 설계의 산물. 경사와 무관한 관측식 Guza & Thornton (1981, JGR, 소산 해변) setup ≈ 0.17·H₀ 과 견주면 기본 0.48 은 2.8 배 — 과대는 남는다. NHESS 2023 (Gomes da Silva 등 △): Guza–Thornton 은 setup 을 과소, Holman & Sallenger (1985) ξ 식이 낫다.
- **결론 (진단 계획)**: (1) 처오름 문턱 민감도 (0.5 / 2 / 5 cm) · 고정점 평균 수위 단면 (Bowen 쇄파대 setup 기울기와 비교) — 측정 문제인지 물리 문제인지 가른다. (2) Manning 0.01 로 마찰 영향. (3) 침투 (M5) 는 조사만 — 들어가면 막이 사라진다.

### D-M3-12. ★ swash 침투 모델 (setup 진단 #13 뒤, 2026-10-30)
- **Packwood (1983, "The influence of beach porosity on wave uprush and backwash", Coastal Eng 7 △ 2차 인용)**: NSW 처오름 + **포화되지 않은 모래로 들어가는 날카로운 습윤 전선 (Green–Ampt 형)**. 침투 속도 f = K(1 + (h + ψ)/z_f), 전선 깊이 dz_f/dt = f/n_e (h 물 깊이, ψ 모세관 흡인, n_e 유효 공극률). 결과: 세사 K = 0.01 cm/s 면 거의 안 스미고, 중사 K = 0.1 cm/s 면 **최대 처오름 감소는 작다** — 침투는 끝단과 되밀림 (backwash) 의 얇은 물만 깎는다.
- **Jamal, Simmonds, Magar & Pan (2010 ICCE 32 △ 초록)**: XBeach 변형에 Packwood 침투를 그대로 넣음 (불포화 swash 구역만) → backwash 부피 · 속도가 줄고 자갈 해변 퇴적 재현.
- **XBeach groundwater (McCall 2012 ICCE / XBeach 매뉴얼 ✓ 일부)**: 지하수가 바닥 밑에 있는 칸에서만 S_inf = K·(p_b/ρg + δ_inf)/δ_inf (δ_inf 습윤 전선 두께, 압력 차 ÷ 전선 두께 = Green–Ampt 와 같은 꼴). 지하수가 바닥 위로 차면 침출 S_exf = n_p·∂(z_b − η_gw)/∂t. 정식 지하수 (Darcy, 수두) 는 M5 범위.
- **임계 투수 계수 (Masselink & Li 2001, Mar Geol △)**: 침투가 **지형** (쌓임) 을 바꾸는 건 K > 1 cm/s (입경 > 1.5 mm) — 모래 해변 (K ~ 1e-4 ~ 1e-3 m/s) 에선 처오름 · 지형 효과가 작다. 같은 결론: 자갈 장벽에서 K > 0.01 m/s 부터 월파량에 큰 영향 (McCall 2014 △).
- **Hammeken & Simons (2017 ICCE △)**: VARANS — 침투는 바닥 응력을 늘릴 수도 줄일 수도 있다 (얇아진 막 vs 경계층 흡입). 지형 단계 (M4+) 에서 다시 볼 일.
- **결론 (설계 근거)**: 모래 K ~ 5e-4 m/s 의 Green–Ampt 침투는 **처오름 최대 · swash 엔 거의 영향 없고, 남은 mm~cm 막을 수 초~수십 초 만에 지운다** — 우리 증상 (#13: 늘 젖은 막 위 판정) 에 꼭 맞는 크기. 간이 구현 = 칸마다 전선 깊이 z_f (상태 1 채널), 물에 잠겨 있으면 f = K(1 + (h+ψ)/z_f) 로 빼고 z_f 증가, 마르면 배수 시간 τ 로 z_f 를 천천히 되돌림 (지하수면 없음 = 무한히 깊은 불포화층 가정). 바다 쪽 늘 잠긴 칸은 포화 (지하수와 연결) 로 보고 침투 0 — 경계는 정지 수위 (나중엔 조석 수위) 로. M5 의 Darcy 지하수가 이를 대체한다. 파라미터: K 5e-4 m/s (중사), ψ 0.1 m, n_e 0.3 — 측정에 맞추지 않고 입도 표준값으로.
- **정식 지하수 (사용자 결정: 간이안 대신 지금 넣는다)** — XBeach groundwater (매뉴얼 ✓, gwnonh = 0 정수압): 지하수면 η_gw, 포화 두께 h_gw = η_gw − z_aq, Darcy (Dupuit) q = −K·h_gw·∇H, 연속 n_p·∂η_gw/∂t = −∇·q + S. 수두 H = 지표수 연결이면 지표 수위, 아니면 η_gw. 교환 S: 침투 (연결 안 됨 · 물 덮임) S_inf = K·(p_b/ρg/δ + 1)·, δ = ∫S/n_p dt (Green–Ampt, 물 없으면 δ 리셋) · 침출 (연결 안 됨 · η_gw > z_b) S_exf = n_p·(z_b − η_gw)/Δt · 연결 칸은 수평 Darcy 수렴/발산이 곧 지표와 교환 (S_sub). 경계 무유량, 대수층 바닥 무유량.
- **검증 근거 — Raubenheimer, Guza & Elgar (1999, WRR 35 △ 초록)**: 완만한 모래 해변 27 일, 10 분 평균 물가 운동으로 구동한 Boussinesq 지하수 모델이 지하수면 변동을 잘 예측. 대수층 두께의 단면 변화는 영향 작음 → **z_aq 는 대략이면 된다.** 가장 큰 평균 오차는 조간대 평균 수위 과소 (원인 언급 없음 — D-M5-7 원문 정독으로 정정).
- **Brakenhoff, Ruessink et al. (2019, JGR Earth Surface △ 초록)**: 비선형 Boussinesq 지하수에 **처오름 · 침투** 와 정수압 수분 보유 곡선을 넣어 365 μm · 1:30 해변 10 일 지하수면 · 표면 수분 재현 — 우리 구조 (지표 NSW + Dupuit + 침투) 와 같다. 표면 수분은 M5 건조 단계에서 같은 지하수면을 쓴다.
- **ψ (습윤 전선 흡인)**: Rawls, Brakensiek & Miller (1983, J Hydraul Eng 109) Green–Ampt 표 — 모래 ψ ≈ 4.95 cm, 공극률 0.437 (유효 0.417). 해변 모래는 잘 분급돼 K 가 표보다 크다 (Hazen K ≈ C·D10², D10 0.2 mm → ~4e-4 m/s; 앞 2139 행 10⁻⁴~10⁻³). → **K 5e-4 m/s, ψ 0.05 m, n_e 0.3** (위 ψ 0.1 을 고침).
- **수치 (명시 Dupuit)**: 안정 Δt ≤ n_e·Δx²/(4·K·h_gw) — Δx 5 cm, h_gw 5 m 면 0.075 s ≫ 물 서브스텝 (~1e-3 s) → 서브스텝마다 한 번, 명시로 충분.

### D-M3-13. ★ 바닥 마찰 — swash 와 쇄파대 (#14 뒤, 2026-10-30)
규약: τ = ρ·c_f·|u|u. 우리 Manning 은 c_f = g·n²/h^⅓ (n 0.025: h 1 m 0.006 · 0.5 m 0.008 · 0.1 m 0.013 · 2 cm 0.023 · 5 mm 0.036 / n 0.01: 같은 깊이에서 6.25 배 작음 — 2 cm 0.004).
- **Raubenheimer, Elgar & Guza (2004, JGR 109, doi 10.1029/2003JC001877 △ 초록)**: 모래 해변 swash 안쪽 운동량 수지로 **c_f ≈ 0.03 (uprush · downrush 같음)**. 실험실 거친 불투수 경사 0.02~0.05, 이전 현장 (물가 끝) 0.01~0.03. **쇄파대 c_f 0.0007~0.006** (기존 문헌).
- **Puleo & Holland (2001, CE 43 △ 2차 인용)**: NSW 반복 맞춤 — uprush 0.01 · backwash 0.04 (Duck, 0.22 mm). Hughes (1995) uprush ~0.1. 차수 차가 큼 — 맞춤값은 빠진 물리 (swash 상호작용 · 침투) 를 흡수한다 (Erikson 2005 △).
- **Howe et al. (2019, JMSE 7(10) 358 △ 초록)**: 직접 전단 측정 — 마찰 계수가 swash 주기 동안 거의 일정 (±20%, 흐름 반전 제외), uprush · backwash 차 작음, Re 커지면 감소, **Moody · 파 마찰 도표보다 크다** (bore 난류). Barnes et al. (2009): uprush 가 backwash 의 약 2 배.
- **판정**: n 0.025 는 swash (h 수 mm~수 cm) 에서 c_f 0.02~0.036 — **현장 0.03 과 맞다.** n 0.01 은 swash c_f ~0.004 로 관측의 1/7 → swash 를 Stockdon 에 맞춰 주지만 **근거 없는 맞춤**이라 쓰지 않는다. 반대로 쇄파대 (h 0.5~1 m) 에선 n 0.025 의 c_f 0.006~0.008 이 관측 (≤ 0.006) 의 **위 끝 · 약간 위** → IG · bore 가 물가에 닿기 전에 과하게 깎일 수 있다. Manning 의 h^−⅓ 의존이 swash 와 쇄파대 둘 다 맞추기엔 약하다.
- **다음 (진단)**: 마찰을 구역별로 나눠 어느 쪽이 swash 부족을 만드는지 가른다 — (a) h > 0.3 m 만 n 0.01 (쇄파대만 낮춤) · (b) h < 0.3 m 만 0.01 (swash 만 낮춤). (a) 로 swash 가 회복되면 쇄파대 마찰 형태 (예: c_f 를 관측 범위 0.001~0.006 에서 깊이 함수로) 를 문헌으로 정한다.

### D-M3-14. ★ 쇄파대 마찰 형태 (#15 뒤, 2026-10-30)
#15: swash 부족은 쇄파대 마찰 탓 (경계 3.5~6 m 에 둔감). 쇄파대 마찰을 맞춤 없이 정할 형태를 찾는다.
- **Feddersen, Gallagher, Guza & Elgar (2003, CE 48 △ 초록)**: Duck94 2 달. 운동량 수지 c_d 와 고도계 거칠기 둘 다 쇄파대 안이 바깥보다 크지만, **쇄파대 안 c_d 는 거칠기 (k_rms/h) 와 무관.** → 사주 · 연흔 거칠기 식 (Grant-Madsen 류) 은 근거 약함.
- **Feddersen & Trowbridge (2005, JPO 35 △ 초록)**: 쇄파 난류 모델에서 추론한 c_d 가 **Manning-Strickler 형태** (거칠기 ↑ · 깊이 ↓ 에 따라 커짐) 를 따른다. 깊이 의존은 쇄파의 대리일 수 있음. 쇄파대 c_d ≈ 바깥의 3 배 (Feddersen 1998).
- **관측 범위**: c_f 0.0007~0.006 (Raubenheimer 2004 인용), 남캘리포니아 평균 0.01 (Veit 1977 △), Lentz (CoOP): 선형 c_d 쇄파대 ≈ 바깥 10 배.
- **Strickler (1923)** ✓ (2차 확인: SI 형 n = 0.047·D50^⅙ = D50^⅙/21.1, D50 m — Guatemala ASA 지 · Turkish 계열 문헌 인용; mm 단위 변형 0.0132·D50^⅙ 와 구분. 낟알 거칠기만 — 형상 (연흔 · 사주) 거칠기는 안 들어감, 위 Feddersen 2003 이 쇄파대에선 형상 거칠기와 무관하다 했으므로 맞다): 낟알 거칠기 n = d50^⅙ / 21.1 (SI). 모래 d50 0.2 · 0.3 · 0.5 mm → n 0.0115 · 0.0123 · 0.0133. n 0.0123 이면 c_f = g n²/h^⅓: h 1 m 0.0015 · 0.5 m 0.0019 · 0.2 m 0.0025 → **관측 범위 안.** 지금 n 0.025 (0.006~0.008) 는 위 끝 · 넘음.
- **판정**: 쇄파대는 **Manning 형태 유지 + n 을 Strickler 낟알 값**으로 (맞춤 아님 — d50 하나에서 나옴). 쇄파 난류 · bore 가 더하는 저항은 Boussinesq 쇄파 소산 (MS92 breaking) 이 이미 맡으므로 마찰에 겹쳐 넣지 않는다. swash 구역은 D-M3-13 대로 n 0.025 (현장 c_f 0.03, Howe 2019 bore 난류로 Moody 보다 큼).
- **구역 경계**: 진단 #15 와 같이 젖음 비율 < 100% (= 되밀림 한계). 시작 물가선 (x 11.5 m) 은 setup 0.47 m · 경사 1:15 로 평균 물가선 (4.5 m) 보다 7 m 바다 쪽 → 고정은 ±1.5 m 둔감 범위를 넘으므로 **실행 중 갱신** (m3-plan c7). d50 0.3 mm 는 프로젝트에 값이 없어 c6 의 K 와 같은 중간 모래로 둔 가정.

### D-M3-15. ★ 구역 경계 없는 마찰 식 하나 — Manning vs White-Colebrook (2026-10-30)
#16: 구역 분할 (c7) 의 경계 판정 (1 mm · 120 s) 이 근거 없음 · 포화 막에 무너짐. 문헌 모델은 구역을 실행 중 판정하지 않고 **영역 전체에 식 하나** (공간 변화는 고정 지도 bedfricfile 정도).
- **XBeach 매뉴얼 (openearth/xbeach-docs `xbeach_manual.rst` ✓ 원문)**: bedfriction = chezy · cf · manning · white-colebrook · white-colebrook-grainsize. Manning c_f = g n²/h^⅓. White-Colebrook c_f = g/C², C = 18 log10(12h/k_s), "log relation with the water depth", **k_s 전형 0.01~0.15 m**. grainsize: k_s = 3·D90 (XBeach-G 기본). (매뉴얼 식은 sqrt(g/C²) 로 적혀 있으나 차원상 c_f = g/C² 가 맞다 — Chezy 식 (51) c_f = g/C² 와 일관.) XBeach-G 는 침투 · 침출 시 Conley & Inman (1994) 환기 경계층 보정 c_f = c_f0·Φ/(e^Φ − 1) — 침투면 커지고 침출이면 작아짐.
- **SWASH 매뉴얼 △**: constant · Chezy · Manning · Colebrook-White (값 = Nikuradse k_s) · 로그 벽 법칙.
- **Howe et al. (2019, JMSE 7(10) 358 ✓ 원문 — 브라우저)**: 식 (1) τ0 = ½ρ f|U|U → **우리 c_f = f/2**. 원형 크기 GWK (Hs 0.6~1.0 m, Tp 8~14 s, 경사면): 평균 **f ≈ 0.005 (매끈, k_s 0.003 mm) · 0.008 (아스팔트, k_s 1.5 mm)** → c_f 0.0025 · 0.004. 중간 크기 WRL f ≈ 0.01 (c_f 0.005). f 는 swash 주기 내내 ±20% 로 거의 일정, uprush · backwash 차 작음, Re 커지면 감소. **GWK 에선 Colebrook-White (Moody) + 표면 실제 k_s 로 ±50%** — 다른 (작은 규모 · 현장) 연구는 최대 ~600% 차. 측정값은 Moody 예측보다 큰 편 (비정상 · 발달 중 경계층 · 앞끝 수렴). 문헌 swash f 0.001~0.04.
- **깊이 의존 비교** (c_f, 계산):

| h | WC k_s 3·D90 (1.35 mm) | WC k_s 0.01 m | Manning 0.0123 | Manning 0.025 | 관측 |
|---|---|---|---|---|---|
| 1 m | 0.0019 | 0.0032 | 0.0015 | 0.0061 | 쇄파대 0.0007~0.006 |
| 0.5 m | 0.0023 | 0.0039 | 0.0019 | 0.0077 | 〃 |
| 0.2 m | 0.0029 | 0.0053 | 0.0025 | 0.0105 | 〃 |
| 2 cm | 0.0060 | 0.016 | 0.0055 | 0.023 | swash 0.01~0.05 (현장 0.03) |
| 5 mm | 0.011 | 0.050 | 0.0087 | 0.036 | 〃 |

- **판정**: Manning (h^−⅓) 은 어떤 n 으로도 두 구역을 같이 못 맞춘다 (D-M3-13). **White-Colebrook 은 얕은 곳에서 log 가 작아져 깊이 의존이 훨씬 강하다** → k_s ≈ 1 cm 하나로 쇄파대 (0.003~0.005) 와 swash (0.016~0.05) 관측 범위를 **둘 다** 지난다. 낟알 k_s (3·D90) 는 쇄파대엔 맞지만 swash 를 3~5 배 작게 낸다.
- **Howe 반영 후 판정**: 원형 크기 직접 측정은 **실제 표면 k_s (~1.5 mm, 우리 3·D90 1.35 mm 와 같은 크기) 로 c_f ≈ 0.004** — WC 낟알 k_s 의 swash 값 (h 2 cm 0.006 · 10 cm ~0.0035) 과 맞다. Raubenheimer 2004 현장 0.03 은 운동량 수지 간접 추정 (침투 · 가속 · 횡방향 항을 흡수할 수 있음) 이고 직접 측정과 7 배 차. → **직접 측정 기준이면 WC 낟알 k_s 가 근거 있는 선택**, D-M3-13 의 "swash n 0.025 가 현장과 맞다" 는 간접 추정에 기댄 것이라 약해진다.
- **남은 근거 문제**: k_s 1 cm 는 XBeach 전형 범위의 아래 끝일 뿐 우리 해변에서 유도된 값이 아니다. 후보 근거 — (a) Feddersen 2003 고도계 거칠기 (쇄파대 k_rms 수 cm, 원문 수치 미확인) · (b) 움직이는 바닥 (sheet flow) k_s 식 (Wilson 1989 류 k_s ∝ θ·d50 — 미조사) · (c) Howe 2019 의 k_s (원문 필요). 확인 전엔 낟알 k_s (유도 가능) 와 k_s 1 cm (범위 맞음) 를 둘 다 측정해 비교.

### D-M3-16. ★ setup 과대 원인 (#17 뒤 setup Stockdon 비 1.25, 2026-11-01)
- **SWASH 현장 검증 (Coastal Eng. 2022, S0378383922000436 △ 초록 — 원문 차단)**: IG · SS 파고는 관측 ±5~6% 인데 **물가 setup 40% (20 cm) 과대.** 저자 가설: **물가 근처 SS 에너지 과대와 연결.** 경계에서 IG-SS 위상 결합 · 물가 침식도 처오름에 크게 영향. → 같은 계열 (위상 분해 · 수심 평균) 모델에서 우리와 같은 방향 · 비슷한 크기.
- **Raubenheimer, Guza & Elgar (2001, JGR 106 △ 초록)**: 복사 응력 평형 이론이 바깥 · 중간 쇄파대 setup 은 맞추고 **물가로 갈수록 과소예측.** 비평면 해변용 새 물가 setup 경험식 제안 (원문 못 읽음 — 식 · 쓰는 경사 미확인).
- **Apotsos et al. (2007 JGR · 2007 MIT 학위논문 △ 초록)**: roller + 평균 흐름 (undertow) 바닥 응력을 넣으면 6 m 수심까지 setup 정확. **바닥 응력을 빼면 물가에서 과소예측** (setup 을 키우는 쪽), roller 는 총량엔 작은 효과 (사주 해변에선 분포). → 빠진 물리는 setup 을 **줄이는 쪽이 아니라 키우는 쪽** — 우리 과대를 설명 못 함.
- **Stockdon et al. (2006) 자체 △**: setup 은 전면 (foreshore) 경사 β_f 를 쓰는 차원 형태. 처오름 전체 검증 bias −17 cm · rms 38 cm (평균 144 cm, ~26%). setup 단독 오차 미확인. 다른 연구: 초·reef·허리케인 시뮬에선 Stockdon setup 이 **작게** 나온다는 보고 다수 — 식이 과소 쪽일 수 있음. 우리 단면은 전면 1:15 직선 + 바다 쪽 Dean (더 완만) 이라 β_f 하나로 대표되는지 의문 (Stockdon: 평균 경사 오차가 처오름 상대 오차의 51% 로 전파).
- **판정 (원인 후보, 우리가 확인할 순서)**: (1) **물가 근처 SS 에너지 과대** (SWASH 가설) — 내측 쇄파대 H_rms/h 를 포화 γ ≈ 0.42 (Thornton-Guza) 와 비교, 쇄파 소산이 물가 근처에서 약한지. 우리 S_inc 0.66 (작음) 과는 반대 방향이라 주의 · (2) **비교 기준 자체** — 1.25 배는 Stockdon 산포 (~26%) 안일 수 있음. 경사 정의 (β_f vs 쇄파대 평균) 로 기준값이 얼마나 바뀌는지 계산 · (3) **측정 정의** — 우리 물가 문턱 2 cm vs Stockdon 비디오 물가 (#14: 문턱 0.5 cm 면 setup 더 커짐). 빠진 물리 (roller · undertow 바닥 응력) 는 과대를 설명하지 못하므로 후보에서 뺀다.

### D-M3-17. ★ 하이브리드 쇄파 판정 — 우리 구현에 빠진 것 (#18 뒤, 2026-11-02)
#18: 안쪽 쇄파대 SS H_rms/h ≈ 0.9 (포화 0.42 의 2 배). 우리 쇄파: 칸마다 매 서브스텝 |η − SeaLevel|/h > 0.8 인 칸만 분산 끔 (BreakCS).
- **Bacigaluppi, Ricchiuto & Bonneton (2019, Water Waves 2, 207 · arXiv 1902.03021 ✓ 원문)**: **우리와 같은 MS92 + NSW 하이브리드**로 판정 기준 세 개 비교. Tonelli & Petti (2009~2012) "Local Criterion" 원 정의: 시작 ε = A/h > 0.8 (Fr ≈ 1.6 전이 · 고립파 한계 0.78), **한 번 켜지면 ε 가 0.55~0.25 로 내려갈 때까지 유지** (종료 기준, [47,48]). 영역: ε > 0.8 점에서 **파 진행 방향 아래쪽으로 ε = 0.3 인 점까지 전체를 NSW** (f_break = 0). 하이브리드는 격자 해상도에 민감 (Δx → 0 에서 결합 불안정 — Kazolea & Ricchiuto 2018 등). 판정이 쇄파 시작 위치를 정하고 그것이 쇄파대 파고 분포를 좌우. setup 시험 (Hansen & Svendsen 1:32) 에서 기준마다 setup · 파고 차이.
- **Tissier et al. (2012, CE 67 △)** · **Kazolea et al. (2014, JCP △)**: 앞면 기울기 · ∂η/∂t 기준 + 지속 (persistence) — 이번엔 원문 미확인.
- **Enhanced hybrid (Water 17(10) 1430, 2025 △ 초록)**: FUNWAVE-TVD 의 η/d > 0.8 은 완만한 경사용 — **급경사에선 문턱이 너무 커서 쇄파대를 놓쳐 큰 오차.** 우리 1:15 는 급한 편.
- **판정 — 우리 구현의 빠진 점**: (1) **종료 기준 · 지속 없음** — 마루가 0.8h 를 넘는 순간의 칸만 NSW, 마루 앞면 · 골은 계속 분산 → 분산항이 bore 가 가파러지는 걸 막아 **충격파 소산이 덜 일어난다** (SS 과대와 같은 방향) · (2) **영역 확장 없음** (ε = 0.3 까지 아래쪽) · (3) 기준 수위가 정지 수위 (setup 0.4 m 가 쌓인 안쪽에선 거의 항상 > 0.8 → 안쪽은 이미 NSW 일 수 있음 — 바깥 · 중간 쇄파대에서의 판정이 문제) · (4) 1:15 급경사에서 0.8 자체가 큼.
- **다음 (설계)**: Tonelli-Petti 원 정의대로 칸마다 쇄파 상태 플래그를 두고 시작 0.8 · 종료 ε < 0.3 (영역 정의의 0.3 과 같은 값, 0.55~0.25 범위 안) 지속. 바깥 · 안쪽 격자 둘 다. 검증: SS H_rms/h 단면이 0.42 쪽으로 · setup 비.

### D-M3-18. ★ 쇄파 모델 비교 — 해결책 후보 (#19 뒤, 2026-11-02)
#19: 바깥 격자에서 Hs/h 1.36 까지 안 부서짐. ε = |η|/h > 0.8 (마루 진폭) 은 파고로 H/h ≈ 1.2~1.6 에서야 켜진다.

| 모델 · 문헌 | 쇄파 시작 | 종료 · 지속 | 소산 방식 | 근거 |
|---|---|---|---|---|
| **(현재) Tonelli & Petti 2009~2012** (FUNWAVE-TVD) | ε = A/h > 0.8 | ε 0.55~0.25 (우리 0.3) | NSW 전환 (충격파) | Bacigaluppi 2019 ✓ · 급경사엔 0.8 이 큼 (Water 2025 △) |
| **Kazolea et al. 2014** (Bacigaluppi "Hybrid") | \|∂η/∂t\|/√(gh) > γ (0.35~0.65, 기본 **0.6**) **또는** \|∇η\| ≥ tan φ (φ 14°~33°) | bore Froude Fr_b = √(((2H₂/H₁+1)²−1)/8) < **1.3** (Tissier 2012), roller 길이 l_r = 2.9(H₂−H₁) 로 영역 | NSW 전환 | Bacigaluppi 2019 ✓ 원문 (MS92 + NSW, 우리와 같은 틀) — "꽤 만족스러움, 넓은 범위" |
| **Bacigaluppi 2019 Physical** | 마루 표면 유속 u_s / 파속 c_b > Fr_s,cr (1, Boussinesq 덜 천수 보정 0.75) | 위와 같음 | NSW 전환 | ✓ — Hybrid 와 비슷, 일부 (Hansen-Svendsen setup) 더 나음. 2 계 미분 · 거르기 필요 |
| **SWASH HFA, Smit et al. 2013** | ∂ζ/∂t > α√(gh), **α 0.6** | 지속 β = 0.3 (이웃 칸이 쇄파면 ∂ζ/∂t > β√(gh) 까지) | 정수압 (비정수압 끔 = 우리 분산 끔과 같은 뜻) | CE 2013 △ 2차 인용 |
| **Kennedy et al. 2000** (FUNWAVE 1.0 · Celeris · COULWAVE) | ∂η/∂t > η_t^(I) = (0.35~0.65)√(gh) | η_t^(F) = 0.15√(gh), 전이 시간 T* = 5√(h/g) | **와점성** ν = B δ² h ∂η/∂t 를 운동량에 (앞면 국소) | △ 2차 — 기본값 원문 미확인 |
| Schäffer et al. 1993 roller (MIKE 21 BW) | 앞면 기울기 | — | roller 운동량 항 | △ 미조사 |

- **공통점**: 문헌 다수 (Kazolea · SWASH · Kennedy) 가 시작을 **∂η/∂t/√(gh) ≈ 0.6** (수면 상승 속도 — 앞면이 서는 것) 으로 본다. 마루 높이 (ε) 보다 일찍, 앞면이 가파러질 때 켜짐. 하이브리드는 격자가 아주 고우면 결합 불안정 (Bacigaluppi 결론).
- **해결책 후보 (작은 변경 → 큰 변경)**:
  1. **SWASH 식 (∂η/∂t 시작 0.6 + 지속 0.3)** — 우리 Brk 버퍼 · NSW 전환 그대로, 판정량만 ε → ∂η/∂t/√(gh). 비용 최소. Kazolea 의 ∂η/∂t 조건과 같은 값.
  2. **Kazolea 전체** — 1 + 기울기 조건 (φ, 범위 넓음 — 값 선택 근거 필요) + bore Froude 종료 (마루 · 골 군집 분석 — GPU 에선 줄 단위 탐색 필요).
  3. **Kennedy 와점성** — 전환 대신 운동량 확산항. Celeris 계열 표준이지만 새 항 · 계수 (B, δ) 원문 확인 필요.
  4. Physical (u_s/c_b) — 미분 · 거르기 잡음, 1 · 2 와 비슷한 성능.
- **추천**: 1 부터 (근거 두 개 — SWASH · Kazolea 기본 γ 0.6, 기존 구조 재사용). 바깥 격자 Hs/h 와 안쪽 SS H_rms/h · setup 으로 판단, 부족하면 2 (기울기 조건) → 3.

### D-M3-19. ★ Kennedy 와점성 — FUNWAVE-TVD 문서 식 (#20 뒤, 2026-11-02)
- **FUNWAVE-TVD 문서 "Wave Breaking, roller and undertow" (fengyanshi.github.io ✓ 원문)**: TVD 판은 쇄파 두 방식 — Tonelli-Petti 전환 (0.8) 과 Kennedy (2000) 와점성. 와점성 항 R_bx = ∂x(ν ∂x P) + ∂y(ν ∂y P), R_by 같은 꼴 (**교차 미분 뺌 — 더 안정적**). ν = B δ_b² (h+η) η_t, **δ_b = 1.2**. Kennedy 원판은 B 를 0→1 로 부드럽게 (갑작스런 시작 · 불안정 방지), TVD 판은 불안정이 없어 B = 1 (η_t ≥ η_t*) / 0. 시작 η_t^(I) = C_brk1 √(gh), 종료 η_t^(F) = C_brk2 √(gh), **Kennedy C_brk1 0.65 · C_brk2 0.15**. Choi et al. (2018, Ocean Modelling 131): 실험에 맞추려면 C1 더 작게 · C2 더 크게 (Vincent-Briggs 0.45 · 0.35).
- Roller (Schäffer 1993 · Svendsen 1984 A = 0.9 H²) 는 FUNWAVE-TVD 에 질량 · 운동량 항으로 따로 있음 — 이번 범위 밖.
- **우리 구현 (m3-plan c9)**: 분산 유지 (전환 없음), 칸별 지속 판정 (Kennedy: 그 자리에서 η_t < η_t^(F) 까지), ν 를 BreakCS 에서, 확산은 서브스텝 끝에 **줄마다 암시적 (후진 오일러 · Thomas)** — 5 cm 칸에서 ν ~1 m²/s 면 명시적 한계 Δx²/4ν ≈ 0.6 ms 가 Δt 보다 작다 (FUNWAVE 는 보통 Δx 수십 cm~m). 면 ν 는 한쪽이 0 이면 0. y 줄 끝은 주기 대신 기울기 0 (근사).

### D-M3-20. ★ 와점성 쇄파의 격자 의존 · 판정 (#21 뒤 — Kennedy 가 바깥 격자에서 약함, 2026-11-02)
- **Kazolea & Ricchiuto (2018, Ocean Modelling — math.u-bordeaux.fr/~mricchiu/kr18.pdf ✓ 원문, pypdf 추출)**: 약분산 Boussinesq (Nwogu · GN — BOUSS-2D · FUNWAVE · COULWAVE · BOSZ · MIKE21 · TUCWave 계열) 에서 **하이브리드 vs 와점성 (TKE) 를 격자 크기별로 비교.**
  - 하이브리드: "switch 를 안정적으로 하기 어렵다… **격자를 고울수록 진동이 강해진다**… 완전히 격자 수렴한 결과를 보고한 문헌이 없다". 소산의 대부분이 **수치 소산** (격자 의존). 불안정 시작 격자가 경우 · 모델마다 다름 (예: Δx ≤ 0.05 m). → 우리 #20 · #21 붕괴와 같은 현상.
  - 와점성 (TKE): **수치 소산의 기여가 아주 작고 격자에 거의 둔감.** 비용은 더 들지만 "견고함 때문에 정당하다".
  - **판정 (두 방법 공통)**: (a) \|η_t\| ≥ γ√(gH), **γ ∈ [0.3, 0.65] — 쇄파 형태에 따라** · (b) **\|∇η\| ≥ tan φ_c, φ_c ∈ [15°, 30°]** (느리거나 멈춘 도수를 잡음, (a) 를 보완). 표시된 칸을 묶어 영역 → **roller 길이만큼 넓히거나**, Fr² = H_max(H_max+H_min)/(2H_min²) 로 끔. ν_t = C_ν √k ℓ_t, C_ν = 0.09^¼ ≈ 0.55, ℓ_t = κH (κ 경우마다), k 는 1 방정식 (생성 · 확산 · 소멸).
- **우리 Kennedy 구현과 차이**: (1) 판정이 η_t 하나 · 칸 단위 — 기울기 조건 · 영역 넓힘 없음 · (2) γ 0.65 는 범위의 **위 끝** (가장 늦게 켜짐) · (3) ν 가 η_t > 0 인 앞면 칸에만 (TKE 는 수송 · 확산으로 퍼짐).
- **판정 (D-M3-20)**: 와점성 방향 자체는 문헌이 지지 (격자 둔감, 하이브리드보다 견고). 바깥 격자에서 약한 건 격자 탓이라기보다 **판정이 늦고 좁은 것** 이 후보 — 원문 근거 있는 보완: 기울기 조건 (φ_c) 추가 · γ 를 쇄파 형태 (우리 ξ₀ ≈ 1.0, plunging 쪽) 에 맞게 범위 안에서 · 영역 넓힘. γ · φ_c 를 쇄파 형태로 고르는 기준은 Kazolea et al. 2014 ([12]) · Roeber 계 ([37]) 원문 필요 (미확인). 더 나아가면 TKE 1 방정식 (Nwogu · Zhang 2014).

### D-M3-21. ★ MS92 는 덜 천수된다 — 쇄파 시작이 늦는 원인 (m3-log #27 뒤, 2026-11-03)
- **FUNWAVE-TVD 원본 소스 (GitHub master ✓)**: `mod_global.F` `Cbrk1=0.65,Cbrk2=0.35`, `VISCOSITY_BREAKING = .FALSE.`, `SWE_ETA_DEP=0.7`; `init.F` `T_brk=20.0`. 기본 쇄파는 하이브리드 (|η|/h > 0.7), 와점성은 선택. `breaker.F` 주석: 정적 ν 면 "we should re-calibrate Cbrk2". (m3-log #26 에서 0.35 · 20 s 시험 — 개선 없음)
- **Bacigaluppi, Ricchiuto & Bonneton (2019, arXiv:1902.03021 ✓ 원문 ar5iv)** — **우리와 같은 Madsen & Sørensen 1992 Boussinesq** 에 쇄파 판정 셋을 비교.
  - "the Boussinesq model (1) under-shoals compared both to fully non-linear models and to other weakly non-linear models" — "This is a known phenomenon". 파형이 "shorter and less steep".
  - 운동학 판정 (Fr_s = 1) 은 "a late onset of breaking… a consequence of the undershoaling properties of the Madsen and Sørensen model, that provide waves with reduced steepness" → 늦게 부서져 파가 더 커짐. 보정으로 Fr_s 0.75 를 씀 ("to compensate for the shoaling behaviour").
  - 하이브리드 판정 (Kazolea 2014 [23]): |∂_x η| ≥ tan φ (φ ∈ [14°, 33°]) **또는** η_t/√(g|h|) > γ (0.35 ≤ γ ≤ 0.65), "[23] 에서 γ = 0.6 이 기본". 막대 위 주기파 (어려운 경우) 는 [23] 을 따라 **γ = 0.3 · φ 30°**. 이 판정이 막대 경우에서 "the only one capturing the correct magnitude and phase". 지역 판정 (η/h > 0.8) 은 경사 고립파에선 가장 일찍 켜지나 막대에선 "essentially fails".
- 다른 근거 (원문 미확인 — 2 차 · 기억): Wei, Kirby, Grilli & Subramanya 1995 (JFM 294:71) 완전비선형이 쇄파 근처 파고 · 위상속도 더 정확 · Bonneton et al. 2011 (JCP 230:1479) "fully nonlinear models are required" (마지막 천수 단계) · Filippini et al. 2016 (CE) 향상 Boussinesq 의 비선형 천수 성질 · Kennedy 2000 문턱 0.65 는 완전비선형 FUNWAVE 로 정함.
- **우리 진단 (#27) 과 맞음**: 앞면 10 칸 넘게 해상되는데 Hs/h 0.73 에서 기울기 24°, η_t/√(gh) 최대 0.62 → Kennedy 0.65 · Kazolea 30° 둘 다 늦게 켜짐.
- **판정 — 문헌 근거 있는 선택지**: (1) MS92 를 쓰는 Bacigaluppi 처럼 하이브리드 판정 범위 안에서 낮은 쪽 (γ 0.3 · φ 30°, Kazolea 2014 를 따른 값) — 다만 γ 를 경우마다 고르는 기준은 원문 미확인 · (2) 완전비선형 식 (Wei 1995 · SGN) 으로 바꾸면 0.65 를 보정 없이 — 큰 공사 · (3) 지역 η/h 판정 OR 보조 (Tonelli-Petti · Shi) — 막대 · 얕은 곳에서 실패 보고.

- **경계 기대값 근거 재확인 (2026-11-03) — Raubenheimer, Guza & Elgar 1996 (JGR 101(C11), doi 10.1029/96JC02433 △ 초록)**: 원문 못 읽음 (WHOI · Wiley 403, VLIZ 비공개). 초록: γs (sea-swell Hs, 0.05–0.18 Hz / 평균 수심) 는 β 가 클수록 · kh 가 작을수록 커지고 β/kh 와 상관, 개별 예측 오차 < 20 %. **센서 수심 0.80–2.10 m (물가에서 50–120 m)**. Zhang et al. 2021 (arXiv 2104.00208 ✓) 도 계수 없이 "Hs/h 는 kh 가 작을수록 커진다 · Raubenheimer 는 포화 쇄파대" 로만 인용.
  - **판정**: 계수 0.19 · 1.05 는 기억값 그대로 미확인. 더 중요한 건 **우리 경계 h 0.58 m 는 자료 범위 (≥ 0.80 m) 밖, β/kh 0.52 도 외삽** — 추세상 더 얕으면 γs 는 더 크다. 그래서 "기대 0.74 → 실측 1.18 은 1.6 배 과대" 는 근거가 약하다. 경계 Hs/h 는 판정 기준에서 빼고, 쇄파 소산 판단은 자료 범위 안 지표 (Stockdon setup · swash) 로 한다.

### D-M3-23. ★ T4 모래 — 소류사 식 · 계수 (2026-11-03)
- **소류사 = MPM 형 (입경만으로 정해짐)** — Postacchini et al. (2014), *Coastal Eng.* 89, 99–105 △ (원문 PDF 읽음, 식 기호는 추출이 깨짐; [PDF](https://research.utm.my/wp-content/uploads/sites/62/2017/12/Sediment-transport-and-morphodynamics-generated-by-a-dam-break-swash-uprush-Coupled-vs-uncouple-modelling.pdf)): swash 댐 붕괴에 "the modified Meyer–Peter–Müller formula (see Besio et al., 2003)", θ = C_f·v²/((s−1)g·d₅₀), Exner 를 수리 풀이와 같은 유한체적으로. → q* = 8(θ − θc)^1.5, q = q*·√((s−1)g·D³) · u/|u|.
  - Grass q = A·u³ 의 A 는 실험 맞춤 (같은 논문: "A = 0.0014 s²m⁻¹ … and A = 0.0026 s²m⁻¹ … respectively for fine and coarse sands") → **튜닝 금지 원칙으로 쓰지 않는다.** Kelly & Dodd 2010 · Pritchard & Hogg 2005 의 A 값은 못 찾음.
  - C_f 는 우리 마찰 (c7 구역 마찰, `CfAt`) 그대로 — 수리와 같은 바닥 응력.
- **θc — Soulsby & Whitehouse (1997)** △ (강의노트 · SCHISM 코드): θc = 0.30/(1 + 1.2D*) + 0.055[1 − exp(−0.020D*)], D* = (g(s−1)/ν²)^(1/3)·D. D 0.25 mm → θc ≈ 0.042.
- **침강속도 — Soulsby (1997)** △: w_s = (ν/D)[√(10.36² + 1.049D*³) − 10.36] → 0.2 / 0.25 / 0.3 mm 에서 0.026 / 0.036 / 0.045 m/s. (부유사 단계에서 씀)
- **공극률 p = 0.4** ✓ (XBeach `por` 기본, 범위 0.3–0.5).
- **사태 (avalanching)** ✓ XBeach 매뉴얼: |∂z_b/∂x| > m_cr 이면 넘친 만큼 아래로, "The default values are 1 and 0.3 respectively" (dryslp · wetslp — 순서 문맥상 마른 1 · 젖은 0.3). → 열침식 문턱 = 마른 칸 1.0, 젖은 칸 0.3.
- **경사 보정** ✓ XBeach 선택지 (Roelvink · Soulsby · Fredsøe θ' = θcosβ(1 ± tanβ/tanφ)) — 계수 기본값 못 찾음 → 첫 판은 빼고 사태로만.
- **결합**: 약결합 (수리 스텝 → Exner → 새 바닥을 다음 스텝에) 로 충분 (Postacchini: 결합 · 비결합 차 선단 속도 2 % · 운반량 11 %, 단 비결합은 댐 위치 세굴 2.5–5 배 — 새 바닥은 반드시 되먹임). Zhu & Dodd 2015 △: 비결합은 침식 과대.
- **부유사 (뒤 단계)**: XBeach 평형 농도 C_eq + 적응 시간 T_s = max(tsfac·h/w_s, T_s,min) ✓(요약). Pritchard & Hogg pickup 계수 못 찾음.
- **벤치마크 후보** △: 침식 바닥 댐 붕괴 정확 Riemann 해 · Louvain 실험 (Fraccarollo & Capart 2002) — Postacchini 2012/2014.

### D-M3-4. 격자 구현 — Niagara Grid2D 가 아니라 자체 RDG (엔진 소스 ✓)
- Epic 의 얕은 물은 있다: `Engine/Plugins/FX/NiagaraFluids/Content/Modules/Grid2D/ShallowWater/` (`Grid2D_SW_Advect · UpdateDepthGrid · FilterOvershoot · ExtrapolateVelocities · MovingWindow_*` …) · `Plugins/Experimental/WaterAdvanced` 의 `ShallowWaterRiverActor.cpp:339` 가 `Grid2D_SW_River` 를 쓴다. 바닥은 **SceneCapture 깊이로 찍어 읽기만** (`:107`) — 단방향 시각 효과. 침식 · 모래 · 수분 채널 없음. 모듈 이름으로 보아 이류 + 넘침 거르기 계열 (uasset 그래프라 알고리즘 세부는 미확인).
- Niagara GPU 틱은 정해진 세 시점에만 돈다: `ENiagaraGpuComputeTickStage { PreInitViews, PostInitViews, PostOpaqueRender }` (`Niagara/Public/NiagaraCommon.h:1924-1926`). 우리 입자 시뮬 RDG 패스 사이에 끼울 수 없다 → M4 의 **같은 프레임 양방향 결합**(격자 → 입자 하중 · 수분, 입자 → 장애물 · 파괴 환원)이 막히거나 1 프레임 늦는다. 외부 RDG 버퍼를 읽히려면 사용자 정의 DI 를 C++ 로 써야 한다.
- 자체 RDG 는 SandGpu 와 같은 `FRDGBuilder` 에서 순서를 우리가 정한다 (M1 메셔가 이미 같은 프레임에 시뮬 버퍼를 읽는다, C15).

---

## E. 증발 / 건조 — 토양물리학 (그래픽스 공백)

> **여기가 논문 공백.** 그래픽스에 증발/건조를 다룬 논문이 사실상 없다.
> 토양물리학/화학공학 건조 이론에서 직접 이식해야 한다.

### 물이 빠지는 두 경로 (구분 필수)

| | 배수 (drainage) | 증발 (evaporation) |
|---|---|---|
| 원인 | 중력 | 햇빛 / 바람 |
| 속도 | **빠름** (초~분) | **느림** (분~시간) |
| 멈추는 지점 | **[포장용수량](terms/field-capacity.md)(field capacity)** 에서 멈춤 | **0까지 감** |
| 출처 | A1의 Darcy | E절 |

> 파도가 닿는 자리의 모래가 항상 모래성 쌓기 좋은 이유:
> 적셔짐 → 빠르게 배수 → field capacity에서 멈춤 → 그게 마침 최적 강도.

### 딱 3개만 읽는다면

**E1. Or, Lehmann, Shahraeeni, Shokri (2013)**
**"Advances in Soil Evaporation Physics — A Review"** — Vadose Zone Journal 12(4)
→ **여기서 시작.** 현대 표준 리뷰. 1/2단계 전환, [건조 전선](terms/drying-front.md), 공극 구조, 대기 [경계층](terms/boundary-layer.md) 결합

**E2. Lehmann, Assouline, Or (2008)**
**"Characteristic lengths affecting evaporative drying of porous media"** — Physical Review E 77, 056309
→ **"1단계가 언제 끝나는가"의 정량적 답.** 모세관이 물을 표면까지 끌어올릴 수 있는
최대 깊이([특성 길이](terms/characteristic-length.md) `L_C`)를 공극 크기 분포에서 유도. 코드의 `crustScale`이 이것.
**모래는 L_C가 짧다 (굵은 모래 수 cm)** → 표면이 빨리 마르고 그 다음 전선이 천천히 내려감

**E3. van Genuchten (1980)**
**"A closed-form equation for predicting the hydraulic conductivity of unsaturated soils"** — SSSAJ 44
→ **실제로 구현할 곡선.** 수분량 ↔ 모세관 흡입력 ↔ 투수계수.
흡입력이 곧 알갱이를 당기는 힘이므로 **수분 → 흡입력 → 점착력**이 물리적으로 이어진다.
B1의 강도 곡선을 경험식이 아니라 여기서 유도할 수 있음.

### 2단계 모델

```
1단계 (등속 건조기, constant-rate)
  모세관이 안쪽 물을 표면으로 계속 공급 → 표면이 계속 젖어 있음
  → 속도를 결정하는 건 모래가 아니라 공기 (햇빛·바람·습도). 일정함

2단계 (감속 건조기, falling-rate)
  모세관 공급이 못 따라감 → 건조 전선이 안으로 후퇴
  → 수증기가 마른 껍질을 통과해 확산돼야 함 → rate ∝ 1/두께

 시작            1단계            2단계
┌────────┐    ┌────────┐    ┌────────┐
│▓▓▓▓▓▓▓▓│    │▓▓▓▓▓▓▓▓│    │░░░░░░░░│ ← 마른 껍질
│▓▓▓▓▓▓▓▓│    │▓▓▓▓▓▓▓▓│    │░▓▓▓▓▓▓░│
└────────┘    └────────┘    └────────┘
```

### 구현 (3번의 `W` 채널 확장)

```csharp
const float FIELD_CAPACITY = 0.35f;   // 중력으로 못 빼는 잔류량
const float L_C            = 0.03f;   // 특성 길이. 굵은 모래 수 cm

void Step(float dt)
{
    // ① 침투 — 위에 자유수가 있으면 흡수 (A1 Darcy)
    W += infiltrationRate * saturate(waterDepth) * dt;

    // ② 배수 — field capacity 초과분만, 빠르게 아래로
    if (W > FIELD_CAPACITY)
        아래셀로_이동(drainRate * (W - FIELD_CAPACITY) * dt);

    // ③ 증발 — 표면 노출 셀만. 2단계 모델
    if (isSurfaceExposed)
    {
        float sun = saturate(dot(normal, sunDir)) * shadowMask;   // ★ 햇빛
        float rate = evapBase * sun * windFactor;
        if (dryFrontDepth >= L_C)
            rate /= (1 + dryFrontDepth / crustScale);             // 2단계
        W -= rate * dt;
    }

    // ④ 모세관 재분배 — 이게 있어야 1→2단계 전환이 저절로 일어난다
    W += capillaryDiffusion * (이웃평균W - W) * dt;

    W = saturate(W);

    // ⑤ 강도로 변환 (B1 곡선)
    strength   = strengthCurve.Evaluate(W);
    talusAngle = lerp(34f, 90f, strength);    // 하이트필드
    cohesion   = maxCohesion * strength;      // 입자
}
```

**van Genuchten / Brooks-Corey 곡선**
```csharp
float Se = (theta - theta_r) / (theta_s - theta_r);     // 유효 포화도
float suction = P_entry * pow(Se, -1f / lambda);        // 모세관 흡입력
float K = K_sat * pow(Se, 3f + 2f / lambda);            // 투수계수
```
**핵심: `K`가 `Se`의 3~5제곱.** 조금만 말라도 물 이동 능력이 폭락한다 —
이게 2단계로 넘어가는 물리적 이유이고, 지수 하나로 표현된다.

**수치 감각**: 잠재 증발량 여름 한낮 5~10 mm/day. 표면 1~2mm 층 기준 **수십 분**.
실제 모래성이 눈에 띄게 부슬거리기까지 더운 날 **30분~2시간**.
게임에서는 압축하되 **1단계는 빠르고 2단계는 느리다**는 비율을 유지할 것.

### 이 모델에서 저절로 나오는 것 (게임적으로 좋음)

- 양지쪽 벽이 먼저 무너짐 (증발률이 법선·그림자 의존)
- 첨탑이 기단보다 먼저 감 (표면적/부피 비)
- 그늘/북쪽 면이 오래 버팀 → 배치가 전략이 됨
- 물을 다시 부으면 강도는 회복되지만 **이미 무너진 형상은 안 돌아옴** → 유지보수 압박
- 마르면서 알베도↑ 러프니스↑ — 같은 `W` 하나로 구동

### E. 계보 / 보충

**고전 — 2단계 개념의 기원**

| 논문 | 내용 |
|---|---|
| Sherwood (1929), "The Drying of Solids", Ind. Eng. Chem. | 화학공학 원조. **등속/감속 건조기** 용어의 출처 |
| Philip & de Vries (1957), "Moisture movement in porous materials under temperature gradients", Trans. AGU | 액체+수증기+열 결합. 2단계의 이론적 토대 |
| Gardner (1958), "Some steady-state solutions of the unsaturated moisture flow equation...", Soil Science | 모세관 최대 공급률의 원조 |
| Gardner & Hillel (1962), "The relation of external evaporative conditions to the drying of soils", JGR | 1단계는 외부 조건이, 2단계는 토양이 속도를 결정 |
| Idso et al. (1974), "The three stages of drying of a field soil", SSSAJ | 3단계 버전. 3단계는 게임에서 무시 가능 |
| Hillel, *Introduction to Environmental Soil Physics* (교재) | 배경 부족하면 여기 먼저 |

**현대 — Dani Or 그룹 (ETH Zürich)**

| 논문 | 내용 |
|---|---|
| Shokri, Lehmann, Vontobel, Or (2008), "Drying front and water content dynamics during evaporation from sand delineated by neutron radiography", WRR | **중성자 촬영으로 모래 속 건조 전선을 직접 찍음.** 시각 레퍼런스로도 좋음 |
| Shokri & Or (2011), "What determines drying rates at the onset of diffusion controlled stage-2 evaporation in porous media?", WRR | 1→2단계 전환 시점과 속도 |
| Shahraeeni, Lehmann, Or (2012), "Coupling of evaporative fluxes from drying porous surfaces with air boundary layer", WRR | 공기 경계층 결합. `sun`, `windFactor` 항의 근거 |
| Lehmann & Or (2009), "Evaporation and capillary coupling across vertical textural contrasts in porous media", PRE | 입도가 다른 층이 겹칠 때 |

**지배 방정식**

| 논문 | 내용 |
|---|---|
| [Richards](terms/richards-equation.md) (1931), "Capillary conduction of liquids through porous mediums", Physics 1 | **Richards 방정식.** 불포화 흐름의 근본 PDE (Darcy의 불포화 확장) |
| Brooks & Corey (1964), "Hydraulic properties of porous media", CSU Hydrology Paper 3 | van Genuchten보다 단순한 멱함수. **게임에는 이쪽이 나을 수 있음** |
| Mualem (1976), "A new model for predicting the hydraulic conductivity of unsaturated porous media", WRR | van Genuchten과 짝 ("van Genuchten–Mualem") |

---

## F. 해변 지하수면 & swash 침투/유출

> 해변에서는 증발보다 **조석에 따른 지하수면 변동**이 모래 수분을 더 크게 지배할 때가 많다.
> 그리고 구현이 가장 쉽다 — 높이 하나를 시간에 따라 올렸다 내리면 된다.
> ⚠️ 이 절은 서지 검증이 가장 덜 됐다.

### 개념: exit point가 해변을 둘로 가른다

```
                       ┌── 상부: 불포화. 스며듦(influent)
                       │    백워시 약함 → 모래 쌓임 (accretion)
    ─ ─ ─ exit point ──┤
                       └── 하부: 포화. 배어나옴(effluent)
                            백워시 강함 → 모래 깎임 (erosion)
```

**게임 함의**: 조석에 따라 [exit point](terms/exit-point.md)가 이동 → 모래성 위치가 곧 전략.
낮은 곳 = 항상 최적 수분이나 파도에 깎임 / 높은 곳 = 안전하나 마름.
이게 실제 해안공학의 **[beach dewatering](terms/beach-dewatering.md) 공법**(지하수면을 낮춰 퇴적을 유도)의 원리이기도 하다.

### F1. Horn (2002)
**"Beach groundwater dynamics"** — Geomorphology 48

그래픽스가 아니라 **물리지리학 리뷰**. 알고리즘이 없고, 가져올 것은 **머릿속 모델과 닫힌 식 몇 개**.

> **해변은 바닷물이 드나드는 스펀지다. 그 스펀지 속 물 높이가 어디까지 차 있느냐가,
> 파도가 모래를 쌓을지 깎을지를 결정한다.**

#### 구조 — exit point가 해변을 가른다

```
   육지                                                  바다
 ┌──────────────────────────────────────────────────────────┐
 │░░░░░░░░░░░ 불포화 (마름) ░░░░░░░░░░░░░░                    │
 │~~~~~~~~~~~~~~~ 지하수면 ~~~~~~~~~~~~~~~◆                  │
 │▓▓▓▓▓▓▓▓▓ 포화 ▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓ ╲ exit point       │
 │▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓╲~~~~ 해수면 ~~~~  │
 └──────────────────────────────────────────────────────────┘
   ← influent 구역 ──┤◆├── effluent 구역 →
```

| 구역 | 위치 | 물의 방향 | 결과 |
|---|---|---|---|
| **influent** | exit point **위** | 파도 물이 모래로 **들어감** | 퇴적 |
| **effluent** | exit point **아래** | 지하수가 모래에서 **나옴** | 침식 |

그 사이의 물이 배어나오는 띠 = **[seepage face](terms/seepage-face.md)**. 실제 해변에서 물가 조금 위가
유난히 질척하고 반들거리는 구간.

#### 조석 응답 — 감쇠 + 위상 지연 (★ 닫힌 식)

조석이 안쪽으로 파고들며 **약해지고 늦어진다.** 선형화하면:

```
h(x, t) = h_mean + A · exp(−x/L) · sin(ωt − x/L)

L = √( 2·K·D / (n·ω) )      ← 감쇠 길이 (tidal decay distance)
```
- `K` 투수계수 (모래 10⁻⁴ ~ 10⁻³ m/s), `D` 대수층 두께, `n` 유효 공극률(~0.3)
- `ω` 조석 각진동수 (반일주조 12.42h → ~1.4×10⁻⁴ rad/s)

**실제 숫자**
```
굵은 모래 K=10⁻³, D=2m, n=0.3  →  L ≈ 10 m
고운 모래 K=10⁻⁴               →  L ≈ 3 m
```
→ **조석 영향 도달 거리 5~30 m.** 게임 스케일에 절묘하게 맞는다.
→ `x = L` 지점에서 지하수면 최고점이 만조보다 **약 2시간 늦게** 온다.
→ **시뮬레이션이 필요 없다. 위치와 시간만 넣으면 나온다. 비용 0.**

#### 비대칭과 초과높이

```
        ╱▔▔▔╲___
       ╱         ▔▔▔╲___          밀물: 해안선이 지나가며 직접 연결 → 순식간에 참
  ────╱───────────────────▔▔───   썰물: 연결 끊기고 seepage face로만 배출 → 느림
      평균 해수면
```
이 비대칭 때문에 시간 평균이 평균 해수면보다 위 = **[super-elevation](terms/super-elevation.md)**.

**주의: 위 선형 공식은 대칭이라 초과높이를 못 낸다.** 비선형성 + seepage face에서
나오는 현상이므로 게임에서는 **오프셋 항으로 더한다.**

#### ★ 침식/퇴적 — 메커니즘 3개가 서로 싸운다

**① 부피 손실** (가장 단순, 가장 강력)
```
uprush 100 올라옴 → 20이 스며듦 → backwash 80만 내려감
→ 내려가는 물이 약함 → 모래를 덜 끌고 감 → 퇴적
```

**② [유효 중량](terms/seepage-force.md) (seepage force)** — 물이 알갱이에 거는 항력. 방향이 결정적
- 하향 침투 → 알갱이를 눌러줌 → **무거워짐 → 안정화**
- 상향 유출 → 알갱이를 들어올림 → **가벼워짐 → 불안정화, 심하면 액상화**

**③ 경계층 두께** — **①②와 방향이 반대**
- 하향 침투 → 경계층 **압축** → 속도 기울기 가팔라짐 → 전단응력 ↑ → **불안정화**
- 상향 유출 → 경계층 **부풀음** → 전단응력 ↓ → **안정화**

|  | 침투 (물이 들어감) | 유출 (물이 나옴) |
|---|---|---|
| ② 유효 중량 | 눌러줌 → 안 움직임 | 들어줌 → 잘 움직임 |
| ③ 경계층 | 세게 긁음 | 살살 긁음 |
| **합** | **무겁지만 세게 긁힌다** | **가볍지만 살살 긁힌다** |

②와 ③이 정확히 반대라 **어느 쪽이 이기는지가 미결 문제.**
Butt et al. 2001의 제목이 *"onshore or offshore?"* 인 이유.

**입도가 결정한다 — 하지만 통설과 다른 이유로**

`K ∝ d²` ([Hazen](terms/hazen-relation.md)). 굵은 모래(1mm) → 고운 모래(0.15mm)면 K가 대략 **40~50배 하락**.

swash 한 주기(2~10초) 동안 실제로 스며드는 깊이 `≈ K·i·t` (i ~ O(1)):
```
굵은 모래  10⁻³ × 5s   = 5 mm     ← swash 수막 두께(10~50mm)의 유의미한 비율
고운 모래  2×10⁻⁵ × 5s = 0.1 mm   ← 사실상 0
```

→ **고운 모래에서는 ③이 이기는 게 아니라, ①②③이 전부 사라진다.**
   침투/유출 메커니즘 자체가 **굵은 해변의 현상**이다.
   ②vs③ 논쟁은 효과가 측정되는 중~조립 해변에서 벌어지는 것.

> ⚠️ **오해 주의 — "세립사는 물이 안 스민다"가 아니다.**
> 위 계산은 **swash 한 주기(초 단위)** 기준이다. 시간 스케일이 바뀌면 결론이 뒤집힌다.
>
> | | swash 5초 | 조석 반주기 6시간 |
> |---|---|---|
> | 조립사 K=10⁻³ | 5 mm | 수 m |
> | 세립사 K=5×10⁻⁵ | 0.25 mm | 1 m 이상 |
>
> 같은 모래인데 4,000배 시간 차이. **스펀지에 물을 끼얹느냐 담가두느냐의 차이.**
>
> **오히려 세립사 해변이 더 젖어 있다:**
> 1. 배수도 느리다 (`K`는 나가는 속도이기도 함) → 머금고 있음
> 2. [모세관 상승대](terms/capillary-fringe.md)가 `1/d`로 두껍다 — 조립 7cm / 중립 15cm / **세립 35cm** / 실트 1~3m
> 3. `L ∝ √K`라 지하수면이 조석을 못 따라감 → 높은 위치에 머물고 seepage face가 넓게 유지
>
> → 넓고 평평하고 젖은 모래가 거울처럼 단단한 해변(자전거가 다니는 그런 곳)이 세립사다.
>
> **세립사에서 죽는 것은 물이 아니라 동역학이다.** 지하수면도 있고 exit point도 있고
> 오히려 더 젖어 있지만, **파도 한 번이 아무것도 바꾸지 않고 조석에도 상태가 잘 안 변한다.**
> 게임에서 문제인 이유는 물리적 부정확성이 아니라 **플레이어에게 보여줄 변화가 없다는 것.**

→ 관측되는 지형과 일치: **자갈/굵은 모래 해변은 가파르고([reflective](terms/reflective-dissipative.md)),
   고운 모래 해변은 완만하다(dissipative).** (→ Masselink & Li 2001)

→ **게임 결정: 굵은/중간 모래로 설정하고 ①②만 구현. ③은 무시.** 물리적으로 방어 가능.

#### 논문이 지적하는 한계 — 우리에게는 면허

| 고전 해석해의 가정 | 실제 해변 |
|---|---|
| [Dupuit 가정](terms/dupuit-assumption.md) (수직 등전위선) | 해변면이 경사져서 깨짐 |
| 모세관 무시 | 모래 모세관 상승대가 수십 cm |
| seepage face 없음 | 존재하고, 배수를 지배 (초과높이의 원인) |
| 불포화대 무시 | 사실 여기가 대부분 |

또 **[swash zone](terms/swash-zone.md)에서 측정 자체가 어렵다**는 점을 강하게 지적. 데이터가 귀하다.
→ 정밀 수치해로 가봐야 얻을 게 적다 = **해석식 + 오프셋으로 충분하다는 면허.**

### F2. Horn (2006)
**"Measurements and modelling of beach groundwater flow in the swash-zone: a review"** — Continental Shelf Research 26

F1의 후속. swash zone에 초점.

### 고전 / 기초

| 논문 | 내용 |
|---|---|
| **Grant (1948), "Influence of the water table on beach aggradation and degradation", J. Marine Research** | **exit point 개념의 원조.** 지하수면이 해변의 퇴적/침식을 가른다 |
| **Nielsen (1990), "Tidal dynamics of the water table in beaches", WRR 26(9)** | **이 분야의 고전.** 지하수면 진동이 **비대칭** — 밀물에 빠르게 차고 썰물에 천천히 빠짐 → 평균보다 높아짐 |
| Turner (1993), "Water table outcropping on macro-tidal beaches: A simulation model", Marine Geology | 지하수면이 해변 표면과 만나는 지점의 모델 |
| Turner, Coates, Acworth (1997), "Tides, waves and the super-elevation of groundwater at the coast", J. Coastal Research 13(1) | **super-elevation** — 왜 해변 지하수면이 평균 해수면보다 높은가 |
| Raubenheimer, Guza, Elgar (1999), "Tidal water table fluctuations in a sandy ocean beach", WRR 35(8) | 실측 |
| Baird & Horn (1996), "Monitoring and modelling groundwater behaviour in sandy beaches", J. Coastal Research | 관측 + 모델 |

### 모세관을 포함한 것 (E절과 연결)

| 논문 | 내용 |
|---|---|
| **Li, Barry, Parlange, Pattiaratchi (1997), "Beach water table fluctuations due to wave run-up: Capillarity effects", WRR 33(5)** | **모세관 효과 포함.** E절의 불포화대 논의와 직접 연결 |
| Li & Barry (2000), "Wave-induced beach groundwater flow", Advances in Water Resources | 파랑 유도 지하수 흐름 |
| Nielsen & Perrochet (2000), "Watertable dynamics under capillary fringes: experiments and modelling", Advances in Water Resources | **모세관 상승대(capillary fringe).** 지하수면 위 수십 cm도 젖어 있는 이유 |
| Cartwright, Baldock, Nielsen 등 (2006), "Swash-aquifer interaction in the vicinity of the water table exit point on a sandy beach", JGR Oceans | exit point 주변의 swash-대수층 상호작용 |

### swash 침투/유출이 퇴적물에 미치는 영향 ★ 직접 관련

| 논문 | 내용 |
|---|---|
| **Packwood (1983), "The influence of beach porosity on wave uprush and backwash", Coastal Engineering** | 다공성이 uprush/backwash를 어떻게 바꾸는가. 원조 |
| **Turner & Masselink (1998), "Swash infiltration-exfiltration and sediment transport", JGR 103(C13)** | **②(유효 중량) vs ③(경계층)을 정량 비교하는 프레임워크.** 어느 게 언제 이기는지 |
| **Butt, Russell, Turner (2001), "The influence of swash infiltration–exfiltration on beach face sediment transport: onshore or offshore?", Coastal Engineering** | **정확히 필요한 메커니즘.** 스며들면 퇴적, 배어나오면 침식 |
| **Masselink & Li (2001), "The role of swash infiltration in determining the beachface gradient: a numerical study", Marine Geology** | **왜 굵은 모래 해변이 더 가파른가** — 침투 때문. 지형 생성의 근거 |
| Elfrink & Baldock (2002), "Hydrodynamics and sediment transport in the swash zone: a review and perspectives", Coastal Engineering | swash zone 종합 리뷰 |
| Masselink & Puleo (2006), "Swash-zone morphodynamics", Continental Shelf Research | 위의 후속 리뷰 |
| Turner & Leatherman (1997), "Beach dewatering as a 'soft' engineering solution to coastal erosion: A history and critical review", J. Coastal Research | 지하수면을 인위적으로 낮춰 퇴적 유도. 메커니즘의 실무 검증 |

### 패턴 형성 (선택)

| 논문 | 내용 |
|---|---|
| Werner & Fink (1993), "Beach cusps as self-organized patterns", Science | 물 빠질 때 생기는 규칙적 만곡 무늬 |
| Coco & Murray (2007), "Patterns in the sand: from forcing templates to self-organization", Geomorphology | 해변 자기조직화 패턴 리뷰 |

### 구현 (가장 쉬움)

```csharp
// ── 지하수면: 시뮬레이션 없이 해석식으로 (F1) ──────────────
float WaterTable(float distFromShore, float t)
{
    float L     = sqrt(2f * K * D / (n * omega));   // 감쇠 길이. 모래 기준 5~30 m
    float decay = exp(-distFromShore / L);
    float phase = TWO_PI * t / tidePeriod - distFromShore / L;   // 위상 지연

    return seaLevel
         + tideAmp * decay * sin(phase)             // 감쇠 + 지연 (선형해)
         + superElevation * decay;                  // 비대칭 초과높이 (경험적 오프셋)
}

// ── 수분 ─────────────────────────────────────────────
float wt = WaterTable(dist, time);

if (cellHeight < wt)
    W = 1.0f;                                              // 포화
else if (cellHeight < wt + capillaryFringe)
    W = max(W, 1.0f - (cellHeight - wt) / capillaryFringe); // 모세관 상승대

// ── exit point → 침식/퇴적 방향을 뒤집는다 ───────────────
bool isEffluent = (cellHeight < wt);

if (isEffluent)
{
    erosionRate *= effluentBoost;     // ② 유효 중량 감소 → 잘 깎임
}
else
{
    backwashVolume -= infiltrationRate * dt;   // ① 부피 손실 → 백워시 약화
    erosionRate    *= influentDamp;            // ② 유효 중량 증가 → 안정
}
// ③ 경계층 효과는 구현하지 않음 (굵은 모래 가정 — F1 참조)
```

---

## G. 파도

### G-0. "파도의 세기"는 네 가지가 섞인 말

| 양 | 의미 | 게임에서 |
|---|---|---|
| 파고 `H` | 파도 높이 | 시각적 크기 |
| **주기 `T`** | 마루 사이 시간 | **의외로 여기가 핵심** |
| **[처오름](terms/runup.md) `R`** | 물이 해변을 얼마나 올라오는가 | **모래성 생사를 가름** |
| [바닥 전단응력](terms/bed-shear-stress.md) `τ` | 알갱이를 실제로 끄는 힘 | 침식 속도 |

**파고가 크다고 잘 깎이는 게 아니다. 넷이 따로 논다.**

### G-1. 파도가 만들어지는 것 — 바람 × fetch × 지속시간

셋 중 가장 작은 것이 병목. 다 채워지면 **[완전발달해상](terms/fully-developed-sea.md)**이라 더 안 커진다.

```
JONSWAP 취송거리 제한 관계 (대략)
   파고   H_s ∝ U¹   · F^0.5
   주기   T_p ∝ U^⅓  · F^⅓
```
**주기는 파고보다 훨씬 느리게 자란다.** 국지 바람으로 [장주기파](terms/infragravity-wave.md)를 만들 수 없는 이유.

완전발달해상의 첨두 주기 (Pierson-Moskowitz):
```
T_p ≈ 0.75 ~ 0.8 × U        (U: m/s, T: s)

풍속 10 m/s → T_p ≈ 8 s
풍속 20 m/s → T_p ≈ 15 s     ← 큰 폭풍이라야 장주기가 나온다
```

### G-2. ★ 주기를 정하는 진짜 요인 = 폭풍까지의 거리

심해 [분산 관계](terms/dispersion-relation.md) `ω² = gk` 에서:
```
위상속도  C   = gT/2π ≈ 1.56 T   (m/s)
군속도    C_g = C/2   ≈ 0.78 T   (m/s)   ← 에너지가 실제로 이동하는 속도
```

**긴 파도가 더 빠르다.**
```
15초 파도 → C_g = 11.7 m/s = 42 km/h ≈ 1,010 km/일
 6초 파도 → C_g =  4.7 m/s = 17 km/h ≈   400 km/일
```

폭풍은 온갖 주기를 뒤섞어 만들지만, 수천 km를 이동하며 **스스로 정렬된다**([분산 정렬](terms/dispersive-sorting.md)).
긴 것이 먼저 도착하고 짧은 것이 뒤따른다. 짧은 파도는 감쇠도 빨라 도중에 사라진다.
→ **먼 폭풍의 너울은 깨끗하고 규칙적이고 주기가 길다.**

| 주기 | 정체 | 폭풍까지 거리 |
|---|---|---|
| 2 ~ 5 s | 잔물결 / 국지 [풍파](terms/wind-sea-vs-swell.md) | 바로 여기 |
| 5 ~ 8 s | 풍파 (wind sea) | 수십 ~ 수백 km |
| 9 ~ 12 s | 약한 너울 | 수백 ~ 1,500 km |
| 13 ~ 16 s | 너울 (swell) | 1,500 ~ 4,000 km (며칠 이동) |
| 17 ~ 22 s | 장주기 너울 | 5,000 km+ (일주일 이상) |

**해변에 서서 주기를 재면 폭풍이 얼마나 먼지 알 수 있다.**

> **주기는 해안으로 오면서 거의 안 변한다.** 천수·굴절이 파고와 방향과 파장을 바꿔도
> 주기는 보존된다. → **T는 먼 곳에서 오는 입력, H는 국지적으로 변형되는 값.**

**폭풍의 서명 (게임 메커니즘으로 직결)**
```
먼 폭풍   : 주기가 길게 시작 → 점점 짧아짐. 파고는 올랐다 내림. 하늘은 맑음
가까운 폭풍: 주기·파고가 같이 오름. 바람도 셈
```

### G-3. 해안으로 오면서 변형

- **[천수 변형](terms/shoaling.md)(shoaling)**: 수심이 얕아지면 느려지고 짧아지며 **높아진다**
- **굴절(refraction)**: 등수심선에 나란해지도록 휨 → **곶에 에너지 집중, 만에 분산**
- **★ [수심 제한 쇄파](terms/depth-limited-breaking.md)**: `γ = H_b/h_b ≈ 0.78`
  → **쇄파대 안에서는 파고를 심해 파고가 아니라 그 지점의 수심이 정한다.**
  ```
  H ≈ 0.78 × h        // 게임에서는 이 한 줄
  ```
  먼바다 3m 파도도 수심 50cm 지점에서는 약 40cm. **넓고 얕은 세립사 해변이 국소적으로 안전한 이유.**

**쇄파 유형 — [Iribarren](terms/iribarren-number.md) 수** `ξ = tanβ / √(H/L₀)`

| ξ | 유형 | 모습 | 해변 |
|---|---|---|---|
| < 0.5 | spilling | 거품 내며 서서히 무너짐 | 완만·세립사 |
| 0.5 ~ 3.3 | **plunging** | 말려서 통째로 꽂힘. **가장 격렬** | 중간 |
| > 3.3 | surging | 안 부서지고 그대로 밀고 올라옴 | 급경사·조립사 |

→ **우리 선택(중~조립사)은 plunging~surging 영역.** 해변면에서 직접 부서지는 격렬한 쪽.

### G-4. ★ 처오름 (runup) — 모래성 안전선

Hunt 공식:
```
수직 처오름   R = tanβ · √(H₀ · L₀)
수평 도달거리 X = R / tanβ = √(H₀ · L₀)      ← 경사가 상쇄된다

L₀ = gT²/2π ≈ 1.56 T²
∴  X ≈ 1.25 · √H₀ · T
```

**파고는 제곱근으로, 주기는 그대로 들어간다. 주기가 훨씬 세게 작용한다.**

| 심해 파고 | 주기 | 수평 도달거리 |
|---|---|---|
| 1 m | 6 s (풍파) | **7.5 m** |
| 1 m | 14 s (너울) | **17.5 m** |
| 2 m | 6 s | 10.6 m |

**2m 풍파보다 1m 너울이 더 멀리 온다.** 겉보기엔 잔잔한데 물이 훨씬 위까지 올라옴
→ 안전하다고 생각한 위치의 모래성을 먹는다. **게임 메커니즘으로 그대로 쓸 것.**

> Hunt 공식은 plunging/surging에 맞고 dissipative에서는 과대평가한다.
> 정확도가 필요하면 **Stockdon et al. (2006)** 의 경험식을 쓸 것.

**처오름 상승 ([wave setup](terms/wave-setup.md))**: 부서진 파도가 물을 밀어붙여 평균 수위 자체를 올린다.
```
η̄ ≈ 0.15 ~ 0.2 × H_b
```
**폭풍 + 만조 + 큰 너울**이 겹치면 전부 더해진다.

### G-5. 모래를 실제로 움직이는 것

```
τ = ½ ρ f_w u²
Shields:  θ = τ / ((ρs − ρ) g d)  >  θ_cr ≈ 0.05  이면 움직임
운반량 ∝ u³
```
**속도의 세제곱.** 유속 1.5배 → 운반량 3.4배.
게임 감각으로는 **임계점을 넘는 느낌**이 나야 맞다.

### G-5b. ★★ 폭풍이 쓸어간 모래는 어떻게 돌아오나

**쓸려가는 건 직관적인데 돌아오는 게 이상하다.** 물은 왔다 갔다 할 뿐인데
왜 모래가 한 방향으로 순 이동을 하는가.

#### 답: 파랑 비대칭 — 물은 제자리인데 모래만 간다
얕은 물에서 파도는 사인파가 아니다. 비선형이 되며 **마루는 좁고 높고 골은 넓고 얕아진다.**
```
    ╱╲            ╱╲          마루 밑: 빠르게 잠깐, 육지 방향
   ╱  ╲          ╱  ╲
──╱────╲────────╱────╲──
        ╲______╱                골 밑: 느리게 오래, 바다 방향
```
**물의 순 이동은 0이다**(질량 보존). 그런데 **운반량은 `u³`** 이라:
```
육지 방향:  u=1.0, 지속 1  →  1.0³ × 1 = 1.00
바다 방향:  u=0.5, 지속 2  →  0.5³ × 2 = 0.25

물의 순 이동   1.0×1 − 0.5×2 = 0       ← 제자리
모래의 순 이동  1.00 − 0.25   = +0.75   ← 육지 방향
```
**세제곱이라 빠른 쪽이 압도적으로 이긴다.** 이를 **속도 왜도(velocity skewness)** 라 하고,
이게 회복의 주 동력이다.
> 부서지기 직전엔 파형이 **톱니**가 되어(앞면 가파름) 가속도도 육지 방향으로 작용한다
> (**가속도 왜도**). 이차적이지만 실측된다.

#### 그럼 폭풍 때는 왜 반대인가 — undertow(저층 이안류)
파랑 비대칭이 사라지는 게 아니라 **더 강한 반대 힘이 생긴다.**
```
────→ ────→ ────→     표면: 육지 방향 (쇄파가 밀어줌)
~~~~~~~~~~~~~~~~~~
←──── ←──── ←────     바닥: 바다 방향 (되돌아가는 흐름)
▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓      ← 모래는 여기 있다
```
**모래는 바닥에 있어 바다 방향 흐름을 정통으로 맞는다.** 게다가 진동이 아니라
**한 방향으로 계속 흐르는 정상류**라 훨씬 세다. 큰 파도가 모래를 오래 띄워놓는 것도 겹친다.

| | 쇄파 강도 | undertow | 승자 | 결과 |
|---|---|---|---|---|
| **폭풍** | 강함 | **강함** | undertow | **침식.** 앞바다로 → [사주](terms/offshore-bar.md) 형성 |
| **잔잔** | 약함 | 약함 | **파랑 비대칭** | **회복.** 사주가 육지로 기어 올라와 해변에 붙음 |

여기에 [침투 효과](#f-해변-지하수면--swash-침투유출)(uprush가 스며들어 backwash 약화)가
해빈면에서 한 번 더 육지 방향으로 밀어준다.

#### [Dean 수](terms/dean-number.md)로 정리하면 = 계절 순환
```
Ω = H / (w_s·T)

Ω 작음 (작은 파고, 긴 주기, 굵은 모래)  →  육지 방향  →  퇴적
Ω 큼   (큰 파고, 짧은 주기, 고운 모래)  →  바다 방향  →  침식

여름 → 긴 너울, 작은 파고 → Ω 작음 → 회복.  넓고 범이 있는 "여름 해빈"
겨울 → 폭풍, 큰 파고      → Ω 큼   → 침식.  좁고 앞바다에 사주가 있는 "겨울 해빈"
```

#### ⚠ 시간이 비대칭이다
```
침식:  폭풍 한 번 — 수 시간 ~ 며칠
회복:  수 주 ~ 수 개월
```
**잃는 건 순식간, 되찾는 건 아주 오래.** 침식은 폭풍의 격렬한 에너지를 쓰고,
회복은 작은 파도의 **미약하지만 꾸준한 편향**에 의존한다. 일종의 래칫.
**게임적으로 좋은 성질 — 한 번의 재난이 오래 남는다.**

#### 바람과 사구 = 더 긴 주기의 저수지
```
평상시 → 바람이 마른 해변 모래를 사구로 옮김      (저축)
폭풍시 → 파도가 사구를 깎아 해변·앞바다로 되돌림   (인출)
```
사구를 없애면(개발) 해변이 폭풍에 훨씬 취약해지는 이유.

#### 안 돌아오기도 한다 — 한계수심(depth of closure)
보통 수심 5~10m. **그보다 깊이 나간 모래는 안 돌아온다**(파도가 바닥까지 못 미침).
폭풍이 회복할 틈 없이 연달아 오면 **순 손실**이 쌓이고, 그게 장기 해안 침식이다.

#### ⚠ 우리 시뮬에서 저절로 나올까 — 아마 아니다
경계 조건에 순수 사인파를 넣으면 비대칭이 안 생긴다. 가상 파이프가 얕은 물 비선형성을
어느 정도 만들지만 **실제 파랑 왜도를 재현할지는 검증이 필요하다.**

| 선택지 | 평가 |
|---|---|
| ① `u³`를 쓰고 기대한다 | 비대칭이 조금이라도 생기면 증폭됨. 프로토타입에서 확인할 가치 |
| ② 경계 조건을 비대칭 파형으로 | 물리적으로도 옳다(천수 변형 결과를 미리 넣는 것) |
| **③ ★ 명시적 편향 항** | **가장 안전. 회복은 게임 리듬을 만드는 요소라 확실히 통제되어야 한다** |

```csharp
// 파랑 왜도를 파라미터화 — 파도가 작을수록 육지 방향 편향이 강해진다
float onshoreBias = skewnessCoef * (1f - saturate(Hs / stormThreshold));
```
**창발에 맡겼다가 안 나오면 폭풍 이벤트가 그냥 영구 파괴가 된다.**

| 문헌 | |
|---|---|
| **Wright & Short (1984), Marine Geology 56** | 해빈 상태 모델 (G-7b에도) |
| **Hoefel & Elgar (2003), "Wave-induced sediment transport and sandbar migration", Science 299** | **가속도 왜도가 사주를 육지로 민다** |
| Gallagher, Elgar, Guza (1998), "Observations of sand bar evolution on a natural beach", JGR | undertow에 의한 바다 방향 이동 |
| Dean (1991), J. Coastal Research | 평형 프로파일, Dean 수 |
| Roelvink et al. (2009), "Modelling storm impacts on beaches, dunes and barrier islands", Coastal Engineering | **XBeach** — 폭풍 침식 모델 |

### G-6. 게임 구현 — 입력 3개, 공식 4줄

층 1·2를 시뮬레이션할 필요 없다.

```csharp
// ── 입력: "날씨" 파라미터 3개 ──────────────────────
float H0;      // 심해 파고 (m)
float T;       // 주기 (s)   ← 너울/풍파를 가르는 값. 먼 폭풍의 서사
float dir;     // 파향

// ── 파생 ─────────────────────────────────────────
float L0          = 1.56f * T * T;
float swashReach  = sqrt(H0 * L0);          // ★ 수평 도달거리 = 모래성 안전선 (UI에 선으로)
float runup       = tanBeta * swashReach;
float setup       = 0.18f * breakerHeight;
float seaLevelEff = seaLevel + tide + setup;

// ── 하이트필드 경계조건(D절)에 주입 ───────────────
float surface = seaLevelEff + 0.5f * H0 * sin(TWO_PI * time / T);
if (isOceanBoundary) d = max(0, surface - b);

// ── 쇄파대 안에서는 수심이 파고를 정한다 ──────────
waveHeight = min(shoaledHeight, 0.78f * depth);

// ── 침식 ────────────────────────────────────────
erosionRate ∝ pow(length(v), 3);
```

`swashReach` 하나가 **"물가에서 몇 미터 위에 지어야 안전한가"** 를 직접 알려준다.

### G-6b. ★ 파도의 불규칙성 — 랜덤을 만들 필요가 없다

실제 바다는 파도 하나가 아니라 **주파수가 다른 사인파 수십 개의 중첩**이다.
```
η(t) = Σ aᵢ·cos(ωᵢt + φᵢ)      aᵢ는 스펙트럼에서, φᵢ만 랜덤
```

**① 파고가 Rayleigh 분포를 따른다** — 자동으로
```
P(H > h) = exp(−2·(h/H_s)²)
```
| | |
|---|---|
| 평균 파고 | **0.63 × H_s** |
| 상위 1/10 평균 | 1.27 × H_s |
| H_s 초과 비율 | **13.5%** |
| 1.5·H_s 초과 | 1.1% |
| 2·H_s 초과 | 0.034% (**약 3000파도에 1번**) |
| N파도 중 최댓값 | ≈ H_s·√(ln N / 2) → 1000파도면 1.86 H_s |

**[유의파고](terms/significant-wave-height.md) 1m여도 가끔 2m가 온다.** 주기 8초면 3000파도 ≈ 7시간.
→ "가끔 세게 온다"는 **이벤트를 짤 필요가 없다.**

**② [파군](terms/wave-group.md)(set)** — 주파수가 살짝 다른 둘이 겹치면 맥놀이
```
cos(ω₁t)+cos(ω₂t) = 2·cos((ω₁−ω₂)t/2)·cos((ω₁+ω₂)t/2)
                        ↑ 느린 포락선 = 파군      ↑ 개별 파도
```
**세트가 뚜렷한 정도 = 스펙트럼 폭.** JONSWAP의 첨두 강조 계수 `γ`:
```
γ = 1     Pierson-Moskowitz. 넓음. 완전발달 풍파 → 어수선
γ = 3.3   표준
γ = 7+    매우 좁음. 먼 너울 → 세트가 극적
```
"너울은 규칙적, 풍파는 어지럽다"가 **γ 하나로 표현된다.**

#### ★ 왜 해변 모양이 그대로인데 도달 위치가 크게 달라지나
**파고 변동 때문이 아니다.** `X ∝ √H` 라서 파고 2배여도 도달거리는 1.41배뿐 —
제곱근이 변동을 오히려 눌러준다.

**진짜 이유: 파도가 올라타는 기준 수위 자체가 계속 움직인다.**
```
도달 위치 = [ 기준 수위 ] + [ 개별 파도의 처오름 ]
              ↑ 크고 느리게 변동    ↑ √H 라 변동이 눌림
```

| 기준 수위를 흔드는 것 | 내용 |
|---|---|
| **① wave setup** | `η̄ ≈ 0.18·H_b`. **세트일 때 파고가 크니 setup도 커짐** → 바닥이 통째로 상승 |
| **② 장주기파 (IG)** | 파군이 만드는 20~200초 파동. 물가 수위를 **천천히 크게** 올렸다 내림 |
| **③ swash 중첩** | 앞 파도 backwash와 정면 충돌하면 죽고, 이미 빠졌으면 멀리 감 |

**①②가 같은 타이밍에 겹친다.** 큰 세트가 올 때 IG 수위도 이미 올라가 있어서
큰 파도가 높아진 수면에서 출발 → 도달거리가 곱절로 늘어난다.

> ③은 **우리 하이트필드 시뮬이 이미 처리한다.** 가상 파이프에 관성이 있어
> backwash가 `d`와 `f`에 남아 있고 들어오는 물과 자연스럽게 충돌한다. 만들 게 없다.

#### 구현 — 랜덤은 초기 위상 N개뿐
```csharp
// ── 초기화 (한 번) ─────────────────────────
const int N = 32;                    // 게임엔 20~50이면 충분
for (int i = 0; i < N; i++)
{
    // ⚠ 대역 안에서 흔든다 (아래 함정)
    f[i]     = fMin + (fMax - fMin) * (i + Random(0f, 1f)) / N;
    a[i]     = sqrt(2f * JonswapSpectrum(f[i], Hs, Tp, gamma) * df);
    phase[i] = Random(0f, TWO_PI);   // ★ 랜덤은 여기 딱 한 번
}

// ── 매 프레임: 경계 셀 수면 ────────────────
float surface = seaLevelEff;
for (int i = 0; i < N; i++)
    surface += a[i] * sin(TWO_PI * f[i] * time + phase[i]);

if (isOceanBoundary) d = max(0f, surface - b);
```

자동으로 나오는 것: Rayleigh 분포 / 파군 / setup / swash 중첩.
> ⚠ (2026-10-29 정정) **장주기파는 저절로 안 나온다** — 선형 합은 파군만 만들고, 파군에 묶인 장주기파와 쇄파점에서 풀려나는 장주기파는 비선형 · 쇄파 과정이라 따로 넣어야 한다. → D-M3-7.

> **⚠ 함정 — 반복 주기.** 주파수를 정확히 등간격으로 잡으면 전체 패턴이
> `N/(fMax−fMin)` 주기로 **정확히 반복된다.**
> `fMin=0.05, fMax=0.25, N=32` → **160초마다 똑같은 파도.** 플레이어가 눈치챈다.
> → 각 대역 안에서 주파수를 **흔들면([jitter](terms/jitter.md))** 반복 주기가 사실상 무한. 표준 트릭.

#### 날씨 파라미터 4개
| 파라미터 | 의미 | 게임에서 |
|---|---|---|
| `Hs` 유의파고 | 전체 세기 | 위험도 |
| `Tp` 첨두 주기 | **폭풍까지의 거리** | 처오름 거리에 선형 |
| **`gamma` 스펙트럼 폭** | **너울 ↔ 풍파** | **세트가 뚜렷한가** |
| `dir` 파향 | 방향 | 굴절, 사면 이동 |

**`gamma`가 수확.** 같은 `Hs`, `Tp`라도:
```
γ 높음 → 잔잔하다 확 몰려옴 → 리듬을 읽을 수 있음 (긴장/이완)
γ 낮음 → 계속 어수선함      → 읽을 수 없음, 지속적 압박
```
**같은 위험도인데 체감이 완전히 다르다.** 스테이지 성격을 가르는 손잡이.

### G-6c. ⚠ γ는 지역 상수가 아니다 — 이봉 스펙트럼으로 갈 것

**γ의 정체**: JONSWAP은 **북해에서 자라고 있는 풍파**를 맞춘 스펙트럼이고,
γ는 "이 풍파가 얼마나 덜 자랐나"를 나타낸다.
```
γ 5~7  아직 자라는 중. 에너지가 한 주파수에 몰림
γ 3.3  북해 평균
γ 1    완전발달(Pierson-Moskowitz). 다 자라서 퍼짐
```
→ **"지역"이 아니라 "바람이 분 시간과 거리"의 함수.**

**더 큰 문제: 너울은 JONSWAP으로 표현이 안 된다.**
```
풍파:  ╱▔╲___          γ로 봉우리 조절 가능
너울:    ▏             γ를 10, 50으로 올려도 이만큼 못 좁힘
      ___▏▏___
```
수천 km 분산 정렬된 너울은 주파수 폭이 몇 % 수준. **애초에 다른 종류의 스펙트럼.**

#### 지역차를 만드는 것 = 풍파와 너울의 비율

| 지역 | 특징 | 너울 비율 | 체감 |
|---|---|---|---|
| **태평양 섬** (하와이) | 사방 수천 km 외양. **대륙붕이 없어 감쇠 없이 도달** | **90%+** | 세트가 극적 |
| 외양 노출 (캘리포니아·호주·포르투갈) | 외양 + 오후 국지 바람 | 60~80% | 세트 있되 섞임 |
| **갇힌 바다** (북해·지중해·발트해) | fetch 짧아 **긴 너울이 아예 안 생김** | **10% 이하** | 계속 어수선 |
| **동해** | 반쯤 갇힘. fetch 수백 km | 20~40% | 보통. 가끔 오는 너울이 예외적 |
| 서해 | fetch 매우 짧고 얕음 | ~0 | **조석이 파도보다 지배적** |
| 제주·남해 | 태풍 너울에 노출 | 40~60% | 계절 편차 큼 |
| 카리브·걸프 | 막혀 있음 | 낮음 | 평소 잔잔 |

> 동해안 **"너울성 파도" 경보**가 따로 있는 이유: 평소 풍파 지역이라 너울이 드물고,
> 그래서 왔을 때 못 읽는다. "겉보기엔 잔잔한데 물이 훨씬 위까지 올라옴"이 실제 사고로 이어짐.

**지역차의 원인 3가지**: ① [취송거리](terms/fetch.md)(갇힌 바다는 긴 주기 불가)
② 외양 노출도(먼 폭풍 너울이 올 열린 방향) ③ **대륙붕 폭**(넓고 얕으면 걸러짐).
하와이가 하와이인 건 ③ 때문 — 대륙붕이 없다.

#### ★ 권장: 이봉(bimodal) 스펙트럼
실제 해양 모델(WAVEWATCH III 등)과 공학 실무의 방식.

**스펙트럼이란**: 어느 주파수에 에너지가 얼마나 있는가. 오디오 스펙트럼 애널라이저와 같은 개념.
가로축 주파수, 세로축 에너지 밀도, **면적이 총 에너지**. `f = 1/T` 이므로
**긴 주기 = 낮은 주파수 = 왼쪽.**

```
   S(f)
    │       ▏
    │      ╱▏╲          ╱▔╲
    │     ╱ ▏ ╲        ╱    ╲
    │    ╱  ▏  ╲      ╱      ╲___
    └───┴─────────┴──┴────────────→ f (Hz)
         너울            풍파
       0.067 Hz        0.17 Hz
       (T = 15초)      (T = 6초)
       좁고 뾰족        넓고 완만
```

**왜 봉우리가 둘인가 — 출처가 다른 파도라서.**
너울은 3일 전 5000km 밖 폭풍이 보낸 것, 풍파는 지금 여기 부는 바람이 만드는 것.
**서로 아무 관계 없이 같은 자리에 동시에 도착해 겹쳐 있을 뿐.**
(실제 바다는 삼봉·사봉도 흔하다. 게임엔 둘이면 충분)

**★ 왜 중요한가 — 처오름이 주기에 선형이라서** (`X ≈ 1.25·√H·T`)
```
너울 성분의 파도 (T=15s) → 훨씬 멀리 처오름
풍파 성분의 파도 (T=6s)  → 짧게 그침
```
**같은 물가에서 어떤 파도는 두 배 멀리 온다.**
단봉이면 모든 파도의 주기가 고만고만해서 도달거리도 고만고만 — 밋밋해진다.

**구현 — S(f) 함수만 갈아끼우면 된다. 합성 코드는 그대로.**
```csharp
float Spectrum(float f)
{
    float wind  = Jonswap(f, TpWind,  gamma: 3.3f);
    float swell = Jonswap(f, TpSwell, gamma: 20f);   // 아주 좁게
    return (1f - swellFraction) * wind + swellFraction * swell;
}
// a[i] = sqrt(2f * Spectrum(f[i]) * df);   ← 이 줄은 안 바뀜
```

**유의파고는 제곱합으로 더해진다** (에너지가 더해지므로)
```
Hs_total = √(Hs_풍파² + Hs_너울²)      너울 1m + 풍파 1m = 1.41m (2m 아님)

swellFraction 은 에너지 비율:  Hs_너울 = Hs_total · √swellFraction
  0.9 → 너울 0.95·Hs, 풍파 0.32·Hs   (하와이)
  0.3 → 너울 0.55·Hs, 풍파 0.84·Hs   (동해)
```

**γ는 3.3 고정하고 손대지 말 것.** 지역 파라미터는 둘만:
```csharp
float swellFraction;   // 0~1. 하와이 0.9 / 북해 0.05 / 동해 0.3
float swellTp;         // 너울 주기(s). 하와이 16 / 동해 11
```
**파라미터 2개로 지역 성격이 다 나오고, 물리적으로도 정확하다.**

> **실제로 보는 법**: 서핑 예보 사이트(Surfline, Windy)가 보여주는 게 정확히 이것.
> `Primary swell 15s SW 1.2m / Secondary 9s NW 0.5m / Wind swell 5s N 0.4m`
> — 봉우리를 하나씩 따로 표시한 것. 하와이와 동해를 나란히 보면 감이 잡힌다.

**덤 — 방향 분산**: 너울은 한 방향(10~20°) → 파도가 나란한 선으로 깨끗하게 들어옴.
풍파는 사방(30~60°) → 어지럽게 교차. 같은 `swellFraction`으로 함께 구동하면
"깨끗한 파도 ↔ 지저분한 파도"가 시각적으로 갈린다.

### G-7. 파랑 스펙트럼 문헌 (γ의 계보)

**읽는 순서**
```
1. Horvath 2015        ← 그래픽스 관점. 바로 구현에 연결됨. 1번만 읽어도 구현 가능
2. Holthuijsen 2007    ← 필요한 장만. 스펙트럼 / 통계 / 천해 변형
3. Hasselmann 1973     ← γ의 원전. 공식 확인용
4. Longuet-Higgins 1952 + 1962   ← Rayleigh 분포 + surf beat
5. Ochi & Hubble 1976  ← 이봉으로 갈 때
```

#### ★ 우선순위 둘
**Horvath (2015), "Empirical Directional Wave Spectra for Computer Graphics", DigiPro 2015**
Pixar. **해양학의 실제 스펙트럼(PM, JONSWAP, TMA, 방향 분산)을 CG에서 제대로 쓰는 법.**
기존 CG 물이 Tessendorf의 단순화 스펙트럼을 관성적으로 쓰는 걸 지적하고 대안을 준다.
**해양학과 그래픽스 사이의 다리 역할을 하는 거의 유일한 논문.**

**Holthuijsen (2007), *Waves in Oceanic and Coastal Waters*, Cambridge Univ. Press**
논문이 아니라 교재. **이 분야의 현대 표준**이고 읽기 쉽다.
G절에서 다룬 내용의 90%가 여기 있다.

#### 원전 — Hasselmann et al. (1973)
**"Measurements of wind-wave growth and swell decay during the Joint North Sea Wave Project (JONSWAP)"**
Deutsche Hydrographische Zeitschrift, Ergänzungsheft Reihe A(8), Nr. 12

1968~69 북해 질트섬 앞바다 공동 관측(저자 16명).
**발견**: 취송거리 제한 스펙트럼은 완전발달보다 봉우리가 훨씬 뾰족하다 → 보정 인자 γ.

```
S(f) = (α g²/(2π)⁴) · f⁻⁵ · exp[−(5/4)(fp/f)⁴] · γ^r
       └───────── Pierson-Moskowitz 부분 ─────────┘  └보정┘

r = exp[ −(f − fp)² / (2σ²fp²) ]
σ = 0.07 (f ≤ fp),  0.09 (f > fp)
γ = 3.3 (평균), 실측 범위 1~7
```
**γ=1이면 정확히 Pierson-Moskowitz로 돌아간다.** γ가 "얼마나 덜 자랐나"의 척도인 이유.

> **구현 팁 — α는 무시할 것.** 취송거리 함수라 성가시다.
> 모양만 계산하고 목표 `Hs`에 맞춰 정규화하는 게 훨씬 편하다:
> ```csharp
> // α=1로 모양만 계산 → m0 = ∫S(f)df 수치적분 → 스케일
> float scale = (Hs/4f)*(Hs/4f) / m0;    // Hs = 4√m0
> ```

#### 앞뒤 맥락
| 논문 | 내용 |
|---|---|
| **Phillips (1958), "The equilibrium range in the spectrum of wind-generated waves", JFM 4** | JONSWAP 식의 **`f⁻⁵` 꼬리**의 출처. 평형 영역 이론 |
| **Pierson & Moskowitz (1964), "A proposed spectral form for fully developed wind seas...", JGR 69** | **γ=1 기준선.** 북대서양 기상관측선 데이터 |
| Kitaigorodskii (1962) | 위 둘의 바탕이 된 차원해석/상사이론 |
| Donelan, Hamilton, Hui (1985), "Directional spectra of wind-generated waves", Phil. Trans. R. Soc. A 315 | 꼬리가 `f⁻⁵`가 아니라 **`f⁻⁴`** 라는 반론 + 방향 분산 |

> 꼬리 지수 논쟁(f⁻⁵ vs f⁻⁴)은 실제로 미결. **게임에서는 차이가 안 보이니 JONSWAP 그대로.**

#### G절의 나머지 내용들의 출처
| 우리가 쓴 것 | 출처 |
|---|---|
| **파고 Rayleigh 분포** (13.5%, 2Hs 확률 등) | **Longuet-Higgins (1952), "On the statistical distribution of the heights of sea waves", J. Marine Research 11** |
| **wave setup** | **Longuet-Higgins & Stewart (1964), "Radiation stresses in water waves", Deep-Sea Research 11** — 복사응력의 원전 |
| **장주기파 / surf beat** | **Longuet-Higgins & Stewart (1962), "Radiation stress and mass transport in gravity waves, with application to 'surf beats'", JFM 13** ← **"왜 도달거리가 크게 달라지나"의 이론적 근거** |
| surf beat 최초 관측 | Munk (1949), "Surf beats", Trans. AGU 30 / Tucker (1950), Proc. R. Soc. A |
| 주기-진폭 결합분포 | Longuet-Higgins (1975), JGR 80 |

**Longuet-Higgins가 계속 나온다.** 이 분야를 사실상 혼자 세운 사람.

#### 이봉 스펙트럼 (`swellFraction` 방식의 근거)
| 논문 | 내용 |
|---|---|
| **Ochi & Hubble (1976), "Six-parameter wave spectra", ICCE** | **이봉 스펙트럼의 고전.** 풍파 + 너울 두 봉우리 |
| Torsethaugen & Haver (2004), "Simplified double peak spectral model for ocean waves", ISOPE | 노르웨이 해역 기반. 해양공학 표준 |
| Guedes Soares (1984), "Representation of double-peaked sea wave spectra", Ocean Engineering 11 | 이봉 표현법 |

#### 얕은 물 / 방향 분산
| 논문 | 내용 |
|---|---|
| Bouws, Günther, Rosenthal, Vincent (1985), "Similarity of the wind wave spectrum in finite depth water", JGR 90 | **TMA 스펙트럼.** JONSWAP의 유한수심 확장. 엄밀히는 해변에 이게 맞으나, 쇄파대 안은 `H=0.78h`로 수심이 지배하므로 **경계조건은 JONSWAP으로 충분** |
| **Mitsuyasu et al. (1975), "Observations of the directional spectrum of ocean waves using a cloverleaf buoy", JPO 5** | **`cos^2s` 방향 분산 함수**의 표준 출처 |

### G-7b. 해안공학 문헌 (그 외)

| 문헌 | 내용 |
|---|---|
| **Stockdon, Holman, Howd, Sallenger (2006), "Empirical parameterization of setup, swash, and runup", Coastal Engineering 53** | **처오름 현대 표준 경험식** |
| Hunt (1959), "Design of seawalls and breakwaters", ASCE J. Waterways & Harbors | 단순 처오름 공식 `R = ξH₀` |
| Battjes (1974), "Surf similarity", ICCE | Iribarren 수 / 쇄파 유형 분류 |
| **Snodgrass, Groves, Hasselmann, Miller, Munk, Powers (1966), "Propagation of ocean swell across the Pacific", Phil. Trans. R. Soc.** | **태평양을 가로지르는 너울 추적.** 분산 정렬의 실증 |
| Munk et al. (1963), "Directional recording of swell from distant storms", Phil. Trans. R. Soc. | 위의 선행 연구 |
| Bailard (1981), "An energetics total load sediment transport model for a plane sloping beach", JGR | 퇴적물 운반 (에너지론) |
| [Shields](terms/shields-parameter.md) (1936) | 이동 한계 |
| **Soulsby (1997), *Dynamics of Marine Sands*** | **실무 핸드북. 구현할 때 제일 유용** |
| **Coastal Engineering Manual (CEM)**, US Army Corps | **무료 공개.** Part II가 파랑역학. 공식 모음집 |
| Goda (2010), *Random Seas and Design of Maritime Structures*, 3rd ed. | 해안공학 실무 표준 |
| Young (1999), *Wind Generated Ocean Waves* | 파랑 생성 전문 |
| Komar, *Beach Processes and Sedimentation* | 표준 교재 |

### G-8. 그래픽스 — 파도 렌더링/시뮬레이션

| 논문 | 내용 |
|---|---|
| Tessendorf, "Simulating Ocean Water" | FFT 스펙트럼. UE5 Water 플러그인의 뿌리 |
| **Yuksel, House, Keyser (2007), "Wave Particles", SIGGRAPH** | 장애물(모래성) 주변 반사/회절을 싸게. **게임에 매우 적합** |
| Thürey, Müller-Fischer, Schirm, Gross (2007), "Real-time Breaking Waves for Shallow Water Simulations", Pacific Graphics | 얕은 물 + 부서지는 파도 |
| Jeschke & Wojtan (2017), "Water Wave Packets", SIGGRAPH | 현대적 파동 표현 |
| Jeschke et al. (2018), "Water Surface Wavelets", SIGGRAPH | 위의 후속 |
| Chentanez & Müller (2010), "Real-time Eulerian water simulation using a restricted tall cell grid", SIGGRAPH | 실시간 3D 물 |
| Canabal et al. (2016), "Dispersion Kernels for Water Wave Simulation", SIGGRAPH Asia | 분산 관계 |

---

## H. 풍성 모래 이동 (aeolian) & 구역별 입도

> 1940년대에 물리가 거의 정리된, 잘 닦인 분야.
> **핵심: 젖은 모래는 안 날린다 → 우리 `W` 필드가 그대로 게이트가 된다.**

### 딱 두 개
**Bagnold (1941), *The Physics of Blown Sand and Desert Dunes*, Methuen**
이 분야의 원전이자 아직도 현역. 1930년대 리비아 사막을 차로 돌던 영국 군인이 쓴 책.
80년이 지나도 모든 논문이 인용한다. 읽기도 좋다.

**Kok, Parteli, Michaels, Karam (2012), "The physics of wind-blown sand and dust", Reports on Progress in Physics 75**
현대 종합 리뷰. Bagnold 이후 밝혀진 것이 다 정리돼 있다.

### H-1. 핵심 개념 4개

**① 임계 마찰속도** `u*t = A·√((ρs−ρ_air)/ρ_air · g · d)`, A ≈ 0.1

| 입도 | u*t | 10m 풍속 |
|---|---|---|
| 0.25 mm | 0.23 m/s | 약 **8 m/s** |
| **0.5 mm (우리 값)** | **0.33 m/s** | 약 **11.5 m/s** |
| 1.0 mm | 0.47 m/s | 약 16 m/s |

**히스테리시스**: 유체 임계(시작) > 충격 임계(유지, 약 80%).
튀는 알갱이가 다른 알갱이를 때려서 **더 약한 바람에서도 계속된다.**
→ 시작은 어렵고 한번 터지면 잘 안 멈춤. 게임 긴장 곡선에 좋다.

**② ★ 모래는 뜨지 않는다. 튄다**

| 모드 | 대상 | 비중 |
|---|---|---|
| **도약 (saltation)** | 모래. 탄도 궤적 | **약 75%** |
| 포행 (creep) | 굵은 알갱이. 충격에 밀려 굴러감 | 약 20~25% |
| 부유 (suspension) | **실트·먼지(<0.07mm)만** | 모래는 해당 없음 |

```
   바람 →
        ↗‾‾‾‾‾╲            급하게(50~60°) 떠서
      ↗         ╲___        완만하게(10~15°) 착지
   ▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓        높이 수 cm, 길이는 그 10~20배
```
**모래는 대부분 지면 5cm 이내. 강풍에도 1m를 잘 안 넘는다.**
→ 영화의 "모래 안개"는 실은 **먼지(실트)**. VFX를 지면에 붙은 얇은 층으로 만들 것.

**③ 이동량 `q ∝ u*³`** — 물의 침식과 똑같은 세제곱 법칙.
(Bagnold 이후 Kawamura 1951, Owen 1964, Lettau 1978, Sørensen 2004이 계수를 다듬음. 지수는 그대로)

**④ 최적 입도 — 또 U자 곡선**
```
 필요 풍속
   │╲                        ╱
   │ ╲ 점착력(실트·점토)   ╱  무게(조립사)
   │      ╲______╱
   └────┴──────┴──────┴──→ 입도
       0.05  0.08~0.1  0.5mm
             └ 가장 잘 날림 ┘
```
**[Hjulström 곡선](glossary.md)과 판박이.** 매질만 물에서 공기로 바뀐 것.

### H-2. ★ 수분 — 우리 `W`와 직결

모세관 다리가 알갱이를 붙잡아 임계 마찰속도를 올린다. **점착력과 같은 물리.**
```
수분 1~2%  → 임계가 눈에 띄게 상승
수분 5% 이상 → 사실상 정지
```
**표면 몇 알갱이 층만 관여한다.** 속은 젖어도 표면만 마르면 날린다.
→ **간헐적**. 표면이 부분부분 마르며 여기저기서 시작됐다 멈췄다 한다.

| 문헌 | 내용 |
|---|---|
| **Hotta, Kubota, Katori, Horikawa (1984), "Sand transport by wind on a wet sand surface", ICCE** | 젖은 표면 임계 마찰속도. 표준 참조 |
| **McKenna Neuman & Nickling (1989)**, Canadian J. Soil Science | 모세관수의 비산 억제 이론 + 풍동실험 |
| Belly (1964), "Sand movement by wind", US Army CERC | 고전 |
| Namikas & Sherman (1995) | 리뷰 |
| **Wiggs, Baird, Atherton (2004)** / **Darke & McKenna Neuman (2008)** | **F절에 이미 있는 것들** |

> **조사가 한 바퀴 돌아 만난 지점.** F절(지하수면)·E절(증발)에서 나온 해변 수분 연구자들이
> 사실 **바람에 모래가 날리는 걸 연구하던 사람들**이었다. 젖은 모래는 안 날리니까.

### H-3. 해변 특유 — 취송거리(fetch) 효과

사막과 다르다. **해변은 공급이 제한된 환경.**
```
   바다 →→→ 바람 →→→ 육지
   젖은 하부 해변      마른 상부 해변
   (공급 없음)        (여기부터 이동량이 쌓임)
```
- **직각으로 부는 바람** → 마른 구간을 짧게 지남 → 이동 적음
- **비스듬히 부는 바람** → 마른 구간을 길게 지남 → **이동 많음**

**바람 방향이 세기만큼 중요하다.**

| 문헌 | 내용 |
|---|---|
| **Bauer & Davidson-Arnott (2003), "A general framework for modeling sediment supply to coastal dunes including wind angle, beach geometry and fetch effects", Geomorphology** | **해변 fetch 효과의 표준 프레임워크** |
| **Sherman, Jackson, Namikas, Wang (1998), "Wind-blown sand on beaches: an evaluation of models", Geomorphology** | 사막용 공식을 해변에 쓰면 **과대예측**한다는 실측 검증 |
| Nickling & Davidson-Arnott (1990) | 해변 풍성작용 리뷰 |

### H-4. 리플과 사구
**풍성 리플** — 파장 5~15cm. 튀는 알갱이의 충격으로 생김.
→ **마른 곳에만 생긴다.** "여기가 말랐다"를 물리적으로 옳으면서 즉시 읽히게 보여주는 신호.

| 문헌 | 내용 |
|---|---|
| Bagnold (1941) | 최초 설명 |
| **Anderson (1987), "A theoretical model for aeolian impact ripples", Sedimentology** | 현대 이론 |
| Pye & Tsoar (2009), *Aeolian Sand and Sand Dunes* | 사구 현대 표준서 |
| Durán, Claudin, Andreotti (2011), Aeolian Research | 이론 리뷰 |

### H-5. 그래픽스
| 논문 | 내용 |
|---|---|
| **Paris, Peytavie, Guérin, Argudo, Galin (2019), "Desertscape Simulation", CGF (Pacific Graphics)** | **현대 GPU 사구 시뮬. 그래픽스 최신 표준** |
| Onoue & Nishita (2000/2003), "dunes with wind-ripples" / "Virtual sandbox" | 하이트필드 + 바람. 초기 연구 |
| Beneš & Roa (2004), "Simulating desert scenery", WSCG | |

### H-6. ★ 구역별 입도 (cross-shore sorting)

```
   후빈/사구      상부 해빈      해빈면        스텝        쇄파대 → 외해
  ┌──────────┬───────────┬───────────┬─────────┬──────────────┐
  │ 바람만    │ 최고조위   │ swash    │ 쇄파점   │ 에너지 감소   │
  │ 도달      │ swash 상단 │ 주 영역   │ 최강난류 │              │
  ├──────────┼───────────┼───────────┼─────────┼──────────────┤
  │ 가장 고움 │ 다소 굵음  │ 중간      │ 가장 굵음│ 외해로 곱아짐 │
  │ 잘 분급   │ (침투효과) │ (변동 큼) │ (lag)   │              │
  └──────────┴───────────┴───────────┴─────────┴──────────────┘
```

**확실한 것 셋**
1. **스텝이 가장 굵다** — 해빈면 아래끝, 파도가 꽂히는 지점. 조개껍질·자갈 lag 층.
   걸어 들어가다 갑자기 자갈 밟히는 그 지점
2. **후빈/사구가 가장 곱고 잘 분급됨** — **바람이 고른 것만 골라 올려서** (파도가 아니다)
3. **외해로 갈수록 곱아짐** — 수심이 깊어지며 에너지 감소

> ⚠ 해빈면 자체(2~4구역)는 해변·계절·파랑조건마다 크게 다르다. 일반화하기 어렵다.

**분급을 만드는 메커니즘 4가지**
| | 내용 |
|---|---|
| ① 선택적 이동 | 작은 것이 먼저 움직임 → 큰 것이 남음 (lag) |
| ② 선택적 퇴적 | 유속이 떨어지면 **침강속도가 큰 것부터** 가라앉음 |
| ③ **침투 효과** | uprush가 굵은 걸 올려놓고 → 물이 스며 backwash 약화 → 못 데려옴 → **상부에 굵은 것이 남음** (F절 메커니즘 ①이 입도 분급도 만든다) |
| ④ **바람의 선별(winnowing)** | 바람이 고운 것만 올림 → 후빈이 곱고, 남은 자리는 굵어짐 |

**③과 ④는 정반대 방향이지만 작용 구역이 다르다.** ③은 swash가 닿는 곳, ④는 그 위.

**입도 ↔ 경사** — Bascom (1951), "The relationship between sand size and beach face slope", Trans. AGU 32
```
굵을수록 → 투수성↑ → 침투 많음 → backwash 약함 → 퇴적 → 가파름
고울수록 → 투수성↓ → 침투 없음 → backwash 강함 → 침식 → 완만
```
→ **입도가 구역마다 다르면 경사도 구역마다 다르다.** 스텝 근처가 가파르고 위로 갈수록
완만해지는 실제 해변 단면이 여기서 나온다. (Masselink & Li 2001 — F절에 이미 있음)

| 문헌 | 내용 |
|---|---|
| **Bascom (1951)**, Trans. AGU 32 | **입도 ↔ 경사의 고전** |
| **Folk & Ward (1957), "Brazos River bar...", J. Sed. Petrology 27** | **입도 분포 통계의 표준** — 평균·분급도·왜도·첨도를 φ 단위로 |
| McLaren & Bowles (1985), J. Sed. Petrology | 이동이 분포를 어떻게 바꾸는가 |
| Short (1999), *Handbook of Beach and Shoreface Morphodynamics* | 종합 |

### H-7. 구현 — D절 기계를 거의 그대로 재사용

**수력 침식과 구조가 똑같다.**
```
        물 (D절)                        바람 (새로)
  ─────────────────────────────────────────────────
  속도장 v (가상 파이프)          →   바람 벡터 (그냥 입력)
  운반능력 C = Kc·sinα·|v|        →   q ∝ (u* − u*t(W))³
  깎음/쌓음 b ±= amount           →   동일
  이류 s(x − v·dt)                →   동일 (바람 방향으로)
  열침식 (안식각)                  →   동일 (사구 미끄럼면이 공짜)
```

```csharp
// 임계는 W가 게이트
float uStarT = uStarT_dry(d) * (1f + moistureGain * W);

if (uStar > uStarT)
{
    float q = Kwind * pow(uStar - uStarT, 3f);
    b    -= q * dt;      // 풍상측에서 깎고
    sAir += q * dt;      // 공중에 실어 → 이류·퇴적은 수력 침식 패스와 동일
}
```
**새 시스템이 아니라 D절 패스에 채널 하나 추가하는 수준.**

**구역별 입도 — 세 가지 길**

| | 방식 | 평가 |
|---|---|---|
| (a) 정적 프로파일 | 거리에 따른 입도 곡선 | 공짜, 통제 가능. **시뮬과 따로 놈** |
| (b) 동적 분급 | 입도 클래스 여러 개를 각각 운반 | 정확. **채널·계산 3배** |
| **(c) ★ 권장** | **단일 입도 필드 `d[x][z]` + winnowing 편향** | **세 줄로 대부분의 이득** |

```csharp
float d[x][z];      // 국소 입도. 하이트필드 채널 하나

// 지형이 옮겨지면 입도도 같이 이류 (기존 s 이류 코드에 채널 하나 얹기)

// ★ 바람은 고운 것만 가져간다
if (windErosion > 0) d += winnowRate * windErosion;   // 남은 것이 굵어짐
if (windDeposit > 0) d -= winnowRate * windDeposit;   // 쌓인 것은 곱음
```
이것만으로 실제 패턴이 재현된다: 마른 상부에서 고운 것이 날아가 그 자리가 굵어지고(lag),
날아간 것이 더 위에 쌓여 후빈이 곱아진다.

### H-8. ★ 아밀링(armoring) — 공짜로 나오는 자기 제한
```
바람이 붐 → 고운 것이 날아감 → 표면이 굵어짐
         → u*t ∝ √d 상승 → 같은 바람으로는 더 이상 안 날림 → 스스로 멈춤
```
**자기 제한 되먹임.** 실제 현상(surface armoring / lag deposit)이고,
`d`가 필드이기만 하면 별도 코드 없이 나온다.
게임적으로도 좋다 — 바람이 계속 불어도 무한정 깎이지 않고 **자연스럽게 소강**되며,
파도가 한번 훑고 지나가면 섞여서 리셋된다.

### H-9. 게임에서 나오는 것

| | |
|---|---|
| **마른 모래만 날린다** | `W`가 게이트 → **물을 뿌리는 게 방어 수단** |
| 모래성이 마르면 바람에도 깎임 | 마름 압박이 이중 작동 |
| **바람이 모래를 실어와 쌓기도 함** | 모래성 **매몰** — 깎이는 것과 다른 종류의 위협 |
| 리플이 마른 구역에 생김 | **시각적 건조 표시기** |
| 바람 방향이 세기만큼 중요 | 비스듬한 바람이 더 위험 (fetch) |
| 히스테리시스 | 한번 시작되면 잘 안 멈춤 |
| 아밀링 | 자연스러운 소강 → 파도가 리셋 |

**★ 재료와 물이 반대 방향에 있다**
```
고운 모래 (모래성에 좋음, σ ∝ 1/d)  →  마른 상부/후빈에 있음
물        (지하수면)                →  아래쪽 물가에 가까움
```
하나를 가지러 가면 다른 하나에서 멀어진다. **"우물 파기"와 자연스럽게 엮인다.**
그리고 입도가 경사도 정하므로 위쪽은 완만, 아래쪽은 가파름 — 공간감까지 달라진다.

### H-10. ⚠ 입도 트레이드오프에 항목이 하나 늘었다
```
              고움 ←──────────────────→ 굵음
 모래성 강도    강함                     약함
 풍성 이동      잘 날림                  거의 안 날림   ← 새 항목
 배수/건조      느림                     빠름
 침투 침식      없음                     강함
 해변 경사      완만                     가파름
```
**우리 0.5mm는 11.5 m/s 이상 강풍이라야 날린다.** 선택지 셋:
1. **0.4mm로 내린다** — 둘 다 살되 침투 효과가 약해짐
2. **0.5mm 유지 + 바람을 강하게** — 폭풍 이벤트에서만 발동. 희소성이 오히려 극적일 수 있음
3. **★ 구역별 입도 (H-6)** — 상부가 실제로 더 곱다. **물리적으로 가장 정직**하고,
   마침 상부가 마르는 곳이라 풍성 이동이 일어나는 곳과 일치한다

---

## I. 조석 (tides)

> **이미 완전히 풀린 문제.** 예보 정확도가 수 cm 수준이라 논문보다 교재 하나면 끝난다.
> F절(지하수면)을 구동하는 입력이자, G절(파도)과 독립인 두 번째 환경 리듬.

### I-1. 딱 두 개

**Pugh, D.T. (1987), *Tides, Surges and Mean Sea-Level*, Wiley**
→ **저자가 PDF를 무료 공개.** 해양 조석의 표준 입문서. 필요한 게 다 있다.
개정판은 **Pugh & Woodworth (2014), *Sea-Level Science***.
제목에 **Surges**가 들어 있다 — 폭풍해일(I-6)도 같은 책에서 해결된다.

**Masselink & Short (1993), "The effect of tide range on beach morphodynamics and
morphology: a conceptual beach model", J. Coastal Research**
→ **조차가 해변 형태를 어떻게 바꾸는가.** Wright & Short 1984(해빈 상태 모델)를 조석까지 확장.
```
RTR = 조차 / 쇄파 파고        (상대조차, relative tide range)

RTR < 3     파랑 지배 (wave-dominated)
3 ~ 15      조석 수정 (tide-modified)
RTR > 15    조석 지배 (tide-dominated) — 갯벌
```
**우리 지역 프리셋에 그대로 꽂힌다.** 동해(0.3m) → 파랑 지배, 서해(9m) → 조석 지배.

### I-2. 계보

| | |
|---|---|
| **Newton (1687), Principia** | 평형조석론. **그런데 실제 조석을 못 맞춘다** |
| **Laplace (1775~76)** | **동역학 이론.** 조석은 강제 진동하는 파동. 지금도 이게 기반 |
| **Kelvin (1867~)** | **조화분해** 도입 + 기계식 조석 예보기 |
| **Darwin, G.H. (1883, 1898)** | 분조 명명법(M2, S2, K1, O1…). **지금 쓰는 기호** |
| **Doodson (1921), Proc. Roy. Soc. A** | 조석 기전력의 완전한 조화 전개. 388개 분조 |

> Newton이 왜 못 맞췄나 — 평형조석론은 바다가 즉시 반응한다고 가정한다.
> 실제 바다는 **깊이 유한하고 대륙에 막혀** 조석력에 강제된 **공명 시스템**으로 반응한다.
> 그래서 지역마다 위상도 진폭도 제각각이다.

### I-3. ★ 조화분해 — 파랑 스펙트럼과 같은 구조

```
h(t) = Z₀ + Σ Aᵢ · cos(ωᵢ·t + φᵢ)
```
[G-6b의 스펙트럼 합성](#g-6b-★-파도의-불규칙성--랜덤을-만들-필요가-없다)과 **똑같다.**
다만 주파수가 랜덤이 아니라 **천체 운동에서 정해진 고정값**이다.

| 기호 | 주기 | 정체 |
|---|---|---|
| **M2** | **12.4206 h** | 주태음반일주조. **가장 큼** |
| **S2** | **12.0000 h** | 주태양반일주조 |
| N2 | 12.6583 h | 달 궤도 이심률 |
| **K1** | **23.9345 h** | 일월합성일주조 |
| **O1** | **25.8193 h** | 주태음일주조 |

### I-4. ★ 대조·소조가 맥놀이다 — 파군과 같은 수학

```
M2(12.4206h) 와 S2(12.0000h) 의 맥놀이
  = 1 / (1/12.0000 − 1/12.4206) = 354.4시간 = 14.77일   ← 대조·소조 주기
```
보름·그믐에 달과 태양이 나란해져 M2·S2가 같은 위상 → **대조**.
상현·하현에 어긋나 상쇄 → **소조**.

**[파군(wave set)](#g-6b-★-파도의-불규칙성--랜덤을-만들-필요가-없다)과 정확히 같은 맥놀이다.**
주파수가 살짝 다른 둘이 겹치면 느린 포락선이 생기는 것.

같은 식으로 **K1·O1 맥놀이 = 13.66일**이고, 이게 **일조부등**
(아침 만조와 저녁 만조 높이가 다른 것)의 주기다.

### I-5. 지역차 — 형태수와 공진

**조석형태수** `F = (K1 + O1) / (M2 + S2)` — 숫자 하나가 지역 성격을 정한다.
```
F < 0.25     반일주조     하루 두 번, 높이 비슷
0.25 ~ 1.5   혼합(반일주 우세)
1.5 ~ 3.0    혼합(일주 우세)
F > 3.0      일주조       하루 한 번
```

**조차가 지역마다 극단적으로 다른 이유 = 공진.**
만이나 해협의 고유 진동 주기가 조석 주기(12.42h)와 맞으면 증폭된다.

| | 조차(대조) | |
|---|---|---|
| 펀디만(캐나다) | **약 16 m** | 세계 최대. 완벽한 공진 |
| **인천(서해)** | **약 9 m** | 황해가 반폐쇄 분지라 공진 |
| 남해 | 2~3 m | |
| **동해** | **약 0.3 m** | 거의 없음 |
| 지중해 | ~0.3 m | 좁은 지브롤터로 막힘 |

**바로 옆인데 동해와 서해가 30배 차이난다.** 지역 프리셋으로 이만한 대비가 없다.

### I-6. ⚠ 폭풍해일 (storm surge) — 조석과 별개로 수위를 올린다

조석만 넣으면 놓치는 것. **폭풍은 파도만 세지는 게 아니라 평균 수위 자체를 올린다.**

```
① 역기압 효과   기압 1 hPa 하강 → 해수면 약 1 cm 상승
② wind setup   바람이 물을 해안으로 밀어붙임. 얕은 대륙붕에서 특히 큼 (①보다 크다)

태풍급이면 합쳐서 1~3 m
```

**최악의 조합**: 폭풍해일 + 대조 만조 + 큰 너울 + wave setup.
전부 더해지므로 평소 안전한 위치가 잠긴다.

```csharp
seaLevel = MSL + tide(t) + surge(storm) + waveSetup(Hb);
//               I절        I-6           G-4
```
**네 항 중 셋은 이미 있다.** surge 하나만 추가하면 된다.

| 문헌 | |
|---|---|
| **Pugh (1987)** | 제목 그대로 Surges를 다룬다. 위와 같은 책 |
| Resio & Westerink (2008), "Modeling the physics of storm surges", Physics Today | 접근하기 쉬운 개관 |
| Flather (2001), "Storm surges", Encyclopedia of Ocean Sciences | |

### I-7. 구현 — 4개 분조면 충분

```csharp
const float W_M2 = TWO_PI / 12.4206f;   // 시간 단위
const float W_S2 = TWO_PI / 12.0000f;
const float W_K1 = TWO_PI / 23.9345f;
const float W_O1 = TWO_PI / 25.8193f;

float TideLevel(float t)
{
    return Z0
         + A_M2 * cos(W_M2 * t + p_M2)    // 하루 두 번
         + A_S2 * cos(W_S2 * t + p_S2)    // M2와 맥놀이 → 대조·소조 14.77일
         + A_K1 * cos(W_K1 * t + p_K1)
         + A_O1 * cos(W_O1 * t + p_O1);   // K1과 맥놀이 → 일조부등 13.66일
}
```

**네 줄이 리듬 네 겹을 만든다**
```
12.4 시간   하루 두 번의 만조·간조         즉각적 압박
24.8 시간   일조부등, 아침·저녁이 다름      하루 계획
13.66 일    일조부등의 강약                부차적
14.77 일    대조·소조                     ★ 메타 리듬
```
```
소조 주간 → 물이 덜 오르내림 → 안전 → 크게 짓기 좋음
대조 주간 → 물이 깊이 들어옴 → 위험 → 방어·유지보수
```
**폭풍(파도) 리듬과 조석 리듬이 서로 독립**이라, 둘이 겹치는 날이 진짜 위기가 된다.

### I-8. 문헌 정리

| 문헌 | 내용 |
|---|---|
| **Pugh (1987), *Tides, Surges and Mean Sea-Level*** | ★ **무료 공개. 여기서 시작** |
| Pugh & Woodworth (2014), *Sea-Level Science* | 개정판 |
| **Masselink & Short (1993)**, J. Coastal Research | ★ **조차 → 해변 형태. RTR 지표** |
| Short (1991), "Macro-meso tidal beach morphodynamics", J. Coastal Research | 위의 배경 |
| Cartwright (1999), *Tides: A Scientific History* | 역사와 이론 |
| Pawlowicz, Beardsley, Lentz (2002), "T_TIDE", Computers & Geosciences 28 | 조화분해 표준 코드 |
| Egbert & Erofeeva (2002), TPXO | 전지구 조석 모델 |
| Doodson & Warburg (1941), *Admiralty Manual of Tides* | 실무 고전 |

> **읽는 순서**: Pugh 1987의 조화분해 장 → Masselink & Short 1993. 반나절이면 충분.

### I-9. 안 봐도 되는 것

| | 왜 |
|---|---|
| 조류(tidal current) | 우리 스케일(해변 수십 m)에서 미미. 연안류는 파랑 구동이라 별개 |
| 기준면(datum) 체계 | 실무 측량용. 게임엔 불필요 |
| 평균해수면 상승 | 장기 스케일. 게임 범위 밖 |
| 388개 분조 전체 | 4개면 충분. 수 cm 정확도가 필요한 게 아니다 |

---

## J. 구조 안정성 — 모래성이 어떻게 무너지는가

> **A~I절이 "재료와 환경"이라면 여기는 "플레이어가 만든 것"이다.**
> 지금까지 판 것은 전부 **국소적**("이 지점이 버티는가")이었다.
> 구조 안정은 **전역적**("이 형태가 버티는가") — 완전히 다른 문제다.
> ```
> 넓적한 둔덕   → 안 무너짐
> 가늘고 높은 탑 → 무너짐        재료는 똑같다
> ```

### J-1. 평형 두 개 — 가장 기초
```
ΣF = 0   힘의 합이 0    → 안 움직인다
ΣM = 0   모멘트 합이 0  → 안 돈다
```
**붕괴 = 둘 중 하나가 깨지는 것.**
힘 평형이 깨지면 **미끄러지고**(활동), 모멘트 평형이 깨지면 **넘어진다**(전도).

### J-2. 안전율 — 이 분야의 전부
```
      저항하는 것          FS > 1  안전
FS = ─────────────         FS = 1  한계
      무너뜨리는 것         FS < 1  붕괴
```
지반공학의 모든 안정 해석이 결국 이 비율이다. 나머지는 **"그 두 값을 어떻게 계산하느냐"** 의 문제이고, 파괴 모드마다 다르다.

### J-3. ★ 무한사면 해석 — 안식각이 여기서 유도된다

경사면 위 두께 `h` 인 층. 밑면 힘을 경사 기준으로 분해하면:
```
수직응력  σ = γ·h·cos²β
전단응력  τ = γ·h·sin β·cos β          ← 무너뜨리는 것
저항      τ_f = c + σ·tan φ            ← Mohr-Coulomb

       c + γ·h·cos²β·tan φ
FS = ──────────────────────
        γ·h·sin β·cos β
```

**① 마른 모래 (c = 0) → 안식각**
```
     cos²β·tan φ      tan φ
FS = ───────────  =  ───────      FS = 1  ⟺  β = φ
     sin β·cos β      tan β
```
**안식각 = 마찰각.** 우리가 34°라 써온 값이 세 줄에서 나온다.
그리고 **`h`가 약분되어 사라진다** — 두께와 무관 → **순수한 각도 문제**.

**② ★ 젖은 모래 (c > 0) → 각도 문제가 크기 문제로 바뀐다**
```
        c                tan φ
FS = ─────────────  +  ───────
     γ·h·sin β·cos β    tan β
     ↑ h가 분모에 있다 → 얇을수록 안전, h→0이면 FS→∞

한계 두께:   h_c = c / [ γ·cos β·(sin β − cos β·tan φ) ]

β ≤ φ  →  분모 ≤ 0  →  h_c = ∞     두께 무관하게 안정
β > φ  →  h_c 유한                 두께 한계가 있다
```
**[D절의 "90°는 표현 한계"](#-90는-물리-한계가-아니라-하이트필드의-표현-한계다) 주장의 증명이 이것.**
```
마른 모래 → β > 34°면 두께와 무관하게 무너짐      각도 한계
젖은 모래 → β = 90°도 얇으면 됨. 두꺼우면 무너짐   크기 한계
```
**모래성이 서는 이유가 이 한 식에 다 있다.**

### J-4. 유한사면 — 원호활동과 절편법
무한사면은 얕고 긴 층을 가정한다. 실제 사면은 **곡면(대략 원호)을 따라** 무너진다.
미끄러질 덩어리를 세로로 잘라(절편법) 조각마다 계산하고 모멘트를 합산한다.
```
      Σ(절편별 저항 모멘트)
FS = ───────────────────────
      Σ(절편별 활동 모멘트)
```

**★ 핵심 — "가장 위험한 면을 찾는 것"**
원호 하나를 계산하는 게 아니라 **중심과 반지름을 바꿔가며 수백 개를 시험하고 최소 FS를 찾는다.**
```
"이 점이 강한가"가 아니라 "어딘가 무너질 수 있는 면이 존재하는가"
```
**우리 국소 모델이 절대 못 잡는 지점.** 셀마다 경사를 보는 건 무한사면의 특수한 경우라
깊은 원호 파괴가 안 보인다.

| 방법 | |
|---|---|
| **Fellenius (1936)** | 절편법 원조. 단순, 보수적 |
| **Bishop (1955), Géotechnique 5** | **표준.** 절편 사이 힘을 일부 고려 |
| Janbu / Spencer / Morgenstern-Price | 더 엄밀 |

### J-5. 수직 절토 한계 — 모래성 벽
```
H_c = (4c/γ)·tan(45° + φ/2)
젖은 해변 모래(c ~ 수 kPa, γ ~ 19 kN/m³) → 약 1 m
```
벽 윗부분에 **인장 영역**이 생기고 그게 갈라지며 시작된다.
**해변에서 구멍을 팔 때 1m쯤에서 벽이 무너지는 게 이 값.**

### J-6. 전도 (toppling) — 파도 충격이 원인
자기 무게만으로는 수직 탑이 안 넘어진다. **옆에서 미는 힘**이 필요하고,
우리 게임에서는 **파도 충격**이다.
```
      W · (B/2)            B = 밑면 폭
FS = ─────────────         h_F = 파도가 때리는 높이
      F · h_F
```
직관적 기준 하나로도 충분: **무게중심의 연직선이 밑면 밖으로 나가면 넘어진다.**
→ 넓적한 게 안전하고 가는 게 위험. 파도가 **높은 곳을 때릴수록** 위험.

### J-7. ★ 크기 효과 — 제곱-세제곱 법칙
```
자기 무게  ∝ 부피  ∝ L³
버티는 능력 ∝ 단면적 ∝ L²
내부 응력 = 무게/단면적 ∝ L        ← 크기가 2배면 응력이 2배
```
개미가 몸무게 50배를 들고 코끼리 다리가 굵은 이유.
**작은 모래성은 아무 모양이나 되고, 큰 건 두껍고 낮아야 한다.**

**B1(Pakpour 2012)의 `h ∝ R^(2/3)` 이 여기서 읽힌다**
```
압축 파괴라면:  γh = σ_c  →  h_max = σ_c/γ      반지름과 무관
실측은 R^(2/3):  자기 무게 기둥의 좌굴 스케일 (Greenhill 1881)
```
→ **모래성은 뭉개져서 무너지는 게 아니라 휘청거려 넘어간다.**
→ **높이 자체가 아니라 세장비(높이/폭)가 진짜 지표.**

### J-8. 지지력과 액상화
Terzaghi (1943)의 지지력 공식이 표준이지만 **우리 케이스에선 거의 문제가 안 된다** —
모래성 밑면 압력이 지반 지지력에 비해 아주 작다.

**단 하나 예외: [액상화](terms/tamping-vs-stomping.md).** 지반이 액상화되면 지지력이 순식간에 0이 된다.
파도가 반복 충격을 주면 기초가 액상화되어 통째로 가라앉을 수 있다.
→ **무너지는 게 아니라 주저앉는다.** 연출로 좋다.

### J-9. ★★ 무엇이 진실이고 무엇이 지표인가 (설계 결정)

> **이 프로젝트의 목적은 "실제 해변에서 모래성 쌓기 자체의 구현"이다.**
> 그래서 이 구분이 흐려지면 안 된다. 나중에 반드시 흐려질 지점이다.

**안전율은 실제 붕괴 과정과 같지 않다.** 네 가지가 다르다.

| | FS 계산 | 실제 붕괴 |
|---|---|---|
| 시간 | **정적 스냅샷** | 변형 → 재분배 → 국소 파괴 → 연쇄 |
| 파괴면 | **우리가 후보를 가정** | 스스로 형성됨 (가장 약한 경로) |
| 응력 재분배 | **없음** | **있음. "버티다 갑자기"의 진짜 이유** |
| 동적 효과 | 없음 | 낙하 충격, 진동, 액상화 |

**그래서 지표는 보이는 것에 관여하지 않는다.**
```
✗ 위험:  FS < 1 → 붕괴를 직접 실행       지표가 물리를 대체 → 어긋나면 거짓말
✓ 정당:  FS는 UI 전용                    틀려도 보이는 것은 안 망가짐
```
> **지표 = 계기판. 엔진이 아니다.** 계기판이 틀려도 차는 정상 동작한다.
> 실제 해변엔 안전율 표시 같은 게 없다 — **안 보여주는 선택지도 있다.**

**예고는 지어내지 말고 실제 전조를 드러낸다** (전부 실제 현상이고 대부분 이미 시뮬에 있다)

| 전조 | 우리 시뮬에서 |
|---|---|
| 균열이 생기고 자람 | 입자 결합이 끊기기 시작 → 렌더링만 붙이면 됨 |
| 작은 흘러내림이 먼저 | 입자면 자동 |
| 표면이 뽀얗게 마름 | 이미 `W`로 구동 중 |
| 밟으면 느낌이 다름 | 다져짐/팽창 |

### J-10. 하이트필드에 하중 전파 — 지표가 아니라 물리

겉에 지표를 얹는 대신 **안을 채운다.** 채널 하나 + 패스 하나.
```csharp
float load[x][z];   // 이 셀이 지탱하는 위쪽 무게

load = 자기무게 + 이웃에서 넘어온 하중;

float capacity = strength(W, grainSize) * 유효단면;
if (load > capacity) {
    항복();
    이웃으로_하중을_넘긴다(load - capacity);   // ← 여기서 연쇄가 생긴다
}
```
| 나오는 것 | 왜 |
|---|---|
| 아래쪽이 먼저 항복 | 하중이 누적되므로 |
| **연쇄 붕괴** | 넘긴 하중이 이웃을 과부하 |
| **크기 효과** | 높이 쌓을수록 바닥 하중 증가 |
| **버티다가 갑자기** | 임계 도달 시 연쇄가 한 번에 퍼짐 |
| **파괴 영역이 스스로 정해짐** | 원호를 가정하지 않음 |

**J-9의 ①②③이 다 해결된다.** 셀룰러 오토마톤 형태의 응력 전파 —
정확한 응력 해석은 아니지만 **"국소 경사만 본다"에서 한 계단 올라간다.**

### J-11. 문헌

**교재 하나면 충분**: **Craig's Soil Mechanics** 또는 **Das, *Principles of Geotechnical Engineering***
— 사면 안정 장만 읽으면 위 내용이 다 있다.

| 문헌 | 내용 |
|---|---|
| **Terzaghi (1943), *Theoretical Soil Mechanics*** | **토질역학의 아버지.** 지지력, 토압 |
| Taylor (1948), *Fundamentals of Soil Mechanics* | 사면 안정 |
| **Fellenius (1936)** | 절편법 원조 |
| **Bishop (1955), "The use of the slip circle in the stability analysis of slopes", Géotechnique 5** | **표준 방법** |
| Duncan & Wright, *Soil Strength and Slope Stability* | 현대 표준서 |
| Greenhill (1881) | 자기 무게 기둥의 좌굴. `h ∝ R^(2/3)`의 출처 |

**그래픽스 — 압축 구조물 (아치와 직결)**

D절에서 "아치가 오버행보다 잘 버틴다"고 한 것의 이론.
**추력선(thrust line)** — 압축력이 지나가는 경로가 구조 안에 머물면 안전, 밖으로 나가면 붕괴.

| 문헌 | 내용 |
|---|---|
| **Whiting, Ochsendorf, Durand (2009), "Procedural modeling of structurally-sound masonry buildings", SIGGRAPH Asia** | 구조적으로 성립하는 조적조 생성 |
| Whiting et al. (2012), "Structural optimization of 3D masonry buildings" | 후속 |
| **Block & Ochsendorf (2007), "Thrust network analysis"** | **압축만으로 버티는 형태 찾기.** 아치 이론의 현대판 |
| Deuss et al. (2014), "Assembling self-supporting structures", SIGGRAPH Asia | 자립 구조물 조립 |

---

## K. 압축 구조 — 조적조 역학 (어떻게 하면 안 무너지게 만드는가)

> J절이 **"왜 무너지는가"** 라면 여기는 **"어떻게 세우는가"** 다. 짝이 되는 절.
>
> **핵심 인식: 모래는 역학적으로 조적조(모르타르 없는 석조)와 거의 같다.**
> ```
> 조적조 가정              모래
> ─────────────────────────────
> 압축은 매우 강함          ✓ 같음
> 인장은 0                 ✓ 거의 같음 (젖으면 아주 조금)
> 마찰로 미끄러짐 저항       ✓ 같음
> ```
> **수백 년간 쌓인 석조 건축 역학이 그대로 적용된다.**

> ⚠ **이건 시뮬레이션을 만들기 위한 지식이 아니다.** 입자 시뮬은 아치도 버트레스도
> 후프 균열도 알아서 만든다. 공부하는 이유는 셋:
> **① 시뮬 검증**(아치가 t/R≈0.106에서 무너지면 물리가 맞는 것)
> **② 게임 설계**(플레이어에게 무엇을 가르칠 것인가) ③ 피드백 설명(왜 무너졌는지)

### K-1. Heyman의 조적조 이론 + 안전 정리

**Heyman, J. (1966), "The stone skeleton", Int. J. Solids and Structures**
**Heyman, J. (1995), *The Stone Skeleton: Structural Engineering of Masonry Architecture***

> **★ 안전 정리: 구조 안에 완전히 들어가는 추력선이 하나라도 존재하면 그 구조는 안전하다.**

**실제 추력선을 찾을 필요가 없다.** 가능한 것 하나만 보이면 증명 끝 → 계산이 극적으로 쉬워진다.

### K-2. 추력선 (line of thrust)
압축력이 구조를 통과하는 경로.
```
 추력선이 두께 안        밖으로 나감
 ┌─────────┐          ┌─────────┐
 │  ╱‾‾‾╲  │          │╱‾‾‾╲    │
 │ ╱     ╲ │          ╱      ╲  │  ← 힌지 발생
 │╱       ╲│         ╱│       ╲ │
 └─────────┘          └─────────┘
    안전                 붕괴 시작
```
추력선이 표면 밖으로 나가면 **힌지(hinge)** 가 생기고, 힌지 4개면 아치가 메커니즘이 되어 무너진다.
→ 아치가 왜 되는지뿐 아니라 **왜 두꺼워야 하는지**도 설명된다.

### K-3. ★ 현수선 — 최적 아치 형태
Robert Hooke, 1675 (애너그램으로 발표):
> **"늘어진 사슬을 뒤집으면 서 있는 아치가 된다."**
```
 사슬을 늘어뜨림          뒤집음
    ╲     ╱              ╱‾‾‾╲
     ╲   ╱      →      ╱      ╲
      ╲_╱             ╱        ╲
   순수 인장            순수 압축
```
사슬은 인장만 받고 형태가 저절로 정해진다. 뒤집으면 **압축만 받는 완벽한 아치** = **현수선(catenary)**.
가우디가 사그라다 파밀리아 설계에 **거꾸로 매단 모형**을 쓴 원리.

**게임에 직결**: 반원 아치는 현수선보다 불리하고, 현수선에 가까울수록 잘 버틴다.
**물리에서 저절로 나오지만, 우리가 알아야 튜토리얼로 가르칠 수 있다.**

### K-4. 아치 최소 두께 — 검증용 숫자
**Couplet-Heyman 문제**의 고전적 답:
```
반원 아치가 자기 무게로 버티는 최소 두께:   t / R ≈ 0.106
```
스팬 1m 아치면 두께 최소 약 5.3cm (모래는 안전율을 더 봐야 하니 실제론 더 두껍게).

**→ 시뮬 검증에 쓸 것.** 입자 시뮬로 반원 아치를 만들어 두께를 줄여가며
무너지는 지점이 이 근처면 물리가 맞는 것.

### K-5. ★ 수평 추력과 버트레스 — 게임 깊이가 여기 있다
**아치는 아래로만 누르지 않는다. 옆으로도 민다.**
```
      ╱‾‾‾╲
    ╱       ╲
  ←╱         ╲→      ← 수평 추력
 ▓▓           ▓▓     ← 이걸 받아줄 게 없으면 발치가 벌어지며 무너진다
```
고딕 성당의 **버트레스(부벽)** 가 이걸 받는다.
**모래성도 똑같다** — 아치 옆에 두꺼운 벽이나 받침이 있으면 버티고, 홀로 서면 벌어진다.
**플레이어가 배울 수 있는 진짜 구조 지식이고, 물리에서 저절로 나온다.**

### K-6. 돔과 볼트 — 아치의 3D 확장
```
아치 → 2D           볼트 → 아치를 밀어낸 것        돔 → 아치를 회전시킨 것
```
**돔에는 아치에 없는 문제가 생긴다 — 후프 응력(hoop stress).**
```
   ╱‾‾‾╲      위쪽: 압축 후프 (안전)
  │     │
  ╰─────╯     아래쪽: 인장 후프 → 세로로 갈라진다
```
실제 석조 돔에 **쇠사슬·띠를 두르는** 이유(성 베드로 대성당 등).
**모래 돔은 인장이 0에 가까우니 아래쪽이 세로로 갈라진다.** 실제로 일어나는 현상.

### K-7. 형태 찾기 / 해석 방법 (선택)

| | 내용 |
|---|---|
| **도해정역학 (graphic statics)** | 힘을 벡터로 그려 다각형을 닫는 도식적 해법. Culmann(1866), Cremona, Maxwell. **직관적이라 게임 UI로 쓸 여지도** |
| **Thrust Network Analysis** | **Block & Ochsendorf (2007)** — 도해정역학의 3D 확장 |
| Force density method | Schek (1974) |

### K-8. 그래픽스 문헌

| 논문 | 내용 |
|---|---|
| **Whiting, Ochsendorf, Durand (2009), "Procedural modeling of structurally-sound masonry buildings", SIGGRAPH Asia** | 구조적으로 성립하는 조적조 생성 |
| Whiting et al. (2012), "Structural optimization of 3D masonry buildings" | 후속 |
| **Panozzo, Block, Sorkine-Hornung (2013), "Designing Unreinforced Masonry Models", SIGGRAPH** | 대화형 조적조 설계 |
| Vouga, Höbinger, Wallner, Pottmann (2012), "Design of self-supporting surfaces", SIGGRAPH | 자립 곡면 |
| de Goes, Alliez, Owhadi, Desbrun (2013), "On the equilibrium of simplicial masonry structures", SIGGRAPH | 평형 해석 |
| Deuss et al. (2014), "Assembling self-supporting structures", SIGGRAPH Asia | 조립 순서 |

### K-9. 실제 모래조각 기법 — 곧 게임의 동사

학술 문헌은 거의 없고 실무 가이드가 전부. 그런데 **가장 실용적이다** —
**기법이 곧 게임 동사가 되고, 전부 우리가 이미 모델링한 물리 위에서 돈다.**

| 실제 기법 | 대응하는 물리 |
|---|---|
| 물 붓기 / **우물 파기** | `W`, 지하수면(F절) |
| **다지기(두드리기)** | 다짐 → φ 하락 → 강도 상승 |
| **거푸집 쌓기** | 형틀 안에서 다져 블록 제작 |
| **팬케이크** (묽은 모래를 얹고 흔들어 안착) | 순간 액상화 → 재배치 → 배수 |
| **위에서 아래로 조각** | 아래를 건드리면 위가 무너지므로 |
| 터널·아치 뚫기 | 압축 구조 (이 절) |
| 물 뿌려 유지보수 | 증발 대응(E절) |

**게임 동사를 지어낼 필요가 없다.** 실제 기법을 그대로 넣으면 물리가 받아준다.

참고: Ted Siebert, *The Art of Sandcastling*. 나머지는 대회 가이드·영상.

### K-10. 읽는 순서 / 안 봐도 되는 것
```
1. Heyman 안전 정리 + 추력선          개념 둘. 반나절
2. 현수선 / 역현수 (Hooke, Gaudí)     30분. 튜토리얼 소재
3. t/R ≈ 0.106, 수평 추력·버트레스     검증용 숫자
4. 실제 모래조각 기법 조사             게임 동사 목록. 영상 몇 개
5. (선택) 도해정역학 / TNA / 그래픽스 논문
```
**1~4가 하루 정도.** 5는 직접 구조 해석을 할 게 아니면 불필요 — 입자 시뮬이 대신한다.

| 안 봐도 되는 것 | 왜 |
|---|---|
| 철근콘크리트 / 강구조 | 인장을 쓰는 재료. 모래와 무관 |
| 내진 설계 | 규모가 다름 |
| 유한요소 구조해석 | 입자 시뮬이 대신함 |
| 건축 의장·계획 | 게임 아트 영역 |

---

## L. 렌더링

> ⚠ **렌더링은 앞 절들과 성격이 다르다.**
> ```
> 물리   →  논문을 읽고 이해하면 됨
> 렌더링 →  읽어도 안 됨. 만들면서 눈으로 맞춰야 함
> ```
> **그래서 L-1~L-2(기초)만 먼저 보고, 나머지는 프로토타입 이후에 판다.**
> `W`·`d`·`s`·`v`를 실제로 화면에 뿌려본 다음에 뭐가 부족한지 보고 정하는 게 맞다.

### L-0. ★ 우리는 이미 렌더링 입력을 다 갖고 있다

렌더링 작업은 "무엇을 더 시뮬레이션하나"가 아니라 **"이미 있는 필드를 어떻게 쓰나"** 다.

| 필드 | 렌더링 용도 |
|---|---|
| **`W` 수분** | **알베도, 러프니스, 반짝임 밀도** — 프로젝트의 정체성 |
| `d` 물 깊이 | 투명도, 색(흡수), 굴절 세기, 가장자리 페이드 |
| `s` 뜬 모래 | **탁도** — 파도 끝자락의 갈색 물 |
| `v` 속도 | **플로우맵** — 물 왜곡, 거품이 흐르는 방향 |
| `\|v\|` | **포말 마스크** |
| `b` 지형 | 메시 변위, 노멀 |
| `grainSize` | 반짝임 밀도, 리플 파장, 중광물 줄무늬 |

### L-1. 기초 ① — 빛이 표면에서 하는 일

`W → albedo/roughness`가 왜 물리적으로 맞는지 설명하려면 이 언어가 필요하다.

**프레넬** — 모든 경계면에서 빛은 일부 반사되고 일부 굴절해 들어간다. 비율은 각도와
**굴절률 차이**로 정해진다.
```
공기(1.00) ↔ 물(1.33)    → 정면 반사율 약 2%
공기(1.00) ↔ 석영(1.54)  → 약 4.5%
물(1.33)  ↔ 석영(1.54)   → 약 0.5%     ← 젖으면 이렇게 된다
```
**젖은 모래가 어두워지는 이유** — 알갱이 표면에서 튕기는 빛이 1/9로 줄고,
대신 안으로 들어가 여러 번 흡수된다. [Jensen 1999](terms/wet-sand-darkening.md)를
프레넬 언어로 다시 쓴 것.

> 물가에서 발밑은 바닥이 보이는데 멀리는 하늘만 비치는 것도 프레넬(각도 의존)이다.

**미세면(microfacet)** — 러프니스의 물리적 의미
```
러프니스 = 표면을 덮은 아주 작은 거울들의 방향이 얼마나 흩어져 있나
낮음 → 정렬 → 선명한 반사    /    높음 → 제각각 → 뿌옇게 퍼짐
```
**젖으면 물막이 미세 요철을 메운다** → 거울들이 정렬 → 러프니스 하락 → 반들거림.
```
albedo    ↓   프레넬 대비 감소 + 다중 산란 흡수
roughness ↓   물막이 요철을 메움
```
**두 줄이 물리적으로 서로 다른 이유에서 나온다.** 이걸 알아야 튜닝이 된다.

| 문헌 | |
|---|---|
| Cook & Torrance (1982) | 미세면 모델의 고전 |
| Walter et al. (2007), "Microfacet models for refraction through rough surfaces", EGSR | GGX |
| **Karis (2013), "Real Shading in Unreal Engine 4"** | ★ **UE의 PBR이 정확히 이 문서. 실무는 이것 하나면 충분** |
| Burley (2012), "Physically-based shading at Disney" | Disney BRDF |

### L-2. 기초 ② — 빛이 매질 속에서 하는 일

**Beer-Lambert 흡수**: `I = I₀·exp(−σ·거리)`. **물은 빨강을 먼저 먹는다** → 깊을수록 청록.
```
수 cm  →  거의 무색. 바닥 색이 그대로
30 cm  →  살짝 청록
1 m    →  뚜렷한 청록
```
**해변 물의 색은 대부분 "바닥이 비쳐 보이는 것"이다.** 먼바다처럼 물 자체의 색이 아니다.
→ `d`와 `b`가 색을 지배하고, `s`를 섞으면 파도 끝자락의 **탁한 갈색 물**이 나온다.

### L-3. 우리 고유의 어려운 곳 셋

#### ① 젖은 모래 ↔ 마른 모래 — 프로젝트의 정체성
```csharp
albedo    = lerp(dryAlbedo, dryAlbedo * 0.5f, W);
roughness = lerp(0.9f, 0.2f, W);
sparkle   = lerp(1.0f, 0.0f, W);        // ★ 젖으면 반짝임이 사라진다
```
**세 번째가 자주 빠진다.** 마른 모래는 햇빛에 알갱이가 반짝이는데 젖으면 물이 틈을 메워
사라진다. 넣으면 젖음/마름 대비가 훨씬 강해진다.

| 문헌 | |
|---|---|
| **Jensen, Legakis, Dorsey (1999), "Rendering of Wet Materials", EGSR** | 기본 |
| Lekner & Dorf (1988) | 젖은 모래가 어두운 이유의 광학 |
| **Twomey, Bohren, Mergenthaler (1986), "Reflectance and albedo differences between wet and dry surfaces", Applied Optics** | 젖은 표면 광학의 고전 |
| **Nakamae, Kaneda, Okamoto, Nishita (1990), "A lighting model aiming at drive simulators", SIGGRAPH** | **젖은 노면 렌더링.** 그래픽스 고전 |

#### ①-a 젖음 어두워짐 — 정량 모델 (2026-10-27 조사)
**Ångström (1925) → Lekner & Dorf (1988, Applied Optics 27, 1278)** — 알갱이 층 위 얇은 물막 모델.
```
A_wet = (1 − r_e) · (1 − x) · A / (1 − A · x)
  A   = 마른 알베도 (물 밑 알갱이 층의 알베도)
  r_e = 물 표면 외부 반사 (~0.02~0.06)
  x   = 물막 안쪽에서 다시 갇히는 비율 ≈ 1 − (1 − r_i)/n²  (n = 1.33 → x ≈ 0.6, 임계각 밖은 전반사)
```
Lekner–Dorf 의 보정: ① 내부 반사 확률을 정확히 계산 ② 알갱이↔물 굴절률 차가 줄어 **전방 산란 → 층 안 경로가 길어져 흡수 증가** → A 자체도 젖으면 내려간다. 둘 다 같은 방향(더 어둡게). 실험과 잘 맞음 (식은 원문 스캔이 이미지라 구조만 확인 — 계수는 원문 대조 필요).
**Twomey, Bohren, Mergenthaler (1986)** — 같은 결론을 다중 산란으로: 물이 틈을 채우면 산란이 전방으로 쏠려 빛이 더 깊이 들어가 흡수된다. 마른 쪽이 어두운 물질일수록 상대적으로 더 어두워진다.
**Zhang & Voss (2006, Applied Optics)** — 젖은·잠긴 입자층 BRDF 실측: 두 이론 모두 **각도 분포까지는 못 맞춘다** (알베도 수준만).
**Nolet et al. (2014, Sensors, PMC4226492) — 해변 모래 실측** — 가시광은 처음 조금 젖을 때 급락, 체적 함수율 ~5~25% 에서 거의 평탄, 포화 ~32%. 색상(스펙트럼 모양)은 거의 안 변하고 밝기만 내려간다.

**우리 적용**
```
A = 0.4 → A_wet ≈ 0.21 (×0.52)     A = 0.8 → ≈ 0.60 (×0.75)
```
- **곱하기 상수(albedo×0.5)가 아니라 채널별 위 식** — 밝은 채널은 덜, 어두운 채널은 더 어두워진다 → 젖으면 **채도가 올라간다** (모래색이 짙은 갈색으로). 지금 "어두워짐이 약하다"의 후보 원인.
- W 곡선은 선형이 아니라 **처음에 급하고 곧 포화** (Nolet) — `smoothstep`/지수 꼴로 빨리 올린다.
- 러프니스 하락(물막)은 별개 효과 — L-1 참조.
- **광택은 어두워짐과 다른 W 에서 켜진다** (2026-10-27 사용자 관찰 → 확인). Jensen et al. (1999) 는 두 효과를 따로 모델링한다: ① 알갱이 사이 물 → 어두워짐, ② 표면 물층 → 공기↔물 매끈한 경계의 프레넬 정반사. 물이 빠진(pendular·funicular, Mitarai & Nori 2006) 모래는 물이 알갱이 목에만 맺혀 표면은 거칠다 → **어둡지만 무광**. 포화 근처(capillary, Nolet 실측 ~32% 에서 표면 자유수) 에서야 틈이 표면까지 차 물막이 생긴다 → 반들거림. 문턱 W 의 정량값은 문헌에서 못 찾음 (Zhang & Voss 2006 BRDF 실측이 후보).

#### ② ★ 얕은 물과 젖음 경계 — 여기가 제일 어렵다
**해변을 해변처럼 보이게 하는 건 먼바다가 아니라 물가의 젖은 선과 거품이다.**
그리고 **표준 물 셰이더가 가장 못 하는 부분**이다 — "표면이 있는 두꺼운 물"을 가정하는데
swash 끝자락은 두께가 mm이고 표면이랄 것도 없다.
```
물 깊이:  30cm → 5cm → 5mm → 0.5mm → 0
표현:    보통 물 → 굴절 약함 → 표면이 사라짐 → 그냥 젖은 모래
         ↑ 이게 연속적으로 이어져야 한다
```
```
깊이 페이드      d가 얕으면 알파·굴절·색을 함께 죽임
젖음 잔상        물이 빠져도 W가 남아 젖은 자국이 서서히 마름
가장자리 거품선   d의 등고선을 따라 포말 띠
```
> **이 부분은 논문보다 실무 기법(GDC 발표, 셰이더 분해)이 유용하다.**
> 다만 **우리는 `d`와 `W`를 실제로 갖고 있어서** 대부분의 게임이 가짜로 하는 걸
> 진짜로 할 수 있다.

#### ③ 포말 — 필드가 이미 있다
```csharp
foamMask  = saturate((length(v) - foamThreshold) * k);   // 빠른 곳
foamMask += 쇄파 지점 (수심 제한 판정에서)
// 포말은 v를 따라 이류되고 시간에 따라 감쇠
```
**포말이 `v`를 따라 흐르는 게 중요하다.** 고정 텍스처면 즉시 가짜로 보인다.
| Ihmsen et al. (2012), "Unified Spray, Foam and Air Bubbles for Particle-Based Fluids", The Visual Computer | 포말/거품/물보라 |

### L-4. 그 다음 층

#### 알갱이 반짝임 (glint / sparkle)
마른 모래가 햇빛에 반짝이는 것. **일반 러프니스로는 안 나온다** — 픽셀 하나 안에
알갱이가 수백 개라 통계적으로 뭉개진다.
**`grainSize`가 밀도를, `W`가 강도를 구동한다.**

| 문헌 | |
|---|---|
| Jakob, Hašan, Yan et al. (2014), "Discrete stochastic microfacet models", SIGGRAPH | 이론 |
| Yan et al. (2014), "Rendering glints on high-resolution normal-mapped specular surfaces", SIGGRAPH | |
| **Zirr & Kaplanyan (2016), "Real-time rendering of procedural multiscale materials", i3D** | **실시간 기법** |

#### 코스틱 (caustics)
얕은 물 바닥의 일렁이는 밝은 그물 무늬. **해변 얕은 물의 인상을 결정한다.**
게임에서는 보통 애니메이션 텍스처로 치는데, **우리는 실제 수면 높이를 알고 있어 계산 가능.**
| **Wyman & Davis (2006), "Interactive image-space techniques for approximating caustics", i3D** | 출발점 |

#### 하늘·대기 — UE5가 해준다
해변은 화면의 절반이 하늘인데 **UE5 Sky Atmosphere가 Bruneton & Neyret 방식을 이미 구현**해뒀다.
깊이 공부할 필요는 낮다.
| Preetham, Shirley, Smits (1999) / Hosek & Wilkie (2012) / Bruneton & Neyret (2008) | 이론이 궁금하면 |

#### 균열
| Iben & O'Brien (2006), "Generating Surface Crack Patterns", SCA (확장판 TVCG) | 마른 진흙 균열. **순수 모래는 균열 없이 부슬거리므로** 갯벌/진흙, 또는 붕괴 예고 연출에 |

#### 먼바다 물 표면
| Bruneton, Neyret, Holzschuch (2010), "Real-time realistic ocean lighting using seamless transitions from geometry to BRDF", EG | 스케일 전환 |
| Tessendorf, "Simulating Ocean Water" | G-8에도. UE5 Water의 뿌리 |

### L-5. UE5가 주는 것 / 우리가 해야 하는 것

| UE5가 해줌 | 우리가 해야 함 |
|---|---|
| Sky Atmosphere, 볼류메트릭 구름 | **젖은 모래 머티리얼 (`W` 구동)** |
| Lumen (GI + 반사) | **얕은 물 / 젖음 경계** ← 가장 어렵고 가장 중요 |
| Water 플러그인 (Gerstner, 먼바다) | **포말 (`v`, `s` 구동)** |
| Nanite | **알갱이 반짝임** |
| **Substrate (레이어 머티리얼)** | 코스틱 |

> **Substrate가 우리 케이스에 잘 맞는다** — 마른 모래 위에 물막을 레이어로 얹는 구조가
> 물리와 그대로 대응한다.

### L-6. 권하는 순서
```
1. PBR 물리 기반 (프레넬 + 미세면)   ← Karis 2013 하나. 반나절
2. Beer-Lambert 흡수                ← 개념 하나. 30분
─────────── 여기까지 지금, 아래는 프로토타입 이후 ───────────
3. 젖은 모래 머티리얼                ← 프로젝트 정체성
4. 얕은 물 / 젖음 경계               ← 실질적인 작업 대부분
5. 포말                             ← 필드가 이미 있음
6. 반짝임 (glint)                   ← 마른 모래의 인상
7. 코스틱                           ← 얕은 물의 인상
8. 하늘                             ← UE5에 맡김
```

---

## M. 소리 — 절차적 오디오

> **방침 결정: 하이브리드. 분위기는 샘플, 반응은 절차적.**
> 순수 절차적으로 사실적인 파도 소리를 만드는 건 어렵다. 대신 **시뮬 상태를 따라가야 하는
> 소리만** 절차적으로 간다.
> ```
> 기반층(bed)  =  샘플 루프      먼 파도, 분위기        ← 사실성 담당
> 반응층       =  절차적         쇄파, 모래, 붕괴, 물   ← 시뮬 연동 담당
> ```
> **모래와 붕괴는 샘플로는 시뮬 상태를 못 따라간다.** 먼 파도 분위기는 샘플로 깔아도 된다.

### M-1. 왜 이 프로젝트에 절차적이 맞나

**소리에 필요한 상태를 이미 전부 계산하고 있다.**
```
파도:  Hs, Tp, 쇄파 유형(ξ), 처오름 속도, 물 깊이
모래:  W(수분), φ(공극률), 입도, 충돌 속도, 무너진 부피
물:    v(속도), d(깊이), s(탁도)
```
샘플 기반이면 이 **연속적인 값들을 샘플 서너 개로 뭉개야** 한다.
그리고 목적이 "실제 해변의 구현"이라면 —
**물리는 창발인데 소리만 미리 녹음한 걸 트리거하면 어긋난다.**

| | 샘플 | 절차적 |
|---|---|---|
| 사실성 | **높음** | 어려움 |
| 변주 | 반복이 티남("기관총 효과") | **무한** |
| 파라미터 반응 | 양자화 | **연속적** |
| 용량 / CPU | 큼 / 낮음 | 거의 0 / 높음 |

### M-2. 기초 — 자연음은 노이즈 + 필터 + 엔벨로프

**자연의 소리는 대부분 음정이 없다.** 파도·바람·모래·비 전부 무작위 신호다.
→ **절차적 오디오가 자연음에 특히 잘 맞는 이유.**

| 노이즈 | 스펙트럼 | 예 |
|---|---|---|
| 백색 (white) | 균등. 날카로운 "치익" | 물보라, 거품 |
| **분홍 (pink, 1/f)** | 저음이 강함. **자연음에 가장 가까움** | 바람, 폭포, 비 |
| 브라운 (brown, 1/f²) | 훨씬 저음 | 천둥, **먼 파도** |

| 필터 | 들리는 느낌 |
|---|---|
| **로우패스(LPF)** | **멀다 / 막혔다** ← 공기가 고음을 먼저 흡수하므로 |
| 하이패스(HPF) | 얇다 / 가볍다 |
| 레조넌스 | 통 울림 |

**엔벨로프(ADSR)**: 충돌음 = 빠른 attack + 짧은 decay / 파도 = 느린 attack + 긴 release.

**레시피 예**
```
바람     = 분홍 노이즈 → LPF(컷오프를 풍속으로) → 볼륨(풍속)
먼 파도  = 브라운 노이즈 → LPF → 아주 느린 엔벨로프
쇄파     = 백색 노이즈 → HPF → 빠른 attack, 긴 release
물방울   = 사인파 + 피치를 빠르게 위로 훑기 + 짧은 엔벨로프
```
> 물방울이 "똑" 하는 건 기포가 진동하며 **피치가 올라가기** 때문. 사인파 피치를 훑으면 된다.

### M-3. ★ Granular Synthesis — 이름이 우연히 딱 맞는다

아주 짧은 음향 조각(**grain**, 1~100ms)을 수없이 뿌려 소리를 만드는 기법.
```
grain 하나   →  거의 안 들리는 짧은 클릭
수천 개 동시  →  "쏴아" 하는 연속음으로 합쳐짐

모래 = 알갱이(grain)   ↔   소리 = grain
입자 충돌 하나         ↔   음향 grain 하나
```

**단, 수만 개 충돌을 전부 소리 내면 CPU가 못 버틴다 → 통계로 요약한다.**
```csharp
float collisionRate  = 초당 충돌 횟수;    // → grain 밀도
float avgImpactSpeed = 평균 충돌 세기;    // → 필터 컷오프, 볼륨
grainDensity = collisionRate * k;
filterCutoff = lerp(8000f, 2000f, W);    // ★ 젖으면 둔탁
```
**젖은 모래가 둔탁한 게 물리에서 나온다** — 알갱이가 붙어 고주파 스침이 줄어드니까. `W` 하나로 구동.

### M-4. 파라미터 매핑 — 전부 이미 계산 중인 값

| 소리 | 구동 파라미터 | 합성 |
|---|---|---|
| 먼 파도 | Hs, 거리 | 브라운 노이즈 + LPF *(또는 샘플 bed)* |
| **쇄파** | **쇄파 유형 ξ**, H_b | 아래 ★ |
| uprush / backwash | 처오름 속도, 물 깊이 | 노이즈 + 이동하는 필터 |
| 모래 밟기 | W, φ, 압력 | granular. W↑ → 둔탁 |
| 파기 | 도구 속도, W | granular burst |
| 다지기 | 충격 세기, W | 둔탁한 저역 + 물 소리 |
| **붕괴** | 무너진 부피, 낙하 속도 | grain 밀도 ∝ 부피, 지속 ∝ 규모 |
| 바람 | 풍속 | 분홍 노이즈 + LPF |

#### ★★ 쇄파 유형 ξ가 소리를 가른다 — 이걸 놓치기 쉽다

[G-3의 Iribarren 수](#g-3-해안으로-오면서-변형)로 이미 쇄파 유형을 계산하고 있다.
**실제로 이 셋은 소리가 완전히 다르다.**
```
spilling (ξ<0.5)     지속적인 "쉬이익"        거품이 계속 생김
plunging (0.5~3.3)   한 번의 "철썩" + 거품    말려서 꽂힘
surging  (ξ>3.3)     낮게 "쏴아"             안 부서지고 밀려옴
```
샘플이면 세 종류를 녹음해 전환해야 하고 경계가 어색하다.
**절차적이면 ξ를 따라 연속적으로 변한다.**

그리고 **ξ는 경사와 입도에서 나온다** → **입도를 바꾸면 파도 소리가 바뀐다.**
지역 프리셋이 소리까지 갈라놓는다.

### M-5. UE5 — MetaSounds

**정확히 이걸 위한 시스템.** 노드 그래프로 오실레이터·노이즈·필터·엔벨로프를 조립하고,
블루프린트/C++에서 파라미터를 실시간 전달한다. **샘플도 같이 쓸 수 있어 하이브리드에 맞다.**
(이전 세대 Sound Cue는 샘플 조합 중심이라 절차적 합성이 약했다.)

### M-6. 문헌

**Andy Farnell (2010), *Designing Sound*, MIT Press**
→ ★ **절차적 오디오의 표준 교재. 이거 하나면 된다.**
Pure Data로 자연음을 직접 만들어보는 구성이고, **바람·물·불·발소리가 전부 챕터로 있다.**

| 문헌 | 내용 |
|---|---|
| Curtis Roads (2001), *Microsound* | **granular synthesis 표준서** |
| Perry Cook (2002), *Real Sound Synthesis for Interactive Applications* | 물리 모델링 기반 합성 |
| van den Doel, Kry, Pai (2001), "FoleyAutomatic", SIGGRAPH | **물리 시뮬 → 소리**의 고전 |
| **Zheng & James (2009), "Harmonic fluids", SIGGRAPH** | **기포 진동으로 물소리 합성.** 물방울·거품의 정확한 물리 |
| **Moss, Yeh, Hong, Lin, Manocha (2010), "Sounding liquids: Automatic sound synthesis from fluid simulation", TOG 29(3)** | **유체 시뮬에서 소리를 자동 생성** |
| Zheng & James (2010), "Rigid-body fracture sound with precomputed soundbanks", SIGGRAPH | 파괴음 |

**Zheng & James, Moss et al.이 우리와 가장 가깝다** — 물리 시뮬 상태에서 소리를 뽑는 논문들.

### D-M3-24 바다 경계 모래 플럭스 — 영구배 (2026-11-04)
- 문제: 바다 쪽 끝 (x ≈ 33.5 m) 밖 q = 0 (무유량) 이라 바다로 가는 소류사가 끝 꼭짓점에 쌓이고 들어오는 쪽은 깎임 (m3-log #36).
- 근거 ✓ (XBeach 매뉴얼 Boundary conditions > Sediment transport, 처음엔 기억으로 적었다가 뒤에 원문 확인): "Neumann boundaries everywhere" — 농도 · 소류사 모두 경계 법선 기울기 0. 단 매뉴얼은 경계가 "smoothly follow" 한다고 할 뿐 바닥 갱신을 따로 쓰지 않음 → 끝 꼭짓점 x 발산 0 은 우리 이산화의 결과. 출처도 Roelvink 2009 가 아니라 매뉴얼.
- 결정: 바다 쪽 밖 칸 q = 끝 칸 q. 육지 쪽은 무유량 유지. Σb 는 경계 플럭스만큼 바뀜 (보존 시험은 둔덕 시험으로).

### D-M3-25. T4b 부유사 — 식 · 계수 (2026-11-04)
- **이류-확산** ✓ XBeach 매뉴얼 식 87–88: ∂(hC)/∂t + ∇·(hCu) − ∇·(D_h h∇C) = (hC_eq − hC)/T_s, T_s = max(tsfac·h/w_s, T_s,min). Exner 식 130: ∂z_b/∂t + f_mor/(1−p)·∇·q = 0 (q 는 소류 + 부유).
- **기본값** △ (매뉴얼 본문엔 없음, 검색 요약 · params.F90): tsfac 0.1 · Tsmin 0.5 s · cmax 0.1. 원문 대조 전.
- **평형 농도 (Soulsby–van Rijn)** ✓ 식 100–103: C_eq,s = (A_ss/h)(√(v² + 0.018u²_rms,2/C_d) − U_cr)^2.4, A_ss = 0.012·D·D*^−0.6/(ΔgD)^1.2, U_cr = 0.19·D^0.1·log10(4h/D90) (D ≤ 0.5 mm), C_eq 각 성분 ≤ ½C_max.
- **파 평균 항**: u_rms 는 파 평균 모델 (XBeach surfbeat) 의 항. 우리는 파를 직접 풀어 v 에 궤도 속도가 들어 있음 → u_rms 항을 뺀다. 쇄파 난류 k_b 도 뺀다 (우리 모델에 k 없음) — **쇄파대 부유를 과소평가할 수 있는 알려진 한계**.
- **소류사**: A_sb 대신 T4a MPM 유지 (이중 계산 방지, 부유만 C_eq,s).
- **침강속도**: D-M3-23 Soulsby (0.036 m/s). 매뉴얼은 Ahrens 식 — 차이는 확인 안 함.
- **D90** △: 우리 모래 값 근거 없음. XBeach 예제 파일 0.3 mm. D 0.25 mm 와 함께 쓰는 임시값.
- **못 읽음**: Zhu & Dodd (Nottingham PDF 403). 검색 발췌 △: 부유사는 윗 swash 퇴적 · 아래 swash 침식 — 기대 방향으로만 쓴다.

- **D-M3-25 추가 — Zhu & Dodd (2015), J. Fluid Mech. 762, 110–140 ✓ 원문** (`Docs/research/pdf/`, 부록 앞까지 읽음. 그림 값은 못 읽음): 1D NSWE + Exner + 농도 이류, 원천 E = m_e·u²/u₀², D = w_s·c, 문턱 0. **단일 swash 사건** (PW01 · 고립파, 고립파 경사 0.0667) 만 다룸.
  - **이전 기대 정정**: "부유사 = 윗 swash 퇴적 · 아래 침식" 은 발췌를 잘못 일반화. 국소 부유 PW01 은 순 침식이고 퇴적/침식 부피비 0.05–0.07. 윗 swash 퇴적을 키우는 건 settling lag · **미리 떠 있던 모래** (PH05). M 이 크면 bed step 육지 쪽 침식 증가 · 바다 쪽 퇴적 증가. 소류 · 부유는 서로 거의 영향 없음.
  - **크기 기준**: 물가 ~ 최대 처오름 평균 |ΔB| 사건당 ~2 mm, bed step 최대 ~10 cm, 최대 c ~0.01 (현장 측정과 일치한다고 보고). m_e 는 현장 플럭스 30 kg/m 로 맞춘 값이고 "bore 난류 없는 것을 보상해 과대일 수 있다" 고 저자가 적음. 최선 추정 M 0.00066 · σ 0.003 (h₀ 1 m, D 0.4 mm).
  - **환산 (직접 계산)**: 저자 m_e ≈ 1.2e-3 m/s, c_eq(u₀ = 3.13 m/s) ≈ 0.024. 우리 D 0.25 mm · h 1 m 는 C_eq ≈ 0.0086, w_s·C_eq ≈ 3e-4 m/s — 4 배 작음 (입경 · 보정 차이, 과대 아님). 우리 최대 hC 1.5 mm.

## D-M4. M4 브릿지 — 격자 ↔ 입자 결합의 근거 (2026-11-09 조사)

### D-M4-1. 얕은 물 ↔ 입자(DEM) 양방향 결합 — 운동량 균형 힘 △ 초록만
- **Mahaffey (2018)**, PhD thesis, Newcastle Univ., "A coupled hydrodynamic and discrete element method for modelling flash flood debris", hdl 10443/4208. Godunov 형 유한체적 SWE + DEM (다구 형상). 물체 힘의 정수압 · 동수압 성분을 **유체 운동량 원리에서 유도** — 경험적 항력 계수를 쓰지 않는다 (초록). 검증: 1D · 2D 댐 붕괴 수로, Boscastle 2004. 본문 (62 MB) 은 아직 못 읽음.
- **Xiong, Liang, Tong, Zheng, Wang (2022)**, IAHR World Congress, doi 10.3850/IAHR-39WC252171192022121. 2D SWE (GPU) + 3D DEM 양방향. 반작용은 **SWE 에 원천 항을 더해** 되먹임 (초록). 보정한 경험 매개변수가 없다고 주장.
- **우리에게**: 성 벽은 격자에서 장애물 높이 `b_struct` 로 표현되므로 SWE 가 이미 벽 칸에 바닥 경사 원천 `−g·h̄·∇b` 를 건다. 그 반작용 `+ρ·g·h̄·∇b_struct·ΔA` 가 곧 벽이 받는 힘 — 같은 원리 (운동량 균형) 로 계수 없이 얻는다. 쇄파 bore 가 벽 앞에서 쌓이면 h̄ 가 올라가 동적 충격도 이 항에 들어간다 (정수압 근사).

### D-M4-2. 잠긴 물체 하나에 거는 힘 — 바위 운반식 ✓ 원문
- **Nandasena, Paris, Tanaka (2011)**, Marine Geology 281, 70–84, "Numerical assessment of boulder transport by the 2004 Indian ocean tsunami in Lhok Nga". 1D 깊이 평균 흐름 + 바위 운동식:
  - 항력 F_d = ½ρC_d A_d |u−U|(u−U) (A_d = a·h_b, 흐름에 수직 면) · 양력 F_l = ½ρC_l A_l (u−U)² (A_l = a·b 윗면, **부분 잠김이면 0**) · 관성 ρV Du/Dt + ρC_a V(Du/Dt − dU/dt) · 마찰 C_f(V(ρ_b−ρ)g cos α − F_l) · 중력은 부력을 뺀 감소 중력.
  - 계수 (선행 연구 값): C_d 1.95 · C_l 0.178 (Nott 1997, 2003) · C_a 1.0 · 정지 마찰 0.8 · 동마찰 0.7. **직사각 바위 값**이다.
  - 결론: 운반 중 지배적인 힘은 항력과 마찰, 양력 · 관성은 작다.
- **Kennedy 외 (2020)** △: Nott 식이 비현실적으로 큰 파고를 낸다는 비판 — 문턱 식 자체를 쓰는 건 피하고 힘 항만 가져온다.
- **우리에게**: `b_struct` 에 들지 않는 잠긴 입자 (터널 지붕 아래가 아닌 떠 있는 덩어리 · 떨어져 나간 입자) 에만 항력 + 부력. 입자는 5 cm 구라 C_d 는 구 값 (~0.5, 고 Re) 이 맞다 — 바위 1.95 를 쓰지 않는다. 근거 문헌은 구현 전 확인.

### D-M4-3. 깊이 평균 모델의 국부 세굴 — 한계를 미리 안다 △ 초록
- Kajikawa 외 (초임계 흐름): 2D SWE + **말굽 와류 견인력 보정**이 원통 앞 세굴을 재현했으나 실험보다 덜 (초록). Santana & Escobar-Vargas (IAHR 2019): 2차류 매개변수화를 3D sedFoam 으로 보정. River Flow 2010: 깊이 평균 모델의 말굽 와류는 임시방편밖에 없었다 (저자).
- **우리에게**: 성 옆 세굴은 수축 흐름 (빨라진 유속) 만큼은 나오지만 **말굽 와류 세굴은 안 나온다** — milestones M4 "세굴" 기준은 "옆 · 뒤가 파이는가" 정도로만 보고, 깊이를 문헌과 비교하지 않는다. 보정은 필요해지면 그때 조사.

### D-M4-4. 입자 ↔ 높이장 전환 △ 초록
- **Leach & Marais**, 입자 지형 ↔ 높이장을 실시간으로 서로 바꾸는 GPU LOD (동적 물체 주변만 입자, 나머지 높이장) — 개념 증명. **Zhu 외 (2021, IEEE TVCG) Shallow Sand Equations**: 희박층 / 조밀층 높이장. **Su 외 (2023, SIGGRAPH)**: 모래 + 물 높이장.
- **우리에게**: system-design 의 "지면 = 격자, 위 = 입자" 분업과 같은 방향. 파괴 환원 (입자 → 격자 `b` 또는 `s`) 은 부피 보존만 지키면 된다.

### D-M4-5. 파도에 무너지는 모래성 — 직접 실험은 못 찾음
- 사구 절벽 축소 실험 (NSF par 10502704): backwash 때 윗 15 cm 에 **위로 향하는 공극수압 경사** → 유효 중량 감소 → 침식. 지하수 · 침투 (F 절) 와 연결.
- 젖은 모래 강도: 물이 넘치면 흘러 무너진다 — 우리 cohesion(W) 의 과포화 끝 (B 절) 이 그대로 쓰인다. **파도가 성을 적시는 것 = 결합 약화**가 하중보다 먼저일 수 있다.

### D-M4-6. 댐 붕괴 벽 충격 실험 — T4 하중 대조 자료 △ 요약 (2026-11-09)
- **Lobovský, Botia-Vera, Castellana, Mas-Soler, Souto-Iglesias (2014)**, J. Fluids Struct. 48, 407–434, arXiv 1308.0115. 수조 1610 × 600 × 150 mm, 저수 L 600 mm, 수문에서 하류 벽까지 1000 mm, H 300 · 600 mm 각 100 회. 벽 센서 z 3 · 15 · 30 · 80 mm (지름 4.2 mm, 20 kHz). 원문 앞부분 (4.2 절까지) ✓, 결과 표는 요약으로만 △.
  - H 300 첨두 압력 중앙값 (2.5–97.5 %): z 3 mm 91.4 (75–131) · 15 mm 57.5 (53–63) · 30 mm 43.8 (40–50) · 80 mm 30.2 (24–36) mb. 바닥 센서가 가장 크고 흩어짐도 크다 — 첨두는 통계로 봐야 한다는 저자 결론.
  - 수문 제거 0.069 s (중앙값). 시간 t* = t√(g/H), Froude 상사.
- **Ramsden (1996)** JWPCOE 122(3) 134–141: bore · 건조 바닥 서지의 벽 힘 — 원문 못 봄. 후속 연구: 힘은 동적 첨두 F1 + 준정적 F2 (벽 처오름 정수압) 두 봉우리 (ICCE 발췌 △).
- **우리에게**: 정수압 근사는 준정적 F2 쪽을 낸다. 동적 첨두 F1 은 작게 나오는 게 정상 — 대조는 "크기 차수 · 시간" 까지만, 계수로 맞추지 않는다.


### D-M4-7. 구 항력 계수 Cd(Re) · 잠긴 알갱이 부력 — T4 ② 근거 △ (2026-11-10)
- **Morrison (2013)** *An Introduction to Fluid Mechanics*, CUP, 식 8.83 (MTU 강의 자료 "Data Correlation for Sphere Drag" ✓ 상관식 형태): Cd = 24/Re + 2.6(Re/5)/(1+(Re/5)^1.52) + 0.411(Re/2.63e5)^−7.94/(1+(Re/2.63e5)^−8) + 0.25(Re/1e6)/(1+Re/1e6), Re 전 범위. Re 1e3 ≈ 0.48 · 1e5 ≈ 0.47 (제3자 계산 예시 △).
- 우리 입자: D 5 cm, 상대 속도 0.1–2 m/s → Re 5e3–1e5, Cd ≈ 0.4–0.5 (Newton 영역).
- 부력: 알갱이 부피 D³(1−n) 에 ρw g → 가속 g·ρw/ρs = 0.377 g (석영 2650). 수중 유효 무게 0.623 배. 잠긴 비율 = 수면 아래 입자 높이 / D.
- **우리에게**: 계수 없음, 상관식 그대로. 한계 — 겉 입자 가림 (hiding/shielding) 없음, 양력 없음, 수직 유속 없음 (얕은물 격자는 가로만).

### D-M4-8. 파괴 환원 판정 — T5 근거 (2026-11-10)
- D-M4-4 (Leach & Marais 입자 ↔ 높이장 LOD) 의 전환 원칙: 구조로 남을 이유가 없는 입자만 높이장으로, 부피 보존. 기준 수치는 문헌에 없음 — 계수 없이 이미 있는 상태로 판정한다.
- 우리 판정: 산 결합 0 (cohesion(W) 과포화 → BreakBondsCS 가 끊음, B 절) · 잠김 (T3 과 같은 판정) · 지면 접촉 (지면 λ > 0) · 깨어 있음. 부피 = D³ (격자 b 와 같은 공극 포함 부피, T4 ① 질량과 같은 정의), 둘레 꼭짓점에 이선형 무게 (정수 합 = 1, 보존).
- 한계: 덩어리째 잠기면 밑층부터 층마다 한 프레임씩 전부 격자로 간다 — 그 뒤 모양은 격자 사태 (안식각) · 소류사가 맡는다.

### D-M4-9. 반복 횟수 줄이기 — 블록 조기 종료 검토 (2026-11-15) ✗ 기각
- 후보 넷: ① 잔차 기반 블록 조기 종료 (직접 문헌 없음 — 문턱만 A-R7 의 불평형 비 10⁻³) · ② **Wang (2015), "A Chebyshev Semi-Iterative Approach for Accelerating Projective and Position-Based Dynamics", TOG 34(6)** — Jacobi 계열 GPU 가속, 반복 수 한 자릿수 감소. 대상은 탄성 제약이고 PBD 에선 "효과가 덜하다" 고 저자가 적음, 부등식 접촉은 밖 · ③ Macklin 2019 서브스텝 (C6, #28 에서 악화) · ④ Müller 2008 계층 PBD / MGPBD (2025) — 고정 메시 전제, 매 프레임 바뀌는 접촉망엔 안 맞음.
- ① 을 해 봤다 (m4-log #12): **반복당 보정이 작다 ≠ 수렴.** C7 Wang–Servin 의 "PGS 는 확산적으로 다가간다" 그대로 — 블록 안 반복당 Δλ 는 일찍 작아지지만 하중은 아직 아래로 전파 중이라, 건너뛰면 판이 처진다 (10⁻³: 40.1 → 36.5 cm). 10⁻⁴ 면 모양은 지키지만 46 s 에 건너뛰는 블록이 2 % 뿐.
- 그리고 깬 비용의 정체가 계산량이 아니다: 46 s 깬 블록 321 개에 반복 4.5 ms = 반복 60 × (색 8 + 결합 2) ≈ 600 디스패치 × 7.5 µs. **디스패치 · 배리어 지연이 바닥**이라 블록 일을 줄여도 안 준다.
- 남은 길: 디스패치 수 줄이기 (색 8 패스를 한 디스패치로 · 결합 패스 합치기) 또는 반복 수 자체 (② Chebyshev, 원문 먼저).

### D-M4-10. Chebyshev 반복 가속 — 원문 검토 (2026-11-16) ✗ 기각 (m4-log #17: 결합 터널 붕괴, 끊김 1.5배)
배경: 반복 비용 = 의존 디스패치 600 × ~7.5 µs (m4-log #16). 줄일 길은 반복 수뿐 → 수렴 가속.

**Wang 2015, "A Chebyshev Semi-Iterative Approach for Accelerating Projective and Position-based Dynamics", TOG 34(6)** — 원문 PDF 직접 읽음.
- 갱신 (식 21, 저완화 포함): q⁽ᵏ⁺¹⁾ = ω_{k+1}(γ(q̂⁽ᵏ⁺¹⁾ − q⁽ᵏ⁾) + q⁽ᵏ⁾ − q⁽ᵏ⁻¹⁾) + q⁽ᵏ⁻¹⁾. q̂ = 반복 한 번 결과. ω₁…ω_S = 1, ω_{S+1} = 2/(2−ρ²), 이후 ω = 4/(4−ρ²ω). γ ∈ [0.6, 0.9], S = 10 (Jacobi).
- ρ: 수렴률에서 추정 후 **손으로 조정** — 과대면 진동, 그때 낮춘다 (§5.1). 상태엔 둔감, 강성·총 반복 수엔 민감.
- **Gauss-Seidel 한 방향 + Chebyshev 는 발산 가능** (반복 행렬 복소 고윳값). 해법: 정방향·역방향 두 번을 한 반복으로 (대칭 GS) (§5.1).
- **PBD 에선 효과가 작아진다** (§5.3): Chebyshev 가 발산에 약해 이완 계수를 낮춰야 하고, 사면체 메시(3D 조밀 연결)에선 "덜 뚜렷" (그림 6b). 삼각형 메시에선 뚜렷.
- **접촉·마찰은 가속 루프 밖**: 충돌은 반복 끝에 따로 강제, 정지 마찰은 "매 반복에서 바르게 다루기 어렵다" → 서브스텝 끝에서 처리 (§6). 즉 부등식·마찰 제약에 Chebyshev 를 건 결과는 원문에 없다.
- Vivace (Fratarcangeli 2016, TOG 35(6), 색 칠한 GPU GS) 는 PDF 가 커서 못 읽음 — 검색 요약상 연성체 대상, 접촉 처리 미확인.

**우리 경우에 대한 판단**
- 우리 풀이 = 접촉(부등식) + 마찰(정지 포함) 이 주인 블록 GS, 3D 조밀 충전 → 원문이 효과를 보인 영역(탄성 메시, 접촉 밖)과 가장 멀다. 근거 있는 기대치는 "약간 빨라지거나, 진동". 60 → 30 회는 원문으로 뒷받침 안 됨.
- 비용은 작다: 블렌드를 기존 ApplyBondsCS (입자마다 한 번 도는 패스) 에 넣으면 **디스패치 추가 0**, 입자당 이전 위치 버퍼 1 개. 대칭 GS = 홀수 반복에서 색 순서 뒤집기 (비용 0).
- 실험 설계 (조정 아님 — 원문 절차): 대칭 GS 먼저 단독 확인 → ρ 를 0.9 부터 진동 날 때까지 올리고 그 아래로 고정, γ 0.9, S 10. 판정: 반복 30 에서 M0 #35 굴 · 28 800 판 높이 40.1 cm · 800 블록 부피를 반복 60 과 같게 지키는가.

### D-M4-11. swash 구조물 둘레 세굴 — 왜 쌓이기만 하나 (2026-11-17) △ 전부 초록·요약
배경: m4-log #20 — 판 둘레 30 cm 고리가 쌓이기만 함 (+6~14 cm, 최저 −2 cm).
- **기작**: 해안 정사각 구조물 단파 세굴 실험 (ISSMGE, Tonkin 외 2003 · Yeh 외 2001 인용) — **drawdown (되돌아 흐름) + 공극압 · 유효응력 감소**가 주 기작. 쇄파 원기둥 세굴은 비쇄파의 ~2.4 배 (Sumer 외 1992 인용). swash 원기둥 전용 실험 · 크기 대비 정량값은 못 찾음.
- **깊이 평균 모델의 약점**: XBeach 가 dune revetment 앞 세굴공을 못 냄 → 난류 이류 · backwash 난류 항 추가 제안 (ICCE 2014, journals.tdl.org/icce/article/view/7502). revetment 위 침식 과소예측 (TU Delft MSc 2011).
- **붕괴 재료가 발치를 메움**: XBeach avalanching — undercut 로 무너진 모래가 toe 로 공급, 뒤에 swash 가 옮김 (Roelvink 외 2009, Coastal Eng. 56, doi 10.1016/j.coastaleng.2009.08.006).
- 벽 인접 칸 퇴적 (벽 속도 0 · wet/dry 정체) 을 명시한 문헌은 못 찾음.
- **우리에게** (근거 순): ① T5 환원이 avalanching 공급과 같은 효과 — 둘레 증가분이 판이 녹은 부피인지 먼저 잰다 (환원량을 따로 추적해 빼기). ② drawdown · 공극압 기작 없음 (F 절 침투와 연결). ③ 벽 앞 난류 없음 — 구조적 과소예측, 알려진 한계. ④ 벽 쪽 수송 flux 0 처리 · ⑤ 수축 가속 부족 — 코드 · 속도장 확인 (추정).

### D-M4-12. 밑이 파인 젖은 모래의 붕괴 · 붕괴 블록 처리 (2026-11-18)
배경: m4-log #23 — 판 밑이 파이면 밑층은 내려앉아 제자리 환원, 밑이 빈 기둥 2–3 % 는 결합이 25 s 넘게 붙든다.
- **Erikson, Larson & Hanson (2007)**, Marine Geology 245, 1–19, doi 10.1016/j.margeo.2007.04.006 ✓ (Table 2a · 4, §5): 사구 높이 A 15.6–18.4 cm, 붕괴 때 노치 깊이 3.9–5.5 cm (≈ 0.25–0.35 A), bore 10–38 번째에 붕괴. 포화도 57–89 %, suction 2.1–2.7 kPa, 인장강도 (Pierrat & Caram 식) **0.74–2.05 kPa**. 8 회 중 6 회 보 (뒤 인장 균열 → 넘어짐 · 미끄러짐), 2 회 전단. 블록은 발치에 쌓여 노치를 줄인다.
- **Yumer 외 (ICCE 2014 초록)** ✓: 노치 뒤엔 보 붕괴가 많다. 내부 수위가 발치 위로 오르면 (VWC 0.30) 밑이 액상화돼 노치가 안 생긴다. 물이 빠지면 강도 회복 — swash 마다 켜졌다 꺼진다. 초기 몇 분은 slump 가 잦고 뒤엔 큰 bore 때만.
- **Pakpour 외 (2012)**, Sci Rep 2:549 ✓: 최적 물 ~1 %, 기둥 h_max ∝ R^(2/3). 잠기면 액체 다리가 사라져 약해짐. 인장 kPa 값은 없음.
- **XBeach avalanching** (문서) ✓: 경사 > wetslp 0.3 / dryslp 1.0 이면 즉시 연속체 재분배, 속도 상한 dzmax. 이산 블록 개념 없음. 블록 → 연속체 전환 시점의 정량 기준은 문헌에 없음.
- 포화 → 겉보기 점착 0 (UNSAT2018 #346 △): 우리 cohesion(W) 과포화 끝 (B 절) 과 일치.
- **검산** (내민 보 σ = 3ρgL²/t, ρ 1900): t 0.4 m 에서 L 23 cm → 7.4 kPa · 30 cm → 12.6 kPa. σ_t ≤ 2 kPa 면 L_max ≈ 12 cm (t 0.4) — Erikson 의 0.3 A 와 같은 차수. 우리 목표 σ_t 1.5 kPa (B-S2) 는 문헌 범위 안.
- **우리에게**:
  ① 23–35 cm 는 #23 에서 **세로 간극** 이지 가로 내민 길이가 아니다. 판 밑 작은 구멍 (사방 지지) 이면 버티는 게 맞다. 결합이 너무 센지는 **밑이 빈 영역의 가로 길이** 를 재야 판정 — 그다음 실제 내민 보에서 1.5 kPa 로 끊어지는지를 본다 (B-S2 검산 지표). 노치 깊이 문턱으로 결합을 자르는 규칙은 맞춤 (계수) 이라 쓰지 않는다.
  ② 환원은 문헌상 블록이 먼저 떨어지고 발치에서 나중에 재작업된다 → "멈춤" 을 순간이 아니라 **지속된 정지** 로, 그리고 위에 결합된 입자가 매달려 있지 않을 때로 늦추는 방향. 지속 시간 값은 문헌에 없음 — 계수 없이 정할 길 (예: 잠들기 판정 재사용) 을 설계에서 찾는다.

### D-M4-13. 입자 → 높이장 전환 시점 — 실시간 혼합 지형 (2026-11-18)
- **Berglund & Servin (2019/2020), agxTerrain Tech report v1.01**, Algoryx, algoryx.se/download/agxTerrain_tech_report.pdf ✓ §3.3.11: 터레인 위에 **멈춘** 입자를 solid 로 되돌린다 — 조건 = 접촉 속도 < 문턱 · 가장 가까운 active zone (도구) 까지 거리 > 문턱 · 두 조건이 **delay time 동안 이어짐**. 되돌린 뒤 swell factor · 평형 (§3.3.5). 날 밑 틈은 입자가 질량을 넘겨 일부러 메운다 (Fig. 11–12). active zone 밖 유동 질량은 바로 수직 투영.
- AGX API `TerrainProperties` △ (스니펫): merge 속도 문턱 · merge rate (점진) · 반경 비율 즉시 병합.
- **Holz, Azimi, Teichmann, Mercier (2013)**, ISARC ✓: 기준 없음, "비용 때문에 가능한 빨리 병합" 만.
- Holz, Beer, Kuhlen (2009) VRIPHYS △ 초록만 — 기준 미확인. 이른 / 늦은 전환의 artefact 보고는 못 찾음.
- **우리에게**: T5 개정안 (m4-plan) 의 "속도 문턱 아래 N 프레임 지속 + 지면 접촉" 은 AGX 의 contact velocity + delay time 과 같다 — 문헌 일치. "접촉 이웃도 조용" · "결합 0" 은 문헌에 없는 확장 (우리 결합 · 잠들기 C9 에서 옴). AGX 의 도구 거리 조건은 우리 안에 없음 — 우리 도구 (파기 = 격자, 쌓기 = 입자를 놓음) 는 놓은 입자가 바로 환원될 위험이 있을 때만 필요, 지금은 잔해가 파도 구역에 있어 생략.

## D-M5. 해변 표면 수분 — 젖은 띠 (2026-11-19 조사, realism-gaps B · surface-moisture.md)

### D-M5-1. 표면 수분 θ(z) · 마름 시간 · 어두워짐
- **Carsel & Parrish (1988)**, WRR 24(5) 755–769 ✓ (서지) · sand 행 θr 0.045 · θs 0.43 · α 0.145 /cm · n 2.68 · Ks 712.8 cm/d △ (2차 표 · 원표 미열람). van Genuchten θ(z) = θr + (θs−θr)[1+(αz)^n]^−(1−1/n), z = 지면 − 지하수면.
- **Namikas et al. (2010)** △ 2차: 표면 구역 포화 > 25 % · 중간 5–25 % · 건조 < 5 % (부피).
- **Brakenhoff et al. (2019)** ✓ 초록 (Sand Engine): 조간대 아래 30 % 는 지하수면이 지면 0.1–0.2 m 안 → 늘 포화. 만조선 위는 지하수면이 깊어 (비 없으면) 마름. 표면 수분은 지하수면 하강을 따라간다.
- **Schmutz & Namikas (2013)** ✓ 초록 (실내 기둥): 표면 수분이 지하수면 변화를 **30–100 분** (지하수면 지면 근처) ~ 240 분 (60 cm 아래) 늦게 따라간다 · 이력 (hysteresis) 뚜렷.
  - **우리에게**: 게임 시간 (분) 안에서 젖은 표면은 거의 마르지 않는다 → 물러난 뒤 τ_dry ≥ 30 분 (하한). 지금 임시값 20 s 는 100 배 이상 빠르다. 증발은 60 s 에 Δθ ~1e-4 → 무시.
- **Ångström (1925)** (Lekner & Dorf 1988 인용 ✓): 모래 알베도 마름 0.182 · 젖음 0.091 → **젖으면 약 1/2**. Twomey, Bohren & Mergenthaler (1986) Appl. Opt. 25, 431 ✓ (서지): 물이 낟알 사이를 채워 전방 산란 증가 → 어두워짐 (Zhang & Voss 2006 은 정량 불일치 보고).
- **Lobell & Asner (2002)** SSSAJ 66, 722 ✓ 초록: 반사율 ∝ 지수 감소, 포화도 Se 로 쓰면 토양 간 같은 꼴, **가시광은 낮은 수분에서 이미 포화** (SWIR 보다 먼저). 지수 계수는 원문 미열람 [미확인].
- **결정 근거 (설계에 쓸 것)**: θ_eq(z) = vG(Carsel sand) · 물 닿음/z ≤ 0 → θs · 마름은 τ 30 분 지수 이완 (Schmutz & Namikas 하한) · 알베도 배율 = 1 − 0.5·f(Se), f 는 가시광 빨리 포화하는 지수형 (계수 미확인 — 화면 판정 전 가정으로 표시).

### D-M5-2. 조석 경계 · 지역 조차 · exit point 분리 (2026-12-06, M5 조사, 서브에이전트 — 상세 [m5-tide.md](m5-tide.md))
- **경계 넣는 법** ✓ 매뉴얼: XBeach `zs0file`(t, zs) 시계열 · 바다 경계 `abs_2d` · `taper` 는 파 경계만. FUNWAVE `TIDAL_BC_GEN_ABS` = sponge 목표값을 **조석 + 선형 파 해**로. SWASH 는 WLEV, 파와 함께는 WEAKREFL 만. → 세 모델 모두 조석은 흡수 경계의 **기준 수위**, 파는 그 위. 조석 램프 없음.
- **조차**: Narrabeen 평균 대조차 1.3 m 반일주 ✓ (Turner 2016 Sci Data) · Honolulu MN 0.39 · GT 0.58 m 혼합 ✓ (NOAA) · 서귀포 M2 진폭 77.9 cm ✓ (김·이 1986, 대조차 미확정) · 서해 학암포 대조 6.5 · 소조 2.8 m △ (Bae & Sherman 2024).
- **물가 속도** (도출): 최대 aω/tanβ, 반주기 평균 R/(6.21 h·tanβ). Narrabeen 대조 tanβ 0.05 → 최대 6.6 · 평균 4.2 m/h. **system-design 의 "4.5 m/h" = 대조 · 완경사 평균.** 정조 ±30 분은 수직 2 cm → 안 보임.
- **분리 조건** ✓ (Cartwright 2006 식 6 ← Dracos 1963 · Turner 1993): v_EP = K sin²β / n_e. 우리 값 0.015 (tanβ 0.05) · 0.059 m/h (0.1) ≪ 조석 하강 0.33 m/h → 만조 후 ~5–22 분에 분리, 간조 seepage face 9–24 m (도출 상한). 단 이 식은 Torrey Pines 에 맞추려면 K/n_e ×8 필요, Boussinesq 수치해는 그대로 맞음 ✓ (Raubenheimer 1999).
- **검증 세트** ✓ 원문: Raubenheimer, Guza & Elgar (1999) Torrey Pines — K 7e-4 m/s, n_e 0.215, D 4.7 m, 경사 0.02/0.05, d50 0.23 mm, 진폭 0.5–1.0 m · 반일주 변동 ~100 m 육지 쪽에서 ~0 · seepage face 평균 10 m (±4.4) · overheight 전 구간. Nielsen 1990 Barrenjoey 값은 2차 인용에 이상값 → 원문 표 확인 전엔 쓰지 않음.
- **우리에게**: 경계 기준 수위를 SeaLevel(t) 로, 파는 위에 더함. 세션 시작 위상은 중조. 첫 확인 = 지금 침출 구현이 만조 후 분리 · 간조 seepage face 를 내는가 (Torrey Pines 파라미터로).

### D-M5-3. 증발 · 양지/그늘 — 1× 에서 무엇이 보이나 (2026-12-06, M5 조사, 서브에이전트 — 상세 [m5-evap.md](m5-evap.md), ✓ 는 전부 초록 수준)
- **잠재 증발 피크** (도출, FAO-56 ✓ 환산 · Penman): 맑은 여름 한낮 양지 **0.6–1.0 mm/h** (대표 0.8). 해변은 에너지 한계 지배 (공기역학항 15–25 %). "2–5 mm/day" 는 일평균 → 피크는 3–5 배. 60 s 증발 0.013 mm → D-M5-1 의 "60 s 무시" 는 맞다.
- **L_C** ✓ (Lehmann, Assouline & Or 2008 PRE): coarse 0.3–0.9 mm 90 mm · fine 0.1–0.5 mm 140 mm → 0.3 mm 모래 9–14 cm. 물 많은 모래는 1단계에서 L_C 깊이까지 물을 끌어올림 — **겉 1 cm 가 먼저 마르지 않는다.** 2단계 시작 증발률 **0.5–2.5 mm/day** ✓ (Shokri & Or 2011), 누적 ∝ √t △.
- **마르는 시간** (도출): 포화 1 cm 층 → W 0.1 최소 4.3 h. 펜듈러 벽 (W 0.1–0.3) 확산 건조 전선 2 mm: 양지 5–16 min · 그늘 12–37 min. 1 cm: 양지 2.2–6.5 h · 그늘 5–15 h. (가정 [미확인]: 펜듈러는 1단계 보급 거의 없음 · 양지 표면 ~40 °C.)
  - **판정**: system-design 의 "표면 건조 15–30 분" 은 **1–2 mm 피부층**이면 맞고 1 cm 면 틀림. "구조 약화 1–3 h" 는 양지 · 낮은 W · 건조한 바람이 다 겹친 하한.
- **방향성** (도출): 수직벽 직달 ∝ cos h·cos Δa — 한낮 (h 60°) 수평의 0.57 배, 아침·저녁 (h 30°) 1.7 배. 그늘 증발 ≈ 양지의 20–35 % (Penman 도출) · 현장 숲 토양 55 % △ · 물통 64 % △. 바람 세면 표면이 마르며 증발이 일찍 꺾임 ✓ (Shahraeeni 2012) — 해변에선 양지/그늘 차이가 바람보다 큼.
- **해변 현장**: 썰물 중 표면 수분 2.5–4 %/h (부피) 감소 ✓ (Egmond, Hydrology 2019) — 원인은 **지하수위**, 증발 아님. 증발만의 시간 상수는 못 찾음. 조각가 분무 주기 숫자 없음.
- **우리에게**: 입자 bulk W 는 세션 안에 거의 안 변함 → 표면 피부 W_s (색 · 겉 마찰, 분 단위) 와 bulk W (시간 단위) 분리가 문헌과 맞는 구조. 문헌 범위 안에서 키울 여지: E₀ 1.0 mm/h · 양지 Δρ_v ×2–2.5 · 초기 W 0.1 → 벽 1 cm 건조 ~2 h 가 한계. 그 이상은 문헌 밖 (milestones 는 timeScale 대신 증발 상수 · 세션 시작 조건 조정을 지시 — 계획 단계에서 결정).

### D-M5-4. swash mark · foam line · wrack line (2026-12-06, M5 조사, 서브에이전트 — 상세 [m5-swashmark.md](m5-swashmark.md))
- **정의** ✓ (Antia 1989, Geologie en Mijnbouw 68): 바다 쪽 오목 · 자주 교차하는 미세 둔덕, 모래 · 운모 · 조개 · 유기물. 간격 세립 완경사 2.5–6 m · 급경사 1.5–4 m, 교차각 90 % 이상 둔각 (평균 101–132°).
- **크기 · 기구** ✓ 초록 (Sallenger 1981 J. Sed. Petrol. 51): 세립 해변 높이 수 mm 이하 (표면장력으로 뜬 운모 · 조개), 조립 폭 10–30 cm · 높이 수 mm–1 cm. 처오름 최대 전진점에서 앞끝 입자류가 놓음.
- **침투** ✓ (Waddell 1976 SEPM): 지하수면 노출선 위 불포화부 = 침투로 되밀림 감소 → 퇴적 촉진. seepage face 에선 swash mark 가 안 생긴다는 직접 서술은 못 찾음 (가설). Emery & Gale 1951 은 J. Geology 가 아니라 **Trans. AGU 32: 31–36** (서지 정정, 원문 미열람).
- **거품과 구분** ✓ 초록 (Cooper & Jackson 2001 J. Geol.) · Pilkey 2004 ✓ 발췌: 젖은 동안 흰 선 = 거품 (꺼지면 기포 자국, 폭풍 거품은 회색 진흙 막). 마른 뒤 밝은 선 = swash mark. 검은 줄 = 되밀림 분급 중광물 층리 ✓ (Clifton 1969).
- **퇴적 규칙** ✓ 본문 (Davidson, Brenner & Pujara 2023, Flow 3:E35): 되밀림 중 **입자 위치 수심 0 → beaching**. 앞끝 (최대 처오름의 ~10 %) 에서 흐름 수렴으로 입자가 모임. 그래픽스 · 게임 학술 예는 없음.
- **wrack** ✓ (Pilkey 2004): 가장 낮은 줄 = 평상 고조선, 위 = 대조, 맨 위 = 폭풍. swash mark 는 그 아래 썰물 동안 여러 줄.
- **못 찾음**: 퇴적 두께 · 지속 시간 · 겹 수 수치 → 화면 판정만.
- **우리에게 (swash mark)**: debris 채널 1개 — 부유 농도 이류 (앞끝 수렴이 저절로 선을 만듦) · 수심 수 mm 아래로 떨어지면 바닥 debris 로 (불포화 칸 가중은 가설 표시) · 다음 swash 가 덮으면 재부유 (지속 시간 상수 불필요) · foam 채널과 분리 · 지형 아닌 알베도/노멀만.

### D-M5-5. 모래 속 수분 이동 · 수분-강도 · 마른 성 붕괴 시간 (2026-12-06, M5 조사, 서브에이전트 — 상세 [m5-unsat.md](m5-unsat.md), 계산 `m5-calc/` 1D Richards · Mualem–vG · Carsel sand)
- **중력 배수** (도출, 1D Richards): 지하수면 위 30 cm 포화 기둥 — 빠질 물 절반 ~30 min, 90 % ~6 h, 꼬리 수 일. 초기 τ ≈ H·Δθ/Ks ≈ 15 min. 평형 Se(z): 10 cm 0.44 · 20 cm 0.16 · 30 cm 0.084 · 50 cm 0.036.
- **모세관 상승** (도출, 배수 곡선): Se > 0.5 띠 5 min 4.8 cm · 1 h 8.2 cm · 평형 ~9 cm. 이력 때문에 실제는 절반쯤일 수 있음 [미확인]. 0.3–0.6 mm 모래 칼럼 실측 ~15 cm △.
- **D(Se)** (도출): Se 0.05 6.5e-9 · 0.5 1.2e-6 · 0.98 6e-5 m²/s — 다섯 자릿수. 입자 그래프 Q = K_ij·Δ(z−ψ)/d 는 K 산술평균 · Se ≤ 0.98 클램프 · 서브스텝/암시적 필요 (그래픽스 출처 없음, 도출).
- **그래픽스**: Rungjiratananon et al. 2008 ✓ 원문 — 문턱 초과분을 k_p 로 이웃에 나눔, 중력 배수 · 건조 없음 (건조 미구현 명시). Lenaerts & Dutré 2009 서지만.
- **흡입응력** △ (Lu & Likos 2006 · Lu, Godt & Wu 2010, 식은 학위논문 경유): σs = Se·ψ → 우리 vG 로 최대 0.44 kPa (Se 0.57), 반값 이상 Se 0.064–0.967, 낮은 쪽 Se^0.40 로 완만 → **이 모델만으론 "갑자기" 안 나옴.**
- **실측 인장강도**: Lu, Wu & Tan 2007 ✓ 초록 최대 0.89–1.45 kPa · Jindal 2016 ✓ (York 석사, D60 0.40 mm) S 5–25 % 급증 · ~50 % 평탄 · S 45 % ~1.0–1.2 kPa, 밀도 민감 · Richefeu 2006 ✓ arXiv w ≈ 0.03 (S ≈ 11 %) 에서 ~0.6 kPa 포화 · Pakpour 2012 ✓ 최적 부피분율 ~1 %, ~0.2 % 아래 다리 없음 △ · Halsey & Levine 1998 ✓ 낮은 수분 꺾임은 표면 거칠기 길이가 정함.
- **★ W 축 정의**: vG Se = 0 은 S = 10.5 % (θr) 로 **마른 모래가 아니다.** 강도 꺾임 (S ≲ 5 %) 은 vG Se < 0 영역 → 입자 W 와 cohesion(W) 의 축은 **포화도 S (또는 θ)** 로 정의해야 함. Se < 0.05 직접 측정은 못 찾음.
- **배수만으론 안 무너짐** (도출): 평형 꼭대기 Se 0.084 (S 18 %) σs 0.24 kPa — 포화 (0.14 kPa) 보다 오히려 강함.
- **증발 붕괴 시간** (도출): 지름 20 × 높이 30 cm 기둥 θr 위 물 1.27 L = 5.8 mm 깊이 → 5 mm/day 1.2 일 · 15 mm/day 가정해도 ~9 h. 60 min 세션엔 표면 ~3 mm 껍질만 (꼭대기 K 0.35 mm/day 라 안쪽 보충 못 함). D-M5-3 과 같은 결론.
- **"버티다 갑자기" 의 출처** (도출): 강도 곡선 모양이 아니라 **하중 여유**. 30 cm 기둥 바닥 응력 ~5.6 kPa, σt 1 kPa 로 Mohr–Coulomb 버티는 높이 ~15 cm → 강도가 2 배만 떨어져도 문턱을 넘음.
- **우리에게**: 배수 · 모세관 상승은 1× 그대로 (분~시간, 세션 안에 보임). 증발은 표면 껍질 + 별도 결정 (D-M5-6). cohesion 꺾임은 S 0.02–0.1 쪽.

### D-M5-6. 종합 — 1× 실시간에서 "마른 성이 무너짐" 이 문헌 안에 있는가 (2026-12-06)
- D-M5-3 · D-M5-5 두 독립 계산이 같은 답: **1× 에서 증발로 인한 성 붕괴는 세션 (20–60 min) 밖** (최소 ~2 h, 보통 9 h–1 일). 세션 안에 보이는 건 표면 1–3 mm 피부층 건조 (색) · 배수 (분) · 모세관 상승 (분) · 조석 물가 이동 (중조 시간당 수 m).
- system-design §시간의 "표면 15–30 분 건조 · 구조 약화 1–3 h" 중 앞은 피부층으로 맞고, 뒤는 문헌 하한 겨우 → **milestones M5 검증 "마른 성이 관찰 가능한 시간 안에 무너짐" 은 1× 물리로는 통과 못 함.**
- 선택지 (계획 단계에서 사용자 결정): ① 증발 계수만 과장 (milestones 지시 "증발 상수 조정" — 조석 · 지하수 길이 스케일은 그대로 보존됨, timeScale 과 다름) ② 세션 시작 조건 (이미 반쯤 마른 성 · 오후 시작) ③ 검증 기준을 "피부 건조 · 양지 먼저 하얘짐" 으로 바꾸고 붕괴는 파도 · 배수 · 과포화 쪽에 맡김.

### D-M5-7. E2 지하수 검증 기준 — Raubenheimer, Guza & Elgar (1999) 원문 정독 (2026-12-09)
Raubenheimer, Guza & Elgar (1999), "Tidal water table fluctuations in a sandy ocean beach", WRR 35(8):2313–2320, doi 10.1029/1999WR900105 ✓ 원문 (WHOI Publications/063.pdf, 스캔본 — Windows.Data.Pdf 로 쪽 그림 변환해 읽음, 로컬 `Docs/research/pdf/063.pdf`).
- **현장 (§2 · Fig. 1)**: 1996-09-18 ~ 10-14, 27 일, 매설 압력계 22 개 (2 Hz). x 는 **육지 쪽 +**, x = 0 은 단면과 실험 평균 해수면의 교점. 조간대 −40 ≤ x < 39 m, 평균 경사 ~0.03 (x > 0 은 0.05, x < 0 은 0.02). 단면 변화 < 10 cm. 연안 파고 40–90 cm, 주기 8–20 s, 비 없음.
  - 단면 (Fig. 1b, 그림에서 읽음 △): x 100 → 50 m 는 z ≈ +2.0~2.3 m 거의 평탄 (berm), x ≈ 40 m 부터 내려가 x = 0 에서 0, −50 m 에서 ≈ −1, −150 m 에서 ≈ −3.5.
  - 층: 고운~중간 모래 2–4 m (d50 0.23 mm, 공극률 37 %, K 0.07 cm/s) / Scripps 층 ~1 m (d50 0.15 mm, 33 %, K 0.03 cm/s) / Ardath Shale (K 0.0005 cm/s, 불투수 취급). Shale 상면 ≈ −3.8 m (x 100) → −2.5 (x ~40, 볼록) → 바다 쪽 −3.6 (미측정 점선). 센서는 전부 Scripps 층 위, 대부분 z ≈ −1 m 줄.
  - 평균 지하수위 (Fig. 2a): 전 구간 > MSL, 육지 쪽으로 증가 — x 98 m ≈ 150–160 cm, 60 m ≈ 100–140, 39 m ≈ 80–140 (조석 따라). 이유: 내륙 수원 + 비선형 overheight.
  - 모세관 끝은 수면 위 ~50 cm (장력 측정) — 조석 주기에는 영향 작다고 봄 (Barry 1996 · Li 1997 인용).
- **모델 (§3)**: 식 (4) 비선형 Boussinesq ∂η/∂t = (K/n_e) ∂x[(D(x)+η) ∂xη] 와 식 (5) 선형 (D 일정). 중심차분 + RK4.
  - 바다 경계 (6): η(x_s, t) = z_s — **물가 위치 · 높이에 수두 고정** (seepage face 는 경계 육지 쪽에서 저절로 생김). 물가 = 10 분 평균 수심 < δs 인 가장 바다 쪽 점, outcrop = 지하수가 모래면 아래 δw 이내인 가장 육지 쪽 점, **δs = δw = 2 cm** (1–5 cm 에 둔감). 물가 시계열은 저역 (f ≤ 0.11 /h) — 전 대역 (≤ 3 /h) 과 결과 비슷.
  - 육지 경계: **x = 250 m 에 Dirichlet, 수두 MSL + 2.55 m** (변동은 거기서 무시할 만큼 작음). 수두 ±40 % → seepage face 폭 +8 % / −5 %, 최대 물가 육지 쪽 진폭 −14 % / +14 %.
  - 바닥: 비선형 모델은 shale 상면 D(x), 선형은 z = −3.5 m 평면 · **D = 4.7 m** (시공간 평균 지하수 높이). K = 7e-4 m/s 고정, **n_e = 0.215 는 비선형 모델 최소제곱 맞춤** (결과는 K/n_e 에만 의존). 초기값 = 시작 시 관측 (센서 밖은 cubic spline 외삽).
- **결과 (§4)**:
  - 27 일 평균 오차 < 10 cm (가장 큰 건 **조간대 평균 수위 과소**), 평균 뺀 표준편차 < 4 cm (선형) · < 3 cm (비선형). → 앞서 이 문서 1931 줄의 "overheight 과소 — 침투 · 모세관 생략 탓" 은 원문에 없는 원인 귀속 (원문은 원인 언급 없음).
  - 진폭 · 위상 (Fig. 5, x = 46 m 기준, 그림에서 읽음 △): 25 h 진폭 x 0–20 m 에서 ~10 cm → x 95 m 에서 ~0.3 cm. 8 h 진폭 x 20 m 에서 ~5 cm → 95 m 에서 ~0.03 cm. 위상 지연 25 h: x 95 m 에서 ~+150°, 8 h: ~+250°.
  - **파수 (Fig. 8 · 식 3)**: k = √(n_e ω / 2KD). 관측 k_R · k_I ≈ 식 (3) — 25 h ≈ 0.05, 12 h ≈ 0.068, 8 h ≈ 0.083, 6 h ≈ 0.095 m⁻¹. 계산 확인: M2 (12.42 h) 에서 √(0.215·1.405e-4 / (2·7e-4·4.7)) = **0.0678 m⁻¹** (L = 14.8 m). 관측은 k_R 이 k_I 보다 약간 큼 (변하는 대수층 두께 탓, 비선형성 아님).
  - **seepage face (Fig. 7)**: 관측 평균 폭 10 m. 비선형 모델 예측 차 0.3 ± 4.4 m, 선형 −1.8 ± 4.3 m (outcrop 을 너무 바다 쪽에 둠). 간조 때 물가는 x ≈ −20~−27 m, outcrop 은 x ≈ 0~+5 m.
  - **평면 경사 0.031 에선 seepage face < ~1 m** (단면 그대로의 1/10). 그래도 x > 39 m 의 진폭 감쇠 · 위상 · 왜도 · 비대칭은 평면/실단면 차 < 1 · 1 · 3 · 6 %. Dracos/Turner 식은 K/n_e 를 8 배 키워야 맞음. seepage face 폭은 육지 경계 수두에 민감.
  - 왜도 · 비대칭 (Fig. 6): 조간대를 지나며 커져 berm 근처 (x ≈ 20–35 m) 최대 (~1.0 · ~0.7), 육지 쪽으로 감소. 원인 = 큰 물가 수평 이동 (ε = kA cotβ ≥ 1), 유한진폭 (μ = A/D ≈ 0.2) 아님.
- **해석 해 (§1, Nielsen 1990 인용 — 원문에 식 그대로 ✓)**:
  - 식 (1), O(μ): η = A cos(ωt − kx) e^{−kx} + (μA/4)[1 − e^{−2kx} + cos(2ωt − √2kx) e^{−√2kx} − cos(2ωt − 2kx) e^{−2kx}] → 육지 쪽 평균 overheight → **μA/4 = A²/(4D)**.
  - 식 (2), O(ε): η = A cos(ωt − kx) e^{−kx} + εA[1/2 + (√2/2) cos(2ωt + π/4 − √2kx) e^{−√2kx}] → 평균 overheight **εA/2 = kA² cotβ / 2**.
  - Torrey Pines 대입 (계산): A 0.75 m · D 4.7 · k 0.068 · cotβ 33 → μ항 3 cm, ε항 ~63 cm (ε ≈ 1.7 이라 섭동 범위 밖 — 크기만 참고).
- **우리 E2 에 주는 것 (판단)**:
  1. **해석 시험 (먼저)**: 고정 수두 경계 η(0,t) = A cos ωt, D 일정, 경사 없음 (수직 벽) → 진폭 e^{−kx} · 위상 kx 를 식 (3) 으로 판정. 원문 수치해가 식 (3) 과 < 1 % — 우리 목표도 같은 수준 (격자 해상도 L/Δx 따라).
  2. **Torrey Pines 시험**: 원문 모델은 물가에 수두를 박지만, 우리는 SWE 바다가 Green–Ampt 침투 · 침출로 지하수와 이어짐 → 같은 조건 (경계 수두 고정) 은 아니고 **우리 결합 방식 자체를 시험**하는 것. 필요한 것: D (또는 바닥 z) 지정 Init 옵션 (지금 min bed − 1 m 하드코딩), **육지 쪽 고정 수두 경계** (원문 250 m · +2.55 m — 격자를 250 m 까지 안 늘리면 같은 기울기로 가까운 곳 수두를 줘야 함 △), 굵은 셀.
  3. 판정 항목: 반일주 k (0.068 ± ~10 %) · x 98 m 진폭 ~0 · 평균 수위 > MSL · 간조 seepage face (실단면 10 ± 4 m, 평면 0.031 이면 < 1 m — **우리 단면이 평면이면 10 m 가 아니라 ~1 m 가 맞는 답**).

## D-M6. 스워시 육지쪽 수송 — 가속도 위상 앞섬 (2026-11-20 조사, realism-gaps A · onshore-transport.md · m3-log #41)

### D-M6-1. Nielsen 위상 앞섬 · 가속도 항
- **Nielsen (2002)**, Coast. Eng. 45(1) 53–60, DOI 10.1016/S0378-3839(01)00036-9 ✓ (서지 · 초록 2차): 오름물이 내림물보다 모래를 잘 나르는 것은 **급가속하는 오름물에서 같은 속도에 바닥 전단이 더 크기** 때문. MPM 에 전단 위상 앞섬을 넣음 (Puleo 2003 서론 ✓ 본문 추출).
- **Nielsen (2006)**, Coast. Eng. 53(9) 749–758 ✓ 초록: 가속 비대칭 sheet flow 자료로 **최적 φτ = 51°**, streaming 자료에도 맞음.
- 식 꼴 △ (원문 미열람, 2차 서술 ✓ "U 와 dU/dt 의 합"— Chen et al. 2017 PLoS ONE): u*(t) = √(f/2)·[cos φτ · u(t) + sin φτ/ω_p · du/dt]. 계수 정확형 [미확인 — 기억].
- **Puleo et al. (2003)**, JGR 108(C11) 3350 ✓ 본문: Bailard 부유사 + 가속 항 k_a 회귀 9.3 ± 4.9 (오름 9.7 ± 3.7 · 내림 5.0 ± 3.7) → 오차 13 % (오름 35 %) 감소. 오름물 전면 육지쪽 가속 ~0.5 m/s² 가 탄도 모델에 없음.
- **약점**: Othman et al. (ICCE 2014 △ 본문) — 댐 붕괴 실험에서 Nielsen 2002 예측 나쁨 (오름물 압력경사 부호가 반대). Chen 2017: D 커지면 f 커져 φ 가 비현실적으로 큼.
- **Hoefel & Elgar (2003)** Science 299 ✓: 쇄파대 사주 이동 (가속 비대칭) — 스워시가 아니라 참고만.
- **우리에게**: 우리 MPM 은 순간 u 만 쓴다 (SandGrid.usf SedQCS). φτ = 51° (Nielsen 2006 ✓) · ω_p = 2π/T_p (입력 파) 로 θ 의 속도를 u_eff 로 바꾼다. 맞춤 계수 없음. 부유사는 그대로 (Puleo k_a 는 오차 범위가 커서 안 씀).

### D-M6-2. XBeach 스워시 수송 (Nielsen 소류사 + Bagnold 부유사 · bore 난류) — 식 확인
- **van Rooijen, Reniers, van Thiel de Vries, Blenkinsopp, McCall (2012)**, "Modeling swash zone sediment transport at Truc Vert beach", ICCE 2012, icce-ojs-tamu.tdl.org/icce/article/view/6816 ✓ **본문 추출**:
  - 식 (4) q_b = 12 [max(θ' − θcr, 0)]·u*·√... (MPM-Nielsen 꼴, θcr 0.05) · 식 (5) θ' = (u*² + k_b)/(ΔgD50) — **쇄파 난류 k_b 가 θ 에 더해짐**.
  - 식 (6) **u* = √(0.5 f_2.5)·(cos φ_t·u + sin φ_t/ω_p·∂u/∂t)** ✓ (D-M6-1 의 [미확인] 식 꼴 확인됨). f_2.5 = Swart (1974) 식 (7), 거칠기 2.5 D50.
  - 식 (8) **가속도 = 이전 스텝 차분 + 수치 안정용 이동 평균 T_a 0.5 s** — 우리 저역 통과 (#42) 와 같은 처방, 문헌 근거 생김.
  - 식 (9) 경사 보정 Fredsøe & Deigaard (1992), tan φ 0.3.
  - 부유사 식 (10) Galappatti & Vreugdenhil · T_s = max(0.05 h/w_s, 0.2 s) · 식 (12) c_eq = ε_s/(g w_s n_p)·(k_b·E_d + c_f u²)^{3/2}·|u| 꼴 (Roelvink & Stive 1989 Bagnold 형) [식 렌더 깨짐 — 정확한 지수 원문 확인 필요]. 난류 k_b 는 수면 경사 > 임계 경사면 생성, 바닥까지 지수 감쇠 (Reniers et al. submitted) → **오름물 농도가 높아져 육지 쪽 수송 증가**.
  - Table 1: C 55 · E_d 0.01 · ε_s 0.01 · **φ_t 28°** · T_a 0.5 s · θcr 0.05 · tan φ 0.3.
  - 결과: 퇴적 조석 (너울) · 침식 조석 (풍파) 모두 "합리적" 재현, 단 퇴적 조석에서 런업 과소 → 퇴적이 8 m 바다 쪽으로 밀림.
- **우리에게**: ① φ: 51° (Nielsen 2006 sheet flow) vs 28° (Truc Vert swash 적용) — 둘 다 문헌, swash 적용례는 28°. ② 우리 부유사는 C_eq 가 |u| 만 (XBeach 식 87–88, k_b 뺌) → **bore 난류 k_b 가 빠져 오름물 부유가 약하다** — #43 의 "부유사가 swash 를 깎음" 과 들어맞는 후보. k_b 생성 식 (Reniers et al.) 원문 확인 필요.

### D-M6-3. 바닥 난류 k_b — XBeach 식 (2026-11-20)
- **XBeach 매뉴얼** (xbeach.readthedocs.io/en/latest/xbeach_manual.html) ✓ 본문: 식 30 k_b = k/(exp(h/H_rms) − 1) (Roelvink & Stive 1989) · 식 31 wave_averaged k_b = k̄_s/(exp(h/L_mix) − 1) · 식 32 bore_averaged ×(T_rep/T_bore) · 식 33 **k̄_s = (D_r/ρ)^{2/3}** (Battjes 1975) · 식 34 L_mix = √(2E_r T_rep/(ρ c)) · 식 92 u_rms,2² = u_rms² + 1.45 k_b → 식 105 C_eq 에 들어감. nonh 쇄파 판정 dη/dt 기준 maxbrsteep 0.6 · secbrsteep 0.3.
- van Rooijen 2012 식 12 (Bagnold 형) — 추출 깨짐, **β_d k_b^{3/2} + c_f|u|³ 꼴 추정 [미확인]**, β_d 0.01.
- Reniers et al. (2013, 난류 균형) · Roelvink & Stive (1989) 원문 미열람.
- **우리에게**: 우리 식 (SusCS) 은 XBeach 식 105 의 u_rms 없는 꼴 → 식 92 처럼 **속도² 에 1.45 k_b 를 더하는 것** 이 가장 작은 변경. k_b 원천은 bore 의 국소 에너지 소산 D (우리 쇄파 처리에서 얻을 수 있는지 확인) → k_s = (D/ρ)^{2/3}, 바닥으로 exp 감쇠 (L_mix ≈ h 근사는 가정).

### D-M6-4. XBeach 기본값 · Truc Vert 2008 기준 (2026-11-21)
- **XBeach input_parameters** (xbeach.readthedocs.io/en/latest/input_parameters.html) ✓ 표: eps 0.005 m (젖음 판정) · hmin 0 (Stokes drift 문턱, 수송 문턱 아님) · hswitch 0.1 · dryslp 1.0 · wetslp **0.15** (매뉴얼 본문 0.3 과 불일치) · facsl 1.6 · Tsmin 0.5 · cmax 0.1 · turb wave_averaged · lwt 0 · betad 1.0 · turbadv none · maxbrsteep **0.4** (본문 예 0.6) · morfac 1 · morstart 0.
  - **얇은 물 전용 소류사 문턱 없음** — eps 만. → 우리 2 cm 는 XBeach 에 대응값 없음 (eps 5 mm 가 가장 가까움).
  - **바다 경계 모래: 모든 경계 Neumann (경계 수직 기울기 0)** ✓ 매뉴얼 본문 — 우리 "열림" (#37) 이 XBeach 와 같다. swash 에 morfac 경고 없음 · nonh 사질 지형은 "extensively validated 아님".
- **Truc Vert 2008** (van Rooijen 2012 ✓ 본문): HT5 너울 Hs 0.82 m · Tp 11.3 s → swash **약 +5 cm/조석, 육지쪽** · HT6 풍파 Hs 1.5 m · Tp 4.7 s → **약 −15 cm, 바다쪽**. D50 0.3 mm (현장 0.2–0.7). 경사 ~1:15 △ (Incelli 2015 요약만).
- **Blenkinsopp et al. (2011)** Coast. Eng. 58(1) 28–44 ✓ 초록: swash 이벤트 순수송 대부분 < ±50 kg/m, 평균 O(±1 kg/m), 드물게 수백 kg/m · 육지/바다 이벤트 수 거의 같음 · 큰 수송은 아래 swash.
- **우리에게**: E1 너울 조건 (Hs 대략 0.8–1, Tp 12) 은 HT5 와 비슷 → 목표 = 한 조석 (~6 h) swash **+수 cm**. 우리 900 s × morfac 10 = 2.5 h 상당에서 −1 m²/m (최저 −22 cm) 는 방향·크기 모두 어긋남.

### D-M6-5. NSWE 충격파 = 쇄파 bore — 소산을 k_b 원천으로 (2026-11-21, swash 안쪽 격자에 쇄파 판정 없음 · m3-log #46)
- **Bonneton, Barthélemy, Chazel, Cienfuegos, Lannes, Marche, Tissier (2011)**, "Recent advances in Serre–Green Naghdi modelling…", Eur. J. Mech. B/Fluids 30, 589–597 ✓ 본문 (david-lannes.perso.math.cnrs.fr/wp-content/uploads/2019/01/bbcclmt.pdf): NSWE 는 쇄파를 **충격파로** 표현하며 inner surf · swash 의 비선형 변형을 잘 기술. 충격파 = 쇄파 앞면의 수학적 대응. Hibberd & Peregrine (1979) bore 처오름 · Kobayashi (1989) 주기 쇄파 · **Bonneton (2007) 1D NSWE 충격파 모델의 에너지 소산 예측 분석**.
- **Tissier, Bonneton, Marche, Chazel, Lannes (2012)**, "A new approach to handle wave breaking in fully non-linear Boussinesq models", Coast. Eng. ✓ 본문 (…/papiercoastal.pdf): 쇄파 앞면에서 분산 항을 끄고 NSWE 로 → **에너지 소산은 충격파 이론이 암묵적으로 계산**; "NSW models, with shock-capturing schemes, can accurately reproduce broken wave dissipation and swash oscillations **without any ad hoc parametrization**" (Bonneton 2007 · Brocchini & Dodd 2008 · Kobayashi 1989 · Marche 2007).
- **Bonneton (2007)** Ocean Eng. 34(10) 1459–1471, DOI 10.1016/j.oceaneng.2006.09.002 — 초록 (2차) 만, 원문 미확보. 해석적 bore 소산 식 (D = ρg(Δh)³/(4h₁h₂)·… 꼴) 은 [미확인 — 검증용으로만].
- **우리에게**: 안쪽 격자 (KP07 충격파 포착) 의 수치 에너지 손실 = 물리적 bore 소산 (문헌이 이 동일시를 지지). → 칸별 에너지 수지 잔차 D = −(∂E/∂t + ∇·F_E), E = ½ρ(gη² + h|u|²) 꼴, F_E = ρ hu(½|u|² + gη) 를 측정해 k_s = (D/ρ)^{2/3} (XBeach 식 33) → 바닥 k_b (식 30/31). 새 계수 없음 (L_mix 근사는 가정 표시). 검증: 단일 bore 에서 D 를 해석 식과 비교 (원문 확보 시).

### D-M6-6. 식 12 확인 · L_mix · bore 난류 효과에 대한 반증 (2026-11-21)
- **van Rooijen 2012 식 12 ✓ (PDF 이미지로 확인)**: c_eq = ε_s/(g w_s h Δ n_p) · (β_d k_b^{3/2} + c_f|u|³), ε_s 0.01 · **β_d 0.01 ("calibration factor")**. → (… )^{3/2} 꼴 아님 (D-M6-2 정정). Bagnold 계열이라 우리 부유사 (XBeach 식 105 계열) 와 다름 — 우리엔 같은 계열인 XBeach 식 92 (u² + 1.45 k_b) 가 일관. 식 8 은 상자 평균 ∫_{t−Ta}^{t}, 식 9 경사 보정 cos β (1 − sign(u) tan β/tan φ).
- **L_mix**: swash bore 용 값 · 식은 못 찾음. XBeach 식 34 는 roller 에너지 기반 (우리 안쪽 격자엔 roller 없음). Reniers 난류 균형도 "지수 감쇠" 서술만 (Twente MSc 2020 요약 △). → L_mix = h 는 **가정** 으로 유지, 민감도 확인 대상.
- **반증 후보 △ (검색 요약만, 본문 미열람 — TU Delft · Twente MSc 논문)**: nonh XBeach 에 bore 난류를 넣어도 swash 부유 농도 예측이 **개선되지 않았고**, XBeach 가 **평균 해면 위 침식을 과대 예측** — 우리 증상과 같다. Mancini (2021, Nottingham PhD) 도 쇄파 난류를 넣었으나 사주 발달 재현 실패. 원문 접근 막힘 (403/HTML).
- **우리에게**: k_b (방법 ②) 는 문헌상 효과가 불확실 — 넣기 전에 기대치를 낮춘다. swash 침식 과대는 XBeach 계열의 알려진 한계일 수 있다.

### D-M6-7. swash 유체 기준 실험 — Kikkert dam-break (2026-11-22)
- **Kikkert, O'Donoghue, Pokrajac & Dodd (2012)**, Coast. Eng. 60:149–166, DOI 10.1016/j.coastaleng.2011.09.006 ✓ 본문 (CC BY, aura-test.abdn.ac.uk/handle/2164/5607): 수조 20 × 0.45 m · 저수조 983 mm (내부 길이), **h_d 0.60 m · 앞 h0 0.062 m** · 게이트 → 초기 물가선 4.82 m · **경사 1:10** · 조도 d50 1.32 / 5.4 / 8.41 mm (불투수). 측정 x = 0.072 · 0.772 · 1.567 · 2.377 · 3.177 m (경사 따라). bore 물가 도달 ~2 s · **최대 처오름 4.52 m (1.3 mm) / 4.12 / 3.95 m, t ≈ 5.5 s** · 흐름 반전 5–6 s (높을수록 늦음). 오름 최대 (bore 도달 순간, 깊이평균 > 2 m/s) > 내림 최대 · x 0.772 내림 최대 −1.8 m/s · **c_f ≈ 0.01**, 내림 c_f 가 오름보다 약간 큼. 위치별 h(t) · u(t) 는 Fig. 7 · 12 (디지타이즈 필요).
- **Kikkert et al. (2013)**, Coast. Eng. 79:42–56 ✓ 본문: 같은 장치, bore 높이 ~0.25 m · 속도 ~2.0 m/s. **투수 gravel**: 처오름 3.0 m (불투수 4.0) · x 2.377 내림 최대 0.8 m/s 작음 · 내림 지속 거의 0. 투수 sand 1.3 mm: 처오름 4.3 m. → **침투가 내림물을 짧고 약하게**.
- O'Donoghue et al. (2010) 원문 미확보 (구판 장치). Masselink & Hughes (1998) 초록: Bagnold 수송 계수 오름 ≈ 내림 × 2. Puleo & Holland (2001) c_f 오름 0.005–0.01 · 내림 0.01–0.03 [2차]. Hughes & Baldock (2004): 모델이 오름/내림 지속 비를 과대 예측 [미확인].
- **우리에게**: 같은 조건 (1:10, h_d 0.6, h0 0.062, c_f 0.01) 을 안쪽 격자 단독으로 재현 → 처오름 4.5 m · 5.5 s · 반전 시각 · 위치별 오름 / 내림 최대 속도 비교. 공개 데이터셋 없음.

### D-M6-8. Kikkert 2013 투수 해변 물성 (2026-11-22)
- **Kikkert et al. (2013)** ✓ 본문: 해변 전체가 퇴적물 · 끝 게이트에서 10.8 m (구멍판) · **초기 지하수면 = h0 (0.062 m), 그 위 불포화** · 둑 (weir) 이 해변 끝 0.5 m 뒤에서 수위 유지 · 반복 사이 배수 회복 sand 60 분 · gravel 6 분 · 물성 (Forchheimer 계수) 은 Steenhauer et al. (2011, JGR, DOI 10.1029/2010JC006789) 참조 — "gravel 이 sand 보다 한 자릿수 더 투수". **모래 해변에서 습윤 전선 아래 공기가 갇혀 압력 상승 → 침투 감소 · 물가 근처 역류** (우리 모델엔 공기 없음).
- **Desombre et al. (ICCE 2012, THETIS)** ✓ 본문 (icce-ojs-tamu.tdl.org/icce/article/view/6686), Steenhauer 2011 물기둥 실험 적합: **gravel 8.5 mm** — i = a v + b v², a 4.1 s/m · b 383 s²/m² · 투수율 k 2.49e-8 m² (→ K ≈ kg/ν ≈ 0.24 m/s) · 공극률 0.3. 강한 비 Darcy (v 0.1 m/s 에서 bv² ≈ 9 av).
- **sand 1.3 mm 계수 미확보** (Steenhauer 2011 원문 필요).
- **우리에게**: 우리 침투는 Darcy + Green–Ampt (Forchheimer · 공기 없음). gravel 비교는 식 자체가 달라 부적합, sand 는 계수 미확보 + 공기 효과로 오염. 실제 해변 (0.3 mm, K ~1e-4–5e-4) 과도 다른 영역.

### D-M6-9. 침투 · 침출이 swash 수송 방향에 주는 영향 (2026-11-22)
- **Butt, Russell & Turner (2001)**, Coast. Eng. 42, 35–52 ✓ 본문 (uol.de/…/Butt_etal_swash_infiltration_CoastEngin_2001.pdf): 침투 · 침출은 (i) 물 부피 감소 (고전 기작 — Grant 1946, 거친 해변) (ii) 침투력 (유효 무게) (iii) 경계층 두께 변화 로 작용. 자연 해변 실측 기반 수정 Shields: **한 swash 주기에 오름 수송 −10.5 % · 내림 +4.5 %** (침투 안정화가 우세 → 바다쪽). 영향이 바다쪽 ↔ 육지쪽으로 바뀌는 **임계 입경이 있고 마찰계수 추정에 매우 민감**. Nielsen (1998): 석영 d50 ≈ 0.58 mm 이하면 침투가 안정화 (오름 감소) [2차]. Turner & Masselink (1998, JGR, d50 0.5 mm): 경계층 효과 우세 → 오름 증가 [2차].
- **Masselink & Li (2001)** (#41 에서 인용): 침투로 순수송이 육지쪽이 되려면 d ≳ 1.5 mm [기억 — 원문 확인 필요].
- **우리에게**: 우리 모래 0.3 mm 는 문헌상 침투가 **육지쪽 수송을 만들지 않는** 영역 (부피 감소 효과 작고, 침투력은 오히려 바다쪽). → 너울 퇴적의 원인을 침투에서 찾는 가설은 문헌상 약함. 다만 우리 모델의 침출 (지하수 → 지표) 이 내림 막을 키운다면 그 자체는 확인할 가치 (w1/w2 실행).

### D-M6-10. swash 오름 / 내림 지속 비 (2026-11-22)
- **Hughes & Baldock (2004)**, JGR 109, DOI 10.1029/2003JC002213 — 원문 못 받음 (ifremer 503, curl 차단). 초록 △ (검색 요약): 경사 1:23 현장 · 확장 탄도 모델과 비교. 모델 예측이 관측과 맞은 것: (1) 지점 최대 속도 = 물가선 도달 순간 속도 (2) 흐름 반전은 물가선 최대 처오름 **전** (3) 내림 최대 = 물가선이 지나 내려갈 때 속도, 오름 최대보다 작음 (4) **오름 지속 < 내림 지속**. 정량 비 미확인 · "모델이 지속 비를 과대 예측" 진술 (D-M6-7 메모) 은 원문 미확인.
- 다른 현장 자료 △ (검색 요약, 출처 미상): 내림 지속 ≈ 오름의 **1.5 배**.
- Inch et al. (2015, Plymouth) · Southampton swash dynamics 장 — 404 / 403.
- **우리 (m3-log #48 · #49, 너울)**: 내림 / 오름 젖은 시간 b0 0 에서 2.1 · +0.3 에서 4.4 · +0.47 에서 7 · 위쪽 7–14. 정성 (1)–(4) 은 dam-break 에서 맞음. 정량은 1.5 (미확인 출처) 보다 **2–9 배 큼** — 원문 확보 필요 (사용자 다운로드 요청 후보).
- **[갱신] Hughes & Baldock (2004) ✓ 원문 (사용자 제공, Docs/research/pdf/)**: 현장 경사 1:23 (surf 1:55) · **d50 0.28 mm** · 214 swash 사건 · 대표 swash 주기 14 s. 흐름 지속 = 그 지점에 물이 있는 시간 (압력계), 오름 Tu / 내림 Tb 는 ADV 속도 0 교차로 나눔. **Fig. 8: Tu 2–6.5 s · Tb 2.5–8 s, 대부분 Tb/Tu ≈ 1–2 (무리 중심 ≈ 1.3)**. 차이는 아래 해변 (bore 붕괴 근처, Tu 최대) 에서 가장 크고 **위 해변 (처오름 끝) 으로 갈수록 1 로 수렴**. Fig. 9: 측정 u_max 0.7–3.5 m/s (최대 4.8). §2: RBREAK (NSWE) 비교에서 "local uprush/backwash 지속 비가 과대 예측" (Raubenheimer 2002 인용). bore 붕괴 · 육지쪽 가속 구간은 swash 주기의 5–10 % (Tu 의 10–20 %) 뿐.
- **우리와 비교**: 우리 Tb/Tu = 2.1 (물가) → 4.4 → 7 → 7–14 (위) — **크기도 크고, 위로 갈수록 커지는 추세가 현장 (1 로 수렴) 과 반대**. 단 우리 젖음 기준 h > HDry 0.1 mm 라 얇은 막까지 셈 — 압력계 기준 (cm 단위) 으로 다시 재야 같은 지표.
- Hughes & Baldock 측정 높이 ✓ (§4.2): ADV 표본 체적 바닥 위 1.5–2.5 cm · 처오름 와이어 1–2 cm · 압력계로 깊이 · ADV 상관 < 55 % 기각 (물 밖). → 비교용 젖음 문턱 **1–2 cm**. 조건 차이: 현장 1:23 · Ts 14 s · 3.5 h 만조 / 우리 1:15 · Tp 12.

### D-M6-11. swash 바닥 마찰 c_f — 오름 / 내림 · 수심 의존 (2026-11-22, m3-log #51–52)
- **Kikkert et al. (2012)** ✓ 본문 p.162–165 · Fig. 20–21 · 결론 viii–x (τ = ½ ρ c_f U², U 깊이평균, log-law 로 τ): 오름 c_f 거의 일정 → 반전 직전 증가. **내림 초기 c_f 는 훨씬 작고**, 급증 후 완만히 올라 오름보다 "somewhat higher" 평탄값. 세 조도 모두 **c_f ≈ 0.01**. Fig. 21: 내림 초기엔 모든 위치에서 정상류 (Colebrook–White, k_s = 입경) 값보다 훨씬 작음 · 오름 후반 · 아래 해변은 더 큼 — 경계층 발달 탓. 정상류 식은 거친 해변 c_f 가 50 % 커야 하나 실측은 같음. **결론 x: 일정 c_f 도 정상 등류 식의 가변 c_f 도 swash 전단을 정확히 예측 못 함.**
- **Puleo & Holland (2001)** Coast. Eng. 43:25–40 △ (초록 · Kikkert 인용 ✓): 비디오 처오름 궤적 맞춤 — 오름 f 0.005–0.01 · 내림 0.01–0.03 (Kikkert 인용), 내림은 Law-of-the-Wall 에 가깝다.
- **Conley & Griffin (2004)** JGR 109 △ 초록: 현장 전단 센서 직접 측정 — **최대 전단 오름 ≈ 내림 × 2** · 내림 지속 135 % 더 김 · 오름 c_f 가 내림보다 체계적으로 큼 · c_f 는 Re 의존.
- **Barnes et al. (2009)** Coast. Eng. 56 △: 실험실 전단판 직접 측정 — 같은 유속에서 오름 전단 2–4 배 [2차] · c_f 공간 변화 (surf–swash 경계에서 최대). Barnes & Baldock (2007) △: 오름 c_f ≈ 0.02 로 잘 맞고 내림엔 더 작거나 시간 변하는 c_f 필요.
- **엇갈림**: 궤적 맞춤 (Puleo) · log-law (Kikkert) 는 내림 c_f ≥ 오름, 직접 전단 측정 (Conley · Barnes) 은 오름 전단 > 내림. 공통점: **정상류 수심 의존 식은 swash 에 맞지 않고, 내림 초기는 c_f 가 작으며, 대표 크기 ≈ 0.01**.
- **우리에게**: 우리 White-Colebrook (k_s 3·D90) 은 c_f 0.003 (깊은 오름) – 0.008 (얕은 내림) — 크기는 실측보다 작고, 내림 초기를 과대 평가. 오름 > 내림 (직접 측정) 이라면 우리 비대칭은 반대 방향.
- **[갱신] Conley & Griffin (2004)** JGR 109 C03050 ✓ 원문 (사용자 제공): 현장 (Barret Beach, Fire Island) 열막 유속계로 **바닥 전단 직접 측정**. 정의 τ = ½ ρ f_c u². 앙상블: **최대 전단 오름 ≈ 내림 × 2** · 내림 지속 = 오름의 135 %. 오름 f_c 평균 **0.0037**, Re 10⁴–3×10⁵ 에서 Re 의존 (Re 커지면 감소). 오름 / 내림 비교는 "**오름 계수가 체계적으로 높은 쪽으로 치우침**" (내림은 얇아 직접 대응 어려움, 얇으면 차이가 더 커질 것이라 서술). 인용: Puleo & Holland (2001) 오름 0.005–0.01 · 내림 0.02–0.06 · Cox (2000) 오름 0.038 · 내림 0.026.
- **[갱신] Barnes, O'Donoghue, Alsina & Baldock (2009)** Coast. Eng. 56, 853–867 ✓ 원문: 실험실 전단판 (UA 1:10 swash 장치 · UQ 수조, 매끈 / 사포 d50 0.2 mm / 자갈 5.8 mm). 결론 (§7): **오름 최대 전단 = 내림 최대의 2–4 배** · 오름 최대 전단은 같은 정상류보다 크고 내림은 작다 (앞끝 no-slip → 계속 새로 발달하는 경계층) · **내림 전단은 자유류 속도에 뒤처져 늦게야 커짐** · C_f 는 시간 · 공간 변화 (내림에서 가장 큼, Re 커지면 감소) · **위상 평균 C_f 오름 ≈ 내림 × 2** · 그래도 일정 C_f 2 차 법칙은 "총 수송 계산엔 쓸 만함". 정의 τ = ½ ρ C_f U². 문헌 C_f 범위 0.001–0.054; Cox · Archetti · Cowen · Conley 는 오름 > 내림, **Raubenheimer (2004) 는 차이 없음** [2차]. **측정 전단으로 수송 계산: Shields 형 q = τU 는 아래 swash 에서 순 바다쪽, Bailard 형 q = τU² 는 swash 전체 육지쪽**. 단 아래 swash · 안쪽 surf 는 픽업 · 이류 · 침강 (surf 에서 들어와 오름 때 가라앉는 모래) 이 지배 → "Eulerian 전단 · 수송 추정은 순 수송 기울기 지표로 강건하지 않음".
- **정의 정정**: 문헌 c_f 는 τ = ½ρ c_f U², 우리 CfAt 는 τ = ρ c_f u² (g/C²). 우리 0.0025–0.005 = 문헌 정의 **0.005–0.01** → 크기는 문헌 범위 (Conley 0.0037 · Kikkert 0.01) 안. m3-log #52 · D-M6-11 의 "실측의 절반 이하" 는 틀림.
- **우리에게**: 크기 문제가 아니라 **방향 문제** — 직접 측정 두 편은 오름 C_f ≈ 내림 × 2, 우리는 내림 ≈ 오름 × 1.3 (정상류 수심 식). 이 차이만으로 c_f^1.5 몫이 1.5 → 0.35 로 바뀌어 (#52) 내림 우세 ~4 배가 ~1 배 근처로. 또 **Shields 형 (우리 MPM) 은 측정 전단을 넣어도 아래 swash 순 바다쪽** 이라는 Barnes 결과 — 우리 아래 swash 침식은 식 형태 자체의 한계일 수도.

## D-M7. 파도 모양 — 단면 비선형 · 파군 (2026-11-22, wave-shape-investigation · m3-log #54–55)

### D-M7-1. 왜도 Sk · 비대칭 As 기준
- **Tissier et al. (2012)** Coast. Eng. 67:54–66 ✓ 본문 식 (11)–(12): Sk = ⟨(ζ−ζ̄)³⟩/⟨(ζ−ζ̄)²⟩^{3/2}, As = **−**⟨H(ζ−ζ̄)³⟩/⟨…⟩^{3/2} (이 규약은 앞으로 기운 톱니파 As > 0). §4.1.1 ✓: **NSWE 로 전환한 쇄파 앞면은 충격파로 가팔라져 쇄파 초기 As 를 너무 크게** 예측하고, 그 값은 **δx 가 클수록 커진다** — 모델 탓이 아니라 NSWE 가 앞면을 충격파로 기술하기 때문. 쇄파 뒤 Sk 는 약간 과소. 제안: δx 를 특성 수심에 비례.
- **Ruessink, Ramaekers & van Rijn (2012)** Coast. Eng. 65:56–63, DOI 10.1016/j.coastaleng.2012.03.006 △ (Wikipedia "Wave nonlinearity" 경유, 원문 미확보): Ur = (3/8) H_m0 k/(kh)³ · B = 0.857/(1 + exp((−0.471 − log Ur)/0.297)) · ψ = −90° + 90° tanh(0.815/Ur^0.672) · Sk = B cos ψ · As = B sin ψ (부호 없는 Hilbert 규약 → 톱니 As < 0). **바닥 궤도속도** 관측에 맞춘 식 (수면 η 아님) · 1:30 보다 가파른 해변엔 쓰지 말라는 권고 [2차]. 큰 Ur 극한 |As| → 0.86, Sk → 0.
- Elgar & Guza 1985 · Doering & Bowen 1995 실측값 미확보.

### D-M7-2. 파군 run length
- **Goda (1970)** △ (2차 인용): 연속 파고 독립이면 평균 run length = 1/(1−p), p = exp(−H_c²/H_rms²). Kimura (1980): 연속 파고 상관이 크면 run length 증가. Longuet-Higgins (1984): 포락선 이론. 대역폭 ν · 피크도 Q_p 가 클수록 파군 큼. 좁은 너울 기대값 식 [미확인] (Ewing 1973 JGR 후보).

### D-M7-3. TKE (k 1 방정식) 쇄파 와점성 — Kazolea & Ricchiuto 2018 원문 (2026-11-22, 바깥 격자 소산 부족 · 파도 "블록")
- **Kazolea & Ricchiuto (2018)** Ocean Modelling ✓ 원문 (math.u-bordeaux.fr/~mricchiu/kr18.pdf, §4 · §4.2 · §5, 식은 PDF 그림으로 확인):
  - 판정 (§4): |η_t| ≥ γ√(gH), γ ∈ [0.3, 0.65] (쇄파 형태별) · ‖∇η‖ ≥ tan φ_c, φ_c ∈ [15°, 30°] · 표시 칸 묶음 → roller 길이로 넓힘 또는 Fr² = H_max(H_max+H_min)/(2H_min²) 로 끔 (우리 `-breakroller` #29 와 같음).
  - 식 (15) ν_t = C_ν √k ℓ_t, **C_ν = 0.09^¼ ≈ 0.55** · ℓ_t = **κ H** (H 전체 수심) · 식 (17) (Hk)_t + (Huk)_x = HD + HP + HE · 식 (18) D = σ ν_t k_xx, E = −C_D k^{3/2}/ℓ_t, **C_D = C_ν³** · 식 (19) **P = B ℓ_t²/√C_D · |u_z^s|³** (B = 판정 영역 1) · 식 (20) 약비선형: **u_z^s = −η u_xx − (d u)_xx**.
  - **κ · σ 는 "tunable", 경우마다 다름**: 막대 주기파 κ_N 3.2 σ 1.2 · 고립파 처오름 0.8 / 1.5 (기울기 판정이면 1.5 / 1.5) · 도수 1.5 / 0.8 · 산호초 1.2 / 1.5 (도수 3.5 / 16) · **Hansen & Svendsen 1:32 평면 해변 주기파 (spilling 05041 · plunging 03041), Nwogu 약비선형: γ 0.5 · κ_N 0.8 · σ_N 0.4** (§5, line 678–680). 우리 (MS92 약비선형 · 평면 해변 · 주기 성분) 와 가장 가까운 사례.
  - 결과: H&S 에서 spilling 은 판정이 일찍 켜져 소산이 약간 약하나 setup 기울기는 실측과 가깝다 (소산량 맞음). TKE 와 하이브리드 차이 작음. **TKE 는 수치 소산 기여가 작고 격자에 둔감** (하이브리드는 격자 고울수록 진동).
  - 해석식 (14) 충격파 소산 D_sw = g√(g(H_max+H_min)/(2H_maxH_min))·(H_max−H_min)³/4 — 검증용.
- **우리에게**: 바깥 격자 정적 ν = h·C2√(gh) 를 TKE ν_t 로 바꾸는 것이 문헌 근거 있는 다음 단계. 계수는 H&S 평면 해변 값 (γ 0.5 · κ 0.8 · σ 0.4) — 측정 맞춤 아님. u 는 우리 깊이평균 (P/H) 로 근사 (식 21 의 u^a 와 차이는 O(μ)).

### D-M7-4. 쇄파 시작 수심 · 쪼개짐 (2026-11-22, m3-log #55–58)
- **Coastal Wiki "Breaker index"** ✓ 원문 (coastalwiki.org/wiki/Breaker_index): Battjes 1974 식 3 γ_b = 1.06 + 0.14 ln ξ_b → 우리 (L0 ≈ 225 m, tanβ 0.013, ξ ≈ 0.2) γ_b ≈ 0.83 · Goda 2010 규칙파 식 4 → h_b 1.8 m 에서 γ_b ≈ 0.81 · **Goda 2010 불규칙파 incipient 식 5 (계수 0.084, H_rms 기준) → h 1.8 m 에서 H_rms/h ≈ 0.40, Hs/h ≈ 0.57** (값 계산은 우리). → 우리 바깥 h 1.8 m Hs/h 0.6 은 불규칙파 시작 기준을 이미 넘음; 큰 개별 파 (H/h ≥ 0.8) 는 h ~2–2.5 m 에서 부서지기 시작해야.
- **Elgar & Guza (1985)** JFM 158:47–70 △ 초록: 현장 h 4 → 1 m 비쇄파 천수, Freilich & Guza (1984) Boussinesq 가 스펙트럼 · skewness 추세를 선형보다 잘 맞춤. 쪼개짐 · 파 개수 언급 없음 (원문 미확인).
- 평면 해변 천수에서 마루가 2–3 개로 쪼개진다는 근거는 못 찾음. 쪼개짐 (free harmonic release) 은 bar 뒤 다시 깊어지는 구간 현상으로 알려짐 (Beji & Battjes 1993) [미확인 — 일반 지식]. MS92 가짜 2 차 마루의 직접 근거도 못 찾음.
- **판정**: 쪼개짐은 **쇄파 시작이 너무 늦은 결과** 일 가능성이 높다 (h 1.8 m 까지 Hs/h 0.6–0.8 비쇄파). 확인할 원문: Elgar & Guza 1985 그림 · Flick, Guza & Inman 1981 · Madsen, Bingham & Liu 2002.

### D-M7-5. 쇄파대 거품 · 마루 길이 (2026-11-22, wave-shape-investigation 렌더)
- **Nguyen (2024, UW MS, Chickadel 지도)** ✓ 원문 (실물 규모 수조, H 1 m 고립파): 거품 면적 A = A_max exp(−t/τ) (Callaghan 2013 식 3.1). **쇄파 시작 0.3–0.4 s 안에 피복률 최대 0.8**, 0.6 이상 ~2 s 유지 · 대표 τ_decay 4.0 s · τ_foam 4.4 s · 다 사라지기 ~15 s · 위치별 평균 τ_foam 4.3–8.3 s. τ 는 에너지 소산에 비례 (Callaghan 2013 · Masnadi 2021 인용).
- **Callaghan et al. (2012)** JGR △ (검색 요약): 개별 거품 τ 0.2–10.4 s, 면적 가중 유효 τ **1.4–4.8 s** · Stage A (활성) ≈ Stage B (잔류) 의 ~10 %.
- **Haller & Catalán (2009)** 재분석 (Zhang et al., ICCE) ✓: roller 기울기 β 0.2–0.8 (쇄파점 최대, 안쪽 ~0.2). roller 길이 ≈ ?·H 수치 [미확인].
- **Podgórski & Rychlik (2016)** ✓ 식 (3): 마루 따라 평균 반파장 E[L_y] = π√(λ00/λ02), λ02 = ∫∫k² sin²α S. 좁은 스펙트럼 · 작은 σθ 근사 (유도, 미확인) E[L_y] ≈ L_p/(2σθ) → 너울 12 s · 15° 심해 ~430 m, h 2 m ~100 m (굴절로 더 김) · 풍파 5 s · 40° ~28 m. → **12.8 m 폭에서 너울 마루가 곧은 건 사실적** (m3-log #61 확인).
- CG △: Tessendorf (2002) Jacobian ≤ 0 → 거품 · Tessendorf, Reinhardt & Gao (2023) whitecap 불투명 텍스처.
- **설계 결정 (거품)**: 칸별 거품량 F, 흐름 따라 반-라그랑지 이류, dF/dt = −F/τ (**τ 4 s**, Nguyen 대표값 · Callaghan 범위 안). 생성 = 활성 bore: ∂η/∂t > 0.6√(gh) (쇄파 시작 판정 문헌값 — SWASH HFA · Kazolea 2014, D-M3-18) 에서 F = max(F, 0.8) (Nguyen 최대 피복률).

### D-M7-6. 성분 주파수 나누기 — 등에너지 (2026-11-22, H3 "3 개씩")
- 검색 요약 △ (원문 미열람): 실험실 무작위파 조파는 입력 스펙트럼을 **에너지가 같은 칸 1024 개** 로 나눠 무작위 위상 성분을 겹침 (arXiv 2003.08666 · 1805.09945 류). 실시간 해양 렌더 (arXiv 2511.02852) 는 [0.5ω_p, 2.5ω_p] 범위를 **등에너지 칸** 으로 나눔 ("Instead of using a uniform step size, we divide it into N_ω frequency buckets by equal-energy partitioning"). 균등 간격 + 칸 안 무작위 주파수도 쓰임. 반복 주기 · 성분 수 기준 원문 미확인.
- **우리 문제 (계산)**: 32 성분 균등 간격 (Δf 0.011 Hz) 에 너울 γ 20 (봉우리 폭 ~0.006 Hz) → **너울만 장면은 성분 2 개가 에너지 90 %** (0.0844 · 0.0885 Hz), 게임 기본 (너울 0.6) 도 2 개가 66 %. 바다가 사실상 2–3 성분의 규칙적 맥놀이 → 먼 바다 포락선 자기상관 ~61 s 봉우리 (r 0.36), "같은 묶음이 반복".
- **결정**: 성분 수 (32) 는 그대로 (묶인 IG 쌍 496 → 성분 늘리면 비용 급증, m3-log #31), 주파수를 **등에너지 칸 + 칸 안 무작위** 로 — 성분마다 에너지 1/32.
- **Bertin et al. (2018)** Earth-Sci. Rev. 177:774–799 ✓ 원문 (ipgp.fr/~stutz/2018_bertin_al_IG.pdf) §1: "Typical short-wave frequencies are between 0.04 and 1 Hz whereas **IG wave frequencies are generally defined as being between 0.004 and 0.04 Hz**." → 묶인 IG 쌍은 Ω ≥ 2π·0.004 만 (등에너지로 가까워진 성분 쌍이 수천 초 주기 → 평균 수위 이동처럼 보임, m3-log #68).

### D-M7-7. 모래사장 단면 구성 (2026-11-22, "파도가 모래사장 끝까지" — m3-log #70)
- 정의 △ (USGS "Dunes & Beach Metrics" · NFWF 모니터링 부록 B · 검색 요약): 해변 폭 = **사구 발치 (dune toe) ~ 해안선 (MHW)** 수평 거리. 후빈 (backshore) = 고조 swash 한계 (보통 작은 berm) ~ 사구 발치. 사구 발치 = 해변 최고점과 MHW 사이 **경사가 가장 크게 바뀌는 점**. 해변 경사 = MHW ~ 사구 발치.
- 폭풍 영향 등급 △ (Sallenger 2000 · Stockdon 2007, USGS storm impact scale): R2% < 사구 발치 = swash 영역 (평상), 발치 < R2% < 사구 마루 = collision. → **평상 너울에서 처오름은 사구 발치 아래** 가 정상.
- berm △: 고조 swash 한계에 생기는 평평한 단. 자갈 해변은 R2% ≈ berm 마루로 가정 (모래엔 직접 적용 아님). 남캘리포니아 berm 34 개 LiDAR (escholarship) — 삼각 단면, 지역값.
- Takeda (1998) △ (J-STAGE 초록만): 후빈 상한 = 사구 앞끝 · 해식애 발치 · 식생 한계, 높이 BH 는 파 조건이 클수록 큼 — 식 미확인.
- **미확인 · 원문 필요**: (1) USGS OFR 2015-1154 — 노스캐롤라이나~메인 사구 마루 · 발치 평균 높이 표 (403), (2) Takeda (1998) BH 식, (3) Takeda & Sunamura berm 높이 식 [기억: Z_b ∝ H_b^{5/8}(gT²)^{3/8}, 미확인], (4) 해변 폭 통계 (USGS lidar 데이터 DOI 10.5066/F7GF0S0Z — 원자료라 직접 계산 필요).
- **원문 확인 (2026-11-22, 사용자 제공 PDF)**:
  - **Birchler, Dalyander, Stockdon & Doran (2015)** USGS OFR 2015-1154 ✓ Table 2 (lidar, 10 m 간격, NAVD88 ≈ 평균해면): 미 중·북동 대서양 전체 **사구 마루 z_c 4.36 m (σ 1.78) · 사구 발치 z_t 2.53 m (σ 0.88) · 해변 경사 m 0.059 (σ 0.037)**. 주별 z_t 1.77 (VA) ~ 3.24 (DE). m = MHW ~ 사구 발치 평균 경사 (Stockdon 2012 알고리즘). 같은 지역 R2% (폭풍 3 등급) 2–3 m.
  - **Takeda (1998)** 地球科学 52:71–81 ✓ 그림 7: 후빈 상한 높이 BH (= 폭풍 처오름 한계 = 사구 앞끝 · 식생 한계, 평균해면 기준) 는 입경 D 와 함께 커짐. **D 0.3 mm → 일본해 쪽 자료 ≈ 2–3 m, 태평양 쪽 관계선 ≈ 3 m**, 다중 바 해안은 상한 5.5 m. 후빈 상한 위치는 폭풍마다 거의 안 바뀜.
  - **Okazaki & Sunamura (1994)** Geogr. Rev. Japan 67B:101–116 ✓: 현장 (아지가우라, 고조위 HWL 기준, 평균파 H_b · T):
    - berm 위치 (해안선 → berm 마루) X = 1.14 (gT²)^{3/8} H_b^{5/8} Φ
    - berm 높이 B_h = 0.134 (gT²)^{5/8} H_b^{1/8} D^{1/4} Φ (지수는 식 (9)+(6a) 유도로 확인: 5/8+1/8+1/4 = 1)
    - Φ = exp(−0.04 D*^{0.55}), D* = [g(ρs/ρ−1)/ν²]^{1/3} D
  - **우리 조건 계산** (d50 0.3 mm → D* 7.5 · Φ 0.89; 평균파 H_b ≈ 0.8 m · T ≈ 10 s 가정 — 평균파 값은 측정 아님): **B_h ≈ 1.1 m, X ≈ 12 m** (조석 없음 → HWL = 정수면).

### D-M7-8. 쇄파 거품의 모양 — 활성 roller vs 잔류 거품 (2026-11-22, 사용자 "거품 모양이 이상", m3-log #73)
- 검색 요약 △: 적외선 영상에서 roller 는 **활성 거품** (밝음) 과 그 뒤 **잔류 거품** 으로 구분 (Carini 2014 석사 · 2019 박사, Univ. Washington, Duck SZO 2010). 쇄파 시작 때 활성 거품이 파 앞면을 덮는 비율 plunging 67 % · spilling 40 % (AGU 2018 초록). 잔류 거품 냉각은 기포 기둥이 사라진 뒤 시작, 맑은 물에선 기포 기둥 감쇠 시간 ≈ 눈에 보이는 거품 감쇠 시간 (APS DFD 2018 초록), 계면활성제가 감쇠를 늘림.
- roller 길이 = roller 마루 ~ 발치 수평 거리 (Haller & Catalán 2009 JGR, doi 10.1029/2008JC005185, 영상 세기로 측정; Martins 2018 lidar 가 같은 정의) △.
- **원문 필요**: Haller & Catalán 2009 (ifremer 503), Carini 학위논문 (UW, 10 MB 넘어 못 받음) — roller 길이 / 파고 비, 잔류 거품 범위 · 감쇠 거리, 거품 무늬 크기.
- **원문 확인 (2026-11-22, 사용자 제공 PDF)**:
  - **Haller & Catalán (2009)** JGR 114 C07022 ✓: 쇄파 거품 = Stage A 활성 (roller) + Stage B 잔류. 세기는 앞면에서 빠르게 올라 **마루에서 최대**, 뒤로 잔류 거품 꼬리 (§4.1 [31], [34]). 잔류 거품은 **거의 전파 안 함**, 마루에서 거의 일정한 간격으로 떨어져 나오는 **가닥 (filament)**, 배경 수준까지 **한 주기 안에** 사라짐 ([32]). roller 길이 (발치 = 수면 영교차 ~ 마루) = 국지 파장의 **5–10 %** (실험; Duncan 1981 평형 21–40 %, Aarninkhof & Ruessink 2004 가정 50 % 는 과대) ([47]).
  - **Carini (2014)** UW 석사 ✓ §5.2: Duck 현장 적외선, roller 길이 대부분 **0.5–2.0 m**, 해안 쇄파 평균 **≈ 0.75 m** (최대 3 m). 활성 거품은 IR 에서 밝고 잔류 거품은 빨리 식어 어두움 — 둘이 다른 것.

### D-M7-9. 기포 · 거품 양 — 공기 유입과 쇄파 소산 (2026-11-22, 사용자 "기포가 많아 보임")
- **Nguyen (2024)** UW 석사 ✓ (FoamEx, 실물 규모): Stage B (잔류) / Stage A (활성) 피복 비 **1.5–40** (문헌 인용 [26, 8, 10]) — 보이는 거품 대부분은 잔류. Phillips (1985) **W = ∫ τ_bub c Λ(c) dc** (피복 = 기포 지속 시간 × 쇄파 마루 길이 분포 × 속도). 실험실 (Masnadi 2021) 은 τ_plume ∝ 소산 · τ_foam ∝ τ_plume (계면활성제 없을 때) 이지만, **FoamEx 실물 규모는 τ_foam 이 쇄파점에서 멀수록 커지고 소산은 작아짐 — 소산 대리로 확인 못 함** (§4.1–4.2). 계면활성제가 거품 수명을 크게 늘림.
- **Lamarre & Melville (1991)** Nature 351:469 △ (검색 요약): 쇄파 소산 에너지의 **30–50 %** 가 기포를 부력 반대로 밀어 넣는 데 쓰임 (Melville 1992 리뷰 · 1994 JASA 인용).
- **Callaghan, Deane & Stokes (2016)** GRL △ (검색 요약): 활성 쇄파 동안 시간 적분한 두 상 흐름 부피 ∝ 소산 에너지 (선형). 계수 미확인.
- **Hwang (2019)** arXiv 1906.11202 △ (초록): 해양 상층 1 m 공기 비율 = **0.11 × 백파 피복** (먼 바다 · 바람 파).
- swash bore 공기 비율 최대 0.20, 기포 ~20 mm (Aberdeen, 검색 요약 △).
- **판단**: 쇄파대 규모에서 "소산 → 거품 피복" 계수는 문헌으로 확정 안 됨 (실물 규모가 실험실 비례를 확인 못 함). 우리 거품 구조 (쇄파 앞면에서 생성 · 이류 · exp(−t/τ)) 는 Phillips 식과 같은 꼴 → 양은 **생성 빈도 · 생성 띠 폭 · τ** 로 정해짐. 고칠 기준은 측정값: 최대 피복 0.8, 0.6 이상 ~2 s, ~15 s 소멸, τ 4–8 s (쇄파점에서 멀수록 큼), Stage B/A 1.5–40.

### D-M7-10. 바다 바닥 단면 (F6, 2026-11-22)
- **Bosboom & Stive, Coastal Dynamics (TU Delft Open, CC BY-NC-SA)** §7.2.2–7.2.3 ✓ (웹 원문): 평형 단면 h = A x'^{2/3} (Bruun 1954 · Dean 1977, x' 물가에서 바다쪽). A (m^{1/3}): Bruun 북해 0.135, Hughes & Chiu 플로리다 0.10, Dean 1977 범위 0.079–0.398; **Dean (1987) A = 0.5 w_s^{0.44} (w_s m/s)** (= 0.067 w_s^{0.44}, cm/s). 네덜란드 D50 ≈ 200 µm 세 곳 맞춤 A 0.055 · 0.070 · 0.093 (55 년 평균 단면, 표 7.1) — 같은 입경에서도 ~2 배 차. 물가에서 기울기 무한대 (비현실) → 물가 위 ~1 m 점에 맞추거나 앞빈 경사로 잇기. 바다쪽 끝 = 활성 구역 (Hallermeier 닫힘 수심). 사주는 평형 단면에 포함 안 됨.
- **닫힘 수심** △ (coastalwiki · 검색 요약): Hallermeier (1978) d_c = 2.28 H_e − 68.5 H_e²/(gT_e²), Birkemeier (1985) 1.75 H_e − 57.9 H_e²/(gT_e²) (H_e = 1 년에 12 시간 넘는 파고). Birkemeier 가 플로리다 실측에 더 가까움.
- **사주** △ (검색 요약): Wright & Short (1984) 해변 상태 6 단계 (소산 · 중간 4 · 반사), 중간 상태에서 3 차원 사주. **초승달 사주 해안 방향 파장 100–500 m** (van Enckevort et al. 2004 JGR, EGU 2020 초록), 연안 비균일 형태 380–3000 m. 폭풍 때 바다쪽 ~10 m/일 · 평온 때 육지쪽 ~1 m/일 이동. 사주 마루 깊이 · 높이 · 골 깊이 비 (Keulegan 1948 등) 원문 미확인.
- **우리 계산 (d50 0.3 mm, w_s ≈ 0.04 m/s 가정 — 침강 속도 식 미확인)**: A ≈ 0.12. 물가에서 40 / 80 / 120 / 180 m 에서 Dean 1.41 / 2.25 / 2.94 / 3.87 m vs **지금 바닥 1.19 / 1.86 / 2.44 / 3.20 m** (eq2 diago) — A ≈ 0.10 에 해당, 네덜란드 · 플로리다 범위 안. **평균 단면 모양은 이미 문헌 범위**, 없는 것은 사주 · 해안 방향 변동.
- **제약**: 초승달 사주 파장 100–500 m 는 지금 폭 12.8 m (안쪽 · 바깥 모두) 에 안 들어감 → 해안 방향 변동 (F4 와 공통) 은 영역 폭 문제.
- **원문 필요**: Wright & Short (1984) Mar. Geol. 56:93–118 (해변 상태 · 사주 모양), 사주 단면 치수 (마루 깊이 · 높이 · 위치 — 예: Ruessink & Kroon 1994, Plant et al. 1999), van Enckevort et al. (2004) JGR 109 C06028.
- **원문 확인 (2026-11-22, 사용자 제공 PDF)**:
  - **Wright & Short (1984)** Mar. Geol. 56:93–118 ✓: 해변 상태 지표 **Ω = H_b/(w_s T)** (식 2). **Ω < 1 반사, 1–6 중간, > 6 소산** (소산은 보통 6–30). 소산: 경사 tan β 0.01–0.02, 넓은 다중 사주. 중간 — 해안평행 사주-골 (LBT) · 리듬 사주 (RBB): 사주가 첫 쇄파 위치, 부서진 파가 **깊은 골 (2–3 m)** 에서 다시 모양을 갖추고 가파른 앞빈 (local ε ~2) 에서 shore break, 처오름 높고 beach cusp 흔함. 초승달 뿔 · 해안선 돌출 간격 **100–300 m**, 리프 위치 고정. 횡사주-리프 (TBR): 리프 가장 강함. 저조 단구 (LTT): 저조 근처 평평한 단 + 가파른 앞빈.
  - **Ruessink & Kroon (1994)** Mar. Geol. 121:187–197 ✓ (Terschelling, D50 220–260 µm, Hs 1.5 m, 경사 1:180): 다중 사주 — 생성 (해안 300 m 안) → 바다쪽 이동 (300–1300 m) → 소멸. 최대 크기 (1100–1200 m) 에서 마루 깊이 ~5.5 m · 높이 2–3 m · 폭 250–700 m. 평균 단면 지수식 d = 8.7(1 − e^{−0.0018x}). 사주 모양 W_sea/W 0.5–1 (육지쪽으로 치우침). → **소산형 대규모 계 — 우리 규모 (영역 200 m, 경사 ~1:50) 와 다름**.
  - **van Enckevort et al. (2004)** JGR ✓ (보유, 세부 미독): 초승달 사주 — 영역 폭 밖이라 보류.
- **우리 해변 상태 (계산)**: 너울 H_b ≈ 1.1 m (가정 — 측정 필요), T 12 s, w_s ≈ 0.04 m/s (d50 0.3 mm 가정) → **Ω ≈ 2.3 → 중간 상태** (LTT ~ LBT). 영역 폭 12.8 m 는 해안 방향 리듬 (100–300 m) 을 못 담으므로 가능한 건 **해안평행 사주 (LBT) 또는 저조 단구 (LTT)** 뿐. 바깥 영역 (~200 m, 수심 3.3 m) 안에 골 2–3 m 가 들어감.
- **아직 없는 값**: 중간 상태 단일 사주의 마루 위치 · 높이 · 폭 (W&S 는 골 깊이만). 후보: 폭풍 쇄파 위치에 사주 (예: Plant 1999 · Holman & Sallenger), w_s 계산식 (Soulsby 1997 등).

### D-M7-11. 사주 치수 문헌 찾기 (F6, 2026-11-22) — 후보 · 원문 대기
- 검색 요약 [미확인, 2차 인용]: **골 수심 / 사주 마루 수심 ≈ 1.7** (Keulegan 1948 실험, 경사 · 파 경사도와 거의 무관), Shepard 현장 ~1.16. Ruessink et al. 2003 JGR 이 "흔히 ~1.7" 로 인용. Davidson-Arnott: 바깥 사주 마루 수심 ∝ 최대 파고 (선형). Kraus: 실험 사주 형상 ~ 앞바다 H · T · w_s.
- 받을 원문: Ruessink et al. 2003 JGR 108(C8) (사주 형상 매개 · 공개 PDF ifremer), Plant et al. 1999 JGR 104 doi 10.1029/1999JC900112, Keulegan 1948 (BEB Tech. Memo 4), Soulsby 1997 w_s 식 (책 — Spearman & Manning 재인용 CORE 82971253 로 대체 가능).

### D-M7-12. 쇄파대 Hs/h 추세 (trend-check C1, 2026-11-22)
- **Raubenheimer, Guza & Elgar (1996)** JGR 101(C11) 25589, doi 10.1029/96JC02433 ✓ 원문 (WHOI PDF 049): 실측 **γs = Hs/h̄ = 0.19 + 1.05 β/kh** (Fig. 9, r ≈ 0.87, 산포 ±0.09–0.15). 경사만: 0.20 + 5.98β (r 0.77). Hs = 0.05–0.18 Hz 대역 4σ, h̄ = setup 포함 평균 수심, k = 국지 centroid 주파수. 자료 h 0.3–2.1 m · β 0.01–0.09 · β/kh 0–~1 · 68 분 기록. 포화 (H₀ 무관) 지점만. → **얕을수록 · 가파를수록 커짐, 심해 파형경사 s₀ 와 무관** (같은 h 에서 주기 길면 kh 작아 커짐).
- **Sallenger & Holman (1985)** JGR 90(C6) 11939 ✓ 초록: γrms 0.29–0.55, 경사 ↑ → ↑, s₀ 무관.
- **Thornton & Guza (1982)** Hrms = 0.42h △ (D-M3-6 과 같음). **Power et al. (2010)** JGR △: 불포화 쇄파대는 H₀ 의존, 물가 쪽 급증.
- **주의 — 모델 γ 는 반대 추세**: Battjes & Stive 1985 γ = 0.5 + 0.4 tanh(33 s₀) △ · Ruessink et al. 2003 γ = 0.29 + 0.76 kh △ 는 소산 맞춤용 역산값. Zhang et al. 2021 (arXiv 2104.00208 ✓) 가 실측 Hs/h–kh 와 반대임을 명시. **검증 기준은 실측 γs 식.**

### D-M7-13. 처오름 정상성 · 내림 (trend-check C4 · C5, 2026-11-22)
- **Stockdon et al. (2006)** (USGS DS 602 △): 17 분 구간으로 통계, R2% = 개별 최댓값의 2 % 초과, 기록 17–120 분. **O'Dea et al. (2025)** Coast. Eng. 202:104822 ✓: lidar 30–41 분 기록, rundown 정의가 uprush 보다 불명확.
- **Ruggiero et al. (2004)** JGR 109 C06025 ✓: IG 가 분산 96 %, 5 분에 최댓값 몇 개뿐 — 짧은 창 큰 변동은 정상. García-Medina 2020 △: 큰 처오름은 swash 시작점 IG 파고를 따름.
- 창 길이별 R2% 표본 변동 문헌값 없음 → 합성 가우스 계산 (자체, ?): 2–3 분 창 CV 입사 지배 ~0.2 · IG 지배 0.65–0.8, 20 분 0.08–0.18.
- **rundown 직접 식 없음** — 추정 η − S/2 (S = √(S_inc² + S_IG²), Stockdon 식) (?).

### D-M7-14. 쇄파 비율 Qb · 쇄파 시작 수심 · 쇄파대 거품 (trend-check C2 · C3, 2026-11-22)
- **Battjes & Janssen (1978)** ICCE 16, doi 10.9753/icce.v16.32 △: (1 − Qb)/ln Qb = −(Hrms/Hm)², Hm = γh, γ = 0.5 + 0.4 tanh(33 s₀) (Battjes & Stive 1985 △). **Thornton & Guza (1983)** JGR 88(C10) 5925 △: Qb = r⁴ (W1) · r⁴/(1 + r²) (W2), r = Hrms/(γh), γ 0.42. **Baldock et al. (1998)** △: Qb = exp(−(γh/Hrms)²).
- 계산 (Rayleigh Hs = √2 Hrms, s₀ 0.0045 → γ 0.56): Hs/h 0.3 / 0.4 / 0.5 / 0.6 → BJ 0.1 / 2 / 11 / 29 %, Baldock 0.1 / 2 / 8 / 18 %, TG W2 5 / 14 / 29 / 51 %. TG 가 더 바깥에서 완만히 시작.
- 쇄파 시작 (선형 천수 Ks · H₀ = r·h, Tp 12 s, Dean A 0.1): 첫 쇄파 (r ≈ 0.4) H₀ 0.5 / 1.0 / 1.5 m → h 1.9 / 3.3 / 4.6 m; Hs 쇄파점 (r 0.55–0.6) → h 1.35–1.5 / 2.4–2.6 / 3.3–3.5 m. h_b ∝ H₀^0.8, x_b ∝ H₀^1.2 (계산).
- **Aarninkhof & Ruessink (2004)** IEEE TGRS 42(11) ✓: 쇄파 시작점은 띄엄띄엄 (burst), 포화 구간은 roller 뒤 persistent foam 이 쌓여 거의 일정 — 시간평균 거품 > Qb, 해안 쪽으로 넓게.

### D-M7-15. 너울 고조파 전이 · 쇄파대 스펙트럼 (trend-check C14, 2026-11-22)
- **Herbers, Orzech, Elgar & Guza (2003)** JGR 108(C1) 3013, doi 10.1029/2001JC001304 ✓ 원문: Duck 좁은 너울 (Hs 0.9, fp 0.09) 5.2 → 3.6 m 에서 2fp · 3fp 수준 두 배 넘게, 사주 뒤 골에서 역전. 폭풍 좁은 스펙트럼이 내측 쇄파대 h ≈ 1 m 에서 **거의 균일**. quasi-normal closure (R = 0) 는 고조파 과다 — 쇄파가 위상 결합을 풀어야 관측과 맞음.
- **Elgar & Guza (1985)** JFM 161:425 ✓ 초록: 9 → 1 m sum 상호작용으로 고조파 · 앞으로 기욺. **Elgar et al. (1997)** JGR doi 10.1029/97JC01010 ✓ 초록: h ≈ 2 m 평탄부 80 m 에서 비쇄파 마루 수 ~2 배, Boussinesq 가 재현.
- **Sénéchal et al. (2001)** Oceanol. Acta 24(6):545 ✓ 초록: 내측 쇄파대 bore 합쳐짐 → 0.05–0.09 Hz subharmonic · IG 성장.
- Beji & Battjes 1993 △: 사주에서 bound 고조파 → free 로 풀림. 현장 soliton fission 증거 드묾 △. 원문 못 연 것: Norheim 1998 JPO, Herbers 2000, Freilich & Guza 1984.

### D-M7-16. 속도 비대칭 · swash 수송 방향 (trend-check C6 · C11 · B1, 2026-11-22)
- **Pritchard & Hogg (2005)** Coast. Eng. 52:1–23 ✓ 원문 (people.maths.bris.ac.uk/~maajh/PDFPapers/CoastalSwash.pdf): Shen–Meyer NSW 처오름에 준정상 총수송 (|u|ⁿ 어떤 꼴이든) 을 쓰면 **처오름 구역은 반드시 침식** — "backwash lasts longer than the uprush, and the higher concentrations on the uprush fail to compensate". 육향 퇴적은 **비평형 부유사** (bore 붕괴로 이미 떠 있던 모래) 이송. bore 가 띄운 농도 ≳ 70 kg/m³ (0.7Ĉ) 면 육향 유입이 해향 유출을 넘음, settling lag 육향 ~10–50 g/m/사건. Conley & Griffin 2004 마찰 비대칭은 윗 swash 에만 약한 육향.
- Butt & Russell 1999 Mar. Geol. 161 △: 고에너지 (Hs 2.2 m) 는 내림 부유 우세 해향, 저에너지 (0.8 m) 대조. Puleo et al. 2000 JGR doi 10.1029/2000JC900024 △: 오름 부유는 앞끝 · 내림 부유는 바닥 근처. Masselink et al. 2005 △: swash 농도 ~내측 쇄파대 10 배. Butt et al. 2001 CE 42 △: 0.24 mm 모래 침투로 순 해향, ~0.58 mm 이상에서만 육향. Blenkinsopp 2011 CE 58 △: 사건당 O(±1 kg/m), 방향 자주 바뀜.
- **Ruessink et al. (2012)** CE 65 (doi 10.1016/j.coastaleng.2012.03.006) △: B = p1 + (p2 − p1)/(1 + exp((p3 − log₁₀Ur)/p4)), ψ = −90 + 90 tanh(p5/Ur^p6), Sk = B cos ψ · As = B sin ψ, Ur = 3/8 · Hm0 k/(kh)³. p = 0, 0.857, −0.471, 0.297, 0.815, 0.672 (p5 · p6 XBeach 소스 주석 ✓, p2–p4 △).
- Elgar et al. 2001 JGR doi 10.1029/2000JC000389 △ · Hoefel & Elgar 2003 Science doi 10.1126/science.1081448 △: 약한 평균류 때 가속도 skewness 로 육향 사주 이동, 폭풍 undertow 로 해향.
- Shields 초과 시간 비율: 문헌 기준값 못 찾음.

### D-M7-17. swash IG · 입사 성분의 주기 · 경사 의존 (trend-check C7 · B2, 2026-11-22)
- **Stockdon et al. (2006)** CE doi 10.1016/j.coastaleng.2005.12.005 ✓ 초록: S_IG 는 foreshore · 쇄파대 경사에 통계적으로 유의한 선형 의존 없음. 식 S_inc = 0.75β√(H₀L₀), S_IG = 0.06√(H₀L₀) △ → S_IG/S_inc = 0.08/β (H₀ · T 무관). 같은 H₀ 에서 T 12 / 5 s → 둘 다 2.4 배. R2% bias −17 cm · RMS 38 cm ✓. ξ₀ < 0.3 소산 전용 식 S = 0.046√(H₀L₀) △. S_IG 단독 산포 미확인.
- **Ruggiero et al. (2004)** JGR 109 C06025 ✓ 초록: 고에너지 소산 해변에서 처오름이 국지 foreshore 경사 (5 배 변화) 를 따름 — Stockdon 과 엇갈림.
- **Senechal et al. (2011)** JGR 116 C07032 doi 10.1029/2010JC006819 ✓ 초록: Hs₀ 6.4 m 폭풍에서 0.035 Hz 까지 IG swash 포화, tanh 맞춤. H₀ ~1.5 m 중간 해변 포화 증거 없음 (?).
- Guza & Thornton 1982 △: IG swash 는 Hs 에 선형 (Stockdon 은 √H₀) — H₀ 지수 0.5 vs 1, 1.5 m 에서 차 ~1.2 배. Ruessink 1998 △: 낮은 ξ₀ 에서 R_ig–H₀ 비례상수 큼.

### D-M7-18. 젖은 모래 강도 · 안정각 vs 수분 (trend-check C9 · C17, 2026-11-22)
- **Nowak, Samadani & Kudrolli (2005)** Nat. Phys. 1:50 doi 10.1038/nphys106 ✓ (arXiv cond-mat/0508352): 최대 안정각 θ_m 이 액체량에 따라 증가 후 포화, (θ_m − θ_d)² ∝ Γ/(ρ g r L) (식 7) — 큰 알갱이 · 큰 사면일수록 증가 작음. 0.5 mm bead Vf 0.008 에서 건조 +6–7°.
- **Pakpour et al. (2012)** Sci. Rep. 2:549 ✓: 결합 시작 ~0.2 % vol, 최적 ~1 %, 과하면 불안정, H_max ∝ R^(2/3) (실측 0.7 ± 0.05).
- **Scheel et al. (2008)** Nat. Mater. 7:189 △: 강도가 W 2–15 % 에서 거의 일정 (모세관 다리 → 열린 cluster), 공극 절반 넘게 차면 약화. **Hornbaker et al. (1997)** Nature 387:765 △: 임계각이 액막 두께에 선형 증가. **Tegzes et al. (2002, 2003)** △: granular · correlated · viscoplastic 세 regime. **Halsey & Levine (1998)** ✓ 초록: 무한계에선 adhesion 이 임계각을 안 바꿈 (크기 효과). **Mitarai & Nori (2006)** Adv. Phys. 55:1 ✓: 건조 모래 34–35°.
- 침출 무한사면: tanβ ≈ (γ'/γ_sat) tanφ ≈ 0.5 tanφ (φ 33° → ~18°) — 교과서 표준식 (원문 미확인 ?).

### D-M7-19. 침식 · 퇴적 판정 · 평형 앞빈 경사 (trend-check C12 · B1, 2026-11-22)
- **Larson & Kraus (1989)** CERC-89-9 (DTIC ADA222824) △: H₀/L₀ = M (H₀/(wT))³, M = 0.0007 — 위 (H₀/L₀ 큼) = 사주 · 침식. **Dalrymple (1992)** JWPCOE 118(2):193 △: P = gH₀²/(w³T), 경계 ~9,000 (= 2π/M 대수 변형, 원문 값 미확인). Dean Ω₀ 경계 ~2.3 (Kriebel 1986 ?) / ~3.2 (Kraus 1991 현장 ?).
- 계산 (w 0.035 m/s, H₀ 1 m): 너울 T 12 → H₀/L₀ 0.0045 vs MΩ³ 0.0095, P 19,100 (약한 침식, 임계 H₀ 0.69 m); 풍파 T 5 → 0.026 vs 0.131, P 45,800 (뚜렷한 침식, 임계 0.44 m).
- **Sunamura (1984)** GSA Bull. 95:242 (식 △): tanβ = 0.12·K^(−½), K = H_b/(g^½ D^½ T). D 0.275 mm → 너울 0.074 (1:13.6), 풍파 0.057 (1:17.7).
- Baldock et al. (2011) CE 58:214 △: 자유 장주기파는 육향 수송 ↑, 파군은 ↓; 가파른 berm + 작은 사주 → 해안선 후퇴. Masselink et al. (2016) CE 113:3 (BARDEX II) △. 시간당 앞빈 경사 변화율: 원문 못 열어 미확인.

### D-M7-20. 해빈 지하수 overheight · exit point · 표면 수분 (trend-check C8 · C10, 2026-11-22)
- **Kang et al. (1994)** △ (Hallin 2023 인용 · 검색 발췌): 파랑 해변 지하수위가 차폐 해변보다 최대 0.7 m 높음, 수조 내륙 점근 η∞ ≈ 0.62(Z_R − SWL). 침투 분포 xs–xR 선형, 최대 2/3(xR − xs).
- **Hallin et al. (2023)** Coast. Eng. doi 10.1016/j.coastaleng.2023.104376 ✓ 원문: Noordwijk overheight ~0.2 m 보정. 2 mm 표층 · van Genuchten θr 0.01 · θs 0.35 · α 0.035 (건조) / 0.070 (젖음) /cm · n 4.5 / 2.3. 과잉수 배수 dθ/dt = −(θ − θfc) ln2 / T_dry, T_dry 1.5 h.
- **Cartwright et al. (2006)** JGR doi 10.1029/2005JC003149 ✓: exit point = 반짝 (seepage face) / 무광 경계, swash · 저주파로 진동. exit point 낙하 v = (K/n) sin²β (Dracos 1963 · Turner 1993). 모세관 프린지 H_ψ ≈ 10σ/(ρ g d50) ≈ 0.25 m (0.3 mm, Turner & Nielsen 1997 식).
- **Namikas et al. (2010)** Geomorphology doi 10.1016/j.geomorph.2009.07.011 ✓ 초록: 포화 > 25 % · 중간 5–25 % · 건조 < 5 %, 지하수 깊이가 주 결정. **Schmutz & Namikas (2013)** ESPL ✓ 초록: 표면 수분이 수위 변화에 30–100 분 (얕을 때) · ~4 h (60 cm) 지연, 이력. **Schmutz & Namikas (2018)** Aeolian Res. ✓ 초록: 증발은 수위 깊이 90–100 cm 이상에서 의미.

### D-M7-21. swash 최대 유속 (trend-check C15, 2026-11-22)
- Inch et al. 2015 CSR 101:98 △: Perranporth 소산 해빈 Hs > 1.5 m 에서 유속 > 2 m/s, 오름 · 내림 비슷; Masselink & Hughes 1998 인용 — 완만 ~2 m/s, 가파른 3 m/s. Hughes & Baldock 2004 JGR doi 10.1029/2003JC002213 △: 1:23 에서 최대 내림 < 최대 오름, 고정점 최대 ≈ 지나가는 물가 속도. Puleo et al. 2000 △: 유속계 바닥 위 4 · 8 cm — 더 얇은 흐름은 측정 안 됨. Raubenheimer 2002 JGR △: 완만 해빈에서 NSWE 가 swash 속도 잘 재현. Kranenborg 2021 · Zhu 2022 △: 모델이 끝 근처 수심 · 속도 과대.
- Shen & Meyer 1963 (?): 끝 속도 U₀ = 2√(g h_b) → h_b 0.3–0.5 m 에서 3.4–4.4 m/s.
- 기대 (H₀ ~1 m, T 8–12 s, 1:10–1:20): 최대 오름 1.5–2.5 m/s · 내림 1.0–2.0 · 비 1.0–1.5.

### D-M7-22. IG 반사 · 경계 묶인 IG 조건 (trend-check C18 · B2, 2026-11-22)
- **Deltares (2021) "Boundary condition guidelines for XBeach"** (Rijkswaterstaat 공개 PDF) ✓ 원문: Hasselmann 묶인 IG 는 얕은 경계에서 IG 과대 — 경계를 **n = Cg/C < 0.9 · Hm0/d < 0.3** 에 두면 98 % 경우 IG 파고 오차 < 10 % (대략 d ≥ 3 Hm0). 개별 오차 최대 240 %. 대안: 가파른 인공 사면 연장 (너무 길면 IG 과소) · 경계 IG 감소계수 (4.1.1).
- **de Bakker et al. (2016)** JGR doi 10.1002/2015JC011268 ✓: 반사 판정 β_H = (h_x/ω)√(g/H_IG⁺), SWASH 수치 전이 ~4 (R < 0.75). **Bertin et al. (2018)** Earth-Sci. Rev. 177 △ 리뷰: β_b = (h_x/ω)√(g/h_b) ≲ 0.3 묶인 파 천수 우세 · ≳ 1 쇄파점 강제 우세; R = 0.2π β_H² (van Dongeren 2007 △), 현장 전이 β_H ≈ 3 (de Bakker 2014 · Inch 2017 △); 단파는 포화되나 IG 는 아님 → inner surf · swash 를 IG 가 지배, IG swash 포화는 Ruessink 1998b · Ruggiero 2004 · Sénéchal 2011 · Fiedler 2015 관측 △.
- **Inch et al. (2017)** CSR doi 10.1016/j.csr.2017.02.010 △ 초록: 쇄파대 IG 소산은 앞바다 에너지와 함께 커짐, 근해 IG 파고 최대 ~1 m (거대조차 소산 해변).

### D-M7-23. 젖은 해변 모래 반사율 (trend-check C19, 2026-11-22)
- **Nolet et al. (2014)** PLoS ONE 9:e112151 ✓ 본문: Sand Motor 석영 모래 (ρd 1.655, θs ~0.32), 400–700 nm 초기 급감 후 vol 5–25 % 에서 기울기 ≈ 0, 가시광 대비 "limited", specular 는 최소라 생략.
- **Lekner & Dorf (1988)** Appl. Opt. 27:1278 ✓: p = 1 − (1 − R̄)/n² = 0.475 (물), 완전 습윤 비 (1 − p)/(1 − pR_d) → R_d 0.2 / 0.35 / 0.5 에서 0.58 / 0.63 / 0.69. Ångström 1925 (경유 △): 모래 albedo 0.182 → 0.091 (비 0.50).
- **Zhang & Voss (2006)** Appl. Opt. 45:8753 ✓: 석영 섞인 모래는 Lekner–Dorf · Twomey 예측과 맞음, 불투명 ooid 는 잠기면 16 % 밝아짐. Twomey 1986 ✓ 초록 (메커니즘). Lobell & Asner 2002 ✓ 초록 (지수 감소, S 로 쓰면 토양 간 차 감소; 계수 미확인).

### D-M7-24. 쇄파대 setup · 파속 (trend-check C20 · C21, 2026-11-22)
- **Raubenheimer, Guza & Elgar (2001)** JGR 106(C3) 4629 doi 10.1029/2000JC000572 ✓ 원문: setdown 은 국소 선형 Sxx 로 잘 예측. 수심 1 m 안쪽 setup 기울기가 바깥의 ~2 배, K 이론은 안쪽에서 관측의 ~1/2. 물가 setup η/Hs₀ = 0.24 (맞춤) · 평균 0.26 (RMS 0.10), 완만한 쇄파대일수록 큼. K = 3γ²/(3γ² + 8): γ 0.78 → 0.19, γ_rms 0.42 → 0.062 (계산).
- **Catalán & Haller (2008)** Coast. Eng. 55:93 doi 10.1016/j.coastaleng.2007.09.010 ✓: 실험 내측 쇄파대 상대오차 — 선형 −7 %, solitary √(gh(1+H/h)) +18 %, 1.3√(gh) +24 %, shock +24 %, cnoidal +7 %, KD86 +3 %. 현장 관측은 대체로 solitary 식이 상한 (Inman 1971 · TG82 인용). Tissier et al. (2011) EJM-B 30:635 △: 쇄파대 평균 1.14 × 선형. Thornton & Guza 1982 △: 선형 대비 +20 / −10 % 안.

### D-M7-25. swash 빈도 · 쇄파대 파고 분포 (trend-check C22 · C24, 2026-11-22)
- **Erikson et al. (2005)** CE 52:285 doi 10.1016/j.coastaleng.2004.12.001 ✓ 일부: 마찰 없는 swash 지속 T_s = 2u₀/(g sinβ), T_s > T 면 uprush–backwash 상호작용, 마찰은 T_s 감소; 완경사 사례 T_s ≈ 2T. **Mase (1995)** JHR 33:397 ✓ 초록: bore 에너지 크면 상호작용으로 swash 주파수 하향, 약하면 파군 묶인 정상파 지배. Mase & Iwagaki 1984 △: 완만할수록 처오름 수 / 입사파 수 감소, ξ 로 결정. Mase 1989 JWPCOE 115:649 α(ξ) 식 미확보 (?).
- **Battjes & Groenendijk (2000)** CE 40:161 doi 10.1016/S0378-3839(00)00007-7 △ (원문 503, 2 차 출처 일치): 복합 Weibull — H < H_tr Rayleigh, 위는 k 3.6, H_tr = (0.35 + 5.8 tanα)h, H_tr/Hrms ≥ 2.75 면 Rayleigh. 수치 적분 (자체): H_tr/Hrms 0.8 / 1.0 / 1.2 / 1.6 → H1/3/Hrms 1.30 / 1.33 / 1.38 / 1.41, H1/10 1.49 / 1.52 / 1.58 / 1.73. Thornton & Guza 1983 △: 쇄파대에서도 대체로 Rayleigh. Wu et al. 2015 △: 강한 비선형파에선 BG 가 드문 큰 파를 과소.

### D-M7-26. swash 부유사 적응 시간 · 윗 swash 퇴적 조건 (fix-list T1, 2026-11-22)
- **Pritchard & Hogg (2005)** (D-M7-16 ✓): 침강 지연 (농도 이완 ~w_s/h) 은 윗 swash 에 약한 육향, bore 붕괴 pre-suspended 농도가 크면 (≳ 0.7Ĉ) 육향 유입이 해향을 넘음.
- **Zhu & Dodd (2013)** Adv. Water Res. 53:12–22 ✓ 초록: 시험한 q = q(u) 수송식 전부 **swash 전체 순 침식**. 완전 결합이면 침식 감소 (최대 처오름 감소 탓). **소류식에 h 의존** (q = q(h,u)) 을 넣거나 **내림 마찰계수를 오름보다 작게** 하면 중 · 윗 swash 퇴적 가능, swash 바닥 순 플럭스는 여전히 해향.
- **Zhu & Dodd (2015)** JFM 762:110–140 ✓ 초록: 부유사 이류식 완전 결합 — 부유 · 소류가 서로 다른 지형 신호, 평균 변화 ~2 mm/사건, bed-step ~10 cm 은 주로 소류 (내림 bore). 침강 · pre-suspended 결론은 초록에 없음 (원문 403).
- **XBeach 매뉴얼** (xbeach.readthedocs.io, latest) ✓: 식 87–88 T_s = max(tsfac·h/w_s, Tsmin), tsfac 기본 0.1 (0.01–1), Tsmin 0.5 s (0.01–10) — 단 현재 판은 oldTsmin = 0 이면 최솟값이 dtlimts·dt (1·dt) → 더 순간 평형. nonh 모드는 비대칭 · skewness 를 해상하므로 facua (0.175) 경험항 안 씀 (명시 없음, 추론). bermslope (0–1, 기본 0) = swash 를 목표 경사로 미는 행동 보정 (Roelvink & Costas, 제출 · 슬라이드 DSD-INT 2018 ✓: H/h > 1 또는 h < bermslopedepth 에서만, 시험값 0.1 · 0.2, 실측 1:7 vs 모델 1:15). 식 자체 미확인 (?).
- TU Delft 석사논문 "Improving XBeach NH predictions of the swash morphodynamics of intermediate-reflective beaches" △ (검색 요약만): bermslope 가 berm 성장 · 가파른 경사를 크게 개선하지만 폭풍에도 퇴적, 수직 berm 성장 과소. 원문 500.
- Incelli et al. (2015) △ (검색 요약): 초기 속도 · pre-suspended 농도 분포가 바닥 변화를 크게 바꿈. 연행 효율 ↑ → 육향.
- Mancini et al. (2021) △ 제목만: 비정수압 파 해상 모델에 파 내부 부유사 식 — 원문 403.
- 정리: 문헌상 NSW + 준정상 수송은 윗 swash 침식이 기본 (P&H · Zhu & Dodd 공통). 윗 swash 퇴적을 만드는 문헌 기작 = (a) 침강 지연 (T_s ~ h/w_s), (b) bore pre-suspended 고농도, (c) 소류 h 의존 · 내림 마찰 감소 (우리 -cfasym 이 (c) 의 마찰 쪽), (d) 행동 보정 bermslope. 시험 순서: (a) 는 옵션 하나라 먼저 (`-tsfac=`), (b) 다음.
- **Zhu & Dodd (2020)** Adv. Water Res. 146:103756 doi 10.1016/j.advwatres.2020.103756 ✓ 초록 (원문 403): 연행 ∝ 이동상 bore 에너지 감쇠율 (해석식 · 새 shock 조건), bore 연행이 전단 연행보다 우세, bed-step 은 소류 특징이고 부유 연행이 그 성장을 막음. Jongedijk (2017, TU Delft MSc) △ 검색 요약: XBeach NH 는 오름 농도를 크게 과소 · swash 는 늘 침식 예측, TKE 보정으로 개선. Bakhtyar et al. (2009) △: 오름 순간 수송 > 내림.
- 우리 구현 (T1, trend-check "T1 시험"): 도약 소산은 교과서 hydraulic jump 식 (Δh³/(4h₁h₂) × 유량) — Zhu & Dodd 2020 의 이동상 보정 · 연행 효율은 원문 미확인이라 k → k_b → Soulsby–van Rijn 경로 (XBeach 식 33 과 같은 꼴) 로 대신.

### D-M7-27. swash 맨 위 침식 · 얇은 흐름 수송 상한 · 침투 (fix-list T1 계속, 2026-11-23)
- **Li, Hu, Pähtz, He & Cao (2017)** J. Hydraul. Res. 55(1):114–120 doi 10.1080/00221686.2016.1212942 (arXiv 1608.06710) ✓ 원문: swash 위상 해상 모델의 표준 수송식 (Grass · Bagnold · MPM · van Rijn · Bailard) 은 얇은 swash 에서 함축 농도가 (1 − p) 의 최대 10⁵ 배. 시험용 상한 q = min(A_G u³, (1 − p) h u) 만 걸어도 결과가 **질적으로** 바뀜 — 표준식은 사건 뒤 swash 전체 침식 · bed-step, 상한식은 퇴적 영역이 넓고 최종 단면에 퇴적 (육향, 현장과 같은 방향) · bed-step 없음 · 혹. 원인: 표준식은 "얇은 수심이 실을 수 있는 모래 양을 제한" 하는 걸 무시. h 곱한 PH 식 (q = A h^k u³) 은 초과를 줄이지만 없애진 못함. 저자들은 상한을 "더 나은 모델" 이 아닌 민감도 시험으로 명시. Garcia & Parker (1991) 부유 농도 상한 0.3.
- **Kelly & Dodd (2010)** JFM 661:316–340 ✓ 초록: 완전 결합 NSW–Exner 도 swash 전체 순 해향, 결합이 윗 1/3 의 해향 수송을 크게 줄임.
- **Masselink & Li (2001)** Mar. Geol. 176 ✓ 초록: 침투는 오름–내림 비대칭을 키워 앞빈을 가파르게 하지만, 한 주기 침투량이 오름 부피의 ~2 % 를 넘어야 (K > 1 cm/s ≈ D50 > 1.5 mm) 효과. Butt et al. (2001) △: 임계 입경에서 침투 효과가 해향 → 육향으로 바뀜. → 우리 D50 0.25 mm 에선 **침투는 주 원인 아님** (후보에서 내림).
- 우리 모델과 비교: C_eq 상한 0.5·C_max = 0.05 (XBeach) 는 Li 의 (1 − p) 0.6 보다 엄격 — 평형 농도는 이미 묶임. 단 hC_eq = A_ss Ex^2.4 는 상한 아래에선 h 무관 (q(u)). 측정으로 볼 것: 맨 위 침식 칸에서 (1) 상한이 실제로 걸리는 시간 비율, (2) 연행이 오름 · 내림 · 어느 수심 구간에서 나오는지.
- **측정 (2026-11-23, t1probeTs · t1probeS, `tools_probe.py`)**: 맨 위 최대 침식 칸 (b0 +0.78–0.80) 의 순 연행은 거의 다 **내림 h 0.5–2 cm 얇은 막** (900 s 중 ~110 s) 에서 나옴 (+11–13 mm, morfac 전). 오름은 C (0.010–0.015) > C_eq (0.004–0.006) 라 침강만. 윗 swash 내림 C_eq 0.013–0.021 = 오름의 3–4 배 (C_eq ∝ 1/h), 상한 (0.05) 은 내림 시간의 15–30 % 만 걸림. 윗 swash 내림 이류 플럭스 = 오름의 1.5–2 배.
- **Puleo et al. (2000) · Puleo 조석 주기 연구 (JCR)** △ 검색 요약: 부유 농도는 가속 오름 (bore · swash 앞) 에서 최대, 내림은 대체로 작음. 평균 오름 SSC 가 내림보다 46–108 % 큼. → 우리 모델 C_b > C_u 는 **반대 추세**.
- **Lanckriet, Puleo & Masselink (2014)** JWPCOE "Comprehensive field study of swash-zone processes II: sheet flow sediment concentrations during quasi-steady backwash" △ 검색 요약: 내림 sheet-flow 층 두께 6–18 mm, 부피 농도 0.2–0.3 에서 선형 → 멱함수 전이. → 내림 막 h ≲ 2 cm 는 흐름 전체가 sheet-flow 층 — 수송은 부유가 아니라 sheet flow · 소류.
- **Delft3D SedThr** △ (ESurf 2017 보충자료 morphology 파일): "minimum water depth for sediment computations", 예시 0.05 m (기본값은 미확인). 얕은 곳에선 부유사 원천을 계산하지 않는 관행.
- 시험 (T1c): `-sushmin=` — h < 값이면 C_eq = 0 (연행 없음, 침강 · 이류만; 소류는 그대로). 값 = Lanckriet sheet-flow 상한 0.02 m · Delft3D 예시 0.05 m 두 가지.

### D-M7-28. 얕은 경계의 묶인 IG — 감소계수 vs 깊은 경계 + 인공 경사 (fix-list T2 · T3, 2026-11-23)
- **Deltares (2021) "Boundary condition guidelines for XBeach simulations"** (11205758-029-GEO-0003, 2021-03-19, Rijkswaterstaat BOI) ✓ 원문 (PDF 추출):
  - Hasselmann (1962) 묶인 IG 는 얕은 경계에서 과대 — η = −S_xx / (ρ(gh − c_g²)), c_g → √(gh) 에서 발산. XBeach `nmax` 는 c_g ≤ nmax·√(gh) 로 자름 (적정값 미정).
  - 4.2.1 시험 (Hs 9 m, Tp 12 s, 20 m 경계 vs 50 m): **경계 감소계수는 해법이 아님** — 경계 IG 를 줄여도 영역 안 짧은 파 군 강제가 국소 수심과 평형이 아니라 IG 가 금세 다시 커짐. 감소량과 무관. Zhang et al. (2020) 보정 · 룩업 표 · Reniers (2002) 모두 같은 이유로 부적합.
  - 해법: **경계 수심 ≈ 3·Hs 이면서 n = c_g/c < 0.9**. 격자를 줄이려면 그 깊이까지 **인공 경사**: 시작 수심에서 n < 0.9 또는 Hm0/d < 0.3 이면 1:10, 아니면 (n > 0.9 · Hm0/d > 0.3) 1:50 → 물가 IG 오차 최대 20 %, 대부분 < 10 %. n > 0.96 은 시험 안 함. 경계 파고는 de-shoaling 으로 맞춤.
- 우리 경우 (fix-list T2): 경계 3.3 m · n 0.97 → 지침 밖 (시험 범위도 밖). Deltares 결론대로면 fix-list T2 의 "경계 IG 감소계수" 안은 **버림**, 깊은 경계 + 인공 경사가 정답 — 단 깊은 경계 실행의 에너지 손실 (T3) 이 선결.

### D-M7-29. 무작위 위상 (시드) 불확실성 (fix-list T5, 2026-11-23)
- **Rutten, Torres-Freyermuth & Puleo (2021)** Coast. Eng. 166:103869 doi 10.1016/j.coastaleng.2021.103869 △ (초록 · NCK 요약): 같은 스펙트럼 · 다른 무작위 위상만으로 극한 처오름 불확실성 **최대 31 %** — 실행 한 번은 과소 · 과대 어느 쪽도 될 수 있음. 학회판: Hs 2.5 m · Tp 10 s, 이동상 7 h, 고정상 spin-up 75 min.
- Duck 위상 실현 연구 △ (검색 요약): 쇄파대 안 IG 변동이 평균 IG 높이의 25 % 넘음. de Wit et al. (NCK 2023) △: 서로 다른 위상 100 회 앙상블 평균으로 확률 결과.
- 우리 경우: 지금까지 A/B 시험은 모두 시드 1234 고정 — 설정 차이 비교 (같은 강제) 엔 오히려 유리하지만, **문헌 추세와의 절대 비교는 실현 하나**라 ±25–30 % 를 각오해야 함. T5 방향: 시드 옵션 (`-seed=`) 을 두고, 결론 실행은 시드 3–5 개로 산포 확인. 수렴 실현 수는 원문 미확인.

### D-M7-30. 쇄파 지수의 주기 의존 (fix-list T4 사전 조사, 2026-11-23)
- **Coastal Wiki "Breaker index"** (Battjes 1974 · Camenen & Larson 2007 인용) △: 쇄파점 γ_b ≈ 1.06 + 0.14 ln ξ (ξ = 쇄파점 Iribarren), 실험 산포 큼. ξ < 0.4 spilling · 0.4–2 plunging · > 2 surging. → 같은 경사에서 너울 (ξ 큼) 은 γ_b 가 커 **더 얕은 곳에서 부서짐** = "덜 부서짐" 의 일부는 물리. Kaminsky & Kraus (1993) 멱함수형은 원문 미확인.
- 함의: T4 판정은 주기 의존을 이미 넣은 기준 (C1 의 γs = 0.19 + 1.05 β/kh, D-M7-12) 대비 초과분만 결함으로 봐야 함 — C1 판정이 그 기준이었으므로 T4 는 유지. Kennedy et al. (2000) 쇄파 시작 · 종료 상수 (η_t 문턱 · T*) 는 원문 (JWPCOE 126(1):39) 미열람.

### D-M7-31. 분산 격자 비쇄파 수치 소산 — 재구성 · 제한자 (fix-list T3 사전 조사, 2026-11-23)
- **Shi, Kirby, Harris, Geiman & Grilli (2012)** Ocean Modelling 43–44:36–51 (FUNWAVE-TVD; CACR-11-04 v2.0 보고서판 ✓ 원문 PDF): 옛 FUNWAVE (비엇갈림 FD + ABM4) 는 격자 Nyquist 근처 잡음 · 약한 불안정 → 주기적 소산 필터가 필요했고 쇄파 구역에서 더 자주 걸었음 (필터가 비쇄파 에너지도 깎는 원인). 새 판: 유한체적 MUSCL-TVD **최대 4 차** (Yamamoto 1998 · Erduran 2005, (κ1, κ2) = (1/3, 1)), **van Leer 제한자** — Erduran et al. (2005) 가 3 차에서 minmod 보다 정확함을 보였고 Tehranirad (2011) 처오름 시험으로 확인. Courant 0.5. 쇄파 = H/h > 0.8 (Tonelli & Petti 2009) 에서 NSWE 로 전환. 스펀지: R_sponge 0.85–0.95, A_sponge ~5.
- 우리 바깥 격자 (SandGrid.usf): KP07 2 차 재구성 + **generalized minmod (θ 1.3)** — 극값 (파 마루 · 골) 에서 기울기를 깎아 1 차로 떨어짐 → 먼 거리 전파에서 진폭 손실. 6 m 경계 (484 m, Tp 12 s 면 ~5 파장) 에서 비쇄파 에너지 70 % 손실 (C25) 의 **1 순위 후보**.
- T3 시험안: 평탄 6 m 수로 비쇄파 규칙파로 거리별 H 감쇠 측정 — θ 1.0 · 1.3 · 2.0 (KP07 허용 범위, 클수록 덜 소산) · 격자 25 → 12.5 cm. 감쇠가 θ · Δx 에 민감하면 재구성 문제 (→ 3 차 · van Leer 검토), 둔감하면 쇄파 판정 오작동 (ν 진단) · 스펀지 · 마찰 순으로.

### D-M7-32. 얇은 물 부유 용량의 매끄러운 수심 제한 (T1d, 2026-11-23)
- 근거: **Pritchard & Hogg (2005)** 는 Grass 식에 수심을 곱한 q = A h u³ 로 얇은 swash 의 수송 용량을 제한 (Li et al. 2017 ✓ 원문이 인용 · 시험: PH 식 h^k (k 0.8 · 1.0 · 1.3) 이 농도 초과를 크게 줄이나 없애진 못함). Zhu & Dodd (2013) ✓ 초록: q 에 h 의존을 넣으면 중 · 윗 swash 퇴적 가능.
- 우리 식: C_eq = A_ss Ex^2.4 / max(h, h_c) (상한 0.5 C_max 그대로) → h < h_c 에서 hC_eq = A_ss Ex^2.4 · h/h_c (PH k = 1 꼴), h ≥ h_c 는 기존과 같음. `-sushmin` (D-M7-27, 날카로운 문턱 ✘) 의 매끄러운 대안.
- h_c 값: Lanckriet et al. (2014) 내림 sheet-flow 층 6–18 mm 의 상단 → 0.02 m, Delft3D SedThr 예시 0.05 m. 둘 다 시험 (문헌 직접 값 아님 — 규모 근거).

### D-M7-33. swash 오름/내림 수송 효율 비대칭 (T1 구조 대안, 2026-11-23)
- **Masselink & Hughes (1998)** Cont. Shelf Res. 18(10):1179–1199 ✓ 초록: 자연 해빈 swash 27 사건, Bagnold (1963, 1966) energetics 수송식 검증 — **오름 비례상수 ≈ 내림의 2 배**. 두 위상의 성격 (오름 감속 · bore 난류 / 내림 가속) 을 기존 식이 못 담는다고 결론. 계수 원값은 원문 미열람.
- Puleo 조석 연구 △ (D-M7-27): 오름 평균 SSC 가 내림보다 46–108 % 큼 — 같은 방향.
- 우리 대응 후보: 안쪽 격자 swash 에서 부유 C_eq (또는 연행) 에 오름/내림 비 ~2 — `-cfasym` (소류 마찰 오름 ×2, Conley & Barnes) 의 부유사 짝. 문헌 계수 하나로 정해지는 장점, 원인 (bore 난류 · 얇은 내림) 을 직접 해상하진 않는 경험 보정이라는 단점. T1d 까지 네 처방 실패 (trend-check) 뒤의 구조 선택지.
- t1d 결과: 매끄러운 수심 제한 (D-M7-32) ✘ — 너울 윗 swash −0.201 → −0.387 (h_c 0.02) · −0.267 (0.05).
- **T3 결과 (2026-11-23)**: 평탄 수로 대신 같은 단면에서 진폭 · θ 시험 — H₀ 0.3 무손실, θ 1.0 · 1.3 · 2.0 같음 → minmod 극값 깎임 가설 ✘. 손실은 Hs/h ≈ 0.26 포화 쇄파 (D-M7-12 Raubenheimer 산포 안). FUNWAVE-TVD 식 4 차 재구성 · van Leer 로 바꿀 이유 없음.

### D-M7-34. 지침 경계에서 처오름 Stockdon ~0.5 — 문헌 대조 (T2 남은 것, 2026-11-23)
- **Stockdon et al. (2006)** CE 53:573 ✓ 초록 (USGS): S_IG 는 H₀ · L₀ 로만 (앞빈 · 쇄파대 경사와 유의한 선형 관계 없음), 소산형은 setup · swash 모두 H₀L₀ 만. R2 오차 bias −17 cm · RMS 38 cm. 중간 · 반사형 해변은 앞빈 경사 평균화로 큰 상대 오차. Stockdon et al. (2014) △: 극한 조건 setup 은 수정 필요.
- **de Bakker, Tissier & Ruessink (2014)** Cont. Shelf Res. 72:73–82 ✓ 초록: 1:80 · 1:30 해변 현장, ≳ 0.017–0.025 Hz IG 는 물가에서 강하게 소산 (진행파), 더 낮은 주파수는 정상파 · 소산 적음. 반사계수는 정규화 경사 β_H = (β/ω)√(g/h) 로 정해짐 (Ruessink 1998, Battjes et al. 2004 △): 완만 (mild-slope) 영역이면 IG 쇄파가 소산 지배. 2016 SWASH 연구 △: 저경사 해변에서 IG–IG 상호작용 → 고조파 · IG 쇄파.
- 우리 단면: Dean A 0.1 쇄파대 경사 ~0.01 (x 300 m), IG 100 s · h 2 m 에서 β_H ≈ 0.35 — mild-slope 영역 경계 → IG 물가 소산이 물리적으로 큼. Stockdon S_IG 가 경사와 무관하다는 점과는 긴장 (자료 해변 다수가 이보다 가파른 쇄파대). 판단: 0.5 는 (a) 실현 산포, (b) 완만 단면의 IG 소산 (물리), (c) 모델 IG 생성 부족 중 어느 것인지 미정 — 시드 3 개 (t2s*) 로 (a) 먼저.
- **시드 (T5)**: 지침 경계 시드 4 개 R2 / Stockdon 0.47–0.53 (±6 %), setup 0.44–0.48 → 실현 산포 아님.
- **Martins et al. (2022)** Ocean Modelling △ (검색 요약, 원문 링크는 HTML 반환): 깊이 적분 모델은 물가 setup 을 **최대 2 배까지 과소** 예측할 수 있음 — 1:14 앞빈에서 최대 setup 을 vortex-force 식 10–15 %, radiation stress 식 30 % 과소. 물가의 가장 큰 차이는 **swash 과정** 기원 (위상 해상 시뮬). **Raubenheimer et al. 2001 · Apotsos et al. 2007** (Bertin 그룹 발표 자료 △): LHS64 기반 모델의 물가 setup 심한 과소. Apotsos (2007) △: roller 비선형 강제가 setup 에 중요. Guérin et al. (2018) OM 123:86 △: 쇄파대 순환이 setup 에 주는 영향 (3D).
- 판단: 우리 setup 0.44–0.48 × Stockdon (η/Hs₀ 0.13–0.14) 은 깊이 적분 모델의 알려진 과소 범위 (최대 ×0.5) 끝. roller 운동량 (`-breakroller` 옵션 존재) 시험이 문헌상 첫 후보.
- **⚠ 정정 (D-M7-31 · D-M7-34 의 T3 · T2 · 시드 · C1 결과)**: 깊은 경계 실행은 바깥 격자 분산이 꺼진 NSWE 였음 (줄 > 1024 에서 조용히 끔, m3-log #83). 위 "T3 결과 · 실제 쇄파" · "시드 0.5" · "C1 너울 0.85–1.1" 은 무효 — 분산 켠 재실행으로 대체 예정. 3.3 m 경계 결과와 문헌 조사 자체는 유효.
- **재실행 (분산 켬, #83 뒤)**: T3 손실은 버그 · 실제 천수는 선형. T2 지침 경계 (Dean 5.5 m + 1:10 → 11 m) R2 1.07 · S_IG 1.06 · setup 1.25 × Stockdon ✔ — Deltares 2021 권고가 우리 모델에서도 맞음. C1 쇄파대 Hs/h 식의 ~2 배 (T4 실제).

### D-M7-35. 기준 해변 = Narrabeen–Collaroy (호주 NSW) — 기본값 근거 (2026-11-24)
- 사용자 결정: 바닷가 하나를 정해 그에 맞춘다 → Narrabeen (공개 자료 최다 · 미세조석 · 너울 우세 · 지금 모델 범위와 맞음).
- **Turner et al. (2016)** Sci. Data 3:160024 ✓ (원문 [PMC4828941](https://pmc.ncbi.nlm.nih.gov/articles/PMC4828941/)): 입경 고운~중간 석영 모래 **D50 ≅ 0.3 mm** (탄산염 ~30 %) · 미세조석 반일주조, **평균 대조차 1.3 m** · 심해 **평균 Hs ≅ 1.6 m, Tp ≅ 10 s, SSE 너울 우세** · 폭풍 기준 **Hs 3 m (0.95 분위)** · 연안 파랑은 **수심 10 m** 에서 제공 (SWAN 변환) · 북쪽 소산–중간 (RBB–TBR 사주 하나), 남쪽 중간–반사 (LTT) · 수심 20 m 까지 단면 자료 (Dryad doi:10.5061/dryad.28g01, 98 MB — 아직 받지 않음).
- **Dean 계수**: Dean (1987) A = 0.067 w_s^0.44 (w_s cm/s, D-M3-6 에서 확인한 Bosboom & Stive 7.2.2). w_s = Soulsby (1997) 식, d 0.3 mm · s 2.65 · ν 1e-6 → D* 7.59 → **w_s 4.5 cm/s → A ≈ 0.13 m^⅓** (계산). 탄산염 30 % 는 밀도를 낮춰 w_s 를 조금 줄임 (무시). 실측 단면 맞춤 값은 Dryad 자료로 확인 예정 △.
- **전면 (foreshore) 경사**: Narrabeen 실측 tanβ 원문 확인 못 함 (Vos et al. 2020 GRL CoastSat 경사 · Swansea 논문 403) — 지금 1:15 유지 △.
- **경계 수심 결정**: 폭풍 기준 Hs 3 m 에서 Hm0/d < 0.3 → d ≥ 10 m. 자료의 연안 파랑 지점도 10 m → **바깥 경계 10 m 고정** (Dean 5.5 m + 1:10). 평균 파 (1.6 m) 에서 3.3 m 경계는 Hm0/d 0.48 로 지침 밖. 자동 결정은 불필요: 고정 깊은 경계 비용 +3 % (m3-log #84).
- **모델에 없는 것**: 사주 (Dean 평형 단면은 사주 미포함) · 조석 1.3 m · 해안 방향 사주-이안류 구조. 후속.

- **측정 (m3-log #85)**: Narrabeen 기본값 (A 0.13 · H0 1.6 · Tp 10 · 10 m 경계) 너울 R2 1.41 · S_IG 1.09 · setup 1.83 × Stockdon. A 만 0.1 로 → setup 1.33 · R2 1.22. 같은 파랑 (H0 1.5 Tp 12) 에서 A 0.13 → setup 1.72 (A 0.1 은 1.25, #84).
- **Raubenheimer, Guza & Elgar (2001)** JGR 106(C3) △ (초록, doi 10.1029/2000JC000572): 물가 setup 은 쇄파대 전체 지형에 좌우되며 **쇄파대 경사 (평균 수심/폭) 가 완만할수록 커짐**. 물가 쪽으로 갈수록 모델 과소. → 우리 모델은 반대 방향 (가파를수록 커짐) — fix-list T8.
- **Hanslow & Nielsen (1993)** △ (검색 요약): 소산 해변 최대 setup 은 경사 무관. NSW 현장 자료 — Narrabeen 대조용으로 원문 확인 필요.

### D-M7-36. Narrabeen 실측 단면 · 파랑 · 조석 분석 (2026-11-25, `tools_narrabeen.py`)
- 자료: Turner et al. (2016) Dryad 갱신판 ✓ (측량 1976-04 ~ 2019-11, 단면 PF1 · 2 · 4 · 6 · 8 각 ~650 회 · 해저 측량 2011–2015 11 회 · 10 m 지점 시간별 파랑 1979– · 15 분 조석). Docs/research/csv/ (커밋 안 함). 사용 조건: Data Descriptor 인용.
- **전면 경사** (z −0.5 ~ +1.0 m AHD 직선, 월별): tanβ 중앙 PF1 0.092 · PF2 0.089 · PF4 0.087 · PF6 0.093 · PF8 0.074 (사분위 0.06–0.12) → **≈ 1:11** (지금 1:15 는 완만).
- **Dean A** (물가 z 0 기준, h 0.5–10 m 맞춤): 중앙 PF1 0.175 · PF2 0.215 · PF4 0.228 · PF6 0.210 · PF8 0.146, 전체 0.191 → **≈ 0.2**. 입경식 0.13 (D-M7-35) 보다 ~1.5 배 가파름 — Bosboom & Stive 의 "같은 입경에서 ~2 배 차" 범위. 물가에서 수심 3.3 / 5.5 m 까지 ≈ 80 / 140 m (Dean A 0.2 → 5.5 m 에서 144 m 와 맞음), 10 m 까지 250–480 m.
- **5.5 → 10 m 실제 경사 1:27–1:70** — 우리 1:10 인공 경사는 지침 (Deltares) 대로 계산 절약용, 실제와 다름 (경계 근처라 영향 작다고 봄 — #84 6 m · 11 m 수렴).
- **사주**: 대부분 측량에서 물가 40–100 m · Dean 맞춤보다 +0.4–2.6 m 높은 혹 (중앙 +1 m). PF8 (남쪽) 은 250–300 m. **Dean 단면에 없음** — 맞춤 rms 0.2–0.8 m 의 대부분.
- **파랑 (PF4 앞 10 m, 1979–)**: Hs 평균 1.06 · 중앙 0.97 · 95 % 1.95 · 99 % 2.74 · 최대 5.27 m. Tp 중앙 9.4 s (사분위 8.2–11.0), Hs > 3 m 일 때 12.1 s. 방향 중앙 104° TN (91–111). → 심해 1.6 m 가 만 안에서 ~1.0 m 로 (굴절 · Long Reef 차폐). 우리 `-waveh0` 는 바깥 경계 (10 m) Hs 그대로라 **이 값을 바로 씀**.
- **조석**: −0.93 ~ +1.12 m AHD (1–99 % −0.74 ~ +0.86) — 모델 없음 (후속).
- **기본값 결정**: A 0.2 · 전면 1:11 · 경계 Hs 1.0 m · Tp 9.5 s · 경계 10 m. 사주 · 조석은 후속.

### D-M7-37. 병렬 문헌 조사 5 묶음 (2026-11-25, 서브에이전트 — ✓ 원문 · △ 초록/2 차)
**(1) 쇄파 기준 · 식 계수**
- **Raubenheimer, Guza & Elgar (1996)** ✓ 원문 (WHOI Publications/049.pdf): γs = (0.19 ± 0.09) + (1.05 ± 0.15) β/kh, r ≈ 0.8, **포화 쇄파대 센서만**, 2288 점 bin 가중 회귀. → D-M3-21 의 "계수 미확인" 해소.
- **Raubenheimer, Guza & Elgar (2001)** ✓ 원문 (WHOI 069.pdf) 식 (10): **η_shore/H_s0 = 0.019 + 0.003/β_av** (RMS 0.06, 사주 해변 0.01 ≤ β_av ≤ 0.04). β_av = h_av/Δx, Δx = 물가 ~ 쇄파대 바깥 끝 (γs > 0.45 가장 바다 쪽, △ OCR). 상수 맞춤 0.26 (RMS 0.10). Iribarren 형 대안 0.336 − 0.628 β_av/√(H_s0/L0) (△ 분모).
- **Kennedy et al. (2000)** △ (2 차: Engineer 53(2) 2020): ν = B δ_b² (h+η) η_t, δ_b 1.2, η_t^(I) 0.65√(gh) → η_t^(F) 0.15√(gh) 를 T* = 5√(h/g) 동안 선형, B = 1 (η_t ≥ 2η_t*) · 0 (≤ η_t*) · 중간 η_t/η_t* − 1 (원문 확인 필요). 재보정: Chen 2000 사주 0.35 · Choi 0.45.
- **Ting & Kirby 1994** △: h 0.40 m + 1:35, spilling H 0.125 T 2 s · plunging H 0.128 T 5 s. **Hansen & Svendsen 1979** ✓ (Bacigaluppi · K&R 2018): h0 0.36 m, 1:34.26 (논문마다 32.26 오타), 051041 T 2 s H 0.036 · 031041 T 3.33 s H 0.043. **두 실험 모두 수치 파일 공개본 없음** (FUNWAVE simple_cases 에도 없음) → 그림 디지타이즈 또는 저자 요청.
**(2) setup 과대 원인**
- 문헌의 위상 해상 모델 setup 오차는 대부분 **과소** (roller 누락 · swash — Apotsos 2007 △, Martins 2022 △, Guérin 2018 △ 3D 순환 ≤ 17 %). 우리 과대는 반대 → roller 누락은 원인 아님.
- Kazolea & Ricchiuto 2018 △: Kennedy 형 와점성은 "the amount of viscosity obtained is not enough" (정상 도수). Karambas 계열 △: 운동량 보존 안 되면 안쪽 setup 매우 나쁨 (파고 감쇠는 괜찮음).
- 판단: **소산 부족 → 남은 운동량 플럭스가 물가에서 setup 으로**. 쇄파대 가파를수록 소산 거리 짧아 커짐 (T8 설명). 점검: setup 측정 정의 (Stockdon = 움직이는 물가 처오름 평균, 젖음 문턱 차이) 도.
- Hanslow & Nielsen 1993 0.38 H0rms 계수 원문 미확인.
**(3) Narrabeen 검증 자료**
- Beuzen et al. 2019 NHESS ✓: 고정 lidar 1 년 시간별 처오름 8328 건 — **원자료 비공개**, GP 학습/시험 466 건만 공개 (Zenodo 10.5281/zenodo.3401739 · GitHub). Stockdon RMSE 0.36 m · B 0.21 m (부호 △).
- Harley et al. 2017 Sci. Rep. ✓ (2016-06 ECL): 심해 Hm0 6.5 m · 74 h · 106° · 최고 수위 1.29 m → **Narrabeen 육상부 평균 −103 m³/m**. 비교: 1997 8.4 m/152° −76 · 2007 6.9 m/149° −73 · 2015 8.1 m/160° −62 · 1986 7.2 m/136° −58 — 파향이 Hs 보다 중요.
- Phillips et al. 2019 JGR-ES ✓: 2015-04 폭풍 뒤 76 일 berm 회복, 조석 주기별 1–2 m³/m/day (흔함), 순 0.7 m³/m/day, berm 높이는 대조–소조 총수위 지배. 자료 Dryad doi:10.5061/dryad.774c492 (424 KB). Phillips 2017 △: 해안선 회복 ~0.2 m/day, 사주 붙으면 3–4 배.
- Short 1985 ✓: 이안류 간격 침식기 300–500+ m · 퇴적기 170–250 m.
**(4) 조석**
- 최소 구현: 경계 평균 수위 η₀(t) (M2, 진폭 0.6–0.9 m, 시작 ramp) · 지하수 바다 쪽 수두 = 평균 수위 (seepage face 허용) · 한 주기 spin-up · **morfac 은 바닥에만 (조석 압축 금지 — 지하수 감쇠 길이가 √MF 로 틀어짐)** · 비교는 주기 끝에서만 (Reyns ✓, Roelvink 2006 △).
- XBeach zs0file ✓ · SWASH BOUNDCOND FOURIER/SERIES + SMOOTHING ✓. Housego 2023 ✓: 과고 ~ kA² cotβ (Nielsen 1990), 현장 감쇠율이 위상 지연율의 2–3 배. 우리 값 (K 5e-4, Sy 0.3) 감쇠 길이 11–15 m · 과고 0.2–0.3 m (계산 △). Turner 1997 △ NSW 지하수 평균 > MSL + 1.2 m.
- 상승 조석 = swash 퇴적 · 하강 = 침출로 침식 (Duncan 1964 · Turner 1993 · Masselink & Turner 2012 △).
**(5) GPU 최적화**
- Celeris Advent ✓ (CPC 2017): MS92 + KP07 FVM-FDM, 삼중대각 CR (Zhang 2010), 단정밀도로 충분. Celeris-WebGPU 소스 ✓: **Madsen 모드는 삼중대각 계수를 지형이 바뀔 때만 갱신**, Courant 0.15 (P-C 0.25).
- Zhang, Cohen & Owens 2010 ✓: 시간은 일량보다 단계 수에 좌우, 64–128 은 PCR, 512 이상은 CR+PCR 혼합 유리, 큰 시스템은 CR 몇 단계로 줄여 shared 로.
- FUNWAVE 체크리스트 ✓ "DX/h > 1/15" — 우리 25 cm 는 h > 3.75 m 에서 위반 (10 m 경계 dx/h 0.025). 파장당 80–100 점 △ 이면 10 m · Tp 10 s (L ≈ 94 m) 에서 dx ~1 m 가능. one-way nesting 격자비 ≤ 4 △ (Choi 2022) — 우리 0.25 → 0.05 = 5.
- 후보 (효과 순, 추정): ① 지형 고정 동안 PCR 계수 미리 분해 (morph · 쇄파 깊이 바뀌면 갱신) ② 바깥 깊은 쪽 dx 0.5–1 m (칸 · 서브스텝 동시 감소) ③ y 줄 (N 51) 작은 PCR/Thomas ④ x 줄 CR 2 단계 + 512 PCR ⑤ Courant 0.13 → 0.15–0.25. 정밀도는 fp32 유지.

### D-M7-38. 쇄파 소산 보강 — FUNWAVE 기본은 하이브리드, 우리 정적 ν 는 Kennedy 의 1/3–1/6 (2026-11-25, 서브에이전트)
- **FUNWAVE-TVD 문서 ✓** "Default is shock-capturing type breaking" (SWE_ETA_DEP ≈ 0.8, 셀에서 분산 끄고 NSWE). **breaker.F 소스 ✓** 주석: 충격 포착 쇄파일 때 "this subroutine is only used for demonstration or calculating bubbles or foam". 기본 분기 ν = (h+η)·Cbrk2·√(gh) (= 우리 포트), `VIS_KENNEDY_ORIGINAL` 분기 ν = cap1·|η_t|·B. T_brk = 10√(h/g) 식은 주석 처리. → **우리는 FUNWAVE 의 보조 기능만 옮기고 분산은 켠 채 — 실제 소산 기구 (충격 포착) 가 빠져 있음.**
- **Kennedy 2000** ✓ (2 차: Papoutsellis 2019 §3.1 · FUNWAVE 문서): ν = B δ_b² (h+η) η_t (동적), δ_b 1.2, B = 0 (η_t ≤ η_t*) · η_t/η_t* − 1 · 1 (≥ 2η_t*), η_t* = 0.65√(gh) → 0.15√(gh) 를 T* = 5√(h/g) 동안 선형. Vincent & Briggs 재보정 0.45/0.35. 쇄파 중 η_t 0.3–0.6√(gh) 면 ν ≈ 0.43–0.86 h√(gh) — **우리 0.15 h√(gh) 의 3–6 배** (계산).
- Papoutsellis 2019 ✓: Kennedy 형 EVM 도 Ting & Kirby 에서 setup **과소** — 문헌 오차 방향은 과소. Cienfuegos 2010 △: Kennedy 는 안쪽 쇄파대 파고 과대 (원저자도 보고).
- Bacigaluppi 2019 ✓: 하이브리드 기본 γ 0.6 (0.3 은 막대 시험만) + 기울기 φ 30°, 종료 Fr_b < 1.3. 하이브리드는 격자를 고울수록 "instabilities, that lead to a blow up". Kazolea & Ricchiuto 2018 (인용 ✓): EVM 은 격자 둔감, 하이브리드 민감.
- **켜짐 시간 4–6 %**: 1 차 수치 없음. 추정 (ν 는 앞면만, 앞면 길이 1–2H / 파장) 3–7 % → **이상하지 않음 — 문제는 ν 크기 · 분산 켠 채 앞면이 undular 로 퍼짐**.
- Schäffer, Madsen & Deigaard 1993 ✓ (CE 20:185): MS 계열용 roller (국소 경사 판정). 상수 φ_B 20° (MSS97) / 32° · φ_0 10° · t½ T/5 · f_δ 1.5 · roller 속도 1.3√(gh) △.
- **시도 순서**: ① ν 를 Kennedy 원식 (동적 · B 램프 · η_t* 감소) ② 시작 문턱 0.3 vs 0.45/0.35 · 0.65/0.15 비교 ③ 쇄파 칸 분산 끄기 (하이브리드, H/h > 0.8 · Fr_b < 1.3) — 격자 불안정 위험이라 ① 뒤 ④ Schäffer roller ⑤ T_brk = 10√(h/g).

### D-M7-39. 공개 검증 자료 (2026-11-25, 서브에이전트 — 받지 않음)
- **USGS DS602 (Stockdon & Holman 2011)** ✓ 퍼블릭 도메인, https://pubs.usgs.gov/ds/602/ — Stockdon 2006 의 10 개 실험 원자료 txt 9 개 (소형): 날짜 · R2 · setup · S · S_inc · S_IG · H0 · Tp · β_f. → 지금 쓰는 Stockdon **식 대신 개별 점 · 산포와 직접 비교** (특히 Duck 계열 β_f ~0.1 · Narrabeen 비슷한 조건만 골라).
- **GLOBEX** ✓ (Zenodo 4009405, CC-BY, 3.2 GB): Scheldt flume 1:80, 7 조건, η · u 고해상도 — 쇄파대 H 감쇠 · IG · setup 실험실 기준 (Ting & Kirby 대체 후보, 단 완만 경사).
- **FRF Duck THREDDS** △ (chldata.erdc.dren.mil — 이 PC 에서 접속 불가, TCP reset): 횡단 게이지 xp125/150/200m · AWAC 4.5/6/11 m · lidarWaveGauge (쇄파대 안 가상 게이지) · lidarWaveRunup (2015–) · 측량 transect. Brodie 2015 JTECH: lidar 쇄파대 Hs · setup 이 압력계와 일치.
- CIEM Hydralab+ ✓ (Zenodo 1404709 신판 확인 필요) · Saltburn lidar η(x,t) ✓ (Bath 10.15125/BATH-00540, 183 MB).
- **swash 퇴적 자료 (BARDEX II · Puleo 2014 · CROSSTEX · Gallagher 1998) · 고전 쇄파 실험 (Ting & Kirby · Hansen & Svendsen · LIP11D · Boers) 공개 저장소 없음** — 저자 요청 · 그림 디지타이즈.

### D-M7-40. 오픈소스 쇄파 구현 대조 — FUNWAVE · Celeris · XBeach 소스 (2026-11-25, 서브에이전트 ✓ 소스 줄)
- **FUNWAVE-TVD master** ✓: `io.F` 기본 **VISCOSITY_BREAKING = TRUE** (D-M3-21 의 FALSE 기록 정정 필요 — 판 차이), Cbrk1 0.65 · **Cbrk2 0.35**, T_brk 20 s, MinDepthFrc 0.1. `breaker.F`: √(gH) 와 ν 의 H 는 **전체 수심 h+η** — ν = (h+η)·Cbrk2·√(g(h+η)), 앞면만 (AGE ∈ (0, T_brk) · η_t > Cbrk2√(gH)). `sources.F`: ν 를 ∂x(ν∂x(HU)) + ∂y(ν∂y(HU)) 로 HU · HV 양 방향. 점성 모드면 SWE 전환 꺼짐 (분산 전역 켬). 하이브리드 (`masks.F` MASK9, |η|/h ≤ 0.8 이고 3×3 젖음일 때만 분산, 이력 없음) 는 rip_2d · car_mase_kirby 예제.
- **→ 우리와 차이**: 우리 정적 ν = h · BreakStop(0.15) · √(gh) — **계수 0.15 vs FUNWAVE 0.35, 수심 h vs h+η** → η/h ~0.5 에서 FUNWAVE 가 ~4 배 (계산). 시작 문턱 우리 0.3 vs 0.65.
- **Celeris-WebGPU** ✓ (`Pass_Breaking.wgsl`): Kennedy 원식, η_t,I 0.50c · η_t,F 0.15c (c = √(g·전체 수심)), T* 5√(h/g), B = clamp(η_t/η_t* − 1, 0, 1), **ν = B·δ·h·η_t, δ = 2.0** (상한 dx·dy/dt), η_t < η_t* 면 나이 0. 적용 ∂x(νP_x) + ½∂y(νP_y) + ½∂y(νQ_x). 분산 계수는 정지 수심만 · 지형 바뀔 때만 갱신 · PCR, **마른 칸 3 칸 이내는 분산 끔**. 쇄파 중 분산 유지. 스펀지 20 칸, 기본 θ 2.
- **XBeach nonh** ✓ (`nonh.F90`): dzdt > maxbrsteep(0.4)·√(gh) 시작, 이웃 쇄파면 0.1, **dzdt < 0 까지 앞면 전체 쇄파 · 그 칸 정수압 (분산 끔)** → 운동량 보존 기법이 충격으로 소산. Smagorinsky + breakviscfac 1.5. 사태 wetslp 0.3 · dryslp 1.0 · hswitch 0.1 m · dzmax 0.05 m/s. 부유사 Ts = max(0.1 h/w_s, 0.5 s) (우리와 같음).
- **판단**: 세 코드 중 **쇄파 중 분산을 켜고 ν 도 가장 작은 것이 우리**. 후보 ① FUNWAVE 그대로 (Cbrk2 0.35 · 전체 수심) ② Kennedy/Celeris 동적 ν ③ XBeach 식 앞면 정수압 (하이브리드).

### D-M7-41. 쇄파 시작 보조 판정 |η|/h₀ (2026-11-25, m3-log #88)
- 근거: FUNWAVE-TVD 하이브리드 기본 판정 |η|/max(h, MinDepthFrc) > SWE_ETA_DEP 0.8 ✓ (`masks.F`, D-M7-40) · Tonelli & Petti 2009 ε = A/h > 0.8 (Bacigaluppi 2019 ✓ 원문, D-M3-17: 경사면 고립파에서 가장 일찍 켜짐, 막대 위에선 실패). Kazolea 2014 류 하이브리드도 두 판정 OR (기울기 OR η_t, D-M3-21).
- 우리 사용: 분산 전환이 아니라 **FUNWAVE 나이 판정의 시작 조건에만 OR** — 나이 · 번짐 · ν 는 그대로. 시작 칸이 마루라 η_t ≈ 0 이어도 아래쪽 이웃 (앞면, η_t > Cbrk2) 으로 번져 ν 가 앞면에 걸림.
- 주의: Narrabeen 실제 사주 (D-M7-36) 를 넣으면 막대 위 실패 사례에 해당할 수 있음 — 사주 단면 시험 때 재확인.

### D-M7-42. 쇄파대 안쪽 고정 NSWE 전환 수심 (2026-11-25, m3-log #89–#90)
- 배경: η_t 판정 와점성 (FUNWAVE 보조 · Kennedy · TKE · roller) 은 MS92 바깥 격자 (0.25 m) 에서 자기 제한으로 소산 못 함 (#89, ν ×70 도 −3 %). 시간 하이브리드 (모드 0 · 1) 는 발산 — Kazolea & Ricchiuto 2018 · Bacigaluppi 2019 ✓ 의 "격자 고울수록 불안정" 과 같음.
- 근거: Brocchini & Dodd (2008, JWPCOE 134(2):104) △ 초록 · Bonneton 계열 (Lannes–Marche) △: NSWE 는 쇄파대 안쪽 · swash 의 부서진 파를 충격으로 잘 기술, 분산은 쇄파 전 천수에 필요. 쇄파 직전 ε = a/h ≈ 0.4 △.
- 전환 수심: Raubenheimer et al. (2001) ✓ 쇄파대 바깥 끝 정의 γs = Hs/h > 0.45 → **D = Hs_경계 / 0.45** (경계 Hs 를 천수 없이 씀 — 단순화, 천수 1.1–1.2 배는 무시). 2D 까지 선형 증가는 구현 선택 (근거 없음 △) — 전환 폭 민감도는 후속.
- 한계: 공간 고정이라 파고가 시간에 따라 크게 바뀌면 (폭풍 파군) 전환 위치가 맞지 않을 수 있음. 사주 위 재천수 (쇄파 후 다시 분산이 필요한 곳) 는 표현 못 함.

### D-M7-43. T1 처방 A — swash 내림 부유 평형 농도 ÷ 2 (2026-11-27)
- 근거: Masselink & Hughes (1998) ✓ 초록 재확인 (Plymouth 포털) — 현장 swash 27 사건 Bagnold 수송 비례상수 오름 ≈ 내림 × 2 (D-M7-33) · Puleo 조석 연구 △ 오름 SSC 가 내림보다 46–108 % 큼 (D-M7-27).
- 구현 `-susasym=2`: 안쪽 격자 SusCS 에서 바닥 > 정지 수면 칸의 내림 (hu > 0, x+ 바다쪽) 만 C_eq ÷ 2. 위치 제한은 문헌이 swash 측정이라서. 비 2 고정 (튜닝 안 함).
- 한계: Bagnold energetics 계수는 소류 · 부유 합친 꼴 — 부유 C_eq 에만 거는 건 우리 진단 (침식 = 부유 · 내림 연행) 에 맞춘 선택. 원인 (bore 난류 · 얇은 내림 sheet flow) 을 해상하지 않는 경험 보정.
- 정리 문서: swash-overview.md.

### D-M7-44. 마루 길이 — 방향 분산과의 관계 · 목표값 (2026-11-30, fix-list F4)
- **Longuet-Higgins (1956) JFM** △ (2 차 확인): 평균 마루 길이 L_y ≈ L/σ (σ 방향 분산, rad · cos2s 거의 가우스) · 평균 **쇄파** 마루 l ≈ L/(2σ) (쇄파 기준 넘는 몫 가정).
- **Baker (2023) UW 박사 논문 ✓ · Baker et al. (2023) Coast. Eng. 104327** ✓ (논문 2 장): 소각 Snell 에서 σ ∝ C, L ∝ C → **L/σ 는 cross-shore 로 보존** (얕아지면 σ 는 좁아지지만 마루 길이는 같음). 실험 수조 σ 2–26°, Tp 2–3 s: 평균 쇄파 마루 16.5 → 4 m. LH56 은 34–38 % 과대 (σ ≥ 20° 에선 13 % 과소), Tp 2 → 3 s 에 마루 +20–30 %. σ ≈ 10° 에서 10–20 m 마루가 가장 많음. **현장 쇄파 마루 길이 분포는 없음** (논문이 명시).
- cos2s 환산 σ ≈ √(2/(s+1)) rad (표준 근사, 미확인): 15° ↔ s ≈ 28 · 40° ↔ s ≈ 3.
- **우리 조건 목표값** (σ 는 10 m 지점 값 가정):

| | L (10 m) | L (3 m) | 마루 L/σ | 쇄파 마루 L/2σ | Baker 보정 ÷1.35 |
|---|---|---|---|---|---|
| 너울 Tp 9.5 · σ 15° | 87 m | 50 m | 333 m | 166 m | ~120 m |
| 풍파 Tp 5 · σ 40° | 37 m | 25 m | 52 m | 26 m | 18–26 m (σ 커서 불확실) |

  → **너울은 수십 m 시야에서 거의 직선이 맞음** (100 m 당 끊김 0.5–1 번). **풍파는 수십 m 안에 마루 끝이 여러 개** 보여야 함.
- 실측 분산: Sydney DWR (85 m 수심, MHL Kulmar et al. ✓) 은 SE–S 우세 · 분산 수치 없음. **Narrabeen · Collaroy 12–13 m 근해 부이 (Sci. Data 2024, doi 10.1038/s41597-023-02865-x ✓) 에 분산 변수 WMDS · WPDS 있음 — 우리 15° / 40° 가정 검증은 이 자료로** (다운로드는 사용자 허락). Herbers, Elgar & Guza (1999) △: 비쇄파는 굴절로 좁아지고 쇄파에선 넓어짐. Herbers & Lentz (2010) △: ADCP 는 낮은 파고에서 분산 과대.
- surf zone 와도 규모 5–50 m (Elgar et al. 2023 Phys. Fluids ✓) · 분산 클수록 O(10 m) 와도 증가 (Dooley et al. 2024 △).

### D-M7-45. 쇄파선이 해안 방향으로 휘는 원인 · 모델 영역 폭 (2026-11-30, fix-list F4)
- **주기 경계 제약 (도출)**: k_y = 2πn/W → sinθ = nL/W. W 12.8 m · 쇄파대 L 30–50 m 이면 n = 1 도 sinθ > 1 → **정면만 가능, 직선 마루는 이 설정의 필연**. 원하는 각 분해능 Δθ 에 W ≥ L/sinΔθ.
- **Spydell & Feddersen (2009) JPO ✓**: 균일 해변이면 유한 마루는 **방향 분산에서만** 생김 (σθ 0° → 와도 0, 순수 2D = 우리 상태). σθ 4–20° 비교, 14° 에서 주입 규모 10–20 m · 역캐스케이드 20–150 m · 일시 rip 수명 ~100 s. 영역 **해안 방향 2000 m 주기 · dy 2 m · dx 1 m**, Wei et al. 1999 내부 원천 (701 주파수 × 21 방향, k_y 는 주기 맞춤).
- Peregrine (1998) △: 마루를 따라 bore 소산이 변하면 끝에서 연직 와도. Clark, Elgar & Raubenheimer (2012) GRL △: 현장 확인, 양 끝 부호 반대. Feddersen (2014) △: 쇄파 와도 강제 ≫ 전단 불안정. Johnson & Pattiaratchi (2006) Coast. Eng. △ 초록: 평면 해변 + 방향 분산만으로 위치가 바뀌는 일시 rip (수치 미확인).
- **지형 (Narrabeen)**: Short (1985) △ 2 차 — 270 일 rip 3513 개, intermediate 에서만. 간격 퇴적기 (RBB/TBR) 170–250 m · 침식기 300–500 m+. Palm Beach Argus 4 년 rip 출현 78 % · 평균 간격 193 m (Holman et al. 2006 JGR △). Narrabeen 북쪽 modal RBB–TBR, **상태별 빈도 % 미확인** (Wright et al. 1984 ICCE · 1985 Mar. Geol. 표 후보). rip 골 깊이 대비 0.5–2 m (MacMahan 2006 △ 불확실). rip 골에선 덜 부서지고 더 안쪽에서 부서짐 (MacMahan 2005 △). **쇄파선 cross-shore 변위 m 값은 못 찾음**.
- **모델 관행**: funwaveC 단일 해변 ~1 km 차수 (Liu 2025 투고본 △).
- **판단**: 수십 m 시야 → 방향 분산 (짧은 마루 · 마루 끝, 10–100 m, ~100 s) 이 먼저 보임, 지형 불필요. 수백 m 시야 → rip 지형 (170–250 m) 굴곡이 지배.
- **우리 격자 비용 감각 (추정)**: 바깥 격자도 해안 방향 12.8 m (SandWaves NYo = Ly/NestDx). 너울 분산을 넣으려면 W ≳ 340 m · 풍파만이면 ≳ 50 m. 25 cm × 340 m 는 칸 26 배 (바깥 1.7 ms → ~45 ms) — 해안 방향 dy 를 1–2 m 로 키우면 (Spydell dy 2 m) 4–7 배 수준.

### D-M7-46. Narrabeen · Collaroy 근해 부이 방향 분산 — 실측 (2026-11-30, fix-list F4, `tools_buoy.py`)
- 자료: **Kinsela et al. (2024) Sci. Data 11, doi 10.1038/s41597-023-02865-x ✓ (Data Records 절)** · 자료 AODN doi 10.26198/jtsf-sh87 (CC BY 4.0, 표기 "NSW nearshore wave buoy data were collected, processed and provided by the NSW DCCEEW"). imos-data S3 의 WAVE-PARAMETERS netCDF (Narrabeen 12 m 2016 · Collaroy 13–15 m 2016–2024, Spotter / Datawell, 30 분) 20 파일 → `Docs/research/csv/buoy/` (커밋 안 함). SEED CSV 묶음은 봇 확인 (WAF) 으로 자동 다운로드 막힘 — 같은 자료라 AODN 사용.
- 변수: WPDS 첨두 주파수 방향 분산 · WMDS 평균 방향 분산 (°, 계산법 미기재 — Spotter 는 Kuik 1988 꼴 추정). QC 1 만. 우리 `MakeWaves` 는 성분 (주파수) 마다 가우스 σ → **첨두 분산 WPDS 와 비교**.

| 조건 | Collaroy n | WPDS 25/50/75 % | WMDS 중앙 | Narrabeen WPDS 중앙 |
|---|---|---|---|---|
| 평상 너울 Tp 8–11 · Hs 0.6–1.4 | 26 604 | 17 / **19** / 23° | 32° | **16°** (n 1213) |
| 풍파 Tp < 6 | 6 933 | 22 / **24** / 28° | 36° | 13° (n 76, 적음) |
| 폭풍 Hs > 2.5 | 785 | 14 / 18 / 22° | 28° | — |

- 결정: **기본 방향 분산 너울 15 → 17°, 풍파 40 → 24°** (`SandWaves.cpp`). 첨두 파향 중앙 88–104° (진북 기준, 해안 법선 대비는 미계산).
- 목표 마루 길이 갱신 (D-M7-44 식): 너울 σ 17° → 마루 L/σ ≈ 290 m · 쇄파 마루 ≈ 150 m (Baker 보정 ~110 m). 풍파 σ 24° → 마루 ≈ 88 m · 쇄파 ≈ 44 m (보정 ~33 m).
- 주의: 지금 12.8 m 주기 영역에서는 k_y 반올림으로 대부분 성분이 정면이라 결과 변화는 작음 (재측정 안 함). 영역을 넓힐 때 의미가 생김.

### D-M7-47. 방향 무작위파 합성 — single vs double summation · 주기 경계 k_y (2026-11-30, fix-list F4)
- **Jefferys (1987) Appl. Ocean Res. 9:186** △ 초록: double summation (주파수 × 방향 격자, 성분마다 무작위 위상) 은 비에르고딕 — 같은 주파수 방향 성분끼리 위상이 고정돼 **정지 간섭** (마디 0 · 배 2 배). BOUSS-2D 매뉴얼 ✓: 줄이려면 O(10⁴) 성분 (Stansberg 1987) → BOUSS-2D 는 single summation (주파수마다 방향 하나, 분산 CDF 에서 무작위). Miles (1989) △: single summation 4 방식 비교 (등간격 순환 3 · 무작위 1). single 도 반복 주기 1/df 전체를 써야 시공간 균질.
- **Salatin et al. (2021) JGR Oceans 126 e2021JC017641** △: coherent 성분이 균일 지형에서도 Hs · setup · runup · 가짜 정지 rip 을 해안 방향으로 만듦.
- 모델 실제: Spydell & Feddersen 2009 ✓ 701 주파수 × 21 방향 (double), W 2000 m, k_y 주기 맞춤. **FUNWAVE-TVD ✓ (wavemaker.F)**: WK_IRR (double, 45 × 24, k_y = 정수 × 2π/W 로 맞추고 θ = asin(k_y/k)) · WK_NEW_IRR (single, 1125 성분, 방향 부호 (−1)^kf 교대 순환, alpha_c 로 coherence 조절). SWASH ✓: df = 1/T_cycle, cycle 100–300 파주기.
- **우리 `MakeWaves` (확인)**: 이미 **single summation** (성분 32 개, 주파수 칸 안 무작위 · 방향 가우스 무작위 · k_y 는 2π/W 배수 반올림). 문제 ① 성분 32 개는 적음 (1/df 반복 · 방향 표본 부족) ② 무작위 방향 → 유한 표본 평균 방향 ≠ 0 → 가짜 연안류 가능 (서브에이전트 추론, 불확실) ③ θ 를 뽑은 뒤 반올림 → 분포가 왜곡.
- 권고 (영역 넓힐 때): 주파수마다 허용 n (|2πn/W| < k) 에 P(n) ∝ D(θ_n)Δθ_n, **층화 (CDF 등분) 배정 + ± 짝** · df ≈ 1/T_sim · 성분 수백 (참고 450–1125). 
- **영역 폭 (도출)**: 경계 10 m 너울 k 0.073 → W 50 m 는 정면만 · W 340 m 는 0 · ±14.7 · ±30.5° 세 단계뿐, σ 17° 를 매끄럽게 (한쪽 ≥ 5 모드) 는 W ≳ 850 m. 풍파 k 0.165 → W 340 m 면 한쪽 ~6 모드 양호, W 50 m 는 0 · ±50° 뿐.

### D-M7-48. 비등방 격자 해상도 — 해안 방향 dy (2026-11-30, fix-list F4)
- **SWASH 매뉴얼 ✓**: 첨두 파장당 50 칸 (H/d ≪ 1) · 높은 파 ≥ 100, 얕은 곳 경험칙 15–20. 예제는 주 방향이 cross-shore 라 해안 방향 완화 dx 1.2 / dy 3 m (비 2.5). **FUNWAVE-TVD 매뉴얼 v2.0 ✓**: 명시 규칙 없음, 거친 격자 수치 소산으로 최대 파고 과소 (dx 0.05 → −20 %, 0.025 → −10 %, 실험 규모). 포럼 △ 50–80 점/파장. Celeris · Wei & Kirby 1995 수치 기준 없음.
- **비등방 선례 ✓**: Spydell & Feddersen 2009 dx 1 / dy 2 m (W 2000 m, σ ≤ 20°) · Feddersen, Clark & Guza 2011 JGR 1 / 1.25 m (W 1500 m, |θ| > 50° 제거) · Chen et al. 2003 JGR DELILAH 1.5 / 4 m (비 2.7, 격자 한계로 협대역 TMA). **비 1.25–2.7 이 대부분, 4–8 에서 문제 보고는 못 찾음 (= 근거 없음)**.
- 와도: Feddersen 2014 △ 쇄파 와도 강제의 80 % 이상이 해안 방향 < 20 m. Spydell 2009 ✓ 포화 규모 ~200 m → W ≳ 200 m. **해안 방향 해상도 민감도 실험은 문헌에 없음**.
- 도출 (서브에이전트 해석): 균일 지형에선 k_y 보존 → 해안 방향 파장 L/sinθ 는 경계 값 유지, 얕아져 짧아지는 건 dx 만. 경계 10 m 기준 해안 방향 파장당 점 — 너울 첨두 30° 87 점 (dy 2) · 2fp 30° 34 점 · 풍파 2fp 40° dy 2 면 7.5 점 ✘ / dy 1 면 15 점.
- 판단: **너울만이면 dy 2 m, 풍파 포함이면 dy 1 m** (우리 dx 0.25 → 비 4–8, 선례보다 큼). 위험: 마루 끝 급경사가 2–4 칸에 퍼져 와도 과소 (미검증) · 와점성 / limiter 방향 의존. → 시험 시 dy 0.5 / 1 / 2 수렴 (와도 분산 · k_y 스펙트럼 · 쇄파 마루 길이 · Hs).
- 영역 폭 W 가 dy 보다 큰 제약 (D-M7-47): W ≥ 300 m, 선례 1500–2000 m.

## D-L1. 하늘 배경 — 수평선 산 제거 · cumulus (2026-11-30 조사)

배경: 바다 뒤 수평선에 산이 보임. Narrabeen–Collaroy 는 동쪽이 열린 Tasman Sea 라 **정면 수평선엔 육지가 없다** (다음 육지는 약 2 000 km 떨어진 뉴질랜드). 산을 지우고 구름으로 채운다.

### 시드니 해안 구름 기후
- **BOM Sydney Observatory Hill (066062) ✓** [averages](https://www.bom.gov.au/climate/averages/tables/cw_066062_All.shtml): 오후 3시 평균 운량 **연 4.3 okta** (8 등분 하늘 중 절반쯤), 2 월 4.8 최대 · 8 월 3.7 최소. 맑은 날 / 흐린 날 일수는 표에 없음. → 기본 하늘은 **"반쯤 덮인 하늘"**, 여름이 조금 더 많음.
- **해풍 (sea breeze) 이 바다 위 구름을 지운다** — EUMeTrain 위성 매뉴얼 [Sea Breeze](https://resources.eumetrain.org/satmanu/CMs/SB/print.htm) △: 해풍일엔 해안을 따라 **바다 쪽이 구름 없는 띠**, cumulus 는 육지 위에 남음 (바다 위 하강류). 해풍 전선에 cumulus 줄이 생김. 공기가 매우 건조하면 cumulus 자체가 안 생김.
- 시드니 해풍일 빈도 ~20 % (Zhou 2022, [ABC 2024](https://www.abc.net.au/news/2024-02-10/australia-weather-what-is-sea-breeze-cools-coast/103450140) 2 차 인용 △, 원문 미확인). 여름 주풍 NE · E (Wikipedia Climate of Sydney △).
- → **해석**: 바다 쪽 하늘은 ① 해풍일 = 맑거나 멀리 얇은 구름 ② 그 밖의 날 = 바다 위 cumulus 흩어짐. 어느 쪽이든 산 같은 큰 덩어리는 없음.

### cumulus 형태 (fair-weather, Cu humilis)
- 바닥: Met Office △ 1 200–6 500 ft (≈ 0.4–2 km), UBC ATSC 113 △ "대략 1 km, 구름마다 큰 차이". 플로리다 항공 관측 △ 바닥 ~400 m · 꼭대기 ~2.5 km · 폭 대부분 < 3 km ([AMS](https://ams.confex.com/ams/pdfpapers/43361.pdf)).
- 두께: humilis 는 매우 얇음 — WMO Cloud Atlas △ 바닥 750 m · 두께 150–250 m, 다른 사례 바닥 1 300 · 꼭대기 1 500 m. **폭 > 높이** (Met Office). 꼭대기가 고른 건 **역전층이 성장을 막아서** (AMS Glossary △).
- 크기 분포: 거듭제곱 법칙 — 열대 cumulus 지수 2.93, 꼭대기 높이 봉우리 ~750 m (ACP 24:5603, 2024 △). 지상 Total Sky Imager 등가 지름 0.01–3.5 km (Kleiss et al. 2018 Atmosphere △). → **작은 구름이 많고 큰 구름은 드묾**, 바닥 높이는 거의 같음.

### 렌더링
- **Schneider & Vos (2015) "The Real-time Volumetric Cloudscapes of Horizon: Zero Dawn", SIGGRAPH Advances** △ — 2D 정보 + 노이즈로 3D 구름을 그 자리에서 만듦, PS4 2 ms 미만, Beer-Powder 가장자리 항. 후속 Nubis Evolved (2022) · Nubis Cubed (2023). **UE5 Volumetric Cloud 가 같은 계열.**
- **Hillaire (2016) "Physically Based Sky, Atmosphere and Cloud Rendering in Frostbite", SIGGRAPH PBS course** △.
- **UE5 Volumetric Cloud Component 문서 ✓**: Layer Bottom (km, 지면 기준) · Layer Height (버전마다 "끝 고도" 또는 "두께" — 확인 필요). 기본 머티리얼 Engine/EngineSky/VolumetricClouds. cumulus 프리셋은 문서에 없음.

### 도출 — 수평선에서 구름이 어떻게 보이나
- 눈높이 1.7 m 의 수평선 거리 √(2Rh) ≈ **4.7 km**. 바닥 1 km 구름은 지구 곡률로 ~113 km 너머까지 보임.
- 거리 D 의 구름 바닥 올려본각 ≈ h/D − D/2R: 20 km → 2.7° · 50 km → 0.9° · 100 km → 0°. → **먼 구름은 수평선 위 몇 도 안에 겹쳐 쌓인 띠**로 보이고, 바닥이 일직선으로 정렬됨 (실제 해변 사진의 "수평선 구름 띠").

### 결정 (계획 단계 입력)
1. 산 제거 — 정면 수평선은 바다 + 하늘만.
2. Volumetric Cloud: Layer Bottom ~1 km, 두께 ~0.3–1 km (humilis), 커버리지 반쯤 (4 okta ≈ 0.5), 작은 덩어리 위주.
3. 해풍일 변형 (바다 쪽 맑음) 은 선택 사항.
- 미확인: 시드니 해풍 원 논문, 시드니 바다 위 cumulus 실측. 출처 한 곳 (cumulus humilis 검색 결과) 에 AI 를 향한 문구가 섞여 있었음 — 무시.

### D-L1 보충 — 구름이 시간에 따라 어떻게 변하나 (2026-11-30)
- **수명 (LES)**: Heus, Jonker et al. (2009) △ — LES + 3D 가상현실로 구름을 골라 일생 추적, 성장이 연속이 아니라 **열기포 (thermal) 펄스**로 이어짐. 이를 인용한 후속 추적 연구 ([OSTI 1924428](https://www.osti.gov/pages/servlets/purl/1924428)) △: **10–45 분 구름은 거품처럼 솟았다 꺼짐, 45 분 넘는 건 상위 2 % 뿐** (높이 · 면적이 평탄기를 가짐). 수명 분포는 지수 / 감마 꼴, 짧은 쪽이 대부분 (2 차 서술). Dawe & Austin (2012) 원문 수치는 미확인.
- **하루 주기**: Berg & Kassianov (2008) △ (ARM SGP, 미국 내륙 여름 fair-weather Cu) — 운량 · 바닥 · 꼭대기 · 두께 모두 뚜렷한 하루 주기, **운량 최대 ~14 시 (현지)**, 평균 현 (chord) 길이는 하루 내내 거의 일정 → 낮에 **개수가 늘고 크기는 그대로**. Zhang & Klein (2010) 13 년 관측 원문 미확인. 주의: 내륙 자료 — 바다 위는 해수면 가열이 약해 하루 주기가 약함 (일반론, 미확인), 해풍일엔 바다 쪽이 오히려 맑아짐 (위 D-L1).
- **바람**: Observatory Hill 오후 3 시 평균 지상 풍속 1 월 17.9 · 12 월 19.5 km/h (≈ 5 m/s, BOM ✓). 여름 주풍 E · NE (ridge 남하). 구름층 (~1 km) 바람 기후값은 못 찾음 — cumulus 가 구름층 평균 바람으로 흘러간다는 건 일반론 (출처 미확인).

### 도출 — 화면에서 보이는 움직임
- 각속도 ≈ v/D. v = 5 m/s: 머리 위 1 km → 0.29 °/s (1 분에 17°, 확실히 보임) · 5 km → 3.4 °/분 · 30 km → 0.6 °/분 · 100 km → 0.17 °/분 (안 보임).
- 수명 10–45 분 → 가까운 구름은 **보는 중에 생기고 사라짐**, 먼 띠는 겹쳐 있어 개별 변화가 묻힘.

### 결정
1. **흘러가기 필수** — Volumetric Cloud 노이즈를 바람 방향 (E → W, 바다 → 육지) 으로 ~5 m/s 스크롤.
2. **생성 · 소멸** — 3D 노이즈를 시간 축으로 천천히 변형, 변화 주기 10–45 분 수준.
3. **하루 주기** — 시간 흐름이 있을 때만: 커버리지 최대 오후 2 시경, 크기는 고정하고 개수 (커버리지) 만 조절.
- 미확인: 구름층 바람 기후값, 해양성 cumulus 하루 주기.

### D-M7-49. 성분이 많을 때 묶인 IG — 표로 미리 계산 (2026-11-30, fix-list F4)
- **SWASH 매뉴얼 ✓**: `ADDBoundwave`, Δf = 1/T_cycle (권장 100–300 파주기), 범위 0.5–3 fp, 예제 450 성분. cycle 길수록 계산 급증 경고. 2 차 보정은 Ursell < 0.2. Rijnsdorp et al. 2014 Coast. Eng. △: 차주파수 2 차 조파기 — 묶인 파를 빼면 IG 과소 + 가짜 자유 IG. **XBeach 매뉴얼 △**: 경계 시계열을 rt (기본 min(3600, tstop) s) · dtbc 1 s 로 한 번 만들어 재사용, van Dongeren 2003 directional 묶인 파. Deltares 2020 지침: equilibrium 경계 IG 과대. **FUNWAVE-TVD ✓**: Hasselmann 1962 차주파수, 쌍을 첨두 주변으로 제한 (Li 2020 0.5–1.5 fp · Malej 2021 0.7–1.3 fp).
- **실시간에 쌍 O(N²) 을 경계에서 더하는 모델은 없음.**
- 쌍 수 (0.04–0.4 Hz 등간격): N 300 · Δf ≤ 0.05 Hz → ~1.1 만, 0.5–1.5 fp 로 자르면 ~3–5 천. N 1000 → ~12 만.
- **방법 (도출)**: k_y 는 주기 양자화 · 주파수도 Δf = 1/T_c 격자면 묶인 IG 는 y (W) · t (T_c) 모두 정확히 주기 → 초기화에서 쌍 기여 D·a_i·a_j 를 (Ω, Δk_y) 칸에 복소수로 누적 (~1–2 천 칸) → 2D IFFT 로 η_B · u_B 표 (340 행 × T_c / 0.5 s, 2–8 MB) → 서브스텝마다 행당 시간 선형 보간 1 번 (지금 행당 ~500 쌍 직접 합).
- **중요도: Lange, Fiedler, Merrifield & Guza (2024) JGR Oceans 129 e2023JC020378** △ 초록 · 프리프린트: 남캘리포니아 10–15 m 입사 IG 는 **free 우세**, bound 에너지 몫 중간 에너지 < 30 % · 저에너지 < 10 %, 큰 장주기 너울 (~5 %) 만 bound 우세. SWASH 를 10 m 에서 free (무작위 위상) + bound (위상 고정) 로 초기화. Herbers & Burton 1997 △: 방향 분산이 크면 차주파수 응답 크게 감소. → bound 를 넣는 주 이유는 가짜 자유 IG 억제, free IG 별도 추가는 Lange 원문 확인 뒤.

### D-M7-50. 주파수별 방향 분산 · 부이 분산 정의 · Narrabeen 해안 법선 (2026-11-30, fix-list F4)
- **Mitsuyasu et al. (1975) · Goda & Suzuki (1975)** △: D ∝ cos^2s(θ/2), s = s_max (f/fp)^5 (f ≤ fp) · s_max (f/fp)^−2.5 (f > fp). 공학 권장 s_max 풍파 10 · 짧은 너울 25 · 긴 너울 75 (PARI TN-230 · CEM II-7, 너울 값 현장 검증 부족 JSCE 2021). Hasselmann 1980 · Donelan 1985 sech² · Ewans 1998 (f > fp 쌍봉) △ 기억 수준.
- **s ↔ σ (해석 유도 ✓)**: r1 = s/(s+1) → Kuik σ = √(2/(s+1)). s 75 → 9.3° · 25 → 15.9° · **22 → 16.9°** · 15 → 20.3° · **10 → 24.4°**. 좁으면 가우스 σ ≈ Kuik σ (17° 에서 0.2° 차).
- 직접 계산 (JONSWAP, 0.03–0.5 Hz 에너지 가중): s_max 22 · Tp 10 → σp 16.9° · bulk 23.8° / s_max 10 · Tp 5 → 24.4° · 31.9°. 부이 bulk (32 · 36°) 는 4–8° 더 넓음 (고주파 쌍봉 · 혼합해 · 추정 잡음) → **첨두 σ (WPDS) 를 맞춤 대상**.
- 굴절: 부이가 이미 12–15 m. 10 m 경계로 Snell ~0.88 배 (17 → ~15°) 는 선택. Goda 도표 수치 미확인. 쇄파대 안에선 넓어짐 (Herbers 1999).
- **부이 정의 ✓ (Sofar Spotter Technical Reference Manual)**: 첨두 분산 σp = √(2(1 − √(a1² + b1²))) at fp (Kuik 1988 식 24, 한 칸) · 평균 분산은 0.03–0.5 Hz 에너지 가중 bulk a1 · b1. Datawell 도 같은 정의 △. → 모델도 첨두 칸 r1 로 계산해 비교.
- **Narrabeen 해안 법선 ✓ (Turner et al. 2016 Sci. Data 표 3/4)**: PF1 118.4° · PF2 113.4° · PF4 100.3° · PF6 83.7° · PF8 60.5° (진북). **10 m 평균 파향 ✓ (Tran & Barthélemy 2017 Coastal Dynamics, Turner SWAN 2005–2012)**: 법선 대비 PF1 −3° · PF2 −2° · PF4 +1° · PF6 +11° · PF8 +27° (+ = 남쪽에서), 표준편차 10–16°. 부이 첨두 파향 88–104° 와 맞음. 우리 기본 10° = PF6 위치. 중앙 (PF4–PF6) 은 ~+5°.
- 권장: σ(f) = √(2/(s(f)+1)), s_max 너울 22 · 풍파 10, 혼합은 r1 보간, 고주파 σ ≤ 40° 상한.

### D-M7-51. 넓은 바깥 격자 + 좁은 안쪽 격자 연결 — 옆 경계 · 중첩 · 비등방 안쪽 (2026-11-30, fix-list F4)
- **옆 경계**: XBeach 매뉴얼 ✓ `lateralwave=neumann` (기본) 은 비스듬한 파에 양 끝 shadow zone (해안 방향 균일 패치) — 결과에서 잘라내라고 함. `wavecrest` 는 굴절 과대 · 연안류 조금 큼. SWASH ✓ periodic · closed · Sommerfeld (매우 얕은 선형 장파용, 비스듬한 단파 부적합) · sponge 폭 **1–3 파장**. FUNWAVE sponge 변마다 m 지정 △. Daly et al. 2021 ✓ (XBeach-NH cusp) 출력 240 m 양 끝 버퍼.
- **중첩**: FUNWAVE nesting = **Choi, Shi, Malej, Smith, Kirby & Grilli (2022) GMD 15:5441 ✓** — 자식 모든 경계에 유령칸 4 개 · bilinear + 시간 보간, 완화 구역 없음, 비 2–4, Berkhoff 시험에서 옆 경계 가짜 회절. **부모 · 자식 같은 방정식이어야 함**. Son, Lynett & Kim 2011 △: Boussinesq ↔ NLSW 양방향은 쓰나미만. 완화 구역 Perić et al. 2018 ✓: 최적 0.5–1 λ, 기본 설정이면 2–3 배, 목표 해가 원거리 정답이면 반사 작음.
- **swash 해안 방향 해상도**: Daly 2021 ✓ dx 0.75 × dy 1.5 m (비 2, 12 m+ cusp) · Chen et al. 2003 ✓ 1.5 × 4 m (비 2.7), 주기 옆 경계 위해 해안 방향 영역 길이로 방향 양자화 (1168 m). 비 5–10 선례 없음.
- 우리 수치: 안쪽 경계 (h 1.2 m) λ ≈ 34 m (T 10) · 16 m (T 5) → **12.8 m 폭에선 흡수층 · 완화 구역 모두 불가**.
- 3 안: (가) 안쪽 옆 열린 / 흡수 — 문헌은 넓은 버퍼 필요라 불가. (나) 바깥이 옆도 공급 + 완화 — 폭 16–34 m 필요, 해상도 비 x 5 · y 20 (선례 2–4), MS92 ↔ NLSW 방정식 다름 · 지형 변화 불일치. (다) **안쪽 폭 = 바깥 주기 W 의 약수 (W/m, 바깥 모드를 m 배수로 제한) + 비등방 dy** — 주기 경계가 바깥과 정확히 일치해 이음새 원리적으로 없음. 5 × 50 cm · 340 m 또는 5 × 25 cm · 170 m = 672 × 680 ≈ 46 만 칸 (지금 17 만의 2.7 배). 비 5–10 선례 없음 → 비스듬한 bore 확산 검증 필요.

### D-M7-52. 화면 — 근경 고해상도 sim 과 원경 sim 섞기 · 반복 · 비등방 보간 (2026-11-30, fix-list F4)
- **Crest (Unity) 문서 ✓**: LOD 연쇄 정점 셰이더가 현재 · 다음 LOD 를 lodAlpha 로 보간, 동적 파 sim 은 FFT 위에 더함. Jeschke et al. 2018 Water Surface Wavelets · Jeschke & Wojtan 2023 (SWE = bulk + surface wave 분리) · Chentanez & Müller 2010/2011 △. UE Water 플러그인은 Gerstner 만, SWE 블렌딩 경로 없음. 게임 (SoT · Tsushima · AC) 의 반복 은폐 공개 자료 없음.
- **타일 반복 은폐**: Heitz & Neyret 2018 (평균 · 분산 보존 블렌드) · Burley 2019 · Mikkelsen 2022 hex-tiling — **모두 확률적 텍스처 전제**. 긴 bore 마루는 위상 다른 사본을 섞으면 마루가 겹쳐 보임 (ghost crest).
- **비등방 보간**: Sigg & Hadwiger GPU Gems 2 ch.20 (bilinear 4 번으로 bicubic B-spline + 연속 미분). 해안 방향 1 m 는 cubic 필수 (bilinear 면 비스듬한 앞면 1 m 계단), Catmull-Rom 은 4×4 min/max clamp. 법선은 cubic 미분으로, 거품은 스칼라를 cubic 업샘플 뒤 smoothstep (이진화 뒤 업샘플하면 계단) — 서브에이전트 추론.
- 권장 (노력 순): ① 안쪽 판 반복 제거 · 1 장 + 가장자리 1–2 m lodAlpha 교차 페이드 (평균 수위 맞춤) + 원경 해안 방향 cubic. ② 타일 유지 시 사본마다 shift · 시간 오프셋 + 분산 보존 블렌드 (ghost 남음). ③ 중첩 또는 detail 층 far + (near − lowpass(near)).

### D-L1 구현 — UE 5.8 엔진 구름 실측 (2026-11-30, `Play/BeachSky.cpp`)
- 산 = 기본 맵 `/Engine/Maps/Templates/OpenWorld` 의 Landscape (흰 바닥 + 언덕). 숨기고 격자 메시 밖을 반경 30 km 평면으로 채움 — 바다 (M_Water + 상수 격자 텍스처 = 깊은 물 · 평평) · 밑판 · 땅끝까지 모래 경사 · 그 뒤 땅 (식생 자리, 임시 단색). `-keepterrain` 이면 예전 그대로.
- **UE 5.8 `LayerHeight` = 두께** (헤더 주석 "kilometers above the layer bottom altitude") — 위 "버전마다 다름" 확인 끝.
- 엔진 `m_SimpleVolumetricCloud` 파라미터 (`-cloudlog`): Cloud_GlobalCoverage −0.2 · Cloud_GlobalDensity 0.008 · Layout_CloudGlobalScale 256 · Layout_WindControls (1, 1, 0.5, 0.333) = 축별 바람 + 배율 (머티리얼 설명) · Layout_GlobalTexturePlacement · Noise1–3_Coordinates.A = 바람에 대한 노이즈 흐름 세기.
- 모양 시험 (층 1.0 + 0.8 km): 커버리지 0.2 → 흐린 층운 · 0.2 + 크기 32 → 층적운 덮개 · −0.1 + 16 → 고적운처럼 작음 · **0 + 32 → 덩어리 + 파란 틈, 하늘 절반쯤 → 채택**.
- 시간 변화 시험: 엔진 기본 바람이면 **실제 11 초 만에 모양이 크게 바뀜** (수명 10–45 분과 수십 배 차이). 바람 배율 0 → 정지. **Placement 1 = 텍스처 한 장** — y 0.005 → 화면 3 줄에서 12–24 px, 구름 바닥 1 km 가정 시 105–112 m (층 가운데 1.4 km 면 ~150 m = 32 km × 0.005 와 맞음).
- 결정: 흘러가기 = Placement 를 바람 5 m/s 로 직접 민다 (−X = 동 → 서, 바다 → 땅). 생성 · 소멸 = 엔진 바람 배율 0.006 (기본의 ~1/60, 목표 수명 10–45 분 — **추정, 긴 실행으로 미검증**). 수평선 위 어두운 띠는 구름층을 옆으로 길게 지나는 시선 (모든 설정에서 보임, 미해결).

### D-M7-53. 경계 입사파 반복 주기 T_c · 성분 수 · 미리 만든 표 + 시간 보간 (2026-12-01, fix-list F4)
- 배경: MakeWaves2 는 f = m/T_c (T_c 1000 s) 라 경계 신호가 정확히 T_c 주기. 340 m 바깥 경계 줄마다 (360 성분 + 2 851 IG 칸) 을 서브스텝마다 더해 바깥 6.97 → 13.26 ms (m3-log #95).
- **반복 주기 · 성분 수**
  - ITTC 7.5-02-07-02.1 (2021) §2.13 ✓: 생성 파열 안에서 반복 금지. 불규칙파 시험 파 수 50 하한 · 100 표준 · 200 우수, 2 차 힘은 실물 1–1.5 h.
  - ITTC 7.5-02-07-01.1 (2017) §4.1.4 · §4.2.1 ✓: 긴 기록 (예: 실물 3 h). single-summation 주파수 분할 > 1000 (Yu et al. 1991 인용 — Yu 원문 미확인), double-summation ≥ 10⁵ (Stansberg 1986).
  - Miles & Funke (1988) ICCE 21 Ch.6 ✓: FFT 합성은 "Δf = 1/(기록 길이) — 재순환 없음" 일 때 사실적. 진폭 고정 방식은 묶인 장파 표준편차 · 최댓값의 실현 간 변동이 작음 (과소). 랜덤 계수 (RFC) 는 필터 백색잡음과 일치.
  - Medina & Sánchez-Carratalá (1988) ICCE 21 Ch.70 ✓ (초록 · 결론): 기록이 한 주기를 넘으면 실현값 왜곡.
  - Elgar, Guza & Seymour (1985) Appl. Ocean Res. 7:93 ✓: 진폭 고정 (위상만 랜덤) 도 성분 ≥ 1000 이면 파군 통계가 진폭 랜덤과 사실상 같음. 실효 지표 = 에너지 대역 안 성분 수. 스펙트럼 준위 요동은 재현 못 함.
  - Tucker, Challenor & Carter (1984) Appl. Ocean Res. 6:118 △: 진폭 고정 방식은 파군 길이 분포를 틀리게.
  - Funke & Mansard (1980) ICCE 17 ✓: 실험실 재순환 실무 5–10 분 (축척 1:25–50 → 실물 ~25–70 분, 환산은 서브에이전트 계산). Shuttler (1985) HR SR39 ✓: 반복 없는 필터 백색잡음, 파군 분석 7 h+.
  - Herbers et al. (1992) ICCE 23 ✓: IG 대역 0.004–0.05 Hz, 해석 기록 137–170 분.
  - SWASH 매뉴얼 ✓: `BOUNDCOND ... SPECTRUM [cycle]` Δf = 1/T_cycle, cycle 은 첨두 주기의 100–300 배 권장 (Tp 10 s → 1000–3000 s).
  - XBeach 매뉴얼 · 소스 ✓: 경계 시계열 길이 `rt` 기본 min(3600, tstop) s (1200–7200), 끝나면 재사용. 성분 ≥ 200, 시계열 해상도는 "묶인 장파를 정확히 나타낼 만큼".
- **미리 만든 표 + 보간**
  - XBeach ✓ (소스): 시간축 FFT 로 시계열을 만들고 `dtbc` (기본 1 s, 0.1–2) 격자로 linear_interp. nonh 내부 생성 dt ≤ 0.1/f_max (최단 주기당 10 점).
  - FUNWAVE-TVD ✓ (소스): 표 없음 — 방향을 주파수별로 미리 합친 Cm · Sm 로 매 단계 Σ_f (비용 O(N_f)). Celeris △: 성분을 GPU 텍스처 · 매 단계 리덕션 합 (≤ 1000 성분).
  - 주파수가 m/T_c 격자 위면 점마다 역 FFT 한 번으로 누설 · 끝 이음새 없는 정확한 주기 표 (묶인 IG 차주파수도 격자 위) — SWASH 와 같은 원리.
  - 보간 오차 (직접 계산, 오차 rms / 신호 rms): 0.4 Hz 에서 Δt 0.1 s 선형 0.57 % · Catmull-Rom 0.019 %, Δt 0.2 s 선형 2.3 % · CR 0.18 %. 0.2 Hz 에서는 각각 1/4. 하드웨어 텍스처 필터는 가중치 8 비트 양자화 △ → 셰이더에서 직접 보간.
- **결정**: T_c 3600 s (XBeach 기본 · SWASH 권장 상한 이상 · 현장 IG 기록 1–3 h 범위, N = 0.36 Hz × 3600 = 1296 > 1000), 표 = 줄 × M 2¹⁴ 샘플 (Δt 0.22 s, 최단 주기당 11.4 점 ≥ XBeach 10), half (η, u, v), Catmull-Rom. 실행 시간 > T_c (게임 장시간) 은 여전히 반복 — 1 h 넘는 실행은 별도 (두 합성 교차 페이드 등).
- 남은 선택지: 진폭 고정 → 랜덤 계수 (RFC, Miles & Funke) — 실현마다 Hs · IG 변동이 생김. 비용 같음. 지금은 진폭 고정 유지 (해상 하나 대표 · 시드 비교 쉬움).

### D-M7-54. 안쪽 격자 해안 방향 확장 — 주기 폭 · 측면 경계 · 비등방 dy (2026-12-01, fix-list F4)
- 배경: 안쪽 NSWE 5 cm · 12.8 m 주기는 1.2 m 수심에서 Δk_y 0.49 > k (T 10 s 0.18 · T 60 s 0.03) → 정면 성분만, 바깥 340 m 신호와 이음새. 5 cm 정사각으로 340 m 는 칸 27 배.
- **주기 폭 · 측면 경계**
  - Chen, Kirby, Dalrymple, Shi & Thornton (2003) JGR 108(C11) 3362 ✓: Boussinesq 는 투명한 열린 측면이 없어 연안 주기 경계, 주파수 bin 마다 k_y 를 영역 길이로 양자화. DELILAH 폭 1 168 m — 넓을수록 이산 방향 분포가 좋고 상류 경계 오차 영향이 준다. 격자 1.5 × 4 m.
  - Spydell & Feddersen (2009) JPO ✓: funwaveC 연안 2 000 m 주기, dx 1 · dy 2 m, 701 주파수 × 21 방향 (k_y 주기 맞춤).
  - Feddersen (2014) JPO 44:600 ✓: funwaveC dx 1 · dy 1.25 m, 연안 1 500 m 주기, SandyDuck 평균각 11–37° · 확산 41–54°.
  - SWASH 매뉴얼 ✓: `REPEATING` 주기 경계 · sponge 폭은 파장의 1–3 배 · 튜토리얼 4 (15° · 확산 12°) 남북 주기, 폭 200 m, Δy = 20 Δx. 천해 국부 해상도 파장당 15–20 칸.
  - XBeach 매뉴얼 ✓: 측면 Neumann 은 사선 파군에서 그림자 구역 (파고보다 groupiness) → 그 구역 결과를 버림. `wavecrest` 는 굴절 과대 → 연안류 과대.
  - Chen & Svendsen (2003) CE 48 △: 측면 경계 오차가 쇄파대 마찰 거리만큼 안으로 퍼지고 순환 셀을 만든다.
  - van Dongeren & Svendsen (1997) JWPCOE △: 2DH NSWE 특성곡선 흡수 · 생성 경계 — 입사 성분만 넣는 것이 표준 (XBeach `abs_2d`). 우리 NestWave 는 바깥 수위 전체 (반사 포함) 를 받는다 → 점검 필요.
  - Salatin et al. (2021) JGR Oceans △: 같은 주파수의 대칭 방향 쌍은 정상 간섭으로 연안 방향 가짜 setup · 흐름 · runup 변동 → 주파수당 방향 1 개 (우리 MakeWaves2 와 같음).
- **비등방 dy**
  - 위상분해 현장 연구의 aspect 는 1–4: Choi, Elgar & Kirby (2025) Appl. Ocean Res. 162:104727 ✓ FUNWAVE dx 1.5 · dy 2 m (격자를 줄이면 rip 확률 약간 증가) · Baker et al. (2021) SWASH 2 × 2 m ✓ · SWASH 매뉴얼 예 1.2 × 3 m ✓. **aspect 10–20 의 위상분해 surf/swash 선례는 찾지 못함** (wave-averaged XBeach BOI 지침만 dy ≥ 20 m · aspect ≥ 20 ✓, Delft3D 5 × 10 m ✓).
  - 연안 균일이면 k_y 보존 (Snell) → 경계의 L_y = L/sinθ 가 swash 까지 감. h 1.2 m: T 5 s L 16.6 m · T 10 s 34 m. θ = 10° + 2σ(24°) = 58° 에서 L_y 20 / 40 m, T 5 s 묶인 2 차 조화 ~15 m → dy 0.5 m 에서 30–40 칸, dy 1 m 15–20 칸 (SWASH 15–20 경계). (서브에이전트 계산)
  - CFL: SWASH 식 Δt ∝ (1/dx² + 1/dy²)^−½ → dx 5 cm · dy 0.5 m 는 dt −0.5 %, 차원별 min 조건이면 0. bore 법선 유효 해상도는 dx 가 지배 (θ 30° 5.8 cm).
  - (추론, 문헌 없음) KP central-upwind y 방향 수치 확산 ~ (|v| + √(gh)) · dy — dy 를 키우면 짧은 마루 끝 · vorticity 가 소산될 수 있음 → 수렴 비교에서 따로 보고, 크면 y 만 덜 소산적인 limiter.
- **물리 규모**: Short & Brander (1999) JCR 15:813 ✓ — Narrabeen 쇄파대 폭 130 m · rip 간격 433 m (Hino: rip 간격 ≈ 4 × 쇄파대 폭). Ruggiero, Holman & Beach (2004) JGR ✓ — 소산형 해변 IG runup 연안 결맞음 300 m–1 km+, 중간 · 반사형 (Holland & Holman 1999 △) 은 ~10 배 짧음 (수십–100 m).
- **결정 (계획)**: 안쪽 폭 = 바깥 폭 (340 m) 주기 — 이음새 없음 · k_y 같음. dy 0.5 m 기본 (680 줄, 칸 2.66 배), 1 m 는 하한 (340 줄, 1.33 배). 먼저 12.8 m 에서 dy 0.05 / 0.5 / 1 m 수렴 비교 (평균 방향 · V(x) · rms vorticity · R2% 연안 분산 · 퇴적 플럭스). 한계: 340 m 는 Narrabeen rip 간격보다 작아 rip 규모를 주기 경계가 고정.
- **결과 (m3-log #98–99)**: 처오름 · 쇄파 · V(x) 는 dy 0.5 · 1 수렴. 와도는 굵게 평균한 장과 비교해도 dy 0.5 −21 % — 위 (추론) 의 y 방향 수치 확산이 실제로 보임 → minmod 대신 덜 소산적인 limiter 를 y 에 시험할 근거 (문헌 값은 시험 전 조사).

### D-M7-55. 풍파 처오름 1.5 × Stockdon — 기준식 편향 · 모델 원인 후보 (2026-12-01, m3-log #97)
- 배경: 새 합성 기본 (12.8 m 안쪽) 풍파 Hs 1 · Tp 5 · 1:11 에서 R2 1.51 · setup 1.30 · S_inc 1.28 · S_IG 1.28 × Stockdon, 너울 0.92–1.02.
- **Stockdon 자료 자체 (재계산 ✓)**: Melby (2012) ERDC/CHL TR-12-24 부록 D 표 D11–D19 (Stockdon 2006 의 491 점) 로 원식 다시 계산 — 편향 +0.156 m · rms 0.372 m (원문 −17 / 38 cm 와 맞음, 부호 관례만 다름). Tp 3.7–17 s (중앙 10.5), Tp < 6 s 는 28 점 (5.7 %, Duck90 · 94 · SandyDuck · Terschelling). 관측/Stockdon 중앙: **Tp < 6 s 1.77** · 6–7 s 1.54 · 7–8 s 1.16 · 10–12 s 1.09 · ≥ 12 s 1.01 / H0/L0 0.03–0.05 1.46. **우리와 비슷한 점 (Tp 4–6.5 · β 0.07–0.13 · H0 0.6–1.6 m) 26 점: 중앙 1.70 (1.23–2.76), R2/H0 중앙 0.88** (서브에이전트 계산). 우리 풍파 R2 0.81 m (R2/H0 0.81) 는 이 범위의 아래–중앙. Stockdon 은 같은 H0 에서 R2 ∝ Tp (9.5/5 = 1.9 배) — 우리 너울/풍파 ~1.2 배가 관측 경향 (Tp 짧을수록 비가 커짐) 과 맞음. 주의: Duck 의 짧은 Tp 기록이 너울 섞인 쌍봉이면 과소예측이 부풀려짐 · 비와 H0/L0 의 상관 일부는 공유 변수.
- Melby (2012) ✓: 같은 Hm0 · Tp 에서 관측 runup 최대 ~4.5 배 퍼짐. Atkinson et al. (2017) CE 119 △: NSW · QLD 11 해변, 같은 파랑에 식 간 1.5 배까지 갈림, R2 는 Holman (1986) · Vousdoukas 가 최선 (Stockdon 순위 · 주기별 편향 찾지 못함). Passarella (2018) ✓ · Power (2019) △ · Didier (2020) △: 주기별 Stockdon 편향 분석 없음.
- **모델 쪽 후보**
  - Guza & Feddersen (2012) GRL 39 L11607 ✓: funwaveC, 연안 1.15–2.25 km 주기, σθ 5 → 30° 에서 정규화 IG swash 1.5 배 변화 (C2 결합은 정면 · 분산 0 에서 최대), **setup · S_inc 는 분산과 무관**. runup 판정 두께 4 d0 (9–21 cm), Raubenheimer & Guza (1996) 인용 — 5 vs 15 cm 에서 S_inc 30 % · S_IG 15 % 차.
  - van Ormondt, Roelvink & van Dongeren (2021) JMSE 9:1185 ✓: XBeach-NH+ 2D (연안 1 km) D 0/15/30° — S_IG 40 % 넘게 감소 가능, **setup 도 D 와 함께 감소**, S_inc 무관. 실측 대비 D = 0 이면 R2 bias +0.334 m. (24° 에서 IG ~0.67 · setup ~0.76 은 지수항만 쓴 서브에이전트 계산 — 식 일부 미확인)
  - de Beer et al. (2021) CE 163:103788 ✓: XBNH 2DH 연안 380 m cyclic, SandyDuck — R2 bias +0.06 m, 파 변형은 쇄파 시작 기준에 민감 · 마찰에 둔감. 판정 두께 5 cm.
  - Chen, Raubenheimer & Elgar (2024) JGR Oceans ✓: roller 는 얕은 bar (저조) 에서 해안선 setup 을 키움 → roller 부재는 setup 과대 원인이 아닐 가능성. Apotsos (2007) △: 바닥 응력 빼면 setup 과소.
  - Bonneton (2007) △: 안쪽 surf · swash 의 bore 는 shock 으로 다루는 게 맞음 → "NSWE 소산 부족" 근거 약함.
- **우리 판정 두께 확인 (q 실행 CSV, 기본 2 cm · 5 mm · 5 cm, 4 줄 평균의 98 백분위 — 도구 방식과 다른 간이 계산)**: 2 cm → 5 cm 에서 R2 너울 0.909 → 0.821 (−10 %) · 풍파 0.738 → 0.650 (−12 %). 너울 · 풍파 비슷하게 줄어 **풍파만의 과대는 판정 두께로 설명 안 됨**.
- **결론**: (1) 풍파 1.5 × Stockdon 은 Stockdon 의 짧은 주기 과소예측 범위 (비슷한 조건 관측 1.23–2.76, 중앙 1.70) 안 — 모델 결함으로 보지 않음. 풍파 검증 기준은 Stockdon 비 대신 "Stockdon 자료 Tp ≤ 6.5 · β 0.07–0.13 부분집합의 R2/H0 (중앙 0.88)". (2) 모델 쪽 남은 후보는 안쪽 12.8 m 의 방향 분산 제거 (GF12 · VO21 — IG · R2 과대 방향) → 안쪽 340 m 확장 뒤 다시 잼.

### D-M7-56. 재구성 limiter — θ 선택 · 해안 방향 와도 감쇠 · 물가 안정 (2026-12-01, m3-log #99 다음)
- 배경: 우리 안쪽 NSWE 는 KP07 + generalized minmod θ = 1.3 (θ 1 = minmod, 2 = MC). #99 에서 dy 0.5 m 의 와도가 같은 해상도로 평균한 dy 0.05 m 장보다 −21 % (바깥 surf −31 %) → 계산 감쇠.
- **θ 값 (Kurganov 계열)**
  - Kurganov & Tadmor (2000) JCP 160:241 ✓: θ ∈ [1, 2], 스칼라는 2 로 충분 · **연립계 최적 1.1–1.5**. Kurganov & Tadmor (2002) NMPDE 18:584 ✓: θ ≈ 2 는 over-compressive 진동, 한 경우는 1.3 도 진동 → 1.
  - Kurganov & Petrova (2007) CMS 5:133 ✓: 모든 예 θ 1.3 ("대부분 문제에서 최적"), 불연속 바닥만 1. 양수성은 θ 와 무관 (재구성 보정 + CFL 2D ≤ 1/4).
  - Bollermann et al. (2011, 2013) ✓ · Chertock et al. (2015) ✓ · Chu–Kurganov–Xin (2024) ✓: 1.3. Kurganov & Lin (2007) ✓: 2D 1.5. **Chertock, Dudzinski, Kurganov & Lukáčová (2018) Numer. Math. 138:939 ✓ (Coriolis · 회전류): θ 1.5 가 "가장 정확 · 안정"**. gpuocean 코드 ✓: KP07 1.3 · 회전 SWE (CDKLM16) 1.8. Basilisk ✓ 1.3. Celeris Advent ✓: 주석 "1.3 good default", 예제 입력 2. **Celeris-WebGPU ✓: 기본 θ 2, 수심 < 0.02 × 기준 수심이면 θ → 1 선형 전환 (해안선 근처 upwind)**.
  - Lie & Noelle (2003) SISC 24:1157 ✓: MM(θ) TVD 범위 1 ≤ θ ≤ 4/(1 + 2|λ|) — CFL 에 묶임 (λ 0.5 → 2). 방향별 θ 다르게 쓴 KP · SWE 문헌은 못 찾음 (이론상 재구성 · 양수성은 차원별이라 허용 — 추론).
- **다른 연안 모델의 limiter**: FUNWAVE-TVD ✓ 4 차 MUSCL (Yamamoto minmod 단계 + 저차 van Leer, Erduran 2005 → vL 이 더 정확) · NHWAVE ✓ van Leer · XBeach-NH ✓ McCormack 보정에 minmod ("충분해서 더 안 봄") · SWASH ✓ 수심 보간 MUSCL, 진동이면 minmod 권장 · GeoClaw ✓ 예제 MC · Hubbard & Dodd (2002) ✓ 검증 전부 minmod · Bonneton (2011)/Tissier (2012) ✓ 저소산 5 점 + 2 배 묶는 limiter · ANUGA ✓ β 0.5 → 1.0 이면 마른 댐붕괴 불안정 (진폭 유지 66 → 97 %). Tavakkol & Lynett (2017) ✓: **"minmod 의 수치 소산이 쇄파 소산을 흉내"** — limiter 소산이 surf 물리처럼 쓰이는 예.
- **limiter 비교 (정량)**: Choi, Shi, Malej & Smith (2018) OM 131:86 △ (초록): FUNWAVE 5 기법 — 연안류 세기 비슷, **소산 큰 기법일수록 와도 · enstrophy 감쇠 큼**, 4 차에선 vL 이 minmod 보다 소산적, 2D 고주파 진동은 CFL 낮추면 줆. Choi & Seo (2018) JKSCOE 30:143 ✓: 쇄파 사례 minmod 4 차 발산 · vL 은 CFL 0.08–0.1 에서 완주. Cao et al. (2021) AOR 112 △: NHWAVE superbee 쇄파 전 에너지 증가. Sanders & Bradford (2006) JEM 132:87 △: double-minmod (MC) 가 순환 영역을 minmod · superbee 보다 잘 냄. Ayog et al. (2021) J. Hydrol. ✓: Sweby β **< 1.3 이어야 wet-dry 근처 안정**, superbee 는 wet-dry 에서 심한 불안정. Berger et al. (2005) ✓: 압축적 limiter 는 비스듬한 불연속을 계단화.
- **와도 감쇠의 다른 뿌리 — flux**
  - Barsukow (2019) Math. Comp. 88:1621 ✓: 직교 격자 차원별 Roe/HLL 형 확산은 와도 보존이 아님 (와도 보존 ⇔ 정상 상태 보존 ⇔ 올바른 저 Mach 극한), 고치려면 8 이웃 다차원 stencil. Chalons, Kokh & Stauffert (2019) arXiv 1902.01067 ✓: SWE travelling vortex Fr ~1e-2 에서 보정 없으면 소용돌이 완전 소멸, 압력 확산에 O(Fr) 곱하면 회복. Dellacherie, Omnes & Rieper (2010) JCP 229 △: 직교 격자에서 부정확, 삼각 격자에선 정확. Thornber et al. (2008) JCP 227:4873 △: 재구성 단계에서 속도 점프 × min(1, M). Kemm (2012) arXiv 1206.0397 ✓: HLLE 는 shear wave 를 감쇠 (carbuncle 없음 대가). Kurganov & Lin (2007) ✓ · Kurganov & Xin (2023, LDCU) △: CU 의 확산항을 줄여 접촉 · 2D 구조를 날카롭게 (진동 증가).
  - (추론, 서브에이전트) CU 확산 a⁺a⁻/(a⁺−a⁻)·ΔU 는 접선 운동량에도 ~√(gh)/2 로 걸림 — upwind |u| 대비 ~1/(2Fr) 배 (Fr 0.1–1 → 0.5–5 배). 1 차로 떨어지는 극값 (와류 중심) 에서 ν_y ~ ½ a Δy 라 dy 10 배면 10 배.
- **쇄파대 와도 격자**: Feddersen (2014) JPO 44:600 ✓ funwaveC dx 1 · dy 1.25 m, 쇄파 와도 강제의 80 % 넘게가 연안 길이 < 20 m (수심 ~2.5 m). Spydell & Feddersen (2009) ✓ dx 1 · dy 2. Clark (2010) ✓ dy 1.25. Chen et al. (2003) ✓ 1.5 × 4 · 실험실 0.03 × 0.06. **Nuss et al. (2025) JGR Oceans ✓ FUNWAVE-TVD 실험실 dx 0.05 · dy 0.1 m — "surf eddy 해상에 충분"** (수렴 시험은 없음). Kirby et al. (2016) CACR-16-01 ✓: 파고는 20/10/5 m 같음, eddy 는 "strongly grid dependent". 문헌 aspect 1.25–2.7, **와도 rms 를 dy 함수로 정량한 연구는 없음**.
- **결정 (계획, 시험 전)**
  1. y 재구성만 θ_y (`-thetay=`) — 1.3 / 1.5 / 2.0. 물가 보호: 세 칸 중 반쯤 젖은 칸이 있거나 h < 1 cm 면 θ_y = 1 (Celeris-WebGPU · Ayog · Bollermann 식). x 는 1.3 그대로 (쇄파 bore · 소산 보정이 이 값에 맞춰져 있음).
  2. 판정: 51.2 m 풍파 dy 0.5 의 와도가 vB0.05 cg10 대비 −10 % 안 · 처오름 / setup / 쇄파 통계 · V(x) 변화 < 5 % · 진동 · NaN 없음.
  3. θ_y 2 로도 −10 % 에 못 미치면 (극값 clipping · flux 확산이 주원인) → flux 쪽: y 면의 접선 운동량 확산을 줄이는 Kurganov–Lin / LDCU 형 수정 또는 Thornber 형 저 Froude 보정을 다음 문헌 조사 후 시험. 그래도 안 되면 dy 0.25 (aspect 5).

### D-P9. 분산 (Boussinesq) 격자의 CFL — 바깥 격자 (2026-12-06, perf-01 m3 뒤)

- 바깥 격자: Madsen & Sørensen (1992) Boussinesq, Celeris 방식 (KP07 유량 + 분산 시간 미분 항은 줄마다 삼중대각 풀이). SSP-RK2, Cfl 0.25 min 꼴. 칸 dx 0.25 m × dy 1 m 로 4 배 비등방.
- Shi et al., FUNWAVE-TVD 매뉴얼 (CACR-11-04 v2.0) §3.3 식 (42): Δt = C·min(Δx/(|u|+√(g(h+η))), Δy/(|v|+…)), **C = 0.5** 로 예제를 돌렸다. SSP-RK3, MUSCL-TVD + HLL, 매 RK 단계마다 삼중대각으로 (u, v) 를 푼다. 분산 때문에 따로 거는 Δt 제한은 없다. https://www1.udel.edu/kirby/papers/shi-etal-cacr-11-04-version2.0.pdf
- Tavakkol, Son & Lynett 2019 (Celeris Advent, arXiv 1909.04153) §3.2.2 식 (22): CFL = Δt·max(max|u±c|/Δx, max|v±c|/Δy) (min 꼴). KP07 이론 한계 0.25, 실제로는 0.5 안전 계수로 **0.125 이하**. 가변 Δt 를 넣은 이유는 가파른 면 처오름에서 유속이 급히 커져 불안정해서였다. 시간 적분은 AB3 (안정 영역이 SSP-RK 보다 작다). https://arxiv.org/pdf/1909.04153
- 정리:
  - 두 모델 모두 분산 항은 삼중대각 (암시) 이라 Δt 상한은 쌍곡 CFL 이다. 분산 고유 제한을 적은 곳은 없다.
  - 두 모델 모두 min 꼴. FUNWAVE 는 0.5 (HLL · RK3), Celeris 는 0.125 (KP07 · AB3, 처오름 안정 여유).
  - 우리 바깥은 KP07 + SSP-RK2 라 양수 보존 이론은 안쪽과 같다 → D-P8 의 합 꼴 0.5 가 같은 이론 안에 있다. dx:dy = 1:4 라 Δt 가 최대 ~1.6 배.
  - 위험: Celeris 가 본 처오름 불안정 · 분산 F*_t 외삽 (지난 Δt 로) 이 커진 Δt 에서 어떻게 되는지. → 바깥만 따로 켜는 cvar 로 900 s 비교 · 쇄파 · 처오름 통계로 확인한다.
- 결과 (perf-01 o1): 바깥 0.5 는 발산은 없지만 기본 화면 S_IG −3.9 % (±0.8 %) · 평균 바닥 변화 −8 % · 지형 8.5 mm. 안 쓴다 (기본 0). 분산 격자는 Δt 가 정확도에 보인다 — Celeris 의 낮은 CFL 과 같은 방향.

### D-P8. 2D CFL — 축별 min 꼴에서 합 꼴로 (2026-12-05, perf-01 f1)

- Kurganov & Petrova 2007 (CMS 5(1), 133–160), Theorem 3.1: 2D 양수 보존 조건은 Δt ≤ min(Δx/4a, Δy/4b) 이다 (a, b 는 축별 최대 국소 속도). 증명은 칸 평균을 x 쪽 반 · y 쪽 반으로 나눠 1D 결과 (λa ≤ 1/2, Thm 2.1) 를 쓴다. 그래서 축마다 1/4 이 된다. Remark 3.2: SSP-RK 도 그대로 성립한다. 우리 `Cfl = 0.25` 가 이 조건이다.
- Bollermann, Chen, Kurganov & Noelle 2013 (JSC, arXiv 1412.3580): Lemma 4.1 — 반쯤 젖은 칸에서는 어떤 유한 CFL 로도 양수를 보장 못 한다. Thm 4.1 — draining time 으로 나가는 플럭스를 자르면 표준 CFL (λa ≤ 1/2) 로 양수가 보장된다. 전역 Δt 는 줄지 않는다 (Remark 4.3). 실험은 CFL = 0.5 로 돌렸다. 우리 `DrainAt` 가 이 방식이다.
- 합 꼴 유도 (우리): 선형 재구성에서는 칸 평균 = (동+서 면값)/2 = (남+북 면값)/2 가 둘 다 성립한다. 그래서 반반 대신 가중 α = λa/(λa+μb), 1−α 로 나눌 수 있다 (Perthame & Shu 1996 의 1D 분해와 같은 볼록 결합). 각 1D 부분은 (λ/α)a ≤ 1/2 이면 양수이고, 이 조건은 **λa + μb ≤ 1/2** 이다. 반반 (α = 1/2) 이면 KP07 의 1/4 꼴로 돌아간다. 합 꼴 0.5 는 언제나 min 꼴 0.25 보다 Δt 가 같거나 크다 (a/Δx + b/Δy ≤ 2·max). Δx ≪ Δy 인 넓은 격자 (5 cm × 0.5 m) 는 b/Δy 가 작아서 Δt 가 최대 2 배가 된다.
- 주의: a, b 는 전역 최대를 따로 잡는다 (위치가 달라도 더함 → 보수적). 분산 (바깥) 격자는 Boussinesq 항의 안정 조건이 따로라 손대지 않는다. 바닥 (Exner) · 마찰 · TKE 는 Δt 가 커져도 같은 식으로 풀리므로 900 s 비교로 확인한다.
- 결정: `r.SandGrid.CflSum` 기본 0.5 (0 = 예전). 900 s 통계 4 종이 같고 지형 차이 ≤ 1.5 mm (1 %). 넓은 격자 GPU 프레임 −1.5 ms, 정사각 기본 격자는 0 (perf-01 f1).

### D-P7. async compute 겹침 — 격자를 장면과 (2026-12-05, perf-01 a1–a8)

- NVIDIA, *Advanced API Performance: Async Compute and Overlap*: 그림자 맵 래스터는 ZROP/PROP/RASTER 위주라 compute 와 잘 겹친다. 겹침은 warp 점유가 아니라 단위 처리량으로 판단하라고 한다. async 작업은 sync 큐가 의존하기 전에 끝날 만큼 짧게 하라고 한다. https://developer.nvidia.com/blog/advanced-api-performance-async-compute-and-overlap
- AMD GDC 2016/2017 (*D3D12 Right On Queue* · *Asynchronous Compute Deep Dive*): 동기 경로를 남기고 async 켜고 끈 측정으로 판단하라고 한다. 짝지을 기법은 fence 로 명시적으로 정한다. https://gpuopen.com/download/GDC2017-Asynchronous-Compute-Deep-Dive.pdf
- UE: RDG 는 같은 graph 안에서만 async fork/join 을 한다. RTX 30 이후 NVIDIA 는 `GSupportsEfficientAsyncCompute` 가 기본으로 켜진다 (D3D12Adapter.cpp). 이 PC 는 RTX 4060 Ti 다.
- 결정: 격자를 장면 graph 의 async compute 로 옮긴다. 엔진 async 패스 6 종은 graphics 로 돌린다 — compute 큐가 하나라 격자 뒤에 줄 서서 graphics 를 막는다. 화면 1 프레임 늦음은 받아들인다. 결과 −0.9 ~ −1.2 ms.

### D-P6. 바닥 갱신 간격 — 흐름 서브스텝 N 번에 한 번 (2026-12-05, perf-01 b1)

- XBeach 매뉴얼: 흐름과 바닥 식을 차례로 푼다. 바닥은 매 수치 시간 단계마다 갱신하거나, 정해진 단계 수마다 갱신한다 (morfac 가속의 기반). https://xbeach.readthedocs.io/en/latest/xbeach_manual.html
- Carraro et al., *Mathematical study of linear morphodynamic acceleration and derivation of the MASSPEED approach* (arXiv 1912.05245): 형태 가속은 한 형태 단계 안에서 바닥 반응이 흐름에 대해 선형일 때만 맞다. 쓸 수 있는 가속에는 CFL 비슷한 상한이 있다. https://arxiv.org/abs/1912.05245
- LES–퇴적 결합 (arXiv 2207.11190): 형태 단계를 흐름 단계의 약 10 배로 잡았다. 흐름 단계를 둘 다에 쓰면 비용만 크고 정확도 이득이 없다고 한다. https://arxiv.org/pdf/2207.11190
- 조건: 갱신 간격 동안 바닥 변화가 작고 흐름에 대해 선형이어야 한다. 우리 서브스텝은 ~1.8 ms 이고 N = 4 면 ~7 ms 다. 스워시 bore 가 칸을 지나는 시간 (~0.1–1 s) 보다 훨씬 짧다. morfac 을 곱한 바닥 변화도 간격당 µm 수준이다.
- 방법 (우리): **시간 적분 플럭스**. q 를 N 번 찍어 쓰는 게 아니라 매 서브스텝 q·Δt 와 부유사 순 침식을 누적한다. N 번째 서브스텝에 Exner 를 한 번 푼다. 모래 양은 그대로 보존되고 (망원 합), 표본 aliasing 이 없다. 흐름이 보는 바닥만 최대 N−1 서브스텝 늦다. 사태 (avalanche) 는 호출마다 넘친 양의 ¼ 을 옮기는 이완이라 호출이 N 배 드물어진다. 그래도 초당 ~140 번이라 스워시 시간 규모에서는 즉시와 같다고 봄 → 900 s 지형 비교로 확인한다.
- 결과: N = 4 기본. 900 s 통계 4 종이 같고, 지형 차이 최대 0.54 mm (반올림 수준), 격자 −0.18 ms (perf-01 b1–b4).
- 지하수는 이번에 손대지 않음. 명시 Dupuit 안정 Δt 는 0.075 s 로 충분히 크다 (D-M6 근처 줄 1934). 그러나 얇은 스워시 막의 침투 교환은 빠르다 → 따로 검토.

### D-P5. 장면 설정 — VSM 방향광 해상도 bias · TSR 이력 해상도 (2026-12-05, perf-01 s1–s4)

- Epic, *Virtual Shadow Maps in Unreal Engine* (문서): 방향광 clipmap 해상도 감쇠는 Shadow scalability 의 `r.Shadow.Virtual.ResolutionLodBiasDirectional` 로 정한다. 값을 낮추면 해상도가 오르고 page pool overflow 위험이 생긴다. Nanite 를 안 쓰는 프로젝트엔 VSM 이 잘 안 맞을 수 있다고 적혀 있다. https://dev.epicgames.com/documentation/en-us/unreal-engine/virtual-shadow-maps-in-unreal-engine
- Epic tech blog, *Virtual Shadow Maps in Fortnite Battle Royale Chapter 4*: 해 그림자 해상도 목표를 예전 데모의 절반쯤으로 낮춰 60 fps 를 맞췄다. Non-Nanite 물체 (크고 여러 페이지를 덮는 것) 는 성능 문제의 큰 원인이다. 캐시가 안 되는 경우 `r.Shadow.Virtual.Cache.ForceInvalidateDirectional` 로 bookkeeping 을 줄인다. https://www.unrealengine.com/tech-blog/virtual-shadow-maps-in-fortnite-battle-royale-chapter-4
- Epic, *TSR FAQ* · TSR feedback thread: 이력 200 % 는 이력→출력 해상도 resolve 패스가 더해져 비싸다. 콘솔급엔 부적합하다고 Epic 답변에 있다. https://dev.epicgames.com/documentation/en-us/unreal-engine/temporal-super-resolution-frequently-asked-questions-for-unreal-engine · https://forums.unrealengine.com/t/tsr-feedback-thread/883977/5
- 결정: 두 값을 엔진 High 값으로 둔다 (bias 0, 이력 100). 측정은 장면 −0.60 · −0.50 ms, 화면 차는 평균 2/255.
- 다음 후보: 캐시가 안 되면 `ForceInvalidateDirectional` 이 bookkeeping 을 줄인다 (위 Fortnite 글).

### D-P1. GPU 스텐실 — 공유 메모리 타일 · 마른 블록 건너뛰기 (2026-12-01, perf-01 c5)
- **Brodtkorb & Sætra (2012)**, "Explicit Shallow Water Simulations on GPUs: Guidelines and Best Practices", CMWR 2012 (Urbana-Champaign) ✓ (원문 PDF)
  - 블록 하나가 자기 칸 + 가장자리(apron)를 공유 메모리에 한 번 올려 이웃 읽기를 나눠 쓴다 — 큰 블록이면 스레드당 읽기가 한 개 남짓 (없으면 여덟 개). 블록 크기는 공유 메모리 크기에 묶이고, 최적값은 정하기 어렵다고 함.
  - **마른 블록 건너뛰기 (sparse simulation)**: 블록마다 물이 있는지 기록해 젖은 블록 + 그 이웃만 커널을 띄운다 — 계산과 대역폭을 둘 다 아낀다 (그림 2 댐 붕괴).
- 우리 적용 (perf-01 c5): Face 패스에서 칸 재구성을 타일로 한 번만 — **효과 없음** (결과 → perf-01 "c5 · c6"). 2012 GPU 는 L1 캐시가 작아 타일이 컸지만, 4060 Ti 는 L1/L2 가 이웃 재읽기를 이미 흡수하는 것으로 보임. 남는 후보는 대역폭 자체를 줄이는 쪽 (마른 블록 건너뛰기 · 패스 사이 버퍼 줄이기).

### D-P3. 마른 칸 건너뛰기 — 블록 목록 vs early exit · 안전 여유 (2026-12-02, m3-log #105, 340 m 안쪽)
- **Brodtkorb & Sætra (2012)** CMWR (D-P1 과 같은 원문) ✓: 블록이 step 끝에 "다음 step 도 확실히 마름" 이면 −1, 아니면 자기 위치를 버퍼에 → 정렬 · 개수만큼만 블록 launch. 젖은 블록 옆 마른 블록도 계산 (compact stencil → 물은 step 당 ≤ 1 칸). 정렬 비용 "작은 penalty". 그림 3 (마른 바닥 원형 댐 붕괴, 평균 젖음 ~26 %): 전체 < early exit < sparse compute ≈ sparse memory 순으로 빠름 (배수 미판독).
- **Brodtkorb, Sætra, Altinakar (2012)** Comput. Fluids 55:1–12 (doi:10.1016/j.compfluid.2011.10.012) △ (2 차 인용): 블록 early exit — 마른 영역이 크면 2 배 넘게 빨라지나 물이 퍼진 뒤엔 일반 커널보다 느려 둘 중 빠른 쪽 자동 선택. 완전히 젖으면 작은 penalty.
- **Sætra (2012)** "Shallow water simulation on GPUs for sparse domains", ENUMATH 2011 (Springer) — 원 논문 (미열람).
- **Vacondio, Dal Palù, Mignosa (2014)** Env. Model. Softw. 57:60–75 — 미열람. 같은 그룹 Aureli 외 2020 (Water 12:637) 은 블록 재구성으로 마른 블록 제외라고만.
- 정리 (우리 적용 판단): 셀 단위 목록 · 분기는 coalescing 을 깸 → **타일 단위**. 목록 + DispatchIndirect 가 early exit 보다 낫다는 것이 유일한 비교. 여유 칸 = (갱신 사이 서브스텝 수) × (RK 단계 수) + 재구성 반경 2 (유도 — 문헌은 매 step 갱신 + 이웃 1 링). 함정: 패스마다 활동 기준이 다름 (마른 경사 사태 · 마른 모래 아래 지하수), x 줄 삼중대각 풀이는 줄 전체가 비활성일 때만 건너뛰기 안전.
- 우리 격자: 안쪽 340 m 에서 한 번도 안 젖는 x 열 22–34 % (너울 처오름이 x 7.4 m 까지, 지하수는 x 2–6 m 부터) → 건너뛰기 상한 대략 안쪽 1.5 ms. 줄 풀이 · 지하수가 걸려 실제는 더 작음.
- **적용 (perf-01 c11, 2026-12-02)**: 마른 곳이 땅 쪽 (작은 i) 띠라서 타일 목록 대신 **열 시작점 하나** (Brodtkorb 블록 목록의 1 차원 꼴 — 정렬 · 목록 없음, 연속 읽기 그대로). 1 단계 Level (격자 전체) 이 젖은 칸 (h > ε) 최소 i 를 그룹 공유 메모리 최소 → 전역 atomic 하나로, 1 스레드 패스가 s = ⌊(i_min − 여유)/8⌋·8 과 간접 인자. 여유 8 칸 = 서브스텝 2 단계 × CFL < 1 칸 + 재구성 반경 2 + 그룹 맞춤 (유도). 2 단계는 s − 2 칸부터 U1 을 읽으므로 1 단계 Update 가 [s − 8, s) 에 U1 = U0 를 복사. 얕은 물 패스 (Level · FaceXY · Update) 만 — 퇴적 · 지하수 · 부유사는 마른 땅에서도 일하므로 (D-P3 함정) 그대로.
  - **ε = 0 (h > 0) 은 출력 비트까지 같지만 거의 안 건너뜀** — 땅 칸 수위는 처음에 CPU 배정도 칸 바닥을 float 로 바꾼 값, GPU 칸 바닥은 float 꼭짓점 평균이라 h 가 ±1 ulp (~1e-7 m) → 절반이 "젖음". ε = 1e-6 m 이면 넓은 안쪽 FaceXY −34 % · Update −29 %, 그러나 그 막 (h ≤ 1 µm) 을 기준 계산이 미세하게 옮겨 10.9 s 에 처오름 넷째 자리부터 달라지고 혼돈으로 커짐 (여유 32 칸은 20 s 까지 같음). 1 µm 막은 물리적 의미가 없으므로 비트 동일 대신 900 s 통계로 판정.

### D-P4. 메모리 한계 패스 합치기 (kernel fusion) — 넓은 안쪽 Update (2026-12-02, perf-01 w1 뒤)
측정 근거: perf-01 w1 — 넓은 안쪽 (672×680) 에서 I.Update 만 호출당 4.8 배 (칸 2.66 배), L2 hit 99 → 83 %, DRAM 27 → 65 %. float4 버퍼 하나 7.3 MB, Update 가 만지는 버퍼 합 ~40 MB > L2 32 MB → 앞 패스 (Face · Drain) 가 쓴 것을 L2 에서 못 받고 DRAM 왕복.
- **Wahib & Maruyama (2014)**, "Scalable Kernel Fusion for Memory-Bound GPU Applications", SC14, doi 10.1109/SC.2014.21 △ (초록 · IEEE 기록만): 유한차분 코드의 수십 개 메모리 한계 커널 — 합치면 재사용 데이터가 칩 안 (캐시 · 공유 메모리) 에 남아 외부 메모리 왕복이 준다. 실제 앱 2 개 1.35 · 1.2 배. 합칠 후보는 "코드 없이 상한 추정" (바이트 수) 으로 고른다. 이웃 의존이 있으면 halo 를 중복 계산.
- **Jumah & Kunkel (2019)**, "Optimizing Memory Bandwidth Efficiency with User-Preferred Kernel Merge", COLOC @ Euro-Par 2019 ✓ (발표 자료 원문): 얕은 물 유한차분 8 커널 (flux 2 · 경향 3 · 갱신 3) 을 3 개로 — Broadwell 226 → 177 s (−22 %), 대역폭은 ~62 GB/s 그대로 → **메모리 한계에선 시간 ∝ 옮긴 바이트**. P100 결과도 있으나 미판독.
- 우리 적용 (perf-01 c9): 합칠 수 없는 경계 — Face → Dt (격자 전체 최대 속도 → Δt) → Update 는 전역 의존이라 Face 를 Update 에 넣을 수 없다 (넣으려면 지난 서브스텝 Δt 를 쓰는 물리 변경). 전역 의존이 없는 둘:
  1. **Drain → Update**: Drain 칸값 (Bollermann 배수 Δt) 은 Update 만 읽고, Update 는 경계마다 상류 칸 하나의 값만 쓴다 → Update 안에서 그 칸의 Drain 을 다시 계산 (자기 + 이웃 최대 4, 이웃의 Face · U · 바닥은 L1 에서). Drain 패스 (넓은 안쪽 0.42 ms) 와 Drain 버퍼 쓰기 · 읽기가 없어지고 계산이 같아 결과는 비트까지 같아야 한다.
  2. **2 단계 임시 + 복사 없애기**: 2 단계 Update 는 U0 를 자기 칸 하나만 읽으므로 (이웃은 U1) U0 에 제자리로 써도 경쟁이 없다 → UTmp 쓰기 + CopyU 패스 (넓은 안쪽 0.14 ms) 를 없앤다. U0 는 UAV 로만 묶고 읽기도 UAV 로.
  - 버퍼 형식 줄이기 (float4 → float3 · half) 는 모든 패스를 건드리므로 이 둘의 효과를 본 뒤.
  3. **c10 — Level 을 U 의 빈 4 번째 성분에** (2026-12-02): U 는 float4 (w, p, q, 0) 로 .w 는 늘 0 이었고 (2 단계 Update 가 0 을 씀), Level (float2: 물가 수면 L, 물가 표시) 는 Face · Update 가 U 와 **같은 칸 번호로** 따로 읽는다 (칸당 8 B 둘째 스트림). 문헌은 GPU 에서 AoS 보다 SoA 를 권하지만 (연속 스레드가 연속 주소를 읽어야 묶여 읽힘 — 예: Cholla, Schneider & Robertson 2015 arXiv 1410.4194 ✓ 검색 요약; 적응 격자 쓰나미 GPU, arXiv 1901.06798 ✓ 검색 요약) 그 이유는 띄엄띄엄 읽기다. U 는 이미 float4 를 스레드마다 연속 16 B 로 읽으므로 묶여 읽히고, .w 는 이미 옮기는 바이트 안에 있다 → Level 을 거기 넣으면 둘째 스트림 (넓은 안쪽 3.7 MB) 이 공짜로 사라진다. 형식: 물가 칸만 .w = L, 나머지는 조용한 NaN 비트 0x7FC0DEAD (예전 LevelCS 가 그 칸에 L = w 를 쓰던 것과 같게 읽을 때 L = w) — 같은 값을 읽으므로 결과 비트까지 같아야 한다. 물가 칸 L 은 (64 h̄ + Σb)/m (m ≥ 1) 로 유한이라 표시와 안 겹친다. 남는 것: Face 출력 2 × 7.3 MB 가 Update 의 가장 큰 입력 — half 로 줄이면 물리가 바뀐다 (보류).

### D-P2. GPU 삼중대각 풀이 — 워프 셔플 · Thomas-PCR 혼합 (2026-12-02, perf-01 ng1 뒤)
측정 근거: ng1 (Nsight) 에서 Solve · Eddy 의 1 · 2 위 정지가 `mio_throttle` (groupshared 명령 대기열) · `barrier`, DRAM 2–12 %. 줄 길이 — 바깥 x 835 (그룹 1024) · y 340 (512, 주기 → Sherman–Morrison 로 RHS 2 개), 안쪽 x 672 · y 256.
- **László, Giles & Appleyard (2016)**, "Manycore Algorithms for Batch Scalar and Block Tridiagonal Solvers", ACM TOMS 42(4) 31, doi 10.1145/2830568 ✓ (원문 PDF, §2.3 · §6.3 · §7)
  - **Thomas-PCR 혼합**: 줄을 스레드마다 길이 M 조각으로 나눔. ① 스레드마다 자기 조각 안을 수정 Thomas 로 "양 끝 2 값으로 표현" (레지스터) ② 남은 2×32 = 64 미지수를 워프 안 PCR (`__shfl`) ③ 경계값으로 조각 안 뒤대입. 입력 한 번 읽고 출력 한 번 씀, 중간값은 전부 레지스터.
  - 예: N 256 → M 8, 스레드마다 a·b·c·d·x 8 개씩. **레지스터가 한계**: Kepler 에서 단정도 N 320 (배정도 384) 넘으면 spill → 50 % 넘게 느려지고 이점 사라짐. 그 위는 단순 Thomas 가 이김.
  - X (연속) 방향은 읽은 뒤 조각 단위로 전치 필요 — 공유 메모리 전치보다 **레지스터 셔플 전치가 단정도에서 2 배** 빠름.
  - Y 이상 (띄엄 방향, Alg. 11): 워프가 이웃 줄 G 개를 같이 맡아 옆 스레드 = 옆 줄로 읽기 (coalesced), 줄별 축소계를 공유 메모리로 모아 워프 PCR. 같은 조건에서 혼합이 단순 GPU 풀이보다 1.5 배 (배정도 1.8 배).
- **Giles, László, Reguly, Appleyard & Demouth (2014)**, "GPU Implementation of Finite Difference Solvers", WHPCF 2014, doi 10.1109/WHPCF.2014.10 (초록 · 슬라이드) — 같은 혼합을 금융 PDE 에, 명시적 풀이는 셔플로 이웃 교환.
- **Kim, Wu, Chang & Hwu (2011)**, "A Scalable Tridiagonal Solver for GPUs", ICPP 2011 (초록) — tiled PCR 로 큰 계를 독립 부분계로 쪼갠 뒤 스레드마다 Thomas (p-Thomas). 전환점은 계 크기 · 하드웨어에 따라. PCR 만 쓰면 계 전체가 공유 메모리에 들어가야 하는 한계를 지적.
- **Zhang, Cohen & Owens (2010)** (위 항목, PPoPP) — 시간은 일량보다 단계 수, CR 은 bank conflict.
- UE 5.8: `CFLAG_WaveOperations` (DXC · SM6, 예 `Nanite/Voxel.cpp`) + `RHISupportsWaveOperations(Platform)` 로 컴파일, 런타임 `GRHISupportsWaveOperations`. NVIDIA 워프 32.
- **우리 적용 검토** (미착수):
  - 워프 하나 = 줄 하나는 M = 835/32 ≈ 27 (Sherman–Morrison 이면 RHS 2 개) → 논문 기준 spill 영역. → **줄 하나에 워프 여러 개** (예 x 835: 128 스레드 × M 7, y 340: 64 스레드 × M 6): ①② 조각 축소는 레지스터, 축소계 2T (256 · 128) 만 groupshared PCR (8 · 7 단계) — 지금 (1024 원소 × 10 단계, 배열 5 개) 보다 groupshared 일량 ~1/5, 그룹 크기 1024 → 128 로 상주도 좋아짐. 축소계의 첫 5 단계는 셔플로 바꿀 여지.
  - 주기 y: 축소계가 주기 꼴이 됨 — 우선 지금처럼 Sherman–Morrison (RHS 2 개) 유지.
  - 안정성: Thomas · PCR 모두 피벗 없음 → 대각 우세 가정 (지금 PCR 과 같음). 결과는 커널 안 1e-5 비교 (c5 방식) + 900 s 물리 확인.
  - 이 문서 4633 줄 후보 ① (지형 고정 동안 계수 미리 분해) 은 별개로 겹쳐 쓸 수 있음.
- **적용 c13 (2026-12-03) — 주기 y 줄**: p14 (PCR 을 빼도 SolveY 그대로 = 띄엄 읽기에 묶임) · c7 (줄 2 개 × 512 = 1024 스레드 그룹은 상주도가 떨어져 +14 %) 을 같이 풀려고 Alg. 11 꼴: 그룹 = 이웃 x 줄 8 개 × 조각 스레드 48 (384 스레드), 스레드 (g, t) 가 줄 g 의 연속 8 칸을 전역 메모리에서 직접 읽음 → 한 행 읽기마다 옆 스레드 8 개가 옆 x 칸 (32 B 섹터 하나, 전치 불필요). 주기는 SolveCS 와 같은 Sherman–Morrison (우변 2 개를 조각 Thomas · 축소계 PCR 에 같이 실음), 축소계는 줄마다 2T = 96 미지수 groupshared PCR 7 단계 (배열 4 개 × 8 줄 = 12 KB). 계수 식은 SolveCS 그대로 → 차이는 fp32 반올림 (c8 과 같은 1e-5 커널 안 비교로 확인).

### D-M7-57. 접선 운동량 (shear) 의 flux 확산 — HLLC 접선 upwind · anti-diffusion · shear switch (2026-12-02, m3-log #100–101)
- 배경: θ_y 2 로도 와도 회복 3–4 %p (#100) → 원인은 limiter 가 아니라 CU 확산 계수 a⁺a⁻/(a⁺−a⁻) ≈ √(gh)/2 가 y 면 접선 운동량 (hu) 에 걸리는 것 (추론).
- **(A) HLLC 접선 처리** — Toro (2001) 책 · Delmas & Soulaimani arXiv 2010.14416 §3.2 eq. 24–26 ✓: HLLC 는 마지막 (접선) 성분만 바꿈, F_t = F_h^HLL · v_t,L (S* ≥ 0) / v_t,R (S* < 0), dry bed 는 S* = S_R 또는 S_L. Chalons, Kokh & Stauffert (2019) ✓: transport 단계가 법선 속도 부호 upwind, positivity 는 CFL 조건 아래. Chu & Herty arXiv 2602.03348 ✓: semi-discrete CU 는 a± 를 자른 HLL 과 같은 꼴 → **F_t = F_h^CU · (F_h^CU ≥ 0 ? u_t,L : u_t,R)** 로 바꾸면 h · 법선 성분 그대로라 KP07 positivity · well-balance 유지 (추론), 실효 확산 c/2 → ~|u_n|/2. 위험: 정체점 (F_h ≈ 0) 근처 방향 튐 (h 무관).
- 연안 모델 flux: FUNWAVE-TVD 매뉴얼 v2.1 eq. 35–40 ✓ 는 **HLL** (키워드 이름은 HLLC) — 접선 확산이 우리와 같은 구조로 rip 연구에 쓰임. BOSZ HLLC △. Celeris KP07 CU △. 접선 upwind 의 surf eddy 효과를 정량 검증한 문헌은 없음.
- **(B) Kurganov, Liu & Zeitlin (2021) ESAIM M2AN 55:713 ✓**: 정지 shear (v = 2 | −1) 도 CU 는 보존 못 함 — "shear 영역의 과도한 수치 소산". 음속 항에 switch φ = α₁/√(α₁² + α₂²) (법선 운동량 flux jump vs shear flux jump) 곱함 → contact 오차 ~4 배 작음, KH · 회전 SW 소규모 에너지 증가. positivity 분석 없음 → 물가에선 φ = 1 (추론). 기원 Panuelos, Wadsley & Kevlahan (2020) JCP 414.
- **(C) Kurganov & Lin (2007) CiCP 2:141 eq. 3.3–3.6 ✓**: 확산 a⁺a⁻/(a⁺−a⁻)·[(u⁺−u⁻) − q], q = β·minmod(u⁺ − w_int, w_int − u⁻), β ∈ [0, 1], w_int = [a⁺u⁺ − a⁻u⁻ − (f⁺ − f⁻)]/(a⁺ − a⁻). 시험은 Euler 뿐, 성분별 (접선만) 적용 가능 (추론). LDCU (Chu, Kurganov & Xin 2024 arXiv 2405.07620 ✓): q 를 접선 성분 jump 로, 경계 근처 진동 · positivity 보정 따로 필요 (Cui 외 2025 JCP 538 △). **SWE 용 LDCU 논문 없음** (Kurganov 출판 목록 ✓).
- 저 Froude 보정: Chalons et al. (2019) ✓ 법선 (압력) 확산 × min(|u|/c, 1) — 법선 성분이라 우리 접선 문제엔 간접. Thornber (2008) △ 식 미검증. LCD-CU (Chertock 외 2023 △) 특성장별 속도 — 비용 큼.
- **결정**: (A) 를 `-tanup` 옵션으로 이미 구현 (m3-log #101, 접선 = F_h^CU · u_t upwind, 1 = y 면 · 2 = x · y) → 시험. 부족하면 (C) 접선만 KL q, (B) 는 positivity 위험으로 마지막.

### D-N1. 멀티플레이 뼈대 — 상태 동기화 방식 · UE 전송 한계 · 서버 시계 (2026-12-05, mp-01)

- **결정적 lockstep 은 못 쓴다 (우리 기록).** GPU 원자 합산 순서 때문에 같은 PC 에서도 비트 재현이 안 된다 (m0b-result 3-3, m0b-spike §2-3). GPU 제조사가 다르면 FMA · 초월함수 결과도 다르다. 그래서 **방장 권한 상태 동기화**로 간다.
- Fiedler, *Snapshot Compression* (Networked Physics 연재): 상대가 받았다고 알린 스냅숏 (baseline) 에 대한 차이만 보낸다. 가장 큰 이득은 "안 바뀜" 을 1 비트로 보내는 것이다. 그다음은 양자화다 (위치 96 → 50 비트). 정상 상태에서 baseline 은 왕복 시간쯤 늦다. https://gafferongames.com/post/snapshot_compression/
  → 우리: bed 를 타일로 나누고, 안 바뀐 타일은 비트 하나. 바뀐 타일은 마지막으로 보낸 값에 대한 Δb 를 0.5 mm 단위 int16 으로 보낸다. 첫 단계는 신뢰 전송 (reliable RPC) 이므로 ack · baseline 관리를 엔진에 맡긴다.
- 복셀 지형 멀티 사례 (llguy, *multiplayer part 4*): 클라이언트는 입력만 보낸다. 서버가 자기 지형에 적용하고, 바뀐 복셀만 "terrain delta" 로 다른 클라이언트에 보낸다. https://llguy.github.io/game/2020/05/01/multiplayer4.html  같은 구조. Astroneer 로 보이는 스팀 글 (app 361420) 에선 방장과 클라이언트 지형이 어긋난다는 보고가 있다 — 명령만 보내고 상태를 덮어쓰지 않을 때 생기는 일 △. 늦게 들어온 사람에게는 초기 지형 + 누적 변경을 보낸다 (Warzone 2100 포럼 제안) △.
- UE RPC 크기: 한 bunch 는 `net.MaxConstructedPartialBunchSizeBytes` (64 KB 근처) 를 넘으면 안 보내진다. 신뢰 버퍼 (RELIABLE_BUFFER 256) 를 넘치면 연결이 끊긴다. 배열 복제는 MaxArraySize · MaxArrayMemory 에 걸린다 (버전마다 수치가 다름 △, 포럼 · vorixo). Epic KB: 복제 시스템은 작은 실시간 상태용이다. 큰 자료는 쪼개서 시간에 걸쳐 보낸다. https://vorixo.github.io/devtricks/data-stream · https://forums.unrealengine.com/t/replicating-large-arrays-and-data-sets/265029
  → 우리: bed Δ 는 한 RPC 에 **16 KB 이하** 조각으로 나눈다. 한 프레임에 보내는 조각 수에 상한을 둔다.
- UE 대역폭 기본값: 연결당 MaxClientRate · MaxInternetClientRate 는 10–15 KB/s 근처다 (버전마다 다름 △). 클라이언트는 MaxClientRate 를, 서버는 ConfiguredInternetSpeed 를 쓴다 (Epic 직원 답, UE 5.5 Iris 글). https://indxzero.github.io/ue544cvarwiki/articles/maxclientrate · https://forums.unrealengine.com/t/how-is-server-to-client-bandwidth-controlled-in-iris-in-ue-5-5/2675046
  → 우리 추정 (수십–100 KB/s) 은 기본값을 넘는다. NetDriver 가 있을 때만 쓰이는 `[/Script/Engine.Player]` · `[/Script/OnlineSubsystemUtils.IpNetDriver]` 값을 올린다. 실제로 걸리는 값은 `stat net` 으로 확인한다.
- UE 서버 시계: `GetServerWorldTimeSeconds` = 로컬 시간 + 몇 초마다 받는 오프셋이다. 왕복 시간 보정이 없어서 0.35–0.4 s 틀린다고 측정됐다. 왕복 보정을 하면 5–40 ms 다. https://medium.com/@invicticide/accurately-syncing-unreals-network-clock-87a3f9262594 · https://vorixo.github.io/devtricks/non-destructive-synced-net-clock
  → 우리: 엔진 시계를 쓰지 않는다. 방장이 sim 시간을 보내고, 클라이언트가 왕복 시간을 직접 재서 보정한다 (NTP 식). 파도 위상 0.3 s 차이는 12 s 주기 너울에서 9° 라 보이기용으로는 괜찮다. 다만 처오름 화면 위치가 사람마다 다르게 보이는 건 피하고 싶다.

### D-T1. 격자 사태 이웃 — 4 이웃 (축) vs 8 이웃 (대각 포함) · 삽 스탬프 (2026-12-09, m5-log T1)
- 문제: 게임에서 판 구덩이가 사각 (마름모) 뿔이 된다. 사태 (XBeach avalanching, D-M3-23 줄 2040) 가 x · y 축 이웃만 보므로 각 축 기울기만 m_cr 로 묶인다 → 평형 구덩이의 등고선이 축에 맞춘 다각형.
- 문헌 확인 시도: 열침식 (thermal erosion / talus) 그래픽 문헌 (Musgrave 1989 · Olsen 2004 · Beneš & Forsbach 2004 "Simulating desert scenery") 에서 이웃 선택을 찾으려 함. **원문 미확인** — 검색 결과에 이웃 비교 서술 없음, Beneš 2004 PDF 는 받았지만 본문 추출 도구 (pypdf) 설치가 막혀 못 읽음. 다시 열 때: 그 PDF 의 sand slippage 절.
- 판단 (유도, 문헌 아님): 쌍마다 같은 식으로 주고받는 구조는 이웃을 늘려도 보존 (반대 부호). 대각 거리 √(Dx²+Dy²) 로 같은 m_cr. 한 꼭짓점이 이웃 8 에 동시에 주므로 넘친 양의 ⅛ (4 이웃 때 ¼ 과 같은 과보정 방지 논리).
- 측정: `-wavetooltest` 35 s 화면 — 4 이웃 (`-aval4`) 은 마름모, 8 이웃은 둥근 구덩이. 측정 경로 (BuildWaveScene) 는 4 이웃 그대로 (바이트 동일), 게임만 8 이웃.
- 삽 스탬프: 반구를 매 프레임 2 % 깎던 파기 → 삽질 한 번 = 날 모양 한 덩어리 (반폭 0.5R · 반길이 0.7R · 깊이 0.6R, 날끝 = 시선 방향). 날 크기는 손 삽 실물 (폭 ~20 cm) 에 맞춘 임시값 — 문헌 근거 없음, 사용자 화면 판정.
