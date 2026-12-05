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

// The replicated match state. Iris sends it with FVA_SwarmMatchNetStateNetSerializer (Net/VA_SwarmNetSerializers.h).
USTRUCT()
struct FVA_SwarmMatchNetState
{
	GENERATED_BODY()

	UPROPERTY()
	EVA_SwarmMatchPhase Phase = EVA_SwarmMatchPhase::Playing;

	UPROPERTY()
	uint8 LivingPlayers = 0;
};

// The match phase and the number of living players
UCLASS()
class VA_SWARMGAME_API AVA_SwarmGameState : public AGameStateBase
{
	GENERATED_BODY()

public:
	EVA_SwarmMatchPhase GetPhase() const { return NetState.Phase; }
	int32 GetLivingPlayers() const { return NetState.LivingPlayers; }

	// Host. Counts the living players. The match ends when it has players and none is alive.
	void RefreshLiving();

	// On every machine when the phase changes
	FSimpleMulticastDelegate OnPhaseChanged;

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	UFUNCTION()
	void OnRep_NetState(const FVA_SwarmMatchNetState& Previous);

	UPROPERTY(ReplicatedUsing = OnRep_NetState)
	FVA_SwarmMatchNetState NetState;
};
