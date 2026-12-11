#include "BayInput.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "InputTriggers.h"
#include "PlayerMappableKeySettings.h"
#include "UserSettings/EnhancedInputUserSettings.h"
#include "CommonUITypes.h"
#include "Engine/DataTable.h"

namespace
{
	/** 엔진 구조체의 protected 필드 (리플렉션). 엔진 판에서 이름이 바뀌면 조용히 넘어가지 않고 바로 멈춤 */
	FProperty* BayProp(const UScriptStruct* S, const TCHAR* Name)
	{
		FProperty* P = FindFProperty<FProperty>(S, Name);
		checkf(P, TEXT("%s::%s 필드 없음 (엔진 판 바뀜?)"), *S->GetName(), Name);
		return P;
	}

	UInputAction* MakeAction(UObject* Outer, const TCHAR* Name, EInputActionValueType Type, bool bPressedOnly = false)
	{
		UInputAction* A = NewObject<UInputAction>(Outer, Name);
		A->ValueType = Type;
		if (bPressedOnly) { A->Triggers.Add(NewObject<UInputTriggerPressed>(A)); }
		return A;
	}

	/** 키 하나를 묶고 수정자 (Negate · Swizzle · DeadZone) · 누른 프레임만 트리거를 붙인다.
	 *  Name 이 있으면 재지정 가능 (Enhanced Input User Settings 의 매핑 이름 — 묶음마다 하나, 슬롯 First 하나) */
	void Map(UInputMappingContext* C, UInputAction* A, const FKey& Key, const TCHAR* Name, bool bNegate = false, int32 Swizzle = -1, bool bDeadZone = false, bool bPressedOnly = false, UInputAction* Chord = nullptr)
	{
		FEnhancedActionKeyMapping& M = C->MapKey(A, Key);
		if (Name)
		{
			UPlayerMappableKeySettings* PS = NewObject<UPlayerMappableKeySettings>(C);
			PS->Name = Name;
			PS->DisplayName = FText::FromString(Name);
			// 묶음마다 설정 (OverrideSettings) — 필드가 protected 라 리플렉션으로 (에디터의 IMC 세부 창이 하는 것과 같은 값)
			const UScriptStruct* MS = FEnhancedActionKeyMapping::StaticStruct();
			*BayProp(MS, TEXT("SettingBehavior"))->ContainerPtrToValuePtr<EPlayerMappableKeySettingBehaviors>(&M) = EPlayerMappableKeySettingBehaviors::OverrideSettings;
			*BayProp(MS, TEXT("PlayerMappableKeySettings"))->ContainerPtrToValuePtr<TObjectPtr<UPlayerMappableKeySettings>>(&M) = PS;
		}
		if (Swizzle >= 0) { UInputModifierSwizzleAxis* S = NewObject<UInputModifierSwizzleAxis>(C); S->Order = (EInputAxisSwizzle)Swizzle; M.Modifiers.Add(S); }
		if (bNegate) { M.Modifiers.Add(NewObject<UInputModifierNegate>(C)); }
		if (bDeadZone) { M.Modifiers.Add(NewObject<UInputModifierDeadZone>(C)); }   // 반지름 0.2 (엔진 기본)
		if (bPressedOnly) { M.Triggers.Add(NewObject<UInputTriggerPressed>(C)); }
		if (Chord) { UInputTriggerChordAction* T = NewObject<UInputTriggerChordAction>(C); T->ChordAction = Chord; M.Triggers.Add(T); }   // ui-02 t3: Ctrl 을 쥔 동안만
	}

	constexpr int32 ToY = (int32)EInputAxisSwizzle::YXZ;   // 1D → Y (오른쪽)
	constexpr int32 ToZ = (int32)EInputAxisSwizzle::ZYX;   // 1D → Z (위)
}

UBayInputSet* UBayInputSet::Create(UObject* Outer)
{
	UBayInputSet* S = NewObject<UBayInputSet>(Outer);
	S->Move = MakeAction(S, TEXT("IA_Move"), EInputActionValueType::Axis3D);
	S->Move->AccumulationBehavior = EInputActionAccumulationBehavior::Cumulative;   // W + S = 0 (예전 폴링과 같음)
	S->Look = MakeAction(S, TEXT("IA_Look"), EInputActionValueType::Axis2D);
	S->LookDrag = MakeAction(S, TEXT("IA_LookDrag"), EInputActionValueType::Boolean);
	S->Boost = MakeAction(S, TEXT("IA_Boost"), EInputActionValueType::Boolean);
	S->Primary = MakeAction(S, TEXT("IA_Primary"), EInputActionValueType::Axis1D);
	S->Secondary = MakeAction(S, TEXT("IA_Secondary"), EInputActionValueType::Axis1D);
	S->BrushSize = MakeAction(S, TEXT("IA_BrushSize"), EInputActionValueType::Axis1D);
	for (int32 k = 0; k < 6; ++k) { S->ToolSlot[k] = MakeAction(S, *FString::Printf(TEXT("IA_ToolSlot%d"), k + 1), EInputActionValueType::Boolean, true); }
	S->ToolPrev = MakeAction(S, TEXT("IA_ToolPrev"), EInputActionValueType::Boolean, true);
	S->ToolNext = MakeAction(S, TEXT("IA_ToolNext"), EInputActionValueType::Boolean, true);
	S->ToolWheel = MakeAction(S, TEXT("IA_ToolWheel"), EInputActionValueType::Boolean);
	S->Pause = MakeAction(S, TEXT("IA_Pause"), EInputActionValueType::Boolean, true);
	S->Undo = MakeAction(S, TEXT("IA_Undo"), EInputActionValueType::Boolean, true);
	S->Redo = MakeAction(S, TEXT("IA_Redo"), EInputActionValueType::Boolean, true);
	S->UndoChord = MakeAction(S, TEXT("IA_UndoChord"), EInputActionValueType::Boolean);
	S->HideHud = MakeAction(S, TEXT("IA_HideHud"), EInputActionValueType::Boolean, true);

	UInputMappingContext* G = S->Game = NewObject<UInputMappingContext>(S, TEXT("IMC_Game"));
	// Move: (앞, 오른쪽, 위)
	Map(G, S->Move, EKeys::W, TEXT("Move_W"));
	Map(G, S->Move, EKeys::S, TEXT("Move_S"), true);
	Map(G, S->Move, EKeys::D, TEXT("Move_D"), false, ToY);
	Map(G, S->Move, EKeys::A, TEXT("Move_A"), true, ToY);
	Map(G, S->Move, EKeys::E, TEXT("Move_E"), false, ToZ);
	Map(G, S->Move, EKeys::Q, TEXT("Move_Q"), true, ToZ);
	Map(G, S->Move, EKeys::Gamepad_Left2D, TEXT("Move_PadStick"), false, ToY, true);   // 스틱 (X 오른쪽, Y 위) → (앞 = Y, 오른쪽 = X)
	Map(G, S->Move, EKeys::Gamepad_DPad_Up, TEXT("Move_PadUp"), false, ToZ);
	Map(G, S->Move, EKeys::Gamepad_DPad_Down, TEXT("Move_PadDown"), true, ToZ);
	Map(G, S->LookDrag, EKeys::MiddleMouseButton, TEXT("LookDrag"));
	Map(G, S->Look, EKeys::Gamepad_Right2D, TEXT("Look_Pad"), false, -1, true);
	Map(G, S->Boost, EKeys::LeftShift, TEXT("Boost"));
	Map(G, S->Boost, EKeys::Gamepad_LeftThumbstick, TEXT("Boost_Pad"));
	Map(G, S->Primary, EKeys::LeftMouseButton, TEXT("Primary"));
	Map(G, S->Primary, EKeys::Gamepad_RightTriggerAxis, TEXT("Primary_Pad"));
	Map(G, S->Secondary, EKeys::RightMouseButton, TEXT("Secondary"));
	Map(G, S->Secondary, EKeys::Gamepad_LeftTriggerAxis, TEXT("Secondary_Pad"));
	Map(G, S->BrushSize, EKeys::MouseWheelAxis, TEXT("BrushSize"));
	Map(G, S->BrushSize, EKeys::Gamepad_DPad_Right, TEXT("BrushUp_Pad"), false, -1, false, true);
	Map(G, S->BrushSize, EKeys::Gamepad_DPad_Left, TEXT("BrushDown_Pad"), true, -1, false, true);
	const FKey Digits[6] = { EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six };
	static const TCHAR* SlotNames[6] = { TEXT("ToolSlot1"), TEXT("ToolSlot2"), TEXT("ToolSlot3"), TEXT("ToolSlot4"), TEXT("ToolSlot5"), TEXT("ToolSlot6") };
	for (int32 k = 0; k < 6; ++k) { Map(G, S->ToolSlot[k], Digits[k], SlotNames[k]); }
	Map(G, S->ToolPrev, EKeys::Gamepad_LeftShoulder, TEXT("ToolPrev_Pad"));
	Map(G, S->ToolNext, EKeys::Gamepad_RightShoulder, TEXT("ToolNext_Pad"));
	Map(G, S->ToolWheel, EKeys::Tab, TEXT("ToolWheel"));
	Map(G, S->ToolWheel, EKeys::Gamepad_FaceButton_Top, TEXT("ToolWheel_Pad"));
	// ui-02 t3: 패드 되돌리기 = X (십자 아래는 이동 아래 · 좌우는 브러시라 비어 있는 면 버튼 — ui-02-log), 다시하기는 패드 없음
	Map(G, S->Undo, EKeys::Z, TEXT("Undo"), false, -1, false, false, S->UndoChord);
	Map(G, S->Undo, EKeys::Gamepad_FaceButton_Left, TEXT("Undo_Pad"));
	Map(G, S->Redo, EKeys::Y, TEXT("Redo"), false, -1, false, false, S->UndoChord);
	// ui-03: HUD 숨기기 — F1 (Minecraft 관례) · 패드 보기 (비어 있던 버튼). ui-references §7-2
	Map(G, S->HideHud, EKeys::F1, TEXT("HideHud"));
	Map(G, S->HideHud, EKeys::Gamepad_Special_Left, TEXT("HideHud_Pad"));

	// System (멈춤) 은 재지정 안 함 — 메뉴 닫기 (CommonUI Back) 가 같은 Esc · 메뉴 버튼 자리에 기대고, 잃으면 메뉴를 못 염
	UInputMappingContext* Sys = S->System = NewObject<UInputMappingContext>(S, TEXT("IMC_System"));
	Map(Sys, S->Pause, EKeys::Escape, nullptr);
	Map(Sys, S->Pause, EKeys::Gamepad_Special_Right, nullptr);
	// ui-02 t3: Ctrl (되돌리기 · 다시하기 화음). 재지정 칸 없음 — 바꾸는 건 Z · Y 쪽
	Map(Sys, S->UndoChord, EKeys::LeftControl, nullptr);
	Map(Sys, S->UndoChord, EKeys::RightControl, nullptr);
	return S;
}

#define LOCTEXT_NAMESPACE "Bay"

FText BayGlyph(FName Action, EBayDevice D)
{
	// 위 키 배치 그대로 (마우스 · 키보드, 패드). 패드 이름은 Xbox 배치 (그림 아이콘 · 기기별 이름은 ui-03)
	struct FRow { FName Action; FText Glyph[2]; };
	static const FRow Rows[] = {
		{ TEXT("Primary"), { LOCTEXT("GlyphPrimaryMK", "좌클릭"), LOCTEXT("GlyphPrimaryPad", "RT") } },
		{ TEXT("Secondary"), { LOCTEXT("GlyphSecondaryMK", "우클릭"), LOCTEXT("GlyphSecondaryPad", "LT") } },
		{ TEXT("ToolWheel"), { LOCTEXT("GlyphWheelMK", "Tab"), LOCTEXT("GlyphWheelPad", "Y") } },
		{ TEXT("Pause"), { LOCTEXT("GlyphPauseMK", "Esc"), LOCTEXT("GlyphPausePad", "메뉴") } },
		{ TEXT("Back"), { LOCTEXT("GlyphBackMK", "Esc"), LOCTEXT("GlyphBackPad", "B") } },
		{ TEXT("BrushSize"), { LOCTEXT("GlyphBrushMK", "휠"), LOCTEXT("GlyphBrushPad", "십자 좌우") } },
		{ TEXT("ToolSlot"), { LOCTEXT("GlyphSlotMK", "1–6"), LOCTEXT("GlyphSlotPad", "LB · RB") } },
		{ TEXT("ToolPrev"), { FText::GetEmpty(), LOCTEXT("GlyphPrevPad", "LB") } },
		{ TEXT("ToolNext"), { FText::GetEmpty(), LOCTEXT("GlyphNextPad", "RB") } },
		{ TEXT("Boost"), { LOCTEXT("GlyphBoostMK", "Shift"), LOCTEXT("GlyphBoostPad", "L3") } },
		{ TEXT("Look"), { LOCTEXT("GlyphLookMK", "가운데 끌기"), LOCTEXT("GlyphLookPad", "오른 스틱") } },
		{ TEXT("Move"), { LOCTEXT("GlyphMoveMK", "WASD · QE"), LOCTEXT("GlyphMovePad", "왼 스틱 · 십자 위아래") } },
		{ TEXT("Undo"), { LOCTEXT("GlyphUndoMK", "Ctrl+Z"), LOCTEXT("GlyphUndoPad", "X") } },
		{ TEXT("Redo"), { LOCTEXT("GlyphRedoMK", "Ctrl+Y"), FText::GetEmpty() } },
		{ TEXT("HideHud"), { LOCTEXT("GlyphHideHudMK", "F1"), LOCTEXT("GlyphHideHudPad", "보기") } },
	};
	for (const FRow& R : Rows)
	{
		if (R.Action == Action) { return R.Glyph[D == EBayDevice::Gamepad ? 1 : 0]; }
	}
	return FText::GetEmpty();
}

TConstArrayView<FBayRemapRow> BayRemapRows()
{
	// 설정 화면 조작 탭의 줄 (Task 2 키 배치 표 순서). 이름 = 위 Map 의 매핑 이름, NAME_None = 그 장치 칸 없음
	static const FBayRemapRow Rows[] = {
		{ LOCTEXT("RemapFwd", "앞으로"), TEXT("Move_W"), NAME_None },
		{ LOCTEXT("RemapBack", "뒤로"), TEXT("Move_S"), NAME_None },
		{ LOCTEXT("RemapRight", "오른쪽"), TEXT("Move_D"), NAME_None },
		{ LOCTEXT("RemapLeft", "왼쪽"), TEXT("Move_A"), NAME_None },
		{ LOCTEXT("RemapStick", "이동 (스틱)"), NAME_None, TEXT("Move_PadStick") },
		{ LOCTEXT("RemapUp", "위로"), TEXT("Move_E"), TEXT("Move_PadUp") },
		{ LOCTEXT("RemapDown", "아래로"), TEXT("Move_Q"), TEXT("Move_PadDown") },
		{ LOCTEXT("RemapLook", "둘러보기"), TEXT("LookDrag"), TEXT("Look_Pad") },
		{ LOCTEXT("RemapBoost", "빠르게"), TEXT("Boost"), TEXT("Boost_Pad") },
		{ LOCTEXT("RemapPrimary", "주 동작"), TEXT("Primary"), TEXT("Primary_Pad") },
		{ LOCTEXT("RemapSecondary", "보조 동작"), TEXT("Secondary"), TEXT("Secondary_Pad") },
		{ LOCTEXT("RemapBrush", "브러시 크기"), TEXT("BrushSize"), NAME_None },
		{ LOCTEXT("RemapBrushUp", "브러시 크게"), NAME_None, TEXT("BrushUp_Pad") },
		{ LOCTEXT("RemapBrushDown", "브러시 작게"), NAME_None, TEXT("BrushDown_Pad") },
		{ LOCTEXT("RemapSlot1", "도구 1"), TEXT("ToolSlot1"), NAME_None },
		{ LOCTEXT("RemapSlot2", "도구 2"), TEXT("ToolSlot2"), NAME_None },
		{ LOCTEXT("RemapSlot3", "도구 3"), TEXT("ToolSlot3"), NAME_None },
		{ LOCTEXT("RemapSlot4", "도구 4"), TEXT("ToolSlot4"), NAME_None },
		{ LOCTEXT("RemapSlot5", "도구 5"), TEXT("ToolSlot5"), NAME_None },
		{ LOCTEXT("RemapSlot6", "도구 6"), TEXT("ToolSlot6"), NAME_None },
		{ LOCTEXT("RemapPrev", "이전 도구"), NAME_None, TEXT("ToolPrev_Pad") },
		{ LOCTEXT("RemapNext", "다음 도구"), NAME_None, TEXT("ToolNext_Pad") },
		{ LOCTEXT("RemapWheel", "원형 메뉴"), TEXT("ToolWheel"), TEXT("ToolWheel_Pad") },
		{ LOCTEXT("RemapUndo", "되돌리기 (Ctrl+)"), TEXT("Undo"), TEXT("Undo_Pad") },
		{ LOCTEXT("RemapRedo", "다시하기 (Ctrl+)"), TEXT("Redo"), NAME_None },
		{ LOCTEXT("RemapHideHud", "HUD 숨기기"), TEXT("HideHud"), TEXT("HideHud_Pad") },
	};
	return Rows;
}

FText BayKeyLabel(const FKey& K)
{
	// 설정 칸에 들어갈 짧은 이름 (패드 = Xbox 배치 글자, 마우스 = 한국어). 그 밖은 엔진 짧은 이름
	struct FRow { FKey Key; FText Label; };
	static const FRow Rows[] = {
		{ EKeys::LeftMouseButton, LOCTEXT("KeyLMB", "좌클릭") }, { EKeys::RightMouseButton, LOCTEXT("KeyRMB", "우클릭") },
		{ EKeys::MiddleMouseButton, LOCTEXT("KeyMMB", "가운데 버튼") }, { EKeys::ThumbMouseButton, LOCTEXT("KeyMB4", "마우스 4") },
		{ EKeys::ThumbMouseButton2, LOCTEXT("KeyMB5", "마우스 5") }, { EKeys::MouseWheelAxis, LOCTEXT("KeyWheel", "휠") },
		{ EKeys::Gamepad_RightTriggerAxis, LOCTEXT("KeyRT", "RT") }, { EKeys::Gamepad_LeftTriggerAxis, LOCTEXT("KeyLT", "LT") },
		{ EKeys::Gamepad_RightTrigger, LOCTEXT("KeyRT", "RT") }, { EKeys::Gamepad_LeftTrigger, LOCTEXT("KeyLT", "LT") },
		{ EKeys::Gamepad_RightShoulder, LOCTEXT("KeyRB", "RB") }, { EKeys::Gamepad_LeftShoulder, LOCTEXT("KeyLB", "LB") },
		{ EKeys::Gamepad_FaceButton_Bottom, LOCTEXT("KeyA", "A") }, { EKeys::Gamepad_FaceButton_Right, LOCTEXT("KeyB", "B") },
		{ EKeys::Gamepad_FaceButton_Left, LOCTEXT("KeyX", "X") }, { EKeys::Gamepad_FaceButton_Top, LOCTEXT("KeyY", "Y") },
		{ EKeys::Gamepad_LeftThumbstick, LOCTEXT("KeyL3", "L3") }, { EKeys::Gamepad_RightThumbstick, LOCTEXT("KeyR3", "R3") },
		{ EKeys::Gamepad_Left2D, LOCTEXT("KeyLS", "왼 스틱") }, { EKeys::Gamepad_Right2D, LOCTEXT("KeyRS", "오른 스틱") },
		{ EKeys::Gamepad_DPad_Up, LOCTEXT("KeyDUp", "십자 위") }, { EKeys::Gamepad_DPad_Down, LOCTEXT("KeyDDown", "십자 아래") },
		{ EKeys::Gamepad_DPad_Left, LOCTEXT("KeyDLeft", "십자 왼쪽") }, { EKeys::Gamepad_DPad_Right, LOCTEXT("KeyDRight", "십자 오른쪽") },
		{ EKeys::Gamepad_Special_Right, LOCTEXT("KeyMenu", "메뉴") }, { EKeys::Gamepad_Special_Left, LOCTEXT("KeyView", "보기") },
	};
	if (!K.IsValid()) { return LOCTEXT("KeyNone", "—"); }
	for (const FRow& R : Rows)
	{
		if (R.Key == K) { return R.Label; }
	}
	return K.GetDisplayName(false);
}

bool BayCanRebind(const FKey& DefaultKey)
{
	// 버튼 · 트리거만 (스틱 2D · 마우스 휠 축 · 마우스 이동은 값의 뜻이 달라 버튼으로 못 바꿈)
	if (!DefaultKey.IsValid() || DefaultKey.IsAxis2D() || DefaultKey.IsAxis3D()) { return false; }
	if (DefaultKey.IsAxis1D()) { return DefaultKey == EKeys::Gamepad_LeftTriggerAxis || DefaultKey == EKeys::Gamepad_RightTriggerAxis; }
	return true;
}

FKey BayNormalizeCapturedKey(const FKey& Key)
{
	// 트리거를 누르면 디지털 키가 오지만 주 · 보조의 깊이는 축으로 읽는다
	if (Key == EKeys::Gamepad_RightTrigger) { return EKeys::Gamepad_RightTriggerAxis; }
	if (Key == EKeys::Gamepad_LeftTrigger) { return EKeys::Gamepad_LeftTriggerAxis; }
	return Key;
}

static const FPlayerKeyMapping* FindFirstMapping(const UEnhancedInputUserSettings* US, FName Name)
{
	const UEnhancedPlayerMappableKeyProfile* P = US ? US->GetActiveKeyProfile() : nullptr;
	const FKeyMappingRow* Row = P ? P->FindKeyMappingRow(Name) : nullptr;
	if (!Row) { return nullptr; }
	for (const FPlayerKeyMapping& M : Row->Mappings)
	{
		if (M.GetSlot() == EPlayerMappableKeySlot::First) { return &M; }
	}
	return nullptr;
}

FKey BayCurrentKey(const UEnhancedInputUserSettings* US, FName Name)
{
	const FPlayerKeyMapping* M = FindFirstMapping(US, Name);
	return M ? M->GetCurrentKey() : EKeys::Invalid;
}

FKey BayDefaultKey(const UEnhancedInputUserSettings* US, FName Name)
{
	const FPlayerKeyMapping* M = FindFirstMapping(US, Name);
	return M ? M->GetDefaultKey() : EKeys::Invalid;
}

FText BayHintGlyph(const UEnhancedInputUserSettings* US, FName Action, EBayDevice D)
{
	// 동작 → 매핑 이름 하나 (힌트에 쓰는 동작만. 여러 키 묶음 (Move · 슬롯) 은 정적 글자)
	struct FRow { FName Action; FName Mapping[2]; };
	static const FRow Rows[] = {
		{ TEXT("Primary"), { TEXT("Primary"), TEXT("Primary_Pad") } },
		{ TEXT("Secondary"), { TEXT("Secondary"), TEXT("Secondary_Pad") } },
		{ TEXT("ToolWheel"), { TEXT("ToolWheel"), TEXT("ToolWheel_Pad") } },
		{ TEXT("Boost"), { TEXT("Boost"), TEXT("Boost_Pad") } },
		{ TEXT("ToolPrev"), { NAME_None, TEXT("ToolPrev_Pad") } },
		{ TEXT("ToolNext"), { NAME_None, TEXT("ToolNext_Pad") } },
		{ TEXT("Undo"), { TEXT("Undo"), TEXT("Undo_Pad") } },
		{ TEXT("Redo"), { TEXT("Redo"), NAME_None } },
	};
	for (const FRow& R : Rows)
	{
		const FName M = R.Mapping[D == EBayDevice::Gamepad ? 1 : 0];
		if (R.Action != Action || M.IsNone()) { continue; }
		const FKey Cur = BayCurrentKey(US, M);
		if (Cur.IsValid() && Cur != BayDefaultKey(US, M))
		{
			const bool bCtrl = D == EBayDevice::MouseKeyboard && (Action == FName(TEXT("Undo")) || Action == FName(TEXT("Redo")));   // 키보드 되돌리기 · 다시하기는 Ctrl 화음
			return bCtrl ? FText::Format(LOCTEXT("GlyphCtrlKey", "Ctrl+{0}"), BayKeyLabel(Cur)) : BayKeyLabel(Cur);
		}
		break;
	}
	return BayGlyph(Action, D);
}

bool BayRemap(UEnhancedInputUserSettings* US, FName Name, const FKey& NewKey)
{
	if (!US || !FindFirstMapping(US, Name)) { return false; }
	FMapPlayerKeyArgs Args;
	Args.MappingName = Name;
	Args.Slot = EPlayerMappableKeySlot::First;
	Args.NewKey = NewKey;
	FGameplayTagContainer Fail;
	US->MapPlayerKey(Args, Fail);   // OnSettingsChanged → 컨트롤 매핑 다시 만듦
	if (!Fail.IsEmpty()) { return false; }
	US->SaveSettings();             // Enhanced Input 이 저장 (SaveGames 슬롯)
	return true;
}

void BayResetRemaps(UEnhancedInputUserSettings* US)
{
	if (!US) { return; }
	FGameplayTagContainer Fail;
	US->ResetKeyProfileIdToDefault(US->GetActiveKeyProfileId(), Fail);
	US->SaveSettings();
}

UBayCommonUIInputData::UBayCommonUIInputData()
{
	// CommonUI 의 Back (메뉴 닫기) — 에셋 없이 이 클래스의 CDO 가 표를 들고 있다. DefaultGame.ini 의 CommonInputSettings.InputData 가 이 클래스를 가리킴
	UDataTable* T = CreateDefaultSubobject<UDataTable>(TEXT("BayUIActions"));
	T->RowStruct = FCommonInputActionDataBase::StaticStruct();
	// 키 칸 (KeyboardInputTypeInfo · DefaultGamepadInputTypeInfo) 이 protected 라 리플렉션으로 (데이터 테이블 에셋이 채우는 것과 같은 값)
	auto SetKeys = [](FCommonInputActionDataBase& Row, const FKey& Keyboard, const FKey& Pad)
	{
		const UScriptStruct* RS = FCommonInputActionDataBase::StaticStruct();
		BayProp(RS, TEXT("KeyboardInputTypeInfo"))->ContainerPtrToValuePtr<FCommonInputTypeInfo>(&Row)->SetKey(Keyboard);
		BayProp(RS, TEXT("DefaultGamepadInputTypeInfo"))->ContainerPtrToValuePtr<FCommonInputTypeInfo>(&Row)->SetKey(Pad);
	};
	FCommonInputActionDataBase Back;
	Back.DisplayName = LOCTEXT("UIBack", "뒤로");
	SetKeys(Back, EKeys::Escape, EKeys::Gamepad_FaceButton_Right);
	T->AddRow(TEXT("Back"), Back);
	FCommonInputActionDataBase Click;
	Click.DisplayName = LOCTEXT("UIClick", "고르기");
	SetKeys(Click, EKeys::Enter, EKeys::Gamepad_FaceButton_Bottom);
	T->AddRow(TEXT("Click"), Click);
	Actions = T;
	DefaultBackAction.DataTable = T;
	DefaultBackAction.RowName = TEXT("Back");
	DefaultClickAction.DataTable = T;
	DefaultClickAction.RowName = TEXT("Click");
}

#undef LOCTEXT_NAMESPACE
