// Copyright (c) 2026 Vanan Andreas.

#include "Replication/VA_SwarmReplicatedAgent.h"

#include "Engine/World.h"
#include "MassCommonFragments.h"
#include "MassEntityManager.h"
#include "MassEntityView.h"
#include "MassReplicationSubsystem.h"
#include "Net/UnrealNetwork.h"
#include "VA_SwarmBarTypes.h"
#include "VA_SwarmHordeSettings.h"
#include "VA_SwarmHordeState.h"
#include "VA_SwarmHordeSubsystem.h"
#include "VA_SwarmQuantize.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(VA_SwarmReplicatedAgent)

bool FVA_SwarmReplicatedAgent::Pack(const FVector2f& Position, float YawDegrees, EVA_SwarmFodderState InState, uint8 InHealth)
{
	const int16 NewX = VA_SwarmQuantize::PackPosition(Position.X);
	const int16 NewY = VA_SwarmQuantize::PackPosition(Position.Y);
	const uint8 NewYaw = VA_SwarmQuantize::PackAngle(YawDegrees);
	const uint8 NewState = static_cast<uint8>(InState);
	const bool bChanged = NewX != X || NewY != Y || NewYaw != Yaw || NewState != State || InHealth != Health;
	X = NewX;
	Y = NewY;
	Yaw = NewYaw;
	State = NewState;
	Health = InHealth;
	return bChanged;
}

FVector2f FVA_SwarmReplicatedAgent::GetPosition() const
{
	return FVector2f(static_cast<float>(VA_SwarmQuantize::UnpackPosition(X)), static_cast<float>(VA_SwarmQuantize::UnpackPosition(Y)));
}

float FVA_SwarmReplicatedAgent::GetYawDegrees() const
{
	return static_cast<float>(VA_SwarmQuantize::UnpackAngle(Yaw));
}

#if UE_REPLICATION_COMPILE_CLIENT_CODE
namespace VA_SwarmReplication
{
	FVA_SwarmNetSample MakeSample(const FVA_SwarmReplicatedAgent& Agent, float Now)
	{
		FVA_SwarmNetSample Sample;
		Sample.Position = Agent.GetPosition();
		Sample.Yaw = Agent.GetYawDegrees();
		Sample.Time = Now;
		Sample.State = Agent.GetState();
		return Sample;
	}

	// The bar shows the new health. A drop flinches the fodder, which is how clients see hits they did not make.
	void ApplyHealth(const FMassEntityManager& EntityManager, const FMassEntityView& EntityView, uint8 Health, float Now)
	{
		FVA_SwarmBarFragment& Bar = EntityView.GetFragmentData<FVA_SwarmBarFragment>();
		if (Health < Bar.Health)
		{
			Bar.LastHitTime = Now;
			EntityManager.Defer().AddTag<FVA_SwarmBarVisibleTag>(EntityView.GetEntity());
			EntityView.GetFragmentData<FVA_SwarmClientAnimFragment>().FlinchTime = Now;
		}
		Bar.Health = Health;
	}

	void ResetSamples(const FMassEntityView& EntityView, const FVA_SwarmReplicatedAgent& Agent, float Now, float FloorZ)
	{
		FVA_SwarmNetSampleFragment& Samples = EntityView.GetFragmentData<FVA_SwarmNetSampleFragment>();
		Samples = FVA_SwarmNetSampleFragment();
		Samples.AddSample(MakeSample(Agent, Now));
		Samples.AppliedTime = Now;
		const FVector2f Position = Agent.GetPosition();
		FTransform& Transform = EntityView.GetFragmentData<FTransformFragment>().GetMutableTransform();
		Transform.SetLocation(FVector(Position.X, Position.Y, FloorZ));
		Transform.SetRotation(FQuat(FVector::UpVector, FMath::DegreesToRadians(Agent.GetYawDegrees())));
	}

	void ApplyUpdate(const FMassEntityManager& EntityManager, const FMassEntityView& EntityView, const FVA_SwarmReplicatedAgent& Agent, float Now, float FloorZ,
		float SnapSquared)
	{
		const FVector Drawn = EntityView.GetFragmentData<FTransformFragment>().GetTransform().GetLocation();
		const FVector2f Position = Agent.GetPosition();
		if (FVector2f::DistSquared(FVector2f(static_cast<float>(Drawn.X), static_cast<float>(Drawn.Y)), Position) > SnapSquared)
		{
			ResetSamples(EntityView, Agent, Now, FloorZ);
		}
		else
		{
			EntityView.GetFragmentData<FVA_SwarmNetSampleFragment>().AddSample(MakeSample(Agent, Now));
		}
		ApplyHealth(EntityManager, EntityView, Agent.Health, Now);
	}
} // namespace VA_SwarmReplication

void FVA_SwarmClientBubbleHandler::PostReplicatedAdd(const TArrayView<int32> AddedIndices, int32 FinalSize)
{
	UWorld* World = Serializer->GetWorld();
	const UVA_SwarmHordeSubsystem* Horde = World->GetSubsystem<UVA_SwarmHordeSubsystem>();
	const float FloorZ = Horde && Horde->HasState() ? Horde->GetState().FloorZ : 0.f;
	const float Now = World->GetTimeSeconds();
	const float SnapSquared = FMath::Square(UVA_SwarmHordeSettings::Get().SnapDistance);

	auto AddRequirementsForSpawnQuery = [](FMassEntityQuery&) {};
	auto CacheFragmentViewsForSpawnQuery = [](FMassExecutionContext&) {};
	auto SetSpawnedEntityData = [Now, FloorZ](const FMassEntityView& EntityView, const FVA_SwarmReplicatedAgent& Agent, const int32)
	{
		VA_SwarmReplication::ResetSamples(EntityView, Agent, Now, FloorZ);
		EntityView.GetFragmentData<FVA_SwarmBarFragment>().Health = Agent.Health;
		EntityView.GetFragmentData<FVA_SwarmClientAnimFragment>().ClipStartTime = Now;
	};
	const FMassEntityManager& EntityManager = Serializer->GetEntityManagerChecked();
	auto SetModifiedEntityData = [&EntityManager, Now, FloorZ, SnapSquared](const FMassEntityView& EntityView, const FVA_SwarmReplicatedAgent& Agent)
	{
		VA_SwarmReplication::ApplyUpdate(EntityManager, EntityView, Agent, Now, FloorZ, SnapSquared);
	};
	PostReplicatedAddHelper(AddedIndices, AddRequirementsForSpawnQuery, CacheFragmentViewsForSpawnQuery, SetSpawnedEntityData, SetModifiedEntityData);
}

void FVA_SwarmClientBubbleHandler::PostReplicatedChange(const TArrayView<int32> ChangedIndices, int32 FinalSize)
{
	UWorld* World = Serializer->GetWorld();
	const UVA_SwarmHordeSubsystem* Horde = World->GetSubsystem<UVA_SwarmHordeSubsystem>();
	const float FloorZ = Horde && Horde->HasState() ? Horde->GetState().FloorZ : 0.f;
	const float Now = World->GetTimeSeconds();
	const float SnapSquared = FMath::Square(UVA_SwarmHordeSettings::Get().SnapDistance);
	const FMassEntityManager& EntityManager = Serializer->GetEntityManagerChecked();
	auto SetModifiedEntityData = [&EntityManager, Now, FloorZ, SnapSquared](const FMassEntityView& EntityView, const FVA_SwarmReplicatedAgent& Agent)
	{
		VA_SwarmReplication::ApplyUpdate(EntityManager, EntityView, Agent, Now, FloorZ, SnapSquared);
	};
	PostReplicatedChangeHelper(ChangedIndices, SetModifiedEntityData);
}

void FVA_SwarmClientBubbleHandler::PreReplicatedRemove(const TArrayView<int32> RemovedIndices, int32 FinalSize)
{
	UWorld* World = Serializer->GetWorld();
	UVA_SwarmHordeSubsystem* Horde = World ? World->GetSubsystem<UVA_SwarmHordeSubsystem>() : nullptr;
	const UMassReplicationSubsystem* Replication = Serializer->GetReplicationSubsystem();
	if (Horde && Horde->HasState() && Replication)
	{
		// The last drawn position, for a body if no death record comes
		const FMassEntityManager& EntityManager = Serializer->GetEntityManagerChecked();
		const float Now = World->GetTimeSeconds();
		for (const int32 Index : RemovedIndices)
		{
			const FVA_SwarmReplicatedAgent& Agent = (*Agents)[Index].Agent;
			FVector2f Position = Agent.GetPosition();
			const FMassEntityHandle Entity = Replication->FindEntityByNetID(Agent.GetNetID());
			if (EntityManager.IsEntityActive(Entity))
			{
				if (const FTransformFragment* Transform = EntityManager.GetFragmentDataPtr<FTransformFragment>(Entity))
				{
					const FVector Location = Transform->GetTransform().GetLocation();
					Position = FVector2f(static_cast<float>(Location.X), static_cast<float>(Location.Y));
				}
			}
			Horde->GetState().Corpses.AddRemoval(Agent.GetNetID().GetValue(), Position, Now);
		}
	}
	Super::PreReplicatedRemove(RemovedIndices, FinalSize);
}
#endif // UE_REPLICATION_COMPILE_CLIENT_CODE

AVA_SwarmClientBubbleInfo::AVA_SwarmClientBubbleInfo(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer)
{
	Serializers.Add(&AgentSerializer);
}

void AVA_SwarmClientBubbleInfo::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AVA_SwarmClientBubbleInfo, AgentSerializer);
}

void AVA_SwarmClientBubbleInfo::ClientReceiveDeaths_Implementation(const TArray<FVA_SwarmDeathRecord>& Records)
{
	UVA_SwarmHordeSubsystem* Horde = GetWorld() ? GetWorld()->GetSubsystem<UVA_SwarmHordeSubsystem>() : nullptr;
	if (!Horde || !Horde->HasState())
	{
		return;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	for (const FVA_SwarmDeathRecord& Record : Records)
	{
		Horde->GetState().Corpses.AddRecord(Record, Now);
	}
}
