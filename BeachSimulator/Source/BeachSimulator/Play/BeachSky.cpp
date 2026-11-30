#include "BeachSky.h"

#include "Components/VolumetricCloudComponent.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/Parse.h"
#include "ProceduralMeshComponent.h"
#include "../Mesh/SandMaterialBuilder.h"

DEFINE_LOG_CATEGORY_STATIC(LogBeachSky, Log, All);

namespace
{
	bool IsLandscape(const AActor* A) { return A && A->GetClass()->GetName().Contains(TEXT("Landscape")); }

	// 경계 b 에서 바깥으로 첫 간격 d0, 비 r 로 늘려 R 까지
	void AddGeometric(TArray<double>& Out, double b, double Dir, double d0, double r, double R)
	{
		double x = b, d = d0;
		while (FMath::Abs(x) < R) { x += Dir * d; d *= r; Out.Add(FMath::Clamp(x, -R, R)); }
	}

	void SortUnique(TArray<double>& V)
	{
		V.Sort();
		TArray<double> U;
		for (double x : V) { if (U.Num() == 0 || x - U.Last() > 1.0) { U.Add(x); } }
		V = MoveTemp(U);
	}
}

void FBeachSky::Setup(UWorld& World, const TCHAR* Cmd, const FBeachSkyLayout& L, UObject* Outer)
{
	if (FParse::Param(Cmd, TEXT("keepterrain"))) { UE_LOG(LogBeachSky, Display, TEXT("D-L1: -keepterrain — 템플릿 지형 · 구름 그대로")); return; }
	bActive = true;
	HideLandscape(World);
	BuildPlanes(World, L, Outer);
	SetupClouds(World, Cmd, Outer);
}

void FBeachSky::HideLandscape(UWorld& World)
{
	// OpenWorld 템플릿의 Landscape (흰 바닥 + 언덕) — Narrabeen 은 동쪽이 열린 바다라 수평선에 육지가 없다 (papers D-L1). World Partition 은 나중에 스트리밍되므로 Tick 에서도 다시 본다
	int32 N = 0;
	for (TActorIterator<AActor> It(&World); It; ++It)
	{
		if (IsLandscape(*It) && !It->IsHidden()) { It->SetActorHiddenInGame(true); It->SetActorEnableCollision(false); ++N; }
	}
	if (N > 0) { UE_LOG(LogBeachSky, Display, TEXT("D-L1: Landscape %d 개 숨김"), N); }
}

void FBeachSky::BuildPlanes(UWorld& World, const FBeachSkyLayout& L, UObject* Outer)
{
	// 격자 메시 밖 전부를 성긴 평면으로: 땅 쪽 = 후빈 높이 → 땅끝까지 경사, 바다 쪽 = 수면 0 m. 반경 30 km (눈높이 수평선 4.7 km 보다 충분히 멂)
	const double R = 30.0e5;
	TArray<double> Xs = { -R, L.LandBackX, L.ShoreX, L.Inner.Min.X, L.Inner.Max.X, L.Outer.Min.X, L.Outer.Max.X, R };
	AddGeometric(Xs, FMath::Min(L.LandBackX, L.Inner.Min.X), -1.0, 2000.0, 1.6, R);
	AddGeometric(Xs, FMath::Max(L.Inner.Max.X, L.Outer.Max.X), 1.0, 2000.0, 1.6, R);
	TArray<double> Ys = { -R, L.Inner.Min.Y, L.Inner.Max.Y, L.Outer.Min.Y, L.Outer.Max.Y, R };
	AddGeometric(Ys, FMath::Min(L.Inner.Min.Y, L.Outer.Min.Y), -1.0, 2000.0, 1.6, R);
	AddGeometric(Ys, FMath::Max(L.Inner.Max.Y, L.Outer.Max.Y), 1.0, 2000.0, 1.6, R);
	SortUnique(Xs); SortUnique(Ys);

	auto LandZ = [&](double x)
	{
		if (x <= L.LandBackX) { return L.LandZ; }
		if (x >= L.ShoreX) { return 0.0; }
		return L.LandZ * (L.ShoreX - x) / FMath::Max(L.ShoreX - L.LandBackX, 1.0);
	};
	auto Inside = [](const FBox2D& B, double x, double y) { return B.bIsValid && x > B.Min.X && x < B.Max.X && y > B.Min.Y && y < B.Max.Y; };

	// 단면 0 바다 (M_Water) · 1 바다 밑판 (불투명, 반투명 물 아래 빈 곳 가림) · 2 모래 경사 · 3 땅 (식생 자리 — 임시 단색)
	struct FSec { TArray<FVector> V, N; TArray<FVector2D> U; TArray<int32> T; };
	FSec S[4];
	auto Quad = [&](FSec& Q, double x0, double x1, double y0, double y1, TFunctionRef<double(double)> Z)
	{
		const int32 o = Q.V.Num();
		Q.V.Append({ FVector(x0, y0, Z(x0)), FVector(x1, y0, Z(x1)), FVector(x0, y1, Z(x0)), FVector(x1, y1, Z(x1)) });
		const FVector Nn = FVector(-(Z(x1) - Z(x0)) / FMath::Max(x1 - x0, 1.0), 0.0, 1.0).GetSafeNormal();
		Q.N.Append({ Nn, Nn, Nn, Nn });
		Q.U.Append({ FVector2D::ZeroVector, FVector2D::ZeroVector, FVector2D::ZeroVector, FVector2D::ZeroVector });   // 바다: 상수 텍스처 · 모래: UV = 모션 벡터 0
		Q.T.Append({ o, o + 2, o + 1, o + 1, o + 2, o + 3 });
	};
	for (int32 j = 0; j + 1 < Ys.Num(); ++j)
	for (int32 i = 0; i + 1 < Xs.Num(); ++i)
	{
		const double x0 = Xs[i], x1 = Xs[i + 1], y0 = Ys[j], y1 = Ys[j + 1];
		const double cx = 0.5 * (x0 + x1), cy = 0.5 * (y0 + y1);
		if (Inside(L.Inner, cx, cy) || Inside(L.Outer, cx, cy)) { continue; }
		if (cx > L.ShoreX)
		{
			Quad(S[0], x0, x1, y0, y1, [](double) { return 0.0; });
			Quad(S[1], x0, x1, y0, y1, [](double) { return -500.0; });
		}
		else { Quad(S[cx > L.LandBackX ? 2 : 3], x0, x1, y0, y1, LandZ); }
	}

	AActor* A = World.SpawnActor<AActor>();
	UProceduralMeshComponent* M = NewObject<UProceduralMeshComponent>(A);
	A->SetRootComponent(M); M->RegisterComponent(); A->SetActorLocation(L.Base);
	M->SetCastShadow(false);
	const TArray<FColor> NoC; const TArray<FProcMeshTangent> NoT;
	for (int32 s = 0; s < 4; ++s) { M->CreateMeshSection(s, S[s].V, S[s].T, S[s].N, S[s].U, NoC, NoT, false); }

	// 바다: M_Water 에 상수 격자 텍스처 (w 0 · h 10 m · b −10 m · 젖음 1 = 거품 0) — 깊은 물 색, 평평
	UTextureRenderTarget2D* Rt = NewObject<UTextureRenderTarget2D>(Outer);
	Rt->ClearColor = FLinearColor(0.f, 10.f, -10.f, 1.f);
	Rt->InitCustomFormat(2, 2, PF_A32B32G32R32F, false);
	Rt->UpdateResourceImmediate(true);
	if (UMaterialInterface* W = LoadObject<UMaterialInterface>(nullptr, *(FString(SandMaterial::WaterPath()) + TEXT(".M_Water"))))
	{
		UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(W, Outer);
		D->SetTextureParameterValue(TEXT("GridTex"), Rt);
		D->SetScalarParameterValue(TEXT("CellCm"), 1.0e5f);
		M->SetMaterial(0, D);
	}
	UMaterialInterface* Basic = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	auto Solid = [&](int32 s, const FLinearColor& C)
	{
		if (!Basic) { return; }
		UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(Basic, Outer);
		D->SetVectorParameterValue(TEXT("Color"), C);
		M->SetMaterial(s, D);
	};
	Solid(1, FLinearColor(0.005f, 0.03f, 0.035f));
	if (UMaterialInterface* Sm = LoadObject<UMaterialInterface>(nullptr, *(FString(SandMaterial::DefaultPath()) + TEXT(".M_Sand")))) { M->SetMaterial(2, Sm); }
	Solid(3, FLinearColor(0.07f, 0.09f, 0.04f));
	UE_LOG(LogBeachSky, Display, TEXT("D-L1: 배경 평면 — 바다 %d · 모래 %d · 땅 %d 칸 (반경 %.0f km)"), S[0].T.Num() / 6, S[2].T.Num() / 6, S[3].T.Num() / 6, R * 1e-5);
}

void FBeachSky::SetupClouds(UWorld& World, const TCHAR* Cmd, UObject* Outer)
{
	UVolumetricCloudComponent* C = nullptr;
	for (TActorIterator<AActor> It(&World); It && !C; ++It) { C = It->FindComponentByClass<UVolumetricCloudComponent>(); }
	if (!C) { UE_LOG(LogBeachSky, Warning, TEXT("D-L1: VolumetricCloud 없음")); return; }
	// fair-weather cumulus (papers D-L1): 바닥 ~1 km · 두께 humilis 0.15–0.3 ~ mediocris ~1 km. UE 5.8 LayerHeight = 두께 (km, 바닥 위)
	float Bottom = 1.0f, Height = 0.8f;
	FParse::Value(Cmd, TEXT("cloudbottom="), Bottom); FParse::Value(Cmd, TEXT("cloudheight="), Height);
	UE_LOG(LogBeachSky, Display, TEXT("D-L1: 구름층 %.2f+%.2f km → %.2f+%.2f km"), C->LayerBottomAltitude, C->LayerHeight, Bottom, Height);
	C->SetLayerBottomAltitude(Bottom);
	C->SetLayerHeight(Height);

	UMaterialInterface* Base = C->GetMaterial();
	if (!Base) { return; }
	UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(Base, Outer);
	// 모양 (시험 sky D, m3-log 참고 papers D-L1): 커버리지 0 · 텍스처 한 장 32 km → 1 km 남짓 덩어리, 하늘 절반쯤 (시드니 오후 4.3 okta)
	Scale = 32.f; float Cover = 0.f;
	FParse::Value(Cmd, TEXT("cloudcover="), Cover); FParse::Value(Cmd, TEXT("cloudscale="), Scale);
	D->SetScalarParameterValue(TEXT("Cloud_GlobalCoverage"), Cover);
	D->SetScalarParameterValue(TEXT("Layout_CloudGlobalScale"), Scale);
	// 흘러가기: Layout_GlobalTexturePlacement 1 = 텍스처 한 장 (Scale km, 시험 skyPy 로 확인) — Tick 에서 바람 속도로 민다. 여름 주풍 E → 바다에서 땅 쪽 (−X)
	FParse::Value(Cmd, TEXT("cloudwind="), WindMs);
	// 생성 · 소멸: 엔진 바람 (노이즈만 흐름) 을 아주 약하게 — 기본 (배율 0.333) 은 10 초 만에 모양이 바뀜, 수명 10–45 분 (D-L1) 이 되게 ~1/60
	float Evolve = 0.006f; FParse::Value(Cmd, TEXT("cloudevolve="), Evolve);
	D->SetVectorParameterValue(TEXT("Layout_WindControls"), FLinearColor(-1.f, 0.f, 0.f, Evolve));
	TArray<FMaterialParameterInfo> Infos; TArray<FGuid> Ids;
	if (FParse::Param(Cmd, TEXT("cloudlog")))   // 파라미터 이름 · 값 목록
	{
		D->GetAllScalarParameterInfo(Infos, Ids);
		for (const FMaterialParameterInfo& I : Infos) { float v = 0.f; D->GetScalarParameterValue(I, v); UE_LOG(LogBeachSky, Display, TEXT("D-L1 구름 스칼라 %s = %.4f"), *I.Name.ToString(), v); }
		D->GetAllVectorParameterInfo(Infos, Ids);
		for (const FMaterialParameterInfo& I : Infos) { FLinearColor v; D->GetVectorParameterValue(I, v); UE_LOG(LogBeachSky, Display, TEXT("D-L1 구름 벡터 %s = %s"), *I.Name.ToString(), *v.ToString()); }
	}
	// 시험용 덮어쓰기: -cloudp=이름:값,이름:값 (스칼라)
	FString Over;
	if (FParse::Value(Cmd, TEXT("cloudp="), Over, false))
	{
		TArray<FString> Items; Over.ParseIntoArray(Items, TEXT(","));
		for (const FString& It : Items)
		{
			FString K, V;
			if (It.Split(TEXT(":"), &K, &V)) { D->SetScalarParameterValue(*K, FCString::Atof(*V)); UE_LOG(LogBeachSky, Display, TEXT("D-L1 구름 %s ← %s"), *K, *V); }
		}
	}
	// -cloudv=이름:x/y/z/w;이름:... (벡터)
	if (FParse::Value(Cmd, TEXT("cloudv="), Over, false))
	{
		TArray<FString> Items; Over.ParseIntoArray(Items, TEXT(";"));
		for (const FString& It : Items)
		{
			FString K, V; TArray<FString> C4;
			if (It.Split(TEXT(":"), &K, &V) && V.ParseIntoArray(C4, TEXT("/")) == 4)
			{
				D->SetVectorParameterValue(*K, FLinearColor(FCString::Atof(*C4[0]), FCString::Atof(*C4[1]), FCString::Atof(*C4[2]), FCString::Atof(*C4[3])));
				UE_LOG(LogBeachSky, Display, TEXT("D-L1 구름 %s ← %s"), *K, *V);
			}
		}
	}
	C->SetMaterial(D);
	CloudMid = D;
}

void FBeachSky::Tick(UWorld& World, float Dt)
{
	if (!bActive) { return; }
	Elapsed += Dt;
	HideTimer -= Dt;
	if (Elapsed < 60.f && HideTimer <= 0.f) { HideTimer = 0.5f; HideLandscape(World); }
	if (UMaterialInstanceDynamic* D = CloudMid.Get())
	{
		Drift.X -= WindMs * Dt / (Scale * 1000.f);
		D->SetVectorParameterValue(TEXT("Layout_GlobalTexturePlacement"), FLinearColor(FMath::Fmod(Drift.X, 1.f), FMath::Fmod(Drift.Y, 1.f), 0.f, 0.f));
	}
}
