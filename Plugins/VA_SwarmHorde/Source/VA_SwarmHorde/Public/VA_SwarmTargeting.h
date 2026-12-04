// Copyright (c) 2026 Vanan Andreas.

#pragma once

#include "CoreMinimal.h"
#include "VA_TraceTargetProvider.h"

// The target provider's geometry. Public for the provider tests and for spike S2 in VA_SwarmBench, which tests every fodder with it.
namespace VA_SwarmTargeting
{
	// The time a remote attacker saw: pose time minus its round trip and the interpolation delay, kept within RewindCap of now
	VA_SWARMHORDE_API double GetViewTime(double PoseTime, double RoundTripTime, double InterpolationDelay, double Now, double RewindCap);

	// True when the query's shape, swept from Start to End, touches an upright capsule at Center. The shape counts as a capsule along its longest
	// axis: a sphere has no axis, and a box has a radius that covers its cross section. OutImpact is on the target's surface toward the sweep.
	VA_SWARMHORDE_API bool SweepTouchesCapsule(const FVA_TraceTargetQuery& Query, const FVector& Center, float Radius, float HalfHeight, FVector& OutImpact);
} // namespace VA_SwarmTargeting
