// Copyright (c) 2026 Vanan Andreas.

#include "Replication/VA_SwarmListenHostFix.h"

#include "Engine/World.h"
#include "MassEntitySubsystem.h"
#include "MassObserverManager.h"
#include "MassReplicationProcessor.h"

void VA_SwarmListenHostFix::Apply(UWorld& World, UObject& Outer)
{
	UMassEntitySubsystem* EntitySubsystem = World.GetSubsystem<UMassEntitySubsystem>();
	if (!EntitySubsystem)
	{
		return;
	}
	FMassEntityManager& EntityManager = EntitySubsystem->GetMutableEntityManager();
	EntityManager.GetObserverManager().AddObserverInstance(NewObject<UMassReplicationEntityDestructionObserver>(&Outer));
	UE_LOG(LogTemp, Display, TEXT("Horde: added UMassReplicationEntityDestructionObserver for the listen host"));
}
