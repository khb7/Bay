// ui-01a t3 — 스타일 토큰 (임시 값, 겉모습 단계에서 다듬음). 글자 크기는 기준 해상도 세로 1080 의 값 — DPI 곡선 (DefaultEngine.ini) 이 짧은 변으로 늘이고 줄인다
#pragma once

#include "CoreMinimal.h"
#include "Fonts/SlateFontInfo.h"

namespace FBayStyle
{
	constexpr int32 MinFont = 17;     // 1080 기준 → 800 에서 12.6 px (Deck 권장 12 px)
	constexpr int32 FontBody = 20;
	constexpr int32 FontSmall = MinFont;
	constexpr float Margin = 24.f;    // 화면 가장자리
	constexpr float Gap = 6.f;

	/** 설정 글자 배율 (Task 5 설정 화면이 바꿈). 기본 1 */
	void SetTextScale(float Scale);
	float GetTextScale();
	/** Base × 글자 배율, MinFont 아래로 안 내려감 */
	int32 Font(int32 Base);
	FSlateFontInfo FontInfo(int32 Base);

	// 색 (임시)
	inline const FLinearColor Ink(0.95f, 0.95f, 0.92f, 1.f);
	inline const FLinearColor InkMuted(0.55f, 0.55f, 0.55f, 0.75f);   // 비활성
	inline const FLinearColor Paper(0.02f, 0.03f, 0.04f, 0.55f);      // 판 배경 · 반투명
	inline const FLinearColor Accent(1.f, 0.66f, 0.18f, 1.f);         // 현재 도구
	inline const FLinearColor Shadow(0.f, 0.f, 0.f, 0.6f);            // 글자 그림자 (모래 · 하늘 위에서 읽히게)
}
