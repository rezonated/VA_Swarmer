// Copyright (c) 2026 Vanan Andreas.

#include "VA_SwarmPlayerState.h"

#include "AbilitySystemComponent.h"
#include "Engine/World.h"
#include "GAS/VA_SwarmAbility_Dash.h"
#include "GAS/VA_SwarmAttributeSets.h"
#include "Net/UnrealNetwork.h"
#include "VA_SwarmGameMode.h"
#include "VA_SwarmGameSettings.h"
#include "VA_SwarmTags.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(VA_SwarmPlayerState)

AVA_SwarmPlayerState::AVA_SwarmPlayerState()
{
	AbilitySystem = CreateDefaultSubobject<UAbilitySystemComponent>(TEXT("AbilitySystem"));
	AbilitySystem->SetIsReplicated(true);
	AbilitySystem->SetReplicationMode(EGameplayEffectReplicationMode::Mixed);
	HealthSet = CreateDefaultSubobject<UVA_SwarmHealthSet>(TEXT("HealthSet"));

	// The ability system replicates through this actor
	SetNetUpdateFrequency(100.f);
}

void AVA_SwarmPlayerState::BeginPlay()
{
	Super::BeginPlay();
	if (!HasAuthority())
	{
		return;
	}
	ResetHealth();
	HealthSet->OnOutOfHealth.AddUObject(this, &AVA_SwarmPlayerState::OnOutOfHealth);
	AbilitySystem->GiveAbility(FGameplayAbilitySpec(UVA_SwarmAbility_Dash::StaticClass(), 1));
}

void AVA_SwarmPlayerState::ResetHealth()
{
	const float Health = UVA_SwarmGameSettings::Get().PlayerHealth;
	AbilitySystem->SetNumericAttributeBase(UVA_SwarmHealthSet::GetMaxHealthAttribute(), Health);
	AbilitySystem->SetNumericAttributeBase(UVA_SwarmHealthSet::GetHealthAttribute(), Health);
}

void AVA_SwarmPlayerState::SetDead(bool bInDead, float InRespawnTime)
{
	bDead = bInDead;
	RespawnTime = InRespawnTime;
	AbilitySystem->SetLooseGameplayTagCount(VA_SwarmTags::State_Dead, bInDead ? 1 : 0, EGameplayTagReplicationState::TagOnly);
}

void AVA_SwarmPlayerState::SetTabHidden(bool bIsHidden)
{
	if (bTabHidden == bIsHidden)
	{
		return;
	}
	bTabHidden = bIsHidden;
	if (bIsHidden)
	{
		AbilitySystem->AddLooseGameplayTag(VA_SwarmTags::State_Protected, 1, EGameplayTagReplicationState::TagOnly);
	}
	else
	{
		AbilitySystem->RemoveLooseGameplayTag(VA_SwarmTags::State_Protected, 1, EGameplayTagReplicationState::TagOnly);
	}
}

void AVA_SwarmPlayerState::OnOutOfHealth(AActor* Victim, AActor* DamageInstigator)
{
	AController* Controller = GetOwningController();
	if (AVA_SwarmGameMode* GameMode = GetWorld()->GetAuthGameMode<AVA_SwarmGameMode>(); GameMode && Controller)
	{
		GameMode->OnPlayerDied(*Controller);
	}
}

void AVA_SwarmPlayerState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AVA_SwarmPlayerState, bDead);
	DOREPLIFETIME(AVA_SwarmPlayerState, bTabHidden);
	DOREPLIFETIME(AVA_SwarmPlayerState, RespawnTime);
}
