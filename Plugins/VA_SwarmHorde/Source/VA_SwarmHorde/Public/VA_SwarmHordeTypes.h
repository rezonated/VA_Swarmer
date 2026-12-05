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

	// Elites the rewind history keeps rows for
	inline constexpr int32 MaxElites = 32;
} // namespace VA_SwarmHorde

// Clip indices the fodder vertex animation reads
namespace VA_SwarmClip
{
	inline constexpr uint8 Idle = 0;
	inline constexpr uint8 Run = 1;
	inline constexpr uint8 Windup = 2;
	inline constexpr uint8 Attack = 3;
	inline constexpr uint8 Flinch = 4;
	inline constexpr uint8 FirstDeath = 5;
	inline constexpr uint8 NumDeaths = 3;
	// Jog clips for the seven directions after forward (Run), clockwise: forward right, right, back right, back, back left, left, forward left
	inline constexpr uint8 FirstStrafe = 8;

	// The idle, run and strafe clips loop. A flinch plays over them.
	inline constexpr bool IsLocomotion(uint8 Clip)
	{
		return Clip <= Run || Clip >= FirstStrafe;
	}

	// Run and the strafe clips
	inline constexpr bool IsJog(uint8 Clip)
	{
		return Clip == Run || Clip >= FirstStrafe;
	}

	// The jog clip for a walk direction relative to the facing: Run within 22.5 degrees of forward, otherwise the nearest strafe clip. A current
	// jog clip stays while the direction is within 37.5 degrees of its own, so a direction near a boundary does not flip between two clips.
	inline uint8 GetMoveClip(const FVector2f& Direction, float FacingYawDegrees, uint8 CurrentClip = Idle)
	{
		const float Relative = FMath::RadiansToDegrees(FMath::Atan2(Direction.Y, Direction.X)) - FacingYawDegrees;
		if (IsJog(CurrentClip))
		{
			const int32 CurrentIndex = CurrentClip == Run ? 0 : CurrentClip - FirstStrafe + 1;
			if (FMath::Abs(FRotator::NormalizeAxis(Relative - CurrentIndex * 45.f)) <= 37.5f)
			{
				return CurrentClip;
			}
		}
		const int32 Index = (FMath::RoundToInt(Relative / 45.f) % 8 + 8) % 8;
		return Index == 0 ? Run : static_cast<uint8>(FirstStrafe + Index - 1);
	}

	// A move clip as a client gets it from the host, a 4 bit index: 0 idle, 1 run, 2 to 8 the strafe clips
	inline constexpr uint8 NumMoveIndexes = 9;
	inline constexpr uint8 ToMoveIndex(uint8 Clip)
	{
		return Clip >= FirstStrafe ? static_cast<uint8>(Clip - FirstStrafe + 2) : Clip;
	}
	inline constexpr uint8 FromMoveIndex(uint8 Index)
	{
		return Index >= 2 ? static_cast<uint8>(FirstStrafe + Index - 2) : Index;
	}

	// Bit 8 of a render feed clip value: the body flies on an arc from the hit direction. Bits 16 to 23 hold that direction.
	inline constexpr int32 LaunchBit = 1 << 8;
	inline constexpr int32 HitDirectionShift = 16;
} // namespace VA_SwarmClip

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

// Host. The yaw the copy pass writes and the replicator sends. Locked from windup to the end of the attack, so the arc check uses it.
USTRUCT()
struct VA_SWARMHORDE_API FVA_SwarmFacingFragment : public FMassFragment
{
	GENERATED_BODY()

	// Degrees
	float Yaw = 0.f;
};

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

	// The host's move clip (VA_SwarmClip): idle, run or a strafe clip. Played in Move.
	uint8 Clip = VA_SwarmClip::Idle;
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

	// Arrival time of the newest sample the smoothing has seen, to catch new samples
	float AppliedTime = -1.f;

	int32 NumSamples = 0;

	// 1 while the fodder is near the local pawn and drawn by interpolation
	uint8 bNear = 0;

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

	// Host. The clip for the fodder's state and velocity before a flinch, which the replication processor sends to clients.
	uint8 StateClip = 0;

	// Set once the render feed has drawn this fodder
	bool bFed = false;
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

// A fodder hit on a player at its hit moment, after the range and arc check
struct FVA_SwarmAttackEvent
{
	FVector Position = FVector::ZeroVector;
	uint32 NetId = 0;

	// Index in the horde's player list
	int32 Player = INDEX_NONE;
};

struct FVA_SwarmDamageResult
{
	// The fodder at the hit, on the floor
	FVector Position = FVector::ZeroVector;

	// False when no live fodder has the network id
	bool bHit = false;
	bool bKilled = false;
};

// A fodder's network id and floor position, for the bench spikes
struct FVA_SwarmFodderSample
{
	FVector2f Position = FVector2f::ZeroVector;
	uint32 NetId = 0;
};

// The render feed of one frame, one entry per drawn fodder and body. Clip values pack the clip, the launch bit and the hit direction.
struct FVA_SwarmRenderFeedView
{
	TConstArrayView<FVector3f> Positions;
	TConstArrayView<float> Yaws;
	TConstArrayView<int32> Clips;
	TConstArrayView<float> ClipStarts;
};
