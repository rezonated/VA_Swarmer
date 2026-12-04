// Copyright (c) 2026 Vanan Andreas.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameStateBase.h"
#include "VA_SwarmGameState.generated.h"

UENUM()
enum class EVA_SwarmMatchPhase : uint8
{
	Playing,
	GameOver
};

// The match phase and the number of living players
UCLASS()
class VA_SWARMGAME_API AVA_SwarmGameState : public AGameStateBase
{
	GENERATED_BODY()

public:
	EVA_SwarmMatchPhase GetPhase() const { return Phase; }
	int32 GetLivingPlayers() const { return LivingPlayers; }

	// Host. Counts the living players. The match ends when it has players and none is alive.
	void RefreshLiving();

	// On every machine when the phase changes
	FSimpleMulticastDelegate OnPhaseChanged;

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	UFUNCTION()
	void OnRep_Phase();

	UPROPERTY(ReplicatedUsing = OnRep_Phase)
	EVA_SwarmMatchPhase Phase = EVA_SwarmMatchPhase::Playing;

	UPROPERTY(Replicated)
	int32 LivingPlayers = 0;
};
