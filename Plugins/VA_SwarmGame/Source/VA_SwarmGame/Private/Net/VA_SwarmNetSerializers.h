// Copyright (c) 2026 Vanan Andreas.

#pragma once

#include "CoreMinimal.h"
#include "Iris/Serialization/NetSerializer.h"
#include "VA_SwarmNetSerializers.generated.h"

// The serializers below have no settings
USTRUCT()
struct FVA_SwarmPlayerNetStateNetSerializerConfig : public FNetSerializerConfig
{
	GENERATED_BODY()
};

USTRUCT()
struct FVA_SwarmMatchNetStateNetSerializerConfig : public FNetSerializerConfig
{
	GENERATED_BODY()
};

USTRUCT()
struct FVA_SwarmAttributeDataNetSerializerConfig : public FNetSerializerConfig
{
	GENERATED_BODY()
};

// Iris serializers for the replicated state outside the horde, registered by struct name like FVA_SwarmReplicatedAgentNetSerializer
namespace UE::Net
{
	// FVA_SwarmPlayerNetState: the dead and tab hidden flags as bits, and the respawn time in tenths of a second only while dead
	UE_NET_DECLARE_SERIALIZER(FVA_SwarmPlayerNetStateNetSerializer, VA_SWARMGAME_API);

	// FVA_SwarmMatchNetState: the phase in 1 bit and the living players in 4
	UE_NET_DECLARE_SERIALIZER(FVA_SwarmMatchNetStateNetSerializer, VA_SWARMGAME_API);

	// FGameplayAttributeData (GAS), lossless: a whole value from 0 to 65535 in 17 bits, any other value in 33, and the current value in 1 bit
	// when it equals the base value
	UE_NET_DECLARE_SERIALIZER(FVA_SwarmAttributeDataNetSerializer, VA_SWARMGAME_API);
} // namespace UE::Net
