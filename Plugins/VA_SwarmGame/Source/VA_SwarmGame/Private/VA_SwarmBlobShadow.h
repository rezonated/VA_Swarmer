// Copyright (c) 2026 Vanan Andreas.

#pragma once

#include "CoreMinimal.h"

class ACharacter;
class UStaticMeshComponent;

namespace VA_SwarmBlobShadow
{
	// With dynamic shadows off (r.ShadowQuality 0, set for Wasm in Config/Wasm/WasmEngine.ini), puts the dark disc NS_Fodder draws under each
	// fodder under the capsule of Character. Returns null when shadows are on and on a dedicated server. Call it from BeginPlay.
	UStaticMeshComponent* Add(ACharacter& Character);
} // namespace VA_SwarmBlobShadow
