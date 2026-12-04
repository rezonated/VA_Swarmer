// Copyright (c) 2026 Vanan Andreas.

#pragma once

#include "AbilitySystemInterface.h"
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "VA_SwarmHordeProxy.generated.h"

class UVA_SwarmHordeSet;

// The one ability system component for the whole horde. Fodder hits name this actor, so combo hit payloads apply their effects to it, and
// fodder attacks on players come from it. Always relevant, spawned by the game mode.
UCLASS(NotBlueprintable)
class VA_SWARMGAME_API AVA_SwarmHordeProxy
	: public AActor
	, public IAbilitySystemInterface
{
	GENERATED_BODY()

public:
	AVA_SwarmHordeProxy();

	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override { return AbilitySystem; }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UPROPERTY(VisibleAnywhere, Category = "Horde")
	TObjectPtr<UAbilitySystemComponent> AbilitySystem;

	UPROPERTY()
	TObjectPtr<UVA_SwarmHordeSet> HordeSet;
};
