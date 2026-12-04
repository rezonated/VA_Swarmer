// Copyright (c) 2026 Vanan Andreas.

#pragma once

#include "CoreMinimal.h"

// The host's recent positions of every fodder and elite, for rewinding hits to what an attacker saw. A ring of snapshots in flat arrays: row R
// of snapshot S is at S * NumRows + R. Fodder rows are Mass entity indices, and elites take rows after them.
class FVA_SwarmHistory
{
public:
	void Init(int32 InNumSnapshots, int32 InNumRows);

	// Grows the rows, keeping what is written
	void EnsureRows(int32 InNumRows);
	int32 NumRows() const { return RowCount; }

	// Starts the next snapshot at Time. Its rows hold the previous snapshot's positions until written.
	void BeginSnapshot(double Time);
	void Write(int32 Row, const FVector2f& Position) { Positions[Newest * RowCount + Row] = Position; }

	// A row taken by a new target. Rewinds to before its spawn read its first snapshot after it.
	void SetSpawnTime(int32 Row, double Time) { SpawnTimes[Row] = Time; }

	// The row's position at Time, between the two snapshots around it. Times before the oldest snapshot or the spawn read the first snapshot
	// after them, and times after the newest read the newest. False before the first snapshot. A snapshot taken at the spawn time counts as
	// before the spawn: the horde spawns fodder after the history processor's snapshot of the same frame.
	bool Sample(int32 Row, double Time, FVector2f& OutPosition) const;

private:
	int32 SnapshotAt(int32 Age) const { return (Newest - Age + NumSnapshots) % NumSnapshots; }

	TArray<FVector2f> Positions;
	TArray<double> SnapshotTimes;
	TArray<double> SpawnTimes;
	int32 NumSnapshots = 0;
	int32 RowCount = 0;
	int32 Newest = INDEX_NONE;
	int32 NumWritten = 0;
};
