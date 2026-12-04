// Copyright (c) 2026 Vanan Andreas.

#pragma once

#include "CoreMinimal.h"
#include "VA_TraceTargetProvider.h"

class UVA_SwarmHordeSubsystem;

namespace VA_SwarmTargeting
{
	// The time a remote attacker saw: pose time minus its round trip and the interpolation delay, kept within RewindCap of now
	double GetViewTime(double PoseTime, double RoundTripTime, double InterpolationDelay, double Now, double RewindCap);

	// True when the query's shape, swept from Start to End, touches an upright capsule at Center. The shape counts as a capsule along its longest
	// axis: a sphere has no axis, and a box has a radius that covers its cross section. OutImpact is on the target's surface toward the sweep.
	bool SweepTouchesCapsule(const FVA_TraceTargetQuery& Query, const FVector& Center, float Radius, float HalfHeight, FVector& OutImpact);
} // namespace VA_SwarmTargeting

// The horde's IVA_TraceTargetProvider. On the host a remote player's sweeps test fodder and elites at their positions at that player's view time,
// read from the history, and the host's own sweeps test current positions. Clients test drawn positions and flinch the fodder their own sweeps
// touch. Fodder hits name the fodder hit actor with the network id in TargetId and FHitResult::Item. Elite hits name the elite.
class FVA_SwarmTargetProvider final : public IVA_TraceTargetProvider
{
public:
	explicit FVA_SwarmTargetProvider(UVA_SwarmHordeSubsystem& InHorde);

	virtual void FindTargets(TConstArrayView<FVA_TraceTargetQuery> Queries, TArray<FVA_TraceHit>& OutHits) override;

private:
	TWeakObjectPtr<UVA_SwarmHordeSubsystem> Horde;
	TArray<int32> Candidates;
};
