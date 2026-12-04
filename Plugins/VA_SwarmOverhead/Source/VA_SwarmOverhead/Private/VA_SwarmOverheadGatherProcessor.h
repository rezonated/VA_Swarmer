// Copyright (c) 2026 Vanan Andreas.

#pragma once

#include "CoreMinimal.h"
#include "MassEntityQuery.h"
#include "MassProcessor.h"
#include "VA_SwarmOverheadGatherProcessor.generated.h"

// Host and clients, frame end. Walks only the fodder with the bar-visible tag: removes the tag when the bar time ends, steps the delayed
// health down, and writes the rest to the overhead subsystem's fodder bars.
UCLASS()
class UVA_SwarmOverheadGatherProcessor : public UMassProcessor
{
	GENERATED_BODY()

public:
	UVA_SwarmOverheadGatherProcessor();

protected:
	virtual void ConfigureQueries(const TSharedRef<FMassEntityManager>& EntityManager) override;
	virtual void Execute(FMassEntityManager& EntityManager, FMassExecutionContext& Context) override;

	FMassEntityQuery VisibleQuery;
};
