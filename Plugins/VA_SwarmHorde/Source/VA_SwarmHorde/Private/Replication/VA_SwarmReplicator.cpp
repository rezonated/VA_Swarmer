// Copyright (c) 2026 Vanan Andreas.

#include "Replication/VA_SwarmReplicator.h"

#include "Engine/World.h"
#include "MassExecutionContext.h"
#include "Replication/VA_SwarmReplicatedAgent.h"
#include "VA_SwarmBarTypes.h"
#include "VA_SwarmHordeSettings.h"
#include "VA_SwarmHordeTypes.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(VA_SwarmReplicator)

void UVA_SwarmReplicator::AddRequirements(FMassEntityQuery& EntityQuery)
{
	EntityQuery.AddRequirement<FVA_SwarmMoveFragment>(EMassFragmentAccess::ReadOnly);
	EntityQuery.AddRequirement<FVA_SwarmBrainFragment>(EMassFragmentAccess::ReadOnly);
	EntityQuery.AddRequirement<FVA_SwarmFacingFragment>(EMassFragmentAccess::ReadOnly);
	EntityQuery.AddRequirement<FVA_SwarmBarFragment>(EMassFragmentAccess::ReadOnly);
}

void UVA_SwarmReplicator::ProcessClientReplication(FMassExecutionContext& Context, FMassReplicationContext& ReplicationContext)
{
#if UE_REPLICATION_COMPILE_SERVER_CODE
	const UVA_SwarmHordeSettings& Settings = UVA_SwarmHordeSettings::Get();
	double Intervals[EMassLOD::Max];
	Intervals[EMassLOD::High] = 1.0 / FMath::Max(Settings.NearRate, 0.1f);
	Intervals[EMassLOD::Medium] = 1.0 / FMath::Max(Settings.MiddleRate, 0.1f);
	Intervals[EMassLOD::Low] = 1.0 / FMath::Max(Settings.FarRate, 0.1f);
	Intervals[EMassLOD::Off] = Intervals[EMassLOD::Low];
	const int32 MaxAdds = Settings.LateJoinAddsPerFrame;
	const double Now = ReplicationContext.World.GetRealTimeSeconds();

	if (AddsFrame != GFrameCounter)
	{
		AddsFrame = GFrameCounter;
		AddsThisFrame.Reset();
	}

	TConstArrayView<FVA_SwarmMoveFragment> Moves;
	TConstArrayView<FVA_SwarmBrainFragment> Brains;
	TConstArrayView<FVA_SwarmFacingFragment> Facings;
	TConstArrayView<FVA_SwarmBarFragment> Bars;
	FMassReplicationSharedFragment* Shared = nullptr;

	auto CacheViews = [&](FMassExecutionContext& InContext)
	{
		Moves = InContext.GetFragmentView<FVA_SwarmMoveFragment>();
		Brains = InContext.GetFragmentView<FVA_SwarmBrainFragment>();
		Facings = InContext.GetFragmentView<FVA_SwarmFacingFragment>();
		Bars = InContext.GetFragmentView<FVA_SwarmBarFragment>();
		Shared = &InContext.GetMutableSharedFragment<FMassReplicationSharedFragment>();
	};

	auto Pack = [&](int32 EntityIdx, FVA_SwarmReplicatedAgent& Agent)
	{
		return Agent.Pack(Moves[EntityIdx].Position, Facings[EntityIdx].Yaw, Brains[EntityIdx].State, Bars[EntityIdx].Health);
	};

	auto AddEntity = [&](FMassExecutionContext& InContext, const int32 EntityIdx, FVA_SwarmReplicatedAgent& Agent,
						 const FMassClientHandle ClientHandle) -> FMassReplicatedAgentHandle
	{
		// Past the cap the agent waits for a later frame: an invalid handle makes the base class add it again
		const int32 Client = ClientHandle.GetIndex();
		if (AddsThisFrame.Num() <= Client)
		{
			AddsThisFrame.SetNumZeroed(Client + 1);
		}
		if (AddsThisFrame[Client] >= MaxAdds)
		{
			return FMassReplicatedAgentHandle();
		}
		++AddsThisFrame[Client];

		Pack(EntityIdx, Agent);
		FVA_SwarmClientBubbleHandler& Bubble = Shared->GetTypedClientBubbleInfoChecked<AVA_SwarmClientBubbleInfo>(ClientHandle).GetAgentSerializer().Bubble;
		const FMassReplicatedAgentHandle Handle = Bubble.AddAgent(InContext.GetEntity(EntityIdx), Agent);
		Bubble.GetAgentItem(Handle).LastSendTime = Now;
		return Handle;
	};

	auto ModifyEntity = [&](FMassExecutionContext& InContext, const int32 EntityIdx, const EMassLOD::Type LOD, const double Time,
							const FMassReplicatedAgentHandle Handle, const FMassClientHandle ClientHandle)
	{
		FVA_SwarmClientBubbleHandler& Bubble = Shared->GetTypedClientBubbleInfoChecked<AVA_SwarmClientBubbleInfo>(ClientHandle).GetAgentSerializer().Bubble;
		FVA_SwarmFastArrayItem& Item = Bubble.GetAgentItem(Handle);
		const bool bStateChanged = static_cast<uint8>(Brains[EntityIdx].State) != Item.Agent.State;
		if (!bStateChanged && Time - Item.LastSendTime < Intervals[LOD])
		{
			return;
		}

		// Compared with what was last sent, so slow movement adds up until it shows
		FVA_SwarmReplicatedAgent Next = Item.Agent;
		if (Pack(EntityIdx, Next))
		{
			Item.Agent = Next;
			Item.LastSendTime = Time;
			Bubble.MarkItemDirty(Item);
		}
	};

	auto RemoveEntity = [&](FMassExecutionContext& InContext, const FMassReplicatedAgentHandle Handle, const FMassClientHandle ClientHandle)
	{
		Shared->GetTypedClientBubbleInfoChecked<AVA_SwarmClientBubbleInfo>(ClientHandle).GetAgentSerializer().Bubble.RemoveAgentChecked(Handle);
	};

	CalculateClientReplication<FVA_SwarmFastArrayItem>(Context, ReplicationContext, CacheViews, AddEntity, ModifyEntity, RemoveEntity);
#endif // UE_REPLICATION_COMPILE_SERVER_CODE
}
