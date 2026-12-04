// Copyright (c) 2026 Vanan Andreas.

#include "VA_SwarmOverheadNumberRing.h"

FVA_SwarmOverheadNumberRing::FVA_SwarmOverheadNumberRing(int32 InCapacity)
{
	Entries.SetNumZeroed(FMath::Max(1, InCapacity));
}

int32 FVA_SwarmOverheadNumberRing::Add(const FVA_OverheadNumberEntry& Entry)
{
	const int32 Capacity = Entries.Num();
	const int32 Slot = Head;
	Entries[Slot] = Entry;
	Head = (Head + 1) % Capacity;

	if (LiveCount == Capacity)
	{
		// Full: the oldest live entry is overwritten
		LiveStart = (LiveStart + 1) % Capacity;
	}
	else
	{
		++LiveCount;
	}

	if (DirtyCount == 0)
	{
		DirtyStart = Slot;
	}
	DirtyCount = FMath::Min(DirtyCount + 1, Capacity);
	return Slot;
}

void FVA_SwarmOverheadNumberRing::Expire(float OldestTime)
{
	const int32 Capacity = Entries.Num();
	while (LiveCount > 0 && Entries[LiveStart].SpawnTime < OldestTime)
	{
		LiveStart = (LiveStart + 1) % Capacity;
		--LiveCount;
	}
}

int32 FVA_SwarmOverheadNumberRing::GetDirtyRanges(FRange (&OutRanges)[2]) const
{
	if (DirtyCount == Entries.Num())
	{
		OutRanges[0] = {0, DirtyCount};
		return 1;
	}
	return SplitRange(DirtyStart, DirtyCount, OutRanges);
}

int32 FVA_SwarmOverheadNumberRing::GetLiveRanges(FRange (&OutRanges)[2]) const
{
	return SplitRange(LiveStart, LiveCount, OutRanges);
}

void FVA_SwarmOverheadNumberRing::Reset()
{
	Head = LiveStart = LiveCount = DirtyStart = DirtyCount = 0;
}

int32 FVA_SwarmOverheadNumberRing::SplitRange(int32 Start, int32 Count, FRange (&OutRanges)[2]) const
{
	if (Count <= 0)
	{
		return 0;
	}
	const int32 Capacity = Entries.Num();
	const int32 First = FMath::Min(Count, Capacity - Start);
	OutRanges[0] = {Start, First};
	if (First == Count)
	{
		return 1;
	}
	OutRanges[1] = {0, Count - First};
	return 2;
}
