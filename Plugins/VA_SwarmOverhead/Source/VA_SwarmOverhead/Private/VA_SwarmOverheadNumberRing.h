// Copyright (c) 2026 Vanan Andreas.

#pragma once

#include "CoreMinimal.h"
#include "VA_SwarmOverheadTypes.h"

// The damage number ring on the game thread. New entries go at the head and overwrite the oldest when the ring is full. Spawn times only grow,
// so the live entries are one run of slots from the oldest live entry to the head. Each frame the slots written since the last upload form one
// range, or two when they pass the end of the ring.
class FVA_SwarmOverheadNumberRing
{
public:
	struct FRange
	{
		int32 Start = 0;
		int32 Count = 0;
	};

	explicit FVA_SwarmOverheadNumberRing(int32 InCapacity = VA_SwarmOverhead::NumberRingCapacity);

	// Returns the slot written
	int32 Add(const FVA_OverheadNumberEntry& Entry);

	// Drops live entries spawned before OldestTime
	void Expire(float OldestTime);

	// Fills OutRanges in ring order and returns how many are used: 0, 1 or 2
	int32 GetDirtyRanges(FRange (&OutRanges)[2]) const;
	int32 GetLiveRanges(FRange (&OutRanges)[2]) const;
	void ClearDirty() { DirtyCount = 0; }
	void Reset();

	int32 GetCapacity() const { return Entries.Num(); }
	int32 GetLiveCount() const { return LiveCount; }
	const FVA_OverheadNumberEntry& operator[](int32 Slot) const { return Entries[Slot]; }

private:
	int32 SplitRange(int32 Start, int32 Count, FRange (&OutRanges)[2]) const;

	TArray<FVA_OverheadNumberEntry> Entries;
	int32 Head = 0;
	int32 LiveStart = 0;
	int32 LiveCount = 0;
	int32 DirtyStart = 0;
	int32 DirtyCount = 0;
};
