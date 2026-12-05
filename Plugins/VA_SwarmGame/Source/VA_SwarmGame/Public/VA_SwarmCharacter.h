// Copyright (c) 2026 Vanan Andreas.

#pragma once

#include "AbilitySystemInterface.h"
#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "VA_SwarmBarSource.h"
#include "VA_SwarmCharacter.generated.h"

class UCameraComponent;
class USpringArmComponent;
class UStaticMeshComponent;
class UVA_ComboComponent;
class UVA_SwarmHitstopComponent;
class UVA_TracerComponent;
struct FVA_TraceHit;

// The player character. Its ability system lives on the player state. The combo component runs the combos, and the tracer sweeps the baton
// during the trace windows of the combo montages.
UCLASS()
class VA_SWARMGAME_API AVA_SwarmCharacter
	: public ACharacter
	, public IAbilitySystemInterface
	, public IVA_SwarmBarSource
{
	GENERATED_BODY()

public:
	AVA_SwarmCharacter(const FObjectInitializer& ObjectInitializer);

	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;

	virtual FVector GetBarAnchor() const override;
	virtual uint8 GetBarHealth() const override;
	virtual uint8 GetBarStyle() const override;

	// Health left and the maximum, for the local player only
	virtual bool GetBarNumbers(uint32& OutCurrent, uint32& OutMax) const override;

	// Host. Ragdolls the body on every machine and removes it after PlayerBodySeconds.
	void Die();

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void PossessedBy(AController* NewController) override;
	virtual void OnRep_PlayerState() override;

	UFUNCTION(NetMulticast, Reliable)
	void MulticastDie();

	UPROPERTY(VisibleAnywhere, Category = "Camera")
	TObjectPtr<USpringArmComponent> CameraBoom;

	UPROPERTY(VisibleAnywhere, Category = "Camera")
	TObjectPtr<UCameraComponent> Camera;

	UPROPERTY(VisibleAnywhere, Category = "Combat")
	TObjectPtr<UVA_ComboComponent> Combo;

	UPROPERTY(VisibleAnywhere, Category = "Combat")
	TObjectPtr<UVA_TracerComponent> Tracer;

	// The baton, on the right hand. Trace shapes name it by the component tag Weapon.
	UPROPERTY(VisibleAnywhere, Category = "Combat")
	TObjectPtr<UStaticMeshComponent> Weapon;

	UPROPERTY(VisibleAnywhere, Category = "Combat")
	TObjectPtr<UVA_SwarmHitstopComponent> Hitstop;

private:
	void InitAbilityActorInfo();
	void OnAnyTraceHit(UVA_TracerComponent& HitTracer, const FVA_TraceHit& Hit);
	void SetBarRegistered(bool bRegistered);

	FDelegateHandle TraceHitHandle;
	bool bBarRegistered = false;
};
