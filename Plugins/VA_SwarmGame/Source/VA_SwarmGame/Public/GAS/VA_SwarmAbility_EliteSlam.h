// Copyright (c) 2026 Vanan Andreas.

#pragma once

#include "Abilities/GameplayAbility.h"
#include "CoreMinimal.h"
#include "VA_SwarmAbility_EliteSlam.generated.h"

// Host. The elite takes an attack token for its target, shows the telegraph cue for EliteTelegraphSeconds, then damages every living player
// within SlamRadius of where it stood, and returns the token.
UCLASS()
class VA_SWARMGAME_API UVA_SwarmAbility_EliteSlam : public UGameplayAbility
{
	GENERATED_BODY()

public:
	UVA_SwarmAbility_EliteSlam();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

private:
	UFUNCTION()
	void Slam();

	FVector SlamCenter = FVector::ZeroVector;
	int32 TokenPlayer = INDEX_NONE;
};
