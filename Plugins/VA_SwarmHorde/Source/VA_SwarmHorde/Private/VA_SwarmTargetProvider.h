// Copyright (c) 2026 Vanan Andreas.

#pragma once

#include "CoreMinimal.h"
#include "VA_SwarmTargeting.h"
#include "VA_TraceTargetProvider.h"

class UVA_SwarmHordeSubsystem;

// The horde's IVA_TraceTargetProvider. On the host a remote player's sweeps test fodder and elites at their positions at that player's view time,
// read from the history, and the host's own sweeps test current positions. Clients test drawn positions and flinch the fodder their own sweeps
// touch. Fodder hits name the fodder hit actor with the network id in TargetId and FHitResult::Item. Elite hits name the elite.
class FVA_SwarmTargetProvider final : public IVA_TraceTargetProvider
{
public:
	explicit FVA_SwarmTargetProvider(UVA_SwarmHordeSubsystem& InHorde);

	virtual void FindTargets(TConstArrayView<FVA_TraceTargetQuery> Queries, TArray<FVA_TraceHit>& OutHits) override;

	// Seconds spent in FindTargets since the provider was made, without the time spent in the horde's OnProviderQuery listeners
	double GetBusySeconds() const { return BusySeconds; }

private:
	TWeakObjectPtr<UVA_SwarmHordeSubsystem> Horde;
	TArray<int32> Candidates;
	double BusySeconds = 0.0;
};
