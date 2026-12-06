# ui-01a UI 뼈대 1 단계 — 구현 계획

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** 플래그 없이 실행하면 타이틀 → 기본 해변 플레이 → 일시정지 · 설정으로 이어지고, 도구 6 칸 (주 · 보조) 을 마우스 · 키보드와 패드로 고르고 쓰는 출시용 UI 뼈대.

**Architecture:** 입력은 Enhanced Input 액션을 C++ 로 만들어 한 프레임 입력 묶음 (`FBayInputFrame`) 으로 모으고, `USandWavesSubsystem` 은 키를 직접 읽는 대신 그 묶음을 읽는다. UI 는 CommonUI 위에 레이어 4 단 (Game · GameMenu · Menu · Modal) 을 C++ 로만 짓는다 (위젯 트리도 C++). UI 는 시뮬을 직접 모르고 `IBaySimSource` 로 HUD 정보를 받는다.

**Tech Stack:** UE 5.8 C++ · CommonUI · CommonInput · UMG (C++ 위젯 트리) · Enhanced Input (+ User Settings 키 재지정) · `UGameUserSettings`.

**Spec:** [ui-01-design.md](ui-01-design.md) — 빌더는 같이 읽는다. 근거: [ui-references.md](../research/ui-references.md).

### 단계 나눔 (이 계획 = ui-01a)

설계 문서는 서로 독립인 부분 여럿을 담고 있어 계획을 나눈다. 각 단계가 혼자 돌아가는 게임을 남긴다.

| 단계 | 내용 |
|---|---|
| **ui-01a (이 계획)** | 입력 · 도구 모델 · 레이어 · HUD · 도구 원형 메뉴 · 일시정지 · 설정 · 타이틀 → 기본 해변 |
| ui-02 | 상태 묶음: 해변 저장 · 불러오기 (정확 재개) · 해변 목록 · 새 해변 화면 · 자동 저장 · 되돌리기 10 단계 |
| ui-03 | 관찰 모드 (색 지도) · HUD 숨기기 · 사진 모드 · 시간 건너뛰기 · 이미지 버튼 아이콘 |
| (별도) | 겉모습 시안 → `FBayStyle` 값 교체 |

## Global Constraints

- 작업은 git worktree 에서 한다 (`superpowers:using-git-worktrees`). **기준 = `mp-01` 브랜치 끝** — `SandWaves.cpp` 의 도구 경로 (`ResolveStamp` · `ApplyResolved` · `if (Net)`) 가 거기 있다. master 에서는 다른 세션이 `SandGridGpu.cpp` · `SandGrid.usf` 를 고치고 있으니 건드리지 않는다.
- UI · 입력 코드는 `BeachSimulator/Source/BeachSimulator/UI/` 에 둔다. 위젯은 전부 C++ (`.uasset` 위젯 없음).
- **측정 경로 불변**: 커맨드릿 측정 출력 8 개 바이트 동일, `-wavetooltest` 로그 "T6 도구" 줄 글자 동일, `-sandwavesshot` · `-sandplay` · `-sandplayshot` 실행에는 UI 가 뜨지 않는다.
- UI 를 띄우는 조건 (`BayShouldShowUI`): 커맨드릿 아님 **그리고** `-noui` 없음 **그리고** `-sandwavesshot` · `-sandplay` 없음.
- 글자: 기준 해상도 세로 1080 에서 최소 글꼴 17 (`FBayStyle::MinFont`) → 세로 800 에서 12.6 px (Deck 권장 12 px). DPI 배율 곡선은 짧은 변 기준 1080 = 1.0.
- 화면 문자열은 전부 `FText` · `LOCTEXT` (네임스페이스 `"Bay"`), 한국어.
- 없는 기능은 **보이되 비활성** (설계 §5.6).
- 커밋 메시지는 한국어, 형식 `ui-01a tN: …`.

**공통 명령**

```
빌드:  "D:\UE_5.8\Engine\Build\BatchFiles\Build.bat" BeachSimulatorEditor Win64 Development "-Project=<worktree>\BeachSimulator\BeachSimulator.uproject" -WaitMutex
논리 시험:  "D:\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "<worktree>\BeachSimulator\BeachSimulator.uproject" -run=SpikeSweep -uitest -log=uitest.log -unattended -nopause -nosplash
화면 시험:  "D:\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe" "<worktree>\BeachSimulator\BeachSimulator.uproject" -game -windowed -resx=1280 -resy=800 -uiscript=<이름> -uishot=<폴더> -log=uiscript.log
바이트 비교 (끈 상태):  -run=SpikeSweep -gridwaves -nest -outly=340 -outdy=1 -morph -sus -wavesecs=60 를 기준 · 새 빌드로 → Saved/SpikeRuns 출력 8 개 fc /b
게임 도구 시험:  UnrealEditor.exe <uproject> -game -sandwaves -nest -wavetooltest -sandwavesshot=<경로>  → "T6 도구" 줄이 기준과 같음
```

시험 판정: `-uitest` 와 `-uiscript` 는 항목마다 `UITEST <이름> PASS` 또는 `UITEST <이름> FAIL <이유>` 를 로그에 쓴다. `-uitest` 는 하나라도 FAIL 이면 1 을 돌려준다. `-uiscript` 는 끝에 `UITEST DONE <PASS 수>/<전체>` 를 쓰고 종료한다. 스크린샷은 `-uishot` 폴더에 `<이름>.png`.

## Review Focus

1. **입력 장치 중간 전환:** 마우스로 쓰다 패드를 만지면 (또는 반대) 힌트 글자가 즉시 바뀌고, 조준이 커서 ↔ 화면 가운데로 바뀐다. 누르고 있던 동작은 끊긴다 → Task 2 `InputDeviceSwitchHint` (`-uiscript=device`).
2. **메뉴가 열린 동안 게임 입력 새기:** 일시정지 · 설정 · 원형 메뉴가 떠 있을 때 클릭 · 트리거가 모래를 파면 안 되고, 시뮬 시각이 멈춰야 한다 → Task 5 `PauseBlocksTools` · `PauseFreezesSim`.
3. **비활성 도구 고르기:** 형틀 등 없는 도구를 골라 주/보조를 눌러도 아무 일 없고, 손 재고 · 지형 불변. 힌트는 "준비 중" → Task 1 `UnavailableNoStamp` · Task 3 `HudUnavailableSlot`.
4. **글자 크기 배율 최대 + 1280×800:** 배율 1.5 에서 HUD · 메뉴 글자가 잘리거나 겹치지 않는다 → Task 5 스크린샷 `settings_scale150` (눈 확인) + `TextScaleMinPx` (최소 글자 ≥ 12 px 계산 검사).
5. **측정 실행에 UI 가 섞임:** `-sandwavesshot` 실행에 위젯 · 입력 컨텍스트가 생기면 프레임 측정이 흔들린다 → Task 1 `ShouldShowUI` 표 시험 + 매 Task 의 바이트 · 도구 시험.

---

### Task 1: 도구 모델 · UI 조건 · `-uitest`

**Files:**
- Create: `UI/BayToolModel.h` · `.cpp` — 도구 6 칸 표, 고르기, 시뮬 도구로 옮기기
- Create: `UI/BayUITest.cpp` — `int32 RunBayUITest(const FString& Params)`
- Modify: `Spike/SpikeSweepCommandlet.cpp` — `Main` 에 `-uitest` 분기 (`-gridtest` 옆, 선언 방식도 `RunSandGridTest` 처럼)
- Modify: `BeachSimulator.Build.cs` — Private: `Slate`, `SlateCore`, `UMG`, `CommonUI`, `CommonInput`, `EnhancedInput` (이미 Public 에 있음 — 그대로)
- Modify: `BeachSimulator.uproject` — Plugins 에 `CommonUI` (Enabled)

**Interfaces — Produces:**

```cpp
enum class EBayTool : uint8 { Shovel, Form, Hand, Carver, Water, Finish, Count };
enum class EBayAction : uint8 { Primary, Secondary };
struct FBayToolSlot { FText Name; FText ActionName[2]; bool bAvailable[2]; };
const FBayToolSlot& BayToolSlot(EBayTool T);          // 표: 설계 §5.2 그대로. 지금 쓸 수 있는 것 = 삽 주·보조, 물 주
struct FBayToolState
{
	EBayTool Current = EBayTool::Shovel;
	void Select(EBayTool T);
	void Cycle(int32 Dir);                              // ±1, 6 칸 감김 (비활성 도구도 고를 수 있음)
};
// 지금 시뮬 도구로 옮김. 비활성이면 false
bool BayToolToSim(EBayTool T, EBayAction A, ESandTool& Out);   // 삽 주 → Dig · 삽 보조 → Pile · 물 주 → Pour
// 세기 배율 — 지금 손맛 그대로: 디지털 1 (Boost 3). 아날로그 트리거 깊이 d: 1 + 2·clamp((d − 0.5)/0.5, 0, 1)
float BayStrengthMul(bool bAnalog, float Depth, bool bBoost);
// UI 조건 (Global Constraints)
bool BayShouldShowUI(bool bCommandlet, const TCHAR* Cmd);
```

- [ ] **Step 1: 실패하는 시험을 쓴다** (`BayUITest.cpp`)
  - `ToolTable` — 6 칸, 이름 · 동작 이름이 설계 §5.2 와 같음 (삽: 파기/쌓기 … 마감: 불기/고정), 가능 칸은 (삽,주) (삽,보조) (물,주) 셋뿐.
  - `CycleWraps` — Finish 에서 +1 → Shovel, Shovel 에서 −1 → Finish.
  - `ToSim` — (삽,주)→Dig, (삽,보조)→Pile, (물,주)→Pour 가 true.
  - `UnavailableNoStamp` — 나머지 9 칸 전부 `BayToolToSim` false.
  - `StrengthMul` — 디지털 1 · Boost 3 · 아날로그 0.5 → 1, 1.0 → 3, 0.75 → 2.
  - `ShouldShowUI` — 표: 커맨드릿 → false; `""` → true; `-sandwaves -nest` → true; `-sandwaves -sandwavesshot=x` → false; `-sandplay` → false; `-sandwaves -noui` → false.
- [ ] **Step 2: 빌드 · `-uitest` → 링크 오류 또는 FAIL**
- [ ] **Step 3: 구현** — 위 시그니처. 표는 `static` 배열 하나.
- [ ] **Step 4: `-uitest` 전부 PASS · 바이트 비교 8 개 같음**
- [ ] **Step 5: 커밋** `ui-01a t1: 도구 6 칸 모델 · UI 조건 · -uitest. CommonUI 플러그인. 끈 상태 바이트 동일`

---

### Task 2: Enhanced Input (C++ 액션) · 입력 묶음 · `SandWaves` 연결

**Files:**
- Create: `UI/BayInput.h` · `.cpp` — 액션 · 매핑 컨텍스트를 코드로 만들고 프레임 묶음을 채움
- Create: `UI/BayPlayerController.h` · `.cpp`, `UI/BayGameMode.h` · `.cpp`
- Modify: `Config/DefaultEngine.ini` — `GlobalDefaultGameMode=/Script/BeachSimulator.BayGameMode`, `GameViewportClientClassName=/Script/CommonUI.CommonGameViewportClient`
- Modify: `Config/DefaultInput.ini` — `DefaultPlayerInputClass=/Script/EnhancedInput.EnhancedPlayerInput`, `DefaultInputComponentClass=/Script/EnhancedInput.EnhancedInputComponent`
- Modify: `Config/DefaultGame.ini` — `[/Script/EnhancedInput.EnhancedInputDeveloperSettings] bEnableUserSettings=True`
- Modify: `Play/SandWaves.h` · `.cpp` — `UpdateCamera` · `UpdateTools` 가 `FBayInputFrame` 을 읽음

**Interfaces:**
- Consumes: Task 1 `FBayToolState`, `BayToolToSim`, `BayStrengthMul`
- Produces:

```cpp
enum class EBayDevice : uint8 { MouseKeyboard, Gamepad };
struct FBayInputFrame
{
	FVector Move = FVector::ZeroVector;     // 로컬 (앞, 오른쪽, 위), 각 −1..1
	FVector2D Look = FVector2D::ZeroVector; // 도/프레임 아님 — 마우스 픽셀 (끌기 중) 또는 스틱 −1..1
	bool bLookIsStick = false;
	bool bBoost = false;
	float PrimaryDepth = 0.f, SecondaryDepth = 0.f; bool bAnalog = false;
	int32 BrushSteps = 0;                   // 휠 · 십자 좌우 누른 횟수 (±)
	FVector2D AimScreen = FVector2D::ZeroVector; bool bAimValid = false;   // 마우스 = 커서, 패드 = 화면 가운데
	EBayDevice Device = EBayDevice::MouseKeyboard;
};
UCLASS() class ABayPlayerController : public APlayerController
{
	const FBayInputFrame& GetFrame() const;
	FBayToolState Tools;                    // 고르기는 컨트롤러가 처리 (1–6 · LB/RB)
	void SetGameInputEnabled(bool b);       // 메뉴 위에서는 Game 컨텍스트를 뺌 (Task 5)
	FSimpleMulticastDelegate OnToolChanged; DECLARE_EVENT … OnDeviceChanged(EBayDevice);
};
```

키 배치 (설계 §7 이 빌더에 맡긴 패드 세부 — 여기서 정함):

| 액션 | 마우스 · 키보드 | 패드 |
|---|---|---|
| Move | WASD · Q/E (상하) | 왼 스틱 · 십자 위/아래 (상하) |
| Look | 가운데 버튼 끌기 | 오른 스틱 |
| Boost (카메라 빠르게 + 세기 ×3, 지금과 같음) | Shift | 왼 스틱 누르기 |
| Primary / Secondary | 좌 / 우 클릭 | RT / LT (아날로그) |
| BrushSize | 휠 | 십자 좌/우 |
| ToolSlot1–6 | 1–6 | — |
| ToolPrev / ToolNext | — | LB / RB |
| ToolWheel (누르는 동안 원형 메뉴, Task 4) | Tab | Y |
| Pause | Esc | Menu (Special Right) |

- 지금의 `F` = 물붓기는 없어진다 (물 도구 주 동작). `-wavetooltest` 경로는 `Tool` 정수를 직접 정하므로 영향 없음.
- `UpdateTools(PC, Mul)` 안의 키 폴링 (`EKeys::*`) 을 프레임 묶음으로 바꾼다: 주 / 보조 깊이 > 0.15 면 그 동작, 둘 다면 주. `Tool` 정수는 `BayToolToSim` 결과 (Dig 0 · Pile 1 · Pour 2) 로 정해 아래 코드 (연속 브러시 · `Net`) 는 그대로 둔다. `Mul = BayStrengthMul(...)`.
- 조준: `bAimValid` 면 `PC->DeprojectScreenPositionToWorld(AimScreen …)` 로 `PickBed`.
- `PC` 가 `ABayPlayerController` 가 아니면 (`-sandplay` 등) 예전 키 폴링 경로 그대로 — 분기 하나.

- [ ] **Step 1: 기준 빌드에서 게임 도구 시험의 "T6 도구" 줄을 저장한다**
- [ ] **Step 2: 실패하는 시험을 쓴다**
  - `-uitest` `KeyMap` — 만든 매핑 컨텍스트에 위 표의 키가 전부 있음 (Game 컨텍스트에서 `EKeys::LeftMouseButton` → Primary 등, `F` 는 없음).
  - `-uiscript=device`: 마우스로 커서를 화면 오른쪽 1/4 에 두고 Primary 1 프레임 → `Frame.AimScreen` == 커서 · `Device == MouseKeyboard`; 그다음 가짜 패드 입력 (`FInputKeyEventArgs` 로 `Gamepad_RightTrigger` 0.8) → `Device == Gamepad` · `AimScreen` == 화면 가운데 · 이전 Primary 끊김 (같은 프레임 `PrimaryDepth` 은 0.8 의 새 값) → `UITEST InputDeviceSwitchHint PASS`.
- [ ] **Step 3: 구현** — `UInputAction` · `UInputMappingContext` 를 `NewObject` 로 만들고 `MapKey` 로 묶는다 (에셋 없음). 장치 판정은 `UCommonInputSubsystem::GetCurrentInputType()` 과 `OnInputMethodChangedNative`.
- [ ] **Step 4: 시험 PASS · "T6 도구" 줄 글자 동일 · 바이트 비교 8 개 같음 · 손으로 `-game -sandwaves -nest` 에서 파기 · 쌓기 · 물 (2→5 키로 바꿔 좌클릭) 확인**
- [ ] **Step 5: 커밋** `ui-01a t2: Enhanced Input 액션 C++ · FBayInputFrame · SandWaves 키 폴링 → 입력 묶음. 패드 배치. 도구 시험 같음 · 바이트 동일`

---

### Task 3: UI 바탕 — 스타일 · 레이어 4 단 · HUD

**Files:**
- Create: `UI/BayStyle.h` · `.cpp` — 스타일 토큰 (임시 값)
- Create: `UI/BayUISubsystem.h` · `.cpp` — `UGameInstanceSubsystem`: 루트 위젯 생성 · 레이어에 올리기 · 시뮬 소스 등록
- Create: `UI/BayUIRoot.h` · `.cpp` — 레이어 4 개 (`UCommonActivatableWidgetStack`) 를 C++ 위젯 트리로
- Create: `UI/BayHud.h` · `.cpp` — Game 레이어 HUD
- Create: `UI/BaySimSource.h` — 인터페이스
- Create: `UI/BayUIScript.cpp` — `-uiscript` 실행기 (이 Task 부터 시나리오 추가)
- Modify: `Play/SandWaves.h` · `.cpp` — `IBaySimSource` 구현 · 등록 / 해제, 디버그 텍스트를 `Bay.DevHud` 로 감쌈
- Modify: `Config/DefaultEngine.ini` — `[/Script/Engine.UserInterfaceSettings]` DPI 곡선 (짧은 변 800 → 0.741, 1080 → 1.0, 2160 → 2.0)

**Interfaces:**
- Consumes: Task 1 `BayToolSlot`, `BayShouldShowUI`; Task 2 `ABayPlayerController::Tools` · `OnToolChanged` · `OnDeviceChanged`
- Produces:

```cpp
struct FBayHudData { float SimTime = 0.f; float HandFill01 = 0.f; float BrushRadiusM = 0.f; bool bTideKnown = false; };
class IBaySimSource { public: virtual ~IBaySimSource() = default; virtual void GetHudData(FBayHudData& Out) const = 0; virtual void SetSimPaused(bool b) = 0; virtual bool IsSimPaused() const = 0; };

enum class EBayUILayer : uint8 { Game, GameMenu, Menu, Modal };
UCLASS() class UBayUISubsystem : public UGameInstanceSubsystem
{
	UCommonActivatableWidget* Push(EBayUILayer L, TSubclassOf<UCommonActivatableWidget> C);
	void SetSimSource(IBaySimSource* S);    // SandWaves OnWorldBeginPlay 끝 · Deinitialize 에서 nullptr
	IBaySimSource* GetSimSource() const;
	EBayUILayer TopActiveLayer() const;      // 시험용
	static UBayUISubsystem* Get(const UObject* WorldContext);
};
namespace FBayStyle
{
	constexpr int32 MinFont = 17;            // 1080 기준 → 800 에서 12.6 px
	int32 Font(int32 Base);                  // Base × 설정 글자 배율 (Task 5), MinFont 아래로 안 내려감
	FSlateFontInfo FontInfo(int32 Base);
	// 색 (임시): Ink, InkMuted (비활성), Paper (판 배경 · 반투명), Accent (현재 도구)
}
```

- 루트는 `BayShouldShowUI` 이 참일 때만 첫 로컬 플레이어 뷰포트에 붙는다 (`PostLoadMapWithWorld`).
- HUD: 아래 가운데 도구 6 칸 (이름, 현재 칸은 Accent, 비활성 동작만 있는 칸은 InkMuted) · 그 위 현재 도구의 주/보조 힌트 (버튼 글자 + 동작 이름, 비활성 동작은 "준비 중") · 오른쪽 아래 브러시 cm · 손 막대 · 왼쪽 위 시계 (mm:ss) 와 조위 자리 (`bTideKnown` false → InkMuted "조석 —").
- 버튼 글자 (이 단계는 글자, 그림 아이콘은 ui-03): `FText BayGlyph(FName Action, EBayDevice D)` — 위 키 표에서 ("좌클릭", "RT", "Tab", "Y" …). `UI/BayInput.h` 에 둔다.
- `Bay.DevHud` (콘솔 변수, int): 기본 = UI 가 뜨면 0, 아니면 1. 0 이면 `SandWaves` 의 `AddOnScreenDebugMessage` 글자만 끈다. 브러시 원 (`DrawDebugCircle`) 은 지금 유일한 커서 표시라 그대로 둔다 (겉모습 단계에서 교체).

- [ ] **Step 1: 실패하는 시험을 쓴다**
  - `-uitest` `TextScaleMinPx` — 글자 배율 0.8 · 1.0 · 1.5 각각에서 `FBayStyle::Font(MinFont) × 800/1080 ≥ 12`.
  - `-uitest` `GlyphTable` — `BayGlyph("Primary", MouseKeyboard)` == "좌클릭", `(…, Gamepad)` == "RT", `"ToolWheel"` → "Tab" / "Y".
  - `-uiscript=hud` (`-sandwaves -nest`): 3 s 뒤 `TopActiveLayer()==Game` → `HudLayers` PASS; 키 5 → HUD 현재 칸 == 물 · 힌트 "좌클릭 붓기" / "우클릭 준비 중" → `HudToolHint`; 키 2 → 형틀 칸 선택 · 두 힌트 다 "준비 중" → `HudUnavailableSlot`; 스크린샷 `hud_shovel.png` · `hud_form.png`.
  - `-uiscript=hud` 에 `-sandwavesshot` 를 같이 주면 루트 없음 (`TopActiveLayer` 호출 전 루트 null) → `NoUiInShot` PASS.
- [ ] **Step 2: 빌드 · 시험 → FAIL**
- [ ] **Step 3: 구현** — 위젯 트리는 각 위젯의 `RebuildWidget` 에서 `WidgetTree->ConstructWidget` 로 (참고: Helium Rain 의 스타일 세트 · 메뉴 구성). HUD 는 `NativeTick` 에서 `GetHudData` 를 읽는다 (매 프레임 할당 없음).
- [ ] **Step 4: 시험 PASS · 바이트 비교 · 도구 시험 같음 · 프레임 비용: `-game -sandwaves -nest` 60 s 를 `-noui` 와 번갈아 2 번씩 → UI 켬의 게임 스레드 + GPU 평균 증가 ≤ 0.3 ms (반목표 "프레임 예산") · 값을 `Docs/design/ui-01-log.md` 에 기록**
- [ ] **Step 5: 커밋** `ui-01a t3: CommonUI 레이어 4 단 · HUD (도구 6 칸 · 힌트 · 브러시 · 손 · 시계) · FBayStyle · -uiscript. UI 비용 <측정값> ms`

---

### Task 4: 도구 원형 메뉴 (GameMenu 레이어)

**Files:**
- Create: `UI/BayToolWheel.h` · `.cpp`
- Modify: `UI/BayPlayerController.cpp` — ToolWheel 누름 → Push, 뗌 → 고르고 닫기
- Modify: `UI/BayUIScript.cpp`

**Interfaces:**
- Consumes: Task 3 `Push(EBayUILayer::GameMenu, …)`, Task 2 `Tools`
- Produces: `static int32 UBayToolWheel::SlotFromDirection(FVector2D Dir, float DeadZone = 0.4f)` — Dir 는 y 가 위. 6 칸, 칸 k 의 가운데 = 위에서 시계 방향 k·60° (0 삽 · 1 형틀 · 2 손 · 3 조각칼 · 4 물 · 5 마감), 경계는 30° + k·60°. 길이 < DeadZone → −1 (안 바꿈).

- 열려 있는 동안: 입력 설정 = 게임 + 메뉴 (카메라는 멈춤, 도구 사용 안 됨). 마우스는 커서를 가운데로 옮겨 방향을 재고, 패드는 오른 스틱.
- 비활성 도구도 칸에 보이고 고를 수 있다 (힌트에서 "준비 중").

- [ ] **Step 1: 실패하는 시험을 쓴다**
  - `-uitest` `WheelSlots` — 위에서 시계 방향 각도 0° → 0, 29° → 0, 31° → 1, 89° → 1, 91° → 2, 240° → 4, 330° → 0 (경계 넘어감), 길이 0.2 → −1.
  - `-uiscript=wheel`: Tab 누름 → `TopActiveLayer()==GameMenu` · 그동안 Primary 눌러도 손 재고 · 파낸 양 불변 (`FBayHudData` 비교) → `WheelBlocksTools`; 왼쪽 아래 (240°) 방향 → 뗌 → 현재 도구 == 물 · 레이어 Game → `WheelSelects`; 스크린샷 `wheel.png`.
- [ ] **Step 2: FAIL 확인**
- [ ] **Step 3: 구현**
- [ ] **Step 4: PASS · 바이트 · 도구 시험 같음**
- [ ] **Step 5: 커밋** `ui-01a t4: 도구 원형 메뉴 (Tab · Y 누르는 동안, 6 칸)`

---

### Task 5: 일시정지 · 설정 · 확인창

**Files:**
- Create: `UI/BayPauseMenu.h` · `.cpp` (Menu), `UI/BaySettingsScreen.h` · `.cpp` (Menu, 일시정지 위로 쌓임), `UI/BayConfirm.h` · `.cpp` (Modal)
- Create: `UI/BayGameUserSettings.h` · `.cpp` — `UGameUserSettings` 하위: `TextScale` (0.8–1.5, 기본 1.0), `ObserveColorScheme` (int, ui-03 용 자리)
- Modify: `Config/DefaultEngine.ini` — `GameUserSettingsClassName=/Script/BeachSimulator.BayGameUserSettings`
- Modify: `Play/SandWaves.cpp` — `SetSimPaused` (참이면 `Tick` 에서 `Advance` · `UpdateTools` · `UpdateSand` · `UpdateSwash` · `Sky.Tick` 건너뜀, 화면은 그대로)

**Interfaces:**
- Consumes: Task 3 레이어 · `IBaySimSource`, Task 2 `SetGameInputEnabled`
- Produces: `UBayGameUserSettings* UBayGameUserSettings::Get()`; `FBayStyle::Font` 가 `TextScale` 을 읽음; `UBayUISubsystem::Confirm(FText Message, TFunction<void(bool)> Done)`

- 일시정지 항목: 계속 · 시간 건너뛰기 (비활성) · 사진 모드 (비활성) · 저장 (비활성 — ui-02) · 설정 · 타이틀로 (확인창 "저장하지 않은 변화는 사라집니다" → 예면 Task 6 의 타이틀로).
- 설정 탭: 그래픽 (전체 품질 0–3 · 해상도 · 창 모드 · 수직 동기 — `UGameUserSettings` 기존 값) · 소리 (비활성, 소리 없음) · 조작 (Enhanced Input User Settings 로 Task 2 표의 액션 재지정, 마우스 · 키보드 / 패드 각각, 기본값 되돌리기) · 글자 크기 (0.8 · 1.0 · 1.25 · 1.5) · 관찰 모드 색 (비활성, ui-03).
- 설정은 "적용" 때 `SaveSettings`. 재지정은 즉시 저장 (Enhanced Input 이 관리).
- Menu · Modal 이 떠 있으면 `SetSimPaused(true)` + `SetGameInputEnabled(false)`, 다 닫히면 되돌림.

- [ ] **Step 1: 실패하는 시험을 쓴다** (`-uiscript=pause`)
  - Esc → `TopActiveLayer()==Menu` · 120 프레임 동안 `SimTime` 불변 → `PauseFreezesSim`; 그동안 좌클릭 120 프레임 → 손 재고 · `DugM3` 불변 → `PauseBlocksTools`; Esc → Game · `SimTime` 다시 증가 → `ResumeRuns`.
  - 설정 → 글자 1.5 → 적용 → 스크린샷 `settings_scale150.png` · `hud_scale150.png` · 다시 실행해도 `TextScale == 1.5` (`GameUserSettings.ini` 에서 읽힘) → `SettingsPersist`.
  - 조작 → Primary 를 `G` 로 재지정 → 일시정지 닫고 `G` 누름 → `PrimaryDepth > 0` → `RemapWorks`; 기본값 되돌리기 → 좌클릭 다시 Primary.
  - 패드만으로: Menu 버튼 → 십자로 "설정" 까지 → A → B 로 닫기 → B 로 일시정지 닫기 (CommonUI Back) → Game → `PadNavigates`.
- [ ] **Step 2: FAIL 확인**
- [ ] **Step 3: 구현**
- [ ] **Step 4: PASS · 스크린샷 눈 확인 (1.5 배에서 잘림 · 겹침 없음) · 바이트 · 도구 시험 같음**
- [ ] **Step 5: 커밋** `ui-01a t5: 일시정지 (시뮬 멈춤 · 입력 막음) · 설정 (그래픽 · 조작 재지정 · 글자 크기) · 확인창`

---

### Task 6: 타이틀 → 기본 해변 (플래그 없는 실행)

**Files:**
- Create: `UI/BayTitleScreen.h` · `.cpp` (Menu)
- Create: `UI/BaySession.h` · `.cpp` — `UGameInstanceSubsystem`: 해변을 열지, 어떤 인자로 열지
- Modify: `Play/SandWaves.cpp` — `ShouldCreateSubsystem` · `OnWorldBeginPlay` 가 `BaySession` 을 봄
- Modify: `Config/DefaultEngine.ini` — 필요하면 `GameDefaultMap` 유지 (지금 `/Engine/Maps/Templates/OpenWorld`) — 같은 맵을 다시 연다

**Interfaces:**
- Consumes: Task 3 · 5
- Produces:

```cpp
UCLASS() class UBaySession : public UGameInstanceSubsystem
{
	void StartDefaultBeach();                 // PendingArgs = DefaultBeachArgs → 같은 맵 OpenLevel
	void ReturnToTitle();                      // PendingArgs 비움 → 같은 맵 OpenLevel
	bool HasBeach() const;                     // PendingArgs 비어 있지 않음
	const FString& GetBeachArgs() const;
	static constexpr const TCHAR* DefaultBeachArgs = TEXT("-sandwaves -nest");   // 설계 §6: README 게임 실행 기본값을 데이터로
	static UBaySession* Get(const UObject* WorldContext);
};
```

- `USandWavesSubsystem::ShouldCreateSubsystem`: 명령줄 `-sandwaves` **또는** `UBaySession::HasBeach()` (Outer 월드의 GameInstance — `LoadMap` 이 `InitWorld` 전에 붙임). `OnWorldBeginPlay` 의 `Cmd` = 세션이 있으면 `GetBeachArgs()`, 없으면 `FCommandLine::Get()`. 그 밖의 개발 플래그 (`t6profile` 등) 는 계속 명령줄에서.
- 플래그 없이 실행하고 세션도 없으면: 시뮬 없음 → `UBayUISubsystem` 이 타이틀을 Menu 에 올림. 항목: 새 해변 (→ `StartDefaultBeach`) · 이어하기 (비활성, ui-02) · 설정 (Task 5 화면 재사용) · 종료.
- 일시정지의 "타이틀로" → `ReturnToTitle`.
- 처음 실행 안내 (설계 §5.6, Tiny Glade 식): 해변에 처음 들어가면 HUD 위에 카메라 조작 한 줄 (장치별 글자), 처음 움직이면 사라짐. 본 적 있음은 `UBayGameUserSettings::bSeenCameraHint`.

- [ ] **Step 1: 실패하는 시험을 쓴다** (`-uiscript=title`, 플래그 없이)
  - 시작 → 타이틀이 Menu 레이어 · 시뮬 소스 없음 → `TitleShown`; "새 해변" → 맵 다시 열림 → 시뮬 소스 있음 · `TopActiveLayer()==Game` · 5 s 뒤 `SimTime > 4` → `StartsBeach`; 카메라 안내 보임 → W 1 초 → 사라짐 · `bSeenCameraHint` 저장 → `CameraHintOnce`; Esc → 타이틀로 → 확인 예 → 타이틀 · 시뮬 소스 없음 → `BackToTitle`; 스크린샷 `title.png`.
- [ ] **Step 2: FAIL 확인**
- [ ] **Step 3: 구현**
- [ ] **Step 4: PASS · `-game -sandwaves -nest` (플래그 실행) 은 타이틀 없이 바로 해변 · 바이트 · 도구 시험 같음**
- [ ] **Step 5: 커밋** `ui-01a t6: 타이틀 → 기본 해변 (플래그 없는 실행) · 타이틀로 · 처음 안내`

---

### Task 7: 마무리 — 기록 · 전체 시험

**Files:**
- Create / Modify: `Docs/design/ui-01-log.md` — 각 Task 의 시험 결과 · UI 비용 · 스크린샷 목록 · 미결
- Modify: `README.md` — 실행 (플래그 없이 실행하면 타이틀) · 조작 표 (마우스 · 키보드 / 패드)

- [ ] **Step 1: 모든 `-uiscript` 시나리오 (`device` · `hud` · `wheel` · `pause` · `title`) 와 `-uitest` 를 한 번에 돌려 전부 PASS**
- [ ] **Step 2: 바이트 비교 8 개 · 도구 시험 · `-sandplay` 손 실행 (UI 없음, 예전 조작) 확인**
- [ ] **Step 3: 스크린샷 (1280×800) 을 사용자에게 보내고, 패드 손맛 · 키 배치 의견을 `ui-01-log.md` 미결에 남김**
- [ ] **Step 4: 커밋** `ui-01a t7: 기록 · README 조작표. 전체 시험 PASS`
