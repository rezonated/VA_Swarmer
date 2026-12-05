// Copyright (c) 2026 Vanan Andreas.

#pragma once

#include "AbilitySystemInterface.h"
#include "CoreMinimal.h"
#include "GameFramework/PlayerState.h"
#include "VA_SwarmPlayerState.generated.h"

class UVA_SwarmHealthSet;

// The replicated part of a player's state. Iris sends it with FVA_SwarmPlayerNetStateNetSerializer (Net/VA_SwarmNetSerializers.h).
USTRUCT()
struct FVA_SwarmPlayerNetState
{
	GENERATED_BODY()

	// Server world time of the respawn, sent only while dead
	UPROPERTY()
	float RespawnTime = 0.f;

	UPROPERTY()
	bool bDead = false;

	UPROPERTY()
	bool bTabHidden = false;
};

// Holds the player's ability system and health, so both survive respawns, and the dead flag and respawn time
UCLASS()
class VA_SWARMGAME_API AVA_SwarmPlayerState
	: public APlayerState
	, public IAbilitySystemInterface
{
	GENERATED_BODY()

public:
	AVA_SwarmPlayerState();

	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override { return AbilitySystem; }
	UVA_SwarmHealthSet* GetHealthSet() const { return HealthSet; }

	bool IsDead() const { return NetState.bDead; }
	bool IsTabHidden() const { return NetState.bTabHidden; }

	// Host only: true during spawn protection
	bool IsSpawnProtected() const { return bSpawnProtected; }

	// Server world time of the respawn
	float GetRespawnTime() const { return NetState.RespawnTime; }

	// Host
	void SetDead(bool bInDead, float InRespawnTime);
	void SetTabHidden(bool bIsHidden);
	void SetSpawnProtected(bool bProtected) { bSpawnProtected = bProtected; }
	void ResetHealth();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, Category = "Abilities")
	TObjectPtr<UAbilitySystemComponent> AbilitySystem;

	UPROPERTY()
	TObjectPtr<UVA_SwarmHealthSet> HealthSet;

	UPROPERTY(Replicated)
	FVA_SwarmPlayerNetState NetState;

private:
	void OnOutOfHealth(AActor* Victim, AActor* DamageInstigator);

	bool bSpawnProtected = false;
};
