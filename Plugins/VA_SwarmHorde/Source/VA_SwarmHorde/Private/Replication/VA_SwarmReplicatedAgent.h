// Copyright (c) 2026 Vanan Andreas.

#pragma once

#include "CoreMinimal.h"
#include "MassClientBubbleHandler.h"
#include "MassClientBubbleInfoBase.h"
#include "MassEntityTypes.h"
#include "MassReplicationTypes.h"
#include "VA_SwarmHordeTypes.h"
#include "VA_SwarmReplicatedAgent.generated.h"

// What a client gets for one fodder: 2 cm positions from the arena center, a yaw byte, the state, the move clip and the bar health. The arena is flat, so no
// height. Iris sends it through FVA_SwarmReplicatedAgentNetSerializer, which leaves out the template ID.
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

	// VA_SwarmClip: idle, run or a strafe clip, picked by the host from the fodder's true velocity
	UPROPERTY()
	uint8 Clip = VA_SwarmClip::Idle;

	// Writes the packed fields. Returns true when one of them changed.
	bool Pack(const FVector2f& Position, float YawDegrees, EVA_SwarmFodderState InState, uint8 InHealth, uint8 InClip);

	FVector2f GetPosition() const;
	float GetYawDegrees() const;
	EVA_SwarmFodderState GetState() const { return static_cast<EVA_SwarmFodderState>(State); }

	// True when the packed fields match. The network and template IDs are not compared.
	bool HasSameFields(const FVA_SwarmReplicatedAgent& Other) const
	{
		return X == Other.X && Y == Other.Y && Yaw == Other.Yaw && State == Other.State && Health == Other.Health && Clip == Other.Clip;
	}
};

namespace VA_SwarmReplication
{
	// Client handle indexes below this get fodder. The handle manager reuses freed indexes, so they stay below the client count.
	inline constexpr int32 MaxClients = VA_SwarmHorde::MaxPlayers;

	// The update interval of each distance band from a client's pawn, in seconds, and the outer distances of the near and middle bands squared
	struct FBands
	{
		float NearSquared = 0.f;
		float MiddleSquared = 0.f;
		double NearInterval = 0.0;
		double MiddleInterval = 0.0;
		double FarInterval = 0.0;
	};

	// True when a client that last got Sent at LastSendTime should get Current: at once when the state changed, otherwise when the interval of
	// the fodder's band has passed and a packed field changed. Comparing with what was last sent lets slow movement add up until it shows.
	bool NeedsSend(const FVA_SwarmReplicatedAgent& Sent, double LastSendTime, const FVA_SwarmReplicatedAgent& Current, double Now, float DistanceSquared,
		const FBands& Bands);
} // namespace VA_SwarmReplication

// Host. The fodder's agent handle in each client's bubble, by client handle index. Invalid until that client adds the fodder.
USTRUCT()
struct FVA_SwarmReplicationFragment : public FMassFragment
{
	GENERATED_BODY()

	FMassReplicatedAgentHandle Handles[VA_SwarmReplication::MaxClients];
};

USTRUCT()
struct FVA_SwarmFastArrayItem : public FMassFastArrayItemBase
{
	GENERATED_BODY()

	FVA_SwarmFastArrayItem() = default;
	FVA_SwarmFastArrayItem(const FVA_SwarmReplicatedAgent& InAgent, const FMassReplicatedAgentHandle InHandle)
		: FMassFastArrayItemBase(InHandle)
		, Agent(InAgent)
	{
	}

	// TClientBubbleHandlerBase requires this type name
	typedef FVA_SwarmReplicatedAgent FReplicatedAgentType;

	UPROPERTY()
	FVA_SwarmReplicatedAgent Agent;

	// Host only, not replicated: when the item was last marked dirty, for the update rate of its distance band
	double LastSendTime = 0.0;
};

// Client side of one bubble: spawns and updates the fodder mirror, and hands removals to the corpse list before the fodder goes
class FVA_SwarmClientBubbleHandler : public TClientBubbleHandlerBase<FVA_SwarmFastArrayItem>
{
public:
	typedef TClientBubbleHandlerBase<FVA_SwarmFastArrayItem> Super;

	int32 Num() const { return Agents ? Agents->Num() : 0; }

#if UE_REPLICATION_COMPILE_SERVER_CODE
	// RemoveAgentChecked, then gives the agent that moved into the freed slot the next ID after InOutLastReplicationID
	void RemoveAgentAndRenumber(FMassReplicatedAgentHandle Handle, int32& InOutLastReplicationID);
#endif

protected:
#if UE_REPLICATION_COMPILE_CLIENT_CODE
	virtual void PostReplicatedAdd(const TArrayView<int32> AddedIndices, int32 FinalSize) override;
	virtual void PostReplicatedChange(const TArrayView<int32> ChangedIndices, int32 FinalSize) override;
	virtual void PreReplicatedRemove(const TArrayView<int32> RemovedIndices, int32 FinalSize) override;

private:
	// Runs the removals of an update after its adds
	void RemovePending(int32 FinalSize);

	TArray<int32> PendingRemovals;
#endif
};

// One block of a client's fodder: a fast array the host replicates to that client
USTRUCT()
struct FVA_SwarmClientBubbleSerializer : public FMassClientBubbleSerializerBase
{
	GENERATED_BODY()

	FVA_SwarmClientBubbleSerializer() { Bubble.Initialize(Agents, *this); }

	bool NetDeltaSerialize(FNetDeltaSerializeInfo& DeltaParams)
	{
		return FFastArraySerializer::FastArrayDeltaSerialize<FVA_SwarmFastArrayItem, FVA_SwarmClientBubbleSerializer>(Agents, DeltaParams, *this);
	}

	FVA_SwarmClientBubbleHandler Bubble;

protected:
	UPROPERTY(Transient)
	TArray<FVA_SwarmFastArrayItem> Agents;
};

template <> struct TStructOpsTypeTraits<FVA_SwarmClientBubbleSerializer> : public TStructOpsTypeTraitsBase2<FVA_SwarmClientBubbleSerializer>
{
	enum
	{
		WithNetDeltaSerializer = true,
		WithCopy = false,
	};
};

// Carries one block of one client's fodder. Iris sends an object whose update does not fit one packet as a huge object and waits for its ack
// before the next send, so the next update holds a round trip of changes and is huge again. A block with all 63 fodder changed is about 700
// bytes, which fits one packet.
UCLASS(NotPlaceable)
class AVA_SwarmBlockCarrier : public AMassClientBubbleInfoBase
{
	GENERATED_BODY()

public:
	AVA_SwarmBlockCarrier(const FObjectInitializer& ObjectInitializer);

	FVA_SwarmClientBubbleHandler& GetBlock() { return Block.Bubble; }
	FVA_SwarmClientBubbleSerializer& GetSerializer() { return Block; }

protected:
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UPROPERTY(Replicated, Transient)
	FVA_SwarmClientBubbleSerializer Block;
};

// The host spawns one per player controller. It replicates only to its owner and carries that client's death records. The client's fodder go
// in blocks of at most 63, one per block carrier it spawns: Iris gives a fast array 63 change bits, and items 63 apart share a bit, so in a larger
// array a dirty item also resends the items that share its bit.
UCLASS()
class AVA_SwarmClientBubbleInfo : public AMassClientBubbleInfoBase
{
	GENERATED_BODY()

public:
	static constexpr int32 BlockSize = 63;

	// A handle keeps the block in the bits above the block's own 6 bit index, and handle indexes are int16
	static constexpr int32 MaxBlocks = 512;

	// Host. Adds the agent to the first block with room and spawns a carrier when every block is full. The handle names the block. Invalid
	// when MaxBlocks are full.
	FMassReplicatedAgentHandle AddAgent(FMassClientHandle Client, FMassEntityHandle Entity, FVA_SwarmReplicatedAgent& Agent);

	// Host. These take a handle AddAgent returned.
	FVA_SwarmFastArrayItem& GetAgentItem(FMassReplicatedAgentHandle Handle);
	void MarkAgentDirty(FMassReplicatedAgentHandle Handle, FVA_SwarmFastArrayItem& Item);
	void RemoveAgent(FMassReplicatedAgentHandle Handle);

	// Host to the owning client: deaths of fodder in this client's bubble, in one frame
	UFUNCTION(Client, Unreliable)
	void ClientReceiveDeaths(const TArray<FVA_SwarmDeathRecord>& Records);

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	FVA_SwarmClientBubbleHandler& GetBlock(int32 Block);

	// The block for a handle AddAgent returned. Changes the handle to the block's own handle.
	FVA_SwarmClientBubbleHandler& FindBlock(FMassReplicatedAgentHandle& InOutHandle);

	// Host
	UPROPERTY(Transient)
	TArray<TObjectPtr<AVA_SwarmBlockCarrier>> Carriers;

	// Host. Blocks before this one are full.
	int32 FirstOpenBlock = 0;
	// The last replication ID given to an agent of this client, shared by all blocks
	int32 LastReplicationID = 0;
	bool bWarnedFull = false;
};
