// Copyright (c) 2026 Vanan Andreas.

#include "Net/VA_SwarmNetSerializers.h"

#include "AttributeSet.h"
#include "Iris/ReplicationState/PropertyNetSerializerInfoRegistry.h"
#include "Iris/Serialization/NetBitStreamReader.h"
#include "Iris/Serialization/NetBitStreamUtil.h"
#include "Iris/Serialization/NetBitStreamWriter.h"
#include "Iris/Serialization/NetSerializerDelegates.h"
#include "VA_SwarmGameState.h"
#include "VA_SwarmPlayerState.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(VA_SwarmNetSerializers)

namespace UE::Net
{
	struct FVA_SwarmPlayerNetStateNetSerializer
	{
		static const uint32 Version = 0;

		struct FQuantizedType
		{
			uint32 RespawnTenths;
			uint8 bDead;
			uint8 bTabHidden;
		};

		typedef FVA_SwarmPlayerNetState SourceType;
		typedef FQuantizedType QuantizedType;
		typedef FVA_SwarmPlayerNetStateNetSerializerConfig ConfigType;

		static const ConfigType DefaultConfig;

		static QuantizedType ToQuantized(const SourceType& Source)
		{
			// About 12 years of server time, far past any match
			constexpr float MaxSeconds = 4.0e8f;
			QuantizedType Value;
			Value.bDead = Source.bDead ? 1 : 0;
			Value.bTabHidden = Source.bTabHidden ? 1 : 0;
			Value.RespawnTenths = Source.bDead ? static_cast<uint32>(FMath::RoundToInt64(FMath::Clamp(Source.RespawnTime, 0.f, MaxSeconds) * 10.f)) : 0U;
			return Value;
		}

		static bool IsEqualQuantized(const QuantizedType& A, const QuantizedType& B)
		{
			return A.RespawnTenths == B.RespawnTenths && A.bDead == B.bDead && A.bTabHidden == B.bTabHidden;
		}

		static void Serialize(FNetSerializationContext& Context, const FNetSerializeArgs& Args)
		{
			const QuantizedType& Value = *reinterpret_cast<const QuantizedType*>(Args.Source);
			FNetBitStreamWriter* Writer = Context.GetBitStreamWriter();
			Writer->WriteBits(Value.bDead, 1U);
			Writer->WriteBits(Value.bTabHidden, 1U);
			if (Value.bDead)
			{
				WritePackedUint32(Writer, Value.RespawnTenths);
			}
		}

		static void Deserialize(FNetSerializationContext& Context, const FNetDeserializeArgs& Args)
		{
			FNetBitStreamReader* Reader = Context.GetBitStreamReader();
			QuantizedType& Target = *reinterpret_cast<QuantizedType*>(Args.Target);
			Target.bDead = static_cast<uint8>(Reader->ReadBits(1U));
			Target.bTabHidden = static_cast<uint8>(Reader->ReadBits(1U));
			Target.RespawnTenths = Target.bDead ? ReadPackedUint32(Reader) : 0U;
		}

		static void Quantize(FNetSerializationContext&, const FNetQuantizeArgs& Args)
		{
			*reinterpret_cast<QuantizedType*>(Args.Target) = ToQuantized(*reinterpret_cast<const SourceType*>(Args.Source));
		}

		static void Dequantize(FNetSerializationContext&, const FNetDequantizeArgs& Args)
		{
			const QuantizedType& Source = *reinterpret_cast<const QuantizedType*>(Args.Source);
			SourceType& Target = *reinterpret_cast<SourceType*>(Args.Target);
			Target.bDead = Source.bDead != 0;
			Target.bTabHidden = Source.bTabHidden != 0;
			Target.RespawnTime = static_cast<float>(Source.RespawnTenths) * 0.1f;
		}

		static bool IsEqual(FNetSerializationContext&, const FNetIsEqualArgs& Args)
		{
			if (Args.bStateIsQuantized)
			{
				return IsEqualQuantized(*reinterpret_cast<const QuantizedType*>(Args.Source0), *reinterpret_cast<const QuantizedType*>(Args.Source1));
			}
			// Respawn times within a tenth of a second send the same value
			return IsEqualQuantized(
				ToQuantized(*reinterpret_cast<const SourceType*>(Args.Source0)), ToQuantized(*reinterpret_cast<const SourceType*>(Args.Source1)));
		}

		static bool Validate(FNetSerializationContext&, const FNetValidateArgs& Args)
		{
			const SourceType& Source = *reinterpret_cast<const SourceType*>(Args.Source);
			return FMath::IsFinite(Source.RespawnTime) && Source.RespawnTime >= 0.f;
		}
	};

	struct FVA_SwarmMatchNetStateNetSerializer
	{
		static const uint32 Version = 0;

		static constexpr uint32 LivingBits = 4U;
		static constexpr uint8 MaxLiving = (1U << LivingBits) - 1U;
		static_assert(static_cast<uint8>(EVA_SwarmMatchPhase::GameOver) == 1, "EVA_SwarmMatchPhase needs more than 1 bit");

		struct FQuantizedType
		{
			uint8 Phase;
			uint8 LivingPlayers;
		};

		typedef FVA_SwarmMatchNetState SourceType;
		typedef FQuantizedType QuantizedType;
		typedef FVA_SwarmMatchNetStateNetSerializerConfig ConfigType;

		static const ConfigType DefaultConfig;

		static void Serialize(FNetSerializationContext& Context, const FNetSerializeArgs& Args)
		{
			const QuantizedType& Value = *reinterpret_cast<const QuantizedType*>(Args.Source);
			FNetBitStreamWriter* Writer = Context.GetBitStreamWriter();
			Writer->WriteBits(Value.Phase, 1U);
			Writer->WriteBits(Value.LivingPlayers, LivingBits);
		}

		static void Deserialize(FNetSerializationContext& Context, const FNetDeserializeArgs& Args)
		{
			FNetBitStreamReader* Reader = Context.GetBitStreamReader();
			QuantizedType& Target = *reinterpret_cast<QuantizedType*>(Args.Target);
			Target.Phase = static_cast<uint8>(Reader->ReadBits(1U));
			Target.LivingPlayers = static_cast<uint8>(Reader->ReadBits(LivingBits));
		}

		static void Quantize(FNetSerializationContext&, const FNetQuantizeArgs& Args)
		{
			const SourceType& Source = *reinterpret_cast<const SourceType*>(Args.Source);
			QuantizedType& Target = *reinterpret_cast<QuantizedType*>(Args.Target);
			Target.Phase = static_cast<uint8>(Source.Phase);
			Target.LivingPlayers = FMath::Min(Source.LivingPlayers, MaxLiving);
		}

		static void Dequantize(FNetSerializationContext&, const FNetDequantizeArgs& Args)
		{
			const QuantizedType& Source = *reinterpret_cast<const QuantizedType*>(Args.Source);
			SourceType& Target = *reinterpret_cast<SourceType*>(Args.Target);
			Target.Phase = static_cast<EVA_SwarmMatchPhase>(Source.Phase);
			Target.LivingPlayers = Source.LivingPlayers;
		}

		static bool IsEqual(FNetSerializationContext&, const FNetIsEqualArgs& Args)
		{
			if (Args.bStateIsQuantized)
			{
				const QuantizedType& A = *reinterpret_cast<const QuantizedType*>(Args.Source0);
				const QuantizedType& B = *reinterpret_cast<const QuantizedType*>(Args.Source1);
				return A.Phase == B.Phase && A.LivingPlayers == B.LivingPlayers;
			}
			const SourceType& A = *reinterpret_cast<const SourceType*>(Args.Source0);
			const SourceType& B = *reinterpret_cast<const SourceType*>(Args.Source1);
			return A.Phase == B.Phase && FMath::Min(A.LivingPlayers, MaxLiving) == FMath::Min(B.LivingPlayers, MaxLiving);
		}

		static bool Validate(FNetSerializationContext&, const FNetValidateArgs& Args)
		{
			const SourceType& Source = *reinterpret_cast<const SourceType*>(Args.Source);
			return static_cast<uint8>(Source.Phase) <= static_cast<uint8>(EVA_SwarmMatchPhase::GameOver);
		}
	};

	struct FVA_SwarmAttributeDataNetSerializer
	{
		static const uint32 Version = 0;

		// The float bits of the two values, so a round trip is exact
		struct FQuantizedType
		{
			uint32 Base;
			uint32 Current;
		};

		typedef FGameplayAttributeData SourceType;
		typedef FQuantizedType QuantizedType;
		typedef FVA_SwarmAttributeDataNetSerializerConfig ConfigType;

		static const ConfigType DefaultConfig;

		// True when the float is a whole number from 0 to 65535 with these exact bits, which leaves -0 and fractions to the 32-bit form
		static bool IsSmallWhole(uint32 Bits, uint16& OutWhole)
		{
			const float Value = FMath::AsFloat(Bits);
			if (!(Value >= 0.f && Value <= 65535.f))
			{
				return false;
			}
			OutWhole = static_cast<uint16>(Value);
			return FMath::AsUInt(static_cast<float>(OutWhole)) == Bits;
		}

		static void WriteValue(FNetBitStreamWriter* Writer, uint32 Bits)
		{
			uint16 Whole = 0;
			if (IsSmallWhole(Bits, Whole))
			{
				Writer->WriteBits(1U, 1U);
				Writer->WriteBits(Whole, 16U);
			}
			else
			{
				Writer->WriteBits(0U, 1U);
				Writer->WriteBits(Bits, 32U);
			}
		}

		static uint32 ReadValue(FNetBitStreamReader* Reader)
		{
			return Reader->ReadBits(1U) ? FMath::AsUInt(static_cast<float>(Reader->ReadBits(16U))) : Reader->ReadBits(32U);
		}

		static void Serialize(FNetSerializationContext& Context, const FNetSerializeArgs& Args)
		{
			const QuantizedType& Value = *reinterpret_cast<const QuantizedType*>(Args.Source);
			FNetBitStreamWriter* Writer = Context.GetBitStreamWriter();
			WriteValue(Writer, Value.Base);
			const bool bSame = Value.Current == Value.Base;
			Writer->WriteBits(bSame ? 1U : 0U, 1U);
			if (!bSame)
			{
				WriteValue(Writer, Value.Current);
			}
		}

		static void Deserialize(FNetSerializationContext& Context, const FNetDeserializeArgs& Args)
		{
			FNetBitStreamReader* Reader = Context.GetBitStreamReader();
			QuantizedType& Target = *reinterpret_cast<QuantizedType*>(Args.Target);
			Target.Base = ReadValue(Reader);
			Target.Current = Reader->ReadBits(1U) ? Target.Base : ReadValue(Reader);
		}

		static void Quantize(FNetSerializationContext&, const FNetQuantizeArgs& Args)
		{
			const SourceType& Source = *reinterpret_cast<const SourceType*>(Args.Source);
			QuantizedType& Target = *reinterpret_cast<QuantizedType*>(Args.Target);
			Target.Base = FMath::AsUInt(Source.GetBaseValue());
			Target.Current = FMath::AsUInt(Source.GetCurrentValue());
		}

		static void Dequantize(FNetSerializationContext&, const FNetDequantizeArgs& Args)
		{
			const QuantizedType& Source = *reinterpret_cast<const QuantizedType*>(Args.Source);
			SourceType& Target = *reinterpret_cast<SourceType*>(Args.Target);
			Target.SetBaseValue(FMath::AsFloat(Source.Base));
			Target.SetCurrentValue(FMath::AsFloat(Source.Current));
		}

		static bool IsEqual(FNetSerializationContext&, const FNetIsEqualArgs& Args)
		{
			if (Args.bStateIsQuantized)
			{
				const QuantizedType& A = *reinterpret_cast<const QuantizedType*>(Args.Source0);
				const QuantizedType& B = *reinterpret_cast<const QuantizedType*>(Args.Source1);
				return A.Base == B.Base && A.Current == B.Current;
			}
			const SourceType& A = *reinterpret_cast<const SourceType*>(Args.Source0);
			const SourceType& B = *reinterpret_cast<const SourceType*>(Args.Source1);
			return FMath::AsUInt(A.GetBaseValue()) == FMath::AsUInt(B.GetBaseValue())
				&& FMath::AsUInt(A.GetCurrentValue()) == FMath::AsUInt(B.GetCurrentValue());
		}

		static bool Validate(FNetSerializationContext&, const FNetValidateArgs&) { return true; }
	};

	UE_NET_IMPLEMENT_SERIALIZER(FVA_SwarmPlayerNetStateNetSerializer);
	UE_NET_IMPLEMENT_SERIALIZER(FVA_SwarmMatchNetStateNetSerializer);
	UE_NET_IMPLEMENT_SERIALIZER(FVA_SwarmAttributeDataNetSerializer);

	const FVA_SwarmPlayerNetStateNetSerializer::ConfigType FVA_SwarmPlayerNetStateNetSerializer::DefaultConfig;
	const FVA_SwarmMatchNetStateNetSerializer::ConfigType FVA_SwarmMatchNetStateNetSerializer::DefaultConfig;
	const FVA_SwarmAttributeDataNetSerializer::ConfigType FVA_SwarmAttributeDataNetSerializer::DefaultConfig;

	static const FName PropertyNetSerializerRegistry_NAME_VA_SwarmPlayerNetState("VA_SwarmPlayerNetState");
	UE_NET_IMPLEMENT_NAMED_STRUCT_NETSERIALIZER_INFO(PropertyNetSerializerRegistry_NAME_VA_SwarmPlayerNetState, FVA_SwarmPlayerNetStateNetSerializer);
	static const FName PropertyNetSerializerRegistry_NAME_VA_SwarmMatchNetState("VA_SwarmMatchNetState");
	UE_NET_IMPLEMENT_NAMED_STRUCT_NETSERIALIZER_INFO(PropertyNetSerializerRegistry_NAME_VA_SwarmMatchNetState, FVA_SwarmMatchNetStateNetSerializer);
	static const FName PropertyNetSerializerRegistry_NAME_GameplayAttributeData("GameplayAttributeData");
	UE_NET_IMPLEMENT_NAMED_STRUCT_NETSERIALIZER_INFO(PropertyNetSerializerRegistry_NAME_GameplayAttributeData, FVA_SwarmAttributeDataNetSerializer);

	// Adds the three to the Iris registry before it freezes
	class FVA_SwarmNetSerializerRegistryDelegates final : private FNetSerializerRegistryDelegates
	{
	public:
		virtual ~FVA_SwarmNetSerializerRegistryDelegates()
		{
			UE_NET_UNREGISTER_NETSERIALIZER_INFO(PropertyNetSerializerRegistry_NAME_VA_SwarmPlayerNetState);
			UE_NET_UNREGISTER_NETSERIALIZER_INFO(PropertyNetSerializerRegistry_NAME_VA_SwarmMatchNetState);
			UE_NET_UNREGISTER_NETSERIALIZER_INFO(PropertyNetSerializerRegistry_NAME_GameplayAttributeData);
		}

	private:
		virtual void OnPreFreezeNetSerializerRegistry() override
		{
			UE_NET_REGISTER_NETSERIALIZER_INFO(PropertyNetSerializerRegistry_NAME_VA_SwarmPlayerNetState);
			UE_NET_REGISTER_NETSERIALIZER_INFO(PropertyNetSerializerRegistry_NAME_VA_SwarmMatchNetState);
			UE_NET_REGISTER_NETSERIALIZER_INFO(PropertyNetSerializerRegistry_NAME_GameplayAttributeData);
		}
	};

	static FVA_SwarmNetSerializerRegistryDelegates VA_SwarmNetSerializerRegistryDelegates;
} // namespace UE::Net
