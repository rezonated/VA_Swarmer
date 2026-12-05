// Copyright (c) 2026 Vanan Andreas.

#include "VA_SwarmOverheadGatherProcessor.h"

#include "Engine/World.h"
#include "MassCommonFragments.h"
#include "MassExecutionContext.h"
#include "VA_SwarmBarTypes.h"
#include "VA_SwarmOverheadSubsystem.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(VA_SwarmOverheadGatherProcessor)

namespace VA_SwarmOverheadGather
{
	// The delayed fill holds this long after a hit, then falls to the health
	constexpr float DelayedHoldSeconds = 0.3f;

	// In 0 to 255 health units, so a full delayed fill empties in 0.6 s
	constexpr float DelayedFallPerSecond = 425.f;
} // namespace VA_SwarmOverheadGather

UVA_SwarmOverheadGatherProcessor::UVA_SwarmOverheadGatherProcessor() : VisibleQuery(*this)
{
	ExecutionFlags = static_cast<uint8>(EProcessorExecutionFlags::AllNetModes);
	ProcessingPhase = EMassProcessingPhase::FrameEnd;
}

void UVA_SwarmOverheadGatherProcessor::ConfigureQueries(const TSharedRef<FMassEntityManager>& EntityManager)
{
	VisibleQuery.AddRequirement<FTransformFragment>(EMassFragmentAccess::ReadOnly);
	VisibleQuery.AddRequirement<FVA_SwarmBarFragment>(EMassFragmentAccess::ReadWrite);
	VisibleQuery.AddTagRequirement<FVA_SwarmBarVisibleTag>(EMassFragmentPresence::All);
}

void UVA_SwarmOverheadGatherProcessor::Execute(FMassEntityManager& EntityManager, FMassExecutionContext& Context)
{
	using namespace VA_SwarmOverheadGather;
	const double StartSeconds = FPlatformTime::Seconds();
	const UWorld* World = EntityManager.GetWorld();
	if (!World)
	{
		return;
	}

	// Without the subsystem (a dedicated server) the tags still expire, so fodder do not stay in the tagged archetype
	UVA_SwarmOverheadSubsystem* Overhead = World->GetSubsystem<UVA_SwarmOverheadSubsystem>();
	TArray<FVA_OverheadBarInstance>* Bars = Overhead ? &Overhead->GetFodderBars() : nullptr;
	TArray<float>* HitTimes = Overhead ? &Overhead->GetFodderHitTimes() : nullptr;
	if (Bars)
	{
		Bars->Reset();
		HitTimes->Reset();
	}

	const float Now = World->GetTimeSeconds();
	const float BarSeconds = UVA_SwarmOverheadSubsystem::GetBarSeconds();
	const int32 FallStep = FMath::Max(1, FMath::CeilToInt32(DelayedFallPerSecond * Context.GetDeltaTimeSeconds()));

	VisibleQuery.ForEachEntityChunk(Context,
		[Bars, HitTimes, Now, BarSeconds, FallStep](FMassExecutionContext& Chunk)
		{
			const TConstArrayView<FTransformFragment> Transforms = Chunk.GetFragmentView<FTransformFragment>();
			const TArrayView<FVA_SwarmBarFragment> BarFragments = Chunk.GetMutableFragmentView<FVA_SwarmBarFragment>();
			for (FMassExecutionContext::FEntityIterator It = Chunk.CreateEntityIterator(); It; ++It)
			{
				FVA_SwarmBarFragment& Bar = BarFragments[It];
				const float SinceHit = Now - Bar.LastHitTime;
				// A dead fodder's bar hides at once
				if (SinceHit > BarSeconds || Bar.Health == 0)
				{
					Chunk.Defer().RemoveTag<FVA_SwarmBarVisibleTag>(Chunk.GetEntity(It));
					continue;
				}
				if (Bar.DelayedHealth < Bar.Health)
				{
					Bar.DelayedHealth = Bar.Health;
				}
				else if (SinceHit > DelayedHoldSeconds)
				{
					Bar.DelayedHealth = static_cast<uint8>(FMath::Max<int32>(Bar.Health, Bar.DelayedHealth - FallStep));
				}
				if (Bars)
				{
					FVA_OverheadBarInstance& Instance = Bars->AddDefaulted_GetRef();
					Instance.Anchor = FVector3f(Transforms[It].GetTransform().GetLocation());
					Instance.Health = Bar.Health;
					Instance.DelayedHealth = Bar.DelayedHealth;
					Instance.Style = Bar.Style;
					Instance.Flags = Bar.Flags;
					HitTimes->Add(Bar.LastHitTime);
				}
			}
		});

	if (Overhead)
	{
		Overhead->AddGatherTime(FPlatformTime::Seconds() - StartSeconds);
	}
}
