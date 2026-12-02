# 참고 문헌 목록

[papers.md](papers.md) 에 인용된 문헌을 절 순서대로 뽑은 목록입니다. 총 852 건 (추출 965 행에서 구간 사이 중복 113 건 합침).

- 제목 · 출처는 papers.md 에 적힌 만큼만 옮겼습니다. `—` 는 문서에 제목이 없다는 뜻입니다.
- 묶음은 처음 나온 절 기준이고, 다른 절에서 다시 인용되면 절 칸에 함께 적었습니다.
- 논문 외에 책 · 학위논문 · 모델 매뉴얼 · 소스 코드 · 자료도 포함합니다.
- 같은 문헌이 저자 표기가 달라 두 줄로 남았을 수 있습니다 (자동 병합은 첫 저자 + 연도가 같을 때만).

| 묶음 | 건수 |
|---|---|
| A. 모래의 물리 — MPM 연속체 | 13 |
| A-R. 안식각 측정 프로토콜 | 14 |
| B. 젖은 모래의 물리 | 9 |
| B-S. 점착의 입자 크기 스케일 | 36 |
| C. 실시간 근사 — PBD 입자 | 64 |
| D. 하이트필드 GPU 침식 | 11 |
| D-M3. 물 풀이 · 쇄파 · swash 모래 운반 | 121 |
| E. 증발 · 건조 | 16 |
| F. 해변 지하수면 · swash 침투 | 16 |
| G. 파도 | 39 |
| H. 풍성 모래 이동 · 입도 | 24 |
| I. 조석 | 15 |
| J. 구조 안정성 | 11 |
| K. 압축 구조 — 조적조 역학 | 8 |
| L. 렌더링 | 21 |
| M. 소리 | 7 |
| D-M4. 격자 ↔ 입자 결합 | 33 |
| D-M5. 해변 표면 수분 | 4 |
| D-M6. 스워시 육지쪽 수송 | 38 |
| D-M7. 파도 모양 · 경계 · 추세 점검 | 319 |
| D-L1. 하늘 배경 | 23 |
| D-P. GPU 최적화 | 10 |

## A. 모래의 물리 — MPM 연속체

| 저자 (연도) | 제목 · 출처 | 쓰임 | 절 |
|---|---|---|---|
| Klár, Gast, Pradhana, Fu, Schroeder, Jiang, Teran (2016) | "Drucker-Prager Elastoplasticity for Sand Animation" · SIGGRAPH 2016, UCLA | 안식각 34°를 마찰각 튜닝 기준점으로, 소성 = 클램프 구조 | A2 |
| Tampubolon, Gast, Klár, Fu, Teran, Jiang, Museth (2017) | "Multi-species Simulation of Porous Sand and Water Mixtures" · SIGGRAPH 2017 (TOG 36-4), UCLA + DreamWorks | saturation 1급 상태량 · Darcy 확산 · 포화도→커브 4개 | A1 |
| Zhu & Bridson (2005) | "Animating Sand as a Fluid" · SIGGRAPH | 모래 시뮬 출발점 (FLIP + 마찰) | A 보충 · C12 |
| Narain, Golas, Lin (2010) | "Free-Flowing Granular Materials with Two-Way Solid Coupling" · SIGGRAPH Asia | 단방향 비압축성 모래 참고 | A 보충 |
| Daviet & Bertails-Descoubes (2016) | "A Semi-Implicit MPM for the Continuum Simulation of Granular Materials" · SIGGRAPH | 마찰을 정확히 푸는 MPM 참고 | A 보충 |
| Yue, Smith, Chen, Chantharayukhonthorn, Kamrin, Grinspun (2018) | "Hybrid Grains" · SIGGRAPH Asia | 연속체↔개별 입자 전환, 덩어리가 낱알로 부서지는 표현 | A 보충 · C9 |
| Gao et al. (2018) | "Animating Fluid Sediment Mixture in Particle-Laden Flows" · SIGGRAPH | 운반 공식 없는 연행·퇴적, 개선 3가지를 D1-b 로 빌림 | A 보충 · C. 보충 · D1-b |
| Fei, Guo, Wu, Huang, Gao (2021) | "Revisiting Integration in the Material Point Method: A Scheme for Easier Separation and Less Dissipation" · SIGGRAPH | MPM 인공 접착·수치 소산 → PBD 선택 근거 (구체 기법은 원문 확인 필요) | A 보충 |
| Lenaerts, Adams, Dutré (2008) | "Porous Flow in Particle-Based Fluid Simulations" · SIGGRAPH | SPH 기반 다공성 흡수 (MPM 이전 세대) 참고 | A 보충 |
| Lenaerts & Dutré (2009) | "Mixing Fluids and Granular Materials" · Eurographics | 위 SPH 다공성 흐름의 확장 참고 | A 보충 |
| Rungjiratananon et al. (2008) | "Real-time Animation of Sand-Water Interaction" · Pacific Graphics | DEM(모래) + SPH(물) 실시간 지향 참고 | A 보충 |
| Blatny & Gaume (2025) | "Matter (v1): an open-source MPM solver for granular matter" · Geoscientific Model Development 18, 9149 | 점착 연화(DPSoft)·교정 절차 선례, 거시 Pa 입력 방증 | A 보충 |
| larsblatny/matter (연도 미기재) | 소스 코드 · github.com/larsblatny/matter · C++/OpenMP + Python 바인딩 · GPL-3.0 | block_incline 계기 채택 · 회귀 테스트 방식, 참조 솔버로만 사용 (코드 이식 금지 · use_pradhana 는 이름 근거 추정) | A 보충 (Matter 2025) |

## A-R. 안식각 측정 프로토콜

| 저자 (연도) | 제목 · 출처 | 쓰임 | 절 |
|---|---|---|---|
| Beakawi Al-Hashemi & Baghabra Al-Amoudi (2018) | "A review on the angle of repose of granular materials" · Powder Technology 330, 397-417 | 안식각은 측정법 의존, tilting box 선택 근거 | A-R1 |
| Lube (2004) | — | 기둥 붕괴는 런아웃 특성화이지 안식각 측정법이 아님 | A-R2 |
| Lajeunesse (2004) | — | 기둥 붕괴로 μ 교정하려던 것 기각 근거 | A-R2 |
| Zhou, Xu, Yu, Zulli (2002) | "An experimental and numerical study of the angle of repose of coarse spheres" · Powder Technology | 안식각의 미끄럼·구름 마찰 의존, 용기 벽·크기 영향 | A-R3 |
| Estrada (2011) | — | μ_r = μ/2 (식 1), 회전 방해가 각을 올림 (상세는 terms/dem-calibration.md) | A-R3 |
| Doan et al. (연도 미기재) | — (젖은 모래 · 원통 인상) | 미끄럼보다 구름·점착이 지배적이라는 반대 견해 | A-R3 |
| Bardet (1994) | — | 회전 억제 시 선형성·국소화 패턴 변화, φ > φ_μ | A-R3 |
| 저자 미기재 (연도 미기재) | Materials 15:903 | 미끄럼 마찰이 지배적이라는 쪽 근거 | A-R3 |
| Jaeger, Liu, Nagel (1989) | "Relaxation at the Angle of Repose" · PRL 62, 40 | θm / θr 구분, 경사판은 θm 을 잰다 | A-R4 |
| Albert, Albert, Hornbaker, Schiffer, Barabási (1997) | "Maximum angle of stability in wet and dry spherical granular media" · PRE 56, R6271 | θm 을 응집력(W)의 함수로, 각도 축 검증 | A-R4 |
| Hornbaker, Albert, Albert, Barabási, Schiffer (1997) | "What keeps sandcastles standing?" · Nature 387 | 모세관 다리가 모래성이 서는 이유 | A-R4 · D-M7-18 |
| Pouliquen (1999) | "Scaling laws in granular flows down rough inclined planes" · Physics of Fluids 11(3), 542 | θ_start/θ_stop 두께 의존, 흐름 개시 판정 근거 | A-R5 |
| Goujon, Thomas, Dalloz-Dubrujeaud (2003) | "Monodisperse dry granular flows on inclined planes: role of roughness" · EPJ E 11, 147 | 바닥 한 층 고정의 근거 (바닥 거칠기 영향) | A-R5 |
| GDR MiDi (2004) | "On dense granular flows" · EPJ E 14, 341-365 | 관성수 I 로 기울기 속도·각도 고정·정지 판정 정당화 | A-R6 |

## B. 젖은 모래의 물리

| 저자 (연도) | 제목 · 출처 | 쓰임 | 절 |
|---|---|---|---|
| Pakpour, Habibi, Møller, Bonn (2012) | "How to construct the perfect sandcastle" · Scientific Reports | 수분-강도 곡선 (약 1% 최적, 가파른 왼쪽 절벽) | B1 · D1 · J-7 · D-M4-12 |
| Scheel et al. (2008) | "Morphological clues to wet granular pile stability" · Nature Materials | 강도 고원의 근거 (튜닝은 양 끝만) | B1 · D-M7-18 |
| Lian, Thornton, Adams (1993) | "A theoretical study of the liquid bridge forces between two rigid spherical bodies" · J. Colloid Interface Sci. 161(1), 138 | 파단 거리 식 → breakStretch(W), F₀ = 2πRγcosθ | B2 · C16 |
| Pitois, Moucheront, Chateau (2000) | "Liquid bridge between two moving spheres: an experimental study of viscosity effects" · JCIS 231, 26 | 빠른 하중의 점성 항, M4 파도 충격에서 볼 것 | B2 |
| Willett, Adams, Johnson, Seville (2000) | "Capillary bridges between two spherical bodies" · Langmuir 16 | 다리 힘의 닫힌 식 (간극·부피), Lian 의 짝 | B2 |
| Radjaï & Richefeu (2009) | "Bond anisotropy and cohesion of wet granular materials" · Phil. Trans. R. Soc. A 367, 5123 | 인장 σ_t → 전단 c 보정, breakStretch 가 강도를 정함 | B3 |
| Rumpf (1962) | "The strength of granules and agglomerates" · in Agglomeration (Knepper 편), Interscience | σ_t ∝ 1/d, 점착은 거시 목표값에서 역산 (상한으로만 사용) | B3 |
| Richefeu, El Youssoufi, Radjaï (2006) | "Shear strength properties of wet granular materials" · PRE 73, 051304 | c(W, d) 실측, 젖은 모래 인장강도 범위 | B3 |
| Mitarai & Nori (2006) | "Wet granular materials" · Advances in Physics | 젖은 입상체 종합 리뷰 | B 보충 · L-3 ①-a · D-M7-18 |

## B-S. 점착의 입자 크기 스케일

| 저자 (연도) | 제목 · 출처 | 쓰임 | 절 |
|---|---|---|---|
| Pierrat & Caram (1997) | "Tensile strength of wet granular materials" · Powder Technology 91 | σ_t 실측값, 2.4 kPa 대조용 | B-S1 |
| Kendall (1988) | "Agglomerate strength" · Powder Metallurgy 31 | Rumpf 반론: 순차 파단, 강도는 결함 크기가 정함 | B-S2 |
| Thornton, Ciomocos, Adams (2004) | — · Powder Technology 140 | 순차 파단을 DEM 압축시험으로 확인 | B-S2 |
| Radjaï, Wolf, Jean, Moreau (1998) | "Bimodal character of stress transmission in granular packings" · PRL 80, 61 | 힘사슬 — 하중이 고르게 안 나뉨 | B-S2 |
| Mueth, Jaeger, Nagel (1998) | "Force distribution in a granular medium" · PRE 57 | 힘 분포가 지수꼬리 | B-S2 |
| Schubert (1975) | "Tensile strength of agglomerates" · Powder Technology 11, 107 | 포화 영역별 강도 확장, 고원 설명 | B-S2 |
| Bažant (1984) | "Size effect in blunt fracture" · J. Eng. Mech. 110 | 두 번째 크기 효과 (클수록 취성) | B-S2 |
| Terzaghi (1943) | *Theoretical Soil Mechanics* (책) | 임계 절토고 H_c 로 c[Pa] 역산, 트랩도어 아칭 원전 (B-S3 엔 연도 없이 이름만) | B-S3 · J-8 |
| Potyondy & Cundall (2004) | "A bonded-particle model for rock" · IJRMMS 41 | 결합 입자 거시강도 교정 표준, 결합 슬롯·breakStretch 설계 | B-S3 |
| Soulié et al. (2006) | "Influence of liquid bridges on the mechanical behaviour of polydisperse granular materials" | 다분산일 때 결합력 분포 | B-S3 |
| Zuriguel, Garcimartín, Maza, Pugnaloni, Pastor (2005) | "Jamming during the discharge of granular matter from a silo" · PRE 71, 051303 | 배출구/입자 비 5 부근 막힘 발산 → 무점착 대조군 | B-S4 |
| To, Lai, Pak (2001) | "Jamming of granular flow in a two-dimensional hopper" · PRL 86, 71 | 2D 막힘 원전, 아치가 저절로 생김 | B-S4 |
| Magalhães, Atman, Combe, Moreira (2014) | "Jamming transition in a two-dimensional open granular pile with rolling resistance" · Papers in Physics 6, 060007 | 회전 저항이 임계 개구폭을 7~9d 로 올림 (2D 라 자릿수·방향만) | B-S4 |
| Mühlhaus & Vardoulakis (1987) | "The thickness of shear bands in granular materials" · Géotechnique 37(3), 271 | 전단대 두께 8~16·d50 → 과대 안정 경고 (Cosserat 전제라 우리 숫자 아닐 수 있음) | B-S5 |
| Iwashita & Oda (1998) | — | 구름 저항 없는 원형 입자는 뚜렷한 전단대가 안 생김 | B-S5 |
| Feng & Owen (2014) | "Discrete element modelling of large scale particle systems—I: exact scaling laws" · Computational Particle Mechanics 1, 159 | 입자 업스케일의 정확한 등가 스케일 법칙 | B-S6 |
| Coetzee (2017) | "Review: Calibration of the discrete element method" · Powder Technology 310, 104 | DEM 교정 리뷰, 형상/입경 비 수렴 조건 (10~20 이상) | B-S6 |
| Roessler & Katterfeld (2018) | "Scaling of the angle of repose test and its influence on the calibration of DEM parameters using upscaled particles" · Powder Technology 330 | 업스케일 입자 안식각 왜곡, 전단 상자는 크기 불변 | B-S6 |
| Ding et al. (2014) | "Effect of model scale and particle size distribution on PFC3D simulation results" · Rock Mech. Rock Eng. 47 | 입경이 거시 강도를 바꾼다는 정량 결과 | B-S6 |
| Davis, Gunn, Mair, Seneviratne (1980) | "The stability of shallow tunnels and underground openings in cohesive material" · Géotechnique 30(4), 397 | 안정수 N 으로 무지보 터널 성립 조건, D_crit 대조 | B-S7 |
| Iglesia, Einstein, Whitman (2014) | "Investigation of soil arching with centrifuge tests" · JGGE 140(2) | 트랩도어 아칭 — 폭 대비 아치 성립 | B-S7 |
| Heyman (1966) | "The stone skeleton" | 아치 t/R ≈ 0.106, 해석해 있는 유일한 눈금자 | B-S7 · K-1 |
| Skempton (1964) | "Long-term stability of clay slopes" · Géotechnique 14 | 순차 파단 원전, 잔류강도로 무너짐 (내용은 terms/) | B-S9 |
| Bishop (1967) | "Progressive failure — with special reference to the mechanism causing it" | 순차 파단 메커니즘 정리 (내용은 terms/) | B-S9 |
| Bishop (1955) | — (절편법) | J-11 에서 쓰는 다른 논문으로 구분만 언급 | B-S9 · J-4 |
| Griffith (1921) | — · Phil. Trans. R. Soc. A 221 | 균열 진전은 힘이 아니라 에너지가 정함 (내용은 terms/) | B-S9 |
| Satake (1982) | — | 조직 텐서(fabric tensor) 개념 (내용은 terms/) | B-S9 |
| Rothenburg & Bathurst (1989) | — · Géotechnique 39 | SFF 관계의 원전 (2D) (내용은 terms/) | B-S9 |
| Ouadfel & Rothenburg (2001) | — · Mechanics of Materials 33 | SFF 3D 확장, q/p = (2/5)Σa (내용은 terms/) | B-S9 |
| Roessler, Richter, Katterfeld, Will (2019) | "…part I: Solving the problem of ambiguous parameter combinations" · Powder Technology 343 | 교정 모호성 원전 — 실험 하나로 조합이 안 정해짐 (내용은 terms/) | B-S9 |
| Wensrich & Katterfeld (2012) | "Rolling friction as a technique for modelling particle shape in DEM" · Powder Technology | 구름 마찰 = 모양의 대역, 회전 없음 문제의 부분적 답 (내용은 terms/) | B-S9 |
| Coetzee & Scheffler (2023) | — · Processes 11(1), 5 | 점착 재료 교정은 아직 미성숙 (내용은 terms/) | B-S9 |
| Chen, Ly, Wojtan (2025) | "Numerical Homogenization of Sand from Grain-level Simulations" · SIGGRAPH Asia / TOG (DOI 10.1145/3763344) · 코드·데이터 공개 | 알갱이 형태→거시 거동, 회전 자유도 도입 여부 근거 | B-S9 |
| Roessler & Katterfeld (2019) | — · Particuology | 젖은 모래 교정 절차 (원통 인상 + 인상 속도) (내용은 terms/) | B-S9 |
| Richter et al. (2022) | "Shear lid motion in DEM shear calibration…" · Powder Technology | 전단 뚜껑 수직 자유도가 내부마찰각을 바꿈 (내용은 terms/) | B-S9 |
| ASTM D3080 / D6528 | 시험 표준 | 전단 상자-입경 비 W/d ≥ 10 (내용은 terms/) | B-S9 |

## C. 실시간 근사 — PBD 입자

| 저자 (연도) | 제목 · 출처 | 쓰임 | 절 |
|---|---|---|---|
| Macklin, Müller, Chentanez, Kim (2014) | "Unified Particle Physics for Real-Time Applications" · SIGGRAPH 2014, NVIDIA (이후 NVIDIA Flex) | 실시간 근사 PBD (이 범위에선 읽는 순서에만 등장) | 읽는 순서 (C1) · C1 |
| Macklin et al. (2016) | "XPBD: Position-Based Simulation of Compliant Constrained Dynamics" | 실제 구현에 쓸 PBD 판 — 강성을 물리 단위로, 탄성 제약만 | C1 |
| Macklin & Müller (2013) | "Position Based Fluids" · SIGGRAPH | 유체 밀도 제약, C1 의 전제 | C1 |
| Green (2010) | "Particle Simulation using CUDA" · NVIDIA whitepaper | 정렬 기반 균일 격자 공간 해시 원전 · 65k 입자 성능 기준점 (원문 읽음) | C1 |
| Müller, Macklin, Chentanez, Jeschke, Kim (2020) | "Detailed Rigid Body Simulation with Extended Position Based Dynamics" · SCA 2020 / CGF 39(8) | λn·λt 승수 마찰 게이트 · 속도 패스 동마찰 · 서브스텝당 반복 1 (원문 대조) | C2 |
| Guendelman, Bridson, Fedkiw (2003) | "Nonconvex Rigid Bodies with Stacking" · SIGGRAPH 2003 / TOG 22(3), 871–878 | 깊은 더미 하중 전달 진단 · 접촉 그래프 · shock propagation 경고 | C3 |
| Tonge, Benevolenski, Voroshilov (2012) | "Mass Splitting for Jitter-Free Parallel Rigid Body Simulation" · SIGGRAPH / TOG 31(4) | Jacobi 질량 분할 — 전부 gather 경로의 수렴 근거 (본문 미열람, 초록 + 특허 + Frâncu 인용 · A″ 원전 표기는 정정됨) | C3 |
| Frâncu & Moldoveanu (2014) | "An Improved Jacobi Solver for Particle Simulation" · VRIPHYS 2014, 125–134 | 모멘텀 Jacobi(IJ) · Sequential Positions 마찰 · 부분 워밍 · gather 병렬 구조 (원문 재확인) | C4 |
| Müller et al. (2007) | "Position Based Dynamics" | PBD 원조 · 끝에서 유한차분으로 마찰 근사하는 방식의 예 | C4 |
| Jakobsen (2001) | — | Verlet 에 마찰을 맡기는 방식의 예 (Frâncu 경유 언급) | C4 |
| Catto (2005) | "Iterative Dynamics with Temporal Coherence" · GDC (talk) | λ 누적 후 클램프 · 접촉 ID 로 프레임 간 워밍 스타트 원전 | C4 |
| Macklin, Storey, Lu, Terdiman, Chentanez, Jeschke, Müller (2019) | "Small Steps in Physics Simulation" · SCA 2019, NVIDIA | 반복보다 서브스텝 · v_max 분리 속도 제한 · 프레임당 충돌 판정 1회 (원문 읽음) | C. 보충 · D-M4-9 |
| Wang et al. (2020) | "A Massively Parallel and Scalable Multi-GPU Material Point Method" · SIGGRAPH | 위 GPU MPM 의 멀티 GPU 확장 (보충 목록) | C. 보충 |
| Ton-That, Kry, Andrews (2023) | "Parallel Block Neo-Hookean XPBD using Graph Clustering" · Computers & Graphics 110 (프리프린트) | 결합은 클러스터 컬러링, 접촉은 gather 로 가르는 설계 근거 | C5 |
| Fratarcangeli, Tibaldo, Pellacini (2016) | "Vivace: a Practical Gauss-Seidel Method for Stable Soft Body Dynamics" · SIGGRAPH Asia / TOG 35(6) | 무작위 그래프 컬러링 GS — gather 실패 시 대안 B | C5 · D-M4-10 |
| Erleben (2007) | "Velocity-based Shock Propagation for Multibody Dynamics Animation" · TOG 26(2) | 레벨 순서로 전파 앞당기는 카드 (안 읽어도 된다고 판단, 미독) | C5 |
| Harada (2011) | "A Parallel Constraint Solver for a Rigid-Body Simulation" · SIGGRAPH Asia 2011 Sketches 22:1–2 | 공간 셀 + 셀 안 로컬 배칭 2단계 원전 (초록 미열람, SlideShare 슬라이드로 확인) | C5 |
| Kale & Kry (2024) | "Distributed Simulation of Large Multi-body Systems" · arXiv 2403.17261 | 경계 물체를 겹쳐 블렌딩하는 처리 — 블록 경계 문제 참고 | C5 |
| Tonge — 특허 US10776532 | — (특허 본문) | Tonge 2012 의 스칼라 · 블록 질량 분할 내용 확인 경로 | C5 |
| Harada (2014) | "Two-Level Constraint Solver and Pipelined Local Batching for Rigid Body Simulation on GPUs" · GPU Pro 5, pp. 451–468 | 2단계 배칭 방법의 정식 기술 (챕터 본문 미열람) | C5 |
| Bullet 3 OpenCL 파이프라인 (Harada 작성, AMD 2012, zlib) | 소스 코드 — `src/Bullet3OpenCL/RigidBody/b3Solver.cpp` · `b3Solver.h` · `kernels/batchingKernels.cl` | 3D 체스판 8색 셀 배칭 · 셀 안 greedy 배칭 구현 확인 | C5 |
| Coumans (2013) | "GPU Rigid Body Simulation" · GDC 2013 (talk, GDC Vault 슬라이드) | 2단계 배칭 발표 · 반복 4~10, 배치 10~15 기준점 | C5 |
| Tonge — NVIDIA 특허 US11256835 | — (특허) | 질량 분할의 특허판, 격자 배칭 아님을 확인 | C5 |
| Fratarcangeli & Pellacini (2015) | "Scalable Partitioning for Parallel Position Based Dynamics" · CGF 34(2) 405–413 | 제약 그래프 greedy 컬러링 — 블록 안 배칭의 PBD 판 | C5 |
| Mazhar, Heyn, Negrut, Tasora (2015) | "Using Nesterov's Method to Accelerate Multibody Dynamics with Friction and Contact" · ACM TOG 34(3), DOI 10.1145/2735627 | APGD — 반복 수를 줄일 후보 D′ (본문 미열람, 초록만) | C5 |
| Chrono 엔진 | 소프트웨어 — `ChSolverAPGD` (입상체용 기본 솔버) | APGD 실사용 예 · 워밍 스타트 지원 근거 | C5 |
| Heyn (2013) | PhD thesis, UW-Madison, Ch.4 "Iterative Methods for DVI Formulation" | APGD 알고리즘 · Jacobi/SOR 대비 실측 (원문 읽음) | C5 |
| Anitescu · Tasora (연도 미기재) | — | 접촉 · 마찰의 원뿔 상보성(CCP) 볼록 완화 (Heyn 경유 언급) | C5 |
| Hoetzlein (2014) | "Fast Fixed-Radius Nearest Neighbors: Interactive Million-Particle Fluids" · GTC (talk) | counting sort 격자 이웃 탐색 (C5 는 읽음, C11 은 원문 못 찾음으로 표기) | C5 |
| Wang, Servin, Berglund (2015) | "Warm starting the projected Gauss-Seidel algorithm for granular matter simulation" · Computational Particle Mechanics (arXiv 1509.04042) | PGS 인공 탄성 · 음속 √N_it · 워밍 β 0.85 (원문 읽음) | C7 · D-M4-9 |
| Servin, Wang, Lacoursière, Bodin (2014) | "Examining the smooth and nonsmooth DEM approaches to granular matter" · IJNME 97:878 | 반복 수와 접촉망 크기 관계의 출처 (유료라 미독, 2차 인용) | C7 |
| Lacoursière (2007) | — (SPOOK 안정화) | 침투를 2 스텝에 걸쳐 고치는 목표 속도 식 (C7 경유) | C7 |
| Catto (2024) | "Solver2D" · 블로그 (box2d.org/posts/2024/02/solver2d) | Soft Step — 소프트 제약 + 서브스텝 + 워밍 + relax | C8 |
| Box2D v3 | 소스 코드 — `types.c` · `solver.c` · `contact_solver.c` | contactHertz · 감쇠비 · contactSpeed · sleepThreshold 기본값 확인 | C8 |
| Catto (2011) | Soft Constraints · GDC 2011 (talk) | 소프트 제약 매개화의 출처 (절 제목에만 표기) | C8 |
| Servin & Wang (2015) | "Adaptive model reduction for nonsmooth discrete element simulation" · arXiv 1510.01507 (Comp. Part. Mech. 2016) | 정지 덩어리 합치기 · 쪼개기 문턱 — 재우기 설계 근거 (원문 읽음) | C9 |
| Chantharayukhonthorn (2019) | MIT 석사논문 (Kamrin 지도, MPM 연속체) | Hybrid Grains 관련 자료로 기록만 | C9 |
| Yeh, Reinman, Patel, Faloutsos (2009) | "Fool Me Twice: Exploring and Exploiting Error Tolerance in Physics-Based Animation" · TOG 29(1) | 허용 오차(시드 산포 ±1°)의 지각 쪽 근거 | C10 |
| Saomoto & Irazábal (2023) | "Round robin test on angle of repose: DEM simulation results collected from 16 groups around the world" · Soils and Foundations 63(1):101272 | 안식각의 코드 간 자연 산포가 수 도 (요약만 확인, 본문 수치 미독) | C10 |
| Chrono DEM-Engine (2023) | arXiv 2311.04648 | 스레드별 시간 비율 · active box · µs/입자·스텝 단위 (원문 읽음) | C10 |
| UE 5.8 엔진 소스 | 소스 코드 — `RenderGraphEvent.h:520` · `RHIDefinitions.h:257` · `MeshBatch.h` · `NiagaraRendererRibbons.cpp` · `VirtualHeightfieldMeshSceneProxy.cpp` | RHI 타임스탬프 측정 · 간접 인자로 GPU 생성 메시 그리기 견본 | C11 |
| Yu & Turk (2010) | "Reconstructing Surfaces of Particle-Based Fluids Using Anisotropic Kernels" · SCA | 이방성 커널 표면 재구성 — M1 메시화 기본 방법 (원문 읽음) | C12 |
| Adams (2007) | — | Yu & Turk 의 비교 대상으로만 언급 (2차 인용) | C12 |
| Akinci, Ihmsen, Akinci, Teschner (2012) | "Parallel Surface Reconstruction for Particle-Based Fluids" · CGF 31(6) | 표면 입자(이웃 < 25) 좁은 띠만 계산 (C12 원문 읽음 · GPU ms 수치는 미확인) | C12 |
| Löschner, Böttcher, Jeske, Bender (2023) | "Weighted Laplacian Smoothing for Surface Reconstruction of Particle-based Fluids" · VMV 2023 | 등방 MC + 이웃 수 가중 라플라시안 평활화 대안 (원문 PDF 미입수, 초록 + 소스) | C13 |
| splashsurf | 소스 코드 · README — GitHub InteractiveComputerGraphics/splashsurf (`reconstruct.rs` · `postprocessing.rs` · `dense_subdomains.rs`) | 부분 영역 병렬 · 성능 기준점 0.185 µs/입자 (띠 사용 기술은 정정됨) | C13 |
| Akinci (2012) | — (VRIPHYS 2012 파이프라인) | 이번에 안 읽었다고 기록 (미독) | C13 |
| Ihmsen (2014) | — (STAR) | 이번에 안 읽었다고 기록 (미독) | C13 |
| Barecasco, Terissa, Naa (2013) | "Simple free-surface detection in two and three-dimensional SPH solver" · arXiv:1309.4290 (ISCS 2013) | 이웃 방향 단위벡터 합으로 표면 입자 판정 (초록만 확인) | C14 |
| Liu 외 (2022) | "High-accuracy three-dimensional surface detection in SPH for free-surface flows" · arXiv:2205.02742 | 위치 발산 문턱 + 원뿔 검사 · 방법 비교 | C14 |
| Marrone (2010) | — | 재정규화 행렬 고윳값 + 법선 스캔 판정 (Liu 경유, 2차 인용) | C14 |
| Haque (연도 미기재) | — | 구면 덮임 판정, 오목면 놓침 (Liu 경유, 2차 인용) | C14 |
| Wang (연도 미기재) | — | 법선 기반 표면 판정, 무질서 입자에서 오판 (Liu 경유, 2차 인용) | C14 |
| Akinci 외 (2013) | 다층 격자 적응형 재구성 · WSCG | 3 단계 격자로 거친 곳은 성기게 (본문 추출 실패, 미확인) | C15 |
| Du & Kanai (연도 미기재) | "GPU-based Adaptive Surface Reconstruction for Real-time SPH Fluids" | 3 단계 격자 GPU 화 · 균열 패턴 메움 (초록 수준, 수치 미확인) | C15 |
| Wu 외 (SC16 포스터) | — (SC16 포스터) | 띠 + 2 단계 격자 + 병렬 cuckoo 해시 (상세 미확인) | C15 |
| Dyken, Ziegler, Theobalt, Seidel (2008) | "High-speed Marching Cubes using HistoPyramids" · CGF 27(8) | 등위면 추출을 압축 + 확장으로 — 접두합 압축 틀 | C15 |
| Shi & McCarthy (2008) | "Numerical simulation of liquid transfer between particles" · Powder Technology 184(1), 64–75 | 다리 부피 = 두 입자 몫의 합 → 쌍 W 평균 (원문 수식 미독) | C16 |
| Schmelzle & Nirschl (연도 미기재) | — | EDEM 의 파단 시 액체 재분배 방식 (2차 인용) | C16 |
| EDEM Liquid Bridge Model | 소프트웨어 문서 (help.altair.com/edem) | Shi & McCarthy 모델 내용의 확인 출처 | C16 |
| CFDEM gran cohesion easo/capillary/viscous | 소프트웨어 문서 (cfdem.com) | 파단 시 반반 재분배 방식 확인 출처 | C16 |
| Mani, Kadau, Herrmann (2012/2013) | "Liquid migration in sheared unsaturated granular media" · Granular Matter (arXiv 1206.5638) | 닿으면 다리 생성 · 파단 시 액체 재분배 규칙 (원문 읽음) | C17 |
| Roy, Luding, Weinhart (2018) | "Liquid re-distribution in sheared wet granular media" · PRE (사전 인쇄본) | 결합 생성 기준 · 파단 거리 안 쌍까지 초기 다리 (원문 읽음) | C17 |
| Herminghaus 계열 (연도 미기재) | — ("최소 모세관 모델") | 닿아야 생기고 멀리서 끊기는 이력의 비교 대상 | C17 |

## D. 하이트필드 GPU 침식

| 저자 (연도) | 제목 · 출처 | 쓰임 | 절 |
|---|---|---|---|
| Mei, Decaudin, Hu (2007) | "Fast Hydraulic Erosion Simulation and Visualization on GPU" · Pacific Graphics 2007 | 하이트필드 GPU 침식, 가장 먼저 구현할 것 (읽는 순서에만 등장) | 읽는 순서 (D1) · D1 · D-M3-1 |
| Jákó & Tóth (2011) | "Fast Hydraulic and Thermal Erosion on GPU" | 열침식 = 안식각, 젖음에 따라 talus 각 변경 | D1 |
| Bagnold (1941 바람 / 1966 물) | *The Physics of Blown Sand and Desert Dunes*, Methuen (책) | 운반량 ∝ u³ 에너지론 — 침식률 지수 3 의 근거 | D1-a · H |
| Bailard (1981) | "An energetics total load sediment transport model for a plane sloping beach" · JGR | 해변에서 u³ 실측 확인 | D1-a · G-7b |
| Meyer-Peter–Müller (연도 미기재) | — (소류사 공식 q ∝ (τ−τc)^1.5) | τ ∝ u² 대입 시 u³ 로 수렴함을 보임 | D1-a |
| Shields (연도 미기재) | — | 임계 속도 u_c 아래 무침식 — 임계값 도입 근거 | D1-a |
| Jensen, Legakis, Dorsey (1999) | "Rendering of Wet Materials", EGSR | 젖음에 따른 알베도 · 러프니스 변화 (H1 참조) | D1-b · L-1 |
| Šťava et al. (2008) | "Interactive Terrain Modeling Using Hydraulic Erosion" | 다층(regolith) 확장 (보충 목록) | D. 보충 |
| Musgrave, Kolb, Mace (1989) | "The Synthesis and Rendering of Eroded Fractal Terrains" · SIGGRAPH | 수력 침식 원조 · 운반 능력 공식의 출처 | D. 보충 |
| Sumner, O'Brien, Hodgins (1999) | "Animating Sand, Mud, and Snow" · CGF | 하이트필드 발자국 변형 | D. 보충 |
| Krištof et al. (2009) | "Hydraulic Erosion Using Smoothed Particle Hydrodynamics" | 침식의 SPH 버전 (보충 목록) | D. 보충 |

## D-M3. 물 풀이 · 쇄파 · swash 모래 운반

| 저자 (연도) | 제목 · 출처 | 쓰임 | 절 |
|---|---|---|---|
| Kurganov & Petrova (2007) | "A Second-Order Well-Balanced Positivity Preserving Central-Upwind Scheme for the Saint-Venant System" · Commun. Math. Sci. 5(1) 133–160 | 물 풀이 KP07 — 정지 수면 유지 · 수심 양수 · CFL 1/4 · 마른 칸 속도 식 | D-M3-1 · D-M7-37 |
| Brodtkorb, Sætra, Altinakar (2012) | "Efficient shallow water simulations on GPUs: Implementation, visualization, verification, and validation" · Computers & Fluids 55, 1–12 | KP07 GPU 구현 선례 · 단정밀도 충분 · 성능 기준 | D-M3-1 · D-P1 · D-P3 |
| O'Brien & Hodgins (1995) | — | 가상 파이프 원형 — 위와 같은 판정 (별도 문헌 확인 못 함) | D-M3-1 |
| Chentanez & Müller (2010) | "Real-time Simulation of Large Bodies of Water with Small Scale Details" · SCA 2010 | 높이장 얕은 물 + 입자 결합 선례, M4 참고 (초록) | D-M3-1 |
| Synolakis et al. (2008) | "Validation and Verification of Tsunami Numerical Models" · Pure Appl. Geophys. 165, 2197–2228 | 처오름 검증은 단일파로 · 1:19.85 표준 시험 | D-M3-2 |
| Synolakis (1987) | — · JFM 185:523–545 | 비쇄파 최대 처오름 식 R/d = 2.831√cotβ (H/d)^(5/4) (2008 논문 경유) | D-M3-2 |
| — (arXiv 1411.5514) | — · arXiv 프리프린트 | 처오름 중 쇄파 판정 H/d < 0.82 (tanβ)^(10/9) (2차 인용) | D-M3-2 |
| Kelly & Dodd (2010) | "Beach-face evolution in the swash zone" · J. Fluid Mech. 661, 316–340 | 얕은 물 + Exner 완전 결합, q = A·u³ (초록 · A 값 못 찾음) | D-M3-3 · D-M7-27 |
| Pritchard & Hogg (2005) | "On the transport of suspended sediment by a swash event on a plane beach" · Coastal Eng. 52, 1–23 | 뜬 모래 침강 지연 → 약한 육지 쪽 이동 (초록 · pickup 계수 못 찾음) | D-M3-3 · D-M7-16 |
| Masselink & Puleo (2006) | "Swash-zone morphodynamics" · Cont. Shelf Res. 26(5) 661–680 | swash 지형 리뷰 (서지만 확인) | D-M3-3 |
| — (arXiv 1608.06710) | "Limitations of empirical sediment transport formulas for shallow water and their consequences for swash zone modelling" · arXiv | u³ 경험식 한계 — 계수는 튜닝 대상 (2차) | D-M3-3 |
| Turner & Masselink (1998) | "Swash infiltration-exfiltration and sediment transport" · JGR 103(C13) | 침투가 되돌림 약화 · 유효 중량 vs 경계층 비교 틀 (원문 미확인) | D-M3-3 · D-M6-9 |
| Masselink & Li (2001) | "The role of swash infiltration in determining the beachface gradient: a numerical study" · Marine Geology | 침투가 지형 바꾸는 임계 K > 1 cm/s · 굵은 해변이 가파른 이유 (원문 미확인) | D-M3-3 · H-6 · D-M6-9 |
| van Dongeren & Svendsen (1997) | "Absorbing-generating boundary condition for shallow-water models" · J. Waterway Port Coastal Ocean Eng. 123(6) | 리만 불변량 흡수 · 생성 경계 (서지 · 2차 요약) | D-M3-5 · D-M7-54 |
| Incelli, Briganti & Dodd (2015) | "Absorbing–generating seaward boundary conditions for fully-coupled hydro-morphodynamical solvers" · Coastal Eng. | 얕은 물 + Exner 결합에서 리만 경계 — 같은 구성 (초록) | D-M3-5 · D-M6-4 |
| — (arXiv 2402.03859) | — · arXiv (Boussinesq 경계 비교) | 리만 불변량 강제가 수위 · 유량 강제보다 오차 작음 (2차) | D-M3-5 |
| Larsen & Dancy (1983) | — | 감쇠층 경계 — 예비안 (2차) | D-M3-5 |
| Zhang et al. (2014) | — · Coastal Eng. 84 | 감쇠층 경계 — 예비안 (2차) | D-M3-5 |
| — (arXiv 2312.15251) | — · arXiv | 감쇠층은 큰 진폭 흡수가 약하다는 보고 (2차) | D-M3-5 |
| Bosboom & Stive | Coastal Dynamics 7.2.2 · 교재 (LibreTexts) · USGS 자료 병기 | Dean 평형 단면 h = A·x^(2/3), A = 0.21·D^0.48 (2차 자료) | D-M3-6 |
| Thornton & Guza (1982) | "Energy saturation and phase speeds measured on a natural beach" · JGR 87(C12) 9499–9508 | 쇄파대 안 파고 포화 H_rms = 0.42·h → 경계 파고 (초록) | D-M3-6 · D-M7-12 |
| Ruessink, Kleinhans & van den Beukel (1998) | "Observations of swash under highly dissipative conditions" · JGR 103(C2) 3111–3118 | 소산형 해변 swash 85% 가 장주기 · IG 포화 (초록) | D-M3-7 · D-M7-17 · D-M7-34 |
| Guza & Thornton (1982) | "Swash oscillations on a natural beach" · JGR 87(C1) 483 | 입사 swash 포화 · IG swash 는 입사에 선형 (초록) | D-M3-7 · D-M7-17 |
| Stockdon, Holman, Howd, Sallenger (2006) | "Empirical parameterization of setup, swash, and runup" · Coastal Engineering 53 | setup · swash · R2% 경험식 — 검증 기준 (원문 PDF 못 받음 · 계수는 2차 자료) | D-M3-7 · D-M7-13 · D-M7-34 |
| Longuet-Higgins & Stewart (1962) | "Radiation stress and mass transport in gravity waves, with application to 'surf beats'" · JFM 13 | 파군에 묶인 장주기파 이론 · 얕은 물 평형 해 대조 | D-M3-7 |
| XBeach 매뉴얼 · 문서 | 모델 문서 (xbeach.readthedocs.io · openearth/xbeach-docs `xbeach_manual.rst` · "Numerical implementation") | 묶인 IG 경계 · 지하수 · 마찰 식 · 사태 · 공극률 기본값 | D-M3-7 |
| Longuet-Higgins & Stewart (1964) | "Radiation stresses in water waves" · Deep-Sea Research 11 | 묶인 장주기파 계산 (XBeach) · wave setup 원전 | D-M3-7 |
| Rijnsdorp, Smit & Zijlema (2014) | — · Coastal Eng. | SWASH 의 2 차 파이론 묶인 IG 생성 경계 (초록) | D-M3-7 · D-M7-49 |
| — (TU Delft 학위논문) | — · 학위논문 | 경사 바닥에서 평형 묶인 파 가정은 IG 과대 (2차) | D-M3-7 |
| van Dongeren et al. (SHORECIRC) | — | 실제 장주기파는 평형 이론보다 느리게 성장 (2차) | D-M3-7 |
| coastalwiki · nhess 2017 보충 | 웹 · 보충 자료 (2차 자료) | Stockdon 식 계수 확인 경로 (2차) | D-M3-8 |
| Stockdon & Holman | USGS Data Series 602 설명서 (readme) · 데이터셋 | swash PSD 측정법 — 입사/IG 0.05 Hz 분리, R2% 정의 | D-M3-8 |
| Battjes, Bakkenes, Janssen & van Dongeren (2004) | "Shoaling of subharmonic gravity waves" · JGR 109 | IG 반사의 주파수 의존 · 정규화 바닥 경사 (초록 · 식은 원문 확인 필요) | D-M3-8 · D-M7-34 |
| van Dongeren et al. (2007) | — · JGR 112 C02011 | 들어오는 장주기파 성장 지수 0.25~2.5 (초록) | D-M3-8 · D-M7-22 |
| Guza, Thornton & Holman (1984) | — | 들어오는 / 나가는 파 분리 η± 식 (2차 인용) | D-M3-8 |
| Janssen, Battjes & van Dongeren (2003) | "Long waves induced by short-wave groups over a sloping bottom" · JGR 108 | 묶인 장주기파의 포락선 대비 위상 지연 (초록) | D-M3-8 |
| Tavakkol & Lynett (2017) | "Celeris: A GPU-accelerated open source software with a Boussinesq-type wave solver for real-time, interactive simulation and visualization" · Computer Physics Communications 217, 117–127 (소프트웨어 Celeris, GPL) | KP07 + Boussinesq 분산 방식 채택 (방법만, 코드 안 베낌) | D-M3-9 · D-M7-56 |
| Madsen & Sørensen (1992) | — · Coast. Eng. 18, 183–204 | 확장 Boussinesq (MS92) 분산 항 | D-M3-9 |
| Zhang, Cohen & Owens (2010) | "Fast tridiagonal solvers on the GPU" · PPoPP | 삼중대각 GPU cyclic reduction | D-M3-9 · D-M7-37 |
| Whalin | — (반원 천퇴 실험) | Celeris 검증 사례 — 분산 · 고조파 | D-M3-9 |
| Briggs | — (원뿔 섬 실험) | Celeris 검증 사례 | D-M3-9 |
| Fuhrman & Madsen | — | Celeris 속도 비교 대상 (CPU 3.3 시간) | D-M3-9 |
| Stelling & Zijlema (2003) | — (→ SWASH) | 비정수압 1 층 대안 — 참고만 (2차 자료) | D-M3-9 |
| Escalante et al. | — (비정수압 GPU) | 비정수압 GPU 대안 — 참고만 (2차 자료) | D-M3-9 |
| Hasselmann (1962) | — | 2 차 묶인 장주기파 이론 (XBeach 문서 경유) | D-M3-10 · D-M7-22 · D-M7-49 |
| Herbers et al. (1994) | — | 묶인 파 상호작용 계수 D (XBeach 문서 경유 · cosh 승수 미확정) | D-M3-10 |
| Deltares (2020) | "Boundary condition guidelines for XBeach simulations" · 기술 보고서 (Rijkswaterstaat BOI) | 경계 수심 규칙 Hm0/d < 0.3 · n < 0.9 | D-M3-10 · D-M7-49 |
| Vasarmidis, Stratigaki, Suzuki, Zijlema & Troch (2021) | — · Ocean Eng. 219, 108303 | 약반사 경계 반사 계수 · 얕은 경계면 리만 경계 충분 | D-M3-10 |
| Wei, Kirby & Sinha (1999) | — | 내부 생성 원천 함수 — 대안 (Vasarmidis 경유) | D-M3-10 · D-M7-45 |
| Lange, Fiedler, Merrifield & Guza (2024) | — · JGR Oceans 129 e2023JC020378 | 묶인 IG 방향 효과 (초록 · "약 3 배" 는 정정됨 — 원문 확인 안 됨) | D-M3-10 · D-M7-49 |
| Herbers et al. (1995) | — | IG 는 짧은 파보다 방향이 넓음 | D-M3-10 |
| Bertin et al. (2018) | — (리뷰) | IG 방향 폭 · 경사 위 묶인 파 성장 | D-M3-10 · D-M7-6 |
| Holland, Raubenheimer, Guza & Holman (1995) | — · JGR 100 | 처오름 측정 문턱이 낮을수록 setup · swash 커짐 (초록) | D-M3-11 |
| Holman & Guza (1984) | — · CE 8 | 문턱 차로 swash 분산 25% 차, setup 거의 같음 | D-M3-11 |
| Apotsos, Raubenheimer, Elgar, Guza & Smith (2007) | — · JGR | 바닥 응력이 setup 을 키움 · roller 효과 작음 (초록) | D-M3-11 |
| Lashley et al. (2018) | — | 비정수압 XBeach 는 roller 없어 setup 과소 (2차) | D-M3-11 |
| Guza & Thornton (1981) | — · JGR | 경사 무관 setup ≈ 0.17·H₀ 비교 기준 | D-M3-11 |
| Gomes da Silva 등 (2023) | — · NHESS | Guza–Thornton setup 과소, Holman–Sallenger 식이 나음 (2차) | D-M3-11 |
| Holman & Sallenger (1985) | — | ξ 기반 setup 식 (2차) | D-M3-11 |
| Bowen | — | 쇄파대 setup 기울기 — 진단 비교 대상 | D-M3-11 |
| Packwood (1983) | "The influence of beach porosity on wave uprush and backwash" · Coastal Engineering 7 | Green–Ampt 형 swash 침투 식 (2차 인용) | D-M3-12 |
| Jamal, Simmonds, Magar & Pan (2010) | — · ICCE 32 | XBeach 에 Packwood 침투 적용 선례 (초록) | D-M3-12 |
| McCall (2012) | — · ICCE (XBeach groundwater) | 지하수 침투 · 침출 교환 식 (일부 확인) | D-M3-12 |
| McCall (2014) | — | 자갈 장벽 K > 0.01 m/s 부터 월파 영향 (2차) | D-M3-12 |
| Hammeken & Simons (2017) | — · ICCE | 침투가 바닥 응력을 늘리거나 줄임 — M4+ 재검토 (2차) | D-M3-12 |
| Raubenheimer, Guza & Elgar (1999) | "Tidal water table fluctuations in a sandy ocean beach" · WRR 35(8) | 지하수 모델 검증 근거 · 대수층 두께 둔감 (초록) | D-M3-12 |
| Brakenhoff, Ruessink et al. (2019) | — · JGR Earth Surface | 처오름 · 침투 + Boussinesq 지하수 — 같은 구조 선례 (초록) | D-M3-12 · D-M5-1 |
| Rawls, Brakensiek & Miller (1983) | — · J Hydraul Eng 109 (Green–Ampt 표) | 모래 습윤 전선 흡인 ψ ≈ 5 cm · 공극률 | D-M3-12 |
| Raubenheimer, Elgar & Guza (2004) | — · JGR 109 | swash c_f ≈ 0.03 · 쇄파대 c_f 0.0007~0.006 (초록) | D-M3-13 · D-M6-11 |
| Puleo & Holland (2001) | — · CE 43 | uprush 0.01 · backwash 0.04 맞춤 마찰 (2차 인용) | D-M3-13 · D-M6-7 |
| Hughes (1995) | — | uprush 마찰 ~0.1 | D-M3-13 |
| Erikson (2005) | CE 52:285, doi 10.1016/j.coastaleng.2004.12.001 | 맞춤 마찰값은 빠진 물리를 흡수 (2차) | D-M3-13 · D-M7-25 |
| Howe et al. (2019) | — · JMSE 7(10) 358 | swash 직접 전단 측정 c_f ≈ 0.004 → WC 낟알 k_s 근거 | D-M3-13 |
| Barnes, O'Donoghue, Alsina & Baldock (2009) | Coast. Eng. 56, 853–867 | uprush 마찰이 backwash 의 약 2 배 | D-M3-13 · D-M6-11 |
| Feddersen, Gallagher, Guza & Elgar (2003) | — · CE 48 | 쇄파대 c_d 는 형상 거칠기와 무관 (초록 · 수치 미확인) | D-M3-14 |
| Grant-Madsen 류 | — | 거칠기 기반 마찰 식 — 쇄파대엔 근거 약함 판정 | D-M3-14 |
| Feddersen & Trowbridge (2005) | — · JPO 35 | 쇄파대 c_d 가 Manning-Strickler 형태 (초록) | D-M3-14 |
| Feddersen (1998) | — | 쇄파대 c_d ≈ 바깥의 3 배 | D-M3-14 |
| Veit (1977) | — | 남캘리포니아 평균 마찰 0.01 (2차) | D-M3-14 |
| Lentz (CoOP) | — | 쇄파대 선형 c_d ≈ 바깥 10 배 | D-M3-14 |
| Strickler (1923) | — | 낟알 거칠기 n = d50^⅙/21.1 (2차 확인) | D-M3-14 |
| Conley & Inman (1994) | — | 침투 · 침출 환기 경계층 마찰 보정 (XBeach-G 경유) | D-M3-15 |
| SWASH 매뉴얼 | 모델 문서 | 마찰 선택지 목록 (2차) | D-M3-15 |
| Wilson (1989) 류 | — | sheet flow k_s ∝ θ·d50 — 후보 근거 (미조사) | D-M3-15 |
| — (Coastal Eng. 2022, S0378383922000436) | SWASH 현장 검증 · Coastal Eng. | 같은 계열 모델도 물가 setup 40% 과대 (초록 · 원문 차단) | D-M3-16 |
| Raubenheimer, Guza & Elgar (2001) | — · JGR 106 | 복사 응력 이론이 물가 setup 과소 (초록 · 원문 못 읽음) | D-M3-16 · D-M7-24 · D-M7-34 |
| Apotsos (2007) | — · MIT 학위논문 | roller + undertow 바닥 응력 넣으면 setup 정확 (초록) | D-M3-16 |
| Bacigaluppi, Ricchiuto & Bonneton (2019) | — · Water Waves 2, 207 · arXiv 1902.03021 | MS92 + NSW 쇄파 판정 비교 · MS92 덜 천수됨 | D-M3-17 · D-M7-37 |
| Tonelli & Petti (2009~2012) | — | 지역 쇄파 기준 ε > 0.8 · 종료 0.55~0.25 (Bacigaluppi 경유) | D-M3-17 · D-M7-31 · D-M7-41 |
| Kazolea & Ricchiuto (2018) | — · Ocean Modelling | 하이브리드 vs 와점성 격자 의존 — 와점성이 견고 | D-M3-17 · D-M7-3 · D-M7-37 |
| Hansen & Svendsen | — (1:32 setup 시험) | 쇄파 기준별 setup 비교 시험 (Bacigaluppi 경유) | D-M3-17 |
| Tissier, Bonneton, Marche, Chazel, Lannes (2012) | — · CE 67 | 기울기 · ∂η/∂t 기준 + bore Froude 종료 1.3 (원문 미확인) | D-M3-17 · D-M6-5 · D-M7-56 |
| Kazolea et al. (2014) | — · JCP | 쇄파 판정 γ 0.6 · φ 14°~33° (원문 미확인 · Bacigaluppi 경유) | D-M3-17 · D-M7-5 · D-M7-41 |
| — (Water 17(10) 1430, 2025) | "Enhanced hybrid" · Water | η/d > 0.8 은 급경사에서 쇄파대를 놓침 (초록) | D-M3-17 |
| FUNWAVE-TVD 문서 · 소스 | 모델 문서 "Wave Breaking, roller and undertow" (fengyanshi.github.io) · GitHub 소스 (`mod_global.F` · `init.F` · `breaker.F`) | Kennedy 와점성 식 · δ_b 1.2 · Cbrk 기본값 | D-M3-17 |
| Smit et al. (2013) | — · CE (SWASH HFA) | 쇄파 시작 ∂ζ/∂t > 0.6√(gh) · 지속 0.3 (2차 인용) | D-M3-18 |
| Kennedy et al. (2000) | JWPCOE 126(1):39 | 와점성 쇄파 모델 · 문턱 0.65 / 0.15 (2차 — 원문 미확인) | D-M3-18 · D-M7-30 · D-M7-37 |
| Schäffer, Madsen & Deigaard (1993) | — (MIKE 21 BW roller) | roller 쇄파 모델 — 후보 (미조사) | D-M3-18 · D-M7-38 |
| Choi, Shi, Malej & Smith (2018) | — · Ocean Modelling 131 | 실험 맞춤엔 C1 작게 · C2 크게 (0.45 · 0.35) | D-M3-19 · D-M7-56 |
| Svendsen (1984) | — | roller 면적 A = 0.9 H² — 범위 밖 | D-M3-19 |
| Roeber 계 | — | γ · φ_c 를 쇄파 형태로 고르는 기준 (원문 필요 · 미확인) | D-M3-20 |
| Nwogu · Zhang (2014) | — | TKE 1 방정식 와점성 — 다음 단계 후보 | D-M3-20 |
| Wei, Kirby, Grilli & Subramanya (1995) | — · JFM 294:71 | 완전비선형이 쇄파 근처 더 정확 (원문 미확인 · 2차) | D-M3-21 · D-M7-48 |
| Bonneton, Barthélemy, Chazel, Cienfuegos, Lannes, Marche, Tissier (2011) | — · JCP 230:1479 | 마지막 천수 단계엔 완전비선형 필요 (원문 미확인) | D-M3-21 · D-M6-5 · D-M7-56 |
| Filippini et al. (2016) | — · CE | 향상 Boussinesq 의 비선형 천수 성질 (원문 미확인) | D-M3-21 |
| Raubenheimer, Guza & Elgar (1996) | — · JGR 101(C11) | 쇄파대 γs 의 β/kh 의존 — 기대값 근거 약함 판정 (초록 · 계수 미확인) | D-M3-21 · D-M7-12 · D-M7-37 · D-M7-55 |
| Zhang et al. (2021) | — · arXiv 2104.00208 | Hs/h 는 kh 작을수록 커짐 (계수 없이 인용) | D-M3-21 · D-M7-12 |
| Postacchini et al. (2014) | — · Coastal Eng. 89, 99–105 | swash 소류사 MPM 형 · 약결합 충분 (원문 읽음 · 식 기호 깨짐) | D-M3-23 |
| Besio et al. (2003) | — | 수정 Meyer–Peter–Müller 식 (Postacchini 경유) | D-M3-23 |
| Soulsby & Whitehouse (1997) | — | 임계 Shields θc 식 (2차 — 강의노트 · SCHISM 코드) | D-M3-23 |
| Soulsby (1997) | *Dynamics of Marine Sands* · 실무 핸드북 | 침강속도 식 (2차) · 구현용 핸드북 | D-M3-23 |
| Zhu & Dodd (2015) | J. Fluid Mech. 762, 110–140 | 비결합은 침식 과대 (2차) | D-M3-23 · D-M3-25 · D-M7-26 |
| Fraccarollo & Capart (2002) | — (Louvain 실험) | 침식 바닥 댐 붕괴 벤치마크 후보 (2차) | D-M3-23 |
| Postacchini (2012) | — | 벤치마크 후보 출처 (2차) | D-M3-23 |
| Unreal Engine 소스 | 엔진 소스 — NiagaraFluids `Grid2D/ShallowWater` · WaterAdvanced `ShallowWaterRiverActor.cpp` · `NiagaraCommon.h` | Niagara Grid2D 대신 자체 RDG 결정 근거 | D-M3-4 |
| XBeach 매뉴얼 (연도 없음) | 소프트웨어 문서 — Boundary conditions > Sediment transport, 식 87–88 · 100–103 · 130 | 모래 경계 Neumann · 부유사 이류-확산 · Exner · C_eq 식 (원문 확인) | D-M3-24 |
| XBeach params.F90 (연도 없음) | 소스 코드 | tsfac 0.1 · Tsmin 0.5 s · cmax 0.1 기본값 (검색 요약, 원문 대조 전) | D-M3-25 |
| Soulsby–van Rijn (연도 없음) | — (XBeach 매뉴얼 식 100–103 경유) | 부유사 평형 농도 C_eq,s — u_rms · 쇄파 난류 항은 뺌 (2차 인용) | D-M3-25 |
| Soulsby (연도 없음) | — (D-M3-23 재인용) | 침강속도 0.036 m/s | D-M3-25 |
| Ahrens (연도 없음) | — (XBeach 매뉴얼의 침강속도 식) | 매뉴얼 쪽 침강속도 식 — 차이 확인 안 함 (2차 인용) | D-M3-25 |
| XBeach 예제 파일 (연도 없음) | 소프트웨어 예제 입력 | D90 0.3 mm 임시값 | D-M3-25 |

## E. 증발 · 건조

| 저자 (연도) | 제목 · 출처 | 쓰임 | 절 |
|---|---|---|---|
| Or, Lehmann, Shahraeeni, Shokri (2013) | "Advances in Soil Evaporation Physics — A Review" · Vadose Zone Journal 12(4) | 증발/건조, 논문 공백 메우기 (읽는 순서에만 등장) | 읽는 순서 (E1) · E1 |
| Lehmann, Assouline, Or (2008) | "Characteristic lengths affecting evaporative drying of porous media" · Physical Review E 77, 056309 | 1 단계 끝 = 특성 길이 L_C | E2 |
| van Genuchten (1980) | "A closed-form equation for predicting the hydraulic conductivity of unsaturated soils" · SSSAJ 44 | 수분 ↔ 흡입력 ↔ 투수계수 곡선 | E3 |
| Sherwood (1929) | "The Drying of Solids" · Ind. Eng. Chem. | 등속 / 감속 건조기 용어 출처 | E |
| Philip & de Vries (1957) | "Moisture movement in porous materials under temperature gradients" · Trans. AGU | 액체 + 수증기 + 열 결합 이론 토대 | E |
| Gardner (1958) | "Some steady-state solutions of the unsaturated moisture flow equation..." · Soil Science | 모세관 최대 공급률 원조 | E |
| Gardner & Hillel (1962) | "The relation of external evaporative conditions to the drying of soils" · JGR | 1 단계는 외부, 2 단계는 토양이 속도 결정 | E |
| Idso et al. (1974) | "The three stages of drying of a field soil" · SSSAJ | 3 단계 건조 — 게임에선 무시 | E |
| Hillel | *Introduction to Environmental Soil Physics* · 교재 | 토양물리 배경 교재 | E |
| Shokri, Lehmann, Vontobel, Or (2008) | "Drying front and water content dynamics during evaporation from sand delineated by neutron radiography" · WRR | 모래 건조 전선 중성자 촬영 — 시각 레퍼런스 | E |
| Shokri & Or (2011) | "What determines drying rates at the onset of diffusion controlled stage-2 evaporation in porous media?" · WRR | 1→2 단계 전환 시점 · 속도 | E |
| Shahraeeni, Lehmann, Or (2012) | "Coupling of evaporative fluxes from drying porous surfaces with air boundary layer" · WRR | 공기 경계층 결합 — sun · windFactor 근거 | E |
| Lehmann & Or (2009) | "Evaporation and capillary coupling across vertical textural contrasts in porous media" · PRE | 입도 다른 층이 겹칠 때 증발 | E |
| Richards (1931) | "Capillary conduction of liquids through porous mediums" · Physics 1 | Richards 방정식 — 불포화 흐름 PDE | E |
| Brooks & Corey (1964) | "Hydraulic properties of porous media" · CSU Hydrology Paper 3 | 단순 멱함수 보유 곡선 — 게임용 후보 | E |
| Mualem (1976) | "A new model for predicting the hydraulic conductivity of unsaturated porous media" · WRR | van Genuchten 과 짝인 투수 모델 | E |

## F. 해변 지하수면 · swash 침투

| 저자 (연도) | 제목 · 출처 | 쓰임 | 절 |
|---|---|---|---|
| Horn (2002) | "Beach groundwater dynamics" · Geomorphology 48 | 해변 지하수면 (읽는 순서에만 등장 · F절 검증 덜 됨) | 읽는 순서 (F1) · F1 |
| Butt, Russell, Turner (2001) | "The influence of swash infiltration–exfiltration on beach face sediment transport: onshore or offshore?" · Coastal Engineering | 스며들면 퇴적, 배어나오면 침식 메커니즘 (서지 검증 덜 된 절) | F1 · D-M6-9 |
| Horn (2006) | "Measurements and modelling of beach groundwater flow in the swash-zone: a review" · Continental Shelf Research 26 | swash 지하수 리뷰 — F1 후속 (서지 검증 덜 된 절) | F2 |
| Grant (1948) | "Influence of the water table on beach aggradation and degradation" · J. Marine Research | exit point 개념 원조 (서지 검증 덜 된 절) | F |
| Nielsen (1990) | "Tidal dynamics of the water table in beaches" · WRR 26(9) | 지하수면 진동 비대칭 → 초과높이 (서지 검증 덜 된 절) | F · D-M7-37 |
| Turner (1993) | "Water table outcropping on macro-tidal beaches: A simulation model" · Marine Geology | 지하수면 노출 지점 모델 (서지 검증 덜 된 절) | F · D-M7-20 · D-M7-37 |
| Turner, Coates, Acworth (1997) | "Tides, waves and the super-elevation of groundwater at the coast" · J. Coastal Research 13(1) | super-elevation 원인 (서지 검증 덜 된 절) | F |
| Baird & Horn (1996) | "Monitoring and modelling groundwater behaviour in sandy beaches" · J. Coastal Research | 해변 지하수 관측 + 모델 (서지 검증 덜 된 절) | F |
| Li, Barry, Parlange, Pattiaratchi (1997) | "Beach water table fluctuations due to wave run-up: Capillarity effects" · WRR 33(5) | 모세관 효과 포함 지하수면 변동 (서지 검증 덜 된 절) | F |
| Li & Barry (2000) | "Wave-induced beach groundwater flow" · Advances in Water Resources | 파랑 유도 지하수 흐름 (서지 검증 덜 된 절) | F |
| Nielsen & Perrochet (2000) | "Watertable dynamics under capillary fringes: experiments and modelling" · Advances in Water Resources | 모세관 상승대 (서지 검증 덜 된 절) | F |
| Cartwright, Baldock, Nielsen 등 (2006) | "Swash-aquifer interaction in the vicinity of the water table exit point on a sandy beach" · JGR Oceans | exit point 주변 swash-대수층 상호작용 (서지 검증 덜 된 절) | F · D-M7-20 |
| Elfrink & Baldock (2002) | "Hydrodynamics and sediment transport in the swash zone: a review and perspectives" · Coastal Engineering | swash zone 종합 리뷰 (서지 검증 덜 된 절) | F |
| Turner & Leatherman (1997) | "Beach dewatering as a 'soft' engineering solution to coastal erosion: A history and critical review" · J. Coastal Research | beach dewatering — 메커니즘의 실무 검증 (서지 검증 덜 된 절) | F |
| Werner & Fink (1993) | "Beach cusps as self-organized patterns" · Science | beach cusp 자기조직화 — 선택 (서지 검증 덜 된 절) | F |
| Coco & Murray (2007) | "Patterns in the sand: from forcing templates to self-organization" · Geomorphology | 해변 패턴 리뷰 — 선택 (서지 검증 덜 된 절) | F |

## G. 파도

| 저자 (연도) | 제목 · 출처 | 쓰임 | 절 |
|---|---|---|---|
| Hasselmann et al. (1973) | "Measurements of wind-wave growth and swell decay during the Joint North Sea Wave Project (JONSWAP)" · Deutsche Hydrographische Zeitschrift, Ergänzungsheft Reihe A(8), Nr. 12 | JONSWAP 스펙트럼 식 · γ 원전 | G-1 |
| Pierson & Moskowitz (1964) | "A proposed spectral form for fully developed wind seas..." · JGR 69 | 완전발달 스펙트럼 (γ=1 기준선) · 첨두 주기 | G-1 |
| Hunt (1959) | "Design of seawalls and breakwaters" · ASCE J. Waterways & Harbors | 단순 처오름 공식 → 수평 도달거리 | G-4 |
| Shields (1936) | — | 모래 이동 한계 (Shields 수) | G-5 |
| Wright & Short (1984) | — · Marine Geology 56 | 해빈 상태 모델 | G-5b · I-1 · D-M7-10 · D-M7-45 |
| Hoefel & Elgar (2003) | "Wave-induced sediment transport and sandbar migration" · Science 299 | 가속도 왜도가 사주를 육지로 민다 | G-5b · D-M6-1 |
| Gallagher, Elgar, Guza (1998) | "Observations of sand bar evolution on a natural beach" · JGR | undertow 에 의한 바다 방향 이동 | G-5b · D-M7-39 |
| Dean (1991) | — · J. Coastal Research | 평형 프로파일 · Dean 수 | G-5b |
| Roelvink et al. (2009) | "Modelling storm impacts on beaches, dunes and barrier islands" · Coastal Engineering | XBeach 폭풍 침식 모델 | G-5b · D-M3-24 · D-M4-11 |
| WAVEWATCH III | 해양 파랑 모델 | 이봉 스펙트럼 방식의 실무 선례 | G-6c |
| Surfline · Windy | 서핑 예보 사이트 | 봉우리별 너울 표시 — 이봉 스펙트럼 예 | G-6c |
| Horvath (2015) | "Empirical Directional Wave Spectra for Computer Graphics" · DigiPro 2015 | 해양 스펙트럼을 CG 에 쓰는 법 — 구현 출발점 | G-7 |
| Holthuijsen (2007) | *Waves in Oceanic and Coastal Waters* · Cambridge Univ. Press (교재) | 스펙트럼 · 통계 · 천해 변형 교재 | G-7 |
| Longuet-Higgins (1952) | "On the statistical distribution of the heights of sea waves" · J. Marine Research 11 | 파고 Rayleigh 분포 | G-7 |
| Ochi & Hubble (1976) | "Six-parameter wave spectra" · ICCE | 이봉 스펙트럼 고전 — swellFraction 근거 | G-7 |
| Tessendorf | "Simulating Ocean Water" | FFT 스펙트럼 — UE5 Water 의 뿌리 | G-7 |
| Phillips (1958) | "The equilibrium range in the spectrum of wind-generated waves" · JFM 4 | f⁻⁵ 꼬리 출처 | G-7 |
| Kitaigorodskii (1962) | — | 스펙트럼 차원해석 · 상사이론 바탕 | G-7 |
| Donelan, Hamilton, Hui (1985) | "Directional spectra of wind-generated waves" · Phil. Trans. R. Soc. A 315 | f⁻⁴ 꼬리 반론 + 방향 분산 | G-7 · D-M7-50 |
| Munk (1949) | "Surf beats" · Trans. AGU 30 | surf beat 최초 관측 | G-7 |
| Tucker (1950) | — · Proc. R. Soc. A | surf beat 최초 관측 | G-7 |
| Longuet-Higgins (1975) | — · JGR 80 | 주기-진폭 결합분포 | G-7 |
| Torsethaugen & Haver (2004) | "Simplified double peak spectral model for ocean waves" · ISOPE | 이봉 스펙트럼 해양공학 표준 | G-7 |
| Guedes Soares (1984) | "Representation of double-peaked sea wave spectra" · Ocean Engineering 11 | 이봉 표현법 | G-7 |
| Bouws, Günther, Rosenthal, Vincent (1985) | "Similarity of the wind wave spectrum in finite depth water" · JGR 90 | TMA 스펙트럼 — 경계는 JONSWAP 으로 충분 판단 | G-7 |
| Mitsuyasu et al. (1975) | "Observations of the directional spectrum of ocean waves using a cloverleaf buoy" · JPO 5 | cos^2s 방향 분산 함수 | G-7 · D-M7-50 |
| Battjes (1974) | "Surf similarity" · ICCE | Iribarren 수 · 쇄파 유형 분류 | G-7b · D-M7-4 |
| Snodgrass, Groves, Hasselmann, Miller, Munk, Powers (1966) | "Propagation of ocean swell across the Pacific" · Phil. Trans. R. Soc. | 너울 분산 정렬 실증 | G-7b |
| Munk et al. (1963) | "Directional recording of swell from distant storms" · Phil. Trans. R. Soc. | 먼 폭풍 너울 관측 선행 연구 | G-7b |
| Coastal Engineering Manual (CEM) | US Army Corps · 매뉴얼 (무료 공개) | 파랑역학 공식 모음 | G-7b |
| Goda (2010) | *Random Seas and Design of Maritime Structures*, 3rd ed. | 해안공학 실무 표준서 | G-7b · D-M7-4 |
| Young (1999) | *Wind Generated Ocean Waves* | 파랑 생성 전문서 | G-7b |
| Komar | *Beach Processes and Sedimentation* | 해변 과정 표준 교재 | G-7b |
| Yuksel, House, Keyser (2007) | "Wave Particles" · SIGGRAPH | 장애물 주변 반사 · 회절을 싸게 | G-8 |
| Thürey, Müller-Fischer, Schirm, Gross (2007) | "Real-time Breaking Waves for Shallow Water Simulations" · Pacific Graphics | 얕은 물 + 부서지는 파도 | G-8 |
| Jeschke & Wojtan (2017) | "Water Wave Packets" · SIGGRAPH | 현대적 파동 표현 | G-8 |
| Jeschke et al. (2018) | "Water Surface Wavelets" · SIGGRAPH | Wave Packets 후속 | G-8 · D-M7-52 |
| Chentanez & Müller (2010) | "Real-time Eulerian water simulation using a restricted tall cell grid" · SIGGRAPH | 실시간 3D 물 | G-8 |
| Canabal et al. (2016) | "Dispersion Kernels for Water Wave Simulation" · SIGGRAPH Asia | 분산 관계 커널 | G-8 |

## H. 풍성 모래 이동 · 입도

| 저자 (연도) | 제목 · 출처 | 쓰임 | 절 |
|---|---|---|---|
| Kok, Parteli, Michaels, Karam (2012) | "The physics of wind-blown sand and dust", Reports on Progress in Physics 75 | 풍성 이동 현대 종합 리뷰 | H |
| Kawamura (1951) | — | q ∝ u*³ 이동량식 계수 보정 (지수는 그대로) | H-1 |
| Owen (1964) | — | q ∝ u*³ 이동량식 계수 보정 | H-1 |
| Lettau (1978) | — | q ∝ u*³ 이동량식 계수 보정 | H-1 |
| Sørensen (2004) | — | q ∝ u*³ 이동량식 계수 보정 | H-1 |
| Hotta, Kubota, Katori, Horikawa (1984) | "Sand transport by wind on a wet sand surface", ICCE | 젖은 표면 임계 마찰속도 — W 게이트의 표준 참조 | H-2 |
| McKenna Neuman & Nickling (1989) | Canadian J. Soil Science | 모세관수의 비산 억제 이론 + 풍동실험 | H-2 |
| Belly (1964) | "Sand movement by wind", US Army CERC (기술 보고서) | 수분과 풍성 이동 고전 | H-2 |
| Namikas & Sherman (1995) | — | 수분 · 풍성 이동 리뷰 | H-2 |
| Wiggs, Baird, Atherton (2004) | — | 해변 수분과 비산 (F절에 이미 있는 것 재인용) | H-2 |
| Darke & McKenna Neuman (2008) | — | 해변 수분과 비산 (F절에 이미 있는 것 재인용) | H-2 |
| Bauer & Davidson-Arnott (2003) | "A general framework for modeling sediment supply to coastal dunes including wind angle, beach geometry and fetch effects", Geomorphology | 해변 fetch 효과 표준 프레임워크 — 바람 방향이 세기만큼 중요 | H-3 |
| Sherman, Jackson, Namikas, Wang (1998) | "Wind-blown sand on beaches: an evaluation of models", Geomorphology | 사막용 공식은 해변에서 과대예측한다는 실측 검증 | H-3 |
| Nickling & Davidson-Arnott (1990) | — | 해변 풍성작용 리뷰 | H-3 |
| Anderson (1987) | "A theoretical model for aeolian impact ripples", Sedimentology | 풍성 리플 현대 이론 — 마른 곳 표시기 | H-4 |
| Pye & Tsoar (2009) | *Aeolian Sand and Sand Dunes* (책) | 사구 현대 표준서 | H-4 |
| Durán, Claudin, Andreotti (2011) | Aeolian Research | 리플 · 사구 이론 리뷰 | H-4 |
| Paris, Peytavie, Guérin, Argudo, Galin (2019) | "Desertscape Simulation", CGF (Pacific Graphics) | 현대 GPU 사구 시뮬 — 그래픽스 표준 | H-5 |
| Onoue & Nishita (2000/2003) | "dunes with wind-ripples" / "Virtual sandbox" | 하이트필드 + 바람 초기 연구 | H-5 |
| Beneš & Roa (2004) | "Simulating desert scenery", WSCG | 사막 지형 그래픽스 참고 | H-5 |
| Bascom (1951) | "The relationship between sand size and beach face slope", Trans. AGU 32 | 입도 ↔ 해빈면 경사 고전 | H-6 |
| Folk & Ward (1957) | "Brazos River bar...", J. Sed. Petrology 27 | 입도 분포 통계 표준 (평균 · 분급도 · 왜도 · 첨도, φ 단위) | H-6 |
| McLaren & Bowles (1985) | J. Sed. Petrology | 이동이 입도 분포를 어떻게 바꾸는가 | H-6 |
| Short & Brander (1999) | *Handbook of Beach and Shoreface Morphodynamics* (책) | 구역별 입도 · 해빈 형태 종합 | H-6 · D-M7-54 |

## I. 조석

| 저자 (연도) | 제목 · 출처 | 쓰임 | 절 |
|---|---|---|---|
| Pugh, D.T. (1987) | *Tides, Surges and Mean Sea-Level*, Wiley (책, 저자 PDF 무료 공개) | 조석 표준 입문서 — 조화분해 · 폭풍해일 | I-1 |
| Pugh & Woodworth (2014) | *Sea-Level Science* (책, Pugh 1987 개정판) | 조석 교재 개정판 | I-1 |
| Masselink & Short (1993) | "The effect of tide range on beach morphodynamics and morphology: a conceptual beach model", J. Coastal Research | 상대조차 RTR 지표 → 지역 프리셋 | I-1 |
| Newton (1687) | Principia | 평형조석론 — 실제 조석은 못 맞춤 (계보) | I-2 |
| Laplace (1775~76) | — | 조석 동역학 이론 — 강제 진동 파동 (계보) | I-2 |
| Kelvin (1867~) | — | 조화분해 도입 + 기계식 조석 예보기 (계보) | I-2 |
| Darwin, G.H. (1883, 1898) | — | 분조 명명법 (M2 · S2 · K1 · O1) | I-2 |
| Doodson (1921) | Proc. Roy. Soc. A | 조석 기전력 조화 전개, 388 개 분조 | I-2 |
| Resio & Westerink (2008) | "Modeling the physics of storm surges", Physics Today | 폭풍해일 개관 | I-6 |
| Flather (2001) | "Storm surges", Encyclopedia of Ocean Sciences | 폭풍해일 참고 | I-6 |
| Short (1991) | "Macro-meso tidal beach morphodynamics", J. Coastal Research | Masselink & Short 1993 의 배경 | I-8 |
| Cartwright (1999) | *Tides: A Scientific History* (책) | 조석 역사와 이론 | I-8 |
| Pawlowicz, Beardsley, Lentz (2002) | "T_TIDE", Computers & Geosciences 28 (코드) | 조화분해 표준 코드 | I-8 |
| Egbert & Erofeeva (2002) | TPXO (전지구 조석 모델 · 데이터) | 전지구 조석 모델 참고 | I-8 |
| Doodson & Warburg (1941) | *Admiralty Manual of Tides* (책) | 조석 실무 고전 | I-8 |

## J. 구조 안정성

| 저자 (연도) | 제목 · 출처 | 쓰임 | 절 |
|---|---|---|---|
| Fellenius (1936) | — | 절편법 원조 — 단순 · 보수적 | J-4 |
| Janbu / Spencer / Morgenstern-Price (연도 없음) | — | 더 엄밀한 절편법 (이름만 언급) | J-4 |
| Greenhill (1881) | — | 자기 무게 기둥 좌굴 — h ∝ R^(2/3) 의 출처 | J-7 |
| Craig (연도 없음) | *Craig's Soil Mechanics* (교재) | 사면 안정 장 — 교재 하나면 충분 | J-11 |
| Das (연도 없음) | *Principles of Geotechnical Engineering* (교재) | 사면 안정 장 — 대체 교재 | J-11 |
| Taylor (1948) | *Fundamentals of Soil Mechanics* (책) | 사면 안정 | J-11 |
| Duncan & Wright (연도 없음) | *Soil Strength and Slope Stability* (책) | 사면 안정 현대 표준서 | J-11 |
| Whiting, Ochsendorf, Durand (2009) | "Procedural modeling of structurally-sound masonry buildings", SIGGRAPH Asia | 구조적으로 성립하는 조적조 생성 | J-11 |
| Whiting et al. (2012) | "Structural optimization of 3D masonry buildings" | 위 논문 후속 | J-11 |
| Block & Ochsendorf (2007) | "Thrust network analysis" | 압축만으로 버티는 형태 찾기 — 도해정역학 3D 확장 | J-11 |
| Deuss et al. (2014) | "Assembling self-supporting structures", SIGGRAPH Asia | 자립 구조물 조립 순서 | J-11 |

## K. 압축 구조 — 조적조 역학

| 저자 (연도) | 제목 · 출처 | 쓰임 | 절 |
|---|---|---|---|
| Heyman, J. (1995) | *The Stone Skeleton: Structural Engineering of Masonry Architecture* (책) | 조적조 이론 · Couplet-Heyman 최소 두께 t/R ≈ 0.106 검증값 | K-1 |
| Robert Hooke (1675) | — (애너그램으로 발표) | 늘어진 사슬을 뒤집으면 아치 — 현수선 최적 형태 | K-3 |
| Culmann (1866), Cremona, Maxwell | — | 도해정역학 — 게임 UI 여지 | K-7 |
| Schek (1974) | — | Force density method | K-7 |
| Panozzo, Block, Sorkine-Hornung (2013) | "Designing Unreinforced Masonry Models", SIGGRAPH | 대화형 조적조 설계 | K-8 |
| Vouga, Höbinger, Wallner, Pottmann (2012) | "Design of self-supporting surfaces", SIGGRAPH | 자립 곡면 | K-8 |
| de Goes, Alliez, Owhadi, Desbrun (2013) | "On the equilibrium of simplicial masonry structures", SIGGRAPH | 조적 구조 평형 해석 | K-8 |
| Ted Siebert (연도 없음) | *The Art of Sandcastling* (실무 가이드 책) | 실제 모래조각 기법 → 게임 동사 목록 | K-9 |

## L. 렌더링

| 저자 (연도) | 제목 · 출처 | 쓰임 | 절 |
|---|---|---|---|
| Cook & Torrance (1982) | — | 미세면 모델 고전 | L-1 |
| Walter et al. (2007) | "Microfacet models for refraction through rough surfaces", EGSR | GGX | L-1 |
| Karis (2013) | "Real Shading in Unreal Engine 4" (발표 · 기술 문서) | UE PBR 기준 문서 — 실무는 이것 하나 | L-1 |
| Burley (2012) | "Physically-based shading at Disney" | Disney BRDF | L-1 |
| Lekner & Dorf (1988) | Applied Optics 27, 1278 | 얇은 물막 모델 A_wet 식 — 채널별 어두워짐 (구조만 확인, 계수는 원문 대조 필요) | L-3 ① · D-M5-1 |
| Twomey, Bohren, Mergenthaler (1986) | "Reflectance and albedo differences between wet and dry surfaces", Applied Optics | 전방 산란 → 흡수 증가로 젖으면 어두워짐 | L-3 ① · D-M5-1 |
| Nakamae, Kaneda, Okamoto, Nishita (1990) | "A lighting model aiming at drive simulators", SIGGRAPH | 젖은 노면 렌더링 고전 | L-3 ① |
| Ångström (1925) | — | 알갱이 층 위 얇은 물막 모델의 출발 | L-3 ①-a · D-M5-1 |
| Zhang & Voss (2006) | Applied Optics | 젖은 · 잠긴 입자층 BRDF 실측 — 이론은 각도 분포 못 맞춤 | L-3 ①-a · D-M5-1 |
| Nolet et al. (2014) | Sensors (PMC4226492) | 해변 모래 실측 — W 곡선은 처음 급락 후 평탄, 포화 ~32 % | L-3 ①-a · D-M7-23 |
| Ihmsen et al. (2012) | "Unified Spray, Foam and Air Bubbles for Particle-Based Fluids", The Visual Computer | 포말 · 거품 · 물보라 | L-3 ③ |
| Jakob, Hašan, Yan et al. (2014) | "Discrete stochastic microfacet models", SIGGRAPH | 알갱이 반짝임 이론 | L-4 |
| Yan et al. (2014) | "Rendering glints on high-resolution normal-mapped specular surfaces", SIGGRAPH | 반짝임 (glint) 렌더링 | L-4 |
| Zirr & Kaplanyan (2016) | "Real-time rendering of procedural multiscale materials", i3D | 반짝임 실시간 기법 | L-4 |
| Wyman & Davis (2006) | "Interactive image-space techniques for approximating caustics", i3D | 코스틱 출발점 | L-4 |
| Bruneton & Neyret (2008) | — (UE5 Sky Atmosphere 가 구현한 방식) | 하늘 · 대기 — UE5 에 맡김 | L-4 |
| Preetham, Shirley, Smits (1999) | — | 하늘 모델 이론 참고 | L-4 |
| Hosek & Wilkie (2012) | — | 하늘 모델 이론 참고 | L-4 |
| Iben & O'Brien (2006) | "Generating Surface Crack Patterns", SCA (확장판 TVCG) | 마른 진흙 균열 — 갯벌 · 붕괴 예고 연출용 | L-4 |
| Bruneton, Neyret, Holzschuch (2010) | "Real-time realistic ocean lighting using seamless transitions from geometry to BRDF", EG | 먼바다 물 표면 스케일 전환 | L-4 |
| Tessendorf (연도 없음) | "Simulating Ocean Water" | 먼바다 물 표면 — UE5 Water 의 뿌리 (G-8 에도) | L-4 |

## M. 소리

| 저자 (연도) | 제목 · 출처 | 쓰임 | 절 |
|---|---|---|---|
| Andy Farnell (2010) | *Designing Sound*, MIT Press (책) | 절차적 오디오 표준 교재 — 바람 · 물 · 발소리 | M-6 |
| Curtis Roads (2001) | *Microsound* (책) | granular synthesis 표준서 | M-6 |
| Perry Cook (2002) | *Real Sound Synthesis for Interactive Applications* (책) | 물리 모델링 기반 합성 | M-6 |
| van den Doel, Kry, Pai (2001) | "FoleyAutomatic", SIGGRAPH | 물리 시뮬 → 소리의 고전 | M-6 |
| Zheng & James (2009) | "Harmonic fluids", SIGGRAPH | 기포 진동으로 물소리 합성 | M-6 |
| Moss, Yeh, Hong, Lin, Manocha (2010) | "Sounding liquids: Automatic sound synthesis from fluid simulation", TOG 29(3) | 유체 시뮬에서 소리 자동 생성 | M-6 |
| Zheng & James (2010) | "Rigid-body fracture sound with precomputed soundbanks", SIGGRAPH | 파괴음 | M-6 |

## D-M4. 격자 ↔ 입자 결합

| 저자 (연도) | 제목 · 출처 | 쓰임 | 절 |
|---|---|---|---|
| Mahaffey (2018) | "A coupled hydrodynamic and discrete element method for modelling flash flood debris" · PhD thesis, Newcastle Univ., hdl 10443/4208 | 물체 힘을 운동량 원리로 유도, 경험 항력 계수 없음 (초록만 · 본문 미독) | D-M4-1 |
| Xiong, Liang, Tong, Zheng, Wang (2022) | IAHR World Congress, doi 10.3850/IAHR-39WC252171192022121 | 2D SWE (GPU) + 3D DEM 양방향, 반작용을 SWE 원천 항으로 (초록만) | D-M4-1 |
| Nandasena, Paris, Tanaka (2011) | "Numerical assessment of boulder transport by the 2004 Indian ocean tsunami in Lhok Nga" · Marine Geology 281, 70–84 | 잠긴 물체 항력 · 양력 · 관성 · 마찰 식, 힘 항만 가져옴 (원문 확인) | D-M4-2 |
| Nott (1997, 2003) | — | 직사각 바위 C_d 1.95 · C_l 0.178 출처, 구 입자엔 안 씀 (Nandasena 경유 2차 인용) | D-M4-2 |
| Kennedy 외 (2020) | — | Nott 문턱 식 비판 → 문턱 식은 안 씀 (△ 초록 · 요약) | D-M4-2 |
| Kajikawa 외 (연도 미기재) | — | 2D SWE + 말굽 와류 견인력 보정, 세굴 과소 — 깊이 평균 한계 (초록만) | D-M4-3 |
| Santana & Escobar-Vargas (2019) | IAHR 2019 | 2차류 매개변수화를 3D sedFoam 으로 보정 — 한계 참고 (초록만) | D-M4-3 |
| River Flow 2010 (저자 미기재) | River Flow 2010 (학회) | 깊이 평균 모델의 말굽 와류는 임시방편뿐 (초록만) | D-M4-3 |
| Leach & Marais (연도 미기재) | — | 입자 ↔ 높이장 실시간 GPU LOD, 부피 보존 전환 원칙 (초록만) | D-M4-4 |
| Zhu 외 (2021) | Shallow Sand Equations · IEEE TVCG | 희박층 / 조밀층 높이장 — 격자 · 입자 분업 방향 확인 (초록만) | D-M4-4 |
| Su 외 (2023) | SIGGRAPH | 모래 + 물 높이장 — 같은 방향 참고 (초록만) | D-M4-4 |
| 사구 절벽 축소 실험 (NSF par 10502704, 저자 미기재) | NSF PAR 10502704 | backwash 때 위로 향하는 공극수압 경사 → 침식 기작 | D-M4-5 |
| Lobovský, Botia-Vera, Castellana, Mas-Soler, Souto-Iglesias (2014) | J. Fluids Struct. 48, 407–434, arXiv 1308.0115 | 댐 붕괴 벽 충격 압력 — T4 하중 대조 자료 (앞부분 원문 확인, 결과 표는 요약) | D-M4-6 |
| Ramsden (1996) | JWPCOE 122(3) 134–141 | bore 벽 힘 = 동적 첨두 F1 + 준정적 F2 (원문 못 봄 · 후속 ICCE 발췌 △) | D-M4-6 |
| Morrison (2013) | *An Introduction to Fluid Mechanics*, CUP, 식 8.83 (MTU 강의 자료 "Data Correlation for Sphere Drag") | 구 항력 Cd(Re) 상관식 그대로 사용 (△, 상관식 형태 확인) | D-M4-7 |
| Müller (2008) | 계층 PBD | 고정 메시 전제라 접촉망엔 부적합 | D-M4-9 |
| MGPBD (2025) | — | 고정 메시 전제라 접촉망엔 부적합 | D-M4-9 |
| Wang–Servin (연도 미기재, C7) | — | "PGS 는 확산적으로 다가간다" — 블록 조기 종료 기각 근거 | D-M4-9 |
| ISSMGE 해안 정사각 구조물 단파 세굴 실험 (저자 미기재) | ISSMGE | drawdown + 공극압 · 유효응력 감소가 주 세굴 기작 (초록 · 요약) | D-M4-11 |
| Tonkin 외 (2003) | — | 구조물 둘레 세굴 기작 (2차 인용) | D-M4-11 |
| Yeh 외 (2001) | — | 구조물 둘레 세굴 기작 (2차 인용) | D-M4-11 |
| Sumer 외 (1992) | — | 쇄파 원기둥 세굴은 비쇄파의 ~2.4 배 (2차 인용) | D-M4-11 |
| ICCE 2014 XBeach revetment 세굴 논문 (저자 미기재) | ICCE 2014, journals.tdl.org/icce/article/view/7502 | XBeach 가 revetment 앞 세굴공을 못 냄 — 알려진 한계 (초록 · 요약) | D-M4-11 |
| TU Delft MSc (2011, 저자 미기재) | TU Delft MSc 논문 | revetment 위 침식 과소예측 (요약) | D-M4-11 |
| Erikson, Larson & Hanson (2007) | Marine Geology 245, 1–19, doi 10.1016/j.margeo.2007.04.006 | 노치 깊이 · 인장강도 0.74–2.05 kPa · 보 붕괴 — 결합 강도 검산 (원문 확인) | D-M4-12 |
| Pierrat & Caram (연도 미기재) | — | 인장강도 식 (Erikson 2007 경유 2차 인용) | D-M4-12 |
| Yumer 외 (2014) | ICCE 2014 초록 | 노치 뒤 보 붕괴, 포화 시 액상화 · 물 빠지면 강도 회복 (초록 확인) | D-M4-12 |
| XBeach 매뉴얼 (문서) | 소프트웨어 문서 · xbeach.readthedocs.io/en/latest/xbeach_manual.html | avalanching wetslp/dryslp · k_b 식 30–34 · 92 · 105 · T_s 식 87–88 · Neumann 경계 (본문 확인) | D-M4-12 |
| UNSAT2018 #346 (저자 미기재) | UNSAT2018 (학회) | 포화 → 겉보기 점착 0, cohesion(W) 과포화 끝과 일치 (△) | D-M4-12 |
| Berglund & Servin (2019/2020) | agxTerrain Tech report v1.01 · Algoryx, algoryx.se/download/agxTerrain_tech_report.pdf | 멈춘 입자 → solid 환원 조건 (접촉 속도 · delay time) — T5 판정 근거 (확인) | D-M4-13 |
| AGX API `TerrainProperties` | 소프트웨어 문서 (API) | merge 속도 문턱 · merge rate · 즉시 병합 (△ 스니펫만) | D-M4-13 |
| Holz, Azimi, Teichmann, Mercier (2013) | ISARC | 병합 기준 없음, "가능한 빨리 병합" 만 (확인) | D-M4-13 |
| Holz, Beer, Kuhlen (2009) | VRIPHYS | 입자 ↔ 높이장 병합 기준 미확인 (초록만) | D-M4-13 |

## D-M5. 해변 표면 수분

| 저자 (연도) | 제목 · 출처 | 쓰임 | 절 |
|---|---|---|---|
| Carsel & Parrish (1988) | WRR 24(5) 755–769 | sand van Genuchten 매개변수 → θ_eq(z) (서지 확인 · 값은 2차 표, 원표 미열람) | D-M5-1 |
| Namikas et al. (2010) | Geomorphology, doi 10.1016/j.geomorph.2009.07.011 | 표면 수분 구역 포화 > 25 % · 중간 · 건조 < 5 % (초록 확인) | D-M5-1 |
| Schmutz & Namikas (2013) | ESPL | 표면 수분 30–100 분 지연 → τ_dry ≥ 30 분 하한 (초록 확인) | D-M5-1 |
| Lobell & Asner (2002) | SSSAJ 66, 722 | 반사율 지수 감소, 가시광은 낮은 수분에서 포화 (초록 확인 · 계수 미확인) | D-M5-1 |

## D-M6. 스워시 육지쪽 수송

| 저자 (연도) | 제목 · 출처 | 쓰임 | 절 |
|---|---|---|---|
| Nielsen (2002) | Coast. Eng. 45(1) 53–60, DOI 10.1016/S0378-3839(01)00036-9 | 급가속 오름물 전단 위상 앞섬을 MPM 에 (서지 확인 · 초록 2차) | D-M6-1 |
| Puleo et al. (2003) | JGR 108(C11) 3350 | Bailard 부유사 + 가속 항 k_a — 오차 커서 안 씀 (본문 확인) | D-M6-1 |
| Nielsen (2006) | Coast. Eng. 53(9) 749–758 | 최적 위상 앞섬 φτ = 51° (초록 확인) | D-M6-1 |
| Chen et al. (2017) | PLoS ONE | u* = U 와 dU/dt 의 합 서술, D 크면 φ 비현실적 (2차 서술) | D-M6-1 |
| Othman et al. (2014) | ICCE 2014 | 댐 붕괴 실험에서 Nielsen 2002 예측 나쁨 (△ 본문) | D-M6-1 |
| van Rooijen, Reniers, van Thiel de Vries, Blenkinsopp, McCall (2012) | "Modeling swash zone sediment transport at Truc Vert beach" · ICCE 2012, icce-ojs-tamu.tdl.org/icce/article/view/6816 | Nielsen u* 식 · 가속도 이동 평균 · φ_t 28° · k_b · Truc Vert 기준값 (본문 확인) | D-M6-2 |
| Swart (1974) | — | 마찰계수 f_2.5 식 (van Rooijen 경유 2차 인용) | D-M6-2 |
| Fredsøe & Deigaard (1992) | — | 소류사 경사 보정 tan φ 0.3 (2차 인용) | D-M6-2 |
| Galappatti & Vreugdenhil (연도 미기재) | — | 부유사 적응 시간 식 (2차 인용) | D-M6-2 |
| Roelvink & Stive (1989) | — | Bagnold 형 c_eq · k_b 바닥 감쇠 식 (원문 미열람) | D-M6-2 |
| Reniers et al. (submitted / 2013) | 난류 균형 | bore 난류 k_b 생성 · 지수 감쇠 (원문 미열람) | D-M6-2 |
| Battjes (1975) | — | k̄_s = (D_r/ρ)^{2/3} (XBeach 매뉴얼 경유 2차 인용) | D-M6-3 |
| XBeach input_parameters (문서) | 소프트웨어 문서 · xbeach.readthedocs.io/en/latest/input_parameters.html | 기본값 표 (eps · wetslp · maxbrsteep 등), 얇은 물 소류사 문턱 없음 (확인) | D-M6-4 |
| Blenkinsopp et al. (2011) | Coast. Eng. 58(1) 28–44 | swash 사건당 순수송 O(±1 kg/m), 방향 자주 바뀜 (초록 확인) | D-M6-4 |
| Hibberd & Peregrine (1979) | — | bore 처오름 (2차 인용) | D-M6-5 |
| Kobayashi (1989) | — | 주기 쇄파 NSWE (2차 인용) | D-M6-5 |
| Bonneton (2007) | Ocean Eng. 34(10) 1459–1471, DOI 10.1016/j.oceaneng.2006.09.002 | 1D NSWE 충격파 소산 식 — 검증용 (초록 2차 · 원문 미확보) | D-M6-5 · D-M7-55 |
| Brocchini & Dodd (2008) | JWPCOE 134(2):104 | NSW 충격파 포착의 쇄파 소산 재현 (2차 인용) | D-M6-5 · D-M7-42 |
| Marche (2007) | — | NSW 충격파 포착의 쇄파 소산 재현 (2차 인용) | D-M6-5 |
| Twente MSc (2020, 저자 미기재) | Twente MSc 논문 | Reniers 난류 균형 "지수 감쇠" 서술만 — L_mix = h 는 가정 (△ 요약) | D-M6-6 |
| TU Delft · Twente MSc 논문 (저자 · 연도 미기재) | MSc 논문 | nonh XBeach 에 bore 난류 넣어도 개선 없음 · 침식 과대 (검색 요약만 · 본문 미열람) | D-M6-6 |
| Mancini (2021) | Nottingham PhD | 쇄파 난류 넣어도 사주 발달 재현 실패 (원문 접근 막힘) | D-M6-6 |
| Kikkert, O'Donoghue, Pokrajac & Dodd (2012) | Coast. Eng. 60:149–166, DOI 10.1016/j.coastaleng.2011.09.006 | dam-break swash 기준 실험 (처오름 · 속도 · c_f ≈ 0.01) (본문 확인) | D-M6-7 |
| Kikkert et al. (2013) | Coast. Eng. 79:42–56 | 투수 해변 swash — 침투가 내림물을 짧고 약하게 (본문 확인) | D-M6-7 |
| O'Donoghue et al. (2010) | — | 구판 swash 장치 (원문 미확보) | D-M6-7 |
| Masselink & Hughes (1998) | Cont. Shelf Res. 18(10):1179–1199 | Bagnold 수송 계수 오름 ≈ 내림 × 2 (초록 확인 · 계수 원값 미열람) | D-M6-7 · D-M7-43 |
| Hughes & Baldock (2004) | JGR 109, DOI 10.1029/2003JC002213 | 오름/내림 지속 비 Tb/Tu ≈ 1–2, 측정 높이 1–2 cm (원문 확인 · 사용자 제공) | D-M6-7 |
| Steenhauer et al. (2011) | JGR, DOI 10.1029/2010JC006789 | 투수 해변 Forchheimer 물성 (원문 필요 · sand 계수 미확보) | D-M6-8 |
| Desombre et al. (2012) | ICCE 2012 (THETIS), icce-ojs-tamu.tdl.org/icce/article/view/6686 | gravel 8.5 mm Forchheimer 계수 a · b — 비교 부적합 판단 (본문 확인) | D-M6-8 |
| Grant (1946) | — | 침투의 물 부피 감소 고전 기작 (2차 인용) | D-M6-9 |
| Nielsen (1998) | — | d50 ≈ 0.58 mm 이하면 침투가 안정화 (2차 인용) | D-M6-9 |
| Inch et al. (2015) | CSR 101:98 (Plymouth) | 소산 해빈 swash 유속 > 2 m/s, 오름 · 내림 비슷 (△ · 원문 404) | D-M6-10 |
| Southampton swash dynamics 장 (저자 미기재) | 학위논문 장 | swash 지속 비 자료 후보 (403, 미열람) | D-M6-10 |
| Raubenheimer (2002) | JGR | RBREAK (NSWE) 가 지속 비 과대 · swash 속도는 잘 재현 (2차 인용 △) | D-M6-10 |
| Conley & Griffin (2004) | JGR 109 C03050 | 바닥 전단 직접 측정: 오름 ≈ 내림 × 2, f_c 0.0037 (원문 확인 · 사용자 제공) | D-M6-11 |
| Barnes & Baldock (2007) | — | 오름 c_f ≈ 0.02, 내림은 더 작거나 시간 변화 (△) | D-M6-11 |
| Cox (2000) | — | c_f 오름 0.038 · 내림 0.026 (2차 인용) | D-M6-11 |
| Archetti · Cowen (연도 미기재) | — | c_f 오름 > 내림 보고 (Barnes 경유 2차 인용) | D-M6-11 |

## D-M7. 파도 모양 · 경계 · 추세 점검

| 저자 (연도) | 제목 · 출처 | 쓰임 | 절 |
|---|---|---|---|
| Ruessink, Ramaekers & van Rijn (2012) | Coast. Eng. 65:56–63, DOI 10.1016/j.coastaleng.2012.03.006 | Ur 기반 Sk · As 매개식 (△ Wikipedia "Wave nonlinearity" 경유 · 원문 미확보) | D-M7-1 |
| Elgar & Guza (1985a) | JFM 158:47–70 | 비쇄파 천수 스펙트럼 · skewness 추세 (△ 초록 · 원문 미확인) | D-M7-1 |
| Doering & Bowen (1995) | — | Sk · As 실측값 후보 (미확보) | D-M7-1 |
| Goda (1970) | — | 평균 run length = 1/(1−p) (2차 인용 △) | D-M7-2 |
| Kimura (1980) | — | 연속 파고 상관 크면 run length 증가 (2차 인용) | D-M7-2 |
| Longuet-Higgins (1984) | — | 파군 포락선 이론 (2차 인용) | D-M7-2 |
| Ewing (1973) | JGR | 좁은 너울 run length 기대값 식 후보 (미확인) | D-M7-2 |
| Hansen & Svendsen (연도 미기재) | 1:32 평면 해변 주기파 실험 (데이터) | TKE 계수의 가장 가까운 검증 사례 (Kazolea 경유) | D-M7-3 |
| Coastal Wiki "Breaker index" | 웹 문서 · coastalwiki.org/wiki/Breaker_index | 쇄파 지수 식 (Battjes 1974 · Goda 2010) → 쇄파 시작 수심 판정 (원문 확인) | D-M7-4 |
| Freilich & Guza (1984) | — | Boussinesq 가 천수 스펙트럼 · skewness 재현 (2차 인용 · 원문 못 엶) | D-M7-4 |
| Beji & Battjes (1993) | — | 사주 뒤 bound 고조파 → free 로 풀림 (미확인 △) | D-M7-4 |
| Flick, Guza & Inman (1981) | — | 쪼개짐 확인용 원문 후보 (미열람) | D-M7-4 |
| Madsen, Bingham & Liu (2002) | — | 쪼개짐 확인용 원문 후보 (미열람) | D-M7-4 |
| Nguyen (2024) | UW MS (Chickadel 지도), FoamEx 실물 규모 수조 | 거품 감쇠 τ 4 s · 최대 피복 0.8 · Stage B/A 1.5–40 (원문 확인) | D-M7-5 |
| Callaghan (2013) | — | 거품 면적 지수 감쇠 식 3.1, τ ∝ 소산 (Nguyen 경유 2차 인용) | D-M7-5 |
| Masnadi (2021) | — | τ_plume ∝ 소산 · τ_foam ∝ τ_plume (Nguyen 경유 2차 인용) | D-M7-5 |
| Callaghan et al. (2012) | JGR | 개별 거품 τ 0.2–10.4 s, 유효 τ 1.4–4.8 s (△ 검색 요약) | D-M7-5 |
| Haller & Catalán (2009) | JGR 114 C07022, doi 10.1029/2008JC005185 | Stage A roller + Stage B 잔류 가닥, roller 길이 = 파장 5–10 % (원문 확인 · 사용자 제공) | D-M7-5 |
| Zhang et al. (연도 미기재) | ICCE (Haller & Catalán 재분석) | roller 기울기 β 0.2–0.8 (확인) | D-M7-5 |
| Podgórski & Rychlik (2016) | — | 마루 따라 평균 반파장 식 (3) → 너울 마루 곧음이 사실적 (확인) | D-M7-5 |
| Tessendorf (2002) | CG | Jacobian ≤ 0 → 거품 (△) | D-M7-5 |
| Tessendorf, Reinhardt & Gao (2023) | CG | whitecap 불투명 텍스처 (△) | D-M7-5 |
| SWASH HFA | 모델 (소프트웨어) | 쇄파 시작 판정 ∂η/∂t > 0.6√(gh) → 거품 생성 조건 | D-M7-5 |
| arXiv 2003.08666 · 1805.09945 (저자 미기재) | arXiv | 조파 스펙트럼을 등에너지 칸으로 나눔 (△ 검색 요약 · 원문 미열람) | D-M7-6 |
| arXiv 2511.02852 (저자 미기재) | arXiv (실시간 해양 렌더) | 주파수 등에너지 칸 나누기 (△ 검색 요약 · 원문 미열람) | D-M7-6 |
| USGS "Dunes & Beach Metrics" | 웹 문서 (USGS) | 해변 폭 · 사구 발치 · 해변 경사 정의 (△ 검색 요약) | D-M7-7 |
| NFWF 모니터링 부록 B | 기술 문서 | 해변 폭 · 후빈 정의 (△ 검색 요약) | D-M7-7 |
| Sallenger (2000) | USGS storm impact scale | 평상 처오름은 사구 발치 아래 (swash 영역) (△) | D-M7-7 |
| Stockdon (2007) | USGS storm impact scale | 폭풍 영향 등급 (△) | D-M7-7 |
| 남캘리포니아 berm LiDAR (저자 미기재) | escholarship | berm 34 개 삼각 단면, 지역값 (△) | D-M7-7 |
| Takeda (1998) | 地球科学 52:71–81 | 후빈 상한 높이 BH — D 0.3 mm 에서 ≈ 2–3 m (원문 확인 · 사용자 제공) | D-M7-7 |
| Birchler, Dalyander, Stockdon & Doran (2015) | USGS OFR 2015-1154 | 사구 마루 4.36 m · 발치 2.53 m · 해변 경사 0.059 (원문 확인 · 사용자 제공) | D-M7-7 |
| Takeda & Sunamura (연도 미기재) | — | berm 높이 식 후보 (기억 · 미확인) | D-M7-7 |
| USGS lidar 데이터 (DOI 10.5066/F7GF0S0Z) | 데이터셋 | 해변 폭 통계 원자료 (직접 계산 필요 · 미사용) | D-M7-7 |
| Stockdon (2012) | 알고리즘 | MHW ~ 사구 발치 평균 경사 산정 (Birchler 경유 2차 인용) | D-M7-7 |
| Okazaki & Sunamura (1994) | Geogr. Rev. Japan 67B:101–116 | berm 위치 X · 높이 B_h 식 → B_h ≈ 1.1 m · X ≈ 12 m (확인) | D-M7-7 |
| Carini (2014 석사 · 2019 박사) | Univ. Washington 학위논문 (Duck SZO 2010) | roller 길이 0.5–2.0 m, 활성 / 잔류 거품 구분 (2014 석사 §5.2 확인) | D-M7-8 |
| AGU 2018 초록 (저자 미기재) | AGU 2018 | 활성 거품 앞면 피복 plunging 67 % · spilling 40 % (△ 검색 요약) | D-M7-8 |
| APS DFD 2018 초록 (저자 미기재) | APS DFD 2018 | 기포 기둥 감쇠 ≈ 보이는 거품 감쇠 (△ 검색 요약) | D-M7-8 |
| Martins (2018) | lidar | roller 길이 정의 (마루 ~ 발치) (△) | D-M7-8 |
| Duncan (1981) | — | 평형 roller 길이 21–40 % (Haller & Catalán 경유 2차 인용) | D-M7-8 |
| Aarninkhof & Ruessink (2004) | IEEE TGRS 42(11) | 쇄파 시작점은 burst, 포화 구간 persistent foam > Qb (확인) | D-M7-8 |
| Phillips (1985) | — | 피복 W = ∫ τ_bub c Λ(c) dc — 거품 구조와 같은 꼴 (Nguyen 경유 2차 인용) | D-M7-9 |
| Lamarre & Melville (1991) | Nature 351:469 | 쇄파 소산의 30–50 % 가 기포 유입에 (△ 검색 요약) | D-M7-9 |
| Melville (1992 리뷰 · 1994 JASA) | — | Lamarre & Melville 결과 인용 (2차 인용) | D-M7-9 |
| Callaghan, Deane & Stokes (2016) | GRL | 두 상 흐름 부피 ∝ 소산 에너지 (△ 검색 요약 · 계수 미확인) | D-M7-9 |
| Hwang (2019) | arXiv 1906.11202 | 상층 1 m 공기 비율 = 0.11 × 백파 피복 (△ 초록) | D-M7-9 |
| Aberdeen swash bore 공기 비율 연구 (저자 미기재) | — | swash bore 공기 비율 최대 0.20 (△ 검색 요약) | D-M7-9 |
| Bosboom & Stive (연도 미기재) | *Coastal Dynamics* · TU Delft Open (CC BY-NC-SA) §7.2.2–7.2.3 | 평형 단면 h = A x'^{2/3} · A 값 범위 (웹 원문 확인) | D-M7-10 |
| Bruun (1954) | — | 평형 단면 식, 북해 A 0.135 (2차 인용) | D-M7-10 |
| Dean (1977) | — | 평형 단면 식, A 범위 0.079–0.398 (2차 인용) | D-M7-10 |
| Hughes & Chiu (연도 미기재) | — | 플로리다 A 0.10 (2차 인용) | D-M7-10 |
| Dean (1987) | — | A = 0.5 w_s^{0.44} → 우리 A ≈ 0.12 (2차 인용) | D-M7-10 · D-M7-35 |
| Hallermeier (1978) | — | 닫힘 수심 식 (△ coastalwiki · 검색 요약) | D-M7-10 |
| Birkemeier (1985) | — | 닫힘 수심 식 (△ 검색 요약) | D-M7-10 |
| van Enckevort et al. (2004) | JGR 109 C06028 | 초승달 사주 파장 100–500 m — 영역 폭 밖이라 보류 (보유 · 세부 미독) | D-M7-10 |
| EGU 2020 초록 (저자 미기재) | EGU 2020 | 초승달 사주 해안 방향 파장 (△ 검색 요약) | D-M7-10 |
| Keulegan (1948) | BEB Tech. Memo 4 | 골 수심 / 마루 수심 ≈ 1.7 (미확인 2차 인용 · 원문 대기) | D-M7-10 |
| Ruessink & Kroon (1994) | Mar. Geol. 121:187–197 | Terschelling 다중 사주 치수 — 우리 규모와 다름 (원문 확인 · 사용자 제공) | D-M7-10 |
| Plant et al. (1999) | JGR 104, doi 10.1029/1999JC900112 | 사주 단면 치수 후보 (원문 대기) | D-M7-10 |
| Holman & Sallenger (연도 미기재) | — | 폭풍 쇄파 위치 사주 후보 (미확인) | D-M7-10 |
| Soulsby (1997) | 책 | 침강 속도 w_s 식 후보 (원문 대기) | D-M7-10 |
| Shepard (연도 미기재) | — | 현장 골 / 마루 수심 비 ~1.16 (미확인 2차 인용) | D-M7-11 |
| Ruessink et al. (2003) | JGR 108(C8) | 사주 형상 매개 · γ = 0.29 + 0.76 kh 역산값 (△ · 원문 대기) | D-M7-11 |
| Davidson-Arnott (연도 미기재) | — | 바깥 사주 마루 수심 ∝ 최대 파고 (미확인 2차 인용) | D-M7-11 |
| Kraus (연도 미기재) | — | 실험 사주 형상 ~ H · T · w_s (미확인 2차 인용) | D-M7-11 |
| Spearman & Manning (연도 미기재) | CORE 82971253 | Soulsby w_s 식 재인용 대체 출처 (원문 대기) | D-M7-11 |
| Sallenger & Holman (1985) | JGR 90(C6) 11939 | γrms 0.29–0.55, 경사 ↑ → ↑ (초록 확인) | D-M7-12 |
| Power et al. (2010) | JGR | 불포화 쇄파대는 H₀ 의존, 물가 쪽 급증 (△) | D-M7-12 |
| Battjes & Stive (1985) | — | γ = 0.5 + 0.4 tanh(33 s₀) — 소산 맞춤 역산값 (△) | D-M7-12 |
| O'Dea et al. (2025) | Coast. Eng. 202:104822 | lidar 30–41 분 기록, rundown 정의 불명확 (확인) | D-M7-13 |
| Ruggiero, Holman & Beach (2004) | JGR 109 C06025 | IG 가 분산 96 %, 처오름이 국지 경사를 따름 (확인) | D-M7-13 · D-M7-54 |
| García-Medina (2020) | — | 큰 처오름은 swash 시작점 IG 파고를 따름 (△) | D-M7-13 |
| Battjes & Janssen (1978) | ICCE 16, doi 10.9753/icce.v16.32 | 쇄파 비율 Qb 식 (△) | D-M7-14 |
| Thornton & Guza (1983) | JGR 88(C10) 5925 | Qb = r⁴ (W1 · W2), 쇄파대도 대체로 Rayleigh (△) | D-M7-14 |
| Baldock et al. (1998) | — | Qb = exp(−(γh/Hrms)²) (△) | D-M7-14 |
| Herbers, Orzech, Elgar & Guza (2003) | JGR 108(C1) 3013, doi 10.1029/2001JC001304 | 너울 고조파 성장 · 내측 쇄파대 스펙트럼 균일 (원문 확인) | D-M7-15 |
| Elgar & Guza (1985b) | JFM 161:425 | sum 상호작용으로 고조파 · 앞으로 기욺 (초록 확인) | D-M7-15 |
| Elgar et al. (1997) | JGR, doi 10.1029/97JC01010 | 평탄부에서 비쇄파 마루 수 ~2 배 (초록 확인) | D-M7-15 |
| Sénéchal et al. (2001) | Oceanol. Acta 24(6):545 | 내측 쇄파대 bore 합쳐짐 → subharmonic · IG 성장 (초록 확인) | D-M7-15 |
| Norheim (1998) | JPO | 고조파 전이 원문 후보 (원문 못 엶) | D-M7-15 |
| Herbers (2000) | — | 고조파 전이 원문 후보 (원문 못 엶) | D-M7-15 |
| Shen & Meyer (1963) | — | NSW 처오름 해 · 끝 속도 U₀ = 2√(g h_b) (? 미확인) | D-M7-16 |
| Butt & Russell (1999) | Mar. Geol. 161 | 고에너지는 내림 부유 우세 해향 (△) | D-M7-16 |
| Puleo et al. (2000) | JGR, doi 10.1029/2000JC900024 | 오름 부유는 앞끝 · 농도는 오름에서 최대 (△) | D-M7-16 |
| Masselink et al. (2005) | — | swash 농도 ~ 내측 쇄파대의 10 배 (△) | D-M7-16 |
| XBeach 소스 코드 | 소스 코드 (주석) | Ruessink 2012 식 계수 p5 · p6 확인 | D-M7-16 |
| Elgar et al. (2001) | JGR, doi 10.1029/2000JC000389 | 가속도 skewness 로 육향 사주 이동 (△) | D-M7-16 |
| Senechal et al. (2011) | JGR 116 C07032, doi 10.1029/2010JC006819 | 폭풍 시 IG swash 포화 (초록 확인) | D-M7-17 |
| Nowak, Samadani & Kudrolli (2005) | Nat. Phys. 1:50, doi 10.1038/nphys106 (arXiv cond-mat/0508352) | 최대 안정각이 액체량에 따라 증가 후 포화 (확인) | D-M7-18 |
| Tegzes et al. (2002, 2003) | — | 젖은 입상체 세 regime (△) | D-M7-18 |
| Halsey & Levine (1998) | — | 무한계에선 adhesion 이 임계각을 안 바꿈 (초록 확인) | D-M7-18 |
| Larson & Kraus (1989) | CERC-89-9 (DTIC ADA222824) | 침식 / 퇴적 판정 H₀/L₀ = M (H₀/(wT))³ (△) | D-M7-19 |
| Dalrymple (1992) | JWPCOE 118(2):193 | 단면 매개변수 P 경계 ~9,000 (△ · 원문 값 미확인) | D-M7-19 |
| Kriebel (1986) | — | Dean Ω₀ 경계 ~2.3 (? 미확인) | D-M7-19 |
| Kraus (1991) | — | Dean Ω₀ 현장 경계 ~3.2 (? 미확인) | D-M7-19 |
| Sunamura (1984) | GSA Bull. 95:242 | 평형 앞빈 경사 tanβ = 0.12·K^(−½) (식 △) | D-M7-19 |
| Baldock et al. (2011) | CE 58:214 | 자유 장주기파는 육향 수송 ↑, 파군은 ↓ (△) | D-M7-19 |
| Masselink et al. (2016) | CE 113:3 (BARDEX II) | 앞빈 경사 변화 자료 후보 (△ · 원문 못 엶) | D-M7-19 |
| Kang et al. (1994) | — | 파랑 해변 지하수 overheight η∞ ≈ 0.62(Z_R − SWL) (△ Hallin 경유 2차 인용) | D-M7-20 |
| Hallin et al. (2023) | Coast. Eng., doi 10.1016/j.coastaleng.2023.104376 | overheight ~0.2 m · 표층 vG 매개변수 · T_dry 1.5 h (원문 확인) | D-M7-20 |
| Dracos (1963) | — | exit point 낙하 v = (K/n) sin²β (2차 인용) | D-M7-20 |
| Turner & Nielsen (1997) | — | 모세관 프린지 H_ψ ≈ 10σ/(ρ g d50) 식 (2차 인용) | D-M7-20 |
| Schmutz & Namikas (2018) | Aeolian Res. | 증발은 수위 깊이 90–100 cm 이상에서만 의미 (초록 확인) | D-M7-20 |
| Kranenborg (2021) | — | 모델이 swash 끝 근처 수심 · 속도 과대 (△) | D-M7-21 |
| Zhu (2022) | — | 모델이 swash 끝 근처 수심 · 속도 과대 (△) | D-M7-21 |
| Deltares (2021) | "Boundary condition guidelines for XBeach simulations" · 11205758-029-GEO-0003, Rijkswaterstaat BOI 공개 PDF | 경계 수심 ≈ 3·Hs · n < 0.9, 감소계수는 해법 아님 · 인공 경사 (원문 확인) | D-M7-22 · D-M7-34 |
| de Bakker et al. (2016) | JGR, doi 10.1002/2015JC011268 | IG 반사 판정 β_H, SWASH 수치 전이 ~4 (확인) | D-M7-22 |
| de Bakker, Tissier & Ruessink (2014) | Cont. Shelf Res. 72:73–82 | 현장 IG 반사 전이 β_H ≈ 3 (△ 2차 인용) | D-M7-22 · D-M7-34 |
| Inch et al. (2017) | CSR, doi 10.1016/j.csr.2017.02.010 | 쇄파대 IG 소산은 앞바다 에너지와 함께 증가 (△ 초록) | D-M7-22 |
| Fiedler (2015) | — | IG swash 포화 관측 (△ 2차 인용) | D-M7-22 |
| Catalán & Haller (2008) | Coast. Eng. 55:93, doi 10.1016/j.coastaleng.2007.09.010 | 내측 쇄파대 파속 식별 상대오차 (확인) | D-M7-24 |
| KD86 (약칭만) | — | 파속 식 상대오차 +3 % (Catalán & Haller 경유 2차 인용) | D-M7-24 |
| Inman (1971) | — | 현장 파속은 solitary 식이 상한 (2차 인용) | D-M7-24 |
| Tissier et al. (2011) | EJM-B 30:635 | 쇄파대 평균 파속 1.14 × 선형 (△) | D-M7-24 |
| Mase (1995) | JHR 33:397 | bore 상호작용으로 swash 주파수 하향 (초록 확인) | D-M7-25 |
| Mase & Iwagaki (1984) | — | 완만할수록 처오름 수 / 입사파 수 감소 (△) | D-M7-25 |
| Mase (1989) | JWPCOE 115:649 | α(ξ) 식 후보 (? 미확보) | D-M7-25 |
| Battjes & Groenendijk (2000) | CE 40:161, doi 10.1016/S0378-3839(00)00007-7 | 쇄파대 파고 복합 Weibull 분포 (△ 원문 503 · 2차 출처 일치) | D-M7-25 |
| Wu et al. (2015) | — | 강한 비선형파에선 BG 가 큰 파를 과소 (△) | D-M7-25 |
| Zhu & Dodd (2013) | Adv. Water Res. 53:12–22 | q(u) 식은 swash 전체 순 침식, h 의존 · 내림 마찰 감소면 퇴적 가능 (초록 확인) | D-M7-26 |
| Roelvink & Costas (2018) | 제출 논문 · 슬라이드 DSD-INT 2018 (talk) | XBeach bermslope 행동 보정 (슬라이드 확인 · 식 미확인) | D-M7-26 |
| TU Delft 석사논문 (저자 · 연도 미기재) | "Improving XBeach NH predictions of the swash morphodynamics of intermediate-reflective beaches" · TU Delft MSc | bermslope 가 berm 성장 개선하나 폭풍에도 퇴적 (△ 검색 요약만 · 원문 500) | D-M7-26 |
| Mancini et al. (2021) | — | 비정수압 파 해상 모델에 파 내부 부유사 식 (△ 제목만 · 원문 403) | D-M7-26 |
| Zhu & Dodd (2020) | Adv. Water Res. 146:103756, doi 10.1016/j.advwatres.2020.103756 | bore 연행 ∝ bore 에너지 감쇠율, 전단 연행보다 우세 (초록 확인 · 원문 403) | D-M7-26 |
| Jongedijk (2017) | TU Delft MSc | XBeach NH 는 오름 농도 과소 · swash 늘 침식, TKE 보정으로 개선 (△ 검색 요약) | D-M7-26 |
| Bakhtyar et al. (2009) | — | 오름 순간 수송 > 내림 (△) | D-M7-26 |
| Li, Hu, Pähtz, He & Cao (2017) | J. Hydraul. Res. 55(1):114–120, doi 10.1080/00221686.2016.1212942 (arXiv 1608.06710) | 얇은 swash 수송 상한 q = min(A_G u³, (1−p)hu) 이 결과를 질적으로 바꿈 (원문 확인) | D-M7-27 |
| Garcia & Parker (1991) | — | 부유 농도 상한 0.3 (Li 경유 2차 인용) | D-M7-27 |
| Puleo 조석 주기 연구 (연도 미기재) | JCR | 평균 오름 SSC 가 내림보다 46–108 % 큼 (△ 검색 요약) | D-M7-27 |
| Lanckriet, Puleo & Masselink (2014) | "Comprehensive field study of swash-zone processes II: sheet flow sediment concentrations during quasi-steady backwash" · JWPCOE | 내림 sheet-flow 층 6–18 mm → h_c 0.02 m 규모 근거 (△ 검색 요약) | D-M7-27 |
| Delft3D SedThr | 소프트웨어 매개변수 (ESurf 2017 보충자료 morphology 파일) | 부유사 계산 최소 수심 예시 0.05 m (△ · 기본값 미확인) | D-M7-27 |
| Zhang et al. (2020) | — | 경계 IG 보정 — Deltares 가 부적합 판단 (2차 인용) | D-M7-28 |
| Reniers (2002) | — | 경계 IG 보정 — Deltares 가 부적합 판단 (2차 인용) | D-M7-28 |
| Rutten, Torres-Freyermuth & Puleo (2021) | Coast. Eng. 166:103869, doi 10.1016/j.coastaleng.2021.103869 | 무작위 위상만으로 극한 처오름 불확실성 최대 31 % (△ 초록 · NCK 요약) | D-M7-29 |
| Duck 위상 실현 연구 (저자 미기재) | — | 쇄파대 IG 변동이 평균의 25 % 넘음 (△ 검색 요약) | D-M7-29 |
| de Wit et al. (2023) | NCK 2023 | 위상 100 회 앙상블 평균 (△) | D-M7-29 |
| Camenen & Larson (2007) | — | 쇄파 지수 주기 (ξ) 의존 (Coastal Wiki 경유 2차 인용 △) | D-M7-30 |
| Kaminsky & Kraus (1993) | — | 쇄파 지수 멱함수형 (원문 미확인) | D-M7-30 |
| Shi, Kirby, Harris, Geiman & Grilli (2012) | Ocean Modelling 43–44:36–51 (FUNWAVE-TVD; CACR-11-04 v2.0 보고서판) | MUSCL-TVD 4 차 · van Leer 제한자 — 수치 소산 후보 검토, 바꿀 이유 없음 (보고서판 원문 확인) | D-M7-31 |
| Yamamoto (1998) | — | 4 차 MUSCL 재구성 (Shi 경유 2차 인용) | D-M7-31 |
| Erduran et al. (2005) | — | van Leer 가 minmod 보다 정확 (Shi 경유 2차 인용) | D-M7-31 · D-M7-56 |
| Tehranirad (2011) | — | van Leer 제한자 처오름 시험 확인 (Shi 경유 2차 인용) | D-M7-31 |
| Bagnold (1963, 1966) | — | energetics 수송식 — 오름 / 내림 계수 비 검증 대상 (Masselink & Hughes 경유 2차 인용) | D-M7-33 |
| Stockdon et al. (2014) | — | 극한 조건 setup 은 수정 필요 (△ 초록/2차) | D-M7-34 |
| (저자 미기재) (2016) | "2016 SWASH 연구" | 저경사 해변 IG–IG 상호작용 → 고조파 · IG 쇄파 (△) | D-M7-34 |
| Martins et al. (2022) | Ocean Modelling | 깊이 적분 모델 물가 setup 최대 2 배 과소 (△ 검색 요약, 원문 못 읽음) | D-M7-34 |
| Apotsos et al. (2007) | — | LHS64 모델 setup 과소 · roller · 바닥 응력 영향 (△) | D-M7-34 |
| Bertin 그룹 | 발표 자료 (talk) | Raubenheimer 2001 · Apotsos 2007 setup 과소의 2 차 출처 (△) | D-M7-34 |
| Guérin et al. (2018) | OM 123:86 | 쇄파대 3D 순환이 setup 에 주는 영향 ≤ 17 % (△) | D-M7-34 |
| Turner et al. (2016) | Sci. Data 3:160024 (PMC4828941) | Narrabeen 기준 해변 기본값 (D50 · 조차 · 파랑 · 해안 법선 표 3/4) | D-M7-35 |
| Turner et al. (2016) 자료 | 데이터셋 — Dryad doi:10.5061/dryad.28g01 (갱신판) | 실측 단면 · 10 m 파랑 · 조석 분석 → A 0.2 · 전면 1:11 | D-M7-35 |
| Bosboom & Stive (연도 미기재) | 7.2.2 절 (교재) | Dean 식 확인 · 같은 입경에서 ~2 배 차 범위 | D-M7-35 |
| Soulsby (1997) | — | 침강 속도 w_s 식 | D-M7-35 |
| Vos et al. (2020) | GRL (CoastSat 경사) | Narrabeen 전면 경사 후보 (원문 확인 못 함 △) | D-M7-35 |
| (저자 미기재) | "Swansea 논문" | Narrabeen 전면 경사 후보 (403 으로 못 읽음) | D-M7-35 |
| Hanslow & Nielsen (1993) | — | 소산 해변 최대 setup 은 경사 무관 · 0.38 H0rms (△ 검색 요약, 원문 미확인) | D-M7-35 |
| (저자 미기재) (2020) | Engineer 53(2) | Kennedy 2000 식의 2 차 출처 | D-M7-37 |
| Chen (2000) | — | Kennedy 계수 재보정 사주 0.35 | D-M7-37 |
| Choi (연도 미기재) | — | Kennedy 계수 재보정 0.45 | D-M7-37 |
| Ting & Kirby (1994) | — | spilling · plunging 쇄파 실험 조건 (△, 수치 파일 공개본 없음) | D-M7-37 |
| Hansen & Svendsen (1979) | — | 쇄파 실험 조건 h0 0.36 m · 1:34.26 (2차 확인, 수치 파일 없음) | D-M7-37 |
| FUNWAVE-TVD 문서 · 매뉴얼 (v2.0 · v2.1) | 모델 문서 (체크리스트 · simple_cases · 매뉴얼 eq. 35–40) | DX/h > 1/15 · 기본 충격 포착 쇄파 · flux 는 HLL | D-M7-37 |
| Karambas 계열 (연도 미기재) | — | 운동량 보존 안 되면 안쪽 setup 나쁨 (△) | D-M7-37 |
| Beuzen et al. (2019) | NHESS; 자료 Zenodo 10.5281/zenodo.3401739 · GitHub | Narrabeen lidar 처오름 자료 (466 건만 공개) · Stockdon RMSE | D-M7-37 |
| Harley et al. (2017) | Sci. Rep. | 2016-06 ECL 폭풍 침식량 −103 m³/m · 파향이 Hs 보다 중요 | D-M7-37 |
| Phillips et al. (2019) | JGR-ES; 자료 Dryad doi:10.5061/dryad.774c492 | 폭풍 뒤 berm 회복 속도 | D-M7-37 |
| Phillips (2017) | — | 해안선 회복 ~0.2 m/day (△) | D-M7-37 |
| Short (1985) | — | Narrabeen rip 간격 침식기 300–500 m · 퇴적기 170–250 m (✓, 뒤에선 2차 △) | D-M7-37 |
| Reyns (연도 미기재) | — | 조석 구현 · morfac 은 바닥에만 · 주기 끝 비교 | D-M7-37 |
| Roelvink (2006) | — | morfac · 조석 처리 (△) | D-M7-37 |
| XBeach 매뉴얼 | 모델 문서 | zs0file 조석 · 경계 시계열 rt/dtbc · 옆 경계 neumann shadow zone | D-M7-37 |
| SWASH 매뉴얼 | 모델 문서 | 경계 FOURIER/SERIES · Δf = 1/T_cycle · 파장당 칸 수 · sponge 1–3 파장 | D-M7-37 |
| Housego (2023) | — | 지하수 과고 ~ kA² cotβ · 감쇠율이 위상 지연율의 2–3 배 | D-M7-37 |
| Turner (1997) | — | NSW 지하수 평균 > MSL + 1.2 m (△) | D-M7-37 |
| Duncan (1964) | — | 상승 조석 swash 퇴적 · 하강 침출 침식 (△) | D-M7-37 |
| Masselink & Turner (2012) | — | 상승 조석 swash 퇴적 · 하강 침출 침식 (△) | D-M7-37 |
| Celeris Advent (2017) | CPC 2017 (논문 · 소스 주석) | MS92 + KP07 · 삼중대각 CR · 단정밀도 충분 · θ 1.3 기본 | D-M7-37 |
| MS92 | — (약칭만) | 바깥 격자 Boussinesq 방정식 계열 | D-M7-37 |
| Celeris-WebGPU | 소스 코드 (Pass_Breaking.wgsl 등) | 계수는 지형 바뀔 때만 갱신 · Kennedy 쇄파 δ 2.0 · θ 2 물가 전환 | D-M7-37 |
| Choi, Shi, Malej, Smith, Kirby & Grilli (2022) | GMD 15:5441 | FUNWAVE nesting 격자비 2–4 · 유령칸 4 · 같은 방정식 필요 | D-M7-37 |
| FUNWAVE-TVD 소스 | 소스 코드 (breaker.F · io.F · sources.F · masks.F · wavemaker.F) | 쇄파 ν 기본값 Cbrk2 0.35 · 하이브리드 판정 · 조파 성분 구성 | D-M7-38 |
| Papoutsellis (2019) | — | Kennedy 식 2 차 출처 · EVM 도 setup 과소 | D-M7-38 |
| Vincent & Briggs (연도 미기재) | — | Kennedy 계수 재보정 0.45/0.35 | D-M7-38 |
| Cienfuegos (2010) | — | Kennedy 는 안쪽 쇄파대 파고 과대 (△) | D-M7-38 |
| MSS97 | — (약칭만) | roller φ_B 20° 값 출처 | D-M7-38 |
| Stockdon & Holman (2011) | 데이터셋 — USGS DS602, https://pubs.usgs.gov/ds/602/ | Stockdon 2006 원자료 개별 점과 직접 비교 후보 (받지 않음) | D-M7-39 |
| GLOBEX | 데이터셋 — Zenodo 4009405 (CC-BY) | 1:80 수조 쇄파 · IG · setup 실험실 기준 후보 (받지 않음) | D-M7-39 |
| FRF Duck THREDDS | 데이터셋 — chldata.erdc.dren.mil | 횡단 게이지 · lidar 처오름 자료 후보 (△ 접속 불가) | D-M7-39 |
| Brodie (2015) | JTECH | lidar 쇄파대 Hs · setup 이 압력계와 일치 | D-M7-39 |
| CIEM Hydralab+ | 데이터셋 — Zenodo 1404709 | 검증 자료 후보 (신판 확인 필요) | D-M7-39 |
| Saltburn lidar | 데이터셋 — Bath 10.15125/BATH-00540 | η(x,t) 검증 자료 후보 | D-M7-39 |
| BARDEX II | 실험 자료 | swash 퇴적 자료 — 공개 저장소 없음 | D-M7-39 |
| Puleo (2014) | — | swash 퇴적 자료 — 공개 저장소 없음 | D-M7-39 |
| CROSSTEX | 실험 자료 | swash 퇴적 자료 — 공개 저장소 없음 | D-M7-39 |
| LIP11D | 실험 자료 | 고전 쇄파 실험 — 공개 저장소 없음 | D-M7-39 |
| Boers (연도 미기재) | — | 고전 쇄파 실험 — 공개 저장소 없음 | D-M7-39 |
| XBeach 소스 | 소스 코드 (nonh.F90 등) | 앞면 정수압 쇄파 maxbrsteep 0.4 · 경계 시계열 dtbc 보간 | D-M7-40 |
| Bonneton 계열 (Lannes–Marche) | — | 분산은 쇄파 전 천수에, 안쪽은 NSWE (△) | D-M7-42 |
| Puleo (연도 미기재) | "조석 연구" | 오름 SSC 가 내림보다 46–108 % 큼 (△) | D-M7-43 |
| Longuet-Higgins (1956) | JFM | 마루 길이 L/σ · 쇄파 마루 L/2σ (△ 2차 확인) | D-M7-44 |
| Baker (2023) | UW 박사 논문 | L/σ cross-shore 보존 · LH56 34–38 % 과대 보정 | D-M7-44 |
| Baker et al. (2023) | Coast. Eng. 104327 | 방향 분산별 쇄파 마루 길이 실험 | D-M7-44 |
| Kulmar et al. (연도 미기재) | MHL — Sydney DWR (85 m 수심) | 파향 SE–S 우세 (분산 수치 없음) | D-M7-44 |
| Kinsela et al. (2024) | Sci. Data 11, doi 10.1038/s41597-023-02865-x | Narrabeen · Collaroy 근해 부이 자료 설명 (WMDS · WPDS) | D-M7-44 |
| Herbers, Elgar & Guza (1999) | — | 분산은 굴절로 좁아지고 쇄파에서 넓어짐 (△) | D-M7-44 |
| Herbers & Lentz (2010) | — | ADCP 는 낮은 파고에서 분산 과대 (△) | D-M7-44 |
| Elgar et al. (2023) | Phys. Fluids | surf zone 와도 규모 5–50 m | D-M7-44 |
| Dooley et al. (2024) | — | 분산 클수록 O(10 m) 와도 증가 (△) | D-M7-44 |
| Spydell & Feddersen (2009) | JPO | 유한 마루는 방향 분산에서만 · 영역 2000 m 주기 · dx 1 / dy 2 m | D-M7-45 |
| Peregrine (1998) | — | 마루 따라 bore 소산 변화 → 끝에서 연직 와도 (△) | D-M7-45 |
| Clark, Elgar & Raubenheimer (2012) | GRL | 마루 끝 와도 현장 확인 (△) | D-M7-45 |
| Feddersen (2014) | JPO 44:600 | 쇄파 와도 강제 80 % 가 연안 < 20 m · dx 1 / dy 1.25 m (처음 △ → ✓) | D-M7-45 |
| Johnson & Pattiaratchi (2006) | Coast. Eng. | 평면 해변 + 방향 분산만으로 일시 rip (△ 초록) | D-M7-45 |
| Holman et al. (2006) | JGR | Palm Beach rip 출현 78 % · 평균 간격 193 m (△) | D-M7-45 |
| Wright et al. (1985) | Mar. Geol. | Narrabeen 해변 상태 빈도 표 후보 (미확인) | D-M7-45 |
| MacMahan (2006) | — | rip 골 깊이 대비 0.5–2 m (△ 불확실) | D-M7-45 |
| MacMahan (2005) | — | rip 골에선 덜 부서지고 더 안쪽에서 쇄파 (△) | D-M7-45 |
| Liu (2025) | 투고본 | funwaveC 단일 해변 영역 ~1 km 관행 (△) | D-M7-45 |
| NSW DCCEEW 근해 부이 자료 | 데이터셋 — AODN doi 10.26198/jtsf-sh87 (CC BY 4.0), imos-data S3 netCDF | 실측 방향 분산 → 기본 너울 17° · 풍파 24° | D-M7-46 |
| Kuik (1988) | — | 방향 분산 σ 정의 (식 24) | D-M7-46 |
| Jefferys (1987) | Appl. Ocean Res. 9:186 | double summation 은 비에르고딕 · 정지 간섭 (△ 초록) | D-M7-47 |
| BOUSS-2D 매뉴얼 | 모델 문서 | single summation 채택 근거 | D-M7-47 |
| Stansberg (1987) | — | double summation 은 O(10⁴) 성분 필요 | D-M7-47 |
| Miles (1989) | — | single summation 4 방식 비교 (△) | D-M7-47 |
| Salatin et al. (2021) | JGR Oceans 126 e2021JC017641 | coherent 성분이 가짜 연안 방향 setup · rip → 주파수당 방향 1 개 (△) | D-M7-47 |
| FUNWAVE 포럼 | 포럼 글 | 50–80 점/파장 (△) | D-M7-48 |
| Feddersen, Clark & Guza (2011) | JGR | 비등방 격자 선례 dx 1 / dy 1.25 m | D-M7-48 |
| Chen, Kirby, Dalrymple, Shi & Thornton (2003) | JGR 108(C11) 3362 | 주기 옆 경계 · k_y 양자화 · 격자 1.5 × 4 m 선례 | D-M7-48 |
| van Dongeren (2003) | — | XBeach directional 묶인 파 | D-M7-49 |
| Li (2020) | — | 묶인 파 쌍을 0.5–1.5 fp 로 제한 | D-M7-49 |
| Malej (2021) | — | 묶인 파 쌍을 0.7–1.3 fp 로 제한 | D-M7-49 |
| Herbers & Burton (1997) | — | 방향 분산 크면 차주파수 응답 감소 (△) | D-M7-49 |
| Goda & Suzuki (1975) | — | s_max 식 · 권장값 (△, 도표 수치 미확인) | D-M7-50 |
| PARI TN-230 | 기술 노트 | s_max 공학 권장값 10 · 25 · 75 | D-M7-50 |
| CEM II-7 | 매뉴얼 | s_max 공학 권장값 | D-M7-50 |
| JSCE (2021) | — | 너울 s_max 현장 검증 부족 | D-M7-50 |
| Hasselmann (1980) | — | 방향 분포 형태 (△ 기억 수준) | D-M7-50 |
| Ewans (1998) | — | f > fp 쌍봉 분포 (△ 기억 수준) | D-M7-50 |
| Sofar Spotter Technical Reference Manual | 장비 문서 | 부이 첨두 · 평균 분산 정의 | D-M7-50 |
| Datawell | 장비 문서 | 분산 정의 Spotter 와 같음 (△) | D-M7-50 |
| Tran & Barthélemy (2017) | Coastal Dynamics | Narrabeen 10 m 평균 파향 (법선 대비) | D-M7-50 |
| Daly et al. (2021) | — (XBeach-NH cusp) | 양 끝 버퍼 240 m · dx 0.75 × dy 1.5 m 선례 | D-M7-51 |
| Son, Lynett & Kim (2011) | — | Boussinesq ↔ NLSW 양방향 결합은 쓰나미만 (△) | D-M7-51 |
| Perić et al. (2018) | — | 완화 구역 최적 폭 0.5–1 λ | D-M7-51 |
| Crest (Unity) | 소프트웨어 문서 | LOD lodAlpha 보간 · 동적 sim 을 FFT 위에 더함 | D-M7-52 |
| Jeschke & Wojtan (2023) | — | SWE = bulk + surface wave 분리 (△) | D-M7-52 |
| Chentanez & Müller (2010/2011) | — | 실시간 물 sim 섞기 참고 (△) | D-M7-52 |
| UE Water 플러그인 | 소프트웨어 | Gerstner 만, SWE 블렌딩 경로 없음 확인 | D-M7-52 |
| Heitz & Neyret (2018) | — | 평균 · 분산 보존 블렌드 타일 은폐 (확률적 텍스처 전제) | D-M7-52 |
| Burley (2019) | — | 타일 반복 은폐 (확률적 텍스처 전제) | D-M7-52 |
| Mikkelsen (2022) | hex-tiling | 타일 반복 은폐 (확률적 텍스처 전제) | D-M7-52 |
| Sigg & Hadwiger | GPU Gems 2 ch.20 | bilinear 4 번으로 bicubic B-spline 보간 | D-M7-52 |
| ITTC 7.5-02-07-02.1 (2021) | 권고 절차 §2.13 | 파열 안 반복 금지 · 파 수 50 / 100 / 200 | D-M7-53 |
| ITTC 7.5-02-07-01.1 (2017) | 권고 절차 §4.1.4 · §4.2.1 | single-summation 분할 > 1000 · 긴 기록 | D-M7-53 |
| Yu et al. (1991) | — | 주파수 분할 > 1000 (ITTC 인용, 원문 미확인) | D-M7-53 |
| Stansberg (1986) | — | double-summation ≥ 10⁵ 성분 (ITTC 인용) | D-M7-53 |
| Miles & Funke (1988) | ICCE 21 Ch.6 | Δf = 1/기록 길이 · 진폭 고정 vs 랜덤 계수 (RFC) | D-M7-53 |
| Medina & Sánchez-Carratalá (1988) | ICCE 21 Ch.70 | 기록이 한 주기 넘으면 실현값 왜곡 (초록 · 결론) | D-M7-53 |
| Elgar, Guza & Seymour (1985) | Appl. Ocean Res. 7:93 | 성분 ≥ 1000 이면 진폭 고정도 파군 통계 같음 | D-M7-53 |
| Tucker, Challenor & Carter (1984) | Appl. Ocean Res. 6:118 | 진폭 고정은 파군 길이 분포 틀림 (△) | D-M7-53 |
| Funke & Mansard (1980) | ICCE 17 | 실험실 재순환 주기 5–10 분 | D-M7-53 |
| Shuttler (1985) | HR SR39 | 반복 없는 필터 백색잡음 · 파군 분석 7 h+ | D-M7-53 |
| Herbers et al. (1992) | ICCE 23 | IG 대역 0.004–0.05 Hz · 기록 137–170 분 | D-M7-53 |
| Chen & Svendsen (2003) | CE 48 | 측면 경계 오차가 안으로 퍼져 순환 셀 (△) | D-M7-54 |
| Choi, Elgar & Kirby (2025) | Appl. Ocean Res. 162:104727 | FUNWAVE dx 1.5 · dy 2 m 선례 | D-M7-54 |
| Baker et al. (2021) | — (SWASH 2 × 2 m) | 위상분해 격자 aspect 선례 | D-M7-54 |
| XBeach BOI 지침 | 지침 문서 | wave-averaged dy ≥ 20 m · aspect ≥ 20 | D-M7-54 |
| Delft3D | 모델 (5 × 10 m 사례) | wave-averaged 격자 aspect 선례 | D-M7-54 |
| Hino (연도 미기재) | — | rip 간격 ≈ 4 × 쇄파대 폭 (Short & Brander 경유) | D-M7-54 |
| Holland & Holman (1999) | — | 중간 · 반사형은 결맞음 ~10 배 짧음 (△) | D-M7-54 |
| Melby (2012) | ERDC/CHL TR-12-24 (부록 D 표 D11–D19) | Stockdon 491 점 재계산 · 짧은 주기 과소예측 | D-M7-55 |
| Atkinson et al. (2017) | CE 119 | NSW · QLD 11 해변 처오름 식 간 1.5 배 차 (△) | D-M7-55 |
| Holman (1986) | — | R2 식 (Atkinson 에서 최선) | D-M7-55 |
| Vousdoukas (연도 미기재) | — | R2 식 (Atkinson 에서 최선) | D-M7-55 |
| Passarella (2018) | — | 주기별 Stockdon 편향 분석 없음 확인 | D-M7-55 |
| Power (2019) | — | 주기별 Stockdon 편향 분석 없음 확인 (△) | D-M7-55 |
| Didier (2020) | — | 주기별 Stockdon 편향 분석 없음 확인 (△) | D-M7-55 |
| Guza & Feddersen (2012) | GRL 39 L11607 | 방향 분산이 IG swash 를 1.5 배 바꿈 · 판정 두께 영향 | D-M7-55 |
| van Ormondt, Roelvink & van Dongeren (2021) | JMSE 9:1185 | 방향 분산으로 S_IG · setup 감소 (일부 식 미확인) | D-M7-55 |
| de Beer et al. (2021) | CE 163:103788 | XBNH 2DH R2 bias +0.06 m · 쇄파 시작 기준에 민감 | D-M7-55 |
| Chen, Raubenheimer & Elgar (2024) | JGR Oceans | roller 는 얕은 bar 에서 setup 을 키움 | D-M7-55 |
| Kurganov & Tadmor (2000) | JCP 160:241 | minmod θ ∈ [1, 2], 연립계 최적 1.1–1.5 | D-M7-56 |
| Kurganov & Tadmor (2002) | NMPDE 18:584 | θ ≈ 2 는 over-compressive 진동 | D-M7-56 |
| Bollermann et al. (2011, 2013) | — | θ 1.3 사용 · 물가 보호 · 배수 Δt | D-M7-56 |
| Chertock et al. (2015) | — | θ 1.3 사용 | D-M7-56 |
| Chu, Kurganov & Xin (2024) | arXiv 2405.07620 (LDCU) | θ 1.3 · 접선 jump 로 확산 줄이기 | D-M7-56 |
| Kurganov & Lin (2007) | CiCP 2:141 (eq. 3.3–3.6) | 2D θ 1.5 · CU 확산 anti-diffusion q 항 | D-M7-56 |
| Chertock, Dudzinski, Kurganov & Lukáčová (2018) | Numer. Math. 138:939 | 회전류에서 θ 1.5 가 가장 정확 · 안정 | D-M7-56 |
| gpuocean | 소스 코드 | KP07 θ 1.3 · CDKLM16 θ 1.8 | D-M7-56 |
| Basilisk | 소스 코드 | θ 1.3 | D-M7-56 |
| Lie & Noelle (2003) | SISC 24:1157 | MM(θ) TVD 범위가 CFL 에 묶임 | D-M7-56 |
| NHWAVE | 모델 | limiter van Leer | D-M7-56 |
| GeoClaw | 모델 (예제) | limiter MC | D-M7-56 |
| Hubbard & Dodd (2002) | — | 검증 전부 minmod | D-M7-56 |
| ANUGA | 모델 | β 0.5 → 1.0 이면 마른 댐붕괴 불안정 | D-M7-56 |
| Choi & Seo (2018) | JKSCOE 30:143 | 쇄파 사례 minmod 4 차 발산 · vL 은 낮은 CFL 에서 완주 | D-M7-56 |
| Cao et al. (2021) | AOR 112 | NHWAVE superbee 쇄파 전 에너지 증가 (△) | D-M7-56 |
| Sanders & Bradford (2006) | JEM 132:87 | double-minmod (MC) 가 순환 영역을 더 잘 냄 (△) | D-M7-56 |
| Ayog et al. (2021) | J. Hydrol. | Sweby β < 1.3 이어야 wet-dry 근처 안정 | D-M7-56 |
| Berger et al. (2005) | — | 압축적 limiter 는 비스듬한 불연속을 계단화 | D-M7-56 |
| Barsukow (2019) | Math. Comp. 88:1621 | 차원별 Roe/HLL 확산은 와도 보존 아님 | D-M7-56 |
| Chalons, Kokh & Stauffert (2019) | arXiv 1902.01067 | 저 Froude 보정 없으면 소용돌이 소멸 · 법선 속도 upwind | D-M7-56 |
| Dellacherie, Omnes & Rieper (2010) | JCP 229 | 직교 격자 저 Mach 부정확 (△) | D-M7-56 |
| Thornber et al. (2008) | JCP 227:4873 | 재구성에서 속도 점프 × min(1, M) (△ 식 미검증) | D-M7-56 |
| Kemm (2012) | arXiv 1206.0397 | HLLE 는 shear wave 감쇠 | D-M7-56 |
| Kurganov & Xin (2023) | — (LDCU) | CU 확산항을 줄여 접촉 · 2D 구조 날카롭게 (△) | D-M7-56 |
| Clark (2010) | — | 쇄파대 와도 격자 dy 1.25 | D-M7-56 |
| Nuss et al. (2025) | JGR Oceans | FUNWAVE 실험실 dx 0.05 · dy 0.1 m 로 surf eddy 해상 | D-M7-56 |
| Kirby et al. (2016) | CACR-16-01 | eddy 는 격자에 강하게 의존 | D-M7-56 |
| Toro (2001) | 책 | HLLC 접선 성분 upwind 처리 | D-M7-57 |
| Delmas & Soulaimani (연도 미기재) | arXiv 2010.14416 §3.2 eq. 24–26 | HLLC 접선 flux 식 · dry bed 처리 | D-M7-57 |
| Chu & Herty (연도 미기재) | arXiv 2602.03348 | semi-discrete CU 는 a± 자른 HLL 과 같은 꼴 | D-M7-57 |
| BOSZ | 모델 | flux HLLC (△) | D-M7-57 |
| Kurganov, Liu & Zeitlin (2021) | ESAIM M2AN 55:713 | CU 의 shear 과소산 · shear switch φ | D-M7-57 |
| Panuelos, Wadsley & Kevlahan (2020) | JCP 414 | shear switch 의 기원 | D-M7-57 |
| Cui 외 (2025) | JCP 538 | LDCU 경계 진동 · positivity 보정 (△) | D-M7-57 |
| Kurganov 출판 목록 | 웹 목록 | SWE 용 LDCU 논문 없음 확인 | D-M7-57 |
| Chertock 외 (2023) | — (LCD-CU) | 특성장별 속도 — 비용 큼 (△) | D-M7-57 |

## D-L1. 하늘 배경

| 저자 (연도) | 제목 · 출처 | 쓰임 | 절 |
|---|---|---|---|
| BOM Sydney Observatory Hill (066062) | 기후 통계 (bom.gov.au averages) | 오후 3 시 운량 연 4.3 okta · 풍속 ~5 m/s | D-L1 |
| EUMeTrain | 위성 매뉴얼 "Sea Breeze" | 해풍일 바다 쪽은 구름 없는 띠 (△) | D-L1 |
| Zhou (2022) | — | 시드니 해풍일 빈도 ~20 % (2차 인용 △, 원문 미확인) | D-L1 |
| ABC (2024) | 뉴스 기사 (abc.net.au) | Zhou 2022 해풍 빈도의 2 차 출처 | D-L1 |
| Wikipedia | "Climate of Sydney" | 여름 주풍 NE · E (△) | D-L1 |
| Met Office | — | cumulus 바닥 0.4–2 km · 폭 > 높이 (△) | D-L1 |
| UBC ATSC 113 | 강의 자료 | cumulus 바닥 대략 1 km (△) | D-L1 |
| (저자 미기재) 플로리다 항공 관측 | AMS (ams.confex.com pdfpapers/43361.pdf) | cumulus 바닥 ~400 m · 꼭대기 ~2.5 km · 폭 < 3 km (△) | D-L1 |
| WMO Cloud Atlas | — | humilis 바닥 750 m · 두께 150–250 m (△) | D-L1 |
| AMS Glossary | — | 역전층이 cumulus 성장을 막음 (△) | D-L1 |
| (저자 미기재) (2024) | ACP 24:5603 | 구름 크기 거듭제곱 분포 지수 2.93 (△) | D-L1 |
| Kleiss et al. (2018) | Atmosphere | 구름 등가 지름 0.01–3.5 km (△) | D-L1 |
| Schneider & Vos (2015) | "The Real-time Volumetric Cloudscapes of Horizon: Zero Dawn", SIGGRAPH Advances | 2D 정보 + 노이즈 볼륨 구름 계열 (△) | D-L1 |
| Nubis Evolved (2022) | 후속 발표 | 볼륨 구름 후속 (언급만) | D-L1 |
| Nubis Cubed (2023) | 후속 발표 | 볼륨 구름 후속 (언급만) | D-L1 |
| Hillaire (2016) | "Physically Based Sky, Atmosphere and Cloud Rendering in Frostbite", SIGGRAPH PBS course | 하늘 · 구름 렌더링 참고 (△) | D-L1 |
| UE5 Volumetric Cloud Component | 엔진 문서 | Layer Bottom · Layer Height 설정 | D-L1 |
| Heus, Jonker et al. (2009) | — | cumulus 성장은 thermal 펄스 (△) | D-L1 |
| (저자 미기재) 후속 추적 연구 | OSTI 1924428 | 구름 수명 10–45 분, 45 분 넘는 건 상위 2 % (△) | D-L1 |
| Dawe & Austin (2012) | — | 구름 수명 수치 (원문 미확인) | D-L1 |
| Berg & Kassianov (2008) | — | 운량 최대 ~14 시 · 크기 일정, 개수만 증가 (△) | D-L1 |
| Zhang & Klein (2010) | — | 13 년 구름 관측 (원문 미확인) | D-L1 |
| UE 5.8 엔진 소스 | 소스 코드 (헤더 주석 · m_SimpleVolumetricCloud · Nanite/Voxel.cpp) | LayerHeight = 두께 · 구름 머티리얼 파라미터 · WaveOperations 플래그 | D-L1 |

## D-P. GPU 최적화

| 저자 (연도) | 제목 · 출처 | 쓰임 | 절 |
|---|---|---|---|
| Sætra (2012) | "Shallow water simulation on GPUs for sparse domains", ENUMATH 2011 (Springer) | sparse 영역 원 논문 (미열람) | D-P3 |
| Vacondio, Dal Palù, Mignosa (2014) | Env. Model. Softw. 57:60–75 | 블록 단위 마른 영역 제외 (미열람) | D-P3 |
| Aureli 외 (2020) | Water 12:637 | 블록 재구성으로 마른 블록 제외 | D-P3 |
| Wahib & Maruyama (2014) | "Scalable Kernel Fusion for Memory-Bound GPU Applications", SC14, doi 10.1109/SC.2014.21 | 메모리 한계 커널 합치기 근거 (△ 초록만) | D-P4 |
| Jumah & Kunkel (2019) | "Optimizing Memory Bandwidth Efficiency with User-Preferred Kernel Merge", COLOC @ Euro-Par 2019 (발표 자료) | 커널 8 → 3 합쳐 −22 %, 시간 ∝ 옮긴 바이트 | D-P4 |
| Schneider & Robertson (2015) | arXiv 1410.4194 (Cholla) | GPU 는 AoS 보다 SoA 권장 (검색 요약) | D-P4 |
| (저자 미기재) | arXiv 1901.06798 (적응 격자 쓰나미 GPU) | GPU 는 AoS 보다 SoA 권장 (검색 요약) | D-P4 |
| László, Giles & Appleyard (2016) | "Manycore Algorithms for Batch Scalar and Block Tridiagonal Solvers", ACM TOMS 42(4) 31, doi 10.1145/2830568 | Thomas-PCR 혼합 · 워프 셔플 삼중대각 풀이 | D-P2 |
| Giles, László, Reguly, Appleyard & Demouth (2014) | "GPU Implementation of Finite Difference Solvers", WHPCF 2014, doi 10.1109/WHPCF.2014.10 | 같은 혼합 풀이 · 셔플 이웃 교환 (초록 · 슬라이드) | D-P2 |
| Kim, Wu, Chang & Hwu (2011) | "A Scalable Tridiagonal Solver for GPUs", ICPP 2011 | tiled PCR + 스레드별 Thomas (초록) | D-P2 |
