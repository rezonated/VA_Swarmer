// Copyright (c) 2026 Vanan Andreas.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "VA_SwarmHordeSettings.generated.h"

class UNiagaraSystem;

// Horde tuning, in Game config. Distances in cm, times in seconds.
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "VA Swarm Horde"))
class VA_SWARMHORDE_API UVA_SwarmHordeSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UVA_SwarmHordeSettings();

	static const UVA_SwarmHordeSettings& Get() { return *GetDefault<UVA_SwarmHordeSettings>(); }

	// Side of the square arena, centered on the world origin
	UPROPERTY(Config, EditAnywhere, Category = "Arena")
	float ArenaSize = 12000.f;

	// Cell of the spatial grid that separation and the target provider read
	UPROPERTY(Config, EditAnywhere, Category = "Arena")
	float GridCellSize = 200.f;

	UPROPERTY(Config, EditAnywhere, Category = "Arena")
	float FlowCellSize = 100.f;

	UPROPERTY(Config, EditAnywhere, Category = "Fodder")
	float FodderSpeed = 450.f;

	UPROPERTY(Config, EditAnywhere, Category = "Fodder")
	float FodderRadius = 35.f;

	// Half height of the capsule hits test against
	UPROPERTY(Config, EditAnywhere, Category = "Fodder")
	float FodderHalfHeight = 90.f;

	UPROPERTY(Config, EditAnywhere, Category = "Fodder")
	float SeparationRadius = 80.f;

	UPROPERTY(Config, EditAnywhere, Category = "Fodder")
	float FodderHealth = 100.f;

	// A fodder this close to its target leaves the flow field for a ring slot
	UPROPERTY(Config, EditAnywhere, Category = "Slots")
	float SlotCaptureDistance = 500.f;

	// Slots per ring, innermost first. The innermost ring holds the attack slots.
	UPROPERTY(Config, EditAnywhere, Category = "Slots")
	TArray<int32> RingSlotCounts;

	UPROPERTY(Config, EditAnywhere, Category = "Slots")
	TArray<float> RingRadii;

	// Split evenly among the players that hand out tokens
	UPROPERTY(Config, EditAnywhere, Category = "Attacks")
	int32 TokenTotal = 12;

	UPROPERTY(Config, EditAnywhere, Category = "Attacks")
	float WindupSeconds = 0.5f;

	UPROPERTY(Config, EditAnywhere, Category = "Attacks")
	float AttackRange = 180.f;

	// Full angle of the arc in front of the fodder, in degrees
	UPROPERTY(Config, EditAnywhere, Category = "Attacks")
	float AttackArc = 90.f;

	UPROPERTY(Config, EditAnywhere, Category = "Attacks")
	float RecoverSeconds = 1.f;

	UPROPERTY(Config, EditAnywhere, Category = "Attacks")
	float TokenCooldownSeconds = 0.5f;

	UPROPERTY(Config, EditAnywhere, Category = "Replication")
	float NearDistance = 1500.f;

	UPROPERTY(Config, EditAnywhere, Category = "Replication")
	float MiddleDistance = 3000.f;

	UPROPERTY(Config, EditAnywhere, Category = "Replication")
	float NearRate = 20.f;

	UPROPERTY(Config, EditAnywhere, Category = "Replication")
	float MiddleRate = 5.f;

	UPROPERTY(Config, EditAnywhere, Category = "Replication")
	float FarRate = 2.f;

	// Clients draw near fodder this far behind their newest samples
	UPROPERTY(Config, EditAnywhere, Category = "Replication")
	float InterpolationDelay = 0.05f;

	UPROPERTY(Config, EditAnywhere, Category = "Replication")
	float ExtrapolationCap = 0.35f;

	// A jump longer than this between updates is a teleport, not motion
	UPROPERTY(Config, EditAnywhere, Category = "Replication")
	float SnapDistance = 300.f;

	// New fodder a new connection gets per frame
	UPROPERTY(Config, EditAnywhere, Category = "Replication")
	int32 LateJoinAddsPerFrame = 300;

	UPROPERTY(Config, EditAnywhere, Category = "Rewind")
	float HistoryRate = 30.f;

	UPROPERTY(Config, EditAnywhere, Category = "Rewind")
	int32 HistorySnapshots = 10;

	UPROPERTY(Config, EditAnywhere, Category = "Rewind")
	float RewindCap = 0.25f;

	// How long a client waits for the death record of a removed fodder
	UPROPERTY(Config, EditAnywhere, Category = "Deaths")
	float DeathRecordWait = 0.5f;

	UPROPERTY(Config, EditAnywhere, Category = "Deaths")
	int32 CorpseCap = 1024;

	UPROPERTY(Config, EditAnywhere, Category = "Deaths")
	float CorpseLife = 4.f;

	UPROPERTY(Config, EditAnywhere, Category = "Spawning")
	int32 SpawnBatch = 50;

	// Spawns per second for each living player, until VA.Swarm.MaxFodder fodder are alive
	UPROPERTY(Config, EditAnywhere, Category = "Spawning")
	float SpawnRatePerPlayer = 200.f;

	UPROPERTY(Config, EditAnywhere, Category = "Spawning")
	int32 SpawnSeed = 1234;

	UPROPERTY(Config, EditAnywhere, Category = "Rendering")
	TSoftObjectPtr<UNiagaraSystem> FodderSystem;
};
