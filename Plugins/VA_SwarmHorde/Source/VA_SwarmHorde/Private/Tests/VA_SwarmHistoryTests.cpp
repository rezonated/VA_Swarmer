// Copyright (c) 2026 Vanan Andreas.

#include "Misc/AutomationTest.h"
#include "VA_SwarmHistory.h"
#include "VA_SwarmHordeTestFlags.h"

#if WITH_DEV_AUTOMATION_TESTS

// Row 0 moves 10 cm per 0.1 s snapshot. A rewind between snapshots blends the two around it.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVA_SwarmHistoryInterpolationTest, "VA_Swarm.Horde.History.Interpolation", VA_SwarmHordeTests::TestFlags)

bool FVA_SwarmHistoryInterpolationTest::RunTest(const FString& Parameters)
{
	FVA_SwarmHistory History;
	History.Init(4, 1);
	FVector2f Position;
	TestFalse(TEXT("nothing before the first snapshot"), History.Sample(0, 0.0, Position));

	for (int32 Step = 0; Step < 6; ++Step)
	{
		History.BeginSnapshot(Step * 0.1);
		History.Write(0, FVector2f(Step * 10.f, 0.f));
	}

	// Four snapshots kept: 0.2 to 0.5
	TestTrue(TEXT("sample"), History.Sample(0, 0.35, Position));
	TestTrue(TEXT("halfway between 0.3 and 0.4"), Position.Equals(FVector2f(35.f, 0.f), 0.01f));
	History.Sample(0, 0.5, Position);
	TestTrue(TEXT("on the newest"), Position.Equals(FVector2f(50.f, 0.f), 0.01f));
	History.Sample(0, 0.9, Position);
	TestTrue(TEXT("after the newest"), Position.Equals(FVector2f(50.f, 0.f), 0.01f));
	History.Sample(0, 0.0, Position);
	TestTrue(TEXT("before the oldest kept"), Position.Equals(FVector2f(20.f, 0.f), 0.01f));

	// An unwritten row keeps its last position
	History.BeginSnapshot(0.6);
	History.Sample(0, 0.55, Position);
	TestTrue(TEXT("not written"), Position.Equals(FVector2f(50.f, 0.f), 0.01f));

	History.EnsureRows(3);
	History.Sample(0, 0.35, Position);
	TestTrue(TEXT("growing keeps the rows"), Position.Equals(FVector2f(35.f, 0.f), 0.01f));
	return true;
}

// Row 0 held a target until 0.2, then a new one spawned in it. Rewinds to before the spawn read the new target's first snapshot.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVA_SwarmHistorySpawnClampTest, "VA_Swarm.Horde.History.SpawnClamp", VA_SwarmHordeTests::TestFlags)

bool FVA_SwarmHistorySpawnClampTest::RunTest(const FString& Parameters)
{
	FVA_SwarmHistory History;
	History.Init(10, 1);
	History.BeginSnapshot(0.0);
	History.Write(0, FVector2f(-500.f, 0.f));
	History.BeginSnapshot(0.1);
	History.Write(0, FVector2f(-500.f, 0.f));

	History.SetSpawnTime(0, 0.15);
	FVector2f Position;
	TestFalse(TEXT("no snapshot since the spawn"), History.Sample(0, 0.0, Position));

	History.BeginSnapshot(0.2);
	History.Write(0, FVector2f(300.f, 0.f));
	History.BeginSnapshot(0.3);
	History.Write(0, FVector2f(400.f, 0.f));

	TestTrue(TEXT("sample"), History.Sample(0, 0.05, Position));
	TestTrue(TEXT("before the spawn"), Position.Equals(FVector2f(300.f, 0.f), 0.01f));
	History.Sample(0, 0.16, Position);
	TestTrue(TEXT("between the spawn and its first snapshot"), Position.Equals(FVector2f(300.f, 0.f), 0.01f));
	History.Sample(0, 0.25, Position);
	TestTrue(TEXT("after the spawn"), Position.Equals(FVector2f(350.f, 0.f), 0.01f));
	return true;
}

// Row 0 held a target in the snapshot at 0.1, and a new target spawned in it later in the same frame, so its spawn time is also 0.1. That
// snapshot still holds the old target.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVA_SwarmHistorySpawnAtSnapshotTest, "VA_Swarm.Horde.History.SpawnAtSnapshotTime", VA_SwarmHordeTests::TestFlags)

bool FVA_SwarmHistorySpawnAtSnapshotTest::RunTest(const FString& Parameters)
{
	FVA_SwarmHistory History;
	History.Init(10, 1);
	History.BeginSnapshot(0.0);
	History.Write(0, FVector2f(-500.f, 0.f));
	History.BeginSnapshot(0.1);
	History.Write(0, FVector2f(-500.f, 0.f));
	History.SetSpawnTime(0, 0.1);

	FVector2f Position;
	TestFalse(TEXT("the snapshot at the spawn time is the old target"), History.Sample(0, 0.05, Position));

	History.BeginSnapshot(0.2);
	History.Write(0, FVector2f(300.f, 0.f));
	TestTrue(TEXT("sample"), History.Sample(0, 0.05, Position));
	TestTrue(TEXT("before the spawn"), Position.Equals(FVector2f(300.f, 0.f), 0.01f));
	History.Sample(0, 0.15, Position);
	TestTrue(TEXT("between the spawn and its first snapshot"), Position.Equals(FVector2f(300.f, 0.f), 0.01f));
	return true;
}

#endif
