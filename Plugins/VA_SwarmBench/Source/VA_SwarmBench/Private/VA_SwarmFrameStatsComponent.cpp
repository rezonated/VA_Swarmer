// Copyright (c) 2026 Vanan Andreas.

#include "VA_SwarmFrameStatsComponent.h"

#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Misc/App.h"
#include "VA_SwarmBenchSubsystem.h"

namespace VA_SwarmFrameStats
{
	/** Goal 2: 95 % of frames take 16.7 ms or less */
	constexpr float SlowFrameMs = 16.7f;
} // namespace VA_SwarmFrameStats

UVA_SwarmFrameStatsComponent::UVA_SwarmFrameStatsComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	SetIsReplicatedByDefault(true);
	FrameMs.Reserve(512);
}

void UVA_SwarmFrameStatsComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	const APlayerController* Controller = Cast<APlayerController>(GetOwner());
	if (!Controller || !Controller->IsLocalController() || GetNetMode() != NM_Client)
	{
		return;
	}

	// The real frame time, not the world's dilated or clamped delta
	FrameMs.Add(static_cast<float>(FApp::GetDeltaTime() * 1000.0));

	const double Now = FPlatformTime::Seconds();
	if (SecondStart == 0.0)
	{
		SecondStart = Now;
		FrameMs.Reset();
		return;
	}
	if (Now - SecondStart < 1.0)
	{
		return;
	}

	FVA_SwarmFrameReport Report;
	Report.Frames = static_cast<uint16>(FMath::Min(FrameMs.Num(), static_cast<int32>(MAX_uint16)));
	for (const float Ms : FrameMs)
	{
		Report.SlowFrames += Ms > VA_SwarmFrameStats::SlowFrameMs ? 1 : 0;
	}
	FrameMs.Sort();
	Report.P95Ms = FrameMs.IsEmpty() ? 0.f : FrameMs[FMath::Min(FrameMs.Num() - 1, FMath::FloorToInt32(FrameMs.Num() * 0.95f))];
	ServerReport(Report);

	FrameMs.Reset();
	SecondStart = Now;
}

void UVA_SwarmFrameStatsComponent::ServerReport_Implementation(FVA_SwarmFrameReport Report)
{
	const UGameInstance* GameInstance = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;
	if (UVA_SwarmBenchSubsystem* Bench = GameInstance ? GameInstance->GetSubsystem<UVA_SwarmBenchSubsystem>() : nullptr)
	{
		Bench->ReceiveClientReport(Cast<APlayerController>(GetOwner()), Report);
	}
}
