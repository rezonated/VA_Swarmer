// Copyright (c) 2026 Vanan Andreas.

#pragma once

#include "CoreMinimal.h"
#include "VA_SwarmHordeTypes.h"

// Where a client draws a fodder from its replicated samples
namespace VA_SwarmSmoothing
{
	// Updates further apart than this say nothing about the current velocity
	inline constexpr float MaxVelocitySampleTime = 1.f;
	inline constexpr float MaxSpeed = 2000.f;

	// From the newest two samples. Zero in the Wait state, so standing fodder do not overshoot.
	inline FVector2f GetVelocity(const FVA_SwarmNetSampleFragment& Samples)
	{
		if (Samples.NumSamples < 2 || Samples.Newest().State == EVA_SwarmFodderState::Wait)
		{
			return FVector2f::ZeroVector;
		}
		const FVA_SwarmNetSample& Newest = Samples.Samples[Samples.NumSamples - 1];
		const FVA_SwarmNetSample& Before = Samples.Samples[Samples.NumSamples - 2];
		const float Span = Newest.Time - Before.Time;
		if (Span <= UE_KINDA_SMALL_NUMBER || Span > MaxVelocitySampleTime)
		{
			return FVector2f::ZeroVector;
		}
		return ((Newest.Position - Before.Position) / Span).GetClampedToMaxSize(MaxSpeed);
	}

	// Far fodder: the newest sample moved along the velocity for the time since it arrived, at most Cap seconds
	inline FVector2f Extrapolate(const FVA_SwarmNetSampleFragment& Samples, float Now, float Cap)
	{
		const FVA_SwarmNetSample& Newest = Samples.Newest();
		return Newest.Position + GetVelocity(Samples) * FMath::Clamp(Now - Newest.Time, 0.f, Cap);
	}

	// Near fodder: the position at RenderTime between the two samples around it. Past the newest sample, extrapolation for at most Cap seconds.
	inline FVector2f Interpolate(const FVA_SwarmNetSampleFragment& Samples, float RenderTime, float Cap)
	{
		if (RenderTime >= Samples.Newest().Time)
		{
			return Extrapolate(Samples, RenderTime, Cap);
		}
		for (int32 Index = Samples.NumSamples - 1; Index > 0; --Index)
		{
			const FVA_SwarmNetSample& After = Samples.Samples[Index];
			const FVA_SwarmNetSample& Before = Samples.Samples[Index - 1];
			if (RenderTime >= Before.Time)
			{
				const float Span = After.Time - Before.Time;
				const float Alpha = Span > UE_KINDA_SMALL_NUMBER ? (RenderTime - Before.Time) / Span : 1.f;
				return FMath::Lerp(Before.Position, After.Position, Alpha);
			}
		}
		return Samples.Samples[0].Position;
	}
} // namespace VA_SwarmSmoothing
