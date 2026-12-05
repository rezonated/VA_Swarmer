// Copyright (c) 2026 Vanan Andreas.

#pragma once

#include "CoreMinimal.h"

// An actor with an overhead bar, such as a player or an elite. It registers with UVA_SwarmPresentationSubsystem while it is in play.
class IVA_SwarmBarSource
{
public:
	virtual ~IVA_SwarmBarSource() = default;

	// The world point the bar sits above
	virtual FVector GetBarAnchor() const = 0;

	// 0 to 255 of max health
	virtual uint8 GetBarHealth() const = 0;

	// Index of the bar style in the overhead style set
	virtual uint8 GetBarStyle() const = 0;

	// Two whole numbers shown above the bar as "Current / Max", such as health left and the maximum. Returns false to show none.
	virtual bool GetBarNumbers(uint32& OutCurrent, uint32& OutMax) const { return false; }

	// World time of the last hit, for a bar that shows only for VA.Overhead.BarSeconds after a hit. Returns false for a bar that always shows.
	virtual bool GetBarHitTime(float& OutTime) const { return false; }
};
