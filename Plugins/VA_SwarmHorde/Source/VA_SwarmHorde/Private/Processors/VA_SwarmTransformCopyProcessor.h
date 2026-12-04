// Copyright (c) 2026 Vanan Andreas.

#pragma once

#include "CoreMinimal.h"
#include "MassEntityQuery.h"
#include "MassProcessor.h"
#include "VA_SwarmTransformCopyProcessor.generated.h"

// Host, PrePhysics, parallel. Writes the 2D position and the facing into FTransformFragment once per frame for Mass LOD, replication and the
// host view. Moving fodder face their velocity, standing ones their player, and the windup and attack keep the yaw they began with.
UCLASS()
class UVA_SwarmTransformCopyProcessor : public UMassProcessor
{
	GENERATED_BODY()

public:
	UVA_SwarmTransformCopyProcessor();

protected:
	virtual void ConfigureQueries(const TSharedRef<FMassEntityManager>& EntityManager) override;
	virtual void Execute(FMassEntityManager& EntityManager, FMassExecutionContext& Context) override;

	FMassEntityQuery EntityQuery;
};
