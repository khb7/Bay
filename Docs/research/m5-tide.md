# M5 조석 — 문헌 조사 (2026-12-06)

확인 수준: ✓ 원문/초록/매뉴얼 직접 확인 · △ 2차 인용(검색 요약·다른 논문의 인용) · [미확인] 기억/추정.
"도출" = 우리 파라미터(K = 5e-4 m/s, n_e = 0.3, tanβ 0.05–0.1) 대입 계산. M2 ω = 2π/12.42 h = 1.405e-4 rad/s.

---

## 1. 조석을 바다 경계에 넣는 방식

| 모델 | 방식 | 근거 |
|---|---|---|
| XBeach | `zs0file` 에 (t, zs) 시계열, `tideloc` = 0(균일 `zs0`) / 1 / 2 / 4 꼭짓점. "입력 신호는 모델의 국소 time step 으로 보간". `tidetype` 기본 `velocity` (옵션 instant · velocity · hybrid). 바다 경계 `front` 기본 `abs_2d` (absorbing-generating, van Dongeren & Svendsen 1997). `abs_1d` 는 "경계에서 시간에 따라 변하는 수위(surge·IG)를 지정할 수 있다". `taper`(기본 100 s)는 **파도** 경계 spin-up 이고 조석 램프는 매뉴얼에 없음. `wbctype = off` 여도 `zs0file` 로 조석은 줄 수 있음. | ✓ XBeach manual (readthedocs, latest) 본문·파라미터 표 |
| XBeach (조석 + 파의 합성식) | abs 경계에서 조석이 Riemann 입사 성분의 기준 수위로 들어간다고 기억(대략 u = (1+√(gh)/c)u_in − √(g/h)(η − zs0)). 매뉴얼 본문에서 이 식을 찾지 못함. | [미확인] |
| FUNWAVE-TVD | (a) `TIDAL_BC_ABS = T`: sponge 안에서 η·u 를 0 이 아니라 **조석 기준값으로 완화**(relaxation). `TideBcType = CONSTANT`(`TideWest_ETA` …) 또는 `DATA`(`TideWestFileName`, 열: time, eta, u, v). (b) `TIDAL_BC_GEN_ABS = T`: `WAVEMAKER = ABSORBING_GENERATING` 과 함께, **기준값 = 조석 + 선형 파 해**, sponge 안에서 그 차이를 감쇠. 램프 파라미터는 문서에 없음. | ✓ FUNWAVE-TVD Tide Module 문서 (fengyanshi.github.io) |
| SWASH | `BOUNDCOND … BTYPE WLEV`(수위) / VEL / DISCH / RIEMANN / LRIEMANN / WEAKREFL. 강제는 Fourier 또는 시계열. 규칙·불규칙파를 줄 때는 WLEV·VEL 등을 지정하지 말라고 하며 **예외가 WEAKREFL**(수위 시계열 또는 파 스펙트럼을 받음). `SMOOTHING` = 경계 조건 램프 함수. 조석+파 동시 지정 예시는 못 찾음. | ✓ SWASH user manual 11.01 (BOUNDCOND) |
| Celeris Advent | 사인파 메이커(η, 유량 지정 — 경계로 들어오는 파를 처리 못함), v1.2.4 부터 균일 시계열 경계 파일(t, η, P, Q). 전용 조석 옵션은 못 찾음. | △ 검색 요약 (Celeris arXiv 1611.05984, ICCE 논문) |

**주의점(정리)**: 세 모델 모두 조석은 "경계의 기준 수위"로 들어가고 파도는 그 위에 얹힘. 흡수 경계(abs/WEAKREFL/sponge)의 기준을 조석 수위로 옮기지 않으면 흡수 조건이 조석 물을 반사하거나 막는다(FUNWAVE 가 sponge 기준값을 조석으로 바꾸는 이유). 조석 주기(12.42 h)는 파(10 s)보다 4 자릿수 느려서 램프는 **파 경계**에만 필요(XBeach `taper`, SWASH `SMOOTHING`).

---

## 2. 지역 조차

| 장소 | 값 | 형식 | 근거 |
|---|---|---|---|
| Narrabeen–Collaroy (시드니) | **평균 대조차 1.3 m**, microtidal, 반일주. d50 ≈ 0.3 mm, 길이 3.6 km, Hs ≈ 1.6 m, Tp ≈ 10 s | 반일주 | ✓ Turner et al. 2016, "A multi-decade dataset of monthly beach profile surveys and inshore wave forcing at Narrabeen, Australia", *Scientific Data* 3:160024 |
| Narrabeen 소조차 | 못 찾음. 근처 Camp Cove 예보 하루치 1.64 / 0.31 m | — | △ Windfinder (하루 스냅샷) |
| Barrenjoey (Narrabeen 북쪽) | 1989-04 측정 시 반일주 진폭 0.516 m (+ 2차 0.014 m) | 반일주 | △ Chen et al. 2010 HESSD 7:9155 가 Nielsen 1990 인용 |
| 하와이 Honolulu (NOAA 1612340, epoch 1983–2001) | MN(평균조차) 1.28 ft = **0.39 m**, GT(대일조차) 1.90 ft = **0.58 m**, DHQ 0.46 ft | 혼합(일조부등 큼) | ✓ NOAA CO-OPS datums API |
| 제주 서귀포 | M2 진폭 **77.9 cm**, 제주항 70.1 cm. S2·K1·O1 못 찾음 → 대조차 못 확정 | 혼합(반일주 우세) | ✓ 김구·이상호 1986, "제주도 주변 M2조의 진폭변화", 한국해양학회지 21(3):171–183 (초록) |
| 서귀포 대조차 | M2 만으로 조차 ≈ 1.56 m, S2 더하면 2 m 이상 추정 | — | [미확인] 도출 |
| 서해 학암포(태안) | **대조 6.5 · 평균 4.6 · 소조 2.8 m**, 침출(seepage) 관측 해변 | 반일주 | △ Bae & Sherman 2024, "Microscale Morphologic Changes Caused by Groundwater Seepage on a Macrotidal Beach", *J. Coastal Res.* 41(1):16–26 (검색 요약; 원문 접근 실패) |
| 만리포 | 조차 ~4–7 m | 반일주 | △ 2011 현장 연구 (검색 요약) |
| 대천·보령 대조차 | 공식 값 못 찾음 (KHOA 조석표 필요) | — | 못 찾음 |

반일주/일주 성분비(form factor F = (K1+O1)/(M2+S2)): 어느 장소도 원문 값을 못 찾음. Honolulu 는 DHQ 가 MN 의 36 % 라 일조부등 큰 혼합형(✓ 수치에서 도출).

---

## 3. 물가 수평 이동 속도

식(평면 경사, 정현 조석 η = a cos ωt): 수직 속도 최대 aω, **물가 수평 속도 최대 u_max = aω / tanβ**, 반주기 평균 = R / (6.21 h · tanβ) (R = 조차). 교과서 기하 관계 [미확인 출처 불필요 — 정의상 성립].

도출 (반일주 ω 가정, Honolulu 는 혼합형이라 근사):

| 장소 (R) | 수직 최대 m/h | 수평 최대 m/h (tanβ 0.05 / 0.1) | 수평 평균 m/h (0.05 / 0.1) |
|---|---|---|---|
| Narrabeen 대조 1.3 m | 0.33 | **6.6 / 3.3** | **4.2 / 2.1** |
| Honolulu GT 0.58 m | 0.15 | 2.9 / 1.5 | 1.9 / 0.9 |
| 서귀포 M2 만 1.56 m | 0.39 | 7.9 / 3.9 | 5.0 / 2.5 |
| 학암포 대조 6.5 m | 1.64 | 33 / 16 | 21 / 10 |
| 학암포 소조 2.8 m | 0.71 | 14 / 7.1 | 9.0 / 4.5 |

**4.5 m/h 판정**: Narrabeen 대조 기준으로 tanβ ≈ 0.047 의 반주기 평균, 또는 tanβ ≈ 0.073 의 최대값과 같음. 즉 "대조 · 완경사(0.05)에서의 평균" 쯤이고, 소조·만조/간조 근처에서는 훨씬 느림(정조 ±30 분 동안 수직 변화 2 cm, 수평 0.4 m). Narrabeen 실제 전빈 경사는 출처 확인 못 함(Shand et al. 2011 은 경사 정의에 따라 runup 이 달라진다고만 확인) → [미확인].

---

## 4. Exit point / seepage face 분리

**조건식** (Dracos 1963 → Turner 1993 채택): 분리 후 exit point 의 종단 **수직** 속도
 v_EP = K sin²β / n_e.
조석 하강 속도 |dη/dt| 가 v_EP 보다 크면 지하수면이 물가를 못 따라가고 분리, 그 사이가 seepage face. ✓ Cartwright et al. 2006, "Swash-aquifer interaction in the vicinity of the water table exit point on a sandy beach", *JGR* 111:C09035 (식 6, 원문 확인). Turner 1993 ("Water table outcropping on macro-tidal beaches: a simulation model", *Marine Geology* 115:227–238): 분리 지점과 이후 seepage face 운동을 고립 물입자 동역학으로 모사(내부 압력 무시), 경사와 K 에 민감 — ✓ 초록. Turner 1995 (*ESPL* 20, "Modelling the time-varying extent of groundwater seepage on tidal beaches") — △ 제목·요약만.

**모델의 한계(중요)**:
- Torrey Pines 에서 Dracos/Turner 모델은 **K/n_e 를 비현실적으로 8 배 키워야** 관측 outcrop 과 맞음; Boussinesq 수치모델은 그대로 맞음. seepage face 폭은 inland 경계 수두에도 민감. ✓ Raubenheimer et al. 1999 원문.
- 파 주기(swash) 시간척도에서는 모세관 때문에 Dracos 이론이 exit point 움직임을 전혀 못 맞춤(유효 n 을 0.35 → 0.00019 로 줄여야 맞음, K = 3.74e-4 m/s, tanβ = 1/50, Belongil Beach). ✓ Cartwright et al. 2006.

**도출 (우리 파라미터, Narrabeen 대조 R = 1.3 m)**:

| tanβ | v_EP (m/h) | v_EP×8 (m/h) | 조석 최대 하강 0.33 m/h 대비 | 만조 후 분리 시각 | 간조 때 seepage face (Dracos, 수평) |
|---|---|---|---|---|---|
| 0.05 | 0.015 | 0.12 | 22 배 느림 | ~5 분 | ~24 m (×8 이면 ~12 m) |
| 0.10 | 0.059 | 0.48 | 5.5 배 느림 | ~22 분 | ~9 m (×8 이면 분리 안 됨) |

(seepage face = (R − v_EP·6 h)/tanβ 의 거친 상한.) → 우리 모래(K 5e-4)는 썰물 대부분 동안 분리되어 **간조 때 수 m–수십 m 의 젖은 띠**가 생기는 쪽이 문헌과 일치(Torrey Pines 관측 평균 10 m).

**seepage face 실측 폭**: Torrey Pines **평균 10 m** (관측-예측 차 0.3 ± 4.4 m, finite-amplitude 모델), 평면 경사 0.031 로 계산하면 ≤ 1 m — 즉 **실제 단면 굴곡(비평면)이 폭을 결정**. ✓ Raubenheimer et al. 1999. 다른 실측 폭 수치는 못 찾음.

---

## 5. 검증 자료 (공개 수치)

**A. Torrey Pines, California — Raubenheimer, Guza & Elgar 1999, "Tidal water table fluctuations in a sandy ocean beach", *WRR* 35(8):2313–2320** ✓ 원문
- 기간 1996-09-18 ~ 10-14 (27 일), 22 개 매설 압력계, 2 Hz.
- 모래 d50 ≈ 0.23 mm, 공극률 ≈ 37 %, K ≈ 0.07 cm/s (= **7e-4 m/s**, slug test); 모델 최적 n_e = **0.215**, D = **4.7 m**, 불투수층 z = −3.5 m.
- 조간대 평균 경사 0.03 (육지 쪽 0.05, 바다 쪽 0.02). 연안 파고 40–90 cm.
- 바다 조석 진폭 소조 ~50 cm ~ 대조 100 cm.
- 일주·반일주 지하수 변동은 평균 물가에서 **~98–100 m 육지 쪽에서 거의 0**; 대소조(14 일) 변동은 덜 감쇠, 위상 지연이 육지 쪽으로 증가.
- 평균 지하수위 > 평균 해수면(overheight) 전 구간, 육지 쪽으로 증가(일부는 내륙 수원). 내륙 경계 수두 2.55 m above MSL (250 m 지점).
- 비대칭은 유한진폭이 아니라 **큰 물가 수평 이동**이 원인. 모델 오차 < 3–4 cm.
- seepage face 평균 10 m (위 4 절).
- 도출: 선형 감쇠 길이 L = √(2KD/(n_e ω)) = **14.8 m** (M2). 98 m 는 ≈ 6.6 L → e^-6.6 ≈ 0.001, "거의 0" 과 정합.
- **원문 정독 (2026-12-09)**: 모델 경계 · 단면 · 파수 (Fig. 8) · 해석해 식 (1)(2) · 평면 경사 seepage face < 1 m 등은 [papers.md D-M5-7](papers.md).

**B. Barrenjoey, Sydney — Nielsen 1990, "Tidal dynamics of the water table in beaches", *WRR* 26(9):2127–2134** △ (원문 접근 실패, Chen et al. 2010 HESSD 7:9155–9171 인용)
- 1989-04 에 30 분 간격 25–26 h 측정. 우물 7–11 이 MSL 교점에서 6.6 · 9.1 · 11.6 · 14.1 · 16.6 m.
- 조석 진폭 0.516 m (+0.014 m), 경사 0.0997, "D = 0.51 m", K/n_e = 2076 m/day (Nielsen 적합값, Chen et al. 은 이보다 훨씬 작은 값을 추정). 이 D·K/n_e 는 인용 그대로이며 물리적으로 이상해 보임 → 검증 기준으로 쓰려면 원문 표 1 확인 필요.
- 우물 11 은 우물 7 보다 ~1 h 지연; 우물 7 의 만조 시 overheight 는 파(5–10 cm) 탓으로 해석. △ 검색 스니펫.
- 관측 진폭 감쇠율은 선형 이론의 2–3 배일 수 있고 위상 지연은 선형 이론과 더 가깝다(여러 연구 인용). △

**C. 조석 vs 지하수 모델 검증 형태 제안 (도출)**: 우리 모델에 Torrey Pines 파라미터(K 7e-4, n_e 0.215, D 4.7, 경사 0.02/0.05 꺾임, 진폭 0.5–1.0 m)를 넣고 (1) x = 46 m 대비 98 m 반일주 진폭비, (2) seepage face 폭 ~10 m ± 4 m, (3) 반일주 진폭이 100 m 에서 사라지는지 비교. 우리 기본값(K 5e-4, n_e 0.3)의 L 은 D = 1 / 2 / 5 m 에서 4.9 / 6.9 / 10.9 m.

---

## 6. 세션 길이(20–60 분) 체감

도출 (Narrabeen 대조, 1× 실시간):
- 중조(최대 변화) 근처: 20 / 30 / 60 분 동안 수직 **0.11 / 0.16 / 0.33 m**, 수평(tanβ 0.05) **2.2 / 3.3 / 6.6 m**.
- 만조·간조 정조 근처: 같은 시간에 수직 **0.009 / 0.021 / 0.081 m** → 수평 0.2 / 0.4 / 1.6 m. 파 처오름(수 m) 에 묻혀 안 보임.
- 지하수면: 감쇠 길이 5–11 m 라 물가에서 ~10 m 안쪽만 의미 있게 움직임. exit point 는 썰물 중 v_EP 0.015–0.06 m/h 로 내려가 1 시간에 1.5–6 cm → 체감 어려움; 반면 seepage face(젖은 띠) 의 **폭 증가**는 물가 후퇴 속도와 같아서 시간당 수 m 로 보임.
- 결론: 1× 에서는 세션이 중조 구간이면 "물가가 몇 m 움직였다" 정도로 체감, 정조 구간이면 거의 없음. 하와이(0.58 m)는 절반 이하. 서해(6.5 m)는 시간당 수십 m 로 확실히 체감.
- 게임/시각화에서 조석 체감·시간 압축을 다룬 연구는 **못 찾음** (교육용 조석 시뮬레이터가 24 h 주기를 슬라이더로 압축하는 예, 테마파크 게임 최대 5× 배속 예만 있음 — △ 검색 요약).

---

## 설계 함의
1. 조석은 바다 경계의 **기준 수위**(흡수/sponge 의 목표값)를 SeaLevel(t) 로 바꾸고 파는 그 위에 더한다(FUNWAVE `TIDAL_BC_GEN_ABS` 꼴). 램프는 파 경계에만. 1× 에서 dη/dt ≤ ~1e-4 m/s 라 수치적으로 쉬움.
2. "4.5 m/h" 는 Narrabeen **대조 · tanβ 0.05 의 평균**이다. 최대는 6.6 m/h, 정조 근처는 ~0 — 세션 시작 위상을 중조로 고르면 체감이 가장 크다.
3. 우리 K·n_e 와 경사에서는 만조 후 5–20 분 안에 분리되어 간조까지 seepage face 가 커지는 것이 정상 거동 — 지금 침출 구현이 이걸 내는지가 M5 첫 확인점.
4. Dracos/Turner 식은 관측보다 seepage face 를 크게 잡는다(×8 보정 필요) → 비교 기준은 Dupuit/Boussinesq 수치해와 Torrey Pines 관측(10 m, 100 m 감쇠)으로.
5. 검증 세트는 Raubenheimer 1999 Torrey Pines 파라미터가 우리 값과 가장 가깝고 원문 수치가 확보됨; Nielsen 1990 Barrenjoey 수치는 원문 표 재확인 전엔 쓰지 말 것.

---

### 출처
- XBeach manual: https://xbeach.readthedocs.io/en/latest/xbeach_manual.html
- FUNWAVE-TVD Tide Module: https://fengyanshi.github.io/build/html/tide_module.html
- SWASH user manual: https://swash.sourceforge.io/online_doc/swashuse/swashuse.html
- Celeris (Tavakkol & Lynett 2017): https://arxiv.org/pdf/1611.05984 ; ICCE: https://icce-ojs-tamu.tdl.org/icce/article/view/8178/6988
- Turner et al. 2016 Sci. Data: https://pmc.ncbi.nlm.nih.gov/articles/PMC4828941
- NOAA Honolulu datums: https://api.tidesandcurrents.noaa.gov/mdapi/prod/webapi/stations/1612340/datums.json
- 김·이 1986: https://koreascience.kr/article/JAKO198611920646685.page
- Bae & Sherman 2024 JCR: https://bioone.org/journals/journal-of-coastal-research/volume-41/issue-1/JCOASTRES-D-24-00024.1/
- Raubenheimer et al. 1999: https://www.whoi.edu/science/AOPE/dept/Publications/063.pdf
- Cartwright et al. 2006 JGR: https://uol.de/f/5/inst/icbm/ag/mbgc/Publikation/Cartwright_etal_Swash_JGR_2006.pdf
- Chen et al. 2010 HESSD: https://hess.copernicus.org/preprints/7/9155/2010/hessd-7-9155-2010.pdf
- Turner 1993 초록: https://scilit.com/publications/a46635e49168b4c68a4198ab00d8a511
- Jeng et al. 2003 MODSIM (Nielsen 해 수정): https://www.mssanz.org.au/MODSIM03/Volume_01/A04/16_Teo.pdf
