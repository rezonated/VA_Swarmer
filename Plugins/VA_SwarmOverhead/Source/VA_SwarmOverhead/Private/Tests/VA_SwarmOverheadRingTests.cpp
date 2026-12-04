// Copyright (c) 2026 Vanan Andreas.

#include "Misc/AutomationTest.h"
#include "VA_SwarmOverheadNumberRing.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace VA_SwarmOverheadRingTests
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter;

	FVA_OverheadNumberEntry At(float Time)
	{
		FVA_OverheadNumberEntry Entry;
		Entry.SpawnTime = Time;
		return Entry;
	}
} // namespace VA_SwarmOverheadRingTests

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVA_SwarmOverheadRingDirtyTest, "VA_Swarm.Overhead.Ring.DirtyRanges", VA_SwarmOverheadRingTests::Flags)

bool FVA_SwarmOverheadRingDirtyTest::RunTest(const FString& Parameters)
{
	using namespace VA_SwarmOverheadRingTests;
	FVA_SwarmOverheadNumberRing Ring(8);
	FVA_SwarmOverheadNumberRing::FRange Ranges[2];

	TestEqual(TEXT("nothing written"), Ring.GetDirtyRanges(Ranges), 0);

	for (int32 Index = 0; Index < 3; ++Index)
	{
		Ring.Add(At(static_cast<float>(Index)));
	}
	TestEqual(TEXT("no wrap: one range"), Ring.GetDirtyRanges(Ranges), 1);
	TestEqual(TEXT("no wrap: start"), Ranges[0].Start, 0);
	TestEqual(TEXT("no wrap: count"), Ranges[0].Count, 3);
	Ring.ClearDirty();

	for (int32 Index = 0; Index < 7; ++Index)
	{
		Ring.Add(At(3.f + Index));
	}
	TestEqual(TEXT("wrap: two ranges"), Ring.GetDirtyRanges(Ranges), 2);
	TestEqual(TEXT("wrap: first start"), Ranges[0].Start, 3);
	TestEqual(TEXT("wrap: first count"), Ranges[0].Count, 5);
	TestEqual(TEXT("wrap: second start"), Ranges[1].Start, 0);
	TestEqual(TEXT("wrap: second count"), Ranges[1].Count, 2);

	for (int32 Index = 0; Index < 20; ++Index)
	{
		Ring.Add(At(10.f + Index));
	}
	TestEqual(TEXT("overrun: one range"), Ring.GetDirtyRanges(Ranges), 1);
	TestEqual(TEXT("overrun: whole ring"), Ranges[0].Count, 8);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVA_SwarmOverheadRingLiveTest, "VA_Swarm.Overhead.Ring.LiveRanges", VA_SwarmOverheadRingTests::Flags)

bool FVA_SwarmOverheadRingLiveTest::RunTest(const FString& Parameters)
{
	using namespace VA_SwarmOverheadRingTests;
	FVA_SwarmOverheadNumberRing Ring(8);
	FVA_SwarmOverheadNumberRing::FRange Ranges[2];

	for (int32 Index = 0; Index < 6; ++Index)
	{
		Ring.Add(At(static_cast<float>(Index)));
	}
	Ring.Expire(2.f);
	TestEqual(TEXT("expired two"), Ring.GetLiveCount(), 4);
	TestEqual(TEXT("live without wrap"), Ring.GetLiveRanges(Ranges), 1);
	TestEqual(TEXT("live start"), Ranges[0].Start, 2);

	for (int32 Index = 0; Index < 4; ++Index)
	{
		Ring.Add(At(6.f + Index));
	}
	TestEqual(TEXT("full ring keeps capacity"), Ring.GetLiveCount(), 8);
	TestEqual(TEXT("live with wrap"), Ring.GetLiveRanges(Ranges), 2);
	TestEqual(TEXT("oldest live slot"), Ranges[0].Start, 2);
	TestEqual(TEXT("oldest live time"), Ring[Ranges[0].Start].SpawnTime, 2.f);

	Ring.Expire(100.f);
	TestEqual(TEXT("all expired"), Ring.GetLiveRanges(Ranges), 0);
	return true;
}

#endif
