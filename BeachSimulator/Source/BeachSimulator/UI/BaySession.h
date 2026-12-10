// ui-01a t6 — 세션: 해변을 열지, 어떤 인자로 열지 (설계 §5.6 · §6). 플래그 없는 실행 = 타이틀부터 — "새 해변" 은 README 게임 실행 기본값
//   (`-sandwaves -nest`) 을 명령줄 대신 데이터로 넘기고 같은 맵을 다시 연다. USandWavesSubsystem 이 ShouldCreateSubsystem · OnWorldBeginPlay 에서 읽는다
//   (LoadMap 은 SetGameInstance 를 InitWorld 앞에서 함 → 월드 서브시스템을 만들 때 Outer 월드의 GameInstance 로 세션을 찾을 수 있다)
//   ui-02 t4: 지금 해변 (id · 이름) · 불러오기 (PendingLoadId → 맵 다시 엶 → SandWaves 가 파일을 읽어 첫 Tick 전에 적용) · 저장 (SaveNow — 자동 저장도 이걸 부른다)
//   ui-02 t5: 자동 저장 (UI/BayAutosave 판단 — 간격 · 손님 퇴장 · 누르는 중 미룸). 방장은 손님이 있어도, 손님 · 입자 · UI 없는 실행은 안 함 (CanSave)
#pragma once

#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "BayAutosave.h"
#include "BaySession.generated.h"

struct FBayBeachState;
class FBayThumbShot;

UCLASS()
class UBaySession : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** StartNewBeach(자동 이름) */
	void StartDefaultBeach();
	/** ui-02 t4: 새 해변 — 새 id (파일은 첫 저장 때) · 이름 → PendingArgs = DefaultBeachArgs → 같은 맵 OpenLevel. 저장 중이면 저장이 끝난 뒤 (ui-02 t6) */
	void StartNewBeach(const FString& Name);
	/** ui-02 t4: 저장한 해변 불러오기 — 머리 · 지문 검사 → PendingLoadId · PendingArgs = 파일 인자 → 같은 맵. 안 되면 false + 이유 (해변 그대로).
	 *  저장 중이면 검사만 하고 true — 저장이 끝난 뒤 다시 검사해 연다 (ui-02 t6: 쓰는 도중 맵을 바꾸지 않음) */
	bool LoadBeach(const FString& Id, FText& OutErr);
	/** PendingArgs 비움 → 같은 맵 OpenLevel (지금 해변 잊음). 저장 중이면 저장이 끝난 뒤 */
	void ReturnToTitle();
	/** PendingArgs 비어 있지 않음 */
	bool HasBeach() const { return !PendingArgs.IsEmpty(); }
	const FString& GetBeachArgs() const { return PendingArgs; }
	/** 세션이 한 번이라도 정했나 (StartDefaultBeach · ReturnToTitle). 안 정했으면 명령줄이 정한다 (플래그 실행) */
	bool HasDecided() const { return bDecided; }

	// ui-02 t4 지금 해변 · 불러오기
	const FString& GetCurrentBeachId() const { return CurrentBeachId; }
	const FString& GetCurrentName() const { return CurrentName; }
	const FString& GetPendingLoadId() const { return PendingLoadId; }
	/** SandWaves 가 시작할 때 가져감 (한 번) */
	FString TakePendingLoadId() { FString Id = MoveTemp(PendingLoadId); PendingLoadId.Reset(); return Id; }
	/** 불러오기 실패 (파일 · 적용) — 지금 해변 id 를 잊는다 (기본 장면이 그 파일을 덮지 않게) */
	void OnLoadFailed(const FString& Id, const FString& Why);

	// ui-02 t4 저장 (설계 §3.1: 방장이 저장 — 손님이 있어도 (최종 리뷰 I1). 손님은 안 됨. 불러오기 · 적용 · 되돌리기만 혼자일 때 (BayNetAllowsApply))
	/** 지금 저장할 수 있나 — 아니면 이유 (저장 중 · 해변 없음 · CanSave: UI 없는 실행 · 입자 · 손님) */
	bool CanSaveNow(FText& OutWhy) const;
	/** 지금 해변 저장: 상태 뜨기 (비동기) + 썸네일 → 일꾼 스레드에서 파일 쓰기 → 게임 스레드에서 Done(성공, 이유). 시작 못 하면 false (Done 안 부름) */
	bool SaveNow(TFunction<void(bool bOk, const FText& Err)> Done = nullptr);
	bool IsSaving() const { return bSaving; }
	/** 마지막 저장 결과 (HUD 알림) — 끝날 때마다 Serial 하나 더 */
	int32 GetSaveSerial() const { return SaveSerial; }
	bool GetLastSaveOk() const { return bLastSaveOk; }
	const FText& GetLastSaveNote() const { return LastSaveNote; }
	/** 시험용: 마지막 저장의 썸네일 바이트 · 걸린 시간 (s) · 상태 뜨기 · 파일 쓰기 시간 */
	int32 GetLastThumbBytes() const { return LastThumbBytes; }
	double GetLastSaveSec() const { return LastSaveSec; }

	// ui-02 t5 자동 저장
	/** 손님 하나 나감 (SandWaves 가 방장 세션 OnClientLeft 에 연결) — 다음 틱에 저장 한 번 (누르는 중이면 뗀 뒤) */
	void RequestGuestLeaveSave();
	/** 지금 저장이 자동 저장인가 (HUD "자동 저장 중…") */
	bool IsAutoSaving() const { return bSaving && bAutoInFlight; }
	// 시험용
	const FBayAutosaveClock& GetAutosave() const { return Autosave; }
	/** 이 해변에서 자동 저장 시계가 센 플레이 시간 (s, 멈춤 뺌) · 마지막 자동 저장 시작 때의 그 값 · 이유 · 시작 횟수 */
	double GetPlaySec() const { return PlaySec; }
	double GetLastAutosavePlaySec() const { return LastAutosavePlaySec; }
	EBayAutosaveReason GetLastAutosaveReason() const { return LastAutosaveReason; }
	int32 GetAutosaveStarts() const { return AutosaveStarts; }
	/** 시험용 (최종 리뷰 I2): 켜면 CanSaveNow 가 "시험: 저장 막음" 으로 거부 — 확인창이 떠 있는 사이 저장할 수 없게 되는 경우 */
	void SetTestSaveBlocked(bool b) { bTestSaveBlocked = b; }

	static constexpr const TCHAR* DefaultBeachArgs = TEXT("-sandwaves -nest");   // 설계 §6: README 게임 실행 기본값을 데이터로
	static UBaySession* Get(const UObject* WorldContext);

private:
	bool TickAutosave(float Dt);
	void OnMapLoaded(UWorld* World);
	void ReopenMap();
	bool TickSave(float Dt);
	void TryWrite();
	void FinishSave(bool bOk, const FText& Note);
	/** ui-02 t6: 저장 중에 고른 맵 바꾸기 (타이틀로 · 불러오기 · 새 해변) — 저장이 끝나면 (성공 · 실패) 마지막 것 하나 */
	void DeferUntilSaved(TFunction<void()> Fn, const TCHAR* What);

	FString PendingArgs;
	bool bDecided = false;
	FString CurrentBeachId, CurrentName, PendingLoadId;
	// 저장 진행
	bool bSaving = false, bStateDone = false;
	bool bTestSaveBlocked = false;
	TFunction<void()> AfterSave;   // ui-02 t6: 저장이 끝난 뒤 할 맵 바꾸기 (예전 bReturnAfterSave)
	TSharedPtr<FBayBeachState> SaveState;
	TSharedPtr<FBayThumbShot, ESPMode::ThreadSafe> Thumb;
	TArray<TFunction<void(bool, const FText&)>> SaveDone;
	FString SaveId, SaveName;
	double SaveStart = 0.0;
	double ThumbMs = -1.0, StateMs = -1.0;   // 저장 진단 (로그)
	FTSTicker::FDelegateHandle SaveTick;
	int32 SaveSerial = 0;
	bool bLastSaveOk = false;
	FText LastSaveNote;
	int32 LastThumbBytes = 0;
	double LastSaveSec = 0.0;
	// 자동 저장
	FBayAutosaveClock Autosave;
	FTSTicker::FDelegateHandle AutosaveTick;
	FDelegateHandle MapLoadedHandle;
	double AutosaveWall = 0.0, PlaySec = 0.0, LastAutosavePlaySec = -1.0;
	bool bAutoInFlight = false;
	EBayAutosaveReason LastAutosaveReason = EBayAutosaveReason::None;
	int32 AutosaveStarts = 0;
};

/** 해변 인자: 세션이 정했으면 세션 인자 (빈 = 타이틀), 아니면 명령줄 */
const TCHAR* BayBeachCmd(const UBaySession* Session, const TCHAR* CommandLine);
const TCHAR* BayBeachCmd(bool bDecided, const FString& SessionArgs, const TCHAR* CommandLine);
/** 이 인자로 USandWavesSubsystem 을 만드나 (-sandwaves) */
bool BayWantsSandWaves(const TCHAR* Cmd);
