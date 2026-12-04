// Copyright (c) 2026 Vanan Andreas.

#pragma once

#include "CoreMinimal.h"

// Positions in 2 cm steps as int16, up to 655 m from the arena center, and angles in 1.4 degree steps as bytes. Shared by the replicated
// fodder payload, death records and damage number messages.
namespace VA_SwarmQuantize
{
	inline constexpr double PositionStep = 2.0;

	// Value is in cm from the arena center. Values beyond the range clamp to its ends.
	inline int16 PackPosition(double Value)
	{
		return static_cast<int16>(FMath::Clamp<int64>(FMath::RoundToInt64(Value / PositionStep), MIN_int16, MAX_int16));
	}

	inline double UnpackPosition(int16 Packed)
	{
		return Packed * PositionStep;
	}

	// Any angle in degrees, wrapped to 0 to 255 for 0 to 360 degrees
	inline uint8 PackAngle(double Degrees)
	{
		return static_cast<uint8>(FMath::RoundToInt64(Degrees * (256.0 / 360.0)) & 0xFF);
	}

	// 0 to 358.6 degrees
	inline double UnpackAngle(uint8 Packed)
	{
		return Packed * (360.0 / 256.0);
	}
} // namespace VA_SwarmQuantize
