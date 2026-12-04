// Copyright (c) 2026 Vanan Andreas.

#pragma once

#include "CoreMinimal.h"
#include "Math/RandomStream.h"
#include "Subsystems/WorldSubsystem.h"
#include "VA_SwarmElitePool.generated.h"

class AVA_SwarmElite;

// Host, in the arena. Spawns ElitePoolSize dormant elites once, then wakes one every EliteSpawnInterval divided by the living players, while
// fewer than ElitesPerPlayer per living player are active. An elite goes back to the pool after its ragdoll time.
UCLASS()
class VA_SWARMGAME_API UVA_SwarmElitePool : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

private:
	void SpawnPool();

	// A walkable cell far from the living players: the farthest of a few random cells
	bool PickSpawnPoint(FVector& OutFloorLocation);

	UPROPERTY(Transient)
	TArray<TObjectPtr<AVA_SwarmElite>> Pool;

	FRandomStream Random;
	float SpawnTimer = 0.f;
	bool bHost = false;
	bool bPoolSpawned = false;
};
