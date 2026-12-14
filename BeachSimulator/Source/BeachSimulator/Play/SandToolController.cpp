#include "SandToolController.h"

#include "DrawDebugHelpers.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Misc/Parse.h"
#include "SandGridGpu.h"
#include "../Net/SandNetCore.h"
#include "../Spike/SandSpike.h"
#include "../UI/BayPlayerController.h"

void FSandToolController::Configure(const TCHAR* Cmd)
{
	FParse::Value(Cmd, TEXT("handcap="), Ledger.HandCapM3);
	bToolTest = FParse::Param(Cmd, TEXT("wavetooltest"));
}

bool FSandToolController::PickBed(const FVector& O, const FVector& Dir, FVector2f& OutXY, float& OutZ) const
{
	// 처음 바닥과 광선 교차 (칸 크기 행진). 스탬프는 (x, y) 만 쓰므로 그 뒤 바뀐 바닥 높이 차는 커서 위치의 작은 오차로만 남는다
	const TArray<float>& BCorner = *Geo.BCorner;
	const FVector P0 = (O - Geo.GridBase) / 100.0;
	const double Step1 = Geo.Dx * 0.5;
	for (double T = 0.0; T < 200.0; T += Step1)
	{
		const FVector P = P0 + Dir * T;
		const int32 i = FMath::RoundToInt(P.X / Geo.Dx), j = FMath::RoundToInt(P.Y / Geo.Dy);
		if (i < 0 || j < 0 || i > Geo.NX || j > Geo.NY) { continue; }
		const float B = BCorner[j * (Geo.NX + 1) + i];
		if (P.Z <= B) { OutXY = FVector2f((float)P.X, (float)P.Y); OutZ = B; return true; }
	}
	return false;
}

bool FSandToolController::ResolveStamp(const FSandToolStamp& T, FSandResolvedStamp& Out)
{
	// M2 스탬프와 같은 구조체 · 같은 뜻 (m3-plan T6), 단위 m. 파기 Strength = 구 아래 반쪽을 퍼 담는 비율 · 쌓기 Strength = 입자 수 · 물 WetAdd = 포화도 증가 × 공극
	const float Hemi = 2.f / 3.f * UE_PI * T.Radius * T.Radius * T.Radius;
	Out.Kind = T.Kind; Out.X = T.Center.X; Out.Y = T.Center.Y; Out.Radius = T.Radius;
	if (T.Kind == ESandTool::Dig)
	{
		const float V = FMath::Min(T.Strength * Hemi, Ledger.HandCapM3 - Ledger.HandM3);   // 손이 차면 더 못 판다 (M2 와 같음)
		if (V <= 0.f) { return false; }
		Ledger.HandM3 += V; Out.Volume = -V;
	}
	else if (T.Kind == ESandTool::Pile)
	{
		const float V = FMath::Min(T.Strength * 4.19e-3f / 600.f, Ledger.HandM3);   // 입자 하나 = 손 용량 600 입자 ≈ 반지름 10 cm 구 (m2-plan)
		if (V <= 0.f) { return false; }
		Ledger.HandM3 -= V; Out.Volume = V;
	}
	else
	{
		Out.Volume = T.WetAdd * 0.4f * Hemi;
	}
	return true;
}

void FSandToolController::ApplyResolved(const FSandResolvedStamp& S)
{
	if (S.Kind == ESandTool::Pour) { Geo.Grid->QueueWaterStamp(S.X, S.Y, S.Radius, S.Volume); Ledger.ToolWaterM3 += S.Volume; return; }
	Geo.Grid->QueueBedStamp(S.X, S.Y, S.Radius, S.Volume);
	if (S.Volume < 0.f) { Ledger.DugM3 += -S.Volume; } else { Ledger.PiledM3 += S.Volume; }
}

void FSandToolController::Stamp(const FSandToolStamp& T, ISandToolHost& Host)
{
	FSandResolvedStamp R;
	if (Host.IsNetworked()) { if (ResolveStamp(T, R)) { ApplyResolved(R); Host.SubmitStamp(R); } return; }   // mp-01 ① — 로컬 즉시 적용 + 중계
	if (T.Kind == ESandTool::Pile && Host.TryPileParticles(T, Ledger)) { return; }   // M4 T1 입자 쌓기 (멀티에선 안 씀)
	if (ResolveStamp(T, R)) { ApplyResolved(R); }
}

void FSandToolController::Scoop(const FVector2f& XY, const FVector2f& Dir)
{
	// 삽 한 번: 날 반폭 0.5R · 반길이 0.7R · 가운데 깊이 0.6R (R 기본 20 cm → 날 20 × 28 cm, 깊이 12 cm, ≈ 4 L — 손 50 L 에 열두 번쯤).
	// 날 크기는 손 삽 실물 (날 폭 ~20 cm) 에 맞춘 임시값 — 사용자 화면 판정
	const float Room = Ledger.HandCapM3 - Ledger.HandM3;
	if (Room <= 1e-6f) { return; }   // 손이 차면 더 못 판다 (M2 와 같음)
	const float V = Geo.Grid->QueueBedShovel(XY.X, XY.Y, Dir, ShovelHalfW(), 0.7f * BrushR, 0.6f * BrushR, Room);
	Ledger.HandM3 += V; Ledger.DugM3 += V;
}

void FSandToolController::Update(APlayerController* PC, UWorld* World, float SimTime, float Mul, bool bAutoRun, ISandToolHost& Host)
{
	const float Dx = Geo.Dx, Dy = Geo.Dy;
	const ABayPlayerController* BPC = Cast<ABayPlayerController>(PC);   // ui-01a: 입력 묶음. 아니면 예전 키 폴링
	const int32 Steps = BPC ? BPC->GetFrame().BrushSteps : 0;
	const bool bUp = BPC ? Steps > 0 : PC->WasInputKeyJustPressed(EKeys::MouseScrollUp), bDown = BPC ? Steps < 0 : PC->WasInputKeyJustPressed(EKeys::MouseScrollDown);
	for (int32 k = 0; k < FMath::Max(1, FMath::Abs(Steps)); ++k)   // 휠 · 십자 누른 횟수만큼
	{
		if (bUp) { BrushR = FMath::Min(0.8f, BrushR * 1.15f); }
		if (bDown) { BrushR = FMath::Max(2.f * FMath::Max(Dx, Dy), BrushR / 1.15f); }   // 칸 두 개 아래는 격자가 못 그린다 (굵은 쪽 칸 기준)
	}
	int32 Tool = -1;
	FVector2f XY = FVector2f::ZeroVector;
	float Z = 0.f;
	bool bHit = false;
	if (bToolTest)
	{
		// 자동 시험: 물가 위 마른 땅 — 20~25 s 파기 · 25~30 s 옆에 쌓기 · 30~33 s 구덩이에 물
		XY = FVector2f(Geo.TestX - 2.5f, Geo.NY * Dy * (SimTime < 25.f || SimTime >= 30.f ? 0.5f : 0.56f));
		Tool = SimTime >= 20.f && SimTime < 25.f ? 0 : SimTime >= 25.f && SimTime < 30.f ? 1 : SimTime >= 30.f && SimTime < 33.f ? 2 : -1;
		Z = (*Geo.BCorner)[FMath::RoundToInt(XY.Y / Dy) * (Geo.NX + 1) + FMath::RoundToInt(XY.X / Dx)];
		bHit = true;
	}
	else if (BPC && !bAutoRun)   // ui-01a: 입력 묶음 — 주 / 보조 깊이 > 0.15 면 그 동작 (둘 다면 주), 지금 도구의 시뮬 도구로
	{
		const FBayInputFrame& F = BPC->GetFrame();
		FVector O, Dir;
		if (F.bAimValid && BPC->DeprojectScreenPositionToWorld((float)F.AimScreen.X, (float)F.AimScreen.Y, O, Dir)) { bHit = PickBed(O, Dir, XY, Z); }
		const bool bP = F.PrimaryDepth > BayActionDepthMin, bS = F.SecondaryDepth > BayActionDepthMin;
		ESandTool Sim = ESandTool::Dig;
		if ((bP || bS) && BayToolToSim(BPC->Tools.Current, bP ? EBayAction::Primary : EBayAction::Secondary, Sim))
		{
			Tool = Sim == ESandTool::Dig ? 0 : Sim == ESandTool::Pile ? 1 : 2;
			Mul = BayStrengthMul(F.bAnalog, bP ? F.PrimaryDepth : F.SecondaryDepth, F.bBoost);
		}
	}
	else if (!bAutoRun)   // 자동 측정 (스크린샷 실행) 은 마우스를 안 봄 — 커서 원 (CompositeDebugPrimitives ~0.2 ms) · 클릭이 측정을 흔들었다 (perf-01 p9)
	{
		FVector O, Dir;
		if (PC->DeprojectMousePositionToWorld(O, Dir)) { bHit = PickBed(O, Dir, XY, Z); }
		if (PC->IsInputKeyDown(EKeys::LeftMouseButton)) { Tool = 0; }
		else if (PC->IsInputKeyDown(EKeys::RightMouseButton)) { Tool = 1; }
		else if (PC->IsInputKeyDown(EKeys::F)) { Tool = 2; }
	}
	if (bHit && !bToolTest && !bAutoRun)
	{
		// 삽날은 시선 방향 (화면 안쪽) 으로 — 커서 광선의 수평 성분
		FVector O, Dir;
		if (PC->DeprojectMousePositionToWorld(O, Dir) && FVector2D(Dir.X, Dir.Y).Size() > 1e-3) { ShovelDir = FVector2f((float)Dir.X, (float)Dir.Y).GetSafeNormal(); }
	}
	Host.BeforeToolStamps(Tool >= 0, bHit && Tool >= 0);   // ui-02 t3 · t6: 되돌리기 칸 뜨기 → 넷 명령 — 이 프레임 스탬프를 넣기 (아래) 전
	if (bHit && Tool == 0)
	{
		// 파기 = 삽질. 누른 순간 한 번, 누르고 있으면 주기마다 한 번 (Shift ×3 빠르게). 한 번에 날 모양 한 덩어리를 뜬다
		ScoopWait -= World->GetDeltaSeconds() * Mul;
		if (LastTool != 0 || ScoopWait <= 0.f)
		{
			Scoop(XY, ShovelDir);
			ScoopWait = 0.4f;
		}
	}
	else if (bHit && Tool >= 0)
	{
		// 연속 브러시 (M2 ApplyStroke): 같은 도구로 끌면 지난 점 → 지금 점을 반지름 0.4 배 간격으로. 한 프레임 양을 나눠 놓는다. 너무 먼 점프는 잇지 않는다
		const float Len = FVector2f::Distance(LastToolXY, XY), Gap = 0.4f * BrushR;
		const int32 K = (Tool == LastTool && Len > Gap && Len < 1.5f) ? FMath::Min(32, FMath::CeilToInt(Len / Gap)) : 1;
		const bool bParticlePile = Host.PilesAsParticles();
		for (int32 k = 1; k <= K; ++k)
		{
			FSandToolStamp T;
			const FVector2f C = K == 1 ? XY : FMath::Lerp(LastToolXY, XY, (float)k / K);
			T.Center = FVector3f(C.X, C.Y, 0.f);
			T.Radius = BrushR;
			// 세기는 격자 손맛 임시값 — 사용자 화면 판정 (M2 세기 0.15 는 5 cm 칸에서 프레임당 3 cm 로 너무 빠름)
			if (Tool == 0) { T.Kind = ESandTool::Dig; T.Strength = 0.02f * Mul / K; }
			else if (Tool == 1) { T.Kind = ESandTool::Pile; T.Radius = FMath::Max(2.f * FMath::Max(Dx, Dy), 0.4f * BrushR); T.Strength = (bParticlePile ? 4.f : 40.f) * Mul / K; }   // 입자 쌓기 = M2 놀이와 같은 프레임당 4 개 (한 번에 기둥이 서지 않게)
			else { T.Kind = ESandTool::Pour; T.WetAdd = 0.02f * Mul / K; }
			Stamp(T, Host);
		}
	}
	LastTool = bHit ? Tool : -1;
	LastToolXY = XY;
	if (bHit) { DrawCursor(World, XY, Z, Tool); }
	if (GEngine && Host.ShowDevHud())
	{
		const int32 Fill = FMath::Clamp(FMath::RoundToInt(20.f * Ledger.HandM3 / Ledger.HandCapM3), 0, 20);
		const FBayToolSlot* Slot = BPC ? &BayToolSlot(BPC->Tools.Current) : nullptr;
		const FString Keys = Slot ? FString::Printf(TEXT("도구 %s (1–6) · 좌 %s · 우 %s"), *Slot->Name.ToString(), *Slot->ActionName[0].ToString(), *Slot->ActionName[1].ToString()) : FString(TEXT("좌 파기 · 우 쌓기 · F 물붓기"));
		GEngine->AddOnScreenDebugMessage(2, 0.f, FColor::Green, FString::Printf(TEXT("%s · 휠 반지름 %.0f cm · Shift ×3 · 손 [%s%s] %.1f L"), *Keys, BrushR * 100.f, *FString::ChrN(Fill, TEXT('#')), *FString::ChrN(20 - Fill, TEXT('.')), Ledger.HandM3 * 1e3f));
	}
}

void FSandToolController::DrawCursor(UWorld* World, const FVector2f& XY, float Z, int32 Tool) const
{
	const FVector& GridBase = Geo.GridBase;
	const FColor C = Tool == 0 ? FColor::Red : Tool == 1 ? FColor::Green : Tool == 2 ? FColor::Cyan : FColor::White;
	DrawDebugCircle(World, GridBase + FVector(XY.X * 100.0, XY.Y * 100.0, Z * 100.0 + 1.0), BrushR * 100.f, 48, C, false, -1.f, SDPG_Foreground, 0.5f, FVector(1, 0, 0), FVector(0, 1, 0), false);
	// 삽날 윤곽 (ShovelShape 의 0 등고선): 앞 = 둥근 날끝, 뒤 = 곧은 날 뿌리
	const float A = ShovelHalfW(), B = 0.7f * BrushR;
	const FVector2f Fw = ShovelDir, Sd(-ShovelDir.Y, ShovelDir.X);
	auto At = [&](float U, float V) { const FVector2f P = XY + Fw * U + Sd * V; return GridBase + FVector(P.X * 100.0, P.Y * 100.0, Z * 100.0 + 1.5); };
	const FColor Cs = Tool == 0 ? FColor::Red : FColor(255, 160, 120);
	constexpr int32 Ns = 16;
	for (int32 k = 0; k < Ns; ++k)
	{
		const float T0 = -1.f + 2.f * k / Ns, T1 = -1.f + 2.f * (k + 1) / Ns;
		DrawDebugLine(World, At(B * FMath::Sqrt(1.f - T0 * T0), A * T0), At(B * FMath::Sqrt(1.f - T1 * T1), A * T1), Cs, false, -1.f, SDPG_Foreground, 0.6f);
		DrawDebugLine(World, At(-B * FMath::Pow(1.f - T0 * T0, 1.f / 6.f), A * T0), At(-B * FMath::Pow(1.f - T1 * T1, 1.f / 6.f), A * T1), Cs, false, -1.f, SDPG_Foreground, 0.6f);
	}
}
