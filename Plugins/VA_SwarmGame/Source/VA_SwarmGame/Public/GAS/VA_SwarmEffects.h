// Copyright (c) 2026 Vanan Andreas.

#pragma once

#include "CoreMinimal.h"
#include "GameplayEffect.h"
#include "VA_SwarmEffects.generated.h"

// Instant damage of SetByCaller.Damage, to a player or an elite (UVA_SwarmHealthSet) or to a fodder (UVA_SwarmHordeSet). Combo hit payloads,
// fodder attacks and the elite slam all use it.
UCLASS()
class VA_SWARMGAME_API UVA_SwarmEffect_Damage : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UVA_SwarmEffect_Damage();
};

// Damage from a heavy attack: heavy damage numbers, and a fodder it kills is launched
UCLASS()
class VA_SWARMGAME_API UVA_SwarmEffect_HeavyDamage : public UVA_SwarmEffect_Damage
{
	GENERATED_BODY()
};

// Instant heal of SetByCaller.Heal
UCLASS()
class VA_SWARMGAME_API UVA_SwarmEffect_Heal : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UVA_SwarmEffect_Heal();
};

// Grants the spec's dynamic tags for SetByCaller.Duration seconds: invulnerability, spawn protection and death
UCLASS()
class VA_SWARMGAME_API UVA_SwarmEffect_GrantTags : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UVA_SwarmEffect_GrantTags();
};

namespace VA_SwarmEffects
{
	// Applies UVA_SwarmEffect_GrantTags with Tag for Seconds from Source to Target
	VA_SWARMGAME_API FActiveGameplayEffectHandle GrantTag(UAbilitySystemComponent& Source, UAbilitySystemComponent& Target, FGameplayTag Tag, float Seconds);

	// Applies UVA_SwarmEffect_Damage from Source to Target. Origin is where the hit came from, for the target's hit react.
	VA_SWARMGAME_API void ApplyDamage(UAbilitySystemComponent& Source, UAbilitySystemComponent& Target, float Damage, const FVector& Origin);
} // namespace VA_SwarmEffects
