// Copyright (c) 2026 Vanan Andreas.

#include "Processors/VA_SwarmClientSmoothingProcessor.h"

#include "Engine/World.h"
#include "MassCommonFragments.h"
#include "MassExecutionContext.h"
#include "Processors/VA_SwarmGridProcessor.h"
#include "Processors/VA_SwarmSmoothing.h"
#include "VA_SwarmHordeSettings.h"
#include "VA_SwarmHordeState.h"
#include "VA_SwarmHordeSubsystem.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(VA_SwarmClientSmoothingProcessor)

UVA_SwarmClientSmoothingProcessor::UVA_SwarmClientSmoothingProcessor() : EntityQuery(*this)
{
	ExecutionFlags = static_cast<uint8>(EProcessorExecutionFlags::Client);
	ProcessingPhase = EMassProcessingPhase::PrePhysics;
	ExecutionOrder.ExecuteBefore.Add(UVA_SwarmGridProcessor::StaticClass()->GetFName());
}

void UVA_SwarmClientSmoothingProcessor::ConfigureQueries(const TSharedRef<FMassEntityManager>& EntityManager)
{
	EntityQuery.AddRequirement<FVA_SwarmNetSampleFragment>(EMassFragmentAccess::ReadWrite);
	EntityQuery.AddRequirement<FTransformFragment>(EMassFragmentAccess::ReadWrite);
	EntityQuery.AddTagRequirement<FVA_SwarmFodderTag>(EMassFragmentPresence::All);
}

void UVA_SwarmClientSmoothingProcessor::Execute(FMassEntityManager& EntityManager, FMassExecutionContext& Context)
{
	const UWorld* World = EntityManager.GetWorld();
	UVA_SwarmHordeSubsystem* Horde = World ? World->GetSubsystem<UVA_SwarmHordeSubsystem>() : nullptr;
	if (!Horde || !Horde->HasState())
	{
		return;
	}
	FVA_SwarmHordeState& S = Horde->GetState();
	const UVA_SwarmHordeSettings& Settings = UVA_SwarmHordeSettings::Get();
	const float Now = World->GetTimeSeconds();
	const float DeltaTime = Context.GetDeltaTimeSeconds();

	// A correction shrinks to 10% in about 0.23 s
	const float ErrorKeep = FMath::Exp(-10.f * DeltaTime);
	const float YawBlend = 1.f - FMath::Exp(-15.f * DeltaTime);
	const float NearSquared = FMath::Square(Settings.NearDistance);

	// 1 m of hysteresis before a near fodder counts as far
	const float NearLeaveSquared = FMath::Square(Settings.NearDistance + 100.f);
	const float SnapSquared = FMath::Square(Settings.SnapDistance);
	const float Delay = Settings.InterpolationDelay;
	const float Cap = Settings.ExtrapolationCap;
	const FVector2f Local = S.LocalPawnPosition;
	const bool bHasLocal = S.bHasLocalPawn;
	const float FloorZ = S.FloorZ;

	EntityQuery.ParallelForEachEntityChunk(Context,
		[=](FMassExecutionContext& Chunk)
		{
			const TArrayView<FVA_SwarmNetSampleFragment> SampleList = Chunk.GetMutableFragmentView<FVA_SwarmNetSampleFragment>();
			const TArrayView<FTransformFragment> Transforms = Chunk.GetMutableFragmentView<FTransformFragment>();
			for (FMassExecutionContext::FEntityIterator It = Chunk.CreateEntityIterator(); It; ++It)
			{
				FVA_SwarmNetSampleFragment& Samples = SampleList[It];
				if (Samples.NumSamples == 0)
				{
					continue;
				}
				FTransform& Transform = Transforms[It].GetMutableTransform();
				const FVector Location = Transform.GetLocation();
				const FVector2f Drawn(static_cast<float>(Location.X), static_cast<float>(Location.Y));

				const float DistanceSquared = bHasLocal ? FVector2f::DistSquared(Drawn, Local) : MAX_flt;
				Samples.bNear = DistanceSquared < (Samples.bNear ? NearLeaveSquared : NearSquared) ? 1 : 0;
				const FVector2f Target =
					Samples.bNear ? VA_SwarmSmoothing::Interpolate(Samples, Now - Delay, Cap) : VA_SwarmSmoothing::Extrapolate(Samples, Now, Cap);

				const FVA_SwarmNetSample& Newest = Samples.Newest();
				if (Newest.Time != Samples.AppliedTime)
				{
					// A new sample: start from where the fodder is drawn and fade the jump out, unless it is a teleport
					Samples.AppliedTime = Newest.Time;
					Samples.Error = Drawn - Target;
					if (Samples.Error.SizeSquared() > SnapSquared)
					{
						Samples.Error = FVector2f::ZeroVector;
					}
				}
				else
				{
					Samples.Error *= ErrorKeep;
				}

				const FVector2f Position = Target + Samples.Error;
				const float CurrentYaw = static_cast<float>(Transform.GetRotation().Rotator().Yaw);
				const float Yaw = CurrentYaw + FMath::FindDeltaAngleDegrees(CurrentYaw, Newest.Yaw) * YawBlend;
				Transform.SetLocation(FVector(Position.X, Position.Y, FloorZ));
				Transform.SetRotation(FQuat(FVector::UpVector, FMath::DegreesToRadians(Yaw)));
			}
		});
}
