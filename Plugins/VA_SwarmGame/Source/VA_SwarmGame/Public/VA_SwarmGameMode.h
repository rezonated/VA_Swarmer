// Copyright (c) 2026 Vanan Andreas.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "VA_SwarmGameMode.generated.h"

class AVA_SwarmHordeProxy;

// The arena match. Spawns players next to a living teammate, with spawn protection for late joins and respawns, respawns the dead after a
// delay, counts a disconnect as a death, limits the match to MaxPlayers, and spawns the horde proxy.
UCLASS()
class VA_SWARMGAME_API AVA_SwarmGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AVA_SwarmGameMode();

	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
	virtual void PreLogin(const FString& Options, const FString& Address, const FUniqueNetIdRepl& UniqueId, FString& ErrorMessage) override;
	virtual void PostLogin(APlayerController* NewPlayer) override;
	virtual void Logout(AController* Exiting) override;
	virtual void RestartPlayer(AController* NewPlayer) override;
	virtual UClass* GetDefaultPawnClassForController_Implementation(AController* InController) override;

	// The player's health reached 0
	void OnPlayerDied(AController& Controller);

	// Reloads the arena on the host and every client
	void RestartMatch();

	// A browser player's tab was hidden or shown. A hidden player is protected and loses its tokens and slots.
	void SetPlayerHidden(APlayerController& Controller, bool bIsHidden);

private:
	void Respawn(TWeakObjectPtr<AController> Controller);
	void EndSpawnProtection(TWeakObjectPtr<AController> Controller);
	void UpdateHordeFlags(const AController& Controller) const;
	void RefreshLiving() const;
	const APawn* FindLivingTeammate(const AController* Except) const;

	UPROPERTY(Transient)
	TObjectPtr<AVA_SwarmHordeProxy> HordeProxy;
};

// The lobby map: no pawn, the HUD with the last failure message
UCLASS()
class VA_SWARMGAME_API AVA_SwarmLobbyGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AVA_SwarmLobbyGameMode();
};
