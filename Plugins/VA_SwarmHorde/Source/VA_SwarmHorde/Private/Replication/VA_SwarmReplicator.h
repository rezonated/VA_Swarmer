// Copyright (c) 2026 Vanan Andreas.

#pragma once

#include "CoreMinimal.h"
#include "MassReplicationProcessor.h"
#include "VA_SwarmReplicator.generated.h"

// The replication trait needs a replicator class. UVA_SwarmReplicationProcessor writes the fodder into the client bubbles in place of the
// engine's replication processor, so nothing calls this one.
UCLASS()
class UVA_SwarmReplicator : public UMassReplicatorBase
{
	GENERATED_BODY()

public:
	virtual void AddRequirements(FMassEntityQuery& EntityQuery) override {}
	virtual void ProcessClientReplication(FMassExecutionContext& Context, FMassReplicationContext& ReplicationContext) override {}
};
