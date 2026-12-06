#include "BayUIRoot.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Widgets/CommonActivatableWidgetContainer.h"

UCommonActivatableWidgetStack* UBayUIRoot::GetLayer(EBayUILayer L) const
{
	return (uint8)L < (uint8)EBayUILayer::Count ? Layers[(int32)L].Get() : nullptr;
}

TSharedRef<SWidget> UBayUIRoot::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		// 겹친 순서 = 층 순서 (Game 이 맨 아래). 루트 자체는 클릭을 안 받는다 — 빈 곳 클릭은 게임 뷰포트로
		UOverlay* O = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("Layers"));
		O->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		static const TCHAR* Names[(int32)EBayUILayer::Count] = { TEXT("Game"), TEXT("GameMenu"), TEXT("Menu"), TEXT("Modal") };
		for (int32 k = 0; k < (int32)EBayUILayer::Count; ++k)
		{
			UCommonActivatableWidgetStack* S = WidgetTree->ConstructWidget<UCommonActivatableWidgetStack>(UCommonActivatableWidgetStack::StaticClass(), Names[k]);
			S->SetTransitionDuration(0.f);
			UOverlaySlot* OS = O->AddChildToOverlay(S);
			OS->SetHorizontalAlignment(HAlign_Fill);
			OS->SetVerticalAlignment(VAlign_Fill);
			Layers[k] = S;
		}
		WidgetTree->RootWidget = O;
		SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	}
	return Super::RebuildWidget();
}
