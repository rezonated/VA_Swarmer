// Copyright (c) 2026 Vanan Andreas.

#pragma once

#include "CoreMinimal.h"
#include "VA_SwarmHordeTypes.h"

// Client bodies of dead fodder. Each death record adds a body at once and hides the live fodder until its removal arrives. A removal with no
// record within the wait gets a body in place, falling away from the nearest player. A flat array with a cap: the oldest body goes first.
class FVA_SwarmCorpses
{
public:
	struct FCorpse
	{
		FVector2f Position = FVector2f::ZeroVector;

		// World time the body fell
		float StartTime = 0.f;

		// VA_SwarmQuantize angle the hit came from
		uint8 HitDirection = 0;
		uint8 ClipAndLaunch = 0;
	};

	void Init(int32 InCap, float InLife, float InRecordWait);

	void AddRecord(const FVA_SwarmDeathRecord& Record, float Now);

	// A removed fodder at its last drawn position. Its body comes from its record, or from FlushWaiting.
	void AddRemoval(uint32 NetId, const FVector2f& Position, float Now);

	// Drops a waiting removal: the fodder came back
	void CancelRemoval(uint32 NetId);

	// Bodies for removals whose record did not come in time, falling away from the nearest of PlayerPositions. Drops bodies past their life.
	void Update(float Now, TConstArrayView<FVector2f> PlayerPositions);

	// Live fodder with a record but no removal yet, which the feed does not draw
	bool IsHidden(uint32 NetId) const { return Hidden.Contains(NetId); }
	bool HasHidden() const { return !Hidden.IsEmpty(); }

	TConstArrayView<FCorpse> GetCorpses() const { return Corpses; }

private:
	void AddCorpse(const FCorpse& Corpse);

	struct FRemoval
	{
		FVector2f Position;
		float Time;
		uint32 NetId;
	};

	TArray<FCorpse> Corpses;
	TArray<FRemoval> Waiting;
	TSet<uint32> Hidden;
	int32 Cap = 1024;
	float Life = 4.f;
	float RecordWait = 0.5f;
};
