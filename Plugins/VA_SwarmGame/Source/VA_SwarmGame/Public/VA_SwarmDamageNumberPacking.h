// Copyright (c) 2026 Vanan Andreas.

#pragma once

#include "CoreMinimal.h"
#include "VA_SwarmPresentationSubsystem.h"

// Damage numbers as 7 bytes each for the client RPC: X and Y as VA_SwarmQuantize positions, the amount rounded up to a uint16, and the
// flags. Z is not sent: the receiver puts every number at one height.
namespace VA_SwarmDamageNumberPacking
{
	inline constexpr int32 BytesPerNumber = 7;

	// Appends the first MaxNumbers of Numbers to Out and returns how many it packed
	VA_SWARMGAME_API int32 Pack(TConstArrayView<FVA_SwarmDamageNumber> Numbers, int32 MaxNumbers, TArray<uint8>& Out);

	// Appends one number per 7 bytes of Bytes to Out, at height Z
	VA_SWARMGAME_API void Unpack(TConstArrayView<uint8> Bytes, float Z, TArray<FVA_SwarmDamageNumber>& Out);
} // namespace VA_SwarmDamageNumberPacking
