// Copyright (c) 2026 Vanan Andreas.

#pragma once

#include "AbilitySystemInterface.h"
#include "CoreMinimal.h"
#include "GameFramework/PlayerState.h"
#include "VA_SwarmPlayerState.generated.h"

class UVA_SwarmHealthSet;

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

	bool IsDead() const { return bDead; }
	bool IsTabHidden() const { return bTabHidden; }

	// Host only: true during spawn protection
	bool IsSpawnProtected() const { return bSpawnProtected; }

	// Server world time of the respawn
	float GetRespawnTime() const { return RespawnTime; }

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
	bool bDead = false;

	UPROPERTY(Replicated)
	bool bTabHidden = false;

	UPROPERTY(Replicated)
	float RespawnTime = 0.f;

private:
	void OnOutOfHealth(AActor* Victim, AActor* DamageInstigator);

	bool bSpawnProtected = false;
};
