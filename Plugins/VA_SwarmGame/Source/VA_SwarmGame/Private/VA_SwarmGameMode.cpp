// Copyright (c) 2026 Vanan Andreas.

#include "VA_SwarmGameMode.h"

#include "AbilitySystemComponent.h"
#include "Engine/World.h"
#include "GAS/VA_SwarmEffects.h"
#include "GAS/VA_SwarmHordeProxy.h"
#include "TimerManager.h"
#include "VA_FlowFieldSubsystem.h"
#include "VA_SwarmCharacter.h"
#include "VA_SwarmGameLog.h"
#include "VA_SwarmGameSettings.h"
#include "VA_SwarmGameState.h"
#include "VA_SwarmHordeSubsystem.h"
#include "VA_SwarmHUD.h"
#include "VA_SwarmPlayerController.h"
#include "VA_SwarmPlayerState.h"
#include "VA_SwarmTags.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(VA_SwarmGameMode)

AVA_SwarmGameMode::AVA_SwarmGameMode()
{
	DefaultPawnClass = AVA_SwarmCharacter::StaticClass();
	PlayerControllerClass = AVA_SwarmPlayerController::StaticClass();
	PlayerStateClass = AVA_SwarmPlayerState::StaticClass();
	GameStateClass = AVA_SwarmGameState::StaticClass();
	HUDClass = AVA_SwarmHUD::StaticClass();
}

void AVA_SwarmGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	HordeProxy = GetWorld()->SpawnActor<AVA_SwarmHordeProxy>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
}

void AVA_SwarmGameMode::PreLogin(const FString& Options, const FString& Address, const FUniqueNetIdRepl& UniqueId, FString& ErrorMessage)
{
	Super::PreLogin(Options, Address, UniqueId, ErrorMessage);
	if (ErrorMessage.IsEmpty() && GetNumPlayers() >= UVA_SwarmGameSettings::Get().MaxPlayers)
	{
		ErrorMessage = TEXT("Server full");
	}
}

void AVA_SwarmGameMode::PostLogin(APlayerController* NewPlayer)
{
	if (UVA_SwarmHordeSubsystem* Horde = GetWorld()->GetSubsystem<UVA_SwarmHordeSubsystem>(); Horde && NewPlayer)
	{
		Horde->RegisterPlayer(*NewPlayer);
	}
	Super::PostLogin(NewPlayer);
}

void AVA_SwarmGameMode::Logout(AController* Exiting)
{
	// A disconnect counts as a death
	if (AVA_SwarmPlayerState* State = Exiting ? Exiting->GetPlayerState<AVA_SwarmPlayerState>() : nullptr)
	{
		State->SetDead(true, 0.f);
	}
	const APlayerController* Player = Cast<APlayerController>(Exiting);
	if (UVA_SwarmHordeSubsystem* Horde = GetWorld()->GetSubsystem<UVA_SwarmHordeSubsystem>(); Horde && Player)
	{
		Horde->UnregisterPlayer(*Player);
	}
	Super::Logout(Exiting);
	RefreshLiving();
}

UClass* AVA_SwarmGameMode::GetDefaultPawnClassForController_Implementation(AController* InController)
{
	if (UClass* Class = UVA_SwarmGameSettings::Get().PlayerCharacterClass.LoadSynchronous())
	{
		return Class;
	}
	return Super::GetDefaultPawnClassForController_Implementation(InController);
}

const APawn* AVA_SwarmGameMode::FindLivingTeammate(const AController* Except) const
{
	for (const APlayerState* State : GameState->PlayerArray)
	{
		const AVA_SwarmPlayerState* SwarmState = Cast<AVA_SwarmPlayerState>(State);
		if (SwarmState && !SwarmState->IsDead() && SwarmState->GetOwningController() != Except && SwarmState->GetPawn())
		{
			return SwarmState->GetPawn();
		}
	}
	return nullptr;
}

void AVA_SwarmGameMode::RestartPlayer(AController* NewPlayer)
{
	if (!NewPlayer || NewPlayer->IsPendingKillPending())
	{
		return;
	}
	const UVA_SwarmGameSettings& Settings = UVA_SwarmGameSettings::Get();
	const UVA_FlowFieldSubsystem* FlowField = GetWorld()->GetSubsystem<UVA_FlowFieldSubsystem>();
	const APawn* Teammate = FindLivingTeammate(NewPlayer);
	bool bNextToTeammate = false;
	if (Teammate && FlowField)
	{
		// Half the radius away in a random direction, then the nearest walkable cell within the other half
		const float Half = Settings.RespawnRadius * 0.5f;
		const FVector Toward = FRotator(0.0, FMath::FRandRange(0.0, 360.0), 0.0).Vector() * Half;
		FVector Location;
		if (FlowField->FindWalkableCellNear(Teammate->GetActorLocation() + Toward, Half, Location))
		{
			Location.Z = Teammate->GetActorLocation().Z;
			RestartPlayerAtTransform(NewPlayer, FTransform(FRotator(0.0, Teammate->GetActorRotation().Yaw, 0.0), Location));
			bNextToTeammate = true;
		}
	}
	if (!bNextToTeammate)
	{
		Super::RestartPlayer(NewPlayer);
	}

	AVA_SwarmPlayerState* State = NewPlayer->GetPlayerState<AVA_SwarmPlayerState>();
	if (!NewPlayer->GetPawn() || !State)
	{
		return;
	}
	State->SetDead(false, 0.f);
	State->ResetHealth();
	UE_LOG(LogVA_SwarmGame, Display, TEXT("%s spawned%s"), *State->GetPlayerName(), bNextToTeammate ? TEXT(" next to a teammate") : TEXT(""));
	if (bNextToTeammate)
	{
		UAbilitySystemComponent* AbilitySystem = State->GetAbilitySystemComponent();
		VA_SwarmEffects::GrantTag(*AbilitySystem, *AbilitySystem, VA_SwarmTags::State_Protected, Settings.SpawnProtectionSeconds);
		State->SetSpawnProtected(true);
		FTimerHandle Timer;
		GetWorldTimerManager().SetTimer(Timer,
			FTimerDelegate::CreateUObject(this, &AVA_SwarmGameMode::EndSpawnProtection, TWeakObjectPtr<AController>(NewPlayer)),
			Settings.SpawnProtectionSeconds, false);
	}
	UpdateHordeFlags(*NewPlayer);
	RefreshLiving();
}

void AVA_SwarmGameMode::EndSpawnProtection(TWeakObjectPtr<AController> Controller)
{
	AController* Player = Controller.Get();
	if (AVA_SwarmPlayerState* State = Player ? Player->GetPlayerState<AVA_SwarmPlayerState>() : nullptr)
	{
		State->SetSpawnProtected(false);
		UpdateHordeFlags(*Player);
	}
}

void AVA_SwarmGameMode::OnPlayerDied(AController& Controller)
{
	AVA_SwarmPlayerState* State = Controller.GetPlayerState<AVA_SwarmPlayerState>();
	if (!State || State->IsDead())
	{
		return;
	}
	const UVA_SwarmGameSettings& Settings = UVA_SwarmGameSettings::Get();
	State->SetDead(true, GetWorld()->GetTimeSeconds() + Settings.RespawnSeconds);
	UE_LOG(LogVA_SwarmGame, Display, TEXT("%s died"), *State->GetPlayerName());
	if (AVA_SwarmCharacter* Character = Cast<AVA_SwarmCharacter>(Controller.GetPawn()))
	{
		Controller.UnPossess();
		Character->Die();
	}
	UpdateHordeFlags(Controller);
	RefreshLiving();

	const AVA_SwarmGameState* SwarmState = GetGameState<AVA_SwarmGameState>();
	if (SwarmState && SwarmState->GetPhase() == EVA_SwarmMatchPhase::Playing)
	{
		FTimerHandle Timer;
		GetWorldTimerManager().SetTimer(
			Timer, FTimerDelegate::CreateUObject(this, &AVA_SwarmGameMode::Respawn, TWeakObjectPtr<AController>(&Controller)), Settings.RespawnSeconds, false);
	}
}

void AVA_SwarmGameMode::Respawn(TWeakObjectPtr<AController> Controller)
{
	AController* Player = Controller.Get();
	const AVA_SwarmPlayerState* State = Player ? Player->GetPlayerState<AVA_SwarmPlayerState>() : nullptr;
	const AVA_SwarmGameState* SwarmState = GetGameState<AVA_SwarmGameState>();
	if (State && State->IsDead() && SwarmState && SwarmState->GetPhase() == EVA_SwarmMatchPhase::Playing)
	{
		RestartPlayer(Player);
	}
}

void AVA_SwarmGameMode::RestartMatch()
{
	GetWorld()->ServerTravel(TEXT("?Restart"));
}

void AVA_SwarmGameMode::SetPlayerHidden(APlayerController& Controller, bool bIsHidden)
{
	if (AVA_SwarmPlayerState* State = Controller.GetPlayerState<AVA_SwarmPlayerState>())
	{
		State->SetTabHidden(bIsHidden);
		UpdateHordeFlags(Controller);
	}
}

void AVA_SwarmGameMode::UpdateHordeFlags(const AController& Controller) const
{
	UVA_SwarmHordeSubsystem* Horde = GetWorld()->GetSubsystem<UVA_SwarmHordeSubsystem>();
	const AVA_SwarmPlayerState* State = Controller.GetPlayerState<AVA_SwarmPlayerState>();
	const int32 Player = Horde ? Horde->FindPlayer(&Controller) : INDEX_NONE;
	if (State && Player != INDEX_NONE)
	{
		const bool bAlive = !State->IsDead() && Controller.GetPawn();
		Horde->SetPlayerFlags(Player, bAlive, State->IsTabHidden(), State->IsSpawnProtected() || State->IsTabHidden());
	}
}

void AVA_SwarmGameMode::RefreshLiving() const
{
	if (AVA_SwarmGameState* SwarmState = GetGameState<AVA_SwarmGameState>())
	{
		SwarmState->RefreshLiving();
	}
}

AVA_SwarmLobbyGameMode::AVA_SwarmLobbyGameMode()
{
	DefaultPawnClass = nullptr;
	PlayerControllerClass = AVA_SwarmPlayerController::StaticClass();
	HUDClass = AVA_SwarmHUD::StaticClass();
}
