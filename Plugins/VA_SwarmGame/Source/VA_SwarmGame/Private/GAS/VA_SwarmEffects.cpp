// Copyright (c) 2026 Vanan Andreas.

#include "GAS/VA_SwarmEffects.h"

#include "AbilitySystemComponent.h"
#include "GAS/VA_SwarmAttributeSets.h"
#include "VA_SwarmGameTags.h"
#include "VA_SwarmTags.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(VA_SwarmEffects)

namespace VA_SwarmEffectsPrivate
{
	FGameplayModifierInfo MakeSetByCallerModifier(const FGameplayAttribute& Attribute, const FGameplayTag& Tag)
	{
		FSetByCallerFloat Magnitude;
		Magnitude.DataTag = Tag;
		FGameplayModifierInfo Modifier;
		Modifier.Attribute = Attribute;
		Modifier.ModifierOp = EGameplayModOp::Additive;
		Modifier.ModifierMagnitude = FGameplayEffectModifierMagnitude(Magnitude);
		return Modifier;
	}
} // namespace VA_SwarmEffectsPrivate

UVA_SwarmEffect_Damage::UVA_SwarmEffect_Damage()
{
	DurationPolicy = EGameplayEffectDurationType::Instant;

	// A target has one of the two sets, and GAS skips the modifier for the set it lacks
	Modifiers.Add(VA_SwarmEffectsPrivate::MakeSetByCallerModifier(UVA_SwarmHealthSet::GetIncomingDamageAttribute(), VA_SwarmGameTags::SetByCaller_Damage));
	Modifiers.Add(VA_SwarmEffectsPrivate::MakeSetByCallerModifier(UVA_SwarmHordeSet::GetIncomingDamageAttribute(), VA_SwarmGameTags::SetByCaller_Damage));
}

UVA_SwarmEffect_Heal::UVA_SwarmEffect_Heal()
{
	DurationPolicy = EGameplayEffectDurationType::Instant;
	Modifiers.Add(VA_SwarmEffectsPrivate::MakeSetByCallerModifier(UVA_SwarmHealthSet::GetIncomingHealAttribute(), VA_SwarmTags::SetByCaller_Heal));
}

UVA_SwarmEffect_GrantTags::UVA_SwarmEffect_GrantTags()
{
	DurationPolicy = EGameplayEffectDurationType::HasDuration;
	FSetByCallerFloat Duration;
	Duration.DataTag = VA_SwarmGameTags::SetByCaller_Duration;
	DurationMagnitude = FGameplayEffectModifierMagnitude(Duration);
}

FActiveGameplayEffectHandle VA_SwarmEffects::GrantTag(UAbilitySystemComponent& Source, UAbilitySystemComponent& Target, FGameplayTag Tag, float Seconds)
{
	const FGameplayEffectSpecHandle Spec = Source.MakeOutgoingSpec(UVA_SwarmEffect_GrantTags::StaticClass(), 1.f, Source.MakeEffectContext());
	if (!Spec.IsValid())
	{
		return FActiveGameplayEffectHandle();
	}
	Spec.Data->SetSetByCallerMagnitude(VA_SwarmGameTags::SetByCaller_Duration, Seconds);
	Spec.Data->DynamicGrantedTags.AddTag(Tag);
	return Source.ApplyGameplayEffectSpecToTarget(*Spec.Data, &Target);
}

void VA_SwarmEffects::ApplyDamage(UAbilitySystemComponent& Source, UAbilitySystemComponent& Target, float Damage, const FVector& Origin)
{
	FGameplayEffectContextHandle Context = Source.MakeEffectContext();
	Context.AddOrigin(Origin);
	const FGameplayEffectSpecHandle Spec = Source.MakeOutgoingSpec(UVA_SwarmEffect_Damage::StaticClass(), 1.f, Context);
	if (Spec.IsValid())
	{
		Spec.Data->SetSetByCallerMagnitude(VA_SwarmGameTags::SetByCaller_Damage, Damage);
		Source.ApplyGameplayEffectSpecToTarget(*Spec.Data, &Target);
	}
}
