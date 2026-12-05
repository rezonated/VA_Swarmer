// Copyright (c) 2026 Vanan Andreas.

#include "VA_SwarmPlayerController.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Camera/CameraTypes.h"
#include "Camera/PlayerCameraManager.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "Engine/NetConnection.h"
#include "Engine/World.h"
#include "GAS/VA_SwarmAbility_Dash.h"
#include "InputMappingContext.h"
#include "VA_SwarmDamageNumberPacking.h"
#include "VA_SwarmCharacter.h"
#include "VA_SwarmGameMode.h"
#include "VA_SwarmGameSettings.h"
#include "VA_SwarmGameState.h"
#include "VA_SwarmHordeSubsystem.h"
#include "VA_SwarmPlayerState.h"

#if PLATFORM_WASM
#include <emscripten/html5.h>
#endif

#include UE_INLINE_GENERATED_CPP_BY_NAME(VA_SwarmPlayerController)

namespace VA_SwarmPlayerControllerPrivate
{
	// Right stick aim wins over the cursor for this long after the stick moves
	constexpr double StickAimHold = 1.0;
	constexpr double QuitConfirmSeconds = 3.0;

#if PLATFORM_WASM
	TWeakObjectPtr<AVA_SwarmPlayerController> VisibilityController;

	// Browsers stop the frame loop in a hidden tab, so the hide is sent from the event and flushed at once
	EM_BOOL OnVisibilityChange(int EventType, const EmscriptenVisibilityChangeEvent* Event, void* UserData)
	{
		if (AVA_SwarmPlayerController* Controller = VisibilityController.Get())
		{
			Controller->ReportTabHidden(Event->hidden != 0);
			if (UNetConnection* Connection = Controller->GetNetConnection())
			{
				Connection->FlushNet();
			}
		}
		return EM_FALSE;
	}
#endif
} // namespace VA_SwarmPlayerControllerPrivate

AVA_SwarmPlayerController::AVA_SwarmPlayerController()
{
	bShowMouseCursor = true;
}

void AVA_SwarmPlayerController::BeginPlay()
{
	Super::BeginPlay();
#if PLATFORM_WASM
	if (IsLocalController() && GetNetMode() == NM_Client)
	{
		VA_SwarmPlayerControllerPrivate::VisibilityController = this;
		emscripten_set_visibilitychange_callback(nullptr, EM_FALSE, &VA_SwarmPlayerControllerPrivate::OnVisibilityChange);
	}
#endif
}

void AVA_SwarmPlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
#if PLATFORM_WASM
	if (VA_SwarmPlayerControllerPrivate::VisibilityController.Get() == this)
	{
		emscripten_set_visibilitychange_callback(nullptr, EM_FALSE, nullptr);
		VA_SwarmPlayerControllerPrivate::VisibilityController.Reset();
	}
#endif
	Super::EndPlay(EndPlayReason);
}

void AVA_SwarmPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();
	const UVA_SwarmGameSettings& Settings = UVA_SwarmGameSettings::Get();
	if (UEnhancedInputLocalPlayerSubsystem* InputSubsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
	{
		if (const UInputMappingContext* Mapping = Settings.InputMapping.LoadSynchronous())
		{
			InputSubsystem->AddMappingContext(Mapping, 0);
		}
	}
	if (UEnhancedInputComponent* Input = Cast<UEnhancedInputComponent>(InputComponent))
	{
		if (const UInputAction* Action = Settings.MoveAction.LoadSynchronous())
		{
			Input->BindAction(Action, ETriggerEvent::Triggered, this, &AVA_SwarmPlayerController::Move);
		}
		if (const UInputAction* Action = Settings.AimAction.LoadSynchronous())
		{
			Input->BindAction(Action, ETriggerEvent::Triggered, this, &AVA_SwarmPlayerController::Aim);
		}
		if (const UInputAction* Action = Settings.DashAction.LoadSynchronous())
		{
			Input->BindAction(Action, ETriggerEvent::Started, this, &AVA_SwarmPlayerController::Dash);
		}
		if (const UInputAction* Action = Settings.ZoomAction.LoadSynchronous())
		{
			Input->BindAction(Action, ETriggerEvent::Triggered, this, &AVA_SwarmPlayerController::Zoom);
		}
	}
	InputComponent->BindKey(EKeys::R, IE_Pressed, this, &AVA_SwarmPlayerController::RestartMatch);
	InputComponent->BindKey(EKeys::Escape, IE_Pressed, this, &AVA_SwarmPlayerController::Quit);
}

void AVA_SwarmPlayerController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);
	UpdateAim();
	UpdateSpectating();
#if PLATFORM_WASM
	if (GetNetMode() == NM_Client)
	{
		EmscriptenVisibilityChangeEvent Status;
		if (emscripten_get_visibility_status(&Status) == EMSCRIPTEN_RESULT_SUCCESS)
		{
			ReportTabHidden(Status.hidden != 0);
		}
	}
#endif
}

void AVA_SwarmPlayerController::Move(const FInputActionValue& Value)
{
	// The camera looks along +X, so stick up is +X and stick right is +Y
	const FVector2D Axis = Value.Get<FVector2D>();
	if (APawn* ControlledPawn = GetPawn())
	{
		ControlledPawn->AddMovementInput(FVector(Axis.Y, Axis.X, 0.0));
	}
}

void AVA_SwarmPlayerController::Aim(const FInputActionValue& Value)
{
	const FVector2D Axis = Value.Get<FVector2D>();
	if (Axis.SizeSquared() > 0.25)
	{
		StickAim = Axis;
		StickAimTime = GetWorld()->GetRealTimeSeconds();
	}
}

void AVA_SwarmPlayerController::UpdateAim()
{
	const APawn* ControlledPawn = GetPawn();
	if (!ControlledPawn)
	{
		return;
	}
	const FVector PawnLocation = ControlledPawn->GetActorLocation();
	FVector Direction = FVector::ZeroVector;
	if (GetWorld()->GetRealTimeSeconds() - StickAimTime < VA_SwarmPlayerControllerPrivate::StickAimHold)
	{
		Direction = FVector(StickAim.Y, StickAim.X, 0.0);
	}
	else
	{
		FVector Origin;
		FVector Ray;
		if (DeprojectMousePositionToWorld(Origin, Ray) && FMath::Abs(Ray.Z) > UE_KINDA_SMALL_NUMBER)
		{
			// Where the cursor ray meets the plane at the pawn's height
			const double Distance = (PawnLocation.Z - Origin.Z) / Ray.Z;
			if (Distance > 0.0)
			{
				Direction = Origin + Ray * Distance - PawnLocation;
			}
		}
	}
	Direction.Z = 0.0;
	if (Direction.SizeSquared() > 1.0)
	{
		SetControlRotation(FRotator(0.0, Direction.Rotation().Yaw, 0.0));
	}
}

void AVA_SwarmPlayerController::UpdateSpectating()
{
	if (PlayerCameraManager && Cast<APawn>(GetViewTarget()))
	{
		const FMinimalViewInfo& View = PlayerCameraManager->GetCameraCacheView();
		LastViewLocation = View.Location;
		LastViewRotation = View.Rotation;
		LastViewFOV = View.FOV;
		LastViewAxisConstraint = View.AspectRatioAxisConstraint;
		bHasLastView = true;
	}
	const AVA_SwarmGameState* SwarmState = GetWorld()->GetGameState<AVA_SwarmGameState>();
	if (GetPawn() || !SwarmState)
	{
		return;
	}
	auto IsAlivePawn = [](const APawn* Candidate)
	{
		const AVA_SwarmPlayerState* State = Candidate ? Candidate->GetPlayerState<AVA_SwarmPlayerState>() : nullptr;
		return State && !State->IsDead();
	};
	if (IsAlivePawn(Cast<APawn>(GetViewTarget())))
	{
		return;
	}
	for (const APlayerState* Other : SwarmState->PlayerArray)
	{
		if (Other != PlayerState && IsAlivePawn(Other->GetPawn()))
		{
			SetViewTarget(Other->GetPawn());
			return;
		}
	}
}

void AVA_SwarmPlayerController::CalcCamera(float DeltaTime, FMinimalViewInfo& OutResult)
{
	// Runs only while this controller is the view target: nobody is left to watch. A controller has no view of its own, so the camera keeps
	// the last view from a pawn.
	if (!bHasLastView)
	{
		Super::CalcCamera(DeltaTime, OutResult);
		return;
	}
	OutResult.Location = LastViewLocation;
	OutResult.Rotation = LastViewRotation;
	OutResult.FOV = LastViewFOV;
	OutResult.AspectRatioAxisConstraint = LastViewAxisConstraint;
}

void AVA_SwarmPlayerController::Dash()
{
	if (UAbilitySystemComponent* AbilitySystem = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(PlayerState))
	{
		AbilitySystem->TryActivateAbilityByClass(UVA_SwarmAbility_Dash::StaticClass());
	}
}

void AVA_SwarmPlayerController::Zoom(const FInputActionValue& Value)
{
	// Wheel up is positive and moves the camera in
	if (AVA_SwarmCharacter* SwarmCharacter = Cast<AVA_SwarmCharacter>(GetPawn()))
	{
		SwarmCharacter->AddCameraZoom(-Value.Get<float>());
	}
}

void AVA_SwarmPlayerController::RestartMatch()
{
	const AVA_SwarmGameState* SwarmState = GetWorld()->GetGameState<AVA_SwarmGameState>();
	AVA_SwarmGameMode* GameMode = GetWorld()->GetAuthGameMode<AVA_SwarmGameMode>();
	if (GameMode && IsLocalController() && SwarmState && SwarmState->GetPhase() == EVA_SwarmMatchPhase::GameOver)
	{
		GameMode->RestartMatch();
	}
}

bool AVA_SwarmPlayerController::IsQuitPending() const
{
	return GetWorld()->GetRealTimeSeconds() < QuitPendingUntil;
}

void AVA_SwarmPlayerController::Quit()
{
	const UWorld* World = GetWorld();
	if (World->GetNetMode() == NM_Client)
	{
		ConsoleCommand(TEXT("disconnect"));
		return;
	}
	// A host with others connected confirms with a second press
	const AGameStateBase* GameStateBase = World->GetGameState();
	const bool bOthersConnected = World->GetNetMode() == NM_ListenServer && GameStateBase && GameStateBase->PlayerArray.Num() > 1;
	if (bOthersConnected && !IsQuitPending())
	{
		QuitPendingUntil = World->GetRealTimeSeconds() + VA_SwarmPlayerControllerPrivate::QuitConfirmSeconds;
		return;
	}
	ConsoleCommand(TEXT("quit"));
}

void AVA_SwarmPlayerController::ReportTabHidden(bool bIsHidden)
{
	if (bIsHidden != bTabHidden)
	{
		bTabHidden = bIsHidden;
		ServerSetTabHidden(bIsHidden);
	}
}

void AVA_SwarmPlayerController::ServerSetTabHidden_Implementation(bool bIsHidden)
{
	if (AVA_SwarmGameMode* GameMode = GetWorld()->GetAuthGameMode<AVA_SwarmGameMode>())
	{
		GameMode->SetPlayerHidden(*this, bIsHidden);
	}
}

void AVA_SwarmPlayerController::SendDamageNumbers(TConstArrayView<FVA_SwarmDamageNumber> Numbers)
{
	PackBuffer.Reset();
	VA_SwarmDamageNumberPacking::Pack(Numbers, UVA_SwarmGameSettings::Get().DamageNumbersPerRpc, PackBuffer);
	if (!PackBuffer.IsEmpty())
	{
		ClientReceiveDamageNumbers(PackBuffer);
	}
}

void AVA_SwarmPlayerController::ClientReceiveDamageNumbers_Implementation(const TArray<uint8>& Packed)
{
	const UVA_SwarmHordeSubsystem* Horde = GetWorld()->GetSubsystem<UVA_SwarmHordeSubsystem>();
	const float Z = (Horde ? Horde->GetFloorZ() : 0.f) + UVA_SwarmGameSettings::Get().DamageNumberHeight;
	ReceivedNumbers.Reset();
	VA_SwarmDamageNumberPacking::Unpack(Packed, Z, ReceivedNumbers);
	if (UVA_SwarmPresentationSubsystem* Presentation = GetWorld()->GetSubsystem<UVA_SwarmPresentationSubsystem>())
	{
		Presentation->RaiseDamageNumbers(ReceivedNumbers);
	}
}
