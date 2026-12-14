#include "BaySession.h"
#include "BayBeachState.h"
#include "BayGameUserSettings.h"
#include "BaySaveFiles.h"
#include "BayUISubsystem.h"
#include "BayUndo.h"
#include "../Net/SandNetSession.h"
#include "Async/Async.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "HAL/IConsoleManager.h"
#include "UObject/Package.h"
#include "UObject/UObjectGlobals.h"

DEFINE_LOG_CATEGORY_STATIC(LogBaySession, Log, All);

#define LOCTEXT_NAMESPACE "Bay"

namespace
{
	TAutoConsoleVariable<float> CVarBayAutosaveSeconds(TEXT("Bay.AutosaveSeconds"), 0.f, TEXT("ui-02 t5 시험용: 자동 저장 간격 (s). 0 = 설정 (분)"), ECVF_Default);
}

void UBaySession::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	if (!IsRunningCommandlet())
	{
		AutosaveTick = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &UBaySession::TickAutosave));
		MapLoadedHandle = FCoreUObjectDelegates::PostLoadMapWithWorld.AddUObject(this, &UBaySession::OnMapLoaded);
	}
}

void UBaySession::Deinitialize()
{
	if (AutosaveTick.IsValid()) { FTSTicker::GetCoreTicker().RemoveTicker(AutosaveTick); AutosaveTick.Reset(); }
	FCoreUObjectDelegates::PostLoadMapWithWorld.Remove(MapLoadedHandle);
	if (SaveTick.IsValid()) { FTSTicker::GetCoreTicker().RemoveTicker(SaveTick); SaveTick.Reset(); }
	Thumb.Reset();
	Super::Deinitialize();
}

void UBaySession::StartDefaultBeach()
{
	StartNewBeach(BaySaveFiles::DefaultName());
}

void UBaySession::StartNewBeach(const FString& Name)
{
	if (bSaving) { DeferUntilSaved([this, Name]() { StartNewBeach(Name); }, TEXT("새 해변")); return; }   // ui-02 t6: 쓰는 도중 맵을 바꾸지 않음 (ReturnToTitle 과 같이)
	PendingArgs = DefaultBeachArgs;
	bDecided = true;
	PendingLoadId.Reset();
	CurrentBeachId = BaySaveFiles::NewId();   // 파일은 첫 저장 때
	CurrentName = BayClampBeachName(Name);   // ui-02 t5 (R6): 64 글자 상한
	if (CurrentName.IsEmpty()) { CurrentName = BaySaveFiles::DefaultName(); }
	UE_LOG(LogBaySession, Display, TEXT("ui-02 새 해변 '%s' (id %s)"), *CurrentName, *CurrentBeachId);
	ReopenMap();
}

bool UBaySession::LoadBeach(const FString& Id, FText& OutErr)
{
	FBaySaveHeader H;
	FString E;
	if (!BaySaveFiles::ReadHeader(Id, H, E)) { OutErr = FText::Format(LOCTEXT("LoadNoFile", "불러올 수 없음: {0}"), FText::FromString(E)); return false; }
	FText Why;
	if (!BaySaveFiles::CheckLoadable(H, Why)) { OutErr = Why; return false; }
	if (!BayWantsSandWaves(*H.Args)) { OutErr = LOCTEXT("LoadNoBeach", "해변 인자가 없는 파일"); return false; }
	if (bSaving)   // ui-02 t6: 저장이 끝난 뒤 다시 검사하고 연다 (그 사이 파일이 바뀌었을 수 있음 — 같은 id 를 쓰는 중이면 새 파일로)
	{
		DeferUntilSaved([this, Id]()
		{
			FText E;
			if (!LoadBeach(Id, E)) { UE_LOG(LogBaySession, Warning, TEXT("ui-02 저장 뒤 불러오기 실패 (id %s): %s"), *Id, *E.ToString()); }
		}, TEXT("불러오기"));
		return true;
	}
	PendingLoadId = Id;
	PendingArgs = H.Args;   // 파일의 (정규화한) 장면 인자로 장면을 만든다
	bDecided = true;
	CurrentBeachId = Id;
	CurrentName = H.Name;
	UE_LOG(LogBaySession, Display, TEXT("ui-02 불러오기 '%s' (id %s%s · 인자 '%s' · 시뮬 %.2f s)"), *H.Name, *Id, H.bFromBak ? TEXT(" · .bak") : TEXT(""), *H.Args, H.SimTime);
	ReopenMap();
	return true;
}

void UBaySession::OnLoadFailed(const FString& Id, const FString& Why)
{
	UE_LOG(LogBaySession, Error, TEXT("ui-02 불러오기 실패 (id %s): %s — 이 해변은 새 id 로 (파일을 덮지 않게)"), *Id, *Why);
	if (CurrentBeachId == Id) { CurrentBeachId.Reset(); CurrentName.Reset(); }
}

void UBaySession::ReturnToTitle()
{
	if (bSaving) { DeferUntilSaved([this]() { ReturnToTitle(); }, TEXT("타이틀로")); return; }   // 저장이 끝난 뒤 (파일 쓰기 도중 맵을 바꾸지 않음)
	PendingArgs.Reset();
	bDecided = true;
	CurrentBeachId.Reset(); CurrentName.Reset(); PendingLoadId.Reset();
	ReopenMap();
}

void UBaySession::DeferUntilSaved(TFunction<void()> Fn, const TCHAR* What)
{
	UE_LOG(LogBaySession, Display, TEXT("ui-02 저장 중 — %s 는 저장이 끝난 뒤"), What);
	AfterSave = MoveTemp(Fn);   // 마지막에 고른 것
}

void UBaySession::ReopenMap()
{
	// 같은 맵을 다시 연다 (GameDefaultMap = /Engine/Maps/Templates/OpenWorld). OpenLevel 은 다음 엔진 틱에 LoadMap — 부른 쪽 (단추 콜백) 이 끝난 뒤
	UWorld* World = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
	if (!World) { UE_LOG(LogBaySession, Warning, TEXT("ui-01a: 월드 없음 — 맵을 못 엶")); return; }
	const FString Map = UWorld::RemovePIEPrefix(World->GetOutermost()->GetName());
	UE_LOG(LogBaySession, Display, TEXT("ui-01a: 맵 다시 엶 %s · 해변 인자 '%s'"), *Map, *PendingArgs);
	UGameplayStatics::OpenLevel(World, FName(*Map));
}

// ---- ui-02 t4 저장 ----

bool UBaySession::CanSaveNow(FText& OutWhy) const
{
	if (bSaving) { OutWhy = LOCTEXT("SaveBusy", "저장 중"); return false; }
	if (bTestSaveBlocked) { OutWhy = LOCTEXT("SaveTestBlocked", "시험: 저장 막음"); return false; }
	const UBayUISubsystem* UI = GetGameInstance() ? GetGameInstance()->GetSubsystem<UBayUISubsystem>() : nullptr;
	const IBaySimSave* Src = UI ? UI->GetSimSave() : nullptr;
	if (!Src) { OutWhy = LOCTEXT("SaveNoSim", "해변이 없음"); return false; }
	if (!Src->CanSave(OutWhy)) { return false; }   // UI 없는 실행 · 입자 · 손님. 손님 있는 방장은 저장함 (설계 §3.1 · 최종 리뷰 I1) — 막는 건 불러오기 · 적용 · 되돌리기 (BayNetAllowsApply)
	return true;
}

bool UBaySession::SaveNow(TFunction<void(bool, const FText&)> Done)
{
	if (bSaving)
	{
		if (Done) { SaveDone.Add(MoveTemp(Done)); }   // 진행 중인 저장에 붙음 (같은 상태)
		return true;
	}
	FText Why;
	if (!CanSaveNow(Why)) { UE_LOG(LogBaySession, Display, TEXT("ui-02 저장 안 함: %s"), *Why.ToString()); return false; }
	UBayUISubsystem* UI = GetGameInstance()->GetSubsystem<UBayUISubsystem>();
	IBaySimSave* Src = UI->GetSimSave();
	if (CurrentBeachId.IsEmpty())   // 플래그 실행 · 불러오기 실패 뒤 — 새 파일
	{
		CurrentBeachId = BaySaveFiles::NewId();
		if (CurrentName.IsEmpty()) { CurrentName = BaySaveFiles::DefaultName(); }
	}
	bSaving = true; bStateDone = false; SaveState.Reset(); ThumbMs = StateMs = -1.0;
	bAutoInFlight = false;   // 자동 저장이면 TickAutosave 가 곧 켬
	SaveId = CurrentBeachId; SaveName = CurrentName;
	SaveStart = FPlatformTime::Seconds();
	if (Done) { SaveDone.Add(MoveTemp(Done)); }
	// 썸네일 (다음 프레임 게임 화면 → 줄여 readback) 과 상태 뜨기를 같이 건다. 둘 다 게임 스레드를 기다리게 하지 않는다
	UWorld* World = GetGameInstance()->GetWorld();
	Thumb = MakeShared<FBayThumbShot, ESPMode::ThreadSafe>();
	if (!Thumb->Begin(World, World ? GetGameInstance()->GetFirstLocalPlayerController(World) : nullptr)) { UE_LOG(LogBaySession, Warning, TEXT("ui-02 저장: 썸네일 못 찍음 — 없이 저장")); }
	TWeakObjectPtr<UBaySession> Self(this);
	SaveTick = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &UBaySession::TickSave));
	Src->BeginCaptureState([Self](TSharedPtr<FBayBeachState> S)
	{
		if (UBaySession* Ses = Self.Get()) { Ses->SaveState = S; Ses->bStateDone = true; }
	});
	UE_LOG(LogBaySession, Display, TEXT("ui-02 저장 시작 '%s' (id %s)"), *SaveName, *SaveId);
	return true;
}

bool UBaySession::TickSave(float Dt)
{
	if (!bSaving) { SaveTick.Reset(); return false; }
	const int32 T = Thumb.IsValid() ? Thumb->Poll() : 2;
	if (T != 0 && ThumbMs < 0.0) { ThumbMs = (FPlatformTime::Seconds() - SaveStart) * 1e3; UE_LOG(LogBaySession, Display, TEXT("ui-02 저장: 썸네일 %s %.0f ms (프레임 %llu)"), T == 1 ? TEXT("끝") : TEXT("실패"), ThumbMs, GFrameCounter); }
	if (bStateDone && StateMs < 0.0) { StateMs = (FPlatformTime::Seconds() - SaveStart) * 1e3; UE_LOG(LogBaySession, Display, TEXT("ui-02 저장: 상태 뜨기 끝 %.0f ms (프레임 %llu)"), StateMs, GFrameCounter); }
	if (!bStateDone)
	{
		if (FPlatformTime::Seconds() - SaveStart > 60.0) { SaveTick.Reset(); FinishSave(false, LOCTEXT("SaveTimeout", "해변 상태 뜨기 시간 초과")); return false; }
		return true;
	}
	if (!SaveState.IsValid()) { SaveTick.Reset(); FinishSave(false, LOCTEXT("SaveCaptureFail", "해변 상태를 뜨지 못함")); return false; }
	if (T == 0) { return true; }   // 썸네일 readback 기다림 (Poll 이 5 s 넘으면 실패로)
	SaveTick.Reset();
	TryWrite();
	return false;
}

void UBaySession::TryWrite()
{
	FBaySaveHeader H;
	H.Name = SaveName;
	H.LastPlayedUtc = FDateTime::UtcNow();
	const TConstArrayView<uint8> Time = FSandGridGpu::StateBuffer(SaveState->Inner, TEXT("Time"));
	H.SimTime = Time.Num() >= 12 ? ((const float*)Time.GetData())[2] : SaveState->EnvSimTime;   // 격자 시각 = 불러온 직후 HUD 시각
	TArray<FColor> Px;
	if (Thumb.IsValid()) { Px = MoveTemp(Thumb->Pixels); }
	Thumb.Reset();
	H.Fingerprint = BaySaveFiles::CurrentFingerprint(*SaveState);
	const TSharedPtr<FBayBeachState> S = MoveTemp(SaveState);
	const FString Id = SaveId;
	const double T0 = FPlatformTime::Seconds(), TCap = T0 - SaveStart;
	TWeakObjectPtr<UBaySession> Self(this);
	// 파일 쓰기는 일꾼 스레드 (77 MB — 게임 스레드를 막지 않게). 썸네일 PNG 압축도 거기서 (ui-02 t5: 게임 스레드 끊김). 끝나면 게임 스레드로
	Async(EAsyncExecution::ThreadPool, [Self, Id, H, S, T0, TCap, Px = MoveTemp(Px)]() mutable
	{
		FString Err;
		FBaySaveHeader Hw = H;
		Hw.ThumbPng = FBayThumbShot::EncodePng(MoveTemp(Px));
		const int32 ThumbBytes = Hw.ThumbPng.Num();
		const bool bOk = BaySaveFiles::Write(Id, Hw, *S, Err);
		const double TW = FPlatformTime::Seconds() - T0;
		AsyncTask(ENamedThreads::GameThread, [Self, bOk, Err, TW, TCap, Id, ThumbBytes]()
		{
			UE_LOG(LogBaySession, Display, TEXT("ui-02 저장 %s (id %s) · 뜨기+썸네일 %.0f ms · 파일 (PNG 포함) %.0f ms%s%s"), bOk ? TEXT("끝") : TEXT("실패"), *Id, TCap * 1e3, TW * 1e3, bOk ? TEXT("") : TEXT(" · "), *Err);
			if (UBaySession* Ses = Self.Get()) { Ses->LastThumbBytes = ThumbBytes; Ses->FinishSave(bOk, bOk ? FText::GetEmpty() : FText::FromString(Err)); }
		});
	});
}

void UBaySession::FinishSave(bool bOk, const FText& Err)
{
	bSaving = false;
	bStateDone = false;
	SaveState.Reset();
	Thumb.Reset();
	++SaveSerial;
	bLastSaveOk = bOk;
	if (bAutoInFlight) { LastSaveNote = bOk ? LOCTEXT("AutosaveDone", "자동 저장함") : FText::Format(LOCTEXT("AutosaveFailed", "자동 저장 실패 — {0}"), Err); }   // 실패는 HUD 에 4 s (파일은 Write 가 지킴 — 좋은 .bay · .bak 그대로)
	else { LastSaveNote = bOk ? LOCTEXT("SaveDone", "저장함") : FText::Format(LOCTEXT("SaveFailed", "저장 실패 — {0}"), Err); }
	if (!bOk && bAutoInFlight)
	{
		UE_LOG(LogBaySession, Warning, TEXT("ui-02 자동 저장 실패: %s — %.0f s 뒤 다시"), *Err.ToString(), FBayAutosaveClock::RetrySec);
		Autosave.OnFailed(LastAutosaveReason);   // ui-02 t6 (R7): 한 간격이 아니라 60 s 뒤 (손님 퇴장 요청은 남김)
	}
	bAutoInFlight = false;
	if (bOk) { Autosave.OnSaved(); }   // 저장 하나 (자동 · 수동) 끝 — 간격을 처음부터
	LastSaveSec = FPlatformTime::Seconds() - SaveStart;
	TArray<TFunction<void(bool, const FText&)>> Cbs = MoveTemp(SaveDone);
	SaveDone.Reset();
	for (TFunction<void(bool, const FText&)>& F : Cbs) { if (F) { F(bOk, Err); } }
	if (AfterSave) { TFunction<void()> F = MoveTemp(AfterSave); AfterSave = nullptr; F(); }   // ui-02 t6: 타이틀로 · 불러오기 · 새 해변 (Done 콜백 뒤 — 콜백이 새 저장을 시작했으면 다시 미뤄짐)
}

// ---- ui-02 t5 자동 저장 ----

void UBaySession::RequestGuestLeaveSave()
{
	Autosave.RequestGuestLeft();
	UE_LOG(LogBaySession, Display, TEXT("ui-02 자동 저장: 손님 나감 — 저장 요청"));
}

void UBaySession::OnMapLoaded(UWorld* World)
{
	if (!World || World->GetGameInstance() != GetGameInstance()) { return; }
	Autosave.Reset();   // 새 해변 (불러오기 · 새 해변 · 타이틀) — 간격 처음부터
	PlaySec = 0.0; LastAutosavePlaySec = -1.0; AutosaveWall = 0.0;
}

bool UBaySession::TickAutosave(float Dt)
{
	// 벽 시계 (엔진 Δt 는 끊긴 프레임을 덜 셀 수 있음) — 한 틱 1 s 상한 (중단점 · 창 끌기)
	const double Now = FPlatformTime::Seconds();
	const double Wall = AutosaveWall > 0.0 ? FMath::Min(Now - AutosaveWall, 1.0) : 0.0;
	AutosaveWall = Now;
	const UBayUISubsystem* UI = GetGameInstance() ? GetGameInstance()->GetSubsystem<UBayUISubsystem>() : nullptr;
	const IBaySimSave* Src = UI ? UI->GetSimSave() : nullptr;
	const IBaySimPause* Pause = UI ? UI->GetSimPause() : nullptr;
	if (!Src || !Pause) { return true; }   // 타이틀 · 맵 불러오는 중
	const UBayGameUserSettings* GS = UBayGameUserSettings::Get();
	FBayAutosaveInput In;
	In.bEnabled = GS ? GS->GetAutosave() : true;
	In.IntervalSec = BayAutosaveIntervalSec(CVarBayAutosaveSeconds.GetValueOnGameThread(), GS ? GS->GetAutosaveMinutes() : UBayGameUserSettings::AutosaveMinutesDefault);
	In.bSimRunning = !Pause->IsSimPaused();
	In.bToolHeld = Src->IsToolHeld();
	FText Why;
	In.bCanSave = CanSaveNow(Why);   // 방장은 손님이 있어도 (설계 §3.1 손님 퇴장 저장) — 손님 · 입자 · UI 없는 실행 · 저장 중이면 아님
	if (In.bSimRunning) { PlaySec += Wall; }
	const EBayAutosaveReason R = Autosave.Tick(Wall, In);
	if (R == EBayAutosaveReason::None) { return true; }
	LastAutosaveReason = R;
	LastAutosavePlaySec = PlaySec;
	++AutosaveStarts;
	UE_LOG(LogBaySession, Display, TEXT("ui-02 자동 저장 시작 (%s · 플레이 %.2f s · 간격 %.0f s)"), R == EBayAutosaveReason::GuestLeft ? TEXT("손님 나감") : TEXT("간격"), PlaySec, In.IntervalSec);
	if (SaveNow(nullptr)) { bAutoInFlight = true; }
	else
	{
		// CanSaveNow 를 막 통과했으니 드묾 — 그래도 보이게 (HUD 알림)
		++SaveSerial; bLastSaveOk = false;
		LastSaveNote = LOCTEXT("AutosaveNoStart", "자동 저장 실패 — 시작하지 못함");
		UE_LOG(LogBaySession, Warning, TEXT("ui-02 자동 저장: 시작하지 못함"));
		Autosave.OnFailed(R);
	}
	return true;
}

UBaySession* UBaySession::Get(const UObject* WorldContext)
{
	const UWorld* W = GEngine && WorldContext ? GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::ReturnNull) : nullptr;
	const UGameInstance* GI = W ? W->GetGameInstance() : nullptr;
	return GI ? GI->GetSubsystem<UBaySession>() : nullptr;
}

const TCHAR* BayBeachCmd(bool bDecided, const FString& SessionArgs, const TCHAR* CommandLine)
{
	return bDecided ? *SessionArgs : CommandLine;
}

const TCHAR* BayBeachCmd(const UBaySession* Session, const TCHAR* CommandLine)
{
	return Session ? BayBeachCmd(Session->HasDecided(), Session->GetBeachArgs(), CommandLine) : CommandLine;
}

bool BayWantsSandWaves(const TCHAR* Cmd)
{
	return Cmd && FCString::Stristr(Cmd, TEXT("-sandwaves")) != nullptr;   // 예전 규칙 그대로 (-sandwavesshot 도 포함)
}

#undef LOCTEXT_NAMESPACE
