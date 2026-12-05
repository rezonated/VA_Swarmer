// Copyright (c) 2026 Vanan Andreas.

#include "GAS/VA_SwarmDamageHandler.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"
#include "GAS/VA_SwarmAttributeSets.h"
#include "GAS/VA_SwarmEffects.h"
#include "GAS/VA_SwarmHordeProxy.h"
#include "VA_SwarmCharacter.h"
#include "VA_SwarmGameSettings.h"
#include "VA_SwarmHordeSubsystem.h"
#include "VA_SwarmPlayerController.h"
#include "VA_SwarmQuantize.h"
#include "VA_SwarmTags.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(VA_SwarmDamageHandler)

UVA_SwarmDamageHandler* UVA_SwarmDamageHandler::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UVA_SwarmDamageHandler>() : nullptr;
}

bool UVA_SwarmDamageHandler::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UVA_SwarmDamageHandler::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Collection.InitializeDependency<UVA_SwarmHordeSubsystem>();
}

void UVA_SwarmDamageHandler::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	bHost = InWorld.GetNetMode() != NM_Client;
	if (!bHost)
	{
		return;
	}
	PostActorTickHandle = FWorldDelegates::OnWorldPostActorTick.AddUObject(this, &UVA_SwarmDamageHandler::OnPostActorTick);
	if (UVA_SwarmHordeSubsystem* Horde = InWorld.GetSubsystem<UVA_SwarmHordeSubsystem>())
	{
		AttacksHandle = Horde->OnFodderAttacks.AddUObject(this, &UVA_SwarmDamageHandler::OnFodderAttacks);
	}
}

void UVA_SwarmDamageHandler::Deinitialize()
{
	FWorldDelegates::OnWorldPostActorTick.Remove(PostActorTickHandle);
	if (UVA_SwarmHordeSubsystem* Horde = GetWorld()->GetSubsystem<UVA_SwarmHordeSubsystem>())
	{
		Horde->OnFodderAttacks.Remove(AttacksHandle);
	}
	Super::Deinitialize();
}

void UVA_SwarmDamageHandler::SetHordeProxy(AVA_SwarmHordeProxy* Proxy)
{
	HordeProxy = Proxy;
}

AController* UVA_SwarmDamageHandler::GetInstigatorController(const FGameplayEffectContextHandle& Context)
{
	AActor* Instigator = Context.GetInstigator();
	if (const APlayerState* PlayerState = Cast<APlayerState>(Instigator))
	{
		return PlayerState->GetOwningController();
	}
	if (const APawn* Pawn = Cast<APawn>(Instigator))
	{
		return Pawn->GetController();
	}
	return Cast<AController>(Instigator);
}

void UVA_SwarmDamageHandler::OnFodderDamaged(uint32 NetId, const FHitResult& Hit, const FGameplayEffectContextHandle& Context, float Damage, bool bHeavy)
{
	UVA_SwarmHordeSubsystem* Horde = GetWorld()->GetSubsystem<UVA_SwarmHordeSubsystem>();
	if (!bHost || !Horde)
	{
		return;
	}
	// The angle from the fodder toward the attacker, or toward the sweep when the attacker is gone
	FVector Toward = Hit.ImpactNormal;
	if (const AActor* Causer = Context.GetEffectCauser())
	{
		Toward = Causer->GetActorLocation() - Hit.ImpactPoint;
	}
	const uint8 HitDirection = VA_SwarmQuantize::PackAngle(FMath::RadiansToDegrees(FMath::Atan2(Toward.Y, Toward.X)));

	const FVA_SwarmDamageResult Result = Horde->DamageFodder(NetId, Damage, HitDirection, bHeavy);
	if (!Result.bHit)
	{
		return;
	}
	AController* Attacker = GetInstigatorController(Context);
	AddNumber(Attacker, Result.Position, Damage, bHeavy ? EVA_SwarmDamageNumberFlags::Heavy : EVA_SwarmDamageNumberFlags::None);
	if (Result.bKilled)
	{
		// DamageFodder reports a kill once, so the first killing hit gets the credit
		AddKillHeal(Attacker, UVA_SwarmGameSettings::Get().FodderKillHealPercent);
	}
}

void UVA_SwarmDamageHandler::OnActorDamaged(const UAbilitySystemComponent& Victim, const FGameplayEffectContextHandle& Context, float Damage, bool bHeavy)
{
	if (!bHost)
	{
		return;
	}
	const AActor* Avatar = Victim.GetAvatarActor();
	const FVector Position = Avatar ? Avatar->GetActorLocation() : FVector::ZeroVector;
	AddNumber(GetInstigatorController(Context), Position, Damage, bHeavy ? EVA_SwarmDamageNumberFlags::Heavy : EVA_SwarmDamageNumberFlags::None);
	if (AVA_SwarmCharacter* Character = Cast<AVA_SwarmCharacter>(Victim.GetAvatarActor()); Character && Context.HasOrigin())
	{
		Character->ReactToHit(Context.GetOrigin());
	}

	AController* VictimController = nullptr;
	if (const APlayerState* PlayerState = Cast<APlayerState>(Victim.GetOwnerActor()))
	{
		VictimController = PlayerState->GetOwningController();
	}
	AddNumber(VictimController, Position, Damage, EVA_SwarmDamageNumberFlags::Taken);
}

void UVA_SwarmDamageHandler::AddKillHeal(AController* Killer, float Percent)
{
	Heals.Add(Killer, Percent);
}

void UVA_SwarmDamageHandler::AddNumber(AController* Controller, const FVector& Position, float Amount, EVA_SwarmDamageNumberFlags Flags)
{
	APlayerController* Player = Cast<APlayerController>(Controller);
	if (!Player)
	{
		return;
	}
	FPendingNumbers* Pending = PendingNumbers.FindByPredicate([Player](const FPendingNumbers& Entry) { return Entry.Controller.Get() == Player; });
	if (!Pending)
	{
		Pending = &PendingNumbers.AddDefaulted_GetRef();
		Pending->Controller = Player;
	}
	if (Pending->Numbers.Num() < UVA_SwarmGameSettings::Get().DamageNumbersPerRpc)
	{
		Pending->Numbers.Add({FVector3f(Position), Amount, Flags});
	}
}

void UVA_SwarmDamageHandler::OnFodderAttacks(TConstArrayView<FVA_SwarmAttackEvent> Events)
{
	const AVA_SwarmHordeProxy* Proxy = HordeProxy.Get();
	UAbilitySystemComponent* Source = Proxy ? Proxy->GetAbilitySystemComponent() : nullptr;
	const UVA_SwarmHordeSubsystem* Horde = GetWorld()->GetSubsystem<UVA_SwarmHordeSubsystem>();
	if (!Source || !Horde)
	{
		return;
	}
	const float Damage = UVA_SwarmGameSettings::Get().FodderAttackDamage;
	for (const FVA_SwarmAttackEvent& Event : Events)
	{
		const APlayerController* Controller = Horde->GetPlayerController(Event.Player);
		if (UAbilitySystemComponent* Target = Controller ? UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Controller->PlayerState) : nullptr)
		{
			VA_SwarmEffects::ApplyDamage(*Source, *Target, Damage, Event.Position);
		}
	}
}

void UVA_SwarmDamageHandler::OnPostActorTick(UWorld* InWorld, ELevelTick TickType, float DeltaSeconds)
{
	if (InWorld != GetWorld())
	{
		return;
	}

	for (const FVA_SwarmHealLedger::FEntry& Entry : Heals.Entries)
	{
		const AController* Killer = Entry.Killer.Get();
		UAbilitySystemComponent* Target = Killer ? UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Killer->PlayerState) : nullptr;
		if (!Target)
		{
			continue;
		}
		const float MaxHealth = Target->GetNumericAttribute(UVA_SwarmHealthSet::GetMaxHealthAttribute());
		const FGameplayEffectSpecHandle Spec = Target->MakeOutgoingSpec(UVA_SwarmEffect_Heal::StaticClass(), 1.f, Target->MakeEffectContext());
		if (Spec.IsValid())
		{
			Spec.Data->SetSetByCallerMagnitude(VA_SwarmTags::SetByCaller_Heal, MaxHealth * Entry.Percent * 0.01f);
			Target->ApplyGameplayEffectSpecToSelf(*Spec.Data);
		}
	}
	Heals.Entries.Reset();

	for (FPendingNumbers& Pending : PendingNumbers)
	{
		AVA_SwarmPlayerController* Controller = Cast<AVA_SwarmPlayerController>(Pending.Controller.Get());
		if (Controller && Pending.Numbers.Num() > 0)
		{
			Controller->SendDamageNumbers(Pending.Numbers);
		}
		Pending.Numbers.Reset();
	}
	PendingNumbers.RemoveAll([](const FPendingNumbers& Pending) { return !Pending.Controller.IsValid(); });
}
