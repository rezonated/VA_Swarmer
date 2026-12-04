// Copyright (c) 2026 Vanan Andreas.

#pragma once

#include "CoreMinimal.h"
#include "MassEntityQuery.h"
#include "MassProcessor.h"
#include "VA_SwarmHistoryProcessor.generated.h"

// Host, PostPhysics, game thread. Writes a rewind snapshot of every fodder and elite position at the history rate.
UCLASS()
class UVA_SwarmHistoryProcessor : public UMassProcessor
{
	GENERATED_BODY()

public:
	UVA_SwarmHistoryProcessor();

protected:
	virtual void ConfigureQueries(const TSharedRef<FMassEntityManager>& EntityManager) override;
	virtual void Execute(FMassEntityManager& EntityManager, FMassExecutionContext& Context) override;

	FMassEntityQuery EntityQuery;
};
