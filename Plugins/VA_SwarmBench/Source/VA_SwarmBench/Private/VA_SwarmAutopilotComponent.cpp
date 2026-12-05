// Copyright (c) 2026 Vanan Andreas.

#include "VA_SwarmAutopilotComponent.h"

#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "InputAction.h"
#include "VA_SwarmGameSettings.h"

DEFINE_LOG_CATEGORY_STATIC(LogVA_SwarmAutopilot, Log, All);

namespace VA_SwarmAutopilot
{
	/** The combo graph's attack actions. Tools/Editor/make_input_assets.py makes them. */
	const TCHAR* const LightPath = TEXT("/Game/Swarm/Input/IA_Light.IA_Light");
	const TCHAR* const HeavyPath = TEXT("/Game/Swarm/Input/IA_Heavy.IA_Heavy");

	constexpr double ReachedSquared = 150.0 * 150.0;
	constexpr double WaypointSeconds = 8.0;
	constexpr double LightGap = 0.35;
	constexpr double ComboGap = 0.8;
	constexpr float DashMin = 4.f;
	constexpr float DashMax = 6.f;
} // namespace VA_SwarmAutopilot

UVA_SwarmAutopilotComponent::UVA_SwarmAutopilotComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

void UVA_SwarmAutopilotComponent::Configure(int32 Seed, float InRadius, float InHoldSeconds)
{
	Random.Initialize(Seed);
	Radius = InRadius;
	HoldSeconds = InHoldSeconds;
}

void UVA_SwarmAutopilotComponent::BeginPlay()
{
	Super::BeginPlay();
	const UVA_SwarmGameSettings& Settings = UVA_SwarmGameSettings::Get();
	MoveAction = Settings.MoveAction.LoadSynchronous();
	AimAction = Settings.AimAction.LoadSynchronous();
	DashAction = Settings.DashAction.LoadSynchronous();
	LightAction = LoadObject<UInputAction>(nullptr, VA_SwarmAutopilot::LightPath, nullptr, LOAD_NoWarn | LOAD_Quiet);
	HeavyAction = LoadObject<UInputAction>(nullptr, VA_SwarmAutopilot::HeavyPath, nullptr, LOAD_NoWarn | LOAD_Quiet);
	UE_LOG(LogVA_SwarmAutopilot, Display, TEXT("Autopilot on %s: move %s, aim %s, dash %s, light %s, heavy %s"), *GetNameSafe(GetOwner()),
		MoveAction ? TEXT("yes") : TEXT("missing"), AimAction ? TEXT("yes") : TEXT("missing"), DashAction ? TEXT("yes") : TEXT("missing"),
		LightAction ? TEXT("yes") : TEXT("missing"), HeavyAction ? TEXT("yes") : TEXT("missing"));
}

void UVA_SwarmAutopilotComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	const APlayerController* Controller = Cast<APlayerController>(GetOwner());
	const APawn* Pawn = Controller ? Controller->GetPawn() : nullptr;
	UEnhancedInputLocalPlayerSubsystem* Input =
		Controller ? ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(Controller->GetLocalPlayer()) : nullptr;
	if (!Pawn || !Input)
	{
		return;
	}

	const double Now = GetWorld()->GetTimeSeconds();
	const FVector2D Location(Pawn->GetActorLocation());
	const bool bReached = FVector2D::DistSquared(Location, Waypoint) < VA_SwarmAutopilot::ReachedSquared;
	if (bReached && HoldSeconds > 0.f && WaypointTime >= 0.0 && HoldUntil < WaypointTime)
	{
		HoldUntil = Now + HoldSeconds;
	}
	const bool bHolding = Now < HoldUntil;
	if (!bHolding && (WaypointTime < 0.0 || bReached || Now - WaypointTime > VA_SwarmAutopilot::WaypointSeconds))
	{
		const FVector2D Offset(Random.FRandRange(-1.f, 1.f), Random.FRandRange(-1.f, 1.f));
		Waypoint = Offset.GetSafeNormal() * Random.FRandRange(0.f, Radius);
		WaypointTime = Now;
	}

	// The controller reads stick X as world Y and stick Y as world X. While it stands, it keeps the aim it walked in with.
	if (!bHolding)
	{
		const FVector2D Direction = (Waypoint - Location).GetSafeNormal();
		AimStick = FVector2D(Direction.Y, Direction.X);
		if (MoveAction)
		{
			Input->InjectInputForAction(MoveAction, FInputActionValue(AimStick), {}, {});
		}
	}
	if (AimAction)
	{
		Input->InjectInputForAction(AimAction, FInputActionValue(AimStick), {}, {});
	}

	if (Now >= NextAttackTime)
	{
		UInputAction* Attack = ComboStep < 3 ? LightAction : HeavyAction;
		if (Attack)
		{
			Input->InjectInputForAction(Attack, FInputActionValue(true), {}, {});
		}
		ComboStep = (ComboStep + 1) % 4;
		NextAttackTime = Now + (ComboStep == 0 ? VA_SwarmAutopilot::ComboGap : VA_SwarmAutopilot::LightGap);
	}
	if (Now >= NextDashTime && !bHolding)
	{
		if (DashAction && NextDashTime > 0.0)
		{
			Input->InjectInputForAction(DashAction, FInputActionValue(true), {}, {});
		}
		NextDashTime = Now + Random.FRandRange(VA_SwarmAutopilot::DashMin, VA_SwarmAutopilot::DashMax);
	}
}
