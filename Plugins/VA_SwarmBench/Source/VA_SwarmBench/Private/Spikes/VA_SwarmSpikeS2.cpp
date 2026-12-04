// Copyright (c) 2026 Vanan Andreas.

// Spike S2. VA.Swarm.SpikeS2 [Windows=100] runs on the host and records target provider queries until that many hit windows have swept. Each
// query's fodder hits are compared with a brute-force test of every fodder capsule at the time the provider read, the rewound time for a remote
// attacker. Pass line: no missed and no extra hits, and at most 0.1 ms of provider time per frame with sweeps. A query does not say which attack
// its window belongs to, so light and heavy windows both count.

#include "Algo/BinarySearch.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "HAL/IConsoleManager.h"
#include "VA_SwarmHordeSettings.h"
#include "VA_SwarmHordeSubsystem.h"
#include "VA_SwarmTargeting.h"
#include "VA_TraceTypes.h"

DEFINE_LOG_CATEGORY_STATIC(LogVA_SwarmSpikeS2, Log, All);

namespace VA_SwarmSpikeS2
{
	constexpr double PassMs = 0.1;

	struct FWindow
	{
		int32 WindowId = INDEX_NONE;
		uint64 Frame = 0;
	};

	struct FRun
	{
		TWeakObjectPtr<UVA_SwarmHordeSubsystem> Horde;
		FDelegateHandle Handle;
		TArray<FVA_SwarmFodderSample> Fodder;
		TArray<uint32> ProviderIds;
		TArray<uint32> BruteIds;
		TMap<const AActor*, FWindow> LastWindows;
		int32 TargetWindows = 100;
		int32 Windows = 0;
		int64 Queries = 0;
		int64 RewoundQueries = 0;
		int64 ProviderHits = 0;
		int64 BruteHits = 0;
		int64 Missed = 0;
		int64 Extra = 0;
		int64 FodderSum = 0;
		int64 SweepFrames = 0;
		uint64 LastQueryFrame = 0;
		double StartProviderSeconds = 0.0;
	};

	TUniquePtr<FRun> Run;

	void Finish()
	{
		UVA_SwarmHordeSubsystem* Horde = Run->Horde.Get();
		const double ProviderMs = Horde ? (Horde->GetProviderSeconds() - Run->StartProviderSeconds) * 1000.0 : 0.0;
		const double MsPerFrame = ProviderMs / FMath::Max<int64>(Run->SweepFrames, 1);
		const bool bPass = Run->Missed == 0 && Run->Extra == 0 && MsPerFrame <= PassMs;
		UE_LOG(LogVA_SwarmSpikeS2, Display,
			TEXT("S2: %d windows, %lld queries (%lld rewound), %.0f fodder on average, provider hits %lld, brute-force hits %lld, missed %lld, extra %lld, "
				 "provider %.4f ms per frame with sweeps over %lld frames: %s"),
			Run->Windows, Run->Queries, Run->RewoundQueries, static_cast<double>(Run->FodderSum) / FMath::Max(Run->Windows, 1), Run->ProviderHits,
			Run->BruteHits, Run->Missed, Run->Extra, MsPerFrame, Run->SweepFrames, bPass ? TEXT("PASS") : TEXT("FAIL"));
		if (Horde)
		{
			Horde->OnProviderQuery.Remove(Run->Handle);
		}
		Run.Reset();
	}

	void OnQuery(const FVA_TraceTargetQuery& Query, double ViewTime, bool bRewind, TConstArrayView<FVA_TraceHit> Hits)
	{
		UVA_SwarmHordeSubsystem* Horde = Run ? Run->Horde.Get() : nullptr;
		if (!Horde)
		{
			return;
		}

		// A window is a run of queries from one owner with one window id
		FWindow& Last = Run->LastWindows.FindOrAdd(Query.Owner);
		if (Last.WindowId != Query.WindowId || GFrameCounter > Last.Frame + 2)
		{
			if (Run->Windows >= Run->TargetWindows)
			{
				Finish();
				return;
			}
			++Run->Windows;
			Run->FodderSum += Horde->GetNumFodder();
		}
		Last.WindowId = Query.WindowId;
		Last.Frame = GFrameCounter;
		if (Run->LastQueryFrame != GFrameCounter)
		{
			Run->LastQueryFrame = GFrameCounter;
			++Run->SweepFrames;
		}
		++Run->Queries;
		Run->RewoundQueries += bRewind ? 1 : 0;

		const AActor* FodderActor = Horde->GetFodderHitActor();
		Run->ProviderIds.Reset();
		for (const FVA_TraceHit& Hit : Hits)
		{
			if (Hit.Hit.GetActor() == FodderActor)
			{
				Run->ProviderIds.Add(static_cast<uint32>(Hit.TargetId));
			}
		}

		const UVA_SwarmHordeSettings& Settings = UVA_SwarmHordeSettings::Get();
		const float CenterZ = Horde->GetFloorZ() + Settings.FodderHalfHeight;
		Horde->GetFodderSamples(Run->Fodder, bRewind ? TOptional<double>(ViewTime) : TOptional<double>());
		Run->BruteIds.Reset();
		for (const FVA_SwarmFodderSample& Fodder : Run->Fodder)
		{
			FVector Impact;
			if (VA_SwarmTargeting::SweepTouchesCapsule(
					Query, FVector(Fodder.Position.X, Fodder.Position.Y, CenterZ), Settings.FodderRadius, Settings.FodderHalfHeight, Impact))
			{
				Run->BruteIds.Add(Fodder.NetId);
			}
		}

		Run->ProviderIds.Sort();
		Run->BruteIds.Sort();
		Run->ProviderHits += Run->ProviderIds.Num();
		Run->BruteHits += Run->BruteIds.Num();
		for (const uint32 NetId : Run->BruteIds)
		{
			Run->Missed += Algo::BinarySearch(Run->ProviderIds, NetId) == INDEX_NONE ? 1 : 0;
		}
		for (const uint32 NetId : Run->ProviderIds)
		{
			Run->Extra += Algo::BinarySearch(Run->BruteIds, NetId) == INDEX_NONE ? 1 : 0;
		}
	}

	void Start(const TArray<FString>& Args, UWorld* World)
	{
		UVA_SwarmHordeSubsystem* Horde = World ? World->GetSubsystem<UVA_SwarmHordeSubsystem>() : nullptr;
		if (!Horde || !Horde->IsHost())
		{
			UE_LOG(LogVA_SwarmSpikeS2, Warning, TEXT("S2 runs on the host"));
			return;
		}
		if (Run)
		{
			UE_LOG(LogVA_SwarmSpikeS2, Warning, TEXT("S2 is already recording"));
			return;
		}
		Run = MakeUnique<FRun>();
		Run->Horde = Horde;
		Run->TargetWindows = Args.IsValidIndex(0) ? FMath::Max(1, FCString::Atoi(*Args[0])) : Run->TargetWindows;
		Run->StartProviderSeconds = Horde->GetProviderSeconds();
		Run->Handle = Horde->OnProviderQuery.AddStatic(&OnQuery);
		UE_LOG(LogVA_SwarmSpikeS2, Display, TEXT("S2: recording %d windows with %d fodder"), Run->TargetWindows, Horde->GetNumFodder());
	}

	FAutoConsoleCommandWithWorldAndArgs Command(TEXT("VA.Swarm.SpikeS2"),
		TEXT("Spike S2 on the host: VA.Swarm.SpikeS2 [Windows=100] compares target provider hits with a brute-force capsule test"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Start));
} // namespace VA_SwarmSpikeS2
