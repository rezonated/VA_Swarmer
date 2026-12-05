// Copyright (c) 2026 Vanan Andreas.

#include "Processors/VA_SwarmSteeringProcessor.h"

#include "Engine/World.h"
#include "MassExecutionContext.h"
#include "Processors/VA_SwarmGridProcessor.h"
#include "VA_FlowFieldSubsystem.h"
#include "VA_SwarmHordeSettings.h"
#include "VA_SwarmHordeState.h"
#include "VA_SwarmHordeSubsystem.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(VA_SwarmSteeringProcessor)

UVA_SwarmSteeringProcessor::UVA_SwarmSteeringProcessor() : EntityQuery(*this)
{
	ExecutionFlags = static_cast<uint8>(EProcessorExecutionFlags::Server | EProcessorExecutionFlags::Standalone);
	ProcessingPhase = EMassProcessingPhase::PrePhysics;
	ExecutionOrder.ExecuteAfter.Add(UVA_SwarmGridProcessor::StaticClass()->GetFName());
}

void UVA_SwarmSteeringProcessor::ConfigureQueries(const TSharedRef<FMassEntityManager>& EntityManager)
{
	EntityQuery.AddRequirement<FVA_SwarmMoveFragment>(EMassFragmentAccess::ReadWrite);
	EntityQuery.AddRequirement<FVA_SwarmBrainFragment>(EMassFragmentAccess::ReadOnly);
	EntityQuery.AddTagRequirement<FVA_SwarmFodderTag>(EMassFragmentPresence::All);
}

void UVA_SwarmSteeringProcessor::Execute(FMassEntityManager& EntityManager, FMassExecutionContext& Context)
{
	const UWorld* World = EntityManager.GetWorld();
	UVA_SwarmHordeSubsystem* Horde = World ? World->GetSubsystem<UVA_SwarmHordeSubsystem>() : nullptr;
	if (!Horde || !Horde->HasState())
	{
		return;
	}
	FVA_SwarmHordeState& S = Horde->GetState();
	if (!S.FlowField)
	{
		return;
	}
	const UVA_FlowFieldSubsystem& Flow = *S.FlowField;
	const FVA_FlowFieldGrid& FlowGrid = Flow.GetGrid();
	const UVA_SwarmHordeSettings& Settings = UVA_SwarmHordeSettings::Get();
	const float DeltaTime = Context.GetDeltaTimeSeconds();
	const float Speed = Settings.FodderSpeed;
	const float FodderRadius = Settings.FodderRadius;
	const float SeparationRadius = Settings.SeparationRadius;
	const float WaitDistance = Settings.SlotCaptureDistance;
	const float Blend = 1.f - FMath::Exp(-10.f * DeltaTime);

	// Separation at full overlap pushes at 1.5 times the walking speed
	constexpr float SeparationWeight = 1.5f;

	auto IsWalkable = [&FlowGrid](const FVector2f& Position)
	{
		const int32 Cell = FlowGrid.FindCell(FVector(Position.X, Position.Y, 0.0));
		return Cell != INDEX_NONE && FlowGrid.Walkable[Cell];
	};

	EntityQuery.ParallelForEachEntityChunk(Context,
		[&](FMassExecutionContext& Chunk)
		{
			const TArrayView<FVA_SwarmMoveFragment> Moves = Chunk.GetMutableFragmentView<FVA_SwarmMoveFragment>();
			const TConstArrayView<FVA_SwarmBrainFragment> Brains = Chunk.GetFragmentView<FVA_SwarmBrainFragment>();
			for (FMassExecutionContext::FEntityIterator It = Chunk.CreateEntityIterator(); It; ++It)
			{
				FVA_SwarmMoveFragment& Move = Moves[It];
				const FVA_SwarmBrainFragment& Brain = Brains[It];
				if (Brain.State != EVA_SwarmFodderState::Move)
				{
					Move.Velocity = FVector2f::ZeroVector;
					continue;
				}

				FVector2f Desired;
				int32 WaitPlayer = INDEX_NONE;
				bool bQueues = false;
				if (Brain.Slot != VA_SwarmHorde::NoSlot && Brain.TargetPlayer != VA_SwarmHorde::NoPlayer)
				{
					const FVector2f To = S.PlayerPositions[Brain.TargetPlayer] + S.Rings.GetSlotOffset(Brain.Slot) - Move.Position;
					const float Distance = To.Size();

					// Slows down over the last meter
					Desired = Distance > 1.f ? To / Distance * Speed * FMath::Min(1.f, Distance / 100.f) : FVector2f::ZeroVector;
				}
				else
				{
					// Without a slot, a fodder waits for one at the slot capture distance instead of pushing into the rings. When the player walks or
					// respawns into the crowd, a fodder inside that distance walks back out to it, slowing over the last meter.
					WaitPlayer = S.Rings.FindWaitPlayer(Move.Position, S.PlayerPositions, WaitDistance);
					if (WaitPlayer != INDEX_NONE)
					{
						const FVector2f Out = Move.Position - S.PlayerPositions[WaitPlayer];
						const float Distance = Out.Size();
						Desired = Distance > 1.f ? Out / Distance * Speed * FMath::Min(1.f, (WaitDistance - Distance) / 100.f) : FVector2f::ZeroVector;
					}
					else
					{
						Desired = Flow.Sample(FVector(Move.Position.X, Move.Position.Y, S.FloorZ)) * Speed;
						bQueues = true;
					}
				}

				const FMassEntityHandle Self = Chunk.GetEntity(It);
				FVector2f Push = FVector2f::ZeroVector;
				S.Grid.QueryCircle(Move.Position, SeparationRadius - FodderRadius,
					[&](int32 Entry, const FVector2f& Other, float OtherRadius)
					{
						if (S.GridEntities[Entry] == Self)
						{
							return;
						}
						const FVector2f Away = Move.Position - Other;
						const float Distance = Away.Size();
						const float Reach = SeparationRadius + OtherRadius - FodderRadius;
						if (Distance < Reach)
						{
							// Two fodder on one spot part along a direction from the entity index
							const float Angle = static_cast<float>(Self.Index);
							const FVector2f Direction = Distance > 0.01f ? Away / Distance : FVector2f(FMath::Cos(Angle), FMath::Sin(Angle));
							Push += Direction * (1.f - Distance / Reach);
						}
					});

				if (bQueues && FVector2f::DotProduct(Desired, Push) < 0.f)
				{
					// A fodder walking to the player stops at the crowd in front of it and slides along it, instead of pressing the crowd inward. Otherwise
					// the crowd packs against the waiting fodder, and they cannot back away when the player steps toward them.
					const FVector2f Back = Push.GetSafeNormal();
					Desired -= Back * FVector2f::DotProduct(Desired, Back);
				}
				Move.Velocity = FMath::Lerp(Move.Velocity, Desired + Push * Speed * SeparationWeight, Blend).GetClampedToMaxSize(Speed * 1.2f);
				if (WaitPlayer != INDEX_NONE)
				{
					// The crowd behind can push a waiting fodder sideways or outward, not inward
					const FVector2f Out = (Move.Position - S.PlayerPositions[WaitPlayer]).GetSafeNormal();
					Move.Velocity -= Out * FMath::Min(FVector2f::DotProduct(Move.Velocity, Out), 0.f);
				}
				FVector2f Next = Move.Position + Move.Velocity * DeltaTime;
				Next.X = FMath::Clamp(Next.X, S.ArenaMin.X, S.ArenaMax.X);
				Next.Y = FMath::Clamp(Next.Y, S.ArenaMin.Y, S.ArenaMax.Y);
				if (!IsWalkable(Next))
				{
					// Separation can push toward a wall: slide along one axis, or stay
					if (IsWalkable(FVector2f(Next.X, Move.Position.Y)))
					{
						Next.Y = Move.Position.Y;
					}
					else if (IsWalkable(FVector2f(Move.Position.X, Next.Y)))
					{
						Next.X = Move.Position.X;
					}
					else
					{
						Next = Move.Position;
					}
				}
				Move.Position = Next;
			}
		});
}
