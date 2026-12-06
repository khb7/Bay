# M5 증발 — 문헌 조사와 수치 정리

확인 수준: ✓ 원문/초록(검색으로 받은 초록 문장)에서 직접 확인 · △ 2차 인용(다른 논문·리뷰가 인용) · [미확인] 기억/추정.
주의: 이번 조사에서 Wiley/APS/PMC/CORE 원문 PDF 는 모두 403 또는 봇 차단으로 열리지 않았다. ✓ 는 전부 **초록 수준**이다. 표·그림 속 숫자(1단계 증발률 mm/day, 지속 시간)는 못 읽었다.

---

## 1. 잠재 증발량 (한낮 피크, mm/h)

| 항목 | 값 | 출처 · 수준 |
|---|---|---|
| 순복사 → 증발 환산 | 0.408 mm per MJ m⁻² (λ ≈ 2.45 MJ/kg) | Allen et al. 1998, FAO-56 *Crop evapotranspiration*, ch.3 ✓ |
| W m⁻² → MJ m⁻² h⁻¹ | × 0.0036 | UC Davis hourly PM 문서 (Snyder) ✓ |
| 시간 단위 PM | 상수 900 → 900/24, Rn·G 를 MJ m⁻² h⁻¹ 로 | UF/IFAS AE459 ✓ |
| 맑은 여름 한낮 일사(수평) | ~850–1000 W m⁻² | [미확인] 일반 기상값 |
| 젖은 모래 albedo | ~0.1–0.25 (마른 모래 0.3–0.4) | [미확인] |

**도출 1 (에너지 한계)**: Rs 900 W m⁻², albedo 0.15, 순장파 −100 W m⁻² → Rn ≈ 665 W m⁻². 젖은 모래 G ≈ Rn 의 10–20 % → Rn−G ≈ 550–600 W m⁻² → (Rn−G)/λ = **0.81–0.88 mm/h**.
**도출 2 (Penman 1948, 25 °C)**: Δ/(Δ+γ) ≈ 0.74, γ/(Δ+γ) ≈ 0.26. 복사항 0.74 × 0.85 ≈ 0.63 mm/h. 공기역학항 Ea = 0.26(1+0.54u₂)(es−ea) [mm/day, hPa]: u₂ = 3 m/s, VPD 15 hPa(해변 RH 높음) → 10 mm/day → ×0.26 → 0.11 mm/h(한낮 VPD 는 이보다 커서 0.1–0.25).
→ **양지 잠재증발 피크 ≈ 0.6–1.0 mm/h**, 대표값 **0.8 mm/h**. 해변은 습한 해풍 때문에 공기역학항 비중이 작다(약 15–25 %) — **에너지 한계 지배**.

**"2–5 mm/day" 와의 관계**: 일평균값을 24 h 로 나누면 0.1–0.2 mm/h. 일사가 낮에만 있어서 한낮 피크는 일평균의 3–5배. 메모의 "60 s 에 무시할 크기"는 수치상 맞다: 0.8 mm/h × 60 s = **0.013 mm** 의 물.

## 2. 1단계 → 2단계

| 항목 | 값 | 출처 · 수준 |
|---|---|---|
| 1단계 정의 | 액체 막(film)이 표면까지 이어져 증발이 대기 수요로만 제한. 2단계는 기상 확산 지배 | Lehmann, Assouline & Or 2008, *Characteristic lengths affecting evaporative drying of porous media*, PRE 77:056309 ✓ |
| L_C 정의 | L_C = 중력 길이 L_G 와 점성 소산 길이 L_V 의 조합; 모래는 L_V 무시 가능 → L_C ≈ L_G | 같은 논문 ✓(초록) |
| L_G 값 | **coarse 0.3–0.9 mm: 90 mm, fine 0.1–0.5 mm: 140 mm** | 같은 논문 ✓ |
| d50 0.3 mm 모래 | 위 두 모래 사이 → **L_C ≈ 9–14 cm** | 도출 (보간) |
| 친수 모래 1→2 단계 전이 깊이 | 130 mm | Shokri, Lehmann & Or 2009, *Characteristics of evaporation from partially wettable porous media*, WRR 45:W02415 △(리뷰 인용 문장) |
| 굵은 모래 건조 전선 | 80 mm 이상 | Shokri et al. 2008, *Drying front and water content dynamics … neutron radiography*, WRR 44:W06418 △ |
| 중성자 촬영 결과 | 외부 증발 수요는 깊이 2 mm 아래의 건조 전선 형상·수분 분포에 영향 없음 | Shokri et al. 2008 ✓(초록) |
| 2단계 시작 직후 증발률 | **0.5–2.5 mm/day** (좁은 범위) | Shokri & Or 2011, *What determines drying rates at the onset of diffusion controlled stage-2 evaporation*, WRR 47:W09513 ✓ |
| 2단계 누적량 | 누적 증발 ∝ √t (desorptivity) | Gardner 1959; Gardner & Hillel 1962 △(Salvucci 계열 인용) |
| 1단계 증발률 / 잠재증발 | 1단계는 "대기 수요로만 제한" → 잠재의 대략 100 %. 다만 항상 일정하진 않고 표면 경계층 두께에 따라 감소 | Or et al. 2013 *Advances in soil evaporation physics—A review*, VZJ 12(4) △ / Shahraeeni et al. 2012 △ |
| 1단계 실험 증발률(mm/day) | **못 찾음** (표 접근 불가) | — |

요점: 모래는 L_C 가 10 cm 대라서 **포화에 가까운 모래 덩어리는 표면이 젖은 채 내부 물을 끌어올려 증발시킨다**. 표면 1 cm 층이 "먼저" 마르지 않는다. 2단계로 넘어가면 증발률이 하루 0.5–2.5 mm(≈ 0.02–0.1 mm/h)로 떨어진다 — 잠재(피크 0.8 mm/h)의 약 3–10 %.

## 3. 도출 — 마르는 시간

공통: φ = 0.38, 물 밀도 1000 kg/m³, 양지 E₀ = 0.8 mm/h.

**(a) 포화 모래 1 cm 층, 아래에서 보급 없음(에너지 한계 상한)**
물 = 0.38 × 10 mm = 3.8 mm. W 1 → 0.1: 3.4 mm ÷ 0.8 = **4.3 h**. 이게 *최소* 시간. 실제로는 1단계에서 아래(L_C 까지)에서 물이 올라와 더 오래 걸린다.

**(b) 성 벽 (펜듈러 상태, W ≈ 0.1–0.3) — 처음부터 2단계로 보는 경우**
펜듈러 영역은 액체 연결이 약해 1단계 모세관 보급이 거의 없다고 가정 [미확인 가정]. 건조 전선 깊이 δ 는 확산 한계:
δ² = 2·D_eff·Δρ_v·t / (θ_w·ρ_w), D_eff = D₀·φ^{4/3} (Millington–Quirk, 공기로 찬 층) ≈ 2.5e-5 × 0.275 ≈ 6.9e-6 m²/s.
Δρ_v: 그늘 ~25 °C 면 ≈ 0.015 kg/m³, 양지 표면 가열(~40 °C) 이면 ≈ 0.035 kg/m³ [미확인 온도].

| 초기 W | θ_w | δ = 2 mm | δ = 1 cm | δ = 2 cm |
|---|---|---|---|---|
| 0.3, 그늘 | 0.114 | 37 min | 15 h | 61 h |
| 0.1, 그늘 | 0.038 | 12 min | 5 h | 20 h |
| 0.3, 양지 | 0.114 | 16 min | 6.5 h | 26 h |
| 0.1, 양지 | 0.038 | **5 min** | **2.2 h** | 9 h |

(경계층 저항·증발 상한 0.8 mm/h 를 무시. 처음 몇 mm 는 실제로 에너지 한계가 상한이라 위 값보다 약간 느림: 2 mm 층 W 0.3 = 0.23 mm 물 ÷ 0.8 = 17 min.)

**(c) 지름 30 cm 기둥 전체 (1단계로 버틴다고 보면)**
단위 높이당 체적 0.0707 m², 둘레 0.94 m. W 0.3 → 물 8.1 kg/m. 둘레 평균 0.4–0.5 mm/h(양지 반·그늘 반) → 0.4–0.47 kg/h·m → W 0.3→0.1 에 **약 12 h**.

**판정**
- "표면 건조 15–30 분": **표면 1–2 mm 피부층**이면 문헌 물리와 맞다(양지 5–20 min). **1 cm 층이면 틀리다**(최소 2–4 h, 보통 그 이상).
- "구조적 약화 1–3 h": 30 cm 벽 표층 1–2 cm 가 W 0.1 아래로 가는 데 양지 2–9 h, 그늘 5–20 h+. 1–3 h 는 양지·건조한 바람·낮은 초기 W 에서만 겨우 하한.
- 덧붙여 Pakpour et al. 2012 의 최적 액체 체적분율 ~1 %(포화도로 ≈ 0.025)를 보면 강도는 W 가 아주 낮아질 때까지 크게 안 떨어질 수 있다 → 실제 붕괴는 더 늦을 수 있음.

## 4. 방향성 (경사면·그림자·바람)

**경사면 직달 일사 (도출)**: 태양 고도 h, 벽 법선과 태양 방위 차 Δa. 수평면 ∝ sin h, 수직벽 ∝ cos h · cos Δa.
- 한낮 h = 60°: 수평 0.87, 태양 쪽 수직벽 0.50 (수평의 57 %), 측면(Δa 90°) 0, 반대쪽 0.
- 아침/저녁 h = 30°: 수평 0.50, 태양 쪽 수직벽 0.87 (수평보다 1.7배).
- 수직벽은 하늘 확산광의 절반 + 모래 반사광(지면 albedo 0.3 이면 수평 일사의 ~15 %) 을 받음 [미확인 계수].

**그늘 속 증발 (도출, Penman)**: 그늘 Rn ≈ 확산 100 W m⁻² 안팎 − 장파 손실 → 복사항 0.05–0.1 mm/h, 공기역학항 0.1–0.2 mm/h → **0.15–0.3 mm/h ≈ 양지의 20–35 %**.
- 현장 비교: 반건조 소나무숲 토양 증발 양지 0.11 mm/h vs 그늘 0.06 mm/h (그늘 ≈ 55 %), 복사는 양지가 최대 92 % 큼 — Yatir 숲 연구 △(검색 요약, 저자·연도 원문 미확인). 이건 이미 마른(2단계) 토양이라 복사 영향이 희석된 값. 젖은 모래(1단계, 에너지 한계)면 그늘 비율이 더 낮아야 맞다.
- 열린 물통: 그늘 7.1 vs 양지 11.1 mm/day (−36 %) — *The impacts of shade on evaporation rates…in stock watering troughs*, Aust. J. Agric. Res. 1993 △.

**바람·경계층**
- Shahraeeni, Lehmann & Or 2012, *Coupling of evaporative fluxes from drying porous surfaces with air boundary layer: Characteristics of evaporation from discrete pores*, WRR 48(9) ✓(초록): 낮은 대기 수요에서는 표면이 말라도 증발이 거의 일정(고립된 젖은 공극이 3D 증기장으로 면적 손실을 보상), **풍속이 크면 내부 모세관 제한 없이도 표면이 마르면서 증발이 계속 감소**.
- Haghighi et al. 2013, *Evaporation rates across a convective air boundary layer are dominated by diffusion*, WRR ✓(초록): 부분적으로 젖은 표면의 증발은 경계층 확산 지배, 표면 수분 의존 저항식 제시.
- 함의: 바람 센 날엔 표면 피부층이 빨리 마르고 증발률이 일찍 꺾인다. 해변은 공기역학항 비중이 작아 **양지/그늘 차이가 바람 차이보다 크다**.

## 5. 해변 현장 측정

| 항목 | 값 | 출처 · 수준 |
|---|---|---|
| 썰물 중 표면 수분 감소 | **약 2.5–4 %/h (부피 %)**, 한 썰물 동안 누적 16 %; 결국 마른 뒤해변 수준 도달 | Smit & Ruessink, EGU2017-8791 초록 ✓; 같은 수치 *Hydrology* 6(1):8, 2019 (Egmond, 1×1 m · 15 min 레이저) ✓ — 저자 목록 직접 확인 못 함 |
| 그 원인 | 지하수위 깊이를 따라감 (Van Genuchten 곡선, 이력 없음) — 증발 아님 | 같은 *Hydrology* 2019 ✓ |
| 만조선 위 | 지하수위 > 0.5 m → 표면 수분 무관, 비 없으면 마름 (w < 5–8 %) | Brakenhoff, Smit, Donker & Ruessink 2019, *Tide-induced variability in beach surface moisture*, ESPL 44(1):317–330 ✓ |
| 증발이 눈에 띄는 지하수 깊이 | 90–100 cm 이상 | Schmutz & Namikas 2018, *Measurement and modeling of the spatiotemporal dynamics of beach surface moisture content*, Aeolian Res. 34:35–48 ✓ |
| 증발 거동 | 처음엔 표면층이 잠재증발에 가깝게 증발 → 이후 일정해지고 아래층이 주 공급원 | Schmutz 2014 LSU 학위논문 △ |
| 미세립 해변 | 중간·건조 구역 수분은 주로 지하수위(조석), 증발은 부차 | Namikas et al. 2010, Geomorphology (Padre Island) ✓ |
| 영상 측정 | 모래 밝기로 표면 수분, < 2 % 변화·< 10 % 건조 구간 구분 약함 | Darke, Davidson-Arnott & Ollerhead 2009, J. Coastal Res. ✓/△ |

**증발만의 시간 상수는 못 찾았다.** 현장 표면 수분 변화는 대부분 지하수위가 지배하고, 증발 단독 효과는 분리돼 있지 않다.

## 6. 실제 모래성

- Pakpour, Habibi, Møller & Bonn 2012, *How to construct the perfect sandcastle*, Sci. Rep. 2:549 ✓(초록): 최적 강도 액체 체적분율 **~1 %**, 과잉 물은 불안정, 최대 기둥 높이 ∝ 바닥 반지름^(2/3), 다짐이 강도를 키움. **건조/증발 시간은 다루지 않음**(검색 범위 내).
- 모래 조각가: "윗층이 마르지 않게 분무", "거의 계속 분무가 필요", 완성 후 물:접착제 80:20 분무로 표면 크러스트 — 신문/잡지 인터뷰 △. **분무 주기·지속 시간 숫자는 못 찾음.**
- 펜듈러 영역 강도가 수분량에 둔감하다는 결과(Scheel et al. 2008, Nature Materials) [미확인 — 이번에 확인 안 함].

---

## 설계 함의

1. 1× 실시간·1 cm 입자 전체 W 로는 세션(20–60 min) 안에 건조가 안 보인다: 양지 에너지 한계로도 포화 입자 W 는 시간당 ~0.2 떨어지는 게 상한이고 1단계 보급까지 넣으면 더 느리다.
2. 문헌과 맞는 "15–30 분" 은 **표면 1–2 mm 피부층**뿐 → 입자에 bulk W 와 별도로 표면 W_s(색·마찰 표시용)를 두고, W_s 는 E₀/(φ·1–2 mm) 로 빠르게, bulk W 는 √t 확산 전선으로 느리게.
3. 키울 여지: 피크 E₀ 0.8→1.0 mm/h(문헌 상한), 양지 표면 가열로 Δρ_v ×2–2.5, 초기 W 를 펜듈러(0.1)로 시작 — 이 셋을 다 쓰면 벽 표층 1 cm 건조 ~2 h. 그 이상(1 h 안 구조 약화)은 문헌 밖이므로 "시간 배속" 파라미터로 명시해야 한다.
4. 방향성은 문헌이 강하게 지지한다: 양지/그늘 증발비 ~3–5배(에너지 한계), 수직벽은 cos h·cos Δa(한낮엔 수평의 ~0.5, 아침·저녁엔 수평보다 큼). 바람은 2차 효과.
5. 구조 약화는 W 가 ~0.03 근처까지 내려가야 크게 일어날 수 있으므로(Pakpour 최적 1 %), 점착 곡선 W(c) 를 낮은 W 에서 꺾이게 두면 "겉은 하얗게 마르고 성은 버틴다"가 문헌과 일치한다.

## 출처 URL
- Lehmann et al. 2008: https://link.aps.org/doi/10.1103/PhysRevE.77.056309 · https://pubmed.ncbi.nlm.nih.gov/18643163
- Shokri et al. 2008: https://infoscience.epfl.ch/handle/20.500.14299/61236
- Shokri et al. 2009: https://agupubs.onlinelibrary.wiley.com/doi/full/10.1029/2008WR007185
- Shokri & Or 2011: https://zendy.io/title/10.1029/2010wr010284
- Or et al. 2013: https://acsess.onlinelibrary.wiley.com/doi/10.2136/vzj2012.0163
- Shahraeeni et al. 2012: https://zendy.io/title/10.1029/2012wr011857
- FAO-56: https://www.fao.org/3/x0490e/x0490e08.htm · UF/IFAS AE459: https://ask.ifas.ufl.edu/ae459 · UC Davis: https://biomet.ucdavis.edu/doc/PMhrDoc.pdf
- Egmond: https://www.mdpi.com/2306-5338/6/1/8 · https://meetingorganizer.copernicus.org/EGU2017/EGU2017-8791.pdf
- Brakenhoff et al. 2019: https://onlinelibrary.wiley.com/doi/10.1002/esp.4493
- Schmutz & Namikas 2018: https://www.sciencedirect.com/science/article/abs/pii/S187596371830106X
- Darke et al. 2009: https://dx.doi.org/10.2112/07-0905.1
- Pakpour et al. 2012: https://pmc.ncbi.nlm.nih.gov/articles/PMC3412320
- 조각가 분무: https://amp.cbc.ca/television/raceagainstthetide/expert-tips-to-take-your-sand-sculptures-to-the-next-level-1.6104353
