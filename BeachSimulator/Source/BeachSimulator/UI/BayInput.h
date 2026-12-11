// ui-01a t2 — Enhanced Input 액션 · 매핑 컨텍스트를 코드로 만든다 (에셋 없음). 키 배치는 ui-01-impl Task 2 표.
//   Game 컨텍스트 = 놀이 동작 (메뉴 위에서는 뺌) · System 컨텍스트 = 멈춤 (늘 있음)
#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "CommonInputBaseTypes.h"
#include "BayInput.generated.h"

class UInputAction;
class UInputMappingContext;
class UEnhancedInputUserSettings;
class UDataTable;

enum class EBayDevice : uint8 { MouseKeyboard, Gamepad };

/** 한 프레임 입력 묶음 — ABayPlayerController 가 PlayerTick 에서 채우고 SandWaves · UI 가 읽는다 */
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

/** 버튼 글자 (ui-01a 는 글자, 그림 아이콘은 ui-03) — 위 키 배치에서. 동작 이름 = UBayInputSet 필드 이름 ("Primary", "ToolWheel" …). 모르는 동작 = 빈 글자 */
FText BayGlyph(FName Action, EBayDevice D);

/** 설정 조작 탭 한 줄: 이름 · 마우스 · 키보드 매핑 이름 · 패드 매핑 이름 (NAME_None = 칸 없음). 매핑 이름은 UBayInputSet::Create 의 Game 컨텍스트 */
struct FBayRemapRow { FText Label; FName MouseKeyboard; FName Gamepad; };
TConstArrayView<FBayRemapRow> BayRemapRows();
/** 설정 칸의 짧은 키 이름 (패드 = Xbox 글자 · 마우스 = 한국어 · 그 밖 엔진 짧은 이름) */
FText BayKeyLabel(const FKey& Key);
/** 이 기본 키 자리를 다른 키로 바꿀 수 있나 (버튼 · 트리거만) */
bool BayCanRebind(const FKey& DefaultKey);
/** 잡은 키를 묶을 키로 (트리거 디지털 → 축) */
FKey BayNormalizeCapturedKey(const FKey& Key);
/** 재지정 (Enhanced Input User Settings, 지금 키 프로필 · 슬롯 First). 지금 키 · 기본 키 (없으면 Invalid) */
FKey BayCurrentKey(const UEnhancedInputUserSettings* US, FName MappingName);
FKey BayDefaultKey(const UEnhancedInputUserSettings* US, FName MappingName);
/** 힌트 글자 (재지정 반영): 동작의 그 장치 매핑이 기본 키에서 바뀌었으면 BayKeyLabel (지금 키), 아니면 BayGlyph. US 없음 · 매핑 없음 = BayGlyph */
FText BayHintGlyph(const UEnhancedInputUserSettings* US, FName Action, EBayDevice D);
/** 바꾸고 바로 저장 (Enhanced Input 저장 슬롯). 그런 매핑이 없으면 false */
bool BayRemap(UEnhancedInputUserSettings* US, FName MappingName, const FKey& NewKey);
/** 지금 프로필 전부 기본값 + 저장 */
void BayResetRemaps(UEnhancedInputUserSettings* US);

/** 주 · 보조 동작으로 칠 깊이 (트리거 놀이 · 클릭 1) */
constexpr float BayActionDepthMin = 0.15f;

UCLASS()
class UBayInputSet : public UObject
{
	GENERATED_BODY()

public:
	/** 액션 · 컨텍스트를 NewObject 로 만들고 MapKey 로 묶는다 */
	static UBayInputSet* Create(UObject* Outer);

	UPROPERTY() TObjectPtr<UInputAction> Move = nullptr;       // Axis3D, 누적
	UPROPERTY() TObjectPtr<UInputAction> Look = nullptr;       // Axis2D 오른 스틱
	UPROPERTY() TObjectPtr<UInputAction> LookDrag = nullptr;   // 가운데 버튼 (끄는 동안 마우스 픽셀이 Look)
	UPROPERTY() TObjectPtr<UInputAction> Boost = nullptr;
	UPROPERTY() TObjectPtr<UInputAction> Primary = nullptr;    // Axis1D (클릭 1 · 트리거 깊이)
	UPROPERTY() TObjectPtr<UInputAction> Secondary = nullptr;
	UPROPERTY() TObjectPtr<UInputAction> BrushSize = nullptr;  // Axis1D, 휠 · 십자 좌우 (십자는 Pressed 트리거 — ActionTriggered 로 읽음)
	UPROPERTY() TObjectPtr<UInputAction> ToolSlot[6] = {};      // ToolSlot · ToolPrev/Next · Pause = Pressed 트리거 (ActionTriggered 로 읽음)
	UPROPERTY() TObjectPtr<UInputAction> ToolPrev = nullptr;
	UPROPERTY() TObjectPtr<UInputAction> ToolNext = nullptr;
	UPROPERTY() TObjectPtr<UInputAction> ToolWheel = nullptr;  // 누르는 동안 원형 메뉴 (Task 4)
	UPROPERTY() TObjectPtr<UInputAction> Pause = nullptr;
	// ui-02 t3: 되돌리기 (Ctrl+Z · 패드 X) · 다시하기 (Ctrl+Y, 패드 없음) — 누를 때 한 번. Ctrl 은 화음 (System 컨텍스트, 재지정 안 함)
	UPROPERTY() TObjectPtr<UInputAction> Undo = nullptr;
	UPROPERTY() TObjectPtr<UInputAction> Redo = nullptr;
	UPROPERTY() TObjectPtr<UInputAction> UndoChord = nullptr;
	// ui-03: HUD 숨기기 토글 (F1 · 패드 보기) — 누를 때 한 번
	UPROPERTY() TObjectPtr<UInputAction> HideHud = nullptr;

	UPROPERTY() TObjectPtr<UInputMappingContext> Game = nullptr;
	UPROPERTY() TObjectPtr<UInputMappingContext> System = nullptr;
};

/** CommonUI 입력 자료 (Back = Esc · B, Click = Enter · A) — 에셋 대신 C++ CDO. DefaultGame.ini [/Script/CommonInput.CommonInputSettings] InputData */
UCLASS()
class UBayCommonUIInputData : public UCommonUIInputData
{
	GENERATED_BODY()

public:
	UBayCommonUIInputData();

	UPROPERTY() TObjectPtr<UDataTable> Actions = nullptr;
};
