// Copyright (c) 2026 Vanan Andreas.

#pragma once

#include "Components/ActorComponent.h"
#include "CoreMinimal.h"
#include "VA_SwarmHordeTypes.h"

#include "VA_SwarmSpikeS8.generated.h"

/** A fodder's network id and the position the client drew it at */
USTRUCT()
struct FVA_SwarmS8Sample
{
	GENERATED_BODY()

	UPROPERTY()
	FVector2f Position = FVector2f::ZeroVector;

	UPROPERTY()
	uint32 NetId = 0;
};

// Spike S8. The host adds it to each remote player's controller when started with -SwarmSpikeS8. The owning client sends the drawn positions of the
// fodder within weapon reach of its pawn ten times a second. The host reads each fodder's rewind history at the view time it estimates for that
// client, the time the target provider rewinds that client's sweeps to, and logs the 95th percentile of the distance every 30 s. Pass line: at most
// 30 cm with 100 ms of latency each way and 1% loss.
UCLASS()
class UVA_SwarmSpikeS8Component : public UActorComponent
{
	GENERATED_BODY()

public:
	UVA_SwarmSpikeS8Component();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	UFUNCTION(Server, Unreliable)
	void ServerSamples(const TArray<FVA_SwarmS8Sample>& Samples);

private:
	void SendSamples();
	void LogErrors();

	/** Client */
	TArray<FVA_SwarmFodderSample> Fodder;
	TArray<FVA_SwarmS8Sample> Outgoing;
	double NextSendTime = 0.0;

	/** Host: distances in cm, and the round trips the view times used */
	TArray<float> Errors;
	TArray<float> Sorted;
	double RoundTripSum = 0.0;

	/** Host: mean error when the history is read at each fixed age instead of the estimated view time, to find the age that fits best */
	static constexpr int32 NumAges = 14;
	double AgeErrorSums[NumAges] = {};
	int32 AgeCounts[NumAges] = {};
	int32 Batches = 0;
	double NextLogTime = 0.0;
};
