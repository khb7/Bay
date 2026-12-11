#include "FreeCamera.h"

#include "Camera/CameraActor.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "../UI/BayPlayerController.h"

void FFreeCamera::Update(APlayerController* PC, ACameraActor* Cam, float Dt)
{
	if (const ABayPlayerController* BPC = Cast<ABayPlayerController>(PC))
	{
		UpdateFromFrame(BPC->GetFrame(), Cam, Dt);
		return;
	}
	UpdateFromKeys(PC, Cam, Dt);
}

void FFreeCamera::UpdateFromFrame(const FBayInputFrame& F, ACameraActor* Cam, float Dt)
{
	// ui-01a: 마우스 끌기 = 예전과 같은 0.25 °/px · 스틱 = 120 °/s
	const float K = F.bLookIsStick ? 120.f * Dt : 0.25f;
	Yaw += K * (float)F.Look.X;
	Pitch = FMath::Clamp(Pitch + (F.bLookIsStick ? K : -K) * (float)F.Look.Y, -89.f, 89.f);   // 스틱 위 = 위로 · 마우스 위 (−y) = 위로
	const FRotator Rot = Rotation();
	FVector Move = Rot.Vector() * F.Move.X + FRotationMatrix(Rot).GetUnitAxis(EAxis::Y) * F.Move.Y + FVector::UpVector * F.Move.Z;
	if (Move.SizeSquared() > 1.0) { Move.Normalize(); }   // 키 = 예전 GetSafeNormal 과 같음, 스틱 = 기울인 만큼
	Cam->SetActorLocationAndRotation(Cam->GetActorLocation() + Move * (F.bBoost ? BoostSpeed : Speed) * Dt, Rot);
}

void FFreeCamera::UpdateFromKeys(APlayerController* PC, ACameraActor* Cam, float Dt)
{
	float Mx = 0.f, My = 0.f;
	PC->GetMousePosition(Mx, My);
	const FVector2D Mouse(Mx, My);
	const bool bMid = PC->IsInputKeyDown(EKeys::MiddleMouseButton);
	if (bMid && bLooking)
	{
		const FVector2D Dm = Mouse - LastMouse;
		Yaw += 0.25f * (float)Dm.X;
		Pitch = FMath::Clamp(Pitch - 0.25f * (float)Dm.Y, -89.f, 89.f);
	}
	bLooking = bMid;
	LastMouse = Mouse;
	const FRotator Rot = Rotation();
	FVector Move = FVector::ZeroVector;
	if (PC->IsInputKeyDown(EKeys::W)) { Move += Rot.Vector(); }
	if (PC->IsInputKeyDown(EKeys::S)) { Move -= Rot.Vector(); }
	if (PC->IsInputKeyDown(EKeys::D)) { Move += FRotationMatrix(Rot).GetUnitAxis(EAxis::Y); }
	if (PC->IsInputKeyDown(EKeys::A)) { Move -= FRotationMatrix(Rot).GetUnitAxis(EAxis::Y); }
	if (PC->IsInputKeyDown(EKeys::E)) { Move += FVector::UpVector; }
	if (PC->IsInputKeyDown(EKeys::Q)) { Move -= FVector::UpVector; }
	const float S = PC->IsInputKeyDown(EKeys::LeftShift) ? BoostSpeed : Speed;
	Cam->SetActorLocationAndRotation(Cam->GetActorLocation() + Move.GetSafeNormal() * S * Dt, Rot);
}
