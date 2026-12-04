// Copyright (c) 2026 Vanan Andreas.

#pragma once

#include "CoreMinimal.h"
#include "MassEntityQuery.h"
#include "MassProcessor.h"
#include "VA_SwarmRenderFeedProcessor.generated.h"

// Host and clients, FrameEnd, game thread. Writes position, yaw, clip and clip start time of every drawn fodder and corpse into flat arrays and
// hands them to the fodder Niagara component through the array data interface.
UCLASS()
class UVA_SwarmRenderFeedProcessor : public UMassProcessor
{
	GENERATED_BODY()

public:
	UVA_SwarmRenderFeedProcessor();

protected:
	virtual void ConfigureQueries(const TSharedRef<FMassEntityManager>& EntityManager) override;
	virtual void Execute(FMassEntityManager& EntityManager, FMassExecutionContext& Context) override;

	FMassEntityQuery HostQuery;
	FMassEntityQuery ClientQuery;
};
