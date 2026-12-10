#include "BayUISubsystem.h"
#include "BayConfirm.h"
#include "BayHud.h"
#include "BayPlayerController.h"
#include "BayTitleScreen.h"
#include "BayToolModel.h"
#include "CommonActivatableWidget.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "Input/CommonUIActionRouterBase.h"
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
		PreMapHandle = FCoreUObjectDelegates::PreLoadMap.AddUObject(this, &UBayUISubsystem::OnPreLoadMap);
		TickHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &UBayUISubsystem::Tick));
	}
}

void UBayUISubsystem::Deinitialize()
{
	FCoreUObjectDelegates::PostLoadMapWithWorld.Remove(MapHandle);
	FCoreUObjectDelegates::PreLoadMap.Remove(PreMapHandle);
	FTSTicker::GetCoreTicker().RemoveTicker(TickHandle);
	if (Root) { Root->RemoveFromParent(); }
	Root = nullptr;
	SimSource = nullptr;
	Super::Deinitialize();
}

void UBayUISubsystem::OnPostLoadMap(UWorld* World)
{
	if (!World || World->GetGameInstance() != GetGameInstance()) { return; }
	if (Root) { Root->RemoveFromParent(); Root = nullptr; }   // 맵을 다시 읽으면 새로
	bBlocking = false;
	LastTop = EBayUILayer::Game;
	APlayerController* PC = GetGameInstance()->GetFirstLocalPlayerController(World);
	if (!PC) { UE_LOG(LogBayUI, Warning, TEXT("ui-01a: 로컬 플레이어 컨트롤러 없음 — UI 안 붙임")); return; }
	Root = CreateWidget<UBayUIRoot>(PC, UBayUIRoot::StaticClass(), TEXT("BayUIRoot"));
	Root->AddToPlayerScreen(0);   // 슬레이트가 여기서 만들어진다 → 층이 생김
	// t6: 시뮬 (해변) 이 있으면 HUD, 없으면 타이틀 (플래그 없는 실행 · 타이틀로). 시뮬은 BeginPlay 에서 등록 — PostLoadMapWithWorld 는 그 뒤
	if (GetSimSource())
	{
		Push(EBayUILayer::Game, UBayHud::StaticClass());
		UE_LOG(LogBayUI, Display, TEXT("ui-01a: UI 루트 · HUD 붙임 (%s)"), *World->GetMapName());
	}
	else
	{
		Push(EBayUILayer::Menu, UBayTitleScreen::StaticClass());   // 막음 (Game 입력 뺌) — 멈출 시뮬은 없음
		UE_LOG(LogBayUI, Display, TEXT("ui-01a: UI 루트 · 타이틀 붙임 (%s · 시뮬 없음)"), *World->GetMapName());
	}
}

void UBayUISubsystem::OnPreLoadMap(const FString& MapName)
{
	// 맵을 바꾸면 예전 시뮬은 곧 사라진다 — 새 맵의 SandWaves 가 BeginPlay 에서 다시 등록 (안 하면 타이틀). Deinitialize 의 해제에 기대지 않음
	SimSource = nullptr;
}

UCommonActivatableWidget* UBayUISubsystem::Push(EBayUILayer L, TSubclassOf<UCommonActivatableWidget> C)
{
	UCommonActivatableWidgetStack* S = Root ? Root->GetLayer(L) : nullptr;
	UCommonActivatableWidget* W = S && C ? S->AddWidget<UCommonActivatableWidget>(C) : nullptr;
	UpdateBlocking();   // 연 프레임부터 시뮬 멈춤 (닫힘은 틱에서)
	return W;
}

void UBayUISubsystem::Confirm(const FText& Message, TFunction<void(bool)> Done)
{
	UBayConfirm* C = Cast<UBayConfirm>(Push(EBayUILayer::Modal, UBayConfirm::StaticClass()));
	if (!C)
	{
		if (Done) { Done(false); }
		return;
	}
	C->Setup(Message, MoveTemp(Done));
}

void UBayUISubsystem::Confirm3(const FText& Message, const FText& YesLabel, const FText& AltLabel, const FText& NoLabel, bool bYesEnabled, TFunction<void(EBayConfirmChoice)> Done)
{
	UBayConfirm* C = Cast<UBayConfirm>(Push(EBayUILayer::Modal, UBayConfirm::StaticClass()));
	if (!C)
	{
		if (Done) { Done(EBayConfirmChoice::No); }
		return;
	}
	C->Setup3(Message, YesLabel, AltLabel, NoLabel, bYesEnabled, MoveTemp(Done));
}

bool UBayUISubsystem::Tick(float DeltaTime)
{
	UpdateBlocking();
	return true;
}

void UBayUISubsystem::UpdateBlocking()
{
	if (!Root) { return; }
	UWorld* World = Root->GetWorld();
	ABayPlayerController* PC = World ? Cast<ABayPlayerController>(GetGameInstance()->GetFirstLocalPlayerController(World)) : nullptr;
	const bool bBlock = GetActiveWidget(EBayUILayer::Menu) || GetActiveWidget(EBayUILayer::Modal);
	IBaySimSource* Src = GetSimSource();
	if (bBlock != bBlocking || (Src && Src->IsSimPaused() != bBlock))
	{
		bBlocking = bBlock;
		if (Src) { Src->SetSimPaused(bBlock); }
		if (PC) { PC->SetGameInputEnabled(!bBlock); }
	}
	// 원형 메뉴 · 메뉴가 닫혀 Game 층만 남음 → 놀이 입력 설정으로. HUD 는 포커스를 안 잡아 CommonUI 의 활성 루트가 못 되므로
	// 마지막 메뉴의 설정 (Menu · NoCapture) 이 남는다 — 여기서 직접 되돌린다
	const EBayUILayer Top = TopActiveLayer();
	if (Top == EBayUILayer::Game && LastTop != EBayUILayer::Game && PC)
	{
		if (UCommonUIActionRouterBase* Router = PC->GetLocalPlayer() ? PC->GetLocalPlayer()->GetSubsystem<UCommonUIActionRouterBase>() : nullptr)
		{
			Router->SetActiveUIInputConfig(UBayHud::GameplayInputConfig());
		}
		FSlateApplication::Get().SetAllUserFocusToGameViewport();
	}
	LastTop = Top;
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

FString UBayUISubsystem::DescribeLayer(EBayUILayer L) const
{
	if (!Root) { return TEXT("루트 없음"); }
	const UCommonActivatableWidgetStack* S = Root->GetLayer(L);
	if (!S) { return FString::Printf(TEXT("층 없음 (루트 화면 %d · 루트 월드 %p)"), Root->IsInViewport(), Root->GetWorld()); }
	const UCommonActivatableWidget* Top = S->GetActiveWidget();
	return FString::Printf(TEXT("스택 %d · 맨 위 %s · 활성 %d · 스택 화면 %d · 루트 화면 %d · 루트 월드 %p"), S->GetNumWidgets(), Top ? *Top->GetClass()->GetName() : TEXT("없음"),
		Top && Top->IsActivated(), S->GetCachedWidget().IsValid(), Root->IsInViewport(), Root->GetWorld());
}

UBayUISubsystem* UBayUISubsystem::Get(const UObject* WorldContext)
{
	const UWorld* W = GEngine && WorldContext ? GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::ReturnNull) : nullptr;
	const UGameInstance* GI = W ? W->GetGameInstance() : nullptr;
	return GI ? GI->GetSubsystem<UBayUISubsystem>() : nullptr;
}
