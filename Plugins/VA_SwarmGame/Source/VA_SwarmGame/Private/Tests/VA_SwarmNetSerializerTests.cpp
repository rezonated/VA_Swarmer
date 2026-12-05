// Copyright (c) 2026 Vanan Andreas.

#include "AttributeSet.h"
#include "GAS/VA_SwarmAttributeSets.h"
#include "Iris/ReplicationState/ReplicationStateDescriptor.h"
#include "Iris/ReplicationState/ReplicationStateDescriptorBuilder.h"
#include "Iris/Serialization/NetBitStreamReader.h"
#include "Iris/Serialization/NetBitStreamWriter.h"
#include "Iris/Serialization/NetSerializationContext.h"
#include "Misc/AutomationTest.h"
#include "Net/VA_SwarmNetSerializers.h"
#include "VA_SwarmGameState.h"
#include "VA_SwarmGameTestFlags.h"
#include "VA_SwarmPlayerState.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace VA_SwarmNetSerializerTests
{
	// Quantizes, writes, reads and dequantizes Source into Target with an Iris serializer. Returns the bits written.
	template <typename T> uint32 RoundTrip(const UE::Net::FNetSerializer& Serializer, const T& Source, T& Target)
	{
		using namespace UE::Net;
		alignas(16) uint8 Written[32] = {};
		alignas(16) uint8 Read[32] = {};
		check(Serializer.QuantizedTypeSize <= sizeof(Written));
		uint8 Bytes[32] = {};

		FNetBitStreamWriter Writer;
		Writer.InitBytes(Bytes, sizeof(Bytes));
		FNetSerializationContext WriteContext(&Writer);
		FNetQuantizeArgs QuantizeArgs;
		QuantizeArgs.Version = Serializer.Version;
		QuantizeArgs.NetSerializerConfig = Serializer.DefaultConfig;
		QuantizeArgs.Source = NetSerializerValuePointer(&Source);
		QuantizeArgs.Target = NetSerializerValuePointer(Written);
		Serializer.Quantize(WriteContext, QuantizeArgs);
		FNetSerializeArgs SerializeArgs;
		SerializeArgs.Version = Serializer.Version;
		SerializeArgs.NetSerializerConfig = Serializer.DefaultConfig;
		SerializeArgs.Source = NetSerializerValuePointer(Written);
		Serializer.Serialize(WriteContext, SerializeArgs);
		Writer.CommitWrites();
		const uint32 Bits = Writer.GetPosBits();

		FNetBitStreamReader Reader;
		Reader.InitBits(Bytes, Bits);
		FNetSerializationContext ReadContext(&Reader);
		FNetDeserializeArgs DeserializeArgs;
		DeserializeArgs.Version = Serializer.Version;
		DeserializeArgs.NetSerializerConfig = Serializer.DefaultConfig;
		DeserializeArgs.Target = NetSerializerValuePointer(Read);
		Serializer.Deserialize(ReadContext, DeserializeArgs);
		FNetDequantizeArgs DequantizeArgs;
		DequantizeArgs.Version = Serializer.Version;
		DequantizeArgs.NetSerializerConfig = Serializer.DefaultConfig;
		DequantizeArgs.Source = NetSerializerValuePointer(Read);
		DequantizeArgs.Target = NetSerializerValuePointer(&Target);
		Serializer.Dequantize(ReadContext, DequantizeArgs);
		return Bits;
	}

	// True when a replicated property declared in the class uses the serializer, that is, when Iris found it in its registry. Super classes are left
	// out: their object references need a running replication system to build.
	bool ClassUsesSerializer(UClass* Class, const UE::Net::FNetSerializer& Serializer)
	{
		UE::Net::FReplicationStateDescriptorBuilder::FParameters Parameters;
		Parameters.IncludeSuper = false;
		UE::Net::FReplicationStateDescriptorBuilder::FResult Descriptors;
		UE::Net::FReplicationStateDescriptorBuilder::CreateDescriptorsForClass(Descriptors, Class, Parameters);
		for (const TRefCountPtr<const UE::Net::FReplicationStateDescriptor>& Descriptor : Descriptors)
		{
			for (uint32 Index = 0; Index < Descriptor->MemberCount; ++Index)
			{
				if (Descriptor->MemberSerializerDescriptors[Index].Serializer == &Serializer)
				{
					return true;
				}
			}
		}
		return false;
	}
} // namespace VA_SwarmNetSerializerTests

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVA_SwarmNetSerializersRegisteredTest, "VA_Swarm.Game.Net.SerializersRegistered", VA_SwarmGameTests::TestFlags)

bool FVA_SwarmNetSerializersRegisteredTest::RunTest(const FString& Parameters)
{
	using namespace VA_SwarmNetSerializerTests;
	TestTrue(
		TEXT("player state"), ClassUsesSerializer(AVA_SwarmPlayerState::StaticClass(), UE_NET_GET_SERIALIZER(UE::Net::FVA_SwarmPlayerNetStateNetSerializer)));
	TestTrue(TEXT("game state"), ClassUsesSerializer(AVA_SwarmGameState::StaticClass(), UE_NET_GET_SERIALIZER(UE::Net::FVA_SwarmMatchNetStateNetSerializer)));
	TestTrue(TEXT("health set"), ClassUsesSerializer(UVA_SwarmHealthSet::StaticClass(), UE_NET_GET_SERIALIZER(UE::Net::FVA_SwarmAttributeDataNetSerializer)));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVA_SwarmPlayerNetStateSerializerTest, "VA_Swarm.Game.Net.PlayerStateSerializer", VA_SwarmGameTests::TestFlags)

bool FVA_SwarmPlayerNetStateSerializerTest::RunTest(const FString& Parameters)
{
	const UE::Net::FNetSerializer& Serializer = UE_NET_GET_SERIALIZER(UE::Net::FVA_SwarmPlayerNetStateNetSerializer);
	FVA_SwarmPlayerNetState Alive;
	Alive.bTabHidden = true;
	Alive.RespawnTime = 123.f;
	FVA_SwarmPlayerNetState Out;
	TestEqual(TEXT("alive is 2 bits"), VA_SwarmNetSerializerTests::RoundTrip(Serializer, Alive, Out), 2U);
	TestTrue(TEXT("tab hidden"), Out.bTabHidden);
	TestFalse(TEXT("alive"), Out.bDead);
	TestEqual(TEXT("no respawn time while alive"), Out.RespawnTime, 0.f);

	FVA_SwarmPlayerNetState Dead;
	Dead.bDead = true;
	Dead.RespawnTime = 754.36f;
	VA_SwarmNetSerializerTests::RoundTrip(Serializer, Dead, Out);
	TestTrue(TEXT("dead"), Out.bDead);
	TestFalse(TEXT("not tab hidden"), Out.bTabHidden);
	TestTrue(TEXT("respawn time to a tenth"), FMath::IsNearlyEqual(Out.RespawnTime, 754.4f, 0.01f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVA_SwarmMatchNetStateSerializerTest, "VA_Swarm.Game.Net.MatchStateSerializer", VA_SwarmGameTests::TestFlags)

bool FVA_SwarmMatchNetStateSerializerTest::RunTest(const FString& Parameters)
{
	const UE::Net::FNetSerializer& Serializer = UE_NET_GET_SERIALIZER(UE::Net::FVA_SwarmMatchNetStateNetSerializer);
	FVA_SwarmMatchNetState In;
	In.Phase = EVA_SwarmMatchPhase::GameOver;
	In.LivingPlayers = 3;
	FVA_SwarmMatchNetState Out;
	TestEqual(TEXT("5 bits"), VA_SwarmNetSerializerTests::RoundTrip(Serializer, In, Out), 5U);
	TestEqual(TEXT("phase"), Out.Phase, EVA_SwarmMatchPhase::GameOver);
	TestEqual(TEXT("living"), Out.LivingPlayers, static_cast<uint8>(3));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVA_SwarmAttributeDataSerializerTest, "VA_Swarm.Game.Net.AttributeDataSerializer", VA_SwarmGameTests::TestFlags)

bool FVA_SwarmAttributeDataSerializerTest::RunTest(const FString& Parameters)
{
	const UE::Net::FNetSerializer& Serializer = UE_NET_GET_SERIALIZER(UE::Net::FVA_SwarmAttributeDataNetSerializer);
	FGameplayAttributeData Whole(1000.f);
	FGameplayAttributeData Out;
	TestEqual(TEXT("whole health with current equal to base is 18 bits"), VA_SwarmNetSerializerTests::RoundTrip(Serializer, Whole, Out), 18U);
	TestEqual(TEXT("base"), Out.GetBaseValue(), 1000.f);
	TestEqual(TEXT("current"), Out.GetCurrentValue(), 1000.f);

	FGameplayAttributeData Mixed(250.f);
	Mixed.SetCurrentValue(-12.5f);
	TestEqual(TEXT("fraction and negative take the 32-bit form"), VA_SwarmNetSerializerTests::RoundTrip(Serializer, Mixed, Out), 17U + 1U + 33U);
	TestEqual(TEXT("base exact"), Out.GetBaseValue(), 250.f);
	TestEqual(TEXT("current exact"), Out.GetCurrentValue(), -12.5f);

	FGameplayAttributeData Large(70000.25f);
	VA_SwarmNetSerializerTests::RoundTrip(Serializer, Large, Out);
	TestEqual(TEXT("large value exact"), Out.GetBaseValue(), 70000.25f);
	return true;
}

#endif
