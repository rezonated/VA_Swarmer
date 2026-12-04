// Copyright (c) 2026 Vanan Andreas.

#pragma once

#include "AbilitySystemComponent.h"
#include "AttributeSet.h"
#include "CoreMinimal.h"
#include "VA_SwarmAttributeSets.generated.h"

DECLARE_MULTICAST_DELEGATE_TwoParams(FVA_SwarmOnOutOfHealth, AActor* /*Victim*/, AActor* /*Instigator*/);

// Players and elites. Damage and heals come in through the meta attributes. Dead, invulnerable and spawn protected targets take no damage, and
// dead ones no heals.
UCLASS()
class VA_SWARMGAME_API UVA_SwarmHealthSet : public UAttributeSet
{
	GENERATED_BODY()

public:
	ATTRIBUTE_ACCESSORS_BASIC(UVA_SwarmHealthSet, Health);
	ATTRIBUTE_ACCESSORS_BASIC(UVA_SwarmHealthSet, MaxHealth);
	ATTRIBUTE_ACCESSORS_BASIC(UVA_SwarmHealthSet, IncomingDamage);
	ATTRIBUTE_ACCESSORS_BASIC(UVA_SwarmHealthSet, IncomingHeal);

	// Host. The victim reached 0 health.
	FVA_SwarmOnOutOfHealth OnOutOfHealth;

	// 0 to 255 of max health, for bars
	uint8 GetHealthByte() const;

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue) override;
	virtual bool PreGameplayEffectExecute(FGameplayEffectModCallbackData& Data) override;
	virtual void PostGameplayEffectExecute(const FGameplayEffectModCallbackData& Data) override;

protected:
	UFUNCTION()
	void OnRep_Health(const FGameplayAttributeData& OldValue);

	UFUNCTION()
	void OnRep_MaxHealth(const FGameplayAttributeData& OldValue);

	UPROPERTY(ReplicatedUsing = OnRep_Health)
	FGameplayAttributeData Health = 1000.f;

	UPROPERTY(ReplicatedUsing = OnRep_MaxHealth)
	FGameplayAttributeData MaxHealth = 1000.f;

	UPROPERTY()
	FGameplayAttributeData IncomingDamage;

	UPROPERTY()
	FGameplayAttributeData IncomingHeal;
};

// The horde proxy's set. Each fodder hit lands here with the fodder's network id in the effect context's hit result.
UCLASS()
class VA_SWARMGAME_API UVA_SwarmHordeSet : public UAttributeSet
{
	GENERATED_BODY()

public:
	ATTRIBUTE_ACCESSORS_BASIC(UVA_SwarmHordeSet, IncomingDamage);

	virtual void PostGameplayEffectExecute(const FGameplayEffectModCallbackData& Data) override;

protected:
	UPROPERTY()
	FGameplayAttributeData IncomingDamage;
};
