// 자유 카메라 (둘러보기 · 이동) — SandWaves · SandPlay 가 같이 쓴다.
//   입력 묶음 (ABayPlayerController 의 FBayInputFrame): 마우스 끌기 0.25 °/px · 스틱 120 °/s, 이동은 묶음의 Move (기울인 만큼)
//   날 입력 (컨트롤러가 ABayPlayerController 가 아닐 때): 가운데 버튼 끌기 = 둘러보기 · WASD QE = 이동 · Shift = 빠르게
#pragma once

#include "CoreMinimal.h"

class ACameraActor;
class APlayerController;
struct FBayInputFrame;

struct FFreeCamera
{
	float Yaw = 0.f, Pitch = -20.f;   // 도
	float Speed = 200.f;              // cm/s
	float BoostSpeed = 600.f;         // Shift · 부스트

	FRotator Rotation() const { return FRotator(Pitch, Yaw, 0.f); }
	void SetRotation(const FRotator& R) { Yaw = (float)R.Yaw; Pitch = (float)R.Pitch; }

	/** 컨트롤러가 ABayPlayerController 면 입력 묶음, 아니면 날 마우스 · 키 */
	void Update(APlayerController* PC, ACameraActor* Cam, float Dt);
	/** 입력 묶음으로 */
	void UpdateFromFrame(const FBayInputFrame& F, ACameraActor* Cam, float Dt);
	/** 날 마우스 · 키로 */
	void UpdateFromKeys(APlayerController* PC, ACameraActor* Cam, float Dt);

private:
	FVector2D LastMouse = FVector2D::ZeroVector;
	bool bLooking = false;
};
