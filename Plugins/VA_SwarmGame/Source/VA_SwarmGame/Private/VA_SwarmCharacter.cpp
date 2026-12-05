// Copyright (c) 2026 Vanan Andreas.

#include "VA_SwarmCharacter.h"

#include "AbilitySystemComponent.h"
#include "ActorComponents/VA_ComboComponent.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameplayCueManager.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "GAS/VA_SwarmAttributeSets.h"
#include "VA_SwarmBarTypes.h"
#include "VA_SwarmGameSettings.h"
#include "VA_SwarmHitstop.h"
#include "VA_SwarmPlayerState.h"
#include "VA_SwarmPresentationSubsystem.h"
#include "VA_SwarmTags.h"
#include "Elites/VA_SwarmElite.h"
#include "VA_TracerComponent.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(VA_SwarmCharacter)

AVA_SwarmCharacter::AVA_SwarmCharacter(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer)
{
	bUseControllerRotationYaw = false;
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	Movement->bOrientRotationToMovement = false;
	Movement->bUseControllerDesiredRotation = true;
	Movement->RotationRate = FRotator(0.0, 1080.0, 0.0);

	GetMesh()->SetRelativeLocationAndRotation(FVector(0.0, 0.0, -90.0), FRotator(0.0, -90.0, 0.0));
	// The slam telegraph decal colors the floor, not the characters standing on it
	GetMesh()->SetReceivesDecals(false);
	// CharacterMesh ignores pawns but not the elite channel, so an arm swinging into an elite's capsule launched the elite
	GetMesh()->SetCollisionResponseToChannel(AVA_SwarmElite::CollisionChannel, ECR_Ignore);

	// A fixed top-down view along +X with a fixed vertical field of view, so wider windows see more to the sides
	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->SetUsingAbsoluteRotation(true);
	CameraBoom->SetRelativeRotation(FRotator(-55.0, 0.0, 0.0));
	CameraBoom->TargetArmLength = 1400.f;
	CameraBoom->bDoCollisionTest = false;
	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(CameraBoom);
	Camera->SetFieldOfView(50.f);
	Camera->bOverrideAspectRatioAxisConstraint = true;
	Camera->AspectRatioAxisConstraint = EAspectRatioAxisConstraint::AspectRatio_MaintainYFOV;

	Combo = CreateDefaultSubobject<UVA_ComboComponent>(TEXT("Combo"));
	Tracer = CreateDefaultSubobject<UVA_TracerComponent>(TEXT("Tracer"));
	Weapon = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Weapon"));
	Weapon->SetupAttachment(GetMesh(), TEXT("hand_r"));
	Weapon->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Weapon->ComponentTags.Add(TEXT("Weapon"));
	Hitstop = CreateDefaultSubobject<UVA_SwarmHitstopComponent>(TEXT("Hitstop"));
}

UAbilitySystemComponent* AVA_SwarmCharacter::GetAbilitySystemComponent() const
{
	const AVA_SwarmPlayerState* State = GetPlayerState<AVA_SwarmPlayerState>();
	return State ? State->GetAbilitySystemComponent() : nullptr;
}

FVector AVA_SwarmCharacter::GetBarAnchor() const
{
	return GetActorLocation() + FVector(0.0, 0.0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 30.0);
}

uint8 AVA_SwarmCharacter::GetBarHealth() const
{
	const AVA_SwarmPlayerState* State = GetPlayerState<AVA_SwarmPlayerState>();
	return State ? State->GetHealthSet()->GetHealthByte() : 0;
}

uint8 AVA_SwarmCharacter::GetBarStyle() const
{
	return IsLocallyControlled() ? VA_SwarmBarStyles::LocalPlayer : VA_SwarmBarStyles::Player;
}

bool AVA_SwarmCharacter::GetBarNumbers(uint32& OutCurrent, uint32& OutMax) const
{
	const AVA_SwarmPlayerState* State = GetPlayerState<AVA_SwarmPlayerState>();
	if (!State || !IsLocallyControlled())
	{
		return false;
	}
	const UVA_SwarmHealthSet* Health = State->GetHealthSet();
	OutCurrent = static_cast<uint32>(FMath::Max(FMath::CeilToInt32(Health->GetHealth()), 0));
	OutMax = static_cast<uint32>(FMath::Max(FMath::RoundToInt32(Health->GetMaxHealth()), 0));
	return true;
}

void AVA_SwarmCharacter::BeginPlay()
{
	Super::BeginPlay();
	TraceHitHandle = UVA_TracerComponent::OnAnyHit.AddUObject(this, &AVA_SwarmCharacter::OnAnyTraceHit);
	SetBarRegistered(true);
}

void AVA_SwarmCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	UVA_TracerComponent::OnAnyHit.Remove(TraceHitHandle);
	SetBarRegistered(false);
	Super::EndPlay(EndPlayReason);
}

void AVA_SwarmCharacter::SetBarRegistered(bool bRegistered)
{
	UVA_SwarmPresentationSubsystem* Presentation = GetWorld()->GetSubsystem<UVA_SwarmPresentationSubsystem>();
	if (!Presentation || GetNetMode() == NM_DedicatedServer || bRegistered == bBarRegistered)
	{
		return;
	}
	bBarRegistered = bRegistered;
	if (bRegistered)
	{
		Presentation->RegisterBarSource(*this);
	}
	else
	{
		Presentation->UnregisterBarSource(*this);
	}
}

void AVA_SwarmCharacter::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);
	InitAbilityActorInfo();
}

void AVA_SwarmCharacter::OnRep_PlayerState()
{
	Super::OnRep_PlayerState();
	InitAbilityActorInfo();
}

void AVA_SwarmCharacter::InitAbilityActorInfo()
{
	AVA_SwarmPlayerState* State = GetPlayerState<AVA_SwarmPlayerState>();
	if (State)
	{
		State->GetAbilitySystemComponent()->InitAbilityActorInfo(State, this);
	}
}

void AVA_SwarmCharacter::OnAnyTraceHit(UVA_TracerComponent& HitTracer, const FVA_TraceHit& Hit)
{
	// Hitstop and the spark play on the attacker's own machine only. The spark plays for every enemy the sweep touches.
	if (&HitTracer == Tracer && IsLocallyControlled())
	{
		// One hitstop per swing. Root motion keeps moving the pawn while the boom holds, so a hold renewed by every hit in a crowd leaves the
		// camera behind.
		if (Hit.bFirstHitOfWindow)
		{
			Hitstop->Start(*GetMesh(), CameraBoom, UVA_SwarmGameSettings::Get().HitstopSeconds);
		}

		FGameplayCueParameters Spark;
		Spark.Location = Hit.Hit.ImpactPoint;
		Spark.Normal = Hit.Hit.ImpactNormal;
		UGameplayCueManager::ExecuteGameplayCue_NonReplicated(this, VA_SwarmTags::Cue_Hit_Spark, Spark);
		if (AVA_SwarmElite* Elite = Cast<AVA_SwarmElite>(Hit.Hit.GetActor()))
		{
			Elite->FlashLocalHit();
		}
	}
}

void AVA_SwarmCharacter::Die()
{
	SetLifeSpan(UVA_SwarmGameSettings::Get().PlayerBodySeconds);
	MulticastDie();
}

void AVA_SwarmCharacter::MulticastDie_Implementation()
{
	SetBarRegistered(false);
	Combo->StopGraph();
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GetCharacterMovement()->DisableMovement();
	GetMesh()->SetCollisionProfileName(TEXT("Ragdoll"));
	GetMesh()->SetSimulatePhysics(true);
}
