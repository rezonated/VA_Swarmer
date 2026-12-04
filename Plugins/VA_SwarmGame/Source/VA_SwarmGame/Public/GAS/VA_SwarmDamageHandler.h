// Copyright (c) 2026 Vanan Andreas.

#pragma once

#include "CoreMinimal.h"
#include "GameplayEffectTypes.h"
#include "GAS/VA_SwarmHealMath.h"
#include "Subsystems/WorldSubsystem.h"
#include "VA_SwarmHordeTypes.h"
#include "VA_SwarmPresentationSubsystem.h"
#include "VA_SwarmDamageHandler.generated.h"

class AController;
class APlayerController;
class AVA_SwarmHordeProxy;
class UAbilitySystemComponent;

// Host. Fodder damage through the horde, kill credit, kill heals and damage numbers. Heals are summed per killer and damage numbers are
// batched per player, and both go out once per frame after the actors and tickable objects have ticked. Fodder attack events become
// damage effects from the horde proxy.
UCLASS()
class VA_SWARMGAME_API UVA_SwarmDamageHandler : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	static UVA_SwarmDamageHandler* Get(const UObject* WorldContext);

	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;

	void SetHordeProxy(AVA_SwarmHordeProxy* Proxy);

	// From UVA_SwarmHordeSet: one hit on the fodder with network id NetId
	void OnFodderDamaged(uint32 NetId, const FHitResult& Hit, const FGameplayEffectContextHandle& Context, float Damage, bool bHeavy);

	// From UVA_SwarmHealthSet: a player or an elite took Damage
	void OnActorDamaged(const UAbilitySystemComponent& Victim, const FGameplayEffectContextHandle& Context, float Damage, bool bHeavy);

	// Heals Killer by Percent of its max health at the end of the frame
	void AddKillHeal(AController* Killer, float Percent);

	// The controller of the player whose ability system made the effect, or null
	static AController* GetInstigatorController(const FGameplayEffectContextHandle& Context);

private:
	struct FPendingNumbers
	{
		TWeakObjectPtr<APlayerController> Controller;
		TArray<FVA_SwarmDamageNumber> Numbers;
	};

	void AddNumber(AController* Controller, const FVector& Position, float Amount, EVA_SwarmDamageNumberFlags Flags);
	void OnFodderAttacks(TConstArrayView<FVA_SwarmAttackEvent> Events);
	void OnPostActorTick(UWorld* InWorld, ELevelTick TickType, float DeltaSeconds);

	TWeakObjectPtr<AVA_SwarmHordeProxy> HordeProxy;
	TArray<FPendingNumbers> PendingNumbers;
	FVA_SwarmHealLedger Heals;
	FDelegateHandle PostActorTickHandle;
	FDelegateHandle AttacksHandle;
	bool bHost = false;
};
