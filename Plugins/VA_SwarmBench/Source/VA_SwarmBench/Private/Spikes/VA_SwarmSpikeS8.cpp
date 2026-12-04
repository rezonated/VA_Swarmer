// Copyright (c) 2026 Vanan Andreas.

#include "Spikes/VA_SwarmSpikeS8.h"

#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "VA_SwarmHordeSettings.h"
#include "VA_SwarmHordeSubsystem.h"
#include "VA_SwarmTargeting.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(VA_SwarmSpikeS8)

DEFINE_LOG_CATEGORY_STATIC(LogVA_SwarmSpikeS8, Log, All);

namespace VA_SwarmSpikeS8
{
	/** The baton's reach from the pawn's center */
	constexpr float WeaponReach = 300.f;

	/** Per RPC. The host also caps what it reads, because the array comes from a client. */
	constexpr int32 MaxSamples = 32;

	constexpr double SendSeconds = 0.1;
	constexpr double LogSeconds = 30.0;
	constexpr float PassCm = 30.f;

	/** The fixed ages the host also tests, 0 to 325 ms */
	constexpr double AgeStep = 0.025;
} // namespace VA_SwarmSpikeS8

UVA_SwarmSpikeS8Component::UVA_SwarmSpikeS8Component()
{
	PrimaryComponentTick.bCanEverTick = true;
	SetIsReplicatedByDefault(true);
}

void UVA_SwarmSpikeS8Component::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	const double Now = GetWorld()->GetTimeSeconds();
	const APlayerController* Controller = Cast<APlayerController>(GetOwner());
	if (GetNetMode() == NM_Client)
	{
		if (Controller && Controller->IsLocalController() && Now >= NextSendTime)
		{
			NextSendTime = Now + VA_SwarmSpikeS8::SendSeconds;
			SendSamples();
		}
		return;
	}
	if (!Errors.IsEmpty() && Now >= NextLogTime)
	{
		NextLogTime = Now + VA_SwarmSpikeS8::LogSeconds;
		LogErrors();
	}
}

void UVA_SwarmSpikeS8Component::SendSamples()
{
	const APlayerController* Controller = Cast<APlayerController>(GetOwner());
	const APawn* Pawn = Controller ? Controller->GetPawn() : nullptr;
	const UVA_SwarmHordeSubsystem* Horde = GetWorld()->GetSubsystem<UVA_SwarmHordeSubsystem>();
	if (!Pawn || !Horde)
	{
		return;
	}
	const FVector Location = Pawn->GetActorLocation();
	const FVector2f Center(static_cast<float>(Location.X), static_cast<float>(Location.Y));
	Horde->GetFodderSamples(Fodder);
	Outgoing.Reset();
	for (const FVA_SwarmFodderSample& Sample : Fodder)
	{
		if (FVector2f::DistSquared(Sample.Position, Center) <= FMath::Square(VA_SwarmSpikeS8::WeaponReach))
		{
			Outgoing.Add({Sample.Position, Sample.NetId});
			if (Outgoing.Num() == VA_SwarmSpikeS8::MaxSamples)
			{
				break;
			}
		}
	}
	if (!Outgoing.IsEmpty())
	{
		ServerSamples(Outgoing);
	}
}

void UVA_SwarmSpikeS8Component::ServerSamples_Implementation(const TArray<FVA_SwarmS8Sample>& Samples)
{
	const APlayerController* Controller = Cast<APlayerController>(GetOwner());
	const UWorld* World = GetWorld();
	const UVA_SwarmHordeSubsystem* Horde = World ? World->GetSubsystem<UVA_SwarmHordeSubsystem>() : nullptr;
	if (!Controller || !Controller->PlayerState || !Horde || !Horde->IsHost())
	{
		return;
	}
	const UVA_SwarmHordeSettings& Settings = UVA_SwarmHordeSettings::Get();
	const double Now = World->GetTimeSeconds();
	const double RoundTrip = Controller->PlayerState->GetPingInMilliseconds() * 0.001;
	const double ViewTime = VA_SwarmTargeting::GetViewTime(Now, RoundTrip, Settings.InterpolationDelay, Now, Settings.RewindCap);
	const int32 Count = FMath::Min(Samples.Num(), VA_SwarmSpikeS8::MaxSamples);
	for (int32 Index = 0; Index < Count; ++Index)
	{
		FVector2f HostPosition;
		if (Horde->SampleFodderHistory(Samples[Index].NetId, ViewTime, HostPosition))
		{
			Errors.Add(FVector2f::Distance(HostPosition, Samples[Index].Position));
		}
		for (int32 Age = 0; Age < NumAges; ++Age)
		{
			if (Horde->SampleFodderHistory(Samples[Index].NetId, Now - Age * VA_SwarmSpikeS8::AgeStep, HostPosition))
			{
				AgeErrorSums[Age] += FVector2f::Distance(HostPosition, Samples[Index].Position);
				++AgeCounts[Age];
			}
		}
	}
	RoundTripSum += RoundTrip;
	++Batches;
}

void UVA_SwarmSpikeS8Component::LogErrors()
{
	Sorted = Errors;
	Sorted.Sort();
	const auto At = [this](float Share)
	{
		return Sorted[FMath::Min(Sorted.Num() - 1, FMath::FloorToInt32(Sorted.Num() * Share))];
	};
	const float P95 = At(0.95f);
	UE_LOG(LogVA_SwarmSpikeS8, Display,
		TEXT("S8 %s: %d samples, round trip %.0f ms on average, error p50 %.1f cm, p95 %.1f cm, max %.1f cm, pass line %.0f cm at the 95th percentile: %s"),
		*GetNameSafe(GetOwner()), Sorted.Num(), RoundTripSum * 1000.0 / FMath::Max(Batches, 1), At(0.5f), P95, Sorted.Last(), VA_SwarmSpikeS8::PassCm,
		P95 <= VA_SwarmSpikeS8::PassCm ? TEXT("PASS") : TEXT("FAIL"));

	TStringBuilder<512> Ages;
	int32 BestAge = 0;
	for (int32 Age = 0; Age < NumAges; ++Age)
	{
		const double Mean = AgeCounts[Age] > 0 ? AgeErrorSums[Age] / AgeCounts[Age] : 0.0;
		const double BestMean = AgeCounts[BestAge] > 0 ? AgeErrorSums[BestAge] / AgeCounts[BestAge] : 0.0;
		BestAge = AgeCounts[Age] > 0 && Mean < BestMean ? Age : BestAge;
		Ages.Appendf(TEXT(" %.0f:%.1f"), Age * VA_SwarmSpikeS8::AgeStep * 1000.0, Mean);
	}
	UE_LOG(LogVA_SwarmSpikeS8, Display, TEXT("S8 %s: mean error in cm by history age in ms:%s. Best age %.0f ms"), *GetNameSafe(GetOwner()), Ages.ToString(),
		BestAge * VA_SwarmSpikeS8::AgeStep * 1000.0);
}
