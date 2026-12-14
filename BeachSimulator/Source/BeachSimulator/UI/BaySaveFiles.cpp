#include "BaySaveFiles.h"
#include "BayBeachState.h"
#include "../Play/WaveScene.h"   // BuildWaveScene (지문의 격자 크기)
#include "SandGridGpu.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "ImageUtils.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/EngineVersion.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Misc/ScopeLock.h"
#include "Misc/ScopeExit.h"
#include "RHIGPUReadback.h"
#include "RenderGraphBuilder.h"
#include "RenderGraphUtils.h"
#include "ScreenPass.h"
#include "SceneView.h"
#include "SceneViewExtension.h"
#include "UnrealClient.h"
#include "RenderingThread.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"

DEFINE_LOG_CATEGORY_STATIC(LogBaySave, Log, All);

#define LOCTEXT_NAMESPACE "Bay"

namespace
{
	FString GDirOverride;
	int32 GSceneBuilds = 0;   // ExpectedFingerprint 가 장면을 만든 횟수 (시험)
	// 기대 지문 캐시 (인자 → 지문) — ExpectedFingerprint · PrimeExpectedFingerprint
	TMap<FString, FString> GFpCache;
	FCriticalSection GFpLock;
	// ui-02 t5 (R6): 지금 쓰는 중인 id (일꾼 스레드) — List 가 그 .tmp 를 찌꺼기로 지우지 않게
	TSet<FString> GInFlight;
	FCriticalSection GInFlightLock;
	bool IsInFlight(const FString& Id) { FScopeLock L(&GInFlightLock); return GInFlight.Contains(Id); }
	void SetInFlight(const FString& Id, bool b) { FScopeLock L(&GInFlightLock); if (b) { GInFlight.Add(Id); } else { GInFlight.Remove(Id); } }
	BaySaveFiles::ETestFail GTestFail = BaySaveFiles::ETestFail::None;
	constexpr int32 MaxHeadString = 4096;            // 머리 글 (지문 · 인자 · 이름) 상한 (글자)
	constexpr int32 MaxThumbBytes = 4 * 1024 * 1024; // 썸네일 PNG 상한

	FString PathOf(const FString& Id, const TCHAR* Ext) { return FPaths::Combine(BaySaveFiles::Dir(), Id + Ext); }

	/** 머리 쓰기 — 읽기 (ReadHead) 와 같은 순서 */
	void WriteHead(FArchive& Ar, FBaySaveHeader& H, int64 BodyBytes, uint32 BodyCrc)
	{
		uint32 M = BaySaveFiles::Magic, V = BaySaveFiles::FormatVersion;
		int64 Ticks = H.LastPlayedUtc.GetTicks();
		Ar << M << V << H.Fingerprint << H.Args << H.Name << Ticks << H.SimTime << H.ThumbPng << BodyBytes << BodyCrc;
	}

	/** 머리 읽기 — 길이 값마다 상한 · 남은 바이트 검사 (깨진 파일이 큰 할당을 일으키지 않게). FileSize 를 알면 머리 + 몸 = 파일 크기 (잘림) 도 */
	bool ReadHead(FArchive& Ar, int64 FileSize, FBaySaveHeader& H, int64& OutBodyBytes, uint32& OutBodyCrc, FString& Err)
	{
		uint32 M = 0, V = 0;
		Ar << M << V;
		if (Ar.IsError() || M != BaySaveFiles::Magic) { Err = TEXT("해변 저장 파일이 아님"); return false; }
		if (V != BaySaveFiles::FormatVersion) { Err = FString::Printf(TEXT("포맷 판 %u (이 빌드 %u)"), V, BaySaveFiles::FormatVersion); return false; }
		int64 Ticks = 0;
		BaySerializeBoundedString(Ar, H.Fingerprint, MaxHeadString);   // 글 길이 상한 · 남은 바이트 (넘으면 오류 — 할당 전)
		BaySerializeBoundedString(Ar, H.Args, MaxHeadString);
		BaySerializeBoundedString(Ar, H.Name, MaxHeadString);
		if (Ar.IsError()) { Err = TEXT("머리 깨짐 (글)"); return false; }
		Ar << Ticks << H.SimTime;
		if (Ar.IsError()) { Err = TEXT("머리 깨짐 (글)"); return false; }
		int32 N = 0;
		Ar << N;
		const int64 Left = FileSize - Ar.Tell();
		if (Ar.IsError() || N < 0 || N > MaxThumbBytes || N > Left) { Err = TEXT("머리 깨짐 (썸네일 길이)"); return false; }
		H.ThumbPng.SetNumUninitialized(N);
		if (N > 0) { Ar.Serialize(H.ThumbPng.GetData(), N); }
		Ar << OutBodyBytes << OutBodyCrc;
		if (Ar.IsError()) { Err = TEXT("머리 잘림"); return false; }
		if (Ticks < FDateTime::MinValue().GetTicks() || Ticks > FDateTime::MaxValue().GetTicks()) { Err = TEXT("머리 깨짐 (시각)"); return false; }
		H.LastPlayedUtc = FDateTime(Ticks);
		if (OutBodyBytes < 0 || Ar.Tell() + OutBodyBytes != FileSize)
		{
			Err = FString::Printf(TEXT("잘림 (파일 %lld B · 머리 기준 %lld B)"), FileSize, Ar.Tell() + OutBodyBytes);
			return false;
		}
		return true;
	}

	bool ReadHeadFile(const FString& Path, FBaySaveHeader& H, FString& Err)
	{
		TUniquePtr<FArchive> Ar(IFileManager::Get().CreateFileReader(*Path, FILEREAD_Silent));
		if (!Ar) { Err = TEXT("파일 없음"); return false; }
		int64 BodyBytes = 0; uint32 Crc = 0;
		return ReadHead(*Ar, Ar->TotalSize(), H, BodyBytes, Crc, Err);
	}

	bool ReadFile(const FString& Path, FBaySaveHeader& H, FBayBeachState& S, FString& Err)
	{
		TArray<uint8> Bytes;
		if (!FFileHelper::LoadFileToArray(Bytes, *Path, FILEREAD_Silent)) { Err = TEXT("파일 없음"); return false; }
		FMemoryReader Ar(Bytes);
		int64 BodyBytes = 0; uint32 Crc = 0;
		if (!ReadHead(Ar, Bytes.Num(), H, BodyBytes, Crc, Err)) { return false; }
		const int64 Off = Ar.Tell();
		if (FCrc::MemCrc32(Bytes.GetData() + Off, (int32)BodyBytes) != Crc) { Err = TEXT("몸 CRC 다름 (깨짐)"); return false; }
		FBayBeachState Tmp;
		Ar << Tmp;   // 배열 길이는 남은 바이트로 막는다 (BayBeachState.cpp)
		if (Ar.IsError() || Ar.Tell() != Bytes.Num()) { Err = TEXT("해변 상태 깨짐"); return false; }
		S = MoveTemp(Tmp);
		return true;
	}

	/** 지금 빌드 표시: 엔진 CL · 프로젝트 판 (DefaultGame.ini) — 한 번만 */
	const FString& BuildTag()
	{
		static const FString Tag = []()
		{
			FString Pv;
			if (GConfig) { GConfig->GetString(TEXT("/Script/EngineSettings.GeneralProjectSettings"), TEXT("ProjectVersion"), Pv, GGameIni); }
			return FString::Printf(TEXT("cl%u pv%s"), FEngineVersion::Current().GetChangelist(), Pv.IsEmpty() ? TEXT("-") : *Pv);
		}();
		return Tag;
	}

	FString FingerprintOf(int32 NX, int32 NY, int32 ONX, int32 ONY, const FString& Args)
	{
		return FString::Printf(TEXT("f%u s%u %s t%08x i%dx%d o%dx%d | %s"), BaySaveFiles::FormatVersion, FBayBeachState::CurrentVersion, *BuildTag(), FSandGridGpu::StateLayoutHash(), NX, NY, ONX, ONY, *Args);
	}
}

namespace BaySaveFiles
{
	FString Dir()
	{
		if (!GDirOverride.IsEmpty()) { return GDirOverride; }
		FString D;
		if (FParse::Value(FCommandLine::Get(), TEXT("savedir="), D) && !D.IsEmpty()) { return D; }
		return FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("SaveGames"), TEXT("Beaches"));
	}

	void SetDirOverride(const FString& InDir) { GDirOverride = InDir; }
	void SetTestFail(ETestFail F) { GTestFail = F; }

	static TArray<FString> Ids()
	{
		TArray<FString> Files;
		IFileManager::Get().FindFiles(Files, *FPaths::Combine(Dir(), TEXT("*")), true, false);
		TSet<FString> Out;
		for (const FString& F : Files)
		{
			if (F.EndsWith(TEXT(".bay"))) { Out.Add(F.LeftChop(4)); }
			else if (F.EndsWith(TEXT(".bay.bak"))) { Out.Add(F.LeftChop(8)); }
		}
		return Out.Array();
	}

	/** ui-02 t5 (R6): 짝 (.bay · .bak) 없는 .tmp — 첫 저장 도중 꺼진 찌꺼기. 지금 쓰는 중인 id 는 둔다 */
	static void DeleteOrphanTmps()
	{
		TArray<FString> Files;
		IFileManager& FM = IFileManager::Get();
		FM.FindFiles(Files, *FPaths::Combine(Dir(), TEXT("*.bay.tmp")), true, false);
		for (const FString& F : Files)
		{
			const FString Id = F.LeftChop(8);
			if (Id.IsEmpty() || IsInFlight(Id) || FM.FileExists(*PathOf(Id, TEXT(".bay"))) || FM.FileExists(*PathOf(Id, TEXT(".bay.bak")))) { continue; }
			const bool bDel = FM.Delete(*PathOf(Id, TEXT(".bay.tmp")), false, true, true);
			UE_LOG(LogBaySave, Warning, TEXT("ui-02 저장 %s: 짝 없는 .tmp (쓰다 꺼진 첫 저장) %s"), *Id, bDel ? TEXT("지움") : TEXT("못 지움"));
		}
	}

	bool HasAny() { return Ids().Num() > 0; }

	TArray<FBaySaveHeader> List()
	{
		DeleteOrphanTmps();
		TArray<FBaySaveHeader> Out;
		for (const FString& Id : Ids())
		{
			FBaySaveHeader H;
			FString E1, E2;
			if (!ReadHeadFile(PathOf(Id, TEXT(".bay")), H, E1))
			{
				H = FBaySaveHeader();
				if (ReadHeadFile(PathOf(Id, TEXT(".bay.bak")), H, E2)) { H.bFromBak = true; }
				else
				{
					H = FBaySaveHeader();
					H.bBroken = true;
					H.Name = Id;
					UE_LOG(LogBaySave, Warning, TEXT("ui-02 저장 %s: 열 수 없음 (.bay: %s · .bak: %s)"), *Id, *E1, *E2);
				}
				if (H.bFromBak) { UE_LOG(LogBaySave, Warning, TEXT("ui-02 저장 %s: .bay 못 읽음 (%s) → 직전 저장 (.bak)"), *Id, *E1); }
			}
			H.Id = Id;
			H.bLoadable = CheckLoadable(H, H.WhyNot);
			Out.Add(MoveTemp(H));
		}
		Out.Sort([](const FBaySaveHeader& A, const FBaySaveHeader& B) { return A.LastPlayedUtc > B.LastPlayedUtc || (A.LastPlayedUtc == B.LastPlayedUtc && A.Id < B.Id); });
		return Out;
	}

	bool Write(const FString& Id, const FBaySaveHeader& HeaderIn, const FBayBeachState& State, FString& OutErr)
	{
		if (Id.IsEmpty()) { OutErr = TEXT("id 없음"); return false; }
		SetInFlight(Id, true);
		ON_SCOPE_EXIT { SetInFlight(Id, false); };
		FBaySaveHeader H = HeaderIn;
		H.Id = Id;
		H.Args = State.Args;
		if (H.Fingerprint.IsEmpty()) { H.Fingerprint = CurrentFingerprint(State); }
		TArray<uint8> Body;
		{
			FMemoryWriter W(Body);
			W << const_cast<FBayBeachState&>(State);   // 쓰기 방향 — 안 바뀜
		}
		const uint32 Crc = FCrc::MemCrc32(Body.GetData(), Body.Num());
		const FString Bay = PathOf(Id, TEXT(".bay")), Bak = PathOf(Id, TEXT(".bay.bak")), Tmp = PathOf(Id, TEXT(".bay.tmp"));
		IFileManager& FM = IFileManager::Get();
		FM.MakeDirectory(*Dir(), true);
		// 1. .tmp 에 다 쓴다
		{
			TUniquePtr<FArchive> Ar(FM.CreateFileWriter(*Tmp, FILEWRITE_Silent));
			if (!Ar) { OutErr = FString::Printf(TEXT("임시 파일을 못 만듦 (%s)"), *Tmp); return false; }
			WriteHead(*Ar, H, Body.Num(), Crc);
			if (GTestFail == ETestFail::MidTmp)
			{
				Ar->Serialize(Body.GetData(), Body.Num() / 2);
				Ar->Close();
				Ar.Reset();
				FM.Delete(*Tmp, false, true, true);
				OutErr = TEXT("시험: 쓰기 도중 실패");
				return false;
			}
			Ar->Serialize(Body.GetData(), Body.Num());
			const bool bOk = Ar->Close() && !Ar->IsError();
			Ar.Reset();
			if (!bOk) { FM.Delete(*Tmp, false, true, true); OutErr = TEXT("임시 파일 쓰기 실패 (디스크?)"); return false; }
		}
		{
			FBaySaveHeader Chk; FString E;
			if (!ReadHeadFile(Tmp, Chk, E)) { FM.Delete(*Tmp, false, true, true); OutErr = TEXT("임시 파일 확인 실패: ") + E; return false; }
		}
		// 2. 지금 .bay → .bak (.bay 가 깨졌으면 그건 버리고 예전 .bak 을 지킨다)
		if (FM.FileExists(*Bay))
		{
			FBaySaveHeader Old; FString E;
			if (ReadHeadFile(Bay, Old, E))
			{
				if (!FM.Move(*Bak, *Bay, true, true, false, true)) { FM.Delete(*Tmp, false, true, true); OutErr = TEXT(".bay → .bak 이동 실패"); return false; }
			}
			else
			{
				UE_LOG(LogBaySave, Warning, TEXT("ui-02 저장 %s: 지금 .bay 가 깨짐 (%s) — .bak 으로 안 옮기고 버림"), *Id, *E);
				FM.Delete(*Bay, false, true, true);
			}
		}
		if (GTestFail == ETestFail::AfterBak) { OutErr = TEXT("시험: .bak 뒤 꺼짐"); return false; }   // 꺼짐 흉내 — .tmp 남김
		// 3. .tmp → .bay
		if (!FM.Move(*Bay, *Tmp, true, true, false, true)) { OutErr = TEXT(".tmp → .bay 이동 실패"); return false; }
		return true;
	}

	bool Read(const FString& Id, FBaySaveHeader& OutHeader, FBayBeachState& OutState, FString& OutErr)
	{
		FString E1, E2;
		FBaySaveHeader H;
		if (ReadFile(PathOf(Id, TEXT(".bay")), H, OutState, E1)) { H.Id = Id; OutHeader = MoveTemp(H); return true; }
		H = FBaySaveHeader();
		if (ReadFile(PathOf(Id, TEXT(".bay.bak")), H, OutState, E2))
		{
			UE_LOG(LogBaySave, Warning, TEXT("ui-02 불러오기 %s: .bay 못 읽음 (%s) → 직전 저장 (.bak)"), *Id, *E1);
			H.Id = Id; H.bFromBak = true; OutHeader = MoveTemp(H);
			return true;
		}
		OutErr = FString::Printf(TEXT(".bay: %s · .bak: %s"), *E1, *E2);
		return false;
	}

	bool ReadHeader(const FString& Id, FBaySaveHeader& OutHeader, FString& OutErr)
	{
		FString E1, E2;
		FBaySaveHeader H;
		if (ReadHeadFile(PathOf(Id, TEXT(".bay")), H, E1)) { H.Id = Id; OutHeader = MoveTemp(H); return true; }
		H = FBaySaveHeader();
		if (ReadHeadFile(PathOf(Id, TEXT(".bay.bak")), H, E2)) { H.Id = Id; H.bFromBak = true; OutHeader = MoveTemp(H); return true; }
		OutErr = FString::Printf(TEXT(".bay: %s · .bak: %s"), *E1, *E2);
		return false;
	}

	bool Delete(const FString& Id)
	{
		IFileManager& FM = IFileManager::Get();
		bool bOk = true;
		for (const TCHAR* Ext : { TEXT(".bay"), TEXT(".bay.bak"), TEXT(".bay.tmp") })
		{
			const FString P = PathOf(Id, Ext);
			if (FM.FileExists(*P)) { bOk &= FM.Delete(*P, false, true, true); }
		}
		return bOk;
	}

	FString CurrentFingerprint(const FBayBeachState& S)
	{
		return FingerprintOf(S.NX, S.NY, S.OuterNX, S.OuterNY, S.Args);
	}

	FString ExpectedFingerprint(const FString& NormArgs)
	{
		// 장면을 만드는 함수 그대로 (게임 OnWorldBeginPlay 와 같은 BuildWaveScene) — 인자마다 한 번 (게임은 OnWorldBeginPlay 가 미리 채움)
		FScopeLock L(&GFpLock);
		if (const FString* F = GFpCache.Find(NormArgs)) { return *F; }
		const double T0 = FPlatformTime::Seconds();
		FWaveScene Sc;
		BuildWaveScene(*NormArgs, Sc);
		++GSceneBuilds;
		const FString F = FingerprintOf(Sc.NX, Sc.NY, Sc.bNest ? Sc.GO.NX : 0, Sc.bNest ? Sc.GO.NY : 0, NormArgs);
		UE_LOG(LogBaySave, Display, TEXT("ui-02 저장 지문 '%s' (장면 만들기 %.1f ms)"), *F, (FPlatformTime::Seconds() - T0) * 1e3);
		GFpCache.Add(NormArgs, F);
		return F;
	}

	bool CheckLoadable(const FBaySaveHeader& H, FText& OutWhy)
	{
		if (H.bBroken) { OutWhy = LOCTEXT("SaveBroken", "열 수 없음 (파일이 깨짐)"); return false; }
		if (H.Fingerprint != ExpectedFingerprint(H.Args)) { OutWhy = LOCTEXT("SaveOtherVersion", "이 버전에서 열 수 없음"); return false; }
		OutWhy = FText::GetEmpty();
		return true;
	}

	FString NewId()
	{
		return FDateTime::UtcNow().ToString(TEXT("%Y%m%d-%H%M%S")) + TEXT("-") + FGuid::NewGuid().ToString(EGuidFormats::Digits).Left(8);
	}

	void PrimeExpectedFingerprint(const FString& NormArgs, int32 NX, int32 NY, int32 OuterNX, int32 OuterNY)
	{
		// 같은 인자로 BuildWaveScene 이 낼 격자 크기 (OnWorldBeginPlay 가 방금 그 장면을 만들었다) — 이미 있으면 그대로
		FScopeLock L(&GFpLock);
		if (!GFpCache.Contains(NormArgs)) { GFpCache.Add(NormArgs, FingerprintOf(NX, NY, OuterNX, OuterNY, NormArgs)); }
	}
	int32 NumSceneBuilds() { return GSceneBuilds; }
	void TestSetInFlight(const FString& Id, bool bInFlight) { SetInFlight(Id, bInFlight); }

	FString DefaultName()
	{
		// 머리만 (.bay → .bak) — 지문 판정 (CheckLoadable → 장면 만들기 88 ms) 은 이름에 필요 없다. 게임 중 첫 저장 · 자동 저장이 부름
		TSet<FString> Used;
		for (const FString& Id : Ids())
		{
			FBaySaveHeader H; FString E;
			if (ReadHeader(Id, H, E)) { Used.Add(H.Name); }
		}
		for (int32 N = 1;; ++N)
		{
			const FString S = FText::Format(LOCTEXT("DefaultBeachName", "해변 {0}"), FText::AsNumber(N)).ToString();
			if (!Used.Contains(S)) { return S; }
		}
	}
}

FString BayClampBeachName(const FString& Name)
{
	FString S = Name.TrimStartAndEnd();
	if (S.Len() > BayMaxBeachName)
	{
		int32 N = BayMaxBeachName;
		if (S[N - 1] >= 0xD800 && S[N - 1] <= 0xDBFF) { --N; }   // 서로게이트 짝의 앞 반만 남기지 않음
		S.LeftInline(N);
		S.TrimEndInline();
	}
	return S;
}

// ---- R5 실행 인자 정규화 ----

FString BayNormalizeBeachArgs(const TCHAR* Cmd)
{
	// 빼는 것: 엔진 · 창 · 로그 · 시험 · 개발 진단 · 멀티 (세션 방식이지 해변이 아님). 모르는 플래그는 남긴다 — 남겨서 생기는 일은 "다른 해변으로 봄" (안전한 쪽)
	static const TCHAR* const Drop[] = {
		TEXT("game"), TEXT("server"), TEXT("windowed"), TEXT("fullscreen"), TEXT("renderoffscreen"), TEXT("resx"), TEXT("resy"), TEXT("winx"), TEXT("winy"), TEXT("forceres"),
		TEXT("uiscript"), TEXT("uishot"), TEXT("uitest"), TEXT("uitestfail"), TEXT("savetest"), TEXT("nettest"), TEXT("savedir"), TEXT("noundotmp"),
		TEXT("abslog"), TEXT("log"), TEXT("unattended"), TEXT("nosplash"), TEXT("nopause"), TEXT("execcmds"), TEXT("dpcvars"), TEXT("messaging"),
		TEXT("stdout"), TEXT("fullstdoutlogoutput"), TEXT("forcelogflush"), TEXT("nosound"), TEXT("trace"), TEXT("tracehost"), TEXT("tracefile"),
		TEXT("statnamedevents"), TEXT("d3d12"), TEXT("dx12"), TEXT("d3d11"), TEXT("dx11"), TEXT("vulkan"), TEXT("sm5"), TEXT("sm6"), TEXT("nullrhi"),
		TEXT("benchmark"), TEXT("allowcommandletrendering"), TEXT("run"), TEXT("nocrashreports"), TEXT("crashreports"), TEXT("multiprocess"),
		TEXT("mploop"), TEXT("mphost"), TEXT("mpjoin"), TEXT("mpdumpat"),
		TEXT("t6profile"), TEXT("abcvar"), TEXT("abv0"), TEXT("abv1"), TEXT("abstart"), TEXT("abperiod"), TEXT("abguard"), TEXT("foamdiag"),
		TEXT("cloudlog"), TEXT("seddiag"), TEXT("sandsyncstats"), TEXT("sandwakediag"), TEXT("wavetooltest"), TEXT("sandwavesshot"), TEXT("sandwavesend"),
		TEXT("tidetest"), TEXT("wavesecs"), TEXT("wavetag"),
	};
	TArray<FString> Keep;
	TSet<FString> Seen;   // ui-02 t5 (R6): 키마다 첫 것만 — FParse::Value · Param 이 읽는 것은 첫 값 (정렬이 뒤 값을 앞에 세우면 뜻이 바뀜)
	const TCHAR* P = Cmd ? Cmd : TEXT("");
	FString Tok;
	while (FParse::Token(P, Tok, false))
	{
		if (!Tok.StartsWith(TEXT("-")) || Tok.Len() < 2) { continue; }   // uproject 경로 · 맵 이름 등
		FString Key = Tok.Mid(1), Val;
		int32 Eq = INDEX_NONE;
		const bool bHasVal = Key.FindChar(TEXT('='), Eq);
		if (bHasVal) { Val = Key.Mid(Eq); Key = Key.Left(Eq); }
		Key.ToLowerInline();
		if (Key.StartsWith(TEXT("ini:"))) { continue; }
		bool bDrop = false;
		for (const TCHAR* D : Drop) { if (Key == D) { bDrop = true; break; } }
		if (bDrop) { continue; }
		bool bSeen = false;
		Seen.Add(bHasVal ? Key + TEXT("=") : Key, &bSeen);   // -tide (Param) 와 -tide=3 (Value) 은 읽는 길이 달라 따로 본다
		if (bSeen) { continue; }
		Keep.Add(TEXT("-") + Key + Val);
	}
	Keep.Sort();
	return FString::Join(Keep, TEXT(" "));
}

// ---- 썸네일 ----

struct FBayThumbShot::FRender
{
	TUniquePtr<FRHIGPUTextureReadback> Rb;
	std::atomic<int32> State{ 0 };   // 0 기다림 · 1 됨 · 2 실패
	std::atomic<bool> bCopied{ false };   // 렌더 스레드: 화면 복사를 걸었음
	TArray<FColor> Px;               // 렌더 스레드가 채우고 State = 1
};

namespace
{
	// 다음 게임 뷰 렌더 끝 (뷰 패밀리 후처리 끝 · UI 전) 에 화면을 줄여 readback 에 건다. 요청은 렌더 스레드에서만 만짐
	TArray<TSharedPtr<FBayThumbShot::FRender, ESPMode::ThreadSafe>> GThumbReq;

	class FBayThumbSVE final : public FSceneViewExtensionBase
	{
	public:
		FBayThumbSVE(const FAutoRegister& Ar) : FSceneViewExtensionBase(Ar) {}
		virtual void PostRenderViewFamily_RenderThread(FRDGBuilder& G, FSceneViewFamily& F) override
		{
			if (GThumbReq.IsEmpty() || F.Views.Num() == 0 || !F.RenderTarget) { return; }
			const FSceneView& V = *F.Views[0];
			if (V.bIsSceneCapture || V.bIsReflectionCapture || V.bIsPlanarReflection || !V.bIsGameView) { return; }
			FRHITexture* Rhi = F.RenderTarget->GetRenderTargetTexture();
			if (!Rhi) { return; }
			RDG_EVENT_SCOPE(G, "BayThumb");
			FRDGTextureRef In = RegisterExternalTexture(G, Rhi, TEXT("BayThumbSrc"));
			// 뷰 사각 가운데를 썸네일 비 (16:10) 로 자름
			const FIntRect VR = V.UnscaledViewRect;
			FIntPoint Sz = VR.Size();
			const double Want = (double)BaySaveFiles::ThumbW / BaySaveFiles::ThumbH;
			if ((double)Sz.X / FMath::Max(1, Sz.Y) > Want) { Sz.X = FMath::Max(1, (int32)(Sz.Y * Want)); } else { Sz.Y = FMath::Max(1, (int32)(Sz.X / Want)); }
			FIntPoint Pos = VR.Min + (VR.Size() - Sz) / 2;
			// 두 배씩 줄여 (쌍선형 한 번에 크게 줄이면 계단이 생김) 256×160 까지
			const FScreenPassViewInfo Vi(V.GetFeatureLevel());
			FRDGTextureRef Cur = In;
			FIntPoint Out(BaySaveFiles::ThumbW, BaySaveFiles::ThumbH);
			while (Sz.X > Out.X * 2)
			{
				const FIntPoint Half((Sz.X + 1) / 2, (Sz.Y + 1) / 2);
				FRDGTextureRef T = G.CreateTexture(FRDGTextureDesc::Create2D(Half, PF_B8G8R8A8, FClearValueBinding::Black, TexCreate_RenderTargetable | TexCreate_ShaderResource), TEXT("BayThumbHalf"));
				AddDrawTexturePass(G, Vi, Cur, T, Pos, Sz, FIntPoint::ZeroValue, Half, TStaticSamplerState<SF_Bilinear>::GetRHI());
				Cur = T; Pos = FIntPoint::ZeroValue; Sz = Half;
			}
			FRDGTextureRef Dst = G.CreateTexture(FRDGTextureDesc::Create2D(Out, PF_B8G8R8A8, FClearValueBinding::Black, TexCreate_RenderTargetable | TexCreate_ShaderResource), TEXT("BayThumb"));
			AddDrawTexturePass(G, Vi, Cur, Dst, Pos, Sz, FIntPoint::ZeroValue, Out, TStaticSamplerState<SF_Bilinear>::GetRHI());
			for (const TSharedPtr<FBayThumbShot::FRender, ESPMode::ThreadSafe>& Rq : GThumbReq)
			{
				if (Rq->State.load() == 0 && Rq->Rb) { AddEnqueueCopyPass(G, Rq->Rb.Get(), Dst); Rq->bCopied = true; }
			}
			GThumbReq.Reset();
		}
	};
	TSharedPtr<FBayThumbSVE, ESPMode::ThreadSafe> GThumbSVE;
}

FBayThumbShot::~FBayThumbShot() { Finish(); }

bool FBayThumbShot::Begin(UWorld* World, APlayerController* PC)
{
	if (!World || !PC || !FApp::CanEverRender()) { Result = 2; return false; }
	StartSec = FPlatformTime::Seconds();
	if (!GThumbSVE.IsValid()) { GThumbSVE = FSceneViewExtensions::NewExtension<FBayThumbSVE>(); }
	R = MakeShared<FRender, ESPMode::ThreadSafe>();
	R->Rb = MakeUnique<FRHIGPUTextureReadback>(TEXT("BayThumb"));
	ENQUEUE_RENDER_COMMAND(BayThumbReq)([Rr = R](FRHICommandListImmediate&) { GThumbReq.Add(Rr); });
	return true;
}

int32 FBayThumbShot::Poll()
{
	if (Result != 0) { return Result; }
	if (!R.IsValid()) { Result = 2; return Result; }
	const int32 S = R->State.load();
	if (S == 1)
	{
		Pixels = MoveTemp(R->Px);   // ui-02 t5: PNG 는 EncodePng (파일 쓰는 일꾼 스레드)
		Result = Pixels.Num() == BaySaveFiles::ThumbW * BaySaveFiles::ThumbH ? 1 : 2;
		Finish();
		return Result;
	}
	if (S == 2 || FPlatformTime::Seconds() - StartSec > 5.0) { Result = 2; Finish(); return Result; }
	ENQUEUE_RENDER_COMMAND(BayThumbPoll)([Rr = R](FRHICommandListImmediate&)
	{
		if (Rr->State.load() != 0 || !Rr->Rb || !Rr->bCopied.load() || !Rr->Rb->IsReady()) { return; }   // 기다리지 않음 — 다음 Poll
		int32 Pitch = 0;
		const FColor* Src = (const FColor*)Rr->Rb->Lock(Pitch);
		if (!Src || Pitch < BaySaveFiles::ThumbW) { if (Src) { Rr->Rb->Unlock(); } Rr->State = 2; return; }
		Rr->Px.SetNumUninitialized(BaySaveFiles::ThumbW * BaySaveFiles::ThumbH);
		for (int32 y = 0; y < BaySaveFiles::ThumbH; ++y) { FMemory::Memcpy(&Rr->Px[y * BaySaveFiles::ThumbW], Src + (int64)y * Pitch, BaySaveFiles::ThumbW * sizeof(FColor)); }
		Rr->Rb->Unlock();
		Rr->State = 1;
	});
	return 0;
}

TArray<uint8> FBayThumbShot::EncodePng(TArray<FColor>&& Pixels)
{
	TArray<FColor> Px = MoveTemp(Pixels);
	if (Px.Num() != BaySaveFiles::ThumbW * BaySaveFiles::ThumbH) { return {}; }
	for (FColor& C : Px) { C.A = 255; }   // 장면 캡처 알파는 쓰지 않음 (목록에서 투명해지지 않게)
	TArray64<uint8> Out;
	FImageUtils::PNGCompressImageArray(BaySaveFiles::ThumbW, BaySaveFiles::ThumbH, TArrayView64<const FColor>(Px.GetData(), Px.Num()), Out);
	return TArray<uint8>(Out.GetData(), (int32)Out.Num());
}

void FBayThumbShot::Finish()
{
	if (R.IsValid())
	{
		// 요청 · readback 은 렌더 스레드에서 해제 (렌더 명령이 아직 잡고 있을 수 있음)
		ENQUEUE_RENDER_COMMAND(BayThumbFree)([Rr = MoveTemp(R)](FRHICommandListImmediate&) { GThumbReq.Remove(Rr); Rr->State = 2; Rr->Rb.Reset(); });
	}
}

#undef LOCTEXT_NAMESPACE
