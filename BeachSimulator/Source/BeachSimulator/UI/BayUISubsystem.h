// ui-01a t3 — UI 바탕: 루트 위젯 (레이어 4 단) 을 만들어 첫 로컬 플레이어 뷰포트에 붙이고, Game 층에 HUD 를 올린다.
//   BayShouldShowUI 가 참일 때만 (-noui · -sandwavesshot · -sandplay · 커맨드릿은 루트 없음). 시뮬 소스 (IBaySimSource) 등록처
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "BayUIRoot.h"
#include "BaySimSource.h"
#include "BayUISubsystem.generated.h"

class UCommonActivatableWidget;

UCLASS()
class UBayUISubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** 층에 위젯을 올린다 (그 층 맨 위로 · 활성). 루트가 없으면 null */
	UCommonActivatableWidget* Push(EBayUILayer L, TSubclassOf<UCommonActivatableWidget> C);
	/** SandWaves OnWorldBeginPlay 끝에서 등록 · Deinitialize 에서 nullptr */
	void SetSimSource(IBaySimSource* S) { SimSource = S; }
	IBaySimSource* GetSimSource() const { return SimSource; }
	/** 활성 위젯이 있는 가장 높은 층 (없으면 Game) — 시험용 */
	EBayUILayer TopActiveLayer() const;
	UCommonActivatableWidget* GetActiveWidget(EBayUILayer L) const;
	bool HasRoot() const { return Root != nullptr; }

	static UBayUISubsystem* Get(const UObject* WorldContext);

private:
	void OnPostLoadMap(UWorld* World);

	UPROPERTY()
	TObjectPtr<UBayUIRoot> Root = nullptr;
	IBaySimSource* SimSource = nullptr;
	FDelegateHandle MapHandle;
};
