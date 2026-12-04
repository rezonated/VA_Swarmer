// Copyright (c) 2026 Vanan Andreas.

#pragma once

#include "CoreMinimal.h"
#include "MassReplicationProcessor.h"
#include "VA_SwarmReplicator.generated.h"

// Host: writes fodder into each client's bubble. A fodder is marked dirty when its distance band's timer is due and its packed state changed,
// or at once when its state changes. A connection gets at most LateJoinAddsPerFrame new fodder per frame.
UCLASS()
class UVA_SwarmReplicator : public UMassReplicatorBase
{
	GENERATED_BODY()

public:
	virtual void AddRequirements(FMassEntityQuery& EntityQuery) override;
	virtual void ProcessClientReplication(FMassExecutionContext& Context, FMassReplicationContext& ReplicationContext) override;

private:
	// Adds per client index in the frame AddsFrame
	TArray<int32> AddsThisFrame;
	uint64 AddsFrame = 0;
};
