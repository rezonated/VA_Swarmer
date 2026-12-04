// Copyright (c) 2026 Vanan Andreas.

#pragma once

#include "CoreMinimal.h"
#include "MassClientBubbleHandler.h"
#include "MassClientBubbleInfoBase.h"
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

protected:
#if UE_REPLICATION_COMPILE_CLIENT_CODE
	virtual void PostReplicatedAdd(const TArrayView<int32> AddedIndices, int32 FinalSize) override;
	virtual void PostReplicatedChange(const TArrayView<int32> ChangedIndices, int32 FinalSize) override;
	virtual void PreReplicatedRemove(const TArrayView<int32> RemovedIndices, int32 FinalSize) override;
#endif
};

// One per client: the fast array of fodder the host replicates to that client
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

// The host spawns one per player controller. It replicates only to its owner and carries that client's death records.
UCLASS()
class AVA_SwarmClientBubbleInfo : public AMassClientBubbleInfoBase
{
	GENERATED_BODY()

public:
	AVA_SwarmClientBubbleInfo(const FObjectInitializer& ObjectInitializer);

	FVA_SwarmClientBubbleSerializer& GetAgentSerializer() { return AgentSerializer; }

	// Host to the owning client: deaths of fodder in this client's bubble, in one frame
	UFUNCTION(Client, Unreliable)
	void ClientReceiveDeaths(const TArray<FVA_SwarmDeathRecord>& Records);

protected:
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UPROPERTY(Replicated, Transient)
	FVA_SwarmClientBubbleSerializer AgentSerializer;
};
