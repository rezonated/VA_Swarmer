// Copyright (c) 2026 Vanan Andreas.

#pragma once

#include "CoreMinimal.h"
#include "VA_SwarmHordeTypes.h"

// Ring slots around each player and the attack tokens they hand out. A fodder near its target takes the nearest free slot: the innermost ring
// holds the attack slots, the outer rings waiting slots. Not thread safe: the brain processor runs it on one thread.
class FVA_SwarmRings
{
public:
	// Slot offsets around the player, ring by ring from the inside, each ring starting at +X
	void Init(TConstArrayView<int32> RingSlotCounts, TConstArrayView<float> RingRadii);

	// A player that is dead, hidden or protected hands out no tokens and frees all its slots
	void SetPlayerActive(int32 Player, bool bActive);
	bool IsPlayerActive(int32 Player) const { return Players[Player].bActive; }

	// Spreads Total evenly over the active players, at least 1 each
	void SetTokenTotal(int32 Total);
	int32 GetTokensPerPlayer() const { return TokensPerPlayer; }
	int32 GetTokensInUse(int32 Player) const { return Players[Player].TokensInUse; }

	// The free slot nearest to FodderPosition around a player at PlayerPosition, or NoSlot. bInnerOnly limits the search to attack slots.
	uint8 ClaimNearestSlot(int32 Player, const FVector2f& PlayerPosition, const FVector2f& FodderPosition, bool bInnerOnly);
	void ReleaseSlot(int32 Player, uint8 Slot);

	// The first active player within Radius of Position, or INDEX_NONE. A fodder without a slot stops there and waits for one.
	int32 FindWaitPlayer(const FVector2f& Position, TConstArrayView<FVector2f> PlayerPositions, float Radius) const;
	bool IsInnerSlot(uint8 Slot) const { return Slot < NumInnerSlots; }
	FVector2f GetSlotOffset(uint8 Slot) const { return Offsets[Slot]; }
	int32 NumSlots() const { return Offsets.Num(); }

	bool TryTakeToken(int32 Player);
	void ReturnToken(int32 Player);

private:
	struct FPlayer
	{
		// One bit per slot, set when taken
		TBitArray<> Taken;
		int32 TokensInUse = 0;
		bool bActive = false;
	};

	TArray<FVector2f> Offsets;
	int32 NumInnerSlots = 0;
	int32 TokenTotal = 0;
	int32 TokensPerPlayer = 0;
	FPlayer Players[VA_SwarmHorde::MaxPlayers];
};
