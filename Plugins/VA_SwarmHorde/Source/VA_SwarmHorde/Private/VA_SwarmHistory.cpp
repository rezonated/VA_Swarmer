// Copyright (c) 2026 Vanan Andreas.

#include "VA_SwarmHistory.h"

void FVA_SwarmHistory::Init(int32 InNumSnapshots, int32 InNumRows)
{
	NumSnapshots = FMath::Max(InNumSnapshots, 2);
	RowCount = FMath::Max(InNumRows, 0);
	Positions.Init(FVector2f::ZeroVector, NumSnapshots * RowCount);
	SnapshotTimes.Init(0.0, NumSnapshots);
	SpawnTimes.Init(0.0, RowCount);
	Newest = INDEX_NONE;
	NumWritten = 0;
}

void FVA_SwarmHistory::EnsureRows(int32 InNumRows)
{
	if (InNumRows <= RowCount)
	{
		return;
	}
	TArray<FVector2f> Grown;
	Grown.SetNumZeroed(NumSnapshots * InNumRows);
	for (int32 Snapshot = 0; Snapshot < NumSnapshots; ++Snapshot)
	{
		FMemory::Memcpy(&Grown[Snapshot * InNumRows], &Positions[Snapshot * RowCount], RowCount * sizeof(FVector2f));
	}
	Positions = MoveTemp(Grown);
	SpawnTimes.SetNumZeroed(InNumRows);
	RowCount = InNumRows;
}

void FVA_SwarmHistory::BeginSnapshot(double Time)
{
	const int32 Previous = Newest;
	Newest = (Newest + 1) % NumSnapshots;
	SnapshotTimes[Newest] = Time;
	NumWritten = FMath::Min(NumWritten + 1, NumSnapshots);

	// Rows the caller does not write keep their last position
	if (Previous != INDEX_NONE && RowCount > 0)
	{
		FMemory::Memcpy(&Positions[Newest * RowCount], &Positions[Previous * RowCount], RowCount * sizeof(FVector2f));
	}
}

bool FVA_SwarmHistory::Sample(int32 Row, double Time, FVector2f& OutPosition) const
{
	if (NumWritten == 0 || Row < 0 || Row >= RowCount || SnapshotTimes[Newest] <= SpawnTimes[Row])
	{
		// No snapshot since this target spawned
		return false;
	}

	// A target that spawned after Time reads its first snapshot
	Time = FMath::Max(Time, SpawnTimes[Row]);

	// From the newest snapshot back to the first one at or before Time
	for (int32 Age = 0; Age < NumWritten; ++Age)
	{
		const int32 Snapshot = SnapshotAt(Age);
		if (SnapshotTimes[Snapshot] > Time)
		{
			continue;
		}
		if (Age == 0)
		{
			OutPosition = Positions[Snapshot * RowCount + Row];
			return true;
		}
		const int32 After = SnapshotAt(Age - 1);
		if (SnapshotTimes[Snapshot] <= SpawnTimes[Row])
		{
			// The row held another target then
			OutPosition = Positions[After * RowCount + Row];
			return true;
		}
		const double Span = SnapshotTimes[After] - SnapshotTimes[Snapshot];
		const float Alpha = Span > 0.0 ? static_cast<float>((Time - SnapshotTimes[Snapshot]) / Span) : 1.f;
		OutPosition = FMath::Lerp(Positions[Snapshot * RowCount + Row], Positions[After * RowCount + Row], Alpha);
		return true;
	}

	// Older than every snapshot
	OutPosition = Positions[SnapshotAt(NumWritten - 1) * RowCount + Row];
	return true;
}
