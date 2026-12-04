// Copyright (c) 2026 Vanan Andreas.

#pragma once

#include "CoreMinimal.h"
#include "MassEntityQuery.h"
#include "MassProcessor.h"
#include "VA_SwarmBrainProcessor.generated.h"

// Host, PrePhysics, game thread. The fodder state machine: slot and token requests, and the range and arc check at the hit moment, which adds an
// attack event. On the game thread because the rings are shared with Game's elites and player flags.
UCLASS()
class UVA_SwarmBrainProcessor : public UMassProcessor
{
	GENERATED_BODY()

public:
	UVA_SwarmBrainProcessor();

protected:
	virtual void ConfigureQueries(const TSharedRef<FMassEntityManager>& EntityManager) override;
	virtual void Execute(FMassEntityManager& EntityManager, FMassExecutionContext& Context) override;

	FMassEntityQuery EntityQuery;
};
