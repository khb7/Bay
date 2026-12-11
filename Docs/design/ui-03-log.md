# ui-03 기록

## t1 — 도구 아이콘 (2026-12-11)

### 한 일
- 시안 `Docs/design/ui-icons/mock-v2.html` 의 `<symbol>` 6 개를 독립 SVG 로 풀어 `BeachSimulator/Content/UI/Icons/` 에 둠 (shovel · form · hand · carver · water · finish). 이제 이 SVG 가 원본.
- `BayHud` 도구 6 칸: 글자 → 그림 (`FSlateVectorImageBrush` + `UImage`). 칸 76 · 그림 64 (1080 기준 → 800 에서 56 · 48 px). 칸 색은 시안 값 (어두운 청록 반투명, 든 도구 = 밝은 하늘색 테두리). 비활성 도구 = 그림 투명도 0.38.
- `DefaultGame.ini`: 아이콘 폴더를 패키지에 싣기 (`DirectoriesToAlwaysStageAsUFS`).
- `DefaultEngine.ini`: 패키지 대상에서 DX11 (SM5) 뺌 — 아래 참고.

### 시험
| 실행 | 결과 |
|---|---|
| `-game -sandwaves -nest -uiscript=hud -uishot=…` (에디터 빌드) | 5/5. 아이콘 6 개 그려짐, 색 · 그라디언트 시안과 같음 |
| Shipping 패키지 (`RunUAT BuildCookRun -clientconfig=Shipping -build -cook -stage -pak -archive`) 같은 인자 | 스크린샷 찍힘, 아이콘이 `-game` 과 같은 그림. 매니페스트에 SVG 6 개 |

### 걸린 것
1. **그라디언트가 단색으로 나옴** → 좌표를 `%` 로 (nanosvg 가 `x2="1"` 을 1 px 로 읽음). `ui-references.md` §7-0.
2. **첫 패키징 쿠킹 실패** (아이콘과 무관): 전역 셰이더를 PCD3D_SM5 로도 컴파일하다 `SandTool.usf` (UAV 9 – 10 개 > 8) · `SandSolver.usf` · `SandGrid.usf` 에서 오류 9 개. `D3D11TargetedShaderFormats` 에서 SM5 를 빼서 통과. 기본 RHI 는 원래 DX12.

### 미결
- **패키지에서 모래 바닥이 기본 체크무늬 재질로 나옴** — 재질을 에디터 코드로 만드는 경로 (`SandMaterialBuilder.cpp` `#if WITH_EDITOR`) 로 보임. 원인 확인 안 함. 아이콘과 무관하지만 출시 전 필수.
- 시안과 다른 점: 칸 왼쪽 위 숫자 (1 – 6) 없음 · 비활성 칸에 회색조 없음 (색이 조금 남음) · 선택 칸 빛 번짐 없음.
- 원형 메뉴 (`BayToolWheel`) 는 아직 글자.
- 조각칼 등 그림 다듬기.
