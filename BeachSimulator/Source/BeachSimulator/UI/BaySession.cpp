#include "BaySession.h"
#include "BayBeachState.h"
#include "BaySaveFiles.h"
#include "BayUISubsystem.h"
#include "BayUndo.h"
#include "../Net/SandNetSession.h"
#include "Async/Async.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/Package.h"

DEFINE_LOG_CATEGORY_STATIC(LogBaySession, Log, All);

#define LOCTEXT_NAMESPACE "Bay"

void UBaySession::Deinitialize()
{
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
	if (bSaving)
	{
		bReturnAfterSave = true;   // 저장이 끝난 뒤 (파일 쓰기 도중 맵을 바꾸지 않음)
		return;
	}
	PendingArgs.Reset();
	bDecided = true;
	CurrentBeachId.Reset(); CurrentName.Reset(); PendingLoadId.Reset();
	ReopenMap();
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

bool UBaySession::CanSaveNow(FText& OutWhy, bool bAllowWithGuests) const
{
	if (bSaving) { OutWhy = LOCTEXT("SaveBusy", "저장 중"); return false; }
	const UBayUISubsystem* UI = GetGameInstance() ? GetGameInstance()->GetSubsystem<UBayUISubsystem>() : nullptr;
	const IBaySimSource* Src = UI ? UI->GetSimSource() : nullptr;
	if (!Src) { OutWhy = LOCTEXT("SaveNoSim", "해변이 없음"); return false; }
	if (!Src->CanSave(OutWhy)) { return false; }   // UI 없는 실행 · 입자 · 손님
	if (!bAllowWithGuests && !BayNetAllowsApply(FSandNetSession::Get(), OutWhy)) { return false; }   // R4: 손님 있는 방장은 수동 저장 · 불러오기 안 함
	return true;
}

bool UBaySession::SaveNow(TFunction<void(bool, const FText&)> Done, bool bAllowWithGuests)
{
	if (bSaving)
	{
		if (Done) { SaveDone.Add(MoveTemp(Done)); }   // 진행 중인 저장에 붙음 (같은 상태)
		return true;
	}
	FText Why;
	if (!CanSaveNow(Why, bAllowWithGuests)) { UE_LOG(LogBaySession, Display, TEXT("ui-02 저장 안 함: %s"), *Why.ToString()); return false; }
	UBayUISubsystem* UI = GetGameInstance()->GetSubsystem<UBayUISubsystem>();
	IBaySimSource* Src = UI->GetSimSource();
	if (CurrentBeachId.IsEmpty())   // 플래그 실행 · 불러오기 실패 뒤 — 새 파일
	{
		CurrentBeachId = BaySaveFiles::NewId();
		if (CurrentName.IsEmpty()) { CurrentName = BaySaveFiles::DefaultName(); }
	}
	bSaving = true; bStateDone = false; SaveState.Reset(); ThumbMs = StateMs = -1.0;
	SaveId = CurrentBeachId; SaveName = CurrentName;
	SaveStart = FPlatformTime::Seconds();
	if (Done) { SaveDone.Add(MoveTemp(Done)); }
	// 썸네일 (카메라 자리 장면 캡처 → readback) 과 상태 뜨기를 같이 건다. 둘 다 게임 스레드를 기다리게 하지 않는다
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
	if (Thumb.IsValid()) { H.ThumbPng = MoveTemp(Thumb->Png); }
	Thumb.Reset();
	H.Fingerprint = BaySaveFiles::CurrentFingerprint(*SaveState);
	LastThumbBytes = H.ThumbPng.Num();
	const TSharedPtr<FBayBeachState> S = MoveTemp(SaveState);
	const FString Id = SaveId;
	const double T0 = FPlatformTime::Seconds(), TCap = T0 - SaveStart;
	TWeakObjectPtr<UBaySession> Self(this);
	// 파일 쓰기는 일꾼 스레드 (77 MB — 게임 스레드를 막지 않게). 끝나면 게임 스레드로
	Async(EAsyncExecution::ThreadPool, [Self, Id, H, S, T0, TCap]()
	{
		FString Err;
		const bool bOk = BaySaveFiles::Write(Id, H, *S, Err);
		const double TW = FPlatformTime::Seconds() - T0;
		AsyncTask(ENamedThreads::GameThread, [Self, bOk, Err, TW, TCap, Id]()
		{
			UE_LOG(LogBaySession, Display, TEXT("ui-02 저장 %s (id %s) · 뜨기+썸네일 %.0f ms · 파일 %.0f ms%s%s"), bOk ? TEXT("끝") : TEXT("실패"), *Id, TCap * 1e3, TW * 1e3, bOk ? TEXT("") : TEXT(" · "), *Err);
			if (UBaySession* Ses = Self.Get()) { Ses->FinishSave(bOk, bOk ? FText::GetEmpty() : FText::FromString(Err)); }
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
	LastSaveNote = bOk ? LOCTEXT("SaveDone", "저장함") : FText::Format(LOCTEXT("SaveFailed", "저장 실패 — {0}"), Err);
	LastSaveSec = FPlatformTime::Seconds() - SaveStart;
	TArray<TFunction<void(bool, const FText&)>> Cbs = MoveTemp(SaveDone);
	SaveDone.Reset();
	for (TFunction<void(bool, const FText&)>& F : Cbs) { if (F) { F(bOk, Err); } }
	if (bReturnAfterSave) { bReturnAfterSave = false; ReturnToTitle(); }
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
