// Copyright (c) 2026 Vanan Andreas.

#include "GAS/VA_SwarmHordeProxy.h"

#include "AbilitySystemComponent.h"
#include "Engine/World.h"
#include "GAS/VA_SwarmAttributeSets.h"
#include "GAS/VA_SwarmDamageHandler.h"
#include "VA_SwarmHordeSubsystem.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(VA_SwarmHordeProxy)

AVA_SwarmHordeProxy::AVA_SwarmHordeProxy()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	bAlwaysRelevant = true;
	SetNetUpdateFrequency(1.f);

	AbilitySystem = CreateDefaultSubobject<UAbilitySystemComponent>(TEXT("AbilitySystem"));
	AbilitySystem->SetIsReplicated(true);
	AbilitySystem->SetReplicationMode(EGameplayEffectReplicationMode::Minimal);
	HordeSet = CreateDefaultSubobject<UVA_SwarmHordeSet>(TEXT("HordeSet"));
}

void AVA_SwarmHordeProxy::BeginPlay()
{
	Super::BeginPlay();
	AbilitySystem->InitAbilityActorInfo(this, this);
	if (UVA_SwarmHordeSubsystem* Horde = GetWorld()->GetSubsystem<UVA_SwarmHordeSubsystem>())
	{
		Horde->SetFodderHitActor(this);
	}
	if (HasAuthority())
	{
		if (UVA_SwarmDamageHandler* Handler = UVA_SwarmDamageHandler::Get(this))
		{
			Handler->SetHordeProxy(this);
		}
	}
}

void AVA_SwarmHordeProxy::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	UVA_SwarmHordeSubsystem* Horde = GetWorld()->GetSubsystem<UVA_SwarmHordeSubsystem>();
	if (Horde && Horde->GetFodderHitActor() == this)
	{
		Horde->SetFodderHitActor(nullptr);
	}
	Super::EndPlay(EndPlayReason);
}
