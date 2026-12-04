// Copyright (c) 2026 Vanan Andreas.

#include "GAS/VA_SwarmAttributeSets.h"

#include "GameFramework/PlayerState.h"
#include "GameplayEffectExtension.h"
#include "GAS/VA_SwarmDamageHandler.h"
#include "GAS/VA_SwarmEffects.h"
#include "GAS/VA_SwarmHealMath.h"
#include "Net/UnrealNetwork.h"
#include "VA_SwarmTags.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(VA_SwarmAttributeSets)

namespace VA_SwarmAttributeSetsPrivate
{
	bool IsHeavy(const FGameplayEffectSpec& Spec)
	{
		return Spec.Def && Spec.Def->IsA<UVA_SwarmEffect_HeavyDamage>();
	}
} // namespace VA_SwarmAttributeSetsPrivate

uint8 UVA_SwarmHealthSet::GetHealthByte() const
{
	const float Max = GetMaxHealth();
	return Max <= 0.f ? 0 : static_cast<uint8>(FMath::Clamp(FMath::CeilToInt32(GetHealth() / Max * 255.f), 0, 255));
}

void UVA_SwarmHealthSet::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION_NOTIFY(UVA_SwarmHealthSet, Health, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UVA_SwarmHealthSet, MaxHealth, COND_None, REPNOTIFY_Always);
}

void UVA_SwarmHealthSet::PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue)
{
	Super::PreAttributeChange(Attribute, NewValue);
	if (Attribute == GetHealthAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.f, GetMaxHealth());
	}
	else if (Attribute == GetMaxHealthAttribute())
	{
		NewValue = FMath::Max(NewValue, 1.f);
	}
}

bool UVA_SwarmHealthSet::PreGameplayEffectExecute(FGameplayEffectModCallbackData& Data)
{
	if (Data.EvaluatedData.Attribute == GetIncomingDamageAttribute())
	{
		// The design's target tag requirement on damage effects, checked here because the effects are native classes
		FGameplayTagContainer Ignore;
		Ignore.AddTag(VA_SwarmTags::State_Dead);
		Ignore.AddTag(VA_SwarmTags::State_Invulnerable);
		Ignore.AddTag(VA_SwarmTags::State_Protected);
		// Players do not damage players
		const bool bPlayerOnPlayer = Cast<APlayerState>(Data.EffectSpec.GetContext().GetInstigator()) && Cast<APlayerState>(Data.Target.GetOwnerActor());
		return !bPlayerOnPlayer && !Data.Target.HasAnyMatchingGameplayTags(Ignore);
	}
	if (Data.EvaluatedData.Attribute == GetIncomingHealAttribute())
	{
		return !Data.Target.HasMatchingGameplayTag(VA_SwarmTags::State_Dead);
	}
	return true;
}

void UVA_SwarmHealthSet::PostGameplayEffectExecute(const FGameplayEffectModCallbackData& Data)
{
	Super::PostGameplayEffectExecute(Data);
	if (Data.EvaluatedData.Attribute == GetIncomingDamageAttribute())
	{
		const float Damage = GetIncomingDamage();
		SetIncomingDamage(0.f);
		const float Before = GetHealth();
		if (Damage <= 0.f || Before <= 0.f)
		{
			return;
		}
		SetHealth(VA_SwarmHealMath::ApplyDamage(Before, GetMaxHealth(), Damage));

		const FGameplayEffectContextHandle& Context = Data.EffectSpec.GetContext();
		if (UVA_SwarmDamageHandler* Handler = UVA_SwarmDamageHandler::Get(GetWorld()))
		{
			Handler->OnActorDamaged(Data.Target, Context, Damage, VA_SwarmAttributeSetsPrivate::IsHeavy(Data.EffectSpec));
		}
		if (GetHealth() <= 0.f)
		{
			OnOutOfHealth.Broadcast(Data.Target.GetAvatarActor(), Context.GetInstigator());
		}
	}
	else if (Data.EvaluatedData.Attribute == GetIncomingHealAttribute())
	{
		const float Heal = GetIncomingHeal();
		SetIncomingHeal(0.f);
		SetHealth(VA_SwarmHealMath::ApplyHeal(GetHealth(), GetMaxHealth(), Heal, Data.Target.HasMatchingGameplayTag(VA_SwarmTags::State_Dead)));
	}
}

void UVA_SwarmHealthSet::OnRep_Health(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UVA_SwarmHealthSet, Health, OldValue);
}

void UVA_SwarmHealthSet::OnRep_MaxHealth(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UVA_SwarmHealthSet, MaxHealth, OldValue);
}

void UVA_SwarmHordeSet::PostGameplayEffectExecute(const FGameplayEffectModCallbackData& Data)
{
	Super::PostGameplayEffectExecute(Data);
	if (Data.EvaluatedData.Attribute != GetIncomingDamageAttribute())
	{
		return;
	}
	const float Damage = GetIncomingDamage();
	SetIncomingDamage(0.f);
	const FGameplayEffectContextHandle& Context = Data.EffectSpec.GetContext();
	const FHitResult* Hit = Context.GetHitResult();
	if (!Hit || Damage <= 0.f)
	{
		return;
	}
	if (UVA_SwarmDamageHandler* Handler = UVA_SwarmDamageHandler::Get(GetWorld()))
	{
		Handler->OnFodderDamaged(static_cast<uint32>(Hit->Item), *Hit, Context, Damage, VA_SwarmAttributeSetsPrivate::IsHeavy(Data.EffectSpec));
	}
}
