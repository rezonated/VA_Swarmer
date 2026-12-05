// Copyright (c) 2026 Vanan Andreas.

#include "VA_SwarmCharacter.h"

#include "AbilitySystemComponent.h"
#include "ActorComponents/VA_ComboComponent.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameplayCueManager.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "GAS/VA_SwarmAttributeSets.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "VA_AnimNotifyState_TraceWindow.h"
#include "VA_SwarmBarTypes.h"
#include "VA_SwarmBlobShadow.h"
#include "VA_SwarmGameLog.h"
#include "VA_SwarmGameSettings.h"
#include "VA_SwarmHitstop.h"
#include "VA_SwarmPlayerState.h"
#include "VA_SwarmPresentationSubsystem.h"
#include "VA_SwarmTags.h"
#include "Elites/VA_SwarmElite.h"
#include "VA_TracerComponent.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(VA_SwarmCharacter)

namespace VA_SwarmCharacterPrivate
{
	// The blade runs along the sword's +Y from the guard at -22 cm to the tip at 66.4 cm (make_sword.py)
	constexpr double BladeCenter = 22.2;
	constexpr float BladeLength = 88.4f;
	constexpr float SwordTrailSeconds = 0.2f;
	const FLinearColor SwordTrailColor(0.15f, 0.45f, 1.f, 1.f);

	// The dash ribbon stands up through the capsule, from 10 cm to 170 cm above the floor
	constexpr float DashTrailWidth = 160.f;
	constexpr float DashTrailSeconds = 0.25f;
	const FLinearColor DashTrailColor(0.6f, 0.8f, 1.f, 0.6f);

	// The camera eases toward the zoom target at this rate
	constexpr float CameraZoomSpeed = 10.f;

	// Tilt shift: the depth of field keeps a band around the character sharp. The distances are fractions of the camera distance, so
	// the look holds at every zoom. The focus sits a little in front of the character so its head and the bodies beside it stay sharp.
	// Blur sizes are percent of the view width.
	constexpr float TiltShiftFocus = 0.95f;
	constexpr float TiltShiftFocalRegion = 0.2f;
	constexpr float TiltShiftNearTransition = 0.25f;
	constexpr float TiltShiftFarTransition = 0.4f;
	constexpr float TiltShiftNearBlur = 3.f;
	constexpr float TiltShiftFarBlur = 4.f;

	// NS_Trail user parameters
	const FName TrailWidthName(TEXT("TrailWidth"));
	const FName TrailLifetimeName(TEXT("TrailLifetime"));
	const FName TrailColorName(TEXT("TrailColor"));

	void SetTrailLook(UNiagaraComponent& Trail, UNiagaraSystem& System, float Width, float Seconds, const FLinearColor& Color)
	{
		Trail.SetAsset(&System);
		Trail.SetVariableFloat(TrailWidthName, Width);
		Trail.SetVariableFloat(TrailLifetimeName, Seconds);
		Trail.SetVariableLinearColor(TrailColorName, Color);
	}

	// Deactivating lets the ribbon fade out. IsActive stays true while it fades, so bOn tracks the requested state.
	void SetTrailActive(UNiagaraComponent& Trail, bool& bOn, bool bActive)
	{
		if (bActive == bOn)
		{
			return;
		}
		bOn = bActive;
		if (bActive)
		{
			Trail.Activate(true);
		}
		else
		{
			Trail.Deactivate();
		}
	}
} // namespace VA_SwarmCharacterPrivate

AVA_SwarmCharacter::AVA_SwarmCharacter(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer)
{
	// Replicated to every client at any distance: opposite corners of the arena are 170 m apart, past the 150 m pawn cull distance, and a dead
	// player watches a living teammate wherever it is
	bAlwaysRelevant = true;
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
	{
		// The mobile renderer draws this as a Gaussian depth of field. UpdateCamera sets the distances.
		using namespace VA_SwarmCharacterPrivate;
		FPostProcessSettings& PostProcess = Camera->PostProcessSettings;
		PostProcess.bOverride_DepthOfFieldScale = true;
		PostProcess.DepthOfFieldScale = 1.f;
		PostProcess.bOverride_MobileHQGaussian = true;
		PostProcess.bMobileHQGaussian = true;
		PostProcess.bOverride_DepthOfFieldNearBlurSize = true;
		PostProcess.DepthOfFieldNearBlurSize = TiltShiftNearBlur;
		PostProcess.bOverride_DepthOfFieldFarBlurSize = true;
		PostProcess.DepthOfFieldFarBlurSize = TiltShiftFarBlur;
		PostProcess.bOverride_DepthOfFieldFocalDistance = true;
		PostProcess.bOverride_DepthOfFieldFocalRegion = true;
		PostProcess.bOverride_DepthOfFieldNearTransitionRegion = true;
		PostProcess.bOverride_DepthOfFieldFarTransitionRegion = true;
	}

	Combo = CreateDefaultSubobject<UVA_ComboComponent>(TEXT("Combo"));
	Tracer = CreateDefaultSubobject<UVA_TracerComponent>(TEXT("Tracer"));
	Weapon = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Weapon"));
	Weapon->SetupAttachment(GetMesh(), TEXT("hand_r"));
	Weapon->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Weapon->ComponentTags.Add(TEXT("Weapon"));
	Hitstop = CreateDefaultSubobject<UVA_SwarmHitstopComponent>(TEXT("Hitstop"));

	// NS_Trail widens its ribbon along the component's Y axis: along the blade for the sword, straight up for the dash
	SwordTrail = CreateDefaultSubobject<UNiagaraComponent>(TEXT("SwordTrail"));
	SwordTrail->SetupAttachment(Weapon);
	SwordTrail->SetRelativeLocation(FVector(0.0, VA_SwarmCharacterPrivate::BladeCenter, 0.0));
	SwordTrail->SetAutoActivate(false);
	DashTrail = CreateDefaultSubobject<UNiagaraComponent>(TEXT("DashTrail"));
	DashTrail->SetupAttachment(RootComponent);
	DashTrail->SetRelativeRotation(FRotator(0.0, 0.0, 90.0));
	DashTrail->SetAutoActivate(false);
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

	CameraZoomTarget = CameraBoom->TargetArmLength;
	UpdateCamera(0.f);
	BlobShadow = VA_SwarmBlobShadow::Add(*this);

	for (const TSoftObjectPtr<UAnimMontage>& Montage : UVA_SwarmGameSettings::Get().DashMontages)
	{
		DashMontages.Add(Montage.LoadSynchronous());
	}
	for (const TSoftObjectPtr<UAnimMontage>& Montage : UVA_SwarmGameSettings::Get().HitReactMontages)
	{
		HitReactMontages.Add(Montage.LoadSynchronous());
	}

	UNiagaraSystem* Trail = GetNetMode() != NM_DedicatedServer ? UVA_SwarmGameSettings::Get().TrailSystem.LoadSynchronous() : nullptr;
	if (Trail)
	{
		using namespace VA_SwarmCharacterPrivate;
		SetTrailLook(*SwordTrail, *Trail, BladeLength, SwordTrailSeconds, SwordTrailColor);
		SetTrailLook(*DashTrail, *Trail, DashTrailWidth, DashTrailSeconds, DashTrailColor);
	}
}

UAnimMontage* AVA_SwarmCharacter::GetDashMontage(int32 Index) const
{
	return DashMontages.IsValidIndex(Index) ? DashMontages[Index].Get() : nullptr;
}

int32 AVA_SwarmCharacter::HitReactIndex(double RelativeYawDegrees)
{
	return (FMath::RoundToInt(RelativeYawDegrees / 90.0) % 4 + 4) % 4;
}

void AVA_SwarmCharacter::ReactToHit(const FVector& From)
{
	if (!IsHitReactPlaying())
	{
		const double RelativeYaw = FRotator::NormalizeAxis((From - GetActorLocation()).Rotation().Yaw - GetActorRotation().Yaw);
		MulticastHitReact(static_cast<uint8>(HitReactIndex(RelativeYaw)));
	}
}

void AVA_SwarmCharacter::MulticastHitReact_Implementation(uint8 Index)
{
	UAnimInstance* Anim = GetMesh()->GetAnimInstance();
	UAnimMontage* Montage = HitReactMontages.IsValidIndex(Index) ? HitReactMontages[Index].Get() : nullptr;
	if (Anim && Montage && !IsHitReactPlaying())
	{
		// The flinch is additive, so it plays on top of a swing or a dash instead of stopping it
		Anim->Montage_Play(Montage, 1.f, EMontagePlayReturnType::MontageLength, 0.f, /*bStopAllMontages*/ false);
		UE_LOG(LogVA_SwarmGame, Verbose, TEXT("%s flinches from side %d"), *GetName(), Index);
	}
}

bool AVA_SwarmCharacter::IsHitReactPlaying() const
{
	const UAnimInstance* Anim = GetMesh()->GetAnimInstance();
	return Anim && HitReactMontages.ContainsByPredicate([Anim](const UAnimMontage* Montage) { return Montage && Anim->Montage_IsActive(Montage); });
}

void AVA_SwarmCharacter::AddCameraZoom(float Steps)
{
	const UVA_SwarmGameSettings& Settings = UVA_SwarmGameSettings::Get();
	CameraZoomTarget = FMath::Clamp(CameraZoomTarget + Steps * Settings.CameraZoomStep, Settings.CameraZoomMin, Settings.CameraZoomMax);
}

void AVA_SwarmCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UpdateTrails();
	if (IsLocallyControlled())
	{
		UpdateCamera(DeltaSeconds);
	}
}

void AVA_SwarmCharacter::UpdateCamera(float DeltaSeconds)
{
	using namespace VA_SwarmCharacterPrivate;
	const float Distance =
		DeltaSeconds > 0.f ? FMath::FInterpTo(CameraBoom->TargetArmLength, CameraZoomTarget, DeltaSeconds, CameraZoomSpeed) : CameraZoomTarget;
	CameraBoom->TargetArmLength = Distance;
	// The boom pivots on the character, so the character sits at the arm length in front of the camera
	FPostProcessSettings& PostProcess = Camera->PostProcessSettings;
	PostProcess.DepthOfFieldFocalDistance = Distance * TiltShiftFocus;
	PostProcess.DepthOfFieldFocalRegion = Distance * TiltShiftFocalRegion;
	PostProcess.DepthOfFieldNearTransitionRegion = Distance * TiltShiftNearTransition;
	PostProcess.DepthOfFieldFarTransitionRegion = Distance * TiltShiftFarTransition;
}

void AVA_SwarmCharacter::UpdateTrails()
{
	if (!SwordTrail->GetAsset())
	{
		return;
	}
	// The montage plays on every machine, so remote players swish too
	bool bSwinging = false;
	if (const UAnimInstance* Anim = GetMesh()->GetAnimInstance())
	{
		for (const FAnimNotifyEvent& Notify : Anim->ActiveAnimNotifyState)
		{
			if (Cast<UVA_AnimNotifyState_TraceWindow>(Notify.NotifyStateClass))
			{
				bSwinging = true;
				break;
			}
		}
	}
	VA_SwarmCharacterPrivate::SetTrailActive(*SwordTrail, bSwordTrailOn, bSwinging);

	// The dash moves at DashDistance / DashSeconds, 2400 cm/s by default. Half of that is well above the run speed.
	const UVA_SwarmGameSettings& Settings = UVA_SwarmGameSettings::Get();
	const double HalfDashSpeed = 0.5 * Settings.DashDistance / FMath::Max(Settings.DashSeconds, 0.01f);
	VA_SwarmCharacterPrivate::SetTrailActive(*DashTrail, bDashTrailOn, GetVelocity().SizeSquared2D() > FMath::Square(HalfDashSpeed));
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
	if (BlobShadow)
	{
		BlobShadow->SetVisibility(false);
	}
}
