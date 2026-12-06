#include "BayUISubsystem.h"
#include "BayHud.h"
#include "BayToolModel.h"
#include "CommonActivatableWidget.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Misc/CommandLine.h"
#include "UObject/UObjectGlobals.h"
#include "Widgets/CommonActivatableWidgetContainer.h"

DEFINE_LOG_CATEGORY_STATIC(LogBayUI, Log, All);

void UBayUISubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	if (BayShouldShowUI(IsRunningCommandlet(), FCommandLine::Get()))
	{
		MapHandle = FCoreUObjectDelegates::PostLoadMapWithWorld.AddUObject(this, &UBayUISubsystem::OnPostLoadMap);
	}
}

void UBayUISubsystem::Deinitialize()
{
	FCoreUObjectDelegates::PostLoadMapWithWorld.Remove(MapHandle);
	if (Root) { Root->RemoveFromParent(); }
	Root = nullptr;
	SimSource = nullptr;
	Super::Deinitialize();
}

void UBayUISubsystem::OnPostLoadMap(UWorld* World)
{
	if (!World || World->GetGameInstance() != GetGameInstance()) { return; }
	if (Root) { Root->RemoveFromParent(); Root = nullptr; }   // 맵을 다시 읽으면 새로
	APlayerController* PC = GetGameInstance()->GetFirstLocalPlayerController(World);
	if (!PC) { UE_LOG(LogBayUI, Warning, TEXT("ui-01a: 로컬 플레이어 컨트롤러 없음 — UI 안 붙임")); return; }
	Root = CreateWidget<UBayUIRoot>(PC, UBayUIRoot::StaticClass(), TEXT("BayUIRoot"));
	Root->AddToPlayerScreen(0);   // 슬레이트가 여기서 만들어진다 → 층이 생김
	Push(EBayUILayer::Game, UBayHud::StaticClass());
	UE_LOG(LogBayUI, Display, TEXT("ui-01a: UI 루트 · HUD 붙임 (%s)"), *World->GetMapName());
}

UCommonActivatableWidget* UBayUISubsystem::Push(EBayUILayer L, TSubclassOf<UCommonActivatableWidget> C)
{
	UCommonActivatableWidgetStack* S = Root ? Root->GetLayer(L) : nullptr;
	return S && C ? S->AddWidget<UCommonActivatableWidget>(C) : nullptr;
}

UCommonActivatableWidget* UBayUISubsystem::GetActiveWidget(EBayUILayer L) const
{
	const UCommonActivatableWidgetStack* S = Root ? Root->GetLayer(L) : nullptr;
	UCommonActivatableWidget* W = S ? S->GetActiveWidget() : nullptr;
	return W && W->IsActivated() ? W : nullptr;
}

EBayUILayer UBayUISubsystem::TopActiveLayer() const
{
	for (int32 k = (int32)EBayUILayer::Count - 1; k > 0; --k)
	{
		if (GetActiveWidget((EBayUILayer)k)) { return (EBayUILayer)k; }
	}
	return EBayUILayer::Game;
}

UBayUISubsystem* UBayUISubsystem::Get(const UObject* WorldContext)
{
	const UWorld* W = GEngine && WorldContext ? GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::ReturnNull) : nullptr;
	const UGameInstance* GI = W ? W->GetGameInstance() : nullptr;
	return GI ? GI->GetSubsystem<UBayUISubsystem>() : nullptr;
}
