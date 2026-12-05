// Copyright (c) 2026 Vanan Andreas.

#include "Processors/VA_SwarmRenderFeedProcessor.h"

#include "Engine/World.h"
#include "MassCommonFragments.h"
#include "MassExecutionContext.h"
#include "MassNetworkFragments.h"
#include "NiagaraDataInterfaceArrayFunctionLibrary.h"
#include "VA_SwarmHordeState.h"
#include "VA_SwarmHordeSubsystem.h"
#include "VA_SwarmQuantize.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(VA_SwarmRenderFeedProcessor)

namespace VA_SwarmRenderFeed
{
	// Niagara user parameter names the fodder system reads
	const FName PositionsName(TEXT("Positions"));
	const FName YawsName(TEXT("Yaws"));
	const FName ClipsName(TEXT("ClipFlags"));
	const FName ClipStartsName(TEXT("ClipStartTimes"));

	constexpr float FlinchSeconds = 0.3f;

	// An idle fodder starts a jog clip above 50 cm/s and a jogging one stops below 25 cm/s, so crowd pushes near one threshold do not flip
	// between idle and jog every few frames
	constexpr float RunSpeedSquared = 2500.f;
	constexpr float StopSpeedSquared = 625.f;

	uint8 GetStateClip(EVA_SwarmFodderState State, const FVector2f& Velocity, float Yaw, uint8 CurrentClip)
	{
		switch (State)
		{
			case EVA_SwarmFodderState::Move:
			{
				const float MinSpeedSquared = VA_SwarmClip::IsJog(CurrentClip) ? StopSpeedSquared : RunSpeedSquared;
				return Velocity.SizeSquared() > MinSpeedSquared ? VA_SwarmClip::GetMoveClip(Velocity, Yaw, CurrentClip) : VA_SwarmClip::Idle;
			}
			case EVA_SwarmFodderState::Windup:
				return VA_SwarmClip::Windup;
			case EVA_SwarmFodderState::Attack:
				return VA_SwarmClip::Attack;
			default:
				return VA_SwarmClip::Idle;
		}
	}

	// A flinch plays over idle and the jog clips. The clip start time resets when the clip changes, except between jog clips: they share one
	// step cycle, so a change of direction keeps the step phase.
	void Append(FVA_SwarmHordeState& S, const FTransform& Transform, float Yaw, FVA_SwarmClientAnimFragment& Anim, uint8 Clip, float Now)
	{
		if (VA_SwarmClip::IsLocomotion(Clip) && Now - Anim.FlinchTime < FlinchSeconds)
		{
			Clip = VA_SwarmClip::Flinch;
		}
		if (Clip != Anim.Clip)
		{
			if (!VA_SwarmClip::IsJog(Clip) || !VA_SwarmClip::IsJog(Anim.Clip))
			{
				Anim.ClipStartTime = Now;
			}
			Anim.Clip = Clip;
		}
		S.FeedPositions.Add(FVector3f(Transform.GetLocation()));
		S.FeedYaws.Add(Yaw);
		S.FeedClips.Add(Clip);
		S.FeedClipStarts.Add(Anim.ClipStartTime);
	}
} // namespace VA_SwarmRenderFeed

UVA_SwarmRenderFeedProcessor::UVA_SwarmRenderFeedProcessor() : HostQuery(*this), ClientQuery(*this)
{
	ExecutionFlags = static_cast<uint8>(EProcessorExecutionFlags::Standalone | EProcessorExecutionFlags::Server | EProcessorExecutionFlags::Client);
	ProcessingPhase = EMassProcessingPhase::FrameEnd;

	// Sets parameters on a component
	bRequiresGameThreadExecution = true;
}

void UVA_SwarmRenderFeedProcessor::ConfigureQueries(const TSharedRef<FMassEntityManager>& EntityManager)
{
	HostQuery.AddRequirement<FTransformFragment>(EMassFragmentAccess::ReadOnly);
	HostQuery.AddRequirement<FVA_SwarmMoveFragment>(EMassFragmentAccess::ReadOnly);
	HostQuery.AddRequirement<FVA_SwarmBrainFragment>(EMassFragmentAccess::ReadOnly);
	HostQuery.AddRequirement<FVA_SwarmClientAnimFragment>(EMassFragmentAccess::ReadWrite);
	HostQuery.AddTagRequirement<FVA_SwarmFodderTag>(EMassFragmentPresence::All);

	ClientQuery.AddRequirement<FTransformFragment>(EMassFragmentAccess::ReadOnly);
	ClientQuery.AddRequirement<FVA_SwarmNetSampleFragment>(EMassFragmentAccess::ReadOnly);
	ClientQuery.AddRequirement<FMassNetworkIDFragment>(EMassFragmentAccess::ReadOnly);
	ClientQuery.AddRequirement<FVA_SwarmClientAnimFragment>(EMassFragmentAccess::ReadWrite);
	ClientQuery.AddTagRequirement<FVA_SwarmFodderTag>(EMassFragmentPresence::All);
}

void UVA_SwarmRenderFeedProcessor::Execute(FMassEntityManager& EntityManager, FMassExecutionContext& Context)
{
	const UWorld* World = EntityManager.GetWorld();
	UVA_SwarmHordeSubsystem* Horde = World ? World->GetSubsystem<UVA_SwarmHordeSubsystem>() : nullptr;
	if (!Horde || !Horde->HasState())
	{
		return;
	}
	FVA_SwarmHordeState& S = Horde->GetState();
	// Bodies age out and late removals get their bodies even with no system to draw them
	const float Now = World->GetTimeSeconds();
	S.Corpses.Update(Now, S.PawnPositions);
	UNiagaraComponent* Niagara = Horde->GetFodderNiagara();
	if (!Niagara)
	{
		return;
	}
	S.FeedPositions.Reset();
	S.FeedYaws.Reset();
	S.FeedClips.Reset();
	S.FeedClipStarts.Reset();

	HostQuery.ForEachEntityChunk(Context,
		[&S, Now](FMassExecutionContext& Chunk)
		{
			const TConstArrayView<FTransformFragment> Transforms = Chunk.GetFragmentView<FTransformFragment>();
			const TConstArrayView<FVA_SwarmMoveFragment> Moves = Chunk.GetFragmentView<FVA_SwarmMoveFragment>();
			const TConstArrayView<FVA_SwarmBrainFragment> Brains = Chunk.GetFragmentView<FVA_SwarmBrainFragment>();
			const TArrayView<FVA_SwarmClientAnimFragment> Anims = Chunk.GetMutableFragmentView<FVA_SwarmClientAnimFragment>();
			for (FMassExecutionContext::FEntityIterator It = Chunk.CreateEntityIterator(); It; ++It)
			{
				const FTransform& Transform = Transforms[It].GetTransform();
				const float Yaw = static_cast<float>(Transform.GetRotation().Rotator().Yaw);
				VA_SwarmRenderFeed::Append(
					S, Transform, Yaw, Anims[It], VA_SwarmRenderFeed::GetStateClip(Brains[It].State, Moves[It].Velocity, Yaw, Anims[It].Clip), Now);
			}
		});

	const bool bAnyHidden = S.Corpses.HasHidden();
	ClientQuery.ForEachEntityChunk(Context,
		[&S, Now, bAnyHidden](FMassExecutionContext& Chunk)
		{
			const TConstArrayView<FTransformFragment> Transforms = Chunk.GetFragmentView<FTransformFragment>();
			const TConstArrayView<FVA_SwarmNetSampleFragment> SampleList = Chunk.GetFragmentView<FVA_SwarmNetSampleFragment>();
			const TConstArrayView<FMassNetworkIDFragment> NetIds = Chunk.GetFragmentView<FMassNetworkIDFragment>();
			const TArrayView<FVA_SwarmClientAnimFragment> Anims = Chunk.GetMutableFragmentView<FVA_SwarmClientAnimFragment>();
			for (FMassExecutionContext::FEntityIterator It = Chunk.CreateEntityIterator(); It; ++It)
			{
				const FVA_SwarmNetSampleFragment& Samples = SampleList[It];
				if (Samples.NumSamples == 0 || (bAnyHidden && S.Corpses.IsHidden(NetIds[It].NetID.GetValue())))
				{
					continue;
				}
				// Velocity from the oldest to the newest sample, which halves the position noise of two consecutive samples. The host facing comes with the
				// samples, so the drawn yaw picks the strafe clip.
				FVector2f Velocity = FVector2f::ZeroVector;
				if (Samples.NumSamples >= 2)
				{
					const FVA_SwarmNetSample& Newest = Samples.Samples[Samples.NumSamples - 1];
					const FVA_SwarmNetSample& Before = Samples.Samples[0];
					const float Span = Newest.Time - Before.Time;
					if (Span > UE_KINDA_SMALL_NUMBER)
					{
						Velocity = (Newest.Position - Before.Position) / Span;
					}
				}
				const FTransform& Transform = Transforms[It].GetTransform();
				const float Yaw = static_cast<float>(Transform.GetRotation().Rotator().Yaw);
				VA_SwarmRenderFeed::Append(
					S, Transform, Yaw, Anims[It], VA_SwarmRenderFeed::GetStateClip(Samples.Newest().State, Velocity, Yaw, Anims[It].Clip), Now);
			}
		});

	for (const FVA_SwarmCorpses::FCorpse& Corpse : S.Corpses.GetCorpses())
	{
		const int32 Death = VA_SwarmClip::FirstDeath + (Corpse.ClipAndLaunch & ~FVA_SwarmDeathRecord::LaunchFlag) % VA_SwarmClip::NumDeaths;
		const int32 Launch = (Corpse.ClipAndLaunch & FVA_SwarmDeathRecord::LaunchFlag) ? VA_SwarmClip::LaunchBit : 0;
		S.FeedPositions.Add(FVector3f(Corpse.Position.X, Corpse.Position.Y, S.FloorZ));
		S.FeedYaws.Add(static_cast<float>(VA_SwarmQuantize::UnpackAngle(Corpse.HitDirection)));
		S.FeedClips.Add(Death | Launch | (Corpse.HitDirection << VA_SwarmClip::HitDirectionShift));
		S.FeedClipStarts.Add(Corpse.StartTime);
	}

	UNiagaraDataInterfaceArrayFunctionLibrary::SetNiagaraArrayVector(Niagara, VA_SwarmRenderFeed::PositionsName, TConstArrayView<FVector3f>(S.FeedPositions));
	UNiagaraDataInterfaceArrayFunctionLibrary::SetNiagaraArrayFloat(Niagara, VA_SwarmRenderFeed::YawsName, S.FeedYaws);
	UNiagaraDataInterfaceArrayFunctionLibrary::SetNiagaraArrayInt32(Niagara, VA_SwarmRenderFeed::ClipsName, S.FeedClips);
	UNiagaraDataInterfaceArrayFunctionLibrary::SetNiagaraArrayFloat(Niagara, VA_SwarmRenderFeed::ClipStartsName, S.FeedClipStarts);
}
