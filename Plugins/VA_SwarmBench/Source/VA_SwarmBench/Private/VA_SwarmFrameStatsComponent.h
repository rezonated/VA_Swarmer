// Copyright (c) 2026 Vanan Andreas.

#pragma once

#include "Components/ActorComponent.h"
#include "CoreMinimal.h"

#include "VA_SwarmFrameStatsComponent.generated.h"

/** One second of a client's frames, sent to the host because a browser tab cannot write files */
USTRUCT()
struct FVA_SwarmFrameReport
{
	GENERATED_BODY()

	/** 95th percentile frame time of the second */
	UPROPERTY()
	float P95Ms = 0.f;

	/** Frames in the second */
	UPROPERTY()
	uint16 Frames = 0;

	/** Frames over the 16.7 ms budget of Goal 2 */
	UPROPERTY()
	uint16 SlowFrames = 0;
};

/**
 * Added by the host to every remote player's controller. On the owning client it measures each frame and sends one
 * report per second through an unreliable server RPC. The host's bench subsystem writes the reports into its CSV.
 */
UCLASS()
class UVA_SwarmFrameStatsComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UVA_SwarmFrameStatsComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	UFUNCTION(Server, Unreliable)
	void ServerReport(FVA_SwarmFrameReport Report);

private:
	/** Frame times of the current second, capacity kept between seconds */
	TArray<float> FrameMs;

	double SecondStart = 0.0;
};
