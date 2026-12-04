// Copyright (c) 2026 Vanan Andreas.

#include "Processors/VA_SwarmHistoryProcessor.h"

#include "Engine/World.h"
#include "MassExecutionContext.h"
#include "VA_SwarmHordeSettings.h"
#include "VA_SwarmHordeState.h"
#include "VA_SwarmHordeSubsystem.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(VA_SwarmHistoryProcessor)

UVA_SwarmHistoryProcessor::UVA_SwarmHistoryProcessor() : EntityQuery(*this)
{
	ExecutionFlags = static_cast<uint8>(EProcessorExecutionFlags::Server | EProcessorExecutionFlags::Standalone);
	ProcessingPhase = EMassProcessingPhase::PostPhysics;
	bRequiresGameThreadExecution = true;
}

void UVA_SwarmHistoryProcessor::ConfigureQueries(const TSharedRef<FMassEntityManager>& EntityManager)
{
	EntityQuery.AddRequirement<FVA_SwarmMoveFragment>(EMassFragmentAccess::ReadOnly);
	EntityQuery.AddTagRequirement<FVA_SwarmFodderTag>(EMassFragmentPresence::All);
}

void UVA_SwarmHistoryProcessor::Execute(FMassEntityManager& EntityManager, FMassExecutionContext& Context)
{
	const UWorld* World = EntityManager.GetWorld();
	UVA_SwarmHordeSubsystem* Horde = World ? World->GetSubsystem<UVA_SwarmHordeSubsystem>() : nullptr;
	if (!Horde || !Horde->HasState())
	{
		return;
	}
	FVA_SwarmHordeState& S = Horde->GetState();
	const double Now = World->GetTimeSeconds();
	const double Interval = 1.0 / FMath::Max(UVA_SwarmHordeSettings::Get().HistoryRate, 1.f);
	if (S.LastSnapshotTime >= 0.0 && Now - S.LastSnapshotTime < Interval)
	{
		return;
	}
	S.LastSnapshotTime = Now;
	S.History.BeginSnapshot(Now);

	EntityQuery.ForEachEntityChunk(Context,
		[&S](FMassExecutionContext& Chunk)
		{
			const TConstArrayView<FVA_SwarmMoveFragment> Moves = Chunk.GetFragmentView<FVA_SwarmMoveFragment>();
			for (FMassExecutionContext::FEntityIterator It = Chunk.CreateEntityIterator(); It; ++It)
			{
				const int32 Row = Chunk.GetEntity(It).Index;
				if (Row < S.FodderRows)
				{
					S.History.Write(Row, Moves[It].Position);
				}
			}
		});
	for (int32 Elite = 0; Elite < S.Elites.Num(); ++Elite)
	{
		S.History.Write(S.FodderRows + Elite, S.Elites[Elite].Position);
	}
}
