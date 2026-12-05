// Copyright (c) 2026 Vanan Andreas.

#include "VA_SwarmCorpses.h"

#include "VA_SwarmQuantize.h"

void FVA_SwarmCorpses::Init(int32 InCap, float InLife, float InRecordWait)
{
	Cap = FMath::Max(InCap, 1);
	Life = InLife;
	RecordWait = InRecordWait;
	Corpses.Reset();
	Corpses.Reserve(Cap);
	Waiting.Reset();
	Hidden.Reset();
}

void FVA_SwarmCorpses::AddCorpse(const FCorpse& Corpse)
{
	if (Corpses.Num() >= Cap)
	{
		Corpses.RemoveAt(0, 1, EAllowShrinking::No);
	}
	Corpses.Add(Corpse);
}

void FVA_SwarmCorpses::AddRecord(const FVA_SwarmDeathRecord& Record, float Now)
{
	FCorpse Corpse;
	Corpse.Position = FVector2f(static_cast<float>(VA_SwarmQuantize::UnpackPosition(Record.X)), static_cast<float>(VA_SwarmQuantize::UnpackPosition(Record.Y)));
	Corpse.StartTime = Now;
	Corpse.HitDirection = Record.HitDirection;
	Corpse.ClipAndLaunch = Record.ClipAndLaunch;
	AddCorpse(Corpse);

	// The removal came first, or the fodder is still drawn until it comes
	const int32 WaitingIndex = Waiting.IndexOfByPredicate([&Record](const FRemoval& Removal) { return Removal.NetId == Record.NetId; });
	if (WaitingIndex != INDEX_NONE)
	{
		Waiting.RemoveAtSwap(WaitingIndex, EAllowShrinking::No);
	}
	else
	{
		Hidden.Add(Record.NetId);
	}
}

void FVA_SwarmCorpses::AddRemoval(uint32 NetId, const FVector2f& Position, float Now, float Yaw, uint8 Clip, float ClipStart)
{
	if (Hidden.Remove(NetId) == 0)
	{
		Waiting.Add({Position, Now, NetId, Yaw, ClipStart, Clip});
	}
}

void FVA_SwarmCorpses::CancelRemoval(const uint32 NetId)
{
	const int32 WaitingIndex = Waiting.IndexOfByPredicate([NetId](const FRemoval& Removal) { return Removal.NetId == NetId; });
	if (WaitingIndex != INDEX_NONE)
	{
		Waiting.RemoveAtSwap(WaitingIndex, EAllowShrinking::No);
	}
}

void FVA_SwarmCorpses::Update(float Now, TConstArrayView<FVector2f> PlayerPositions)
{
	for (int32 Index = Waiting.Num() - 1; Index >= 0; --Index)
	{
		const FRemoval& Removal = Waiting[Index];
		if (Now - Removal.Time < RecordWait)
		{
			continue;
		}
		FCorpse Corpse;
		Corpse.Position = Removal.Position;
		Corpse.StartTime = Now;
		const FVector2f* Nearest = nullptr;
		for (const FVector2f& Player : PlayerPositions)
		{
			if (!Nearest || FVector2f::DistSquared(Player, Removal.Position) < FVector2f::DistSquared(*Nearest, Removal.Position))
			{
				Nearest = &Player;
			}
		}
		if (Nearest)
		{
			// The hit comes from the player, so the body falls away from it
			const FVector2f FromPlayer = Removal.Position - *Nearest;
			Corpse.HitDirection = VA_SwarmQuantize::PackAngle(FMath::RadiansToDegrees(FMath::Atan2(-FromPlayer.Y, -FromPlayer.X)));
		}
		AddCorpse(Corpse);
		Waiting.RemoveAtSwap(Index, EAllowShrinking::No);
	}

	// Bodies are in age order, so the expired ones are at the front
	int32 NumExpired = 0;
	while (NumExpired < Corpses.Num() && Now - Corpses[NumExpired].StartTime >= Life)
	{
		++NumExpired;
	}
	if (NumExpired > 0)
	{
		Corpses.RemoveAt(0, NumExpired, EAllowShrinking::No);
	}
}
