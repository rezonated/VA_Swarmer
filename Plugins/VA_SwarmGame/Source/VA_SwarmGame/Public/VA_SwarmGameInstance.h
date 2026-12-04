// Copyright (c) 2026 Vanan Andreas.

#pragma once

#include "CoreMinimal.h"
#include "Engine/GameInstance.h"

#include "VA_SwarmGameInstance.generated.h"

/**
 * The game instance. Shipping game builds ignore a map on the command line (GameInstance.cpp,
 * UE_ALLOW_MAP_OVERRIDE_IN_SHIPPING), so after the default map loads, -SwarmHost opens the server default map with ?listen
 * and -SwarmJoin=<address> joins a host.
 */
UCLASS()
class VA_SWARMGAME_API UVA_SwarmGameInstance : public UGameInstance
{
	GENERATED_BODY()

protected:
	virtual void OnStart() override;
};
