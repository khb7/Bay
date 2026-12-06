// ui-01a t3 — UI 루트: 레이어 4 단 (Lyra 식, 설계 §5.6). 각 층 = UCommonActivatableWidgetStack, 위젯 트리는 C++ (RebuildWidget).
//   입력은 활성 위젯이 있는 가장 높은 층이 받고, 아무도 안 잡으면 게임
#pragma once

#include "CoreMinimal.h"
#include "CommonUserWidget.h"
#include "BayUIRoot.generated.h"

class UCommonActivatableWidgetStack;

enum class EBayUILayer : uint8 { Game, GameMenu, Menu, Modal, Count };

UCLASS()
class UBayUIRoot : public UCommonUserWidget
{
	GENERATED_BODY()

public:
	/** 슬레이트가 만들어지기 전 (뷰포트에 붙기 전) 은 null */
	UCommonActivatableWidgetStack* GetLayer(EBayUILayer L) const;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	UPROPERTY()
	TObjectPtr<UCommonActivatableWidgetStack> Layers[(int32)EBayUILayer::Count];
};
