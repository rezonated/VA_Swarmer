// Copyright (c) 2026 Vanan Andreas.

#pragma once

#include "CoreMinimal.h"
#include "MassEntityTemplate.h"
#include "MassEntityTypes.h"
#include "MassReplicationTypes.h"
#include "VA_SwarmCorpses.h"
#include "VA_SwarmHistory.h"
#include "VA_SwarmHordeTypes.h"
#include "VA_SwarmRings.h"
#include "VA_SwarmSpatialGrid.h"
#include "VA_SwarmSpawner.h"

class AActor;
class APlayerController;
class FVA_SwarmTargetProvider;
class UVA_FlowFieldSubsystem;

struct FVA_SwarmPlayer
{
	TWeakObjectPtr<APlayerController> Controller;
	FVector Location = FVector::ZeroVector;
	FVector ViewLocation = FVector::ZeroVector;
	FVector ViewForward = FVector::ForwardVector;
	bool bRegistered = false;
	bool bAlive = true;
	bool bHidden = false;
	bool bProtected = false;
};

struct FVA_SwarmElite
{
	TWeakObjectPtr<AActor> Actor;
	FVector2f Position = FVector2f::ZeroVector;
	float Radius = 60.f;
	float HalfHeight = 150.f;
};

struct FVA_SwarmKill
{
	FMassEntityHandle Entity;
	uint32 NetId = 0;
	uint8 HitDirection = 0;
	bool bHeavy = false;
};

// Everything the horde's processors, replication and provider share. Written on the game thread outside Mass processing, or by the processor
// that owns a part, as each comment says.
struct FVA_SwarmHordeState
{
	FVA_SwarmHordeState();
	~FVA_SwarmHordeState();

	// The grid processor's output. Fodder entries come first, then one entry per elite in Elites order.
	FVA_SwarmSpatialGrid Grid;
	TArray<FVector2f> GridPositions;
	TArray<float> GridRadii;
	TArray<FMassEntityHandle> GridEntities;
	TArray<uint32> GridNetIds;
	int32 NumGridFodder = 0;

	// Host. The brain processor and the game thread, both on the game thread.
	FVA_SwarmRings Rings;

	// Host. Fodder rows are Mass entity indices below FodderRows. Elite I is row FodderRows + I.
	FVA_SwarmHistory History;
	int32 FodderRows = 8192;
	double LastSnapshotTime = -1.0;

	// Clients and the host view
	FVA_SwarmCorpses Corpses;

	FVA_SwarmSpawner Spawner;
	TUniquePtr<FVA_SwarmTargetProvider> Provider;
	UVA_FlowFieldSubsystem* FlowField = nullptr;

	// Host players, and their floor positions copied at frame start for the processors
	FVA_SwarmPlayer Players[VA_SwarmHorde::MaxPlayers];
	FVector2f PlayerPositions[VA_SwarmHorde::MaxPlayers];

	// Every player pawn on this machine, for corpses with no record. The local pawn decides near and far on clients.
	TArray<FVector2f> PawnPositions;
	FVector2f LocalPawnPosition = FVector2f::ZeroVector;
	bool bHasLocalPawn = false;

	// Positions copied at frame start
	TArray<FVA_SwarmElite> Elites;

	// Host. Written by the brain processor, broadcast and cleared by the subsystem's tick.
	TArray<FVA_SwarmAttackEvent> AttackEvents;

	// Host. Kills since the last frame start, and the live fodder by network id.
	TArray<FVA_SwarmKill> PendingKills;
	TMap<uint32, FMassEntityHandle> NetIdToEntity;
	TArray<FMassEntityHandle> KillEntities;
	TArray<TArray<FVA_SwarmDeathRecord>> DeathBatches;

	// Host. The client the replication processor last saw at each client handle index. FVA_SwarmReplicationFragment handles at that index
	// belong to its bubble.
	FMassClientHandle ReplicationClients[VA_SwarmHorde::MaxPlayers];

	// Render feed arrays, reused every frame
	TArray<FVector3f> FeedPositions;
	TArray<float> FeedYaws;
	TArray<int32> FeedClips;
	TArray<float> FeedClipStarts;

	// Fodder the render feed draws for the first time this frame, reused every frame
	struct FNewFeedEntry
	{
		FVector3f Position;
		float Yaw;
		int32 Clip;
		float ClipStart;
	};
	TArray<FNewFeedEntry> NewFeed;

	FVector2f ArenaMin = FVector2f::ZeroVector;
	FVector2f ArenaMax = FVector2f::ZeroVector;
	float FloorZ = 0.f;
	float SpawnBudget = 0.f;
	bool bSpawning = true;

	// Clients set it on each replicated agent: the agent net serializer does not send it
	FMassEntityTemplateID FodderTemplateID;

	// Scratch for spawning
	TArray<FVector2f> SpawnPoints;
	TArray<FMassEntityHandle> Spawned;
	TArray<FVA_SwarmSpawner::FView> SpawnViews;
};
