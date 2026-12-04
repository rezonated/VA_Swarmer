// Copyright (c) 2026 Vanan Andreas.

#pragma once

#include "CoreMinimal.h"
#include "Mass/EntityElementTypes.h"
#include "VA_SwarmHordeTypes.generated.h"

UENUM()
enum class EVA_SwarmFodderState : uint8
{
	// Following the flow field or seeking a slot
	Move,

	// Standing in an outer slot
	Wait,

	// In an inner slot with a token, before the hit moment
	Windup,
	Attack,
	Recover
};

namespace VA_SwarmHorde
{
	// FVA_SwarmBrainFragment::TargetPlayer and Slot when there is none
	inline constexpr uint8 NoPlayer = 0xFF;
	inline constexpr uint8 NoSlot = 0xFF;

	// Players the horde tracks at once
	inline constexpr int32 MaxPlayers = 8;
} // namespace VA_SwarmHorde

USTRUCT()
struct VA_SWARMHORDE_API FVA_SwarmFodderTag : public FMassTag
{
	GENERATED_BODY()
};

// Host. Position and velocity in the floor plane, the only data steering touches every frame.
USTRUCT()
struct VA_SWARMHORDE_API FVA_SwarmMoveFragment : public FMassFragment
{
	GENERATED_BODY()

	FVector2f Position = FVector2f::ZeroVector;
	FVector2f Velocity = FVector2f::ZeroVector;
};
static_assert(sizeof(FVA_SwarmMoveFragment) == 16);

// Host. The fodder's state machine.
USTRUCT()
struct VA_SWARMHORDE_API FVA_SwarmBrainFragment : public FMassFragment
{
	GENERATED_BODY()

	// Seconds left in the current state
	float StateTimer = 0.f;

	// Index in the horde's player list
	uint8 TargetPlayer = VA_SwarmHorde::NoPlayer;

	// Index in the target player's ring slots
	uint8 Slot = VA_SwarmHorde::NoSlot;

	EVA_SwarmFodderState State = EVA_SwarmFodderState::Move;

	// 1 while the fodder holds one of its target's tokens
	uint8 bHasToken = 0;
};
static_assert(sizeof(FVA_SwarmBrainFragment) == 8);

// Host
USTRUCT()
struct VA_SWARMHORDE_API FVA_SwarmHealthFragment : public FMassFragment
{
	GENERATED_BODY()

	float Health = 100.f;
};

// One replicated state of a fodder as a client received it
struct FVA_SwarmNetSample
{
	FVector2f Position = FVector2f::ZeroVector;
	float Yaw = 0.f;

	// World time the update arrived
	float Time = 0.f;
	EVA_SwarmFodderState State = EVA_SwarmFodderState::Move;
};

// Client. The last three replicated states, newest last, and the correction still to fade out.
USTRUCT()
struct VA_SWARMHORDE_API FVA_SwarmNetSampleFragment : public FMassFragment
{
	GENERATED_BODY()

	static constexpr int32 MaxSamples = 3;

	FVA_SwarmNetSample Samples[MaxSamples];

	// Drawn position minus the position the samples give, faded to zero
	FVector2f Error = FVector2f::ZeroVector;

	int32 NumSamples = 0;

	void AddSample(const FVA_SwarmNetSample& Sample);
	const FVA_SwarmNetSample& Newest() const { return Samples[NumSamples - 1]; }
};

// Client and host view. What the fodder's mesh plays.
USTRUCT()
struct VA_SWARMHORDE_API FVA_SwarmClientAnimFragment : public FMassFragment
{
	GENERATED_BODY()

	float ClipStartTime = 0.f;

	// World time of the last local flinch, set by this machine's own hits
	float FlinchTime = -1000.f;

	uint8 Clip = 0;
};

// One fodder death as the host sends it to clients: 10 bytes on the wire
USTRUCT()
struct VA_SWARMHORDE_API FVA_SwarmDeathRecord
{
	GENERATED_BODY()

	static constexpr uint8 LaunchFlag = 0x80;

	UPROPERTY()
	uint32 NetId = 0;

	// VA_SwarmQuantize positions
	UPROPERTY()
	int16 X = 0;

	UPROPERTY()
	int16 Y = 0;

	// VA_SwarmQuantize angle the hit came from
	UPROPERTY()
	uint8 HitDirection = 0;

	// The death clip in the low bits, LaunchFlag for a body that flies
	UPROPERTY()
	uint8 ClipAndLaunch = 0;
};
