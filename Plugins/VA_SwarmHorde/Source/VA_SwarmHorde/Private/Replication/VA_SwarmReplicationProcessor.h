// Copyright (c) 2026 Vanan Andreas.

#pragma once

#include "CoreMinimal.h"
#include "MassEntityQuery.h"
#include "MassProcessor.h"
#include "MassReplicationTypes.h"
#include "Replication/VA_SwarmReplicatedAgent.h"
#include "VA_SwarmReplicationProcessor.generated.h"

class AVA_SwarmClientBubbleInfo;

// Host, PostPhysics. Writes the fodder into each client's bubble in place of the engine's UMassReplicationProcessor, which DefaultMass.ini turns
// off. That one sorts every entity handle into collections for each client in turn on the game thread: 13.75 ms a frame at 5,500 fodder with 3
// clients. Every fodder goes to every client, so this packs each fodder once, picks each client's adds and updates on a worker thread per client,
// and applies them on the game thread, where block carrier spawns and fast array dirty marks have to happen.
// A client gets a fodder again at once when its state changes, otherwise when its distance band's interval has passed and a packed field
// changed. A client gets at most LateJoinAddsPerFrame new fodder per frame.
UCLASS()
class UVA_SwarmReplicationProcessor : public UMassProcessor
{
	GENERATED_BODY()

public:
	UVA_SwarmReplicationProcessor();

protected:
	virtual void ConfigureQueries(const TSharedRef<FMassEntityManager>& EntityManager) override;
	virtual void Execute(FMassEntityManager& EntityManager, FMassExecutionContext& Context) override;

private:
	// On its own cache line: each client's worker thread appends to its own arrays
	struct alignas(PLATFORM_CACHE_LINE_SIZE) FClient
	{
		AVA_SwarmClientBubbleInfo* Bubble = nullptr;
		// The pawn position, kept while the client has no pawn
		FVector2f Viewer = FVector2f::ZeroVector;
		// This frame's rows to update and to add, reused every frame
		TArray<int32> Updates;
		TArray<int32> Adds;
	};

	FMassEntityQuery EntityQuery;

	// This frame's fodder by row, reused every frame
	TArray<FMassEntityHandle> Entities;
	TArray<FVA_SwarmReplicatedAgent> Agents;
	TArray<FVector2f> Positions;
	TArray<FVA_SwarmReplicationFragment*> Fragments;

	// By client handle index
	TArray<FClient> Clients;
	TArray<int32, TInlineAllocator<VA_SwarmReplication::MaxClients>> ActiveSlots;
	bool bWarnedSlots = false;
};
