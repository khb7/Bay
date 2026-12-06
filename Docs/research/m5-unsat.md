# M5 문헌 조사 — 불포화 수분 이동과 마르는 쪽 강도

확인 수준: ✓ 원문·초록 직접 확인 / △ 2차 인용(학위논문·리뷰·검색 요약) / [미확인] 기억·추정.
도출 계산은 우리 값(Carsel & Parrish 1988 sand: α 14.5 /m, n 2.68, m = 1−1/n = 0.627, θr 0.045, θs 0.43, Ks 8.2e-5 m/s)으로 직접 했다. 스크립트: `scratchpad/calc/m5.py, ex.py, c1–c3.py` (1D Richards, Mualem–vG, 칸 1 cm·0.5 cm).

**주의 — vG Se = 0 은 마른 모래가 아니다.** θr = 0.045 → 포화도 S = θ/θs = 10.5 %. 물리적으로 "다 마른" 상태(S ≈ 0–2 %)는 vG Se 로는 표현 밖(Se < 0)이다. 아래 4절의 강도 자료는 대부분 S(포화도) 또는 질량 함수비 w 로 주어지므로 Se 와 섞지 말 것. 변환: S = (θr + Se·(θs−θr))/θs, w ≈ S·n/((1−n)·Gs) (n = 0.43, Gs 2.65 → w ≈ 0.28·S).

---

## 1. 중력 배수 시간 규모와 평형 프로파일

**평형(정수압) 프로파일** — 지하수면 위 높이 z 에서 흡입수두 h = z, Se(z) = [1+(αz)^n]^−m (van Genuchten 1980, Soil Sci. Soc. Am. J. 44:892 — 식 자체는 표준, [미확인] 원문 미열람). 도출 (우리 값):

| z (cm) | 2 | 5 | 6.9 (=1/α) | 10 | 15 | 20 | 30 | 40 | 50 | 100 |
|---|---|---|---|---|---|---|---|---|---|---|
| Se | 0.98 | 0.80 | 0.65 | 0.44 | 0.25 | 0.16 | 0.084 | 0.052 | 0.036 | 0.011 |
| S (포화도) | 0.98 | 0.82 | 0.68 | 0.50 | 0.33 | 0.25 | 0.18 | 0.15 | 0.14 | 0.12 |

구조물 평균 Se (바닥 = 지하수면): 높이 10 cm 0.77, 30 cm 0.39, 50 cm 0.25. 바닥이 지하수면보다 d 위에 있으면 z → z + d 로 밀면 된다.

**배수 시간 (도출, 1D Richards 수치해, 높이 30 cm, 처음 포화, 바닥 h = 0)**:

| t | 1 min | 5 min | 10 min | 30 min | 1 h | 3 h | 6 h | 24 h | 72 h | 평형 |
|---|---|---|---|---|---|---|---|---|---|---|
| 꼭대기 Se | 0.77 | 0.56 | 0.47 | 0.34 | 0.28 | 0.20 | 0.16 | 0.11 | 0.083 | 0.084 |
| 평균 Se | 0.95 | 0.84 | 0.76 | 0.61 | 0.53 | 0.43 | 0.40 | 0.35 | 0.34 | 0.34* |

\*수치 평균(칸 중심) 기준. 빠진 물의 절반이 ~30 min, 90 % 가 ~6 h, 꼬리는 수 일 (K(Se) 가 Se 0.1 에서 Ks 의 1e-4 로 떨어져서). 바닥을 단위 경사 자유 배수로 두면 계속 빠져 72 h 에 평균 0.11 (이건 지하수면이 깊은 경우의 상한 쪽 그림).

**시간 상수 근사식 (도출)**: 초기 중력 배수 τ ≈ H·Δθ/Ks = 0.3 m × 0.385 × (1−0.34) / 8.2e-5 ≈ 15 min. 확산 꼴 τ ≈ H²/D̄ 는 D 가 Se 에 따라 5자리 변해서(아래 표) 쓸모없음 — 수치로 맞추는 게 낫다. 위 ~30 min(절반)과 같은 차수.

## 2. 모세관 상승

**도출 (1D Richards, 처음 Se 0.026 = h −0.6 m, 바닥 지하수면, 배수 곡선 vG 사용)**:

| t | 0.5 min | 1 min | 5 min | 10 min | 30 min | 1 h | 3 h | 24 h |
|---|---|---|---|---|---|---|---|---|
| Se > 0.5 높이 | 1.8 cm | 2.8 | 4.8 | 5.8 | 7.2 | 8.2 | 8.8 | 8.8 (평형 8.9) |
| Se > 0.2 높이 | 2.2 cm | 3.2 | 5.8 | 7.2 | 9.8 | 11.2 | 13.8 | 16.8 (평형 17.4) |

→ "젖은 띠"(Se > 0.5, capillary fringe 근사)는 **~9 cm, 수 분–1 h** 에 거의 다 올라옴. 그 위 엷은 습윤(Se 0.1–0.2)은 하루 이상 걸림.

- **Terzaghi/Lucas–Washburn 꼴**: n_e·dh/dt = K·(h_c − h)/h → t = (n_e h_c/K)[ln(h_c/(h_c−h)) − h/h_c]. h_c 15 cm, K = Ks 이면 τ = 0.385·0.15/8.2e-5 ≈ 12 min, 0.9 h_c 까지 ~16 min. Lu & Likos (2004) "Rate of capillary rise in soil", J. Geotech. Geoenviron. Eng. 130(6):646–650 은 Ks 대신 불포화 K(Gardner 꼴)를 넣은 닫힌 해를 제시하고 Terzaghi 해와 실험을 비교 — ✓ 초록/서지, 식 세부는 △. Ks 를 쓰면 상승 속도를 과대평가한다는 것이 이 논문의 요지(△).
- **실측 높이 참고**: 0.3–0.6 mm 균일 모래 칼럼 평균 14.85 cm, 0.35–0.7 mm 13.5 cm (Western Michigan Univ. 석사논문, scholarworks.wmich.edu/masters_theses/688) — △ 검색 요약만 확인. Lane & Washburn (1946, HRB Proc. 26) 은 모래 포함 8개 시료 상승 높이·속도 실험 — 서지 ✓, 숫자 [미확인]. 어떤 칼럼 시험은 평형까지 ~200 h 걸렸다고 보고 (Hird & Bolton 2017, Eng. Geol.) — △.
- **이력(hysteresis)**: 위 계산은 배수 곡선. 흡수 곡선의 α 는 보통 배수의 ~2배라 실제 상승 높이는 대략 절반일 수 있음 — [미확인] (Kool & Parker 1987 류의 경험칙, 원문 미확인).

## 3. 입자/격자에서의 단순화

**토양물리 꼴 (도출, Mualem–vG)**: K(Se) = Ks·Se^0.5·[1−(1−Se^{1/m})^m]², D(Se) = K/(dθ/dh).

| Se | 0.02 | 0.05 | 0.1 | 0.2 | 0.3 | 0.5 | 0.7 | 0.9 | 0.98 |
|---|---|---|---|---|---|---|---|---|---|
| h (cm) | 71 | 41 | 27 | 17 | 13 | 9.0 | 6.2 | 3.7 | ~2 |
| K (m/s) | 1.7e-11 | 5.1e-10 | 6.6e-9 | 8.7e-8 | 4.0e-7 | 2.9e-6 | 1.1e-5 | 3.7e-5 | 6.4e-5 |
| D (m²/s) | 9.5e-10 | 6.5e-9 | 2.8e-8 | 1.3e-7 | 3.2e-7 | 1.2e-6 | 3.6e-6 | 1.5e-5 | 6.1e-5 |

입자 그래프 이산화 (도출 — 이 꼴의 그래픽스 출처는 못 찾음): 이웃 i→j 부피 유량 Q_ij = A_ij·K_ij·[(z_i − h_i) − (z_j − h_j)]/d_ij (h = 흡입수두 >0, z = 높이, K_ij = 산술평균 — 흡수 전선에서 조화평균은 막힘, 실제로 내 첫 수치해에서 일어남). 명시적 안정: Δt < d²/(2·D_max·이웃수). d = 1 cm, D_max 6e-5(Se ≤ 0.98 로 자름) → Δt < ~0.1 s / 이웃수 → 60 Hz 에서 서브스텝 2–6 또는 Se 상한 클램프. Se → 1 에서 D → ∞ 이므로 상한 클램프 필수. 명시적 해법은 마른 칸으로의 흡수 전선에서 진동했음(내 c2 시도) — 암시적 또는 상류(upwind) K 필요.

**그래픽스 논문**
- Rungjiratananon, Szego, Kanamori, Nishita (2008) "Real-time Animation of Sand-Water Interaction", Computer Graphics Forum 27(7):1887–1893 (PG 2008) — ✓ 원문. 입자마다 wetness w ∈ [0, w_max], dry/wet/overwet 3단계. 확산 방정식 아님: 문턱 초과분 Δw = w_i − w_threshold 만 이웃에 균등 분배, 속도 계수 k_p: w_j += k_p·Δw_i/N_i·Δt (식 14). 액체다리 힘 F = k_bridge·max(0, w_f − (w_i+w_j)/2)·(v_j−v_i), 떨어질 때만 (식 13) — 젖을수록 약해지는 단조 감소. 반지름 r = R − k_r·w 로 젖은 면 꺼짐. **중력 배수·모세관 재분배·건조 없음**, 결론에서 "drying of wet particles" 는 미구현이라고 명시.
- Lenaerts & Dutré (2009) "Mixing Fluids and Granular Materials", Computer Graphics Forum 28(2):213–218 (EG 2009) — 서지 ✓. 입자 하나가 알갱이가 아니라 모래 덩어리 부피인 통합 SPH, 이전 다공성 매체 연구(Lenaerts et al. 2008, Darcy 플럭스)를 확장해 wetness 를 입자 사이로 옮김 — △ (인용 논문 요약). PDF 를 가져왔으나 본문 추출 실패, **식·계수는 미확인**.

## 4. 수분 vs 강도 (마르는 쪽)

**흡입 응력 (suction stress)** — Lu & Likos (2006) "Suction stress characteristic curve for unsaturated soil", J. Geotech. Geoenviron. Eng. 132(2):131–142 (서지 ✓); 닫힌 꼴 σs = −Se·(ua−uw), vG 대입 시 σs = −(Se/α)·(Se^{n/(1−n)} − 1)^{1/n} — △ (Lu, Godt & Wu 2010, WRR doi:10.1029/2009WR008646 의 식, Jindal 2016 학위논문 식 2-27~2-30 에서 확인). 도출 (우리 vG):

| Se | 0.005 | 0.01 | 0.02 | 0.05 | 0.1 | 0.2 | 0.3 | 0.5 | 0.57 | 0.7 | 0.9 | 0.95 | 0.99 |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| ψ (kPa) | 15.9 | 10.5 | 6.9 | 4.0 | 2.6 | 1.7 | 1.3 | 0.88 | — | 0.61 | 0.36 | 0.27 | 0.15 |
| σs (kPa) | 0.08 | 0.11 | 0.14 | 0.20 | 0.26 | 0.34 | 0.39 | 0.44 | **0.443 (최대)** | 0.43 | 0.32 | 0.26 | 0.14 |

반값 이상 구간 Se 0.064 – 0.967. 낮은 Se 쪽은 σs ∝ Se^{(n−2)/(n−1)} = Se^0.40 로 **완만히** 0 으로 감 — 이 모델 자체에는 "갑자기"가 없다.

**인장 강도 실측**
- Lu, Wu & Tan (2007) "Tensile strength characteristics of unsaturated sands", J. Geotech. Geoenviron. Eng. 133(2):144–154 — ✓ 초록: 최대 인장강도 silty sand 1.448 kPa, fine 1.416 kPa, medium 0.890 kPa. 곡선은 S = 0 과 ~100 % 에서 0, 펜듈러와 모세관 영역에 두 봉우리; 모세관 영역 봉우리는 공기 진입압과 상관. △ (Jindal 2016 요약): d_mean 0.105/0.167/0.451 mm; silty 는 S 20 % 까지 가파르게 오른 뒤 감소, fine 은 S 20 %·90 % 두 봉우리, medium 은 모세관 포화까지 거의 선형 증가.
- Lu, Kim, Sture & Likos (2009) "Tensile strength of unsaturated sand", J. Eng. Mech. 135(12) — ✓ 초록: 세 영역(펜듈러·퓨니큘러·모세관)을 묶는 닫힌 식, 흡입응력 기반. △: 맞추려면 내부마찰각 50–70° 가 필요했음 (낮은 구속압).
- Jindal (2016, York Univ. 석사, "Effect of pore-water surface tension on tensile strength of unsaturated sand") — ✓ 원문: 실리카 모래 D60 0.40 mm·D30 0.28 mm(우리 d50 과 가까움). 인장강도는 **S 5–25 % 에서 급증**, 25 % 이상 완만, ~50 % 에서 평탄. S 45 % 에서 ~1.0 kPa(ρd 1.61 g/cm³)·1.2 kPa(1.65) — 밀도에 민감.
- Kim (2001, Ottawa F-75, w 0.3–18 %) — △: w ~15 % 이후 감소.
- Richefeu, El Youssoufi & Radjaï (2006) "Shear strength properties of wet granular materials", Phys. Rev. E 73, 051304 (저널 [미확인], arXiv cond-mat/0604368 ✓): 각진 모래 0.1–0.4 mm, 응집력이 **w ≈ 0.03 (S ≈ 11 %)** 에서 ~0.6 kPa 로 포화, 그 아래로 비선형 증가. 단분산 유리구슬 1 mm 는 w < 0.01 에서 이미 ~0.15 kPa 로 뛰어 거의 일정.

**유리구슬 (고원 근거)**
- Scheel et al. (2008) "Morphological clues to wet granular pile stability", Nature Materials 7:189–193 — ✓ 초록·ESRF 하이라이트: 0.8 mm 구슬, 응집 강도가 "조사한 전 범위"에서 수분에 거의 무관; W < 0.02 에서는 액체다리만. Scheel et al. (2008) J. Phys. Condens. Matter (같은 그룹) — ✓ 초록: 공극의 절반 이상이 찰 때만 약해짐.
- Pakpour, Habibi, Møller & Bonn (2012) "How to construct the perfect sandcastle", Sci. Rep. 2:549 — ✓ 초록: 최적 강도 액체 부피분율 ~1 %. △ (본문 인용 스니펫): 표면 거칠기 때문에 **~0.2 % 아래로는 다리가 생기지 않음**; 반지름 20 cm 원기둥 한계 높이 ~2.5 m (탄성 좌굴 기준).
- Halsey & Levine (1998) "How sandcastles fall", PRL 80:3141 — ✓ (arXiv): 접촉당 액체 부피 V 에 따른 세 영역 — 돌기(asperity) V < V1 = l_R·d²: f ∝ V^{(2−χ)/(2+χ)} (χ=1 이면 V^{1/3}); 거칠기 V1<V<V2 = l_R²R: f ≈ ΓV/l_R² (선형); 구형 V > V2: f = 2πΓR (일정). **낮은 수분에서 꺾이는 지점은 거칠기 길이 l_R 이 정한다.**

**정리 (0.3 mm 실제 모래)**: 강도는 고원(약 0.6–1.4 kPa 인장/응집)이 S ~10–25 % 이상에서 유지, S ~5 % 아래로 급히 떨어지고, 부피분율 ~0.2 %(S ≈ 0.5 %) 아래에선 0. 유리구슬의 "W 1 % 부터 평탄"은 모래에선 S 쪽으로 더 늦게(~10–25 %) 온다. vG Se 로 환산하면 S 10.5 % = Se 0 이므로 **모래의 꺾임 대부분이 vG Se < 0 구간**에 있다. "아주 낮은 Se (< 0.05)" 의 숫자 자료는 직접 찾지 못했다 — 위 S 기준 자료가 가장 가까운 것.

## 5. 도출 — 젖은 기둥(지름 20 cm, 높이 30 cm)이 말라 무너지는 시간

1. **배수만**: 바닥이 지하수면이면 평형 꼭대기 Se 0.084 (S 18 %), 평균 0.34. σs 는 꼭대기 0.24 kPa, 중간 이상 0.35–0.44 kPa — 반값(Se 0.064) 위에 머묾. 포화(σs 0.14 kPa @0.99)보다 오히려 **강해진다**. Jindal 실측으로 봐도 S 18 % 는 고원 진입부. → **배수만으로는 안 무너짐** (판정). 단 바닥이 지하수면에서 30 cm 이상 떨어지면 꼭대기 Se 0.036 (S 14 %) 까지 내려가 σs 반값 아래 — 그래도 실측 모래 강도(S 10–25 % 에서 상승 중)로는 약화이지 붕괴 문턱은 아님.
2. **하중 여유 (도출, 거침)**: 바닥 연직응력 ρgH ≈ 1900·9.81·0.3 ≈ 5.6 kPa. 일축 압축강도 q_u = 2c·tan(45°+φ/2), c ≈ σt·tanφ (φ 35°) → σt 1 kPa 면 q_u ≈ 2.7 kPa, 버티는 높이 ~15 cm. 실제 30 cm 기둥이 서는 건 다짐·높은 겉보기 φ(Lu 2009: 50–70°) 덕 — 숫자로는 **여유가 크지 않다** = 강도가 2배쯤만 떨어져도 무너질 수 있는 구조. "버티다 갑자기"는 강도 곡선이 아니라 이 문턱(강도 < 응력)에서 나온다.
3. **증발**: 증발 1단계 = 잠재 증발량, 온대·아열대 1–6 mm/day 흔함; 1단계 누적량 모래 실험실 20 mm, 현장 6 mm (Ritchie 1972 등) — △ (리뷰 검색 요약, 원 리뷰 서지 미확인). 기둥 물(Se 0.34 평균, θr 위): 0.385·0.34·9.42 L ≈ 1.27 L, 노출면 0.22 m²(윗면 + 옆면) → 물 깊이 환산 5.8 mm. **5 mm/day 면 ~1.2 일, 15 mm/day(강한 햇빛·바람, [미확인] 값) 여도 ~9 h** 에 θr 까지. θr 이하(S 10.5 % → 0)는 2단계(증기 확산)로 더 느림 [미확인 정량]. Lehmann, Assouline & Or (2008) PRE 77:056309 — ✓ 초록: 1단계 지속시간을 특성 길이로 예측, 모래 0.1–0.5·0.3–0.9 mm 실험; 수치는 [미확인].
4. **세션 60 min 안**: 5 mm/day × 1 h = 0.21 mm 증발. 꼭대기 K(Se 0.08) ≈ 4e-9 m/s(= 0.35 mm/day) 라 안에서 보충 못 함 → 표면 ~3 mm 껍질만 마름(내 1D 계산에서도 꼭대기 칸이 1 h 안에 마르고 아래는 거의 그대로). 1 cm 입자로는 바깥 입자 W 가 30 % 남짓 줄어드는 정도. **1× 실시간·60 min 으로는 증발 붕괴가 물리적으로 일어나지 않는다** — 기둥 전체 강도 상실은 수 시간–하루 이상.

## 설계 함의
1. 배수(τ ~15–30 min, 평형까지 수 시간)와 모세관 상승(~9 cm 띠를 수 분–1 h)은 세션 시간 안에 보이는 현상 → 그대로(1×) 넣을 가치 있음; 평형 Se(z) = vG(z + 지하수면 거리) 로 초기화·검증 가능.
2. 증발 붕괴는 1× 에선 하루 규모 → 게임에서 보이려면 증발만 수십–수백 배 가속하는 별도 배율(r.* cvar)로 분리하고, 표면 입자부터 말리는 껍질 모델(안쪽 보충 거의 0)로.
3. 강도 곡선 W 축은 vG Se 가 아니라 포화도 S(또는 θ)로: 모래의 꺾임(S ~5 % 아래, 0.2 % 부피분율에서 0)이 vG Se < 0 구간이다. 지금 "낮은 W 에서 빠르게 오름" 곡선의 꺾임 위치를 S 0.02–0.1 쪽으로.
4. "갑자기"는 강도 곡선을 가파르게 만들 게 아니라 기둥이 원래 문턱 근처(30 cm 에서 여유 ~2배)라는 데서 나오게 — 점착 크기 튜닝을 이 하중 여유 기준으로.
5. 입자 그래프 확산은 Q = K_ij·Δ(z − h)/d, K 산술평균, Se ≤ 0.98 클램프, 서브스텝/암시적; Rungjiratananon 식(문턱 초과분 분배)은 중력·건조가 없어 M5 목적엔 부족.

## 출처 (확인한 페이지)
- [Lu, Wu & Tan 2007 초록 미러](https://manuscript.isc.ac/Inventory/10/60496.htm), [ASCE](https://ascelibrary.com/doi/10.1061/%28ASCE%291090-0241%282007%29133%3A2%28144%29)
- [Lu et al. 2009 J. Eng. Mech.](https://ascelibrary.com/doi/10.1061/%28ASCE%29EM.1943-7889.0000054)
- [Jindal 2016 York 석사논문](https://yorkspace.library.yorku.ca/xmlui/handle/10315/32234)
- [Rungjiratananon et al. 2008 PDF](https://kanamori.cs.tsukuba.ac.jp/publications/pg08/sand-pg08-fin.pdf)
- [Lenaerts & Dutré 2009](https://diglib.eg.org/handle/10.2312/CGF.v28i2pp213-218)
- [Richefeu et al. 2006 arXiv](https://ar5iv.labs.arxiv.org/html/cond-mat/0604368)
- [Halsey & Levine 1998 arXiv](https://ar5iv.labs.arxiv.org/html/cond-mat/9801204)
- [Scheel 2008 Nat. Mater. 포털](https://researchportalplus.anu.edu.au/en/publications/morphological-clues-to-wet-granular-pilestability/), [ESRF 하이라이트](https://esrf.fr/UsersAndScience/Publications/Highlights/2008/materials/materials5), [JPCM 초록](https://researchportalplus.anu.edu.au/en/publications/liquid-distribution-and-cohesion-in-wet-granular-assemblies-beyon/)
- [Pakpour 2012 Sci. Rep.](https://www.nature.com/articles/srep00549)
- [Lu & Likos 2004 capillary rise](https://ascelibrary.com/doi/10.1061/(ASCE)1090-0241(2004)130:6(646))
- [Lehmann, Assouline & Or 2008](https://link.aps.org/doi/10.1103/PhysRevE.77.056309)
- [Lu, Godt & Wu 2010](https://zendy.io/title/10.1029/2009wr008646)
