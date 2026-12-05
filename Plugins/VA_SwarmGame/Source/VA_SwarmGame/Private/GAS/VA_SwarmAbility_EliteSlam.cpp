// Copyright (c) 2026 Vanan Andreas.

#include "GAS/VA_SwarmAbility_EliteSlam.h"

#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "AbilitySystemComponent.h"
#include "Components/CapsuleComponent.h"
#include "Elites/VA_SwarmElite.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "GAS/VA_SwarmEffects.h"
#include "VA_SwarmGameLog.h"
#include "VA_SwarmGameSettings.h"
#include "VA_SwarmGameTags.h"
#include "VA_SwarmHordeSubsystem.h"
#include "VA_SwarmPlayerState.h"
#include "VA_SwarmTags.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(VA_SwarmAbility_EliteSlam)

UVA_SwarmAbility_EliteSlam::UVA_SwarmAbility_EliteSlam()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerOnly;
	SetAssetTags(FGameplayTagContainer(VA_SwarmGameTags::Ability_EliteSlam));
	ActivationOwnedTags.AddTag(VA_SwarmGameTags::Ability_EliteSlam);
	ActivationBlockedTags.AddTag(VA_SwarmTags::State_Dead);
}

void UVA_SwarmAbility_EliteSlam::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	const AVA_SwarmElite* Elite = Cast<AVA_SwarmElite>(ActorInfo->AvatarActor.Get());
	UVA_SwarmHordeSubsystem* Horde = Elite ? Elite->GetWorld()->GetSubsystem<UVA_SwarmHordeSubsystem>() : nullptr;
	const APawn* Target = Elite ? Elite->FindTarget() : nullptr;
	const int32 Player = Horde && Target ? Horde->FindPlayer(Target->GetController()) : INDEX_NONE;
	if (Player == INDEX_NONE || !Horde->TryTakeToken(Player))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	TokenPlayer = Player;
	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	const UVA_SwarmGameSettings& Settings = UVA_SwarmGameSettings::Get();
	SlamCenter = Elite->GetActorLocation() - FVector(0.0, 0.0, Elite->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	FGameplayCueParameters Cue;
	Cue.Location = SlamCenter;
	Cue.RawMagnitude = Settings.SlamRadius;
	Cue.NormalizedMagnitude = Settings.EliteTelegraphSeconds;
	ActorInfo->AbilitySystemComponent->ExecuteGameplayCue(VA_SwarmTags::Cue_Elite_Telegraph, Cue);

	UAbilityTask_WaitDelay* Wait = UAbilityTask_WaitDelay::WaitDelay(this, Settings.EliteTelegraphSeconds);
	Wait->OnFinish.AddDynamic(this, &UVA_SwarmAbility_EliteSlam::Slam);
	Wait->ReadyForActivation();
}

void UVA_SwarmAbility_EliteSlam::Slam()
{
	UAbilitySystemComponent* Source = GetAbilitySystemComponentFromActorInfo();
	const AGameStateBase* GameState = GetWorld()->GetGameState();
	if (Source && GameState)
	{
		const UVA_SwarmGameSettings& Settings = UVA_SwarmGameSettings::Get();
		int32 Hits = 0;
		for (const APlayerState* State : GameState->PlayerArray)
		{
			const AVA_SwarmPlayerState* Player = Cast<AVA_SwarmPlayerState>(State);
			const APawn* Pawn = Player ? Player->GetPawn() : nullptr;
			if (Pawn && !Player->IsDead() && FVector::DistSquared2D(Pawn->GetActorLocation(), SlamCenter) <= FMath::Square(Settings.SlamRadius))
			{
				VA_SwarmEffects::ApplyDamage(*Source, *Player->GetAbilitySystemComponent(), Settings.SlamDamage, Source->GetAvatarActor()->GetActorLocation());
				++Hits;
			}
		}
		UE_LOG(LogVA_SwarmGame, Verbose, TEXT("%s slammed %d players"), *GetNameSafe(GetAvatarActorFromActorInfo()), Hits);
	}
	EndAbility(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(), GetCurrentActivationInfo(), true, false);
}

void UVA_SwarmAbility_EliteSlam::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	if (TokenPlayer != INDEX_NONE)
	{
		if (UVA_SwarmHordeSubsystem* Horde = GetWorld() ? GetWorld()->GetSubsystem<UVA_SwarmHordeSubsystem>() : nullptr)
		{
			Horde->ReturnToken(TokenPlayer);
		}
		TokenPlayer = INDEX_NONE;
	}
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}
