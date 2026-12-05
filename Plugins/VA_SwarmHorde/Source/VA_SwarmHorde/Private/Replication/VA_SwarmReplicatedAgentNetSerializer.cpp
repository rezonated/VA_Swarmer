// Copyright (c) 2026 Vanan Andreas.

#include "Replication/VA_SwarmReplicatedAgentNetSerializer.h"

#include "Iris/ReplicationState/PropertyNetSerializerInfoRegistry.h"
#include "Iris/Serialization/NetBitStreamReader.h"
#include "Iris/Serialization/NetBitStreamUtil.h"
#include "Iris/Serialization/NetBitStreamWriter.h"
#include "Iris/Serialization/NetSerializerDelegates.h"
#include "Replication/VA_SwarmReplicatedAgent.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(VA_SwarmReplicatedAgentNetSerializer)

namespace UE::Net
{
	// Writes a fodder as its packed network id and 55 bits. The template ID is not sent: every fodder has the same one, and the client bubble
	// handler sets it.
	struct FVA_SwarmReplicatedAgentNetSerializer
	{
		static const uint32 Version = 0;

		struct FQuantizedType
		{
			uint32 NetID;
			uint16 X;
			uint16 Y;
			uint8 Yaw;
			uint8 State;
			uint8 Health;
			uint8 Clip;
		};

		typedef FVA_SwarmReplicatedAgent SourceType;
		typedef FQuantizedType QuantizedType;
		typedef FVA_SwarmReplicatedAgentNetSerializerConfig ConfigType;

		static const ConfigType DefaultConfig;

		static void Serialize(FNetSerializationContext&, const FNetSerializeArgs& Args);
		static void Deserialize(FNetSerializationContext&, const FNetDeserializeArgs& Args);

		static void Quantize(FNetSerializationContext&, const FNetQuantizeArgs& Args);
		static void Dequantize(FNetSerializationContext&, const FNetDequantizeArgs& Args);

		static bool IsEqual(FNetSerializationContext&, const FNetIsEqualArgs& Args);
		static bool Validate(FNetSerializationContext&, const FNetValidateArgs& Args);

		class FNetSerializerRegistryDelegates final : private UE::Net::FNetSerializerRegistryDelegates
		{
		public:
			virtual ~FNetSerializerRegistryDelegates();

		private:
			virtual void OnPreFreezeNetSerializerRegistry() override;
		};

		static FVA_SwarmReplicatedAgentNetSerializer::FNetSerializerRegistryDelegates NetSerializerRegistryDelegates;
	};

	UE_NET_IMPLEMENT_SERIALIZER(FVA_SwarmReplicatedAgentNetSerializer);

	const FVA_SwarmReplicatedAgentNetSerializer::ConfigType FVA_SwarmReplicatedAgentNetSerializer::DefaultConfig;
	FVA_SwarmReplicatedAgentNetSerializer::FNetSerializerRegistryDelegates FVA_SwarmReplicatedAgentNetSerializer::NetSerializerRegistryDelegates;

	namespace VA_SwarmAgentBits
	{
		constexpr uint32 State = 3U;
		constexpr uint32 MaxState = static_cast<uint32>(EVA_SwarmFodderState::Recover);
		static_assert(MaxState < (1U << State), "EVA_SwarmFodderState needs more bits");
		constexpr uint32 Clip = 4U;
		static_assert(VA_SwarmClip::NumMoveIndexes <= (1U << Clip), "The move clips need more bits");
	} // namespace VA_SwarmAgentBits

	void FVA_SwarmReplicatedAgentNetSerializer::Serialize(FNetSerializationContext& Context, const FNetSerializeArgs& Args)
	{
		const QuantizedType& Value = *reinterpret_cast<const QuantizedType*>(Args.Source);
		FNetBitStreamWriter* Writer = Context.GetBitStreamWriter();
		WritePackedUint32(Writer, Value.NetID);
		Writer->WriteBits(Value.X, 16U);
		Writer->WriteBits(Value.Y, 16U);
		Writer->WriteBits(Value.Yaw, 8U);
		Writer->WriteBits(Value.State, VA_SwarmAgentBits::State);
		Writer->WriteBits(Value.Health, 8U);
		Writer->WriteBits(VA_SwarmClip::ToMoveIndex(Value.Clip), VA_SwarmAgentBits::Clip);
	}

	void FVA_SwarmReplicatedAgentNetSerializer::Deserialize(FNetSerializationContext& Context, const FNetDeserializeArgs& Args)
	{
		FNetBitStreamReader* Reader = Context.GetBitStreamReader();
		QuantizedType& Target = *reinterpret_cast<QuantizedType*>(Args.Target);
		Target.NetID = ReadPackedUint32(Reader);
		Target.X = static_cast<uint16>(Reader->ReadBits(16U));
		Target.Y = static_cast<uint16>(Reader->ReadBits(16U));
		Target.Yaw = static_cast<uint8>(Reader->ReadBits(8U));
		// Three bits can hold values past the last state
		Target.State = static_cast<uint8>(FMath::Min(Reader->ReadBits(VA_SwarmAgentBits::State), VA_SwarmAgentBits::MaxState));
		Target.Health = static_cast<uint8>(Reader->ReadBits(8U));
		// Four bits can hold indexes past the last strafe clip
		Target.Clip = VA_SwarmClip::FromMoveIndex(static_cast<uint8>(FMath::Min(Reader->ReadBits(VA_SwarmAgentBits::Clip), VA_SwarmClip::NumMoveIndexes - 1U)));
	}

	void FVA_SwarmReplicatedAgentNetSerializer::Quantize(FNetSerializationContext&, const FNetQuantizeArgs& Args)
	{
		const SourceType& Source = *reinterpret_cast<const SourceType*>(Args.Source);
		QuantizedType& Target = *reinterpret_cast<QuantizedType*>(Args.Target);
		Target.NetID = static_cast<uint32>(Source.GetNetID().GetValue());
		Target.X = static_cast<uint16>(Source.X);
		Target.Y = static_cast<uint16>(Source.Y);
		Target.Yaw = Source.Yaw;
		Target.State = Source.State;
		Target.Health = Source.Health;
		Target.Clip = Source.Clip;
	}

	void FVA_SwarmReplicatedAgentNetSerializer::Dequantize(FNetSerializationContext&, const FNetDequantizeArgs& Args)
	{
		const QuantizedType& Source = *reinterpret_cast<const QuantizedType*>(Args.Source);
		SourceType& Target = *reinterpret_cast<SourceType*>(Args.Target);
		Target.SetNetID(FMassNetworkID(Source.NetID));
		Target.X = static_cast<int16>(Source.X);
		Target.Y = static_cast<int16>(Source.Y);
		Target.Yaw = Source.Yaw;
		Target.State = Source.State;
		Target.Health = Source.Health;
		Target.Clip = Source.Clip;
	}

	bool FVA_SwarmReplicatedAgentNetSerializer::IsEqual(FNetSerializationContext&, const FNetIsEqualArgs& Args)
	{
		if (Args.bStateIsQuantized)
		{
			const QuantizedType& A = *reinterpret_cast<const QuantizedType*>(Args.Source0);
			const QuantizedType& B = *reinterpret_cast<const QuantizedType*>(Args.Source1);
			return A.NetID == B.NetID && A.X == B.X && A.Y == B.Y && A.Yaw == B.Yaw && A.State == B.State && A.Health == B.Health && A.Clip == B.Clip;
		}
		const SourceType& A = *reinterpret_cast<const SourceType*>(Args.Source0);
		const SourceType& B = *reinterpret_cast<const SourceType*>(Args.Source1);
		return A.GetNetID() == B.GetNetID() && A.X == B.X && A.Y == B.Y && A.Yaw == B.Yaw && A.State == B.State && A.Health == B.Health && A.Clip == B.Clip;
	}

	bool FVA_SwarmReplicatedAgentNetSerializer::Validate(FNetSerializationContext&, const FNetValidateArgs& Args)
	{
		const SourceType& Source = *reinterpret_cast<const SourceType*>(Args.Source);
		return Source.State <= VA_SwarmAgentBits::MaxState && VA_SwarmClip::IsLocomotion(Source.Clip)
			&& VA_SwarmClip::ToMoveIndex(Source.Clip) < VA_SwarmClip::NumMoveIndexes;
	}

	static const FName PropertyNetSerializerRegistry_NAME_VA_SwarmReplicatedAgent("VA_SwarmReplicatedAgent");
	UE_NET_IMPLEMENT_NAMED_STRUCT_NETSERIALIZER_INFO(PropertyNetSerializerRegistry_NAME_VA_SwarmReplicatedAgent, FVA_SwarmReplicatedAgentNetSerializer);

	FVA_SwarmReplicatedAgentNetSerializer::FNetSerializerRegistryDelegates::~FNetSerializerRegistryDelegates()
	{
		UE_NET_UNREGISTER_NETSERIALIZER_INFO(PropertyNetSerializerRegistry_NAME_VA_SwarmReplicatedAgent);
	}

	void FVA_SwarmReplicatedAgentNetSerializer::FNetSerializerRegistryDelegates::OnPreFreezeNetSerializerRegistry()
	{
		UE_NET_REGISTER_NETSERIALIZER_INFO(PropertyNetSerializerRegistry_NAME_VA_SwarmReplicatedAgent);
	}
} // namespace UE::Net
