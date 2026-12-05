// Copyright (c) 2026 Vanan Andreas.

#pragma once

#include "Components/ActorComponent.h"
#include "CoreMinimal.h"
#include "Math/RandomStream.h"

#include "VA_SwarmAutopilotComponent.generated.h"

class UInputAction;

// Drives the local player with injected Enhanced Input actions, the path a gamepad takes. The player walks to seeded waypoints within Radius of the
// arena center, stands HoldSeconds at each one it reaches, aims along its path, repeats a combo of three lights and a heavy, and dashes every 4 to 6 s
// except while it stands. The bench subsystem adds it to the local player controller on each machine started with -SwarmAutopilot=<seed>.
UCLASS()
class UVA_SwarmAutopilotComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UVA_SwarmAutopilotComponent();

	void Configure(int32 Seed, float InRadius, float InHoldSeconds);

	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	UPROPERTY(Transient)
	TObjectPtr<UInputAction> MoveAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> AimAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> DashAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> LightAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> HeavyAction;

	FRandomStream Random;
	FVector2D Waypoint = FVector2D::ZeroVector;
	double WaypointTime = -1.0;
	double NextAttackTime = 0.0;
	double NextDashTime = 0.0;
	float Radius = 3000.f;
	float HoldSeconds = 0.f;
	double HoldUntil = -1.0;
	FVector2D AimStick = FVector2D::ZeroVector;

	/** 0 to 2 are lights, 3 is the heavy */
	int32 ComboStep = 0;
};
