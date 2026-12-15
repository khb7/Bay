// ui-01a 화면 시험 실행기 — `-game -uiscript=<이름> [-uishot=<폴더>]`.
//   시나리오 = 단계 (FBayUIStep) 목록. 단계는 프레임마다 불리고 true 면 다음 단계로. 항목마다 `UITEST <이름> PASS|FAIL <이유>`,
//   끝에 `UITEST DONE <PASS 수>/<전체>` 를 쓰고 게임을 끝낸다. 시나리오 표는 BayUIScript.cpp 의 GScenarios (이름 → 만드는 함수)
//   t6: 실행기는 GameInstance 서브시스템 — 맵을 다시 열어도 (타이틀 ↔ 해변) 단계가 이어진다. R.World = 지금 게임 월드 (틱마다 갱신)
#pragma once

#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "BaySimSource.h"
#include "BayUIScript.generated.h"

class ABayPlayerController;

/** 시나리오가 보는 시뮬 — UBayUISubsystem 에 등록된 IBaySimSource 의 역할을 한데 모은 얇은 창 (solid-01 후속 7: 시험이 SandWaves 구체형을 몰라도 되게) */
struct FBaySimView
{
	IBaySimHud* Hud = nullptr; IBaySimPause* Pause = nullptr; IBaySimSave* Save = nullptr; IBaySimUndo* UndoR = nullptr; IBaySimTestProbe* Probe = nullptr;
	void GetHudData(FBayHudData& Out) const { Hud->GetHudData(Out); }
	bool IsSimPaused() const { return Pause->IsSimPaused(); }
	bool CanSave(FText& WhyNot) const { return Save->CanSave(WhyNot); }
	void BeginCaptureState(TFunction<void(TSharedPtr<FBayBeachState>)> Done) const { Save->BeginCaptureState(MoveTemp(Done)); }
	bool ApplyState(const FBayBeachState& S, FText& Err) const { return Save->ApplyState(S, Err); }
	bool IsToolHeld() const { return Save->IsToolHeld(); }
	bool CanUndo(FText& WhyNot) const { return UndoR->CanUndo(WhyNot); }
	int32 UndoDepth() const { return UndoR->UndoDepth(); }
	int32 RedoDepth() const { return UndoR->RedoDepth(); }
	int32 UndoMaxDepth() const { return UndoR->UndoMaxDepth(); }
	void GetToolTotals(double& D, double& P, float& W) const { Probe->GetToolTotals(D, P, W); }
	float GetHandM3() const { return Probe->GetHandM3(); }
	void TestDownloadBed(TArray<float>& Out) const { Probe->TestDownloadBed(Out); }
	const FBayLoadInfo& GetLoadInfo() const { return Probe->GetLoadInfo(); }
};

struct FBayUIScriptRun
{
	UWorld* World = nullptr;
	int32 MapLoads = 0;   // PostLoadMap 횟수 (새 월드 판정 — 주소는 다시 쓰일 수 있음)
	FString ShotDir;
	int32 NPass = 0, NTotal = 0;
	int32 StepFrame = 0;          // 지금 단계가 불린 횟수 (처음 0)
	double StepStart = 0.0;       // 지금 단계 시작 (실시간 s)
	double StepLimit = 30.0;      // 단계 시간 한도 (넘으면 Timeout FAIL). 단계가 늘릴 수 있음 (perf 60 s)
	bool bStop = false;           // 단계가 켜면 남은 단계를 건너뛰고 끝냄 (예: UI 없는 실행)
	double WallDt = 0.0;          // ui-02 t5: 앞 스크립트 틱 → 이 틱 벽 시간 (s) — 앞 프레임의 일 (클릭 콜백 포함) 이 다 들어감. FApp Δt 는 한 프레임 끊김을 못 봄
	double LastWall = 0.0;
	mutable FBaySimView Sim;               // SimView(R) 가 틱마다 채움 (등록된 시뮬이 없으면 SimView 는 nullptr)
	TArray<TFunction<void()>> Cleanup;   // 끝날 때 (FAIL 로 멈춰도) 부름 — 시나리오가 바꾼 설정을 되돌림

	ABayPlayerController* PC() const;
	double StepTime() const { return FPlatformTime::Seconds() - StepStart; }
	void Check(const TCHAR* Name, bool bOk, const FString& Why = FString());
	/** -uishot 폴더가 있으면 <폴더>/<이름>.png */
	void Shot(const TCHAR* Name);
};

using FBayUIStep = TFunction<bool(FBayUIScriptRun&)>;

/** 가짜 입력 — Slate 에 넣는다 (CommonInput 전처리기 → 게임 뷰포트 → PlayerInput, 실제 장치와 같은 길). 좌표 = 뷰포트 픽셀 */
namespace BayUIInject
{
	void MouseMove(const FVector2D& Px);                    // OS 커서도 옮긴다 (Slate 가 프레임마다 실제 커서로 합성 이동을 만듦)
	void MouseButton(const FKey& Key, bool bDown, const FVector2D& Px);
	void Key(const FKey& Key, bool bDown, bool bRepeat = false);   // bRepeat: 쥔 동안 오는 반복 누름 (실제 패드 · 키보드처럼)
	void Wheel(float Notches, const FVector2D& Px);                 // 휠 칸 (+ 위)
	void Analog(const FKey& Key, float Value);
	FVector2D FromAbs(const FVector2D& Abs);                        // Slate 절대 좌표 → 뷰포트 픽셀
	FVector2D ToAbs(const FVector2D& Px);                           // 뷰포트 픽셀 → Slate 절대 좌표
}

UCLASS()
class UBayUIScriptSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

private:
	/** 첫 게임 맵이 열리면 시작 (예전 월드 서브시스템의 OnWorldBeginPlay 자리 — PostLoadMapWithWorld 는 BeginPlay 뒤) */
	void OnPostLoadMap(UWorld* World);
	void Start(UWorld& World);
	bool Tick(float DeltaTime);
	void Finish();

	FBayUIScriptRun Run;
	TArray<FBayUIStep> Steps;
	int32 StepIdx = 0, ExitFrames = -1;
	FTSTicker::FDelegateHandle TickHandle;
	FDelegateHandle MapHandle;
	bool bStarted = false;
};
