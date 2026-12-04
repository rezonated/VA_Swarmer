// Copyright (c) 2026 Vanan Andreas.

#pragma once

#include "CoreMinimal.h"
#include "MassEntityQuery.h"
#include "MassProcessor.h"
#include "VA_SwarmClientSmoothingProcessor.generated.h"

// Clients, PrePhysics, parallel. Draws near fodder 50 ms behind their samples and far fodder extrapolated from the newest sample, fades out the
// jump a new sample makes, and writes FTransformFragment.
UCLASS()
class UVA_SwarmClientSmoothingProcessor : public UMassProcessor
{
	GENERATED_BODY()

public:
	UVA_SwarmClientSmoothingProcessor();

protected:
	virtual void ConfigureQueries(const TSharedRef<FMassEntityManager>& EntityManager) override;
	virtual void Execute(FMassEntityManager& EntityManager, FMassExecutionContext& Context) override;

	FMassEntityQuery EntityQuery;
};
