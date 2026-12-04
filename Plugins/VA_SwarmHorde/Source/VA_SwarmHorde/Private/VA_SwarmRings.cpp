// Copyright (c) 2026 Vanan Andreas.

#include "VA_SwarmRings.h"

void FVA_SwarmRings::Init(TConstArrayView<int32> RingSlotCounts, TConstArrayView<float> RingRadii)
{
	Offsets.Reset();
	const int32 NumRings = FMath::Min(RingSlotCounts.Num(), RingRadii.Num());
	for (int32 Ring = 0; Ring < NumRings; ++Ring)
	{
		const int32 Count = RingSlotCounts[Ring];
		for (int32 Index = 0; Index < Count && Offsets.Num() < VA_SwarmHorde::NoSlot; ++Index)
		{
			const float Angle = UE_TWO_PI * Index / Count;
			Offsets.Add(FVector2f(FMath::Cos(Angle), FMath::Sin(Angle)) * RingRadii[Ring]);
		}
		if (Ring == 0)
		{
			NumInnerSlots = Offsets.Num();
		}
	}
	for (FPlayer& Player : Players)
	{
		Player.Taken.Init(false, Offsets.Num());
		Player.TokensInUse = 0;
	}
}

void FVA_SwarmRings::SetPlayerActive(int32 Player, bool bActive)
{
	FPlayer& State = Players[Player];
	if (State.bActive == bActive)
	{
		return;
	}
	State.bActive = bActive;
	State.Taken.SetRange(0, State.Taken.Num(), false);
	State.TokensInUse = 0;
	SetTokenTotal(TokenTotal);
}

void FVA_SwarmRings::SetTokenTotal(int32 Total)
{
	TokenTotal = Total;
	int32 NumActive = 0;
	for (const FPlayer& Player : Players)
	{
		NumActive += Player.bActive ? 1 : 0;
	}
	TokensPerPlayer = NumActive > 0 ? FMath::Max(1, Total / NumActive) : 0;
}

uint8 FVA_SwarmRings::ClaimNearestSlot(int32 Player, const FVector2f& PlayerPosition, const FVector2f& FodderPosition, bool bInnerOnly)
{
	FPlayer& State = Players[Player];
	if (!State.bActive)
	{
		return VA_SwarmHorde::NoSlot;
	}
	const int32 End = bInnerOnly ? NumInnerSlots : Offsets.Num();
	int32 Best = INDEX_NONE;
	float BestDistanceSquared = MAX_flt;
	for (int32 Slot = 0; Slot < End; ++Slot)
	{
		const float DistanceSquared = FVector2f::DistSquared(PlayerPosition + Offsets[Slot], FodderPosition);
		if (!State.Taken[Slot] && DistanceSquared < BestDistanceSquared)
		{
			Best = Slot;
			BestDistanceSquared = DistanceSquared;
		}
	}
	if (Best == INDEX_NONE)
	{
		return VA_SwarmHorde::NoSlot;
	}
	State.Taken[Best] = true;
	return static_cast<uint8>(Best);
}

void FVA_SwarmRings::ReleaseSlot(int32 Player, uint8 Slot)
{
	if (Slot < Offsets.Num())
	{
		Players[Player].Taken[Slot] = false;
	}
}

bool FVA_SwarmRings::TryTakeToken(int32 Player)
{
	FPlayer& State = Players[Player];
	if (!State.bActive || State.TokensInUse >= TokensPerPlayer)
	{
		return false;
	}
	++State.TokensInUse;
	return true;
}

void FVA_SwarmRings::ReturnToken(int32 Player)
{
	FPlayer& State = Players[Player];
	State.TokensInUse = FMath::Max(0, State.TokensInUse - 1);
}

int32 FVA_SwarmRings::FindWaitPlayer(const FVector2f& Position, TConstArrayView<FVector2f> PlayerPositions, float Radius) const
{
	const float RadiusSquared = FMath::Square(Radius);
	const int32 NumPlayers = FMath::Min(PlayerPositions.Num(), VA_SwarmHorde::MaxPlayers);
	for (int32 Player = 0; Player < NumPlayers; ++Player)
	{
		if (Players[Player].bActive && FVector2f::DistSquared(Position, PlayerPositions[Player]) < RadiusSquared)
		{
			return Player;
		}
	}
	return INDEX_NONE;
}
