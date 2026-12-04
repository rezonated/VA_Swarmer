// Copyright (c) 2026 Vanan Andreas.

#pragma once

#include "CoreMinimal.h"
#include "Mass/EntityElementTypes.h"
#include "VA_SwarmBarTypes.generated.h"

// Bar style indices in the overhead style set
namespace VA_SwarmBarStyles
{
	inline constexpr uint8 Fodder = 0;
	inline constexpr uint8 Elite = 1;
	inline constexpr uint8 Player = 2;
	inline constexpr uint8 LocalPlayer = 3;
} // namespace VA_SwarmBarStyles

// What an overhead bar of a fodder shows. Written on hit and as the delayed health catches up.
USTRUCT()
struct VA_SWARMCORE_API FVA_SwarmBarFragment : public FMassFragment
{
	GENERATED_BODY()

	// World time of the last hit, which starts the bar's visible time
	float LastHitTime = 0.f;

	// 0 to 255 of max health
	uint8 Health = 255;

	// Follows Health down after a hit, for the delayed fill
	uint8 DelayedHealth = 255;

	// Index of the bar style in the overhead style set
	uint8 Style = 0;

	uint8 Flags = 0;
};
static_assert(sizeof(FVA_SwarmBarFragment) == 8, "FVA_SwarmBarFragment is read for every fodder with a bar");

// A fodder whose bar shows
USTRUCT()
struct VA_SWARMCORE_API FVA_SwarmBarVisibleTag : public FMassTag
{
	GENERATED_BODY()
};
