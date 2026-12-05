// Copyright (c) 2026 Vanan Andreas.

#pragma once

#include "AbilitySystemInterface.h"
#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "VA_SwarmBarSource.h"
#include "VA_SwarmCharacter.generated.h"

class UAnimMontage;
class UCameraComponent;
class UNiagaraComponent;
class USpringArmComponent;
class UStaticMeshComponent;
class UVA_ComboComponent;
class UVA_SwarmHitstopComponent;
class UVA_TracerComponent;
struct FVA_TraceHit;

// The player character. Its ability system lives on the player state. The combo component runs the combos, and the tracer sweeps the sword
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

	virtual void Tick(float DeltaSeconds) override;

	// Dash montage for a direction index from UVA_SwarmAbility_Dash::DirectionIndex, or null when DashMontages has none for it
	UAnimMontage* GetDashMontage(int32 Index) const;

	// Host. Plays a flinch on every machine for a hit from From, unless one already plays.
	void ReactToHit(const FVector& From);

	// Index into HitReactMontages for a hit this many degrees clockwise from the facing: 0 front, 1 right, 2 back, 3 left
	static int32 HitReactIndex(double RelativeYawDegrees);

	// Local player. Moves the camera this many CameraZoomStep steps out, or in for a negative count, within the zoom range.
	void AddCameraZoom(float Steps);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void PossessedBy(AController* NewController) override;
	virtual void OnRep_PlayerState() override;

	UFUNCTION(NetMulticast, Reliable)
	void MulticastDie();

	UFUNCTION(NetMulticast, Unreliable)
	void MulticastHitReact(uint8 Index);

	UPROPERTY(VisibleAnywhere, Category = "Camera")
	TObjectPtr<USpringArmComponent> CameraBoom;

	UPROPERTY(VisibleAnywhere, Category = "Camera")
	TObjectPtr<UCameraComponent> Camera;

	UPROPERTY(VisibleAnywhere, Category = "Combat")
	TObjectPtr<UVA_ComboComponent> Combo;

	UPROPERTY(VisibleAnywhere, Category = "Combat")
	TObjectPtr<UVA_TracerComponent> Tracer;

	// The sword, on the right hand. Trace shapes name it by the component tag Weapon.
	UPROPERTY(VisibleAnywhere, Category = "Combat")
	TObjectPtr<UStaticMeshComponent> Weapon;

	UPROPERTY(VisibleAnywhere, Category = "Combat")
	TObjectPtr<UVA_SwarmHitstopComponent> Hitstop;

	// Swish behind the blade while a trace window is open
	UPROPERTY(VisibleAnywhere, Category = "Effects")
	TObjectPtr<UNiagaraComponent> SwordTrail;

	// Swoosh behind the body while it moves at dash speed
	UPROPERTY(VisibleAnywhere, Category = "Effects")
	TObjectPtr<UNiagaraComponent> DashTrail;

private:
	void InitAbilityActorInfo();
	void OnAnyTraceHit(UVA_TracerComponent& HitTracer, const FVA_TraceHit& Hit);
	void SetBarRegistered(bool bRegistered);
	void UpdateTrails();
	void UpdateCamera(float DeltaSeconds);
	bool IsHitReactPlaying() const;

	// DashMontages from the settings, loaded at BeginPlay so a dash does not load them on any machine
	UPROPERTY(Transient)
	TArray<TObjectPtr<UAnimMontage>> DashMontages;

	// HitReactMontages from the settings, loaded at BeginPlay
	UPROPERTY(Transient)
	TArray<TObjectPtr<UAnimMontage>> HitReactMontages;

	// Null unless dynamic shadows are off
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> BlobShadow;

	FDelegateHandle TraceHitHandle;
	float CameraZoomTarget = 0.f;
	bool bBarRegistered = false;
	bool bSwordTrailOn = false;
	bool bDashTrailOn = false;
};
