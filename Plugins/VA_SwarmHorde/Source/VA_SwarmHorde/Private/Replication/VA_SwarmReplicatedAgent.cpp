// Copyright (c) 2026 Vanan Andreas.

#include "Replication/VA_SwarmReplicatedAgent.h"

#include "Engine/World.h"
#include "MassCommonFragments.h"
#include "MassEntityManager.h"
#include "MassEntityView.h"
#include "MassReplicationSubsystem.h"
#include "Net/UnrealNetwork.h"
#include "ProfilingDebugging/CsvProfiler.h"
#include "VA_SwarmBarTypes.h"
#include "VA_SwarmHordeSettings.h"
#include "VA_SwarmHordeState.h"
#include "VA_SwarmHordeSubsystem.h"
#include "VA_SwarmQuantize.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(VA_SwarmReplicatedAgent)

DEFINE_LOG_CATEGORY_STATIC(LogVA_SwarmReplication, Log, All);

// Fodder updates a client received. S3 divides the host's Iris bytes for the block carriers by this count.
CSV_DEFINE_CATEGORY(VA_SwarmNet, true);

bool FVA_SwarmReplicatedAgent::Pack(const FVector2f& Position, float YawDegrees, EVA_SwarmFodderState InState, uint8 InHealth, uint8 InClip)
{
	const int16 NewX = VA_SwarmQuantize::PackPosition(Position.X);
	const int16 NewY = VA_SwarmQuantize::PackPosition(Position.Y);
	const uint8 NewYaw = VA_SwarmQuantize::PackAngle(YawDegrees);
	const uint8 NewState = static_cast<uint8>(InState);
	const bool bChanged = NewX != X || NewY != Y || NewYaw != Yaw || NewState != State || InHealth != Health || InClip != Clip;
	X = NewX;
	Y = NewY;
	Yaw = NewYaw;
	State = NewState;
	Health = InHealth;
	Clip = InClip;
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

bool VA_SwarmReplication::NeedsSend(const FVA_SwarmReplicatedAgent& Sent, const double LastSendTime, const FVA_SwarmReplicatedAgent& Current, const double Now,
	const float DistanceSquared, const FBands& Bands)
{
	if (Current.State != Sent.State)
	{
		return true;
	}
	double Interval = Bands.FarInterval;
	if (DistanceSquared < Bands.NearSquared)
	{
		Interval = Bands.NearInterval;
	}
	else if (DistanceSquared < Bands.MiddleSquared)
	{
		Interval = Bands.MiddleInterval;
	}
	return Now - LastSendTime >= Interval && !Current.HasSameFields(Sent);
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
		Sample.Clip = Agent.Clip;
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
	UVA_SwarmHordeSubsystem* Horde = World->GetSubsystem<UVA_SwarmHordeSubsystem>();
	const float FloorZ = Horde && Horde->HasState() ? Horde->GetState().FloorZ : 0.f;
	const float Now = World->GetTimeSeconds();
	const float SnapSquared = FMath::Square(UVA_SwarmHordeSettings::Get().SnapDistance);

	// The net serializer does not send the template ID. Every fodder has the one the horde built.
	const FMassEntityTemplateID TemplateID = Horde && Horde->HasState() ? Horde->GetState().FodderTemplateID : FMassEntityTemplateID();
	for (const int32 Index : AddedIndices)
	{
		(*Agents)[Index].Agent.SetTemplateID(TemplateID);
		if (Horde && Horde->HasState())
		{
			// After a lost update the client can remove a moved fodder and get it back later under a newer ID. It is alive: no body.
			Horde->GetState().Corpses.CancelRemoval((*Agents)[Index].Agent.GetNetID().GetValue());
		}
	}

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
	RemovePending(FinalSize);
	CSV_CUSTOM_STAT(VA_SwarmNet, FodderUpdates, AddedIndices.Num(), ECsvCustomStatOp::Accumulate);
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
	CSV_CUSTOM_STAT(VA_SwarmNet, FodderUpdates, ChangedIndices.Num(), ECsvCustomStatOp::Accumulate);
}

void FVA_SwarmClientBubbleHandler::PreReplicatedRemove(const TArrayView<int32> RemovedIndices, int32 FinalSize)
{
	// Iris calls PostReplicatedAdd next and deletes the removed items after both. A fodder the host moved to another slot comes back in the same
	// update under a newer ID: its add updates the entity it has, and its old removal then finds the newer ID and keeps the entity.
	PendingRemovals.Append(RemovedIndices.GetData(), RemovedIndices.Num());
}

void FVA_SwarmClientBubbleHandler::RemovePending(const int32 FinalSize)
{
	if (PendingRemovals.IsEmpty())
	{
		return;
	}
	UWorld* World = Serializer->GetWorld();
	UVA_SwarmHordeSubsystem* Horde = World ? World->GetSubsystem<UVA_SwarmHordeSubsystem>() : nullptr;
	const UMassReplicationSubsystem* Replication = Serializer->GetReplicationSubsystem();
	if (Horde && Horde->HasState() && Replication)
	{
		// The last drawn position, for a body if no death record comes
		const FMassEntityManager& EntityManager = Serializer->GetEntityManagerChecked();
		const float Now = World->GetTimeSeconds();
		for (const int32 Index : PendingRemovals)
		{
			const FVA_SwarmFastArrayItem& Item = (*Agents)[Index];
			const FMassReplicationEntityInfo* Info = Replication->FindMassEntityInfo(Item.Agent.GetNetID());
			// Only a removal that ResetEntityIfValid acts on. Under a newer ID the fodder lives on.
			if (!Info || !Info->Entity.IsSet() || Info->ReplicationID != Item.ReplicationID)
			{
				continue;
			}
			FVector2f Position = Item.Agent.GetPosition();
			float Yaw = Item.Agent.GetYawDegrees();
			if (const FTransformFragment* Transform = EntityManager.GetFragmentDataPtr<FTransformFragment>(Info->Entity))
			{
				const FVector Location = Transform->GetTransform().GetLocation();
				Position = FVector2f(static_cast<float>(Location.X), static_cast<float>(Location.Y));
				Yaw = static_cast<float>(Transform->GetTransform().GetRotation().Rotator().Yaw);
			}
			const FVA_SwarmClientAnimFragment* Anim = EntityManager.GetFragmentDataPtr<FVA_SwarmClientAnimFragment>(Info->Entity);
			Horde->GetState().Corpses.AddRemoval(
				Item.Agent.GetNetID().GetValue(), Position, Now, Yaw, Anim ? Anim->Clip : VA_SwarmClip::Idle, Anim ? Anim->ClipStartTime : Now);
		}
	}
	Super::PreReplicatedRemove(PendingRemovals, FinalSize);
	PendingRemovals.Reset();
}
#endif // UE_REPLICATION_COMPILE_CLIENT_CODE

namespace VA_SwarmBlocks
{
	// A handle keeps the block's own handle index in its low bits and the block in the bits above
	constexpr int32 Shift = 6;
	constexpr int32 LocalMask = (1 << Shift) - 1;
	static_assert(AVA_SwarmClientBubbleInfo::BlockSize <= LocalMask, "A block's handle indexes must fit below Shift");
	static_assert((AVA_SwarmClientBubbleInfo::MaxBlocks << Shift) - 1 <= MAX_int16, "Handle indexes are int16");
} // namespace VA_SwarmBlocks

AVA_SwarmBlockCarrier::AVA_SwarmBlockCarrier(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer)
{
	// Each poll sends what changed since the last one, so frequent polls keep the batch under a packet
	SetNetUpdateFrequency(60.f);
	Serializers.Add(&Block);
}

void AVA_SwarmBlockCarrier::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AVA_SwarmBlockCarrier, Block);
}

#if UE_REPLICATION_COMPILE_SERVER_CODE
void FVA_SwarmClientBubbleHandler::RemoveAgentAndRenumber(const FMassReplicatedAgentHandle Handle, int32& InOutLastReplicationID)
{
	const int32 Slot = AgentLookupArray[Handle.GetIndex()].AgentsIdx;
	RemoveAgentChecked(Handle);
	if (Slot < Agents->Num())
	{
		// The last agent moved into Slot. Iris resends only the lost parts of an update, so after a loss the client can get the shorter array
		// before the moved slot, remove the moved agent, and add it again when the slot comes. The client accepts that second add only with a
		// newer ID.
		FVA_SwarmFastArrayItem& Moved = (*Agents)[Slot];
		Moved.ReplicationID = INDEX_NONE;
		Serializer->IDCounter = InOutLastReplicationID;
		Serializer->MarkItemDirty(Moved);
		InOutLastReplicationID = Serializer->IDCounter;
	}
}
#endif // UE_REPLICATION_COMPILE_SERVER_CODE

FMassReplicatedAgentHandle AVA_SwarmClientBubbleInfo::AddAgent(const FMassClientHandle Client, const FMassEntityHandle Entity, FVA_SwarmReplicatedAgent& Agent)
{
	for (int32 Block = FirstOpenBlock; Block < MaxBlocks; ++Block)
	{
		if (Block == Carriers.Num())
		{
			FActorSpawnParameters Params;
			Params.Owner = GetOwner();
			Params.ObjectFlags |= RF_Transient;
			AVA_SwarmBlockCarrier* Carrier = GetWorld()->SpawnActor<AVA_SwarmBlockCarrier>(Params);
			if (!Carrier)
			{
				return FMassReplicatedAgentHandle();
			}
			Carrier->SetClientHandle(Client);
			Carriers.Add(Carrier);
		}

		FVA_SwarmClientBubbleHandler& Bubble = GetBlock(Block);
		if (Bubble.Num() < BlockSize)
		{
			FirstOpenBlock = Block;
			// The client keeps one entity record per network ID across all blocks, and expects a fodder added again to have a higher
			// replication ID. Each fast array counts its own IDs, so the blocks share one counter.
			// A fodder stays in one block until it dies, and network IDs are not reused. If fodder ever leave a client's relevance and come
			// back, one could land in another block within 5 s of its removal, and the first block's AgentsRemoveDataMap timer would clear
			// the record of the live fodder (each Mass client handler keeps its own map).
			FVA_SwarmClientBubbleSerializer& Serializer = Carriers[Block]->GetSerializer();
			Serializer.IDCounter = LastReplicationID;
			// Freed handle indexes are reused first, so a block of at most BlockSize agents gives indexes below BlockSize
			FMassReplicatedAgentHandle Handle = Bubble.AddAgent(Entity, Agent);
			LastReplicationID = Serializer.IDCounter;
			check(Handle.GetIndex() <= VA_SwarmBlocks::LocalMask);
			Handle.SetIndex(static_cast<int16>((Block << VA_SwarmBlocks::Shift) | Handle.GetIndex()));
			return Handle;
		}
	}
	FirstOpenBlock = MaxBlocks;
	UE_CLOG(!bWarnedFull, LogVA_SwarmReplication, Warning, TEXT("%s: all %d blocks are full, fodder past %d do not replicate to this client"), *GetName(),
		MaxBlocks, MaxBlocks * BlockSize);
	bWarnedFull = true;
	return FMassReplicatedAgentHandle();
}

FVA_SwarmClientBubbleHandler& AVA_SwarmClientBubbleInfo::GetBlock(const int32 Block)
{
	return Carriers[Block]->GetBlock();
}

FVA_SwarmClientBubbleHandler& AVA_SwarmClientBubbleInfo::FindBlock(FMassReplicatedAgentHandle& InOutHandle)
{
	const int32 Block = InOutHandle.GetIndex() >> VA_SwarmBlocks::Shift;
	InOutHandle.SetIndex(static_cast<int16>(InOutHandle.GetIndex() & VA_SwarmBlocks::LocalMask));
	return GetBlock(Block);
}

FVA_SwarmFastArrayItem& AVA_SwarmClientBubbleInfo::GetAgentItem(FMassReplicatedAgentHandle Handle)
{
	return FindBlock(Handle).GetAgentItem(Handle);
}

void AVA_SwarmClientBubbleInfo::MarkAgentDirty(FMassReplicatedAgentHandle Handle, FVA_SwarmFastArrayItem& Item)
{
	FindBlock(Handle).MarkItemDirty(Item);
}

void AVA_SwarmClientBubbleInfo::RemoveAgent(FMassReplicatedAgentHandle Handle)
{
	FirstOpenBlock = FMath::Min(FirstOpenBlock, Handle.GetIndex() >> VA_SwarmBlocks::Shift);
	FindBlock(Handle).RemoveAgentAndRenumber(Handle, LastReplicationID);
}

void AVA_SwarmClientBubbleInfo::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// The carriers go with the client's bubble. A world tear down destroys them itself.
	if (EndPlayReason == EEndPlayReason::Destroyed)
	{
		for (AVA_SwarmBlockCarrier* Carrier : Carriers)
		{
			if (IsValid(Carrier))
			{
				Carrier->Destroy();
			}
		}
	}
	Carriers.Reset();
	Super::EndPlay(EndPlayReason);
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
