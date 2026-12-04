// Copyright (c) 2026 Vanan Andreas.

#pragma once

#include "CoreMinimal.h"
#include "Iris/Serialization/NetSerializer.h"
#include "VA_SwarmReplicatedAgentNetSerializer.generated.h"

// FVA_SwarmReplicatedAgentNetSerializer has no settings
USTRUCT()
struct FVA_SwarmReplicatedAgentNetSerializerConfig : public FNetSerializerConfig
{
	GENERATED_BODY()
};

namespace UE::Net
{
	UE_NET_DECLARE_SERIALIZER(FVA_SwarmReplicatedAgentNetSerializer, VA_SWARMHORDE_API);
}
