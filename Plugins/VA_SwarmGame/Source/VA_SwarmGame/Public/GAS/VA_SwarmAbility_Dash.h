// Copyright (c) 2026 Vanan Andreas.

#pragma once

#include "Abilities/GameplayAbility.h"
#include "CoreMinimal.h"
#include "VA_SwarmAbility_Dash.generated.h"

// Predicted dash: a constant-force root motion source along the movement input, or forward without input, and a short invulnerability
// effect. The character movement component predicts and corrects the root motion.
UCLASS()
class VA_SWARMGAME_API UVA_SwarmAbility_Dash : public UGameplayAbility
{
	GENERATED_BODY()

public:
	UVA_SwarmAbility_Dash();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual const FGameplayTagContainer* GetCooldownTags() const override;
	virtual void ApplyCooldown(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo) const override;

private:
	UFUNCTION()
	void OnDashFinished();

	FGameplayTagContainer CooldownTags;
};
