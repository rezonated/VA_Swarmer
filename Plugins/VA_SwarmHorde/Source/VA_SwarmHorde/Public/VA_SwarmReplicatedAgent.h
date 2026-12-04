// Copyright (c) 2026 Vanan Andreas.

#pragma once

#include "CoreMinimal.h"
#include "MassReplicationTypes.h"
#include "VA_SwarmHordeTypes.h"
#include "VA_SwarmReplicatedAgent.generated.h"

// What a client gets for one fodder: 2 cm positions from the arena center, a yaw byte, the state and the bar health. The arena is flat, so no
// height.
USTRUCT()
struct VA_SWARMHORDE_API FVA_SwarmReplicatedAgent : public FReplicatedAgentBase
{
	GENERATED_BODY()

	UPROPERTY()
	int16 X = 0;

	UPROPERTY()
	int16 Y = 0;

	UPROPERTY()
	uint8 Yaw = 0;

	UPROPERTY()
	uint8 State = 0;

	UPROPERTY()
	uint8 Health = 255;

	// Writes the packed fields. Returns true when one of them changed.
	bool Pack(const FVector2f& Position, float YawDegrees, EVA_SwarmFodderState InState, uint8 InHealth);

	FVector2f GetPosition() const;
	float GetYawDegrees() const;
	EVA_SwarmFodderState GetState() const { return static_cast<EVA_SwarmFodderState>(State); }
};
