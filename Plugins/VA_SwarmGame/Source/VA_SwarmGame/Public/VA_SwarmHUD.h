// Copyright (c) 2026 Vanan Andreas.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "VA_SwarmHUD.generated.h"

// Text lines for the match: health, the respawn countdown, game over, the quit confirmation, the fodder count, and the last network failure
UCLASS()
class VA_SWARMGAME_API AVA_SwarmHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;
};
