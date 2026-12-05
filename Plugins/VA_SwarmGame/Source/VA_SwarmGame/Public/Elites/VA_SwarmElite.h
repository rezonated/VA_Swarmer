// Copyright (c) 2026 Vanan Andreas.

#pragma once

#include "AbilitySystemInterface.h"
#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "GameplayCueInterface.h"
#include "VA_SwarmBarSource.h"
#include "VA_SwarmElite.generated.h"

class UStaticMeshComponent;
class UVA_SwarmHealthSet;
struct FOnAttributeChangeData;

// A pooled elite: a large character with its own ability system and health. While active, the host walks it along the flow field toward the
// nearest player and starts its slam in reach. The horde counts it as a large neighbor and a rewind target. It handles its own telegraph and
// death cues: the telegraph shows a ground decal, and the death ragdolls the mesh with the hit impulse on every machine.
UCLASS()
class VA_SWARMGAME_API AVA_SwarmElite
	: public ACharacter
	, public IAbilitySystemInterface
	, public IGameplayCueInterface
	, public IVA_SwarmBarSource
{
	GENERATED_BODY()

public:
	AVA_SwarmElite(const FObjectInitializer& ObjectInitializer);

	// The Elite object channel in DefaultEngine.ini. Tracer physics queries look for pawns, so elites are found only through the target
	// provider.
	static constexpr ECollisionChannel CollisionChannel = ECC_GameTraceChannel1;

	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override { return AbilitySystem; }

	using IGameplayCueInterface::HandleGameplayCue;
	virtual void HandleGameplayCue(
		AActor* Self, FGameplayTag GameplayCueTag, EGameplayCueEvent::Type EventType, const FGameplayCueParameters& Parameters) override;

	virtual FVector GetBarAnchor() const override;
	virtual uint8 GetBarHealth() const override;
	virtual uint8 GetBarStyle() const override;
	virtual bool GetBarHitTime(float& OutTime) const override;

	// Host. Wakes the elite at Location, on the floor, with full health.
	void Activate(const FVector& FloorLocation);

	bool IsActive() const { return bActive; }
	bool IsDying() const { return bDying; }

	// The attacker's machine, at its hit: flashes at once instead of when the health change arrives
	void FlashLocalHit();

	// The nearest living, visible player pawn
	const APawn* FindTarget() const;

	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UFUNCTION()
	void OnRep_Active();

	UPROPERTY(VisibleAnywhere, Category = "Abilities")
	TObjectPtr<UAbilitySystemComponent> AbilitySystem;

	UPROPERTY()
	TObjectPtr<UVA_SwarmHealthSet> HealthSet;

	UPROPERTY(ReplicatedUsing = OnRep_Active)
	bool bActive = false;

private:
	void ApplyActive();
	void Deactivate();
	void SetRegistered(bool bRegister);
	void OnOutOfHealth(AActor* Victim, AActor* DamageInstigator);
	void Ragdoll(const FVector& Impulse);
	void ShowTelegraph(const FGameplayCueParameters& Parameters) const;
	void OnHealthChanged(const FOnAttributeChangeData& Change);
	void Flash();
	void EndFlash();

	// Null unless dynamic shadows are off
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> BlobShadow;

	FTransform MeshRelativeTransform;
	FTimerHandle ReturnTimer;
	FTimerHandle FlashTimer;
	double LocalFlashTime = -1.0e9;

	// World time of the last health loss or local hit. The bar shows for a while after it.
	float BarHitTime = -1.0e9f;
	float NextSlamTime = 0.f;
	bool bDying = false;
	bool bRegistered = false;
};
