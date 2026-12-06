#include "BayStyle.h"
#include "Styling/CoreStyle.h"

namespace
{
	float GTextScale = 1.f;
}

void FBayStyle::SetTextScale(float Scale) { GTextScale = FMath::Clamp(Scale, 0.5f, 3.f); }

float FBayStyle::GetTextScale() { return GTextScale; }

int32 FBayStyle::Font(int32 Base)
{
	return FMath::Max(MinFont, FMath::RoundToInt(Base * GTextScale));
}

FSlateFontInfo FBayStyle::FontInfo(int32 Base)
{
	// 엔진 기본 글꼴 (한글은 엔진 대체 글꼴로) — 글꼴 에셋은 겉모습 단계
	return FCoreStyle::GetDefaultFontStyle("Regular", Font(Base));
}
