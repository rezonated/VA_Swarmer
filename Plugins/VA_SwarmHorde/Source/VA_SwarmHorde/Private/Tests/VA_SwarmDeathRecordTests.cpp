// Copyright (c) 2026 Vanan Andreas.

#include "Misc/AutomationTest.h"
#include "VA_SwarmCorpses.h"
#include "VA_SwarmHordeTestFlags.h"
#include "VA_SwarmQuantize.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace VA_SwarmCorpsesTests
{
	FVA_SwarmDeathRecord MakeRecord(uint32 NetId, float X, float Y)
	{
		FVA_SwarmDeathRecord Record;
		Record.NetId = NetId;
		Record.X = VA_SwarmQuantize::PackPosition(X);
		Record.Y = VA_SwarmQuantize::PackPosition(Y);
		Record.HitDirection = 64;
		return Record;
	}
} // namespace VA_SwarmCorpsesTests

// A record before the removal: one body at once, and the live fodder hidden until the removal
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVA_SwarmCorpsesRecordFirstTest, "VA_Swarm.Horde.DeathRecords.RecordBeforeRemoval", VA_SwarmHordeTests::TestFlags)

bool FVA_SwarmCorpsesRecordFirstTest::RunTest(const FString& Parameters)
{
	FVA_SwarmCorpses Corpses;
	Corpses.Init(1024, 4.f, 0.5f);
	Corpses.AddRecord(VA_SwarmCorpsesTests::MakeRecord(7, 100.f, 200.f), 1.f);
	TestEqual(TEXT("body at once"), Corpses.GetCorpses().Num(), 1);
	TestTrue(TEXT("live fodder hidden"), Corpses.IsHidden(7));
	TestTrue(TEXT("body at the record"), Corpses.GetCorpses()[0].Position.Equals(FVector2f(100.f, 200.f), 1.f));
	TestEqual(TEXT("hit direction"), Corpses.GetCorpses()[0].HitDirection, static_cast<uint8>(64));

	Corpses.AddRemoval(7, FVector2f(90.f, 190.f), 1.1f);
	TestFalse(TEXT("not hidden after the removal"), Corpses.IsHidden(7));
	Corpses.Update(2.f, {});
	TestEqual(TEXT("no second body"), Corpses.GetCorpses().Num(), 1);
	return true;
}

// A removal before its record: no body until the record, which comes within the wait. The removal keeps its last pose for the feed meanwhile.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVA_SwarmCorpsesRemovalFirstTest, "VA_Swarm.Horde.DeathRecords.RecordAfterRemoval", VA_SwarmHordeTests::TestFlags)

bool FVA_SwarmCorpsesRemovalFirstTest::RunTest(const FString& Parameters)
{
	FVA_SwarmCorpses Corpses;
	Corpses.Init(1024, 4.f, 0.5f);
	Corpses.AddRemoval(7, FVector2f(90.f, 190.f), 1.f, 45.f, 3, 0.8f);
	Corpses.Update(1.2f, {});
	TestEqual(TEXT("no body while waiting"), Corpses.GetCorpses().Num(), 0);
	TestEqual(TEXT("one waiting removal"), Corpses.GetWaiting().Num(), 1);
	TestEqual(TEXT("waiting yaw"), Corpses.GetWaiting()[0].Yaw, 45.f);
	TestEqual(TEXT("waiting clip"), Corpses.GetWaiting()[0].Clip, static_cast<uint8>(3));
	TestEqual(TEXT("waiting clip start"), Corpses.GetWaiting()[0].ClipStart, 0.8f);
	Corpses.AddRecord(VA_SwarmCorpsesTests::MakeRecord(7, 100.f, 200.f), 1.3f);
	TestEqual(TEXT("body from the record"), Corpses.GetCorpses().Num(), 1);
	TestEqual(TEXT("not waiting after the record"), Corpses.GetWaiting().Num(), 0);
	TestFalse(TEXT("nothing hidden"), Corpses.IsHidden(7));
	Corpses.Update(2.f, {});
	TestEqual(TEXT("no body from the removal"), Corpses.GetCorpses().Num(), 1);
	return true;
}

// A removal with no record: a body in place after the wait, hit from the nearest player. Bodies go after their life and past the cap.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVA_SwarmCorpsesNoRecordTest, "VA_Swarm.Horde.DeathRecords.NoRecord", VA_SwarmHordeTests::TestFlags)

bool FVA_SwarmCorpsesNoRecordTest::RunTest(const FString& Parameters)
{
	FVA_SwarmCorpses Corpses;
	Corpses.Init(3, 4.f, 0.5f);
	const FVector2f Players[] = {FVector2f(0.f, 0.f), FVector2f(5000.f, 0.f)};
	Corpses.AddRemoval(7, FVector2f(100.f, 0.f), 1.f);
	Corpses.Update(1.4f, Players);
	TestEqual(TEXT("waits for the record"), Corpses.GetCorpses().Num(), 0);
	Corpses.Update(1.5f, Players);
	TestEqual(TEXT("body after the wait"), Corpses.GetCorpses().Num(), 1);
	TestTrue(TEXT("in place"), Corpses.GetCorpses()[0].Position.Equals(FVector2f(100.f, 0.f), 0.01f));
	TestEqual(TEXT("hit from the nearest player, at -X"), Corpses.GetCorpses()[0].HitDirection, VA_SwarmQuantize::PackAngle(180.0));

	Corpses.Update(5.5f, Players);
	TestEqual(TEXT("gone after its life"), Corpses.GetCorpses().Num(), 0);

	for (uint32 NetId = 1; NetId <= 5; ++NetId)
	{
		Corpses.AddRecord(VA_SwarmCorpsesTests::MakeRecord(NetId, NetId * 10.f, 0.f), 6.f + NetId * 0.01f);
	}
	TestEqual(TEXT("cap"), Corpses.GetCorpses().Num(), 3);
	TestTrue(TEXT("oldest dropped first"), Corpses.GetCorpses()[0].Position.Equals(FVector2f(30.f, 0.f), 1.f));
	return true;
}

// A removal whose fodder comes back gets no body
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVA_SwarmCorpsesCancelTest, "VA_Swarm.Horde.DeathRecords.RemovalCancelled", VA_SwarmHordeTests::TestFlags)

bool FVA_SwarmCorpsesCancelTest::RunTest(const FString& Parameters)
{
	FVA_SwarmCorpses Corpses;
	Corpses.Init(1024, 4.f, 0.5f);
	Corpses.AddRemoval(7, FVector2f(90.f, 190.f), 1.f);
	Corpses.CancelRemoval(7);
	Corpses.Update(2.f, {});
	TestEqual(TEXT("no body"), Corpses.GetCorpses().Num(), 0);
	return true;
}

#endif
