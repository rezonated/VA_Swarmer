// Copyright (c) 2026 Vanan Andreas.

// Spike S1. VA.Swarm.SpikeS1 [HitsPerSecond=2000] [Seconds=10] [Damage=1] runs on the host. It applies fodder hits through the horde's ability
// system component the way a combo Hit payload does, one damage effect spec per hit with the fodder's network id in the hit result, and logs the
// game thread time the hits take per frame. Pass line: 2,000 hits per second for at most 0.5 ms per frame on average. The default damage leaves
// the fodder alive, so the hit rate holds for the whole run.

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Containers/Ticker.h"
#include "Engine/World.h"
#include "GAS/VA_SwarmEffects.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Math/RandomStream.h"
#include "Misc/App.h"
#include "VA_SwarmGameTags.h"
#include "VA_SwarmHordeSubsystem.h"

DEFINE_LOG_CATEGORY_STATIC(LogVA_SwarmSpikeS1, Log, All);

namespace VA_SwarmSpikeS1
{
	constexpr double PassMs = 0.5;
	constexpr double WaitSeconds = 60.0;

	struct FRun
	{
		TWeakObjectPtr<UWorld> World;
		TArray<FVA_SwarmFodderSample> Fodder;
		FRandomStream Random{1234};
		double HitsPerSecond = 2000.0;
		double Seconds = 10.0;
		double CommandTime = 0.0;
		double StartTime = 0.0;
		double Owed = 0.0;
		double BusySeconds = 0.0;
		int64 Hits = 0;
		int32 Frames = 0;
		float Damage = 1.f;
	};

	TUniquePtr<FRun> Run;

	// Returns false, so a ticker that calls it removes itself
	bool Finish(const TCHAR* Outcome)
	{
		const double Elapsed = Run->StartTime > 0.0 ? FPlatformTime::Seconds() - Run->StartTime : 0.0;
		const double MsPerFrame = Run->Frames > 0 ? Run->BusySeconds * 1000.0 / Run->Frames : 0.0;
		UE_LOG(LogVA_SwarmSpikeS1, Display,
			TEXT("S1 %s: %lld hits in %.1f s (%.0f per second) over %d frames, %.3f ms of game thread per frame on average, pass line %.1f ms at 2000 per "
				 "second: %s"),
			Outcome, Run->Hits, Elapsed, Run->Hits / FMath::Max(Elapsed, 0.001), Run->Frames, MsPerFrame, PassMs,
			MsPerFrame <= PassMs ? TEXT("PASS") : TEXT("FAIL"));
		Run.Reset();
		return false;
	}

	bool Tick(float DeltaTime)
	{
		if (!Run)
		{
			return false;
		}
		UWorld* World = Run->World.Get();
		UVA_SwarmHordeSubsystem* Horde = World ? World->GetSubsystem<UVA_SwarmHordeSubsystem>() : nullptr;
		AActor* HitActor = Horde ? Horde->GetFodderHitActor() : nullptr;
		UAbilitySystemComponent* Target = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(HitActor);
		const APlayerController* Controller = World ? World->GetFirstPlayerController() : nullptr;
		UAbilitySystemComponent* Source = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Controller ? Controller->GetPawn() : nullptr);
		// Picking targets stands in for the target provider, so it is outside the measured time
		if (Horde)
		{
			Horde->GetFodderSamples(Run->Fodder);
		}
		if (!Horde || !Horde->IsHost() || !Target || !Source || Run->Fodder.IsEmpty())
		{
			// Started from -ExecCmds, the run waits for the map, the pawn and the first fodder
			const bool bWaited = FPlatformTime::Seconds() - Run->CommandTime > VA_SwarmSpikeS1::WaitSeconds;
			return bWaited ? Finish(TEXT("stopped, it needs the host, the horde proxy, fodder and a local pawn with an ability system")) : true;
		}
		if (Run->StartTime == 0.0)
		{
			Run->StartTime = FPlatformTime::Seconds();
		}
		Run->Owed += Run->HitsPerSecond * FApp::GetDeltaTime();
		const int32 Count = FMath::FloorToInt32(Run->Owed);
		Run->Owed -= Count;
		const float FloorZ = Horde->GetFloorZ();

		const double Start = FPlatformTime::Seconds();
		for (int32 Index = 0; Index < Count; ++Index)
		{
			const FVA_SwarmFodderSample& Fodder = Run->Fodder[Run->Random.RandHelper(Run->Fodder.Num())];
			FHitResult Hit(HitActor, nullptr, FVector(Fodder.Position.X, Fodder.Position.Y, FloorZ), FVector::UpVector);
			Hit.Item = static_cast<int32>(Fodder.NetId);
			FGameplayEffectContextHandle Context = Source->MakeEffectContext();
			Context.AddHitResult(Hit);
			const FGameplayEffectSpecHandle Spec = Source->MakeOutgoingSpec(UVA_SwarmEffect_Damage::StaticClass(), 1.f, Context);
			if (Spec.IsValid())
			{
				Spec.Data->SetSetByCallerMagnitude(VA_SwarmGameTags::SetByCaller_Damage, Run->Damage);
				Source->ApplyGameplayEffectSpecToTarget(*Spec.Data, Target);
			}
		}
		Run->BusySeconds += FPlatformTime::Seconds() - Start;
		Run->Hits += Count;
		++Run->Frames;
		return Start - Run->StartTime < Run->Seconds ? true : Finish(TEXT("done"));
	}

	void Start(const TArray<FString>& Args, UWorld* World)
	{
		if (Run)
		{
			UE_LOG(LogVA_SwarmSpikeS1, Warning, TEXT("S1 is already running"));
			return;
		}
		Run = MakeUnique<FRun>();
		Run->World = World;
		Run->HitsPerSecond = Args.IsValidIndex(0) ? FCString::Atod(*Args[0]) : Run->HitsPerSecond;
		Run->Seconds = Args.IsValidIndex(1) ? FCString::Atod(*Args[1]) : Run->Seconds;
		Run->Damage = Args.IsValidIndex(2) ? FCString::Atof(*Args[2]) : Run->Damage;
		Run->CommandTime = FPlatformTime::Seconds();
		UE_LOG(LogVA_SwarmSpikeS1, Display, TEXT("S1: %.0f hits per second for %.0f s, %.2f damage each"), Run->HitsPerSecond, Run->Seconds, Run->Damage);
		FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateStatic(&Tick));
	}

	FAutoConsoleCommandWithWorldAndArgs Command(TEXT("VA.Swarm.SpikeS1"),
		TEXT("Spike S1 on the host: VA.Swarm.SpikeS1 [HitsPerSecond=2000] [Seconds=10] [Damage=1] applies fodder hits through the horde ASC and logs the game "
			 "thread time per frame"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Start));
} // namespace VA_SwarmSpikeS1
