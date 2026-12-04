// Copyright (c) 2026 Vanan Andreas.

#include "Misc/AutomationTest.h"
#include "VA_SwarmDamageNumberPacking.h"
#include "VA_SwarmGameTestFlags.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVA_SwarmDamageNumberPackTest, "VA_Swarm.Game.DamageNumbers.Packing", VA_SwarmGameTests::TestFlags)

bool FVA_SwarmDamageNumberPackTest::RunTest(const FString& Parameters)
{
	TArray<FVA_SwarmDamageNumber> Numbers;
	Numbers.Add({FVector3f(1234.f, -4567.f, 90.f), 41.2f, EVA_SwarmDamageNumberFlags::Heavy});
	Numbers.Add({FVector3f(-90000.f, 3.f, 0.f), 99999.f, EVA_SwarmDamageNumberFlags::Taken});

	TArray<uint8> Bytes;
	TestEqual(TEXT("packed count"), VA_SwarmDamageNumberPacking::Pack(Numbers, 64, Bytes), 2);
	TestEqual(TEXT("7 bytes each"), Bytes.Num(), 14);

	TArray<FVA_SwarmDamageNumber> Out;
	VA_SwarmDamageNumberPacking::Unpack(Bytes, 200.f, Out);
	TestEqual(TEXT("unpacked count"), Out.Num(), 2);
	TestTrue(TEXT("position within a step"), FMath::Abs(Out[0].Position.X - 1234.f) <= 1.f && FMath::Abs(Out[0].Position.Y + 4567.f) <= 1.f);
	TestEqual(TEXT("height from the receiver"), Out[0].Position.Z, 200.f);
	TestEqual(TEXT("amount rounds up"), Out[0].Amount, 42.f);
	TestEqual(TEXT("flags"), Out[0].Flags, EVA_SwarmDamageNumberFlags::Heavy);
	TestEqual(TEXT("far positions clamp"), Out[1].Position.X, static_cast<float>(MIN_int16 * 2));
	TestEqual(TEXT("large amounts clamp"), Out[1].Amount, static_cast<float>(MAX_uint16));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVA_SwarmDamageNumberLimitTest, "VA_Swarm.Game.DamageNumbers.PerRpcLimit", VA_SwarmGameTests::TestFlags)

bool FVA_SwarmDamageNumberLimitTest::RunTest(const FString& Parameters)
{
	TArray<FVA_SwarmDamageNumber> Numbers;
	Numbers.SetNum(100);
	TArray<uint8> Bytes;
	TestEqual(TEXT("at most the limit"), VA_SwarmDamageNumberPacking::Pack(Numbers, 64, Bytes), 64);
	TestEqual(TEXT("bytes for the limit"), Bytes.Num(), 64 * VA_SwarmDamageNumberPacking::BytesPerNumber);
	return true;
}

#endif
