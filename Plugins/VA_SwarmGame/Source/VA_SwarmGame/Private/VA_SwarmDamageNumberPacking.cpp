// Copyright (c) 2026 Vanan Andreas.

#include "VA_SwarmDamageNumberPacking.h"

#include "VA_SwarmQuantize.h"

int32 VA_SwarmDamageNumberPacking::Pack(TConstArrayView<FVA_SwarmDamageNumber> Numbers, int32 MaxNumbers, TArray<uint8>& Out)
{
	const int32 Count = FMath::Clamp(MaxNumbers, 0, Numbers.Num());
	Out.Reserve(Out.Num() + Count * BytesPerNumber);
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const FVA_SwarmDamageNumber& Number = Numbers[Index];
		const uint16 X = static_cast<uint16>(VA_SwarmQuantize::PackPosition(Number.Position.X));
		const uint16 Y = static_cast<uint16>(VA_SwarmQuantize::PackPosition(Number.Position.Y));
		const uint16 Amount = static_cast<uint16>(FMath::Clamp(FMath::CeilToInt32(Number.Amount), 0, static_cast<int32>(MAX_uint16)));
		const uint8 Bytes[BytesPerNumber] = {
			static_cast<uint8>(X & 0xFF),
			static_cast<uint8>(X >> 8),
			static_cast<uint8>(Y & 0xFF),
			static_cast<uint8>(Y >> 8),
			static_cast<uint8>(Amount & 0xFF),
			static_cast<uint8>(Amount >> 8),
			static_cast<uint8>(Number.Flags),
		};
		Out.Append(Bytes, BytesPerNumber);
	}
	return Count;
}

void VA_SwarmDamageNumberPacking::Unpack(TConstArrayView<uint8> Bytes, float Z, TArray<FVA_SwarmDamageNumber>& Out)
{
	const int32 Count = Bytes.Num() / BytesPerNumber;
	Out.Reserve(Out.Num() + Count);
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const uint8* Data = Bytes.GetData() + Index * BytesPerNumber;
		const int16 X = static_cast<int16>(Data[0] | (Data[1] << 8));
		const int16 Y = static_cast<int16>(Data[2] | (Data[3] << 8));
		FVA_SwarmDamageNumber& Number = Out.AddDefaulted_GetRef();
		Number.Position = FVector3f(static_cast<float>(VA_SwarmQuantize::UnpackPosition(X)), static_cast<float>(VA_SwarmQuantize::UnpackPosition(Y)), Z);
		Number.Amount = static_cast<float>(Data[4] | (Data[5] << 8));
		Number.Flags = static_cast<EVA_SwarmDamageNumberFlags>(Data[6]);
	}
}
