// Copyright (c) 2026 Vanan Andreas.

#include "Processors/VA_SwarmTransformCopyProcessor.h"

#include "Engine/World.h"
#include "MassCommonFragments.h"
#include "MassExecutionContext.h"
#include "Processors/VA_SwarmBrainProcessor.h"
#include "VA_SwarmHordeState.h"
#include "VA_SwarmHordeSubsystem.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(VA_SwarmTransformCopyProcessor)

UVA_SwarmTransformCopyProcessor::UVA_SwarmTransformCopyProcessor() : EntityQuery(*this)
{
	ExecutionFlags = static_cast<uint8>(EProcessorExecutionFlags::Server | EProcessorExecutionFlags::Standalone);
	ProcessingPhase = EMassProcessingPhase::PrePhysics;
	ExecutionOrder.ExecuteAfter.Add(UVA_SwarmBrainProcessor::StaticClass()->GetFName());
}

void UVA_SwarmTransformCopyProcessor::ConfigureQueries(const TSharedRef<FMassEntityManager>& EntityManager)
{
	EntityQuery.AddRequirement<FVA_SwarmMoveFragment>(EMassFragmentAccess::ReadOnly);
	EntityQuery.AddRequirement<FVA_SwarmBrainFragment>(EMassFragmentAccess::ReadOnly);
	EntityQuery.AddRequirement<FVA_SwarmFacingFragment>(EMassFragmentAccess::ReadWrite);
	EntityQuery.AddRequirement<FTransformFragment>(EMassFragmentAccess::ReadWrite);
	EntityQuery.AddTagRequirement<FVA_SwarmFodderTag>(EMassFragmentPresence::All);
}

void UVA_SwarmTransformCopyProcessor::Execute(FMassEntityManager& EntityManager, FMassExecutionContext& Context)
{
	const UWorld* World = EntityManager.GetWorld();
	UVA_SwarmHordeSubsystem* Horde = World ? World->GetSubsystem<UVA_SwarmHordeSubsystem>() : nullptr;
	if (!Horde || !Horde->HasState())
	{
		return;
	}
	FVA_SwarmHordeState& S = Horde->GetState();
	const FVA_SwarmHordeState& Shared = S;
	EntityQuery.ParallelForEachEntityChunk(Context,
		[&Shared](FMassExecutionContext& Chunk)
		{
			const TConstArrayView<FVA_SwarmMoveFragment> Moves = Chunk.GetFragmentView<FVA_SwarmMoveFragment>();
			const TConstArrayView<FVA_SwarmBrainFragment> Brains = Chunk.GetFragmentView<FVA_SwarmBrainFragment>();
			const TArrayView<FVA_SwarmFacingFragment> Facings = Chunk.GetMutableFragmentView<FVA_SwarmFacingFragment>();
			const TArrayView<FTransformFragment> Transforms = Chunk.GetMutableFragmentView<FTransformFragment>();
			for (FMassExecutionContext::FEntityIterator It = Chunk.CreateEntityIterator(); It; ++It)
			{
				const FVA_SwarmMoveFragment& Move = Moves[It];
				const FVA_SwarmBrainFragment& Brain = Brains[It];
				float& Yaw = Facings[It].Yaw;
				// A fodder holding a ring slot faces its player and strafes to the slot. Without a slot it faces its walk direction.
				const bool bHoldsSlot = Brain.Slot != VA_SwarmHorde::NoSlot;
				if (Brain.State == EVA_SwarmFodderState::Move && !bHoldsSlot)
				{
					// Faster than 20 cm/s
					if (Move.Velocity.SizeSquared() > 400.f)
					{
						Yaw = FMath::RadiansToDegrees(FMath::Atan2(Move.Velocity.Y, Move.Velocity.X));
					}
				}
				else if ((Brain.State == EVA_SwarmFodderState::Move || Brain.State == EVA_SwarmFodderState::Wait
							 || Brain.State == EVA_SwarmFodderState::Recover)
						 && Brain.TargetPlayer != VA_SwarmHorde::NoPlayer)
				{
					const FVector2f ToPlayer = Shared.PlayerPositions[Brain.TargetPlayer] - Move.Position;
					if (ToPlayer.SizeSquared() > 1.f)
					{
						Yaw = FMath::RadiansToDegrees(FMath::Atan2(ToPlayer.Y, ToPlayer.X));
					}
				}

				FTransform& Transform = Transforms[It].GetMutableTransform();
				Transform.SetLocation(FVector(Move.Position.X, Move.Position.Y, Shared.FloorZ));
				Transform.SetRotation(FQuat(FVector::UpVector, FMath::DegreesToRadians(Yaw)));
			}
		});
}
