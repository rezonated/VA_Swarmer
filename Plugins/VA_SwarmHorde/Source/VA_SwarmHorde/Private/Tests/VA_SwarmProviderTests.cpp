// Copyright (c) 2026 Vanan Andreas.

#include "Misc/AutomationTest.h"
#include "VA_SwarmHistory.h"
#include "VA_SwarmHordeTestFlags.h"
#include "VA_SwarmTargetProvider.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace VA_SwarmProviderTests
{
	FVA_TraceTargetQuery MakeSphereSweep(const FVector& Start, const FVector& End, float Radius)
	{
		FVA_TraceTargetQuery Query;
		Query.Shape = FCollisionShape::MakeSphere(Radius);
		Query.Start = Start;
		Query.End = End;
		return Query;
	}
} // namespace VA_SwarmProviderTests

// View time: pose time minus the round trip and the interpolation delay, kept within the rewind cap and not past now
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVA_SwarmProviderViewTimeTest, "VA_Swarm.Horde.Provider.ViewTime", VA_SwarmHordeTests::TestFlags)

bool FVA_SwarmProviderViewTimeTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("100 ms round trip"), VA_SwarmTargeting::GetViewTime(10.0, 0.1, 0.05, 10.0, 0.25), 9.85, 1e-9);
	TestEqual(TEXT("300 ms round trip is capped"), VA_SwarmTargeting::GetViewTime(10.0, 0.3, 0.05, 10.0, 0.25), 9.75, 1e-9);
	TestEqual(TEXT("a pose ahead of now stays at now"), VA_SwarmTargeting::GetViewTime(10.5, 0.0, 0.05, 10.0, 0.25), 10.0, 1e-9);
	return true;
}

// A fodder runs along +X at 40 m/s in the history. A sweep across where it was at the view time hits, and a sweep across where it is now misses.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVA_SwarmProviderRewindTest, "VA_Swarm.Horde.Provider.HitsAtRewoundTime", VA_SwarmHordeTests::TestFlags)

bool FVA_SwarmProviderRewindTest::RunTest(const FString& Parameters)
{
	using namespace VA_SwarmProviderTests;
	FVA_SwarmHistory History;
	History.Init(10, 1);
	for (int32 Step = 0; Step <= 6; ++Step)
	{
		History.BeginSnapshot(Step / 30.0);
		History.Write(0, FVector2f(Step * 4000.f / 30.f, 0.f));
	}

	// Now is 0.2 s. A 100 ms round trip and the 50 ms delay put the view at 0.05 s, 200 cm along.
	const double ViewTime = VA_SwarmTargeting::GetViewTime(0.2, 0.1, 0.05, 0.2, 0.25);
	FVector2f Rewound;
	TestTrue(TEXT("sample"), History.Sample(0, ViewTime, Rewound));
	TestTrue(TEXT("rewound position"), Rewound.Equals(FVector2f(200.f, 0.f), 0.5f));

	const float FloorZ = 0.f;
	const float Radius = 35.f;
	const float HalfHeight = 90.f;
	const FVector RewoundCenter(Rewound.X, Rewound.Y, FloorZ + HalfHeight);
	const FVector CurrentCenter(800.f, 0.f, FloorZ + HalfHeight);
	const FVA_TraceTargetQuery Swing = MakeSphereSweep(FVector(200.0, -100.0, 100.0), FVector(200.0, 100.0, 100.0), 10.f);

	FVector Impact;
	TestTrue(TEXT("hit at the rewound position"), VA_SwarmTargeting::SweepTouchesCapsule(Swing, RewoundCenter, Radius, HalfHeight, Impact));
	TestTrue(TEXT("impact on the capsule surface"), FMath::IsNearlyEqual(FVector::Dist2D(Impact, RewoundCenter), Radius, 0.5));
	TestFalse(TEXT("miss at the current position"), VA_SwarmTargeting::SweepTouchesCapsule(Swing, CurrentCenter, Radius, HalfHeight, Impact));

	const FVA_TraceTargetQuery Overhead = MakeSphereSweep(FVector(200.0, -100.0, 300.0), FVector(200.0, 100.0, 300.0), 10.f);
	TestFalse(TEXT("miss above the head"), VA_SwarmTargeting::SweepTouchesCapsule(Overhead, RewoundCenter, Radius, HalfHeight, Impact));
	return true;
}

// Capsule and box shapes reach along their long axis
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVA_SwarmProviderShapesTest, "VA_Swarm.Horde.Provider.Shapes", VA_SwarmHordeTests::TestFlags)

bool FVA_SwarmProviderShapesTest::RunTest(const FString& Parameters)
{
	const FVector Center(0.0, 0.0, 90.0);
	FVector Impact;

	// A 1 m baton lying along +X, its middle swept past 80 cm from the target: the near end reaches it
	FVA_TraceTargetQuery Capsule;
	Capsule.Shape = FCollisionShape::MakeCapsule(5.f, 50.f);
	Capsule.Rotation = FQuat(FVector::YAxisVector, UE_HALF_PI);
	Capsule.Start = FVector(-80.0, -100.0, 100.0);
	Capsule.End = FVector(-80.0, 100.0, 100.0);
	TestTrue(TEXT("capsule end reaches"), VA_SwarmTargeting::SweepTouchesCapsule(Capsule, Center, 35.f, 90.f, Impact));
	Capsule.Rotation = FQuat::Identity;
	TestFalse(TEXT("upright capsule does not"), VA_SwarmTargeting::SweepTouchesCapsule(Capsule, Center, 35.f, 90.f, Impact));

	FVA_TraceTargetQuery Box;
	Box.Shape = FCollisionShape::MakeBox(FVector(50.0, 5.0, 5.0));
	Box.Start = FVector(-80.0, -100.0, 100.0);
	Box.End = FVector(-80.0, 100.0, 100.0);
	TestTrue(TEXT("box end reaches"), VA_SwarmTargeting::SweepTouchesCapsule(Box, Center, 35.f, 90.f, Impact));
	return true;
}

#endif
