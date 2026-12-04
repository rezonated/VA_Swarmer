// Copyright (c) 2026 Vanan Andreas.

#include "Processors/VA_SwarmGridProcessor.h"

#include "Engine/World.h"
#include "MassCommonFragments.h"
#include "MassExecutionContext.h"
#include "MassNetworkFragments.h"
#include "VA_SwarmHordeSettings.h"
#include "VA_SwarmHordeState.h"
#include "VA_SwarmHordeSubsystem.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(VA_SwarmGridProcessor)

UVA_SwarmGridProcessor::UVA_SwarmGridProcessor() : HostQuery(*this), ClientQuery(*this)
{
	ExecutionFlags = static_cast<uint8>(EProcessorExecutionFlags::AllNetModes);
	ProcessingPhase = EMassProcessingPhase::PrePhysics;
}

void UVA_SwarmGridProcessor::ConfigureQueries(const TSharedRef<FMassEntityManager>& EntityManager)
{
	HostQuery.AddRequirement<FVA_SwarmMoveFragment>(EMassFragmentAccess::ReadOnly);
	HostQuery.AddRequirement<FMassNetworkIDFragment>(EMassFragmentAccess::ReadOnly);
	HostQuery.AddTagRequirement<FVA_SwarmFodderTag>(EMassFragmentPresence::All);

	ClientQuery.AddRequirement<FTransformFragment>(EMassFragmentAccess::ReadOnly);
	ClientQuery.AddRequirement<FMassNetworkIDFragment>(EMassFragmentAccess::ReadOnly);
	ClientQuery.AddRequirement<FVA_SwarmNetSampleFragment>(EMassFragmentAccess::ReadOnly, EMassFragmentPresence::All);
	ClientQuery.AddTagRequirement<FVA_SwarmFodderTag>(EMassFragmentPresence::All);
}

void UVA_SwarmGridProcessor::Execute(FMassEntityManager& EntityManager, FMassExecutionContext& Context)
{
	const UWorld* World = EntityManager.GetWorld();
	UVA_SwarmHordeSubsystem* Horde = World ? World->GetSubsystem<UVA_SwarmHordeSubsystem>() : nullptr;
	if (!Horde || !Horde->HasState())
	{
		return;
	}
	FVA_SwarmHordeState& S = Horde->GetState();
	const float FodderRadius = UVA_SwarmHordeSettings::Get().FodderRadius;
	S.GridPositions.Reset();
	S.GridRadii.Reset();
	S.GridEntities.Reset();
	S.GridNetIds.Reset();

	HostQuery.ForEachEntityChunk(Context,
		[&S, FodderRadius](FMassExecutionContext& Chunk)
		{
			const TConstArrayView<FVA_SwarmMoveFragment> Moves = Chunk.GetFragmentView<FVA_SwarmMoveFragment>();
			const TConstArrayView<FMassNetworkIDFragment> NetIds = Chunk.GetFragmentView<FMassNetworkIDFragment>();
			for (FMassExecutionContext::FEntityIterator It = Chunk.CreateEntityIterator(); It; ++It)
			{
				S.GridPositions.Add(Moves[It].Position);
				S.GridRadii.Add(FodderRadius);
				S.GridEntities.Add(Chunk.GetEntity(It));
				S.GridNetIds.Add(NetIds[It].NetID.GetValue());
			}
		});
	ClientQuery.ForEachEntityChunk(Context,
		[&S, FodderRadius](FMassExecutionContext& Chunk)
		{
			const TConstArrayView<FTransformFragment> Transforms = Chunk.GetFragmentView<FTransformFragment>();
			const TConstArrayView<FMassNetworkIDFragment> NetIds = Chunk.GetFragmentView<FMassNetworkIDFragment>();
			for (FMassExecutionContext::FEntityIterator It = Chunk.CreateEntityIterator(); It; ++It)
			{
				const FVector Location = Transforms[It].GetTransform().GetLocation();
				S.GridPositions.Add(FVector2f(static_cast<float>(Location.X), static_cast<float>(Location.Y)));
				S.GridRadii.Add(FodderRadius);
				S.GridEntities.Add(Chunk.GetEntity(It));
				S.GridNetIds.Add(NetIds[It].NetID.GetValue());
			}
		});
	S.NumGridFodder = S.GridPositions.Num();

	for (const FVA_SwarmElite& Elite : S.Elites)
	{
		S.GridPositions.Add(Elite.Position);
		S.GridRadii.Add(Elite.Radius);
		S.GridEntities.Add(FMassEntityHandle());
		S.GridNetIds.Add(0);
	}
	S.Grid.Build(S.GridPositions, S.GridRadii);
}
