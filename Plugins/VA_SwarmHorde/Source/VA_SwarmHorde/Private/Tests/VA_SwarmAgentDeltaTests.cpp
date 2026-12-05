// Copyright (c) 2026 Vanan Andreas.

#include "Iris/Serialization/NetBitStreamReader.h"
#include "Iris/Serialization/NetBitStreamWriter.h"
#include "Iris/Serialization/NetSerializationContext.h"
#include "Misc/AutomationTest.h"
#include "Replication/VA_SwarmReplicatedAgent.h"
#include "Replication/VA_SwarmReplicatedAgentNetSerializer.h"
#include "VA_SwarmHordeTestFlags.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace VA_SwarmAgentDeltaTests
{
	// Writes Current as a delta from Prev with the fodder serializer and reads it back into Out. Returns the bits written.
	uint32 RoundTrip(const FVA_SwarmReplicatedAgent& Prev, const FVA_SwarmReplicatedAgent& Current, FVA_SwarmReplicatedAgent& Out)
	{
		using namespace UE::Net;
		const FNetSerializer& Serializer = UE_NET_GET_SERIALIZER(FVA_SwarmReplicatedAgentNetSerializer);
		alignas(16) uint8 PrevQuantized[32] = {};
		alignas(16) uint8 Written[32] = {};
		alignas(16) uint8 Read[32] = {};
		check(Serializer.QuantizedTypeSize <= sizeof(Written));
		uint8 Bytes[64] = {};

		FNetBitStreamWriter Writer;
		Writer.InitBytes(Bytes, sizeof(Bytes));
		FNetSerializationContext WriteContext(&Writer);
		const auto Quantize = [&Serializer, &WriteContext](const FVA_SwarmReplicatedAgent& Source, uint8* Target)
		{
			FNetQuantizeArgs Args;
			Args.Version = Serializer.Version;
			Args.NetSerializerConfig = Serializer.DefaultConfig;
			Args.Source = NetSerializerValuePointer(&Source);
			Args.Target = NetSerializerValuePointer(Target);
			Serializer.Quantize(WriteContext, Args);
		};
		Quantize(Prev, PrevQuantized);
		Quantize(Current, Written);
		FNetSerializeDeltaArgs SerializeArgs;
		SerializeArgs.Version = Serializer.Version;
		SerializeArgs.NetSerializerConfig = Serializer.DefaultConfig;
		SerializeArgs.Source = NetSerializerValuePointer(Written);
		SerializeArgs.Prev = NetSerializerValuePointer(PrevQuantized);
		Serializer.SerializeDelta(WriteContext, SerializeArgs);
		Writer.CommitWrites();
		const uint32 Bits = Writer.GetPosBits();

		FNetBitStreamReader Reader;
		Reader.InitBits(Bytes, Bits);
		FNetSerializationContext ReadContext(&Reader);
		FNetDeserializeDeltaArgs DeserializeArgs;
		DeserializeArgs.Version = Serializer.Version;
		DeserializeArgs.NetSerializerConfig = Serializer.DefaultConfig;
		DeserializeArgs.Target = NetSerializerValuePointer(Read);
		DeserializeArgs.Prev = NetSerializerValuePointer(PrevQuantized);
		Serializer.DeserializeDelta(ReadContext, DeserializeArgs);
		FNetDequantizeArgs DequantizeArgs;
		DequantizeArgs.Version = Serializer.Version;
		DequantizeArgs.NetSerializerConfig = Serializer.DefaultConfig;
		DequantizeArgs.Source = NetSerializerValuePointer(Read);
		DequantizeArgs.Target = NetSerializerValuePointer(&Out);
		Serializer.Dequantize(ReadContext, DequantizeArgs);
		return Bits;
	}

	FVA_SwarmReplicatedAgent Make(uint32 NetId, int16 X, int16 Y, uint8 Yaw, uint8 Health, uint8 State = 0, uint8 Clip = VA_SwarmClip::Idle)
	{
		FVA_SwarmReplicatedAgent Agent;
		Agent.SetNetID(FMassNetworkID(NetId));
		Agent.X = X;
		Agent.Y = Y;
		Agent.Yaw = Yaw;
		Agent.Health = Health;
		Agent.State = State;
		Agent.Clip = Clip;
		return Agent;
	}

	bool Same(const FVA_SwarmReplicatedAgent& A, const FVA_SwarmReplicatedAgent& B)
	{
		return A.HasSameFields(B) && A.GetNetID() == B.GetNetID();
	}
} // namespace VA_SwarmAgentDeltaTests

// A fodder written against the state the client acked: unchanged fields cost a bit, small steps a few
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVA_SwarmAgentDeltaTest, "VA_Swarm.Horde.Net.AgentDelta", VA_SwarmHordeTests::TestFlags)

bool FVA_SwarmAgentDeltaTest::RunTest(const FString& Parameters)
{
	using namespace VA_SwarmAgentDeltaTests;
	const FVA_SwarmReplicatedAgent Prev = Make(1234, 100, -200, 250, 200);
	FVA_SwarmReplicatedAgent Out;

	// Id 1 bit, X, Y and yaw 2 bits each, state, health and clip 1 bit each
	TestEqual(TEXT("unchanged bits"), RoundTrip(Prev, Prev, Out), 10U);
	TestTrue(TEXT("unchanged fields"), Same(Out, Prev));

	// 20 and -30 units fit 6 bits, and yaw 250 to 5 is a step of 11 the short way round, which also fits 6
	const FVA_SwarmReplicatedAgent Step = Make(1234, 120, -230, 5, 200);
	TestEqual(TEXT("small step bits"), RoundTrip(Prev, Step, Out), 1U + 8U + 8U + 8U + 3U);
	TestTrue(TEXT("small step fields"), Same(Out, Step));

	const FVA_SwarmReplicatedAgent Moved = Make(1234, 300, -500, 250, 200);
	RoundTrip(Prev, Moved, Out);
	TestTrue(TEXT("9 bit step fields"), Same(Out, Moved));

	const FVA_SwarmReplicatedAgent Other = Make(99999, -32000, 32000, 128, 10, 2, VA_SwarmClip::Idle);
	RoundTrip(Prev, Other, Out);
	TestTrue(TEXT("another fodder in the slot"), Same(Out, Other));
	return true;
}

#endif
