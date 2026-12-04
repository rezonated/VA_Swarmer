// Copyright (c) 2026 Vanan Andreas.

#include "Elites/VA_SwarmElitePool.h"

#include "Elites/VA_SwarmElite.h"
#include "Engine/World.h"
#include "VA_FlowFieldSubsystem.h"
#include "VA_SwarmGameMode.h"
#include "VA_SwarmGameSettings.h"
#include "VA_SwarmGameState.h"
#include "VA_SwarmPlayerState.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(VA_SwarmElitePool)

namespace VA_SwarmElitePoolPrivate
{
	constexpr int32 SpawnPointTries = 16;
}

bool UVA_SwarmElitePool::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UVA_SwarmElitePool::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	bHost = InWorld.GetNetMode() != NM_Client && InWorld.GetAuthGameMode<AVA_SwarmGameMode>() != nullptr;
	Random.Initialize(4321);
}

TStatId UVA_SwarmElitePool::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UVA_SwarmElitePool, STATGROUP_Tickables);
}

void UVA_SwarmElitePool::SpawnPool()
{
	bPoolSpawned = true;
	const UVA_SwarmGameSettings& Settings = UVA_SwarmGameSettings::Get();
	UClass* Class = Settings.EliteClass.LoadSynchronous();
	if (!Class)
	{
		Class = AVA_SwarmElite::StaticClass();
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	for (int32 Index = 0; Index < Settings.ElitePoolSize; ++Index)
	{
		// Dormant elites wait far below the arena
		const FVector Parking(Index * 500.0, 0.0, -100000.0);
		if (AVA_SwarmElite* Elite = GetWorld()->SpawnActor<AVA_SwarmElite>(Class, Parking, FRotator::ZeroRotator, Params))
		{
			Pool.Add(Elite);
		}
	}
}

void UVA_SwarmElitePool::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (!bHost)
	{
		return;
	}
	if (!bPoolSpawned)
	{
		SpawnPool();
	}
	const AVA_SwarmGameState* SwarmState = GetWorld()->GetGameState<AVA_SwarmGameState>();
	const int32 Living = SwarmState ? SwarmState->GetLivingPlayers() : 0;
	if (!SwarmState || SwarmState->GetPhase() != EVA_SwarmMatchPhase::Playing || Living <= 0)
	{
		return;
	}

	const UVA_SwarmGameSettings& Settings = UVA_SwarmGameSettings::Get();
	const float Interval = Settings.EliteSpawnInterval / Living;
	SpawnTimer = FMath::Min(SpawnTimer + DeltaTime, Interval);
	if (SpawnTimer < Interval)
	{
		return;
	}
	int32 Active = 0;
	AVA_SwarmElite* Idle = nullptr;
	for (AVA_SwarmElite* Elite : Pool)
	{
		if (Elite && Elite->IsActive())
		{
			++Active;
		}
		else if (Elite && !Idle)
		{
			Idle = Elite;
		}
	}
	FVector Location;
	if (Idle && Active < Settings.ElitesPerPlayer * Living && PickSpawnPoint(Location))
	{
		Idle->Activate(Location);
		SpawnTimer = 0.f;
	}
}

bool UVA_SwarmElitePool::PickSpawnPoint(FVector& OutFloorLocation)
{
	const UVA_FlowFieldSubsystem* FlowField = GetWorld()->GetSubsystem<UVA_FlowFieldSubsystem>();
	const AVA_SwarmGameState* SwarmState = GetWorld()->GetGameState<AVA_SwarmGameState>();
	if (!FlowField || !SwarmState || FlowField->GetGrid().NumCells() == 0)
	{
		return false;
	}
	const FVA_FlowFieldGrid& Grid = FlowField->GetGrid();
	double BestDistanceSquared = -1.0;
	for (int32 Try = 0; Try < VA_SwarmElitePoolPrivate::SpawnPointTries; ++Try)
	{
		const int32 Cell = Random.RandRange(0, Grid.NumCells() - 1);
		if (!Grid.Walkable[Cell])
		{
			continue;
		}
		const FVector Center = Grid.GetCellCenter(Cell);
		double NearestSquared = MAX_dbl;
		for (const APlayerState* State : SwarmState->PlayerArray)
		{
			const AVA_SwarmPlayerState* Player = Cast<AVA_SwarmPlayerState>(State);
			if (Player && !Player->IsDead() && Player->GetPawn())
			{
				NearestSquared = FMath::Min(NearestSquared, FVector::DistSquared2D(Player->GetPawn()->GetActorLocation(), Center));
			}
		}
		if (NearestSquared > BestDistanceSquared)
		{
			BestDistanceSquared = NearestSquared;
			OutFloorLocation = Center;
		}
	}
	return BestDistanceSquared >= 0.0;
}
