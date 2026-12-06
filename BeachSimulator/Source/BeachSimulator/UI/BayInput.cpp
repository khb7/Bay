#include "BayInput.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "InputTriggers.h"

namespace
{
	UInputAction* MakeAction(UObject* Outer, const TCHAR* Name, EInputActionValueType Type, bool bPressedOnly = false)
	{
		UInputAction* A = NewObject<UInputAction>(Outer, Name);
		A->ValueType = Type;
		if (bPressedOnly) { A->Triggers.Add(NewObject<UInputTriggerPressed>(A)); }
		return A;
	}

	/** 키 하나를 묶고 수정자 (Negate · Swizzle · DeadZone) · 누른 프레임만 트리거를 붙인다 */
	void Map(UInputMappingContext* C, UInputAction* A, const FKey& Key, bool bNegate = false, int32 Swizzle = -1, bool bDeadZone = false, bool bPressedOnly = false)
	{
		FEnhancedActionKeyMapping& M = C->MapKey(A, Key);
		if (Swizzle >= 0) { UInputModifierSwizzleAxis* S = NewObject<UInputModifierSwizzleAxis>(C); S->Order = (EInputAxisSwizzle)Swizzle; M.Modifiers.Add(S); }
		if (bNegate) { M.Modifiers.Add(NewObject<UInputModifierNegate>(C)); }
		if (bDeadZone) { M.Modifiers.Add(NewObject<UInputModifierDeadZone>(C)); }   // 반지름 0.2 (엔진 기본)
		if (bPressedOnly) { M.Triggers.Add(NewObject<UInputTriggerPressed>(C)); }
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

	UInputMappingContext* G = S->Game = NewObject<UInputMappingContext>(S, TEXT("IMC_Game"));
	// Move: (앞, 오른쪽, 위)
	Map(G, S->Move, EKeys::W);
	Map(G, S->Move, EKeys::S, true);
	Map(G, S->Move, EKeys::D, false, ToY);
	Map(G, S->Move, EKeys::A, true, ToY);
	Map(G, S->Move, EKeys::E, false, ToZ);
	Map(G, S->Move, EKeys::Q, true, ToZ);
	Map(G, S->Move, EKeys::Gamepad_Left2D, false, ToY, true);   // 스틱 (X 오른쪽, Y 위) → (앞 = Y, 오른쪽 = X)
	Map(G, S->Move, EKeys::Gamepad_DPad_Up, false, ToZ);
	Map(G, S->Move, EKeys::Gamepad_DPad_Down, true, ToZ);
	Map(G, S->LookDrag, EKeys::MiddleMouseButton);
	Map(G, S->Look, EKeys::Gamepad_Right2D, false, -1, true);
	Map(G, S->Boost, EKeys::LeftShift);
	Map(G, S->Boost, EKeys::Gamepad_LeftThumbstick);
	Map(G, S->Primary, EKeys::LeftMouseButton);
	Map(G, S->Primary, EKeys::Gamepad_RightTriggerAxis);
	Map(G, S->Secondary, EKeys::RightMouseButton);
	Map(G, S->Secondary, EKeys::Gamepad_LeftTriggerAxis);
	Map(G, S->BrushSize, EKeys::MouseWheelAxis);
	Map(G, S->BrushSize, EKeys::Gamepad_DPad_Right, false, -1, false, true);
	Map(G, S->BrushSize, EKeys::Gamepad_DPad_Left, true, -1, false, true);
	const FKey Digits[6] = { EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six };
	for (int32 k = 0; k < 6; ++k) { Map(G, S->ToolSlot[k], Digits[k]); }
	Map(G, S->ToolPrev, EKeys::Gamepad_LeftShoulder);
	Map(G, S->ToolNext, EKeys::Gamepad_RightShoulder);
	Map(G, S->ToolWheel, EKeys::Tab);
	Map(G, S->ToolWheel, EKeys::Gamepad_FaceButton_Top);

	UInputMappingContext* Sys = S->System = NewObject<UInputMappingContext>(S, TEXT("IMC_System"));
	Map(Sys, S->Pause, EKeys::Escape);
	Map(Sys, S->Pause, EKeys::Gamepad_Special_Right);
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
		{ TEXT("BrushSize"), { LOCTEXT("GlyphBrushMK", "휠"), LOCTEXT("GlyphBrushPad", "십자 좌우") } },
		{ TEXT("ToolSlot"), { LOCTEXT("GlyphSlotMK", "1–6"), LOCTEXT("GlyphSlotPad", "LB · RB") } },
		{ TEXT("ToolPrev"), { FText::GetEmpty(), LOCTEXT("GlyphPrevPad", "LB") } },
		{ TEXT("ToolNext"), { FText::GetEmpty(), LOCTEXT("GlyphNextPad", "RB") } },
		{ TEXT("Boost"), { LOCTEXT("GlyphBoostMK", "Shift"), LOCTEXT("GlyphBoostPad", "L3") } },
		{ TEXT("Look"), { LOCTEXT("GlyphLookMK", "가운데 끌기"), LOCTEXT("GlyphLookPad", "오른 스틱") } },
		{ TEXT("Move"), { LOCTEXT("GlyphMoveMK", "WASD · QE"), LOCTEXT("GlyphMovePad", "왼 스틱 · 십자 위아래") } },
	};
	for (const FRow& R : Rows)
	{
		if (R.Action == Action) { return R.Glyph[D == EBayDevice::Gamepad ? 1 : 0]; }
	}
	return FText::GetEmpty();
}

#undef LOCTEXT_NAMESPACE
