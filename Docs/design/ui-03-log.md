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

## t2 — HUD 숨기기 (2026-12-11)

### 정한 것 (근거 `ui-references.md` §7-2, 설계 `ui-01-design.md` §5.3)
- 키: F1 · 패드 보기 (`Gamepad_Special_Left`, 비어 있던 버튼). 설정 → 조작에 "HUD 숨기기" 줄 (재지정 가능).
- 숨기는 것: 늘 보이는 판 — 시계 · 도구 칸 + 힌트 · 브러시 · 처음 안내. 알림 (되돌리기 · 저장) 은 숨김 중에도 잠깐 뜸.
- 저장 안 함: 상태는 컨트롤러에 (`ABayPlayerController::bHudHidden`), 맵마다 새로 → 해변에 들어올 때마다 보임.
- 엔진 디버그 키 F1 (`viewmode wireframe`, 개발 빌드) 이 겹쳐 `DefaultInput.ini` `[/Script/Engine.PlayerInput]` 에서 뺌. 처음엔 `[InputSettings]` 섹션에 넣어 안 먹었음.

### 시험
| 실행 | 결과 |
|---|---|
| `-run=SpikeSweep -uitest` | 실패 0 (KeyMap 표에 F1 · 보기 → `IA_HideHud` 더함) |
| `-uiscript=hud` | 8/8 — 새 3 개: HudHideF1 (숨김 + 보기 모드 Lit 그대로) · HudHiddenToast (숨긴 채 Ctrl+Z → "되돌리기 안 됨 — 되돌릴 것 없음" 뜸) · HudShowPad (보기로 다시 보임). 스크린샷 `Docs/design/ui-icons/test-hud-hide.png` (위: 평소 · 가운데: 숨김 · 아래: 숨김 중 알림) |
| `-uiscript=wheel` · `pause` | 5/5 · 17/17 |
| `-uiscript=device` · `tools` | 2/3 · 1/4 — **이번 변경과 무관**: `17eaa8a` (ui-03 전) 로 되돌려 빌드해도 같은 실패 (`InputDeviceMouse`: 주입한 좌클릭이 주 동작 0.00). 아래 미결 |

### 미결
- **`device` · `tools` 시나리오의 마우스 클릭 주입이 안 먹음** — ui-02 끝 (device 3/3 · tools 4/4) 이후 생김. `17eaa8a` 에서도 재현 → 코드 변경보다 실행 환경 (창 포커스 · 화면 배율 · 엔진 갱신 등) 쪽으로 보임. 원인 확인 안 함.
