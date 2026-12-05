// Copyright (c) 2026 Vanan Andreas.

#include "Elites/VA_SwarmElite.h"

#include "AbilitySystemComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/DecalComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerState.h"
#include "GAS/VA_SwarmAbility_EliteSlam.h"
#include "GAS/VA_SwarmAttributeSets.h"
#include "GAS/VA_SwarmDamageHandler.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"
#include "VA_FlowFieldSubsystem.h"
#include "VA_SwarmBarTypes.h"
#include "VA_SwarmBlobShadow.h"
#include "VA_SwarmGameSettings.h"
#include "VA_SwarmGameLog.h"
#include "VA_SwarmGameState.h"
#include "VA_SwarmGameTags.h"
#include "VA_SwarmHordeSubsystem.h"
#include "VA_SwarmPlayerState.h"
#include "VA_SwarmPresentationSubsystem.h"
#include "VA_SwarmTags.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(VA_SwarmElite)

namespace VA_SwarmElitePrivate
{
	// A health change this soon after a local hit flash is that hit arriving from the host
	constexpr double LocalFlashSeconds = 0.5;
} // namespace VA_SwarmElitePrivate

AVA_SwarmElite::AVA_SwarmElite(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer)
{
	PrimaryActorTick.bStartWithTickEnabled = false;
	AutoPossessAI = EAutoPossessAI::Disabled;
	bUseControllerRotationYaw = false;

	UCharacterMovementComponent* Movement = GetCharacterMovement();
	Movement->bOrientRotationToMovement = true;
	Movement->RotationRate = FRotator(0.0, 360.0, 0.0);
	// The host moves elites without a controller
	Movement->bRunPhysicsWithNoController = true;

	GetCapsuleComponent()->SetCollisionObjectType(CollisionChannel);
	// A blocking body that moves into a walking capsule makes the movement component turn the push-out into launch speed. Ragdolls of dead
	// players and elites do not block elites.
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_PhysicsBody, ECR_Ignore);
	GetMesh()->SetRelativeLocationAndRotation(FVector(0.0, 0.0, -90.0), FRotator(0.0, -90.0, 0.0));
	GetMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	// The slam telegraph decal colors the floor, not the characters standing on it
	GetMesh()->SetReceivesDecals(false);

	AbilitySystem = CreateDefaultSubobject<UAbilitySystemComponent>(TEXT("AbilitySystem"));
	AbilitySystem->SetIsReplicated(true);
	AbilitySystem->SetReplicationMode(EGameplayEffectReplicationMode::Minimal);
	HealthSet = CreateDefaultSubobject<UVA_SwarmHealthSet>(TEXT("HealthSet"));
}

void AVA_SwarmElite::BeginPlay()
{
	Super::BeginPlay();
	const UVA_SwarmGameSettings& Settings = UVA_SwarmGameSettings::Get();
	MeshRelativeTransform = GetMesh()->GetRelativeTransform();
	SetActorScale3D(FVector(Settings.EliteScale));
	GetCharacterMovement()->MaxWalkSpeed = Settings.EliteSpeed;
	AbilitySystem->InitAbilityActorInfo(this, this);
	if (GetNetMode() != NM_DedicatedServer)
	{
		AbilitySystem->GetGameplayAttributeValueChangeDelegate(UVA_SwarmHealthSet::GetHealthAttribute()).AddUObject(this, &AVA_SwarmElite::OnHealthChanged);
	}
	if (HasAuthority())
	{
		AbilitySystem->GiveAbility(FGameplayAbilitySpec(UVA_SwarmAbility_EliteSlam::StaticClass(), 1));
		HealthSet->OnOutOfHealth.AddUObject(this, &AVA_SwarmElite::OnOutOfHealth);
	}
	BlobShadow = VA_SwarmBlobShadow::Add(*this);
	ApplyActive();
}

void AVA_SwarmElite::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	SetRegistered(false);
	Super::EndPlay(EndPlayReason);
}

void AVA_SwarmElite::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AVA_SwarmElite, bActive);
}

void AVA_SwarmElite::Activate(const FVector& FloorLocation)
{
	const UVA_SwarmGameSettings& Settings = UVA_SwarmGameSettings::Get();
	SetActorLocation(FloorLocation + FVector(0.0, 0.0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 5.0), false, nullptr, ETeleportType::ResetPhysics);
	AbilitySystem->SetNumericAttributeBase(UVA_SwarmHealthSet::GetMaxHealthAttribute(), Settings.EliteHealth);
	AbilitySystem->SetNumericAttributeBase(UVA_SwarmHealthSet::GetHealthAttribute(), Settings.EliteHealth);
	AbilitySystem->SetLooseGameplayTagCount(VA_SwarmTags::State_Dead, 0);
	NextSlamTime = GetWorld()->GetTimeSeconds() + Settings.SlamCooldown * 0.5f;
	bDying = false;
	bActive = true;
	ApplyActive();
	UE_LOG(LogVA_SwarmGame, Display, TEXT("%s woke at %s"), *GetName(), *FloorLocation.ToCompactString());
}

void AVA_SwarmElite::Deactivate()
{
	bActive = false;
	ApplyActive();
}

void AVA_SwarmElite::OnRep_Active()
{
	ApplyActive();
}

void AVA_SwarmElite::FlashLocalHit()
{
	if (bActive)
	{
		LocalFlashTime = GetWorld()->GetTimeSeconds();
		Flash();
	}
}

void AVA_SwarmElite::OnHealthChanged(const FOnAttributeChangeData& Change)
{
	// Other machines flash when the health change arrives. The attacker flashed at its own hit already.
	if (bActive && Change.NewValue < Change.OldValue && GetWorld()->GetTimeSeconds() - LocalFlashTime >= VA_SwarmElitePrivate::LocalFlashSeconds)
	{
		Flash();
	}
}

void AVA_SwarmElite::Flash()
{
	BarHitTime = static_cast<float>(GetWorld()->GetTimeSeconds());
	const UVA_SwarmGameSettings& Settings = UVA_SwarmGameSettings::Get();
	GetMesh()->SetOverlayMaterial(Settings.HitFlashMaterial.LoadSynchronous());
	GetWorldTimerManager().SetTimer(FlashTimer, FTimerDelegate::CreateUObject(this, &AVA_SwarmElite::EndFlash), Settings.HitFlashSeconds, false);
}

void AVA_SwarmElite::EndFlash()
{
	GetMesh()->SetOverlayMaterial(nullptr);
}

void AVA_SwarmElite::ApplyActive()
{
	USkeletalMeshComponent* BodyMesh = GetMesh();
	UCapsuleComponent* Capsule = GetCapsuleComponent();
	if (bActive)
	{
		bDying = false;
		BarHitTime = -1.0e9f;
		BodyMesh->SetSimulatePhysics(false);
		BodyMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		BodyMesh->AttachToComponent(Capsule, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
		BodyMesh->SetRelativeTransform(MeshRelativeTransform);
		Capsule->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		GetCharacterMovement()->SetMovementMode(MOVE_Walking);
		if (BlobShadow)
		{
			BlobShadow->SetVisibility(true);
		}
	}
	else
	{
		Capsule->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		GetCharacterMovement()->DisableMovement();
	}
	SetActorHiddenInGame(!bActive);
	SetActorTickEnabled(bActive && HasAuthority());
	SetRegistered(bActive);
}

void AVA_SwarmElite::SetRegistered(bool bRegister)
{
	if (bRegister == bRegistered)
	{
		return;
	}
	bRegistered = bRegister;
	UVA_SwarmHordeSubsystem* Horde = GetWorld()->GetSubsystem<UVA_SwarmHordeSubsystem>();
	UVA_SwarmPresentationSubsystem* Presentation = GetNetMode() != NM_DedicatedServer ? GetWorld()->GetSubsystem<UVA_SwarmPresentationSubsystem>() : nullptr;
	if (bRegister)
	{
		if (Horde && Horde->HasState())
		{
			Horde->RegisterElite(*this);
		}
		if (Presentation)
		{
			Presentation->RegisterBarSource(*this);
		}
	}
	else
	{
		if (Horde && Horde->HasState())
		{
			Horde->UnregisterElite(*this);
		}
		if (Presentation)
		{
			Presentation->UnregisterBarSource(*this);
		}
	}
}

const APawn* AVA_SwarmElite::FindTarget() const
{
	const AVA_SwarmGameState* SwarmState = GetWorld()->GetGameState<AVA_SwarmGameState>();
	if (!SwarmState)
	{
		return nullptr;
	}
	const APawn* Best = nullptr;
	double BestDistanceSquared = MAX_dbl;
	for (const APlayerState* State : SwarmState->PlayerArray)
	{
		const AVA_SwarmPlayerState* SwarmPlayer = Cast<AVA_SwarmPlayerState>(State);
		const APawn* Pawn = SwarmPlayer ? SwarmPlayer->GetPawn() : nullptr;
		if (!Pawn || SwarmPlayer->IsDead() || SwarmPlayer->IsTabHidden())
		{
			continue;
		}
		const double DistanceSquared = FVector::DistSquared2D(Pawn->GetActorLocation(), GetActorLocation());
		if (DistanceSquared < BestDistanceSquared)
		{
			BestDistanceSquared = DistanceSquared;
			Best = Pawn;
		}
	}
	return Best;
}

void AVA_SwarmElite::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!HasAuthority() || !bActive || bDying || AbilitySystem->HasMatchingGameplayTag(VA_SwarmGameTags::Ability_EliteSlam))
	{
		return;
	}
	const APawn* Target = FindTarget();
	if (!Target)
	{
		return;
	}
	const UVA_SwarmGameSettings& Settings = UVA_SwarmGameSettings::Get();
	const FVector ToTarget = Target->GetActorLocation() - GetActorLocation();
	if (ToTarget.SizeSquared2D() <= FMath::Square(Settings.SlamStartDistance))
	{
		SetActorRotation(FRotator(0.0, ToTarget.Rotation().Yaw, 0.0));
		const float Now = GetWorld()->GetTimeSeconds();
		if (Now >= NextSlamTime)
		{
			NextSlamTime = Now + Settings.SlamCooldown;
			AbilitySystem->TryActivateAbilityByClass(UVA_SwarmAbility_EliteSlam::StaticClass());
		}
		return;
	}
	const UVA_FlowFieldSubsystem* FlowField = GetWorld()->GetSubsystem<UVA_FlowFieldSubsystem>();
	const FVector2f Flow = FlowField ? FlowField->Sample(GetActorLocation()) : FVector2f::ZeroVector;
	AddMovementInput(Flow.IsNearlyZero() ? ToTarget.GetSafeNormal2D() : FVector(Flow.X, Flow.Y, 0.0));
}

FVector AVA_SwarmElite::GetBarAnchor() const
{
	return GetActorLocation() + FVector(0.0, 0.0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 40.0);
}

uint8 AVA_SwarmElite::GetBarHealth() const
{
	return HealthSet->GetHealthByte();
}

uint8 AVA_SwarmElite::GetBarStyle() const
{
	return VA_SwarmBarStyles::Elite;
}

bool AVA_SwarmElite::GetBarHitTime(float& OutTime) const
{
	// A dying elite's bar hides before the death cue unregisters it
	OutTime = bDying ? -1.0e9f : BarHitTime;
	return true;
}

void AVA_SwarmElite::OnOutOfHealth(AActor* Victim, AActor* DamageInstigator)
{
	if (bDying)
	{
		return;
	}
	bDying = true;
	UE_LOG(LogVA_SwarmGame, Display, TEXT("%s died"), *GetName());
	const UVA_SwarmGameSettings& Settings = UVA_SwarmGameSettings::Get();
	AbilitySystem->SetLooseGameplayTagCount(VA_SwarmTags::State_Dead, 1);
	AbilitySystem->CancelAllAbilities();

	// Kill credit and the impulse direction come from the killer
	AController* Killer = nullptr;
	if (const APlayerState* State = Cast<APlayerState>(DamageInstigator))
	{
		Killer = State->GetOwningController();
	}
	FVector Direction = GetActorForwardVector() * -1.0;
	if (const APawn* KillerPawn = Killer ? Killer->GetPawn() : nullptr)
	{
		Direction = (GetActorLocation() - KillerPawn->GetActorLocation()).GetSafeNormal2D();
	}
	if (UVA_SwarmDamageHandler* Handler = UVA_SwarmDamageHandler::Get(this))
	{
		Handler->AddKillHeal(Killer, Settings.EliteKillHealPercent);
	}

	FGameplayCueParameters Cue;
	Cue.Location = GetActorLocation();
	Cue.Normal = Direction;
	Cue.RawMagnitude = Settings.EliteDeathImpulse;
	AbilitySystem->ExecuteGameplayCue(VA_SwarmTags::Cue_Elite_Death, Cue);
	GetWorldTimerManager().SetTimer(ReturnTimer, FTimerDelegate::CreateUObject(this, &AVA_SwarmElite::Deactivate), Settings.EliteRagdollSeconds, false);
}

void AVA_SwarmElite::HandleGameplayCue(AActor* Self, FGameplayTag GameplayCueTag, EGameplayCueEvent::Type EventType, const FGameplayCueParameters& Parameters)
{
	if (EventType != EGameplayCueEvent::Executed)
	{
		return;
	}
	if (GameplayCueTag == VA_SwarmTags::Cue_Elite_Death)
	{
		Ragdoll(FVector(Parameters.Normal) * Parameters.RawMagnitude);
	}
	else if (GameplayCueTag == VA_SwarmTags::Cue_Elite_Telegraph)
	{
		ShowTelegraph(Parameters);
	}
}

void AVA_SwarmElite::Ragdoll(const FVector& Impulse)
{
	bDying = true;
	SetRegistered(false);
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GetCharacterMovement()->DisableMovement();
	USkeletalMeshComponent* BodyMesh = GetMesh();
	BodyMesh->SetCollisionProfileName(TEXT("Ragdoll"));
	BodyMesh->SetSimulatePhysics(true);
	BodyMesh->AddImpulse(Impulse, NAME_None, /*bVelChange*/ true);
	if (BlobShadow)
	{
		BlobShadow->SetVisibility(false);
	}
}

void AVA_SwarmElite::ShowTelegraph(const FGameplayCueParameters& Parameters) const
{
	// Location is the slam center on the floor, RawMagnitude the radius and NormalizedMagnitude the seconds until the slam
	UMaterialInterface* Material = GetNetMode() != NM_DedicatedServer ? UVA_SwarmGameSettings::Get().TelegraphDecal.LoadSynchronous() : nullptr;
	if (Material)
	{
		const float Radius = Parameters.RawMagnitude;
		UGameplayStatics::SpawnDecalAtLocation(
			this, Material, FVector(200.f, Radius, Radius), Parameters.Location, FRotator(-90.0, 0.0, 0.0), Parameters.NormalizedMagnitude);
	}
}
