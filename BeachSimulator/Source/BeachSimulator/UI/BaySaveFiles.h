// ui-02 t4 — 해변 저장 파일 (ui-02-impl.md Global Constraints · 설계 §6). 한 해변 = `<Dir>/<id>.bay` (+ 직전 저장 `<id>.bay.bak`).
//   쓰기 = `<id>.bay.tmp` 에 다 쓰고 → 기존 `.bay` 를 `.bak` 으로 → `.tmp` 를 `.bay` 로 (이동). 도중에 꺼져도 `.bay` 나 `.bak` 하나는 온전하다.
//   파일 = 머리 (매직 "BAYS" · 포맷 판 · 지문 · 실행 인자 · 이름 · 마지막 플레이 UTC · 시뮬 시각 · 썸네일 PNG · 몸 바이트 수 · 몸 CRC) + 몸 (FBayBeachState).
//   목록은 머리만 읽는다 (파일 크기 = 머리 + 몸 바이트 수 로 잘림을 본다). 읽기는 몸 CRC 까지 본다. 깨진 파일의 길이 값으로 큰 할당을 하지 않는다 (길이마다 남은 바이트 · 상한 검사).
//   지문 = 포맷 판 · 해변 상태 판 · 엔진 CL · 프로젝트 판 · 격자 상태 표 해시 · 두 격자 크기 · 정규화한 실행 인자 — 지금 빌드가 그 인자로 만들 지문과 다르면 목록에서 "이 버전에서 열 수 없음".
//   썸네일: 저장 순간 카메라 자리에서 장면 캡처 (UI 안 찍힘) 256×160 → GPU readback (게임 스레드 안 막음) → PNG.
#pragma once

#include "CoreMinimal.h"
#include "UObject/StrongObjectPtr.h"

struct FBayBeachState;
class APlayerController;
class UWorld;

struct FBaySaveHeader
{
	FString Id, Name;
	FDateTime LastPlayedUtc;
	double SimTime = 0.0;          // 격자 시각 (s) — 불러온 직후 HUD 시각
	FString Fingerprint;           // 비우고 Write 하면 CurrentFingerprint(State)
	TArray<uint8> ThumbPng;        // 256×160 PNG (없으면 빈)
	bool bFromBak = false;         // .bay 가 깨져 .bak 에서 읽음
	bool bBroken = false;          // .bay · .bak 둘 다 못 읽음 (목록: 열 수 없음 · 지울 수만)
	// 파일에 같이 (머리)
	FString Args;                  // 정규화한 해변 실행 인자 (BayNormalizeBeachArgs) — 불러오면 이 인자로 장면을 만든다
	// 목록이 채움 (파일에 없음)
	bool bLoadable = false;
	FText WhyNot;                  // 못 여는 이유
};

namespace BaySaveFiles
{
	constexpr uint32 Magic = 0x53594142;   // "BAYS" (작은 끝)
	constexpr uint32 FormatVersion = 1;
	constexpr int32 ThumbW = 256, ThumbH = 160;

	/** 저장 폴더: SetDirOverride (시험) > 명령줄 -savedir= > Saved/SaveGames/Beaches */
	FString Dir();
	/** 시험용 폴더 (빈 = 끔) */
	void SetDirOverride(const FString& InDir);
	/** 해변 목록 (마지막 플레이 최근 것 먼저). .bay 가 잘렸거나 못 읽으면 .bak (bFromBak), 둘 다 안 되면 bBroken. .tmp 만 있는 것은 뺌 —
	 *  ui-02 t5 (R6): 짝 (.bay · .bak) 없는 .tmp 는 지금 쓰는 중이 아니면 지운다 (쓰다 꺼진 첫 저장의 찌꺼기) */
	TArray<FBaySaveHeader> List();
	/** .bay 나 .bak 이 하나라도 있나 (머리 안 읽음 — 타이틀 이어하기) */
	bool HasAny();
	/** tmp → bak → 이동. Header.Id · Args 는 Id · State.Args 로, 지문이 비었으면 CurrentFingerprint(State). 게임 스레드가 아니어도 됨 (파일만) */
	bool Write(const FString& Id, const FBaySaveHeader& Header, const FBayBeachState& State, FString& OutErr);
	/** .bay (몸 CRC 까지) → 안 되면 .bak (OutHeader.bFromBak) */
	bool Read(const FString& Id, FBaySaveHeader& OutHeader, FBayBeachState& OutState, FString& OutErr);
	/** 머리만 (.bay → .bak) — 지문 · 인자를 불러오기 전에 */
	bool ReadHeader(const FString& Id, FBaySaveHeader& OutHeader, FString& OutErr);
	/** .bay · .bak · .tmp 지움 */
	bool Delete(const FString& Id);
	/** 이 상태를 쓸 때의 지문 (상태의 격자 크기 · 인자) */
	FString CurrentFingerprint(const FBayBeachState& State);
	/** 지금 빌드가 이 (정규화한) 인자로 장면을 만들면 나올 지문 — 격자 크기는 BuildWaveScene (인자마다 한 번, 캐시) */
	FString ExpectedFingerprint(const FString& NormArgs);
	/** 목록 판정: 깨짐 · 지문 다름이면 false + 이유 */
	bool CheckLoadable(const FBaySaveHeader& H, FText& OutWhy);
	/** 새 해변 id (파일 이름에 써도 되는 글자만) */
	FString NewId();
	/** "해변 N" — 저장 이름과 안 겹치는 가장 작은 N. ui-02 t5 (R6): 머리만 읽는다 (지문 판정 · 장면 만들기 없음 — 게임 중 저장이 부름) */
	FString DefaultName();
	/** ui-02 t5 (R6): 이미 만든 장면의 격자 크기로 기대 지문 캐시를 채운다 (OnWorldBeginPlay) — 그 인자의 목록 · 불러오기 판정이 BuildWaveScene 을 다시 돌리지 않게 */
	void PrimeExpectedFingerprint(const FString& NormArgs, int32 NX, int32 NY, int32 OuterNX, int32 OuterNY);
	/** 시험용: ExpectedFingerprint 가 장면을 만든 횟수 */
	int32 NumSceneBuilds();
	/** 시험용: 이 id 를 쓰는 중으로 표시 (List 가 그 .tmp 를 지우지 않음) */
	void TestSetInFlight(const FString& Id, bool bInFlight);

	/** 시험용 쓰기 실패 흉내: MidTmp = .tmp 반쯤 쓰고 실패 · AfterBak = .bay → .bak 뒤 이동 전에 실패 (꺼짐 흉내, 파일 그대로 둠) */
	enum class ETestFail : uint8 { None, MidTmp, AfterBak };
	void SetTestFail(ETestFail F);
}

/** ui-02 t5 (R6): 해변 이름 상한 (글자) — 새 해변 · 이름 상자 */
constexpr int32 BayMaxBeachName = 64;
/** 앞뒤 공백을 떼고 BayMaxBeachName 글자로 자름 (서로게이트 짝을 가르지 않음) */
FString BayClampBeachName(const FString& Name);

/** 해변 실행 인자 정규화 (R5): 장면 플래그만 남긴다 — 개발 · 시험 · 창 · 로그 · 멀티 · 엔진 플래그와 '-' 로 시작하지 않는 낱말 (uproject 경로 등) 을 빼고,
 *  키를 소문자로 · 정렬 · 중복 제거. 플래그로 띄운 실행의 저장도 장면 플래그가 같으면 보통 실행에서 열린다 */
FString BayNormalizeBeachArgs(const TCHAR* Cmd);

/** 썸네일 한 장: Begin 이 다음 게임 뷰 렌더 끝 (UI 를 그리기 전) 의 화면을 GPU 에서 256×160 으로 줄여 readback 하게 걸고, Poll 이 기다린다 (게임 스레드 안 막음).
 *  ui-02 t5: 예전엔 카메라 자리 장면 캡처 — 새 뷰 하나를 통째로 그려 저장 프레임이 ~7 ms 끊김 (AutosaveNoHitch). 이미 그린 화면을 쓰면 추가 렌더가 없다 */
class FBayThumbShot : public TSharedFromThis<FBayThumbShot, ESPMode::ThreadSafe>
{
public:
	~FBayThumbShot();
	/** 다음 게임 뷰 렌더에서 찍기 걸기. 월드 · 컨트롤러 (= 화면을 그리는 실행) 가 없으면 false */
	bool Begin(UWorld* World, APlayerController* PC);
	/** 0 기다림 · 1 됨 (Pixels 채움) · 2 실패 */
	int32 Poll();
	/** ui-02 t5: 픽셀 → PNG (ThumbW × ThumbH, 알파 255). 어느 스레드에서나 — 저장은 일꾼 스레드에서 (게임 스레드 끊김 줄임) */
	static TArray<uint8> EncodePng(TArray<FColor>&& Pixels);
	TArray<FColor> Pixels;
	double StartSec = 0.0;

	struct FRender;

private:
	TSharedPtr<FRender, ESPMode::ThreadSafe> R;
	int32 Result = 0;
	void Finish();
};
