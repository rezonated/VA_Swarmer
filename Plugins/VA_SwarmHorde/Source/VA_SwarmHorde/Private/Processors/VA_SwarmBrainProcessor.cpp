// Copyright (c) 2026 Vanan Andreas.

#include "Processors/VA_SwarmBrainProcessor.h"

#include "Engine/World.h"
#include "MassExecutionContext.h"
#include "MassNetworkFragments.h"
#include "Processors/VA_SwarmSteeringProcessor.h"
#include "VA_SwarmHordeSettings.h"
#include "VA_SwarmHordeState.h"
#include "VA_SwarmHordeSubsystem.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(VA_SwarmBrainProcessor)

UVA_SwarmBrainProcessor::UVA_SwarmBrainProcessor() : EntityQuery(*this)
{
	ExecutionFlags = static_cast<uint8>(EProcessorExecutionFlags::Server | EProcessorExecutionFlags::Standalone);
	ProcessingPhase = EMassProcessingPhase::PrePhysics;
	ExecutionOrder.ExecuteAfter.Add(UVA_SwarmSteeringProcessor::StaticClass()->GetFName());
	bRequiresGameThreadExecution = true;
}

void UVA_SwarmBrainProcessor::ConfigureQueries(const TSharedRef<FMassEntityManager>& EntityManager)
{
	EntityQuery.AddRequirement<FVA_SwarmMoveFragment>(EMassFragmentAccess::ReadOnly);
	EntityQuery.AddRequirement<FVA_SwarmBrainFragment>(EMassFragmentAccess::ReadWrite);
	EntityQuery.AddRequirement<FVA_SwarmFacingFragment>(EMassFragmentAccess::ReadOnly);
	EntityQuery.AddRequirement<FMassNetworkIDFragment>(EMassFragmentAccess::ReadOnly);
	EntityQuery.AddTagRequirement<FVA_SwarmFodderTag>(EMassFragmentPresence::All);
}

void UVA_SwarmBrainProcessor::Execute(FMassEntityManager& EntityManager, FMassExecutionContext& Context)
{
	const UWorld* World = EntityManager.GetWorld();
	UVA_SwarmHordeSubsystem* Horde = World ? World->GetSubsystem<UVA_SwarmHordeSubsystem>() : nullptr;
	if (!Horde || !Horde->HasState())
	{
		return;
	}
	FVA_SwarmHordeState& S = Horde->GetState();
	const UVA_SwarmHordeSettings& Settings = UVA_SwarmHordeSettings::Get();
	const float DeltaTime = Context.GetDeltaTimeSeconds();
	const float CaptureSquared = FMath::Square(Settings.SlotCaptureDistance);
	const float ReleaseSquared = FMath::Square(Settings.SlotCaptureDistance * 1.5f);
	const float HalfArcCos = FMath::Cos(FMath::DegreesToRadians(Settings.AttackArc * 0.5f));

	// A fodder this close to its slot stands in it, and one this far from it walks back
	constexpr float ArriveDistance = 30.f;
	constexpr float LeaveDistance = 100.f;

	// How often a fodder in an outer slot looks for a free inner slot
	constexpr float InnerRetrySeconds = 0.5f;

	FVA_SwarmRings& Rings = S.Rings;
	EntityQuery.ForEachEntityChunk(Context,
		[&](FMassExecutionContext& Chunk)
		{
			const TConstArrayView<FVA_SwarmMoveFragment> Moves = Chunk.GetFragmentView<FVA_SwarmMoveFragment>();
			const TArrayView<FVA_SwarmBrainFragment> Brains = Chunk.GetMutableFragmentView<FVA_SwarmBrainFragment>();
			const TConstArrayView<FVA_SwarmFacingFragment> Facings = Chunk.GetFragmentView<FVA_SwarmFacingFragment>();
			const TConstArrayView<FMassNetworkIDFragment> NetIds = Chunk.GetFragmentView<FMassNetworkIDFragment>();
			for (FMassExecutionContext::FEntityIterator It = Chunk.CreateEntityIterator(); It; ++It)
			{
				FVA_SwarmBrainFragment& Brain = Brains[It];
				const FVector2f Position = Moves[It].Position;

				// A player that stops handing out slots has already freed its slots and tokens
				if (Brain.TargetPlayer != VA_SwarmHorde::NoPlayer && !Rings.IsPlayerActive(Brain.TargetPlayer))
				{
					Brain = FVA_SwarmBrainFragment();
				}
				if (Brain.State != EVA_SwarmFodderState::Move && Brain.TargetPlayer == VA_SwarmHorde::NoPlayer)
				{
					Brain.State = EVA_SwarmFodderState::Move;
				}
				const int32 Target = Brain.TargetPlayer;
				const FVector2f PlayerPosition = Target != VA_SwarmHorde::NoPlayer ? S.PlayerPositions[Target] : FVector2f::ZeroVector;

				switch (Brain.State)
				{
					case EVA_SwarmFodderState::Move:
						if (Brain.Slot == VA_SwarmHorde::NoSlot)
						{
							int32 Nearest = INDEX_NONE;
							float NearestSquared = CaptureSquared;
							for (int32 Player = 0; Player < VA_SwarmHorde::MaxPlayers; ++Player)
							{
								const float DistanceSquared = FVector2f::DistSquared(Position, S.PlayerPositions[Player]);
								if (Rings.IsPlayerActive(Player) && DistanceSquared < NearestSquared)
								{
									Nearest = Player;
									NearestSquared = DistanceSquared;
								}
							}
							if (Nearest != INDEX_NONE)
							{
								const uint8 Slot = Rings.ClaimNearestSlot(Nearest, S.PlayerPositions[Nearest], Position, false);
								if (Slot != VA_SwarmHorde::NoSlot)
								{
									Brain.TargetPlayer = static_cast<uint8>(Nearest);
									Brain.Slot = Slot;
								}
							}
						}
						else if (FVector2f::DistSquared(Position, PlayerPosition) > ReleaseSquared)
						{
							Rings.ReleaseSlot(Target, Brain.Slot);
							Brain = FVA_SwarmBrainFragment();
						}
						else if (FVector2f::DistSquared(Position, PlayerPosition + Rings.GetSlotOffset(Brain.Slot)) < FMath::Square(ArriveDistance))
						{
							Brain.State = EVA_SwarmFodderState::Wait;
							Brain.StateTimer = 0.f;
						}
						break;

					case EVA_SwarmFodderState::Wait:
						if (FVector2f::DistSquared(Position, PlayerPosition + Rings.GetSlotOffset(Brain.Slot)) > FMath::Square(LeaveDistance))
						{
							Brain.State = EVA_SwarmFodderState::Move;
						}
						else if (Rings.IsInnerSlot(Brain.Slot))
						{
							if (Rings.TryTakeToken(Target))
							{
								Brain.bHasToken = 1;
								Brain.State = EVA_SwarmFodderState::Windup;
								Brain.StateTimer = Settings.WindupSeconds;
							}
						}
						else if ((Brain.StateTimer -= DeltaTime) <= 0.f)
						{
							Brain.StateTimer = InnerRetrySeconds;
							const uint8 Inner = Rings.ClaimNearestSlot(Target, PlayerPosition, Position, true);
							if (Inner != VA_SwarmHorde::NoSlot)
							{
								Rings.ReleaseSlot(Target, Brain.Slot);
								Brain.Slot = Inner;
								Brain.State = EVA_SwarmFodderState::Move;
							}
						}
						break;

					case EVA_SwarmFodderState::Windup:
						if ((Brain.StateTimer -= DeltaTime) <= 0.f)
						{
							// The hit moment: the player is in range and inside the arc the fodder faced when the windup began
							const FVector2f ToPlayer = PlayerPosition - Position;
							const float Distance = ToPlayer.Size();
							const float YawRadians = FMath::DegreesToRadians(Facings[It].Yaw);
							const FVector2f Facing(FMath::Cos(YawRadians), FMath::Sin(YawRadians));
							if (Distance <= Settings.AttackRange && (Distance < 1.f || FVector2f::DotProduct(ToPlayer / Distance, Facing) >= HalfArcCos))
							{
								S.AttackEvents.Add({FVector(Position.X, Position.Y, S.FloorZ), NetIds[It].NetID.GetValue(), Target});
							}
							Brain.State = EVA_SwarmFodderState::Attack;
							Brain.StateTimer = Settings.TokenCooldownSeconds;
						}
						break;

					case EVA_SwarmFodderState::Attack:
						if ((Brain.StateTimer -= DeltaTime) <= 0.f)
						{
							Rings.ReturnToken(Target);
							Brain.bHasToken = 0;
							Brain.State = EVA_SwarmFodderState::Recover;
							Brain.StateTimer = Settings.RecoverSeconds;
						}
						break;

					case EVA_SwarmFodderState::Recover:
						if ((Brain.StateTimer -= DeltaTime) <= 0.f)
						{
							Brain.State = EVA_SwarmFodderState::Wait;
							Brain.StateTimer = 0.f;
						}
						break;
				}
			}
		});
}
