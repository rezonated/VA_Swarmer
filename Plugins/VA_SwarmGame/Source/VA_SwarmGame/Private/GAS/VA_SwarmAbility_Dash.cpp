// Copyright (c) 2026 Vanan Andreas.

#include "GAS/VA_SwarmAbility_Dash.h"

#include "Abilities/Tasks/AbilityTask_ApplyRootMotionConstantForce.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GAS/VA_SwarmEffects.h"
#include "VA_SwarmGameSettings.h"
#include "VA_SwarmGameTags.h"
#include "VA_SwarmTags.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(VA_SwarmAbility_Dash)

UVA_SwarmAbility_Dash::UVA_SwarmAbility_Dash()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::LocalPredicted;
	SetAssetTags(FGameplayTagContainer(VA_SwarmGameTags::Ability_Dash));
	ActivationBlockedTags.AddTag(VA_SwarmTags::State_Dead);
	CooldownTags.AddTag(VA_SwarmGameTags::Cooldown_Dash);
}

const FGameplayTagContainer* UVA_SwarmAbility_Dash::GetCooldownTags() const
{
	return &CooldownTags;
}

void UVA_SwarmAbility_Dash::ApplyCooldown(
	const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo) const
{
	const FGameplayEffectSpecHandle Spec = MakeOutgoingGameplayEffectSpec(Handle, ActorInfo, ActivationInfo, UVA_SwarmEffect_GrantTags::StaticClass(), 1.f);
	if (Spec.IsValid())
	{
		Spec.Data->SetSetByCallerMagnitude(VA_SwarmGameTags::SetByCaller_Duration, UVA_SwarmGameSettings::Get().DashCooldown);
		Spec.Data->DynamicGrantedTags.AppendTags(CooldownTags);
		ApplyGameplayEffectSpecToOwner(Handle, ActorInfo, ActivationInfo, Spec);
	}
}

void UVA_SwarmAbility_Dash::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	const ACharacter* Character = Cast<ACharacter>(ActorInfo->AvatarActor.Get());
	if (!Character || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	const UVA_SwarmGameSettings& Settings = UVA_SwarmGameSettings::Get();
	const UCharacterMovementComponent* Movement = Character->GetCharacterMovement();
	FVector Direction = Movement->GetCurrentAcceleration().GetSafeNormal2D();
	if (Direction.IsNearlyZero())
	{
		Direction = Character->GetActorForwardVector().GetSafeNormal2D();
	}
	const float Seconds = FMath::Max(Settings.DashSeconds, 0.01f);
	UAbilityTask_ApplyRootMotionConstantForce* Task = UAbilityTask_ApplyRootMotionConstantForce::ApplyRootMotionConstantForce(this, NAME_None, Direction,
		Settings.DashDistance / Seconds, Seconds, /*bIsAdditive*/ false, /*StrengthOverTime*/ nullptr, ERootMotionFinishVelocityMode::ClampVelocity,
		FVector::ZeroVector, Movement->MaxWalkSpeed, /*bEnableGravity*/ true);
	Task->OnFinish.AddDynamic(this, &UVA_SwarmAbility_Dash::OnDashFinished);
	Task->ReadyForActivation();

	const FGameplayEffectSpecHandle Spec = MakeOutgoingGameplayEffectSpec(UVA_SwarmEffect_GrantTags::StaticClass());
	if (Spec.IsValid())
	{
		Spec.Data->SetSetByCallerMagnitude(VA_SwarmGameTags::SetByCaller_Duration, Settings.DashInvulnerableSeconds);
		Spec.Data->DynamicGrantedTags.AddTag(VA_SwarmTags::State_Invulnerable);
		ApplyGameplayEffectSpecToOwner(Handle, ActorInfo, ActivationInfo, Spec);
	}
}

void UVA_SwarmAbility_Dash::OnDashFinished()
{
	EndAbility(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(), GetCurrentActivationInfo(), true, false);
}
