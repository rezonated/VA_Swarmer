// Copyright (c) 2026 Vanan Andreas.

#include "Replication/VA_SwarmReplicationProcessor.h"

#include "Async/ParallelFor.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "MassExecutionContext.h"
#include "MassNetworkFragments.h"
#include "MassReplicationSubsystem.h"
#include "MassSpawnerTypes.h"
#include "VA_SwarmBarTypes.h"
#include "VA_SwarmHordeSettings.h"
#include "VA_SwarmHordeState.h"
#include "VA_SwarmHordeSubsystem.h"
#include "VA_SwarmHordeTypes.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(VA_SwarmReplicationProcessor)

DEFINE_LOG_CATEGORY_STATIC(LogVA_SwarmReplicationProcessor, Log, All);

UVA_SwarmReplicationProcessor::UVA_SwarmReplicationProcessor() : EntityQuery(*this)
{
	ExecutionFlags = static_cast<uint8>(EProcessorExecutionFlags::Server);
	ProcessingPhase = EMassProcessingPhase::PostPhysics;
	// Synchronizing clients can spawn bubbles, and adds can spawn block carriers
	bRequiresGameThreadExecution = true;
	Clients.SetNum(VA_SwarmReplication::MaxClients);
}

void UVA_SwarmReplicationProcessor::ConfigureQueries(const TSharedRef<FMassEntityManager>& EntityManager)
{
	EntityQuery.AddRequirement<FVA_SwarmMoveFragment>(EMassFragmentAccess::ReadOnly);
	EntityQuery.AddRequirement<FVA_SwarmFacingFragment>(EMassFragmentAccess::ReadOnly);
	EntityQuery.AddRequirement<FVA_SwarmBrainFragment>(EMassFragmentAccess::ReadOnly);
	EntityQuery.AddRequirement<FVA_SwarmBarFragment>(EMassFragmentAccess::ReadOnly);
	EntityQuery.AddRequirement<FVA_SwarmClientAnimFragment>(EMassFragmentAccess::ReadOnly);
	EntityQuery.AddRequirement<FMassNetworkIDFragment>(EMassFragmentAccess::ReadOnly);
	EntityQuery.AddRequirement<FReplicationTemplateIDFragment>(EMassFragmentAccess::ReadOnly);
	EntityQuery.AddRequirement<FVA_SwarmReplicationFragment>(EMassFragmentAccess::ReadWrite);
	EntityQuery.AddTagRequirement<FVA_SwarmFodderTag>(EMassFragmentPresence::All);
	ProcessorRequirements.AddSubsystemRequirement<UMassReplicationSubsystem>(EMassFragmentAccess::ReadWrite);
}

void UVA_SwarmReplicationProcessor::Execute(FMassEntityManager& EntityManager, FMassExecutionContext& Context)
{
#if UE_REPLICATION_COMPILE_SERVER_CODE
	UWorld* World = EntityManager.GetWorld();
	UVA_SwarmHordeSubsystem* Horde = World ? World->GetSubsystem<UVA_SwarmHordeSubsystem>() : nullptr;
	UMassReplicationSubsystem* Replication = World ? World->GetSubsystem<UMassReplicationSubsystem>() : nullptr;
	if (!Horde || !Horde->HasState() || !Replication)
	{
		return;
	}
	FVA_SwarmHordeState& S = Horde->GetState();
	const UVA_SwarmHordeSettings& Settings = UVA_SwarmHordeSettings::Get();
	constexpr int32 MaxClients = VA_SwarmReplication::MaxClients;

	Replication->SynchronizeClientsAndViewers();
	const FMassBubbleInfoClassHandle BubbleClass = Replication->GetBubbleInfoClassHandle(AVA_SwarmClientBubbleInfo::StaticClass());

	// A slot whose client changed or left holds handles into an earlier bubble. The fodder pass clears them.
	bool bClearSlot[MaxClients] = {};
	bool bAnyClear = false;
	bool bLive[MaxClients] = {};
	ActiveSlots.Reset();
	for (const FMassClientHandle Client : Replication->GetClientReplicationHandles())
	{
		if (!Replication->IsValidClientHandle(Client))
		{
			continue;
		}
		const int32 Slot = Client.GetIndex();
		if (Slot >= MaxClients)
		{
			UE_CLOG(
				!bWarnedSlots, LogVA_SwarmReplicationProcessor, Warning, TEXT("Client handle index %d is past %d slots and gets no fodder"), Slot, MaxClients);
			bWarnedSlots = true;
			continue;
		}
		AVA_SwarmClientBubbleInfo* Bubble = Replication->GetTypedClientBubble<AVA_SwarmClientBubbleInfo>(BubbleClass, Client);
		if (!Bubble)
		{
			continue;
		}
		bLive[Slot] = true;
		if (!(S.ReplicationClients[Slot] == Client))
		{
			S.ReplicationClients[Slot] = Client;
			bClearSlot[Slot] = true;
			bAnyClear = true;
		}
		FClient& Entry = Clients[Slot];
		Entry.Bubble = Bubble;
		const APlayerController* Controller = Cast<APlayerController>(Bubble->GetOwner());
		if (const APawn* Pawn = Controller ? Controller->GetPawn() : nullptr)
		{
			const FVector Location = Pawn->GetActorLocation();
			Entry.Viewer = FVector2f(static_cast<float>(Location.X), static_cast<float>(Location.Y));
		}
		Entry.Updates.Reset();
		Entry.Adds.Reset();
		ActiveSlots.Add(Slot);
	}
	for (int32 Slot = 0; Slot < MaxClients; ++Slot)
	{
		if (!bLive[Slot] && S.ReplicationClients[Slot].IsValid())
		{
			S.ReplicationClients[Slot] = FMassClientHandle();
			bClearSlot[Slot] = true;
			bAnyClear = true;
		}
	}
	if (ActiveSlots.IsEmpty() && !bAnyClear)
	{
		return;
	}

	// Pack each fodder once for every client
	Entities.Reset();
	Agents.Reset();
	Positions.Reset();
	Fragments.Reset();
	EntityQuery.ForEachEntityChunk(Context,
		[&](FMassExecutionContext& Chunk)
		{
			const TConstArrayView<FVA_SwarmMoveFragment> Moves = Chunk.GetFragmentView<FVA_SwarmMoveFragment>();
			const TConstArrayView<FVA_SwarmFacingFragment> Facings = Chunk.GetFragmentView<FVA_SwarmFacingFragment>();
			const TConstArrayView<FVA_SwarmBrainFragment> Brains = Chunk.GetFragmentView<FVA_SwarmBrainFragment>();
			const TConstArrayView<FVA_SwarmBarFragment> Bars = Chunk.GetFragmentView<FVA_SwarmBarFragment>();
			const TConstArrayView<FVA_SwarmClientAnimFragment> Anims = Chunk.GetFragmentView<FVA_SwarmClientAnimFragment>();
			const TConstArrayView<FMassNetworkIDFragment> NetIds = Chunk.GetFragmentView<FMassNetworkIDFragment>();
			const TConstArrayView<FReplicationTemplateIDFragment> TemplateIds = Chunk.GetFragmentView<FReplicationTemplateIDFragment>();
			const TArrayView<FVA_SwarmReplicationFragment> Replicated = Chunk.GetMutableFragmentView<FVA_SwarmReplicationFragment>();
			for (FMassExecutionContext::FEntityIterator It = Chunk.CreateEntityIterator(); It; ++It)
			{
				FVA_SwarmReplicationFragment& Fragment = Replicated[It];
				if (bAnyClear)
				{
					for (int32 Slot = 0; Slot < MaxClients; ++Slot)
					{
						if (bClearSlot[Slot])
						{
							Fragment.Handles[Slot] = FMassReplicatedAgentHandle();
						}
					}
				}
				FVA_SwarmReplicatedAgent& Agent = Agents.AddDefaulted_GetRef();
				Agent.SetNetID(NetIds[It].NetID);
				Agent.SetTemplateID(TemplateIds[It].ID);
				// The render feed picked the clip last frame. Only move clips go out: clients play the other states' clips from the state.
				const uint8 StateClip = Anims[It].StateClip;
				Agent.Pack(Moves[It].Position, Facings[It].Yaw, Brains[It].State, Bars[It].Health,
					VA_SwarmClip::IsLocomotion(StateClip) ? StateClip : VA_SwarmClip::Idle);
				Positions.Add(Moves[It].Position);
				Entities.Add(Chunk.GetEntity(It));
				Fragments.Add(&Fragment);
			}
		});
	if (ActiveSlots.IsEmpty())
	{
		return;
	}

	VA_SwarmReplication::FBands Bands;
	Bands.NearSquared = FMath::Square(Settings.NearDistance);
	Bands.MiddleSquared = FMath::Square(Settings.MiddleDistance);
	Bands.NearInterval = 1.0 / FMath::Max(Settings.NearRate, 0.1f);
	Bands.MiddleInterval = 1.0 / FMath::Max(Settings.MiddleRate, 0.1f);
	Bands.FarInterval = 1.0 / FMath::Max(Settings.FarRate, 0.1f);
	const int32 MaxAdds = Settings.LateJoinAddsPerFrame;
	const double Now = World->GetRealTimeSeconds();
	const int32 NumRows = Agents.Num();

	// Each client's adds and updates on its own worker thread. Only reads: the bubbles change below, on the game thread.
	ParallelFor(ActiveSlots.Num(),
		[&](const int32 Index)
		{
			const int32 Slot = ActiveSlots[Index];
			FClient& Entry = Clients[Slot];
			for (int32 Row = 0; Row < NumRows; ++Row)
			{
				const FMassReplicatedAgentHandle Handle = Fragments[Row]->Handles[Slot];
				if (!Handle.IsValid())
				{
					if (Entry.Adds.Num() < MaxAdds)
					{
						Entry.Adds.Add(Row);
					}
					continue;
				}
				const FVA_SwarmFastArrayItem& Item = Entry.Bubble->GetAgentItem(Handle);
				if (VA_SwarmReplication::NeedsSend(
						Item.Agent, Item.LastSendTime, Agents[Row], Now, FVector2f::DistSquared(Positions[Row], Entry.Viewer), Bands))
				{
					Entry.Updates.Add(Row);
				}
			}
		});

	for (const int32 Slot : ActiveSlots)
	{
		FClient& Entry = Clients[Slot];
		for (const int32 Row : Entry.Updates)
		{
			const FMassReplicatedAgentHandle Handle = Fragments[Row]->Handles[Slot];
			FVA_SwarmFastArrayItem& Item = Entry.Bubble->GetAgentItem(Handle);
			Item.Agent = Agents[Row];
			Item.LastSendTime = Now;
			Entry.Bubble->MarkAgentDirty(Handle, Item);
		}
		for (const int32 Row : Entry.Adds)
		{
			FVA_SwarmReplicatedAgent Agent = Agents[Row];
			const FMassReplicatedAgentHandle Handle = Entry.Bubble->AddAgent(S.ReplicationClients[Slot], Entities[Row], Agent);
			if (!Handle.IsValid())
			{
				// Every block is full. AddAgent warned.
				break;
			}
			Entry.Bubble->GetAgentItem(Handle).LastSendTime = Now;
			Fragments[Row]->Handles[Slot] = Handle;
		}
	}
#endif // UE_REPLICATION_COMPILE_SERVER_CODE
}
