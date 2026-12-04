// Copyright (c) 2026 Vanan Andreas.

#pragma once

#include "CoreMinimal.h"

class UObject;
class UWorld;

namespace VA_SwarmListenHostFix
{
	// A map opened with ?listen runs InitWorld before Listen, so the world reports standalone while Mass builds its observers, and the
	// server-only UMassReplicationEntityDestructionObserver is left out. Without it, destroyed fodder stay in the client bubbles. Adds it back.
	void Apply(UWorld& World, UObject& Outer);
} // namespace VA_SwarmListenHostFix
