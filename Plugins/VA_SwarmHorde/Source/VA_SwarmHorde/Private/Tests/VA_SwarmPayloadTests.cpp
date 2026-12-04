// Copyright (c) 2026 Vanan Andreas.

#include "Misc/AutomationTest.h"
#include "VA_SwarmHordeTestFlags.h"
#include "VA_SwarmHordeTypes.h"
#include "Replication/VA_SwarmReplicatedAgent.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVA_SwarmPayloadRoundTripTest, "VA_Swarm.Horde.Payload.RoundTrip", VA_SwarmHordeTests::TestFlags)

bool FVA_SwarmPayloadRoundTripTest::RunTest(const FString& Parameters)
{
	FVA_SwarmReplicatedAgent Agent;
	TestTrue(TEXT("first pack changes"), Agent.Pack(FVector2f(1234.5f, -6000.3f), 271.f, EVA_SwarmFodderState::Windup, 200));
	TestTrue(TEXT("position within a step"), Agent.GetPosition().Equals(FVector2f(1234.5f, -6000.3f), 1.01f));
	TestTrue(TEXT("yaw within a step"), FMath::Abs(Agent.GetYawDegrees() - 271.f) <= 360.f / 256.f);
	TestEqual(TEXT("state"), Agent.GetState(), EVA_SwarmFodderState::Windup);
	TestEqual(TEXT("health"), Agent.Health, static_cast<uint8>(200));

	TestFalse(TEXT("same values do not change"), Agent.Pack(FVector2f(1234.6f, -6000.1f), 271.1f, EVA_SwarmFodderState::Windup, 200));
	TestTrue(TEXT("health change"), Agent.Pack(FVector2f(1234.6f, -6000.1f), 271.1f, EVA_SwarmFodderState::Windup, 150));

	Agent.Pack(FVector2f(-90000.f, 90000.f), -90.f, EVA_SwarmFodderState::Move, 255);
	TestEqual(TEXT("far positions clamp"), Agent.X, MIN_int16);
	TestEqual(TEXT("negative yaw wraps"), Agent.Yaw, static_cast<uint8>(192));
	return true;
}

// The client keeps the newest three samples, newest last
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVA_SwarmNetSamplesTest, "VA_Swarm.Horde.Payload.NetSamples", VA_SwarmHordeTests::TestFlags)

bool FVA_SwarmNetSamplesTest::RunTest(const FString& Parameters)
{
	FVA_SwarmNetSampleFragment Fragment;
	for (int32 Index = 0; Index < 5; ++Index)
	{
		FVA_SwarmNetSample Sample;
		Sample.Time = Index;
		Fragment.AddSample(Sample);
	}
	TestEqual(TEXT("count"), Fragment.NumSamples, FVA_SwarmNetSampleFragment::MaxSamples);
	TestEqual(TEXT("oldest kept"), Fragment.Samples[0].Time, 2.f);
	TestEqual(TEXT("newest"), Fragment.Newest().Time, 4.f);
	return true;
}

#endif
