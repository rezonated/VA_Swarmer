// Copyright (c) 2026 Vanan Andreas.

#pragma once

#include "CoreMinimal.h"
#include "MassEntityQuery.h"
#include "MassProcessor.h"
#include "VA_SwarmSteeringProcessor.generated.h"

// Host, PrePhysics, parallel over chunks. Moving fodder follow the flow field or seek their ring slot and keep apart from grid neighbors.
// Standing fodder stop. Reads only the grid, the flow field and its own fragments.
UCLASS()
class UVA_SwarmSteeringProcessor : public UMassProcessor
{
	GENERATED_BODY()

public:
	UVA_SwarmSteeringProcessor();

protected:
	virtual void ConfigureQueries(const TSharedRef<FMassEntityManager>& EntityManager) override;
	virtual void Execute(FMassEntityManager& EntityManager, FMassExecutionContext& Context) override;

	FMassEntityQuery EntityQuery;
};
