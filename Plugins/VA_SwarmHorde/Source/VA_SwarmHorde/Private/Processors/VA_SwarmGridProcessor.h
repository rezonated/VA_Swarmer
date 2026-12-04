// Copyright (c) 2026 Vanan Andreas.

#pragma once

#include "CoreMinimal.h"
#include "MassEntityQuery.h"
#include "MassProcessor.h"
#include "VA_SwarmGridProcessor.generated.h"

// Host and clients, PrePhysics. Rebuilds the spatial grid from host positions or drawn client positions, then adds the elites.
UCLASS()
class UVA_SwarmGridProcessor : public UMassProcessor
{
	GENERATED_BODY()

public:
	UVA_SwarmGridProcessor();

protected:
	virtual void ConfigureQueries(const TSharedRef<FMassEntityManager>& EntityManager) override;
	virtual void Execute(FMassEntityManager& EntityManager, FMassExecutionContext& Context) override;

	FMassEntityQuery HostQuery;
	FMassEntityQuery ClientQuery;
};
