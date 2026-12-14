// ui-01a t3 — UI 바탕: 루트 위젯 (레이어 4 단) 을 만들어 첫 로컬 플레이어 뷰포트에 붙이고, Game 층에 HUD 를 올린다.
//   t6: 시뮬 소스가 없으면 (플래그 없는 실행 · 타이틀로) HUD 대신 타이틀을 Menu 층에.
//   BayShouldShowUI 가 참일 때만 (-noui · -sandwavesshot · -sandplay · 커맨드릿은 루트 없음). 시뮬 소스 (IBaySimSource) 등록처
#pragma once

#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "UObject/WeakInterfacePtr.h"
#include "BayUIRoot.h"
#include "BaySimSource.h"
#include "BayUISubsystem.generated.h"

class UCommonActivatableWidget;
enum class EBayConfirmChoice : uint8;   // BayConfirm.h

UCLASS()
class UBayUISubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** 층에 위젯을 올린다 (그 층 맨 위로 · 활성). 루트가 없으면 null */
	UCommonActivatableWidget* Push(EBayUILayer L, TSubclassOf<UCommonActivatableWidget> C);
	/** SandWaves OnWorldBeginPlay 끝에서 등록 · Deinitialize 에서 nullptr. 약한 포인터 (ui-02 t6 M6) — 소스 UObject 가 사라지면 null */
	void SetSimSource(IBaySimSource* S) { SimSource = S ? TWeakInterfacePtr<IBaySimSource>(S) : nullptr; }
	IBaySimSource* GetSimSource() const { return SimSource.Get(); }
	// solid-01 후속 4: 쓰는 쪽은 필요한 역할만 (등록이 없으면 nullptr)
	IBaySimHud* GetSimHud() const { IBaySimSource* S = SimSource.Get(); return S ? S->GetHud() : nullptr; }
	IBaySimPause* GetSimPause() const { IBaySimSource* S = SimSource.Get(); return S ? S->GetPause() : nullptr; }
	IBaySimSave* GetSimSave() const { IBaySimSource* S = SimSource.Get(); return S ? S->GetSave() : nullptr; }
	IBaySimUndo* GetSimUndo() const { IBaySimSource* S = SimSource.Get(); return S ? S->GetUndo() : nullptr; }
	/** 활성 위젯이 있는 가장 높은 층 (없으면 Game) — 시험용 */
	EBayUILayer TopActiveLayer() const;
	UCommonActivatableWidget* GetActiveWidget(EBayUILayer L) const;
	bool HasRoot() const { return Root != nullptr; }
	/** 시험 진단용 (ui-02 t3): 층 스택 위젯 수 · 맨 위 위젯 클래스 · 활성 여부 · 루트가 화면에 붙었나 */
	FString DescribeLayer(EBayUILayer L) const;

	/** 확인창 (Modal 층): Message + 예 · 아니요. 누른 뒤 (창이 닫힌 다음) Done(예?). Back (Esc · B) = 아니요. 루트가 없으면 바로 Done(false) */
	void Confirm(const FText& Message, TFunction<void(bool)> Done);
	/** ui-02 t4 세 갈래 확인창 (UBayConfirm::Setup3). 루트가 없으면 바로 Done(No) */
	void Confirm3(const FText& Message, const FText& YesLabel, const FText& AltLabel, const FText& NoLabel, bool bYesEnabled, TFunction<void(EBayConfirmChoice)> Done);
	/** Menu · Modal 층에 뭔가 떠서 시뮬을 멈추고 Game 입력을 뺀 상태인가 */
	bool IsBlocking() const { return bBlocking; }

	static UBayUISubsystem* Get(const UObject* WorldContext);

private:
	void OnPostLoadMap(UWorld* World);
	void OnPreLoadMap(const FString& MapName);
	bool Tick(float DeltaTime);
	/** Menu · Modal 이 떠 있으면 시뮬 멈춤 + Game 입력 뺌, 다 닫히면 되돌림. Game 층만 남게 되면 놀이 입력 설정 (마우스 가둠 · 포커스) 으로 */
	void UpdateBlocking();

	UPROPERTY()
	TObjectPtr<UBayUIRoot> Root = nullptr;
	TWeakInterfacePtr<IBaySimSource> SimSource;
	FDelegateHandle MapHandle, PreMapHandle;
	FTSTicker::FDelegateHandle TickHandle;
	bool bBlocking = false;
	EBayUILayer LastTop = EBayUILayer::Game;
};
