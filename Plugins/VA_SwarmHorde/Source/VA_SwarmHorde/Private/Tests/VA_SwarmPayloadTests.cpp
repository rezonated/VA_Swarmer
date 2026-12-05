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
	TestTrue(TEXT("first pack changes"), Agent.Pack(FVector2f(1234.5f, -6000.3f), 271.f, EVA_SwarmFodderState::Windup, 200, VA_SwarmClip::Idle));
	TestTrue(TEXT("position within a step"), Agent.GetPosition().Equals(FVector2f(1234.5f, -6000.3f), 1.01f));
	TestTrue(TEXT("yaw within a step"), FMath::Abs(Agent.GetYawDegrees() - 271.f) <= 360.f / 256.f);
	TestEqual(TEXT("state"), Agent.GetState(), EVA_SwarmFodderState::Windup);
	TestEqual(TEXT("health"), Agent.Health, static_cast<uint8>(200));

	TestFalse(TEXT("same values do not change"), Agent.Pack(FVector2f(1234.6f, -6000.1f), 271.1f, EVA_SwarmFodderState::Windup, 200, VA_SwarmClip::Idle));
	TestTrue(TEXT("health change"), Agent.Pack(FVector2f(1234.6f, -6000.1f), 271.1f, EVA_SwarmFodderState::Windup, 150, VA_SwarmClip::Idle));
	TestTrue(TEXT("clip change"), Agent.Pack(FVector2f(1234.6f, -6000.1f), 271.1f, EVA_SwarmFodderState::Windup, 150, VA_SwarmClip::FirstStrafe + 2));
	TestEqual(TEXT("clip"), Agent.Clip, static_cast<uint8>(VA_SwarmClip::FirstStrafe + 2));

	Agent.Pack(FVector2f(-90000.f, 90000.f), -90.f, EVA_SwarmFodderState::Move, 255, VA_SwarmClip::Idle);
	TestEqual(TEXT("far positions clamp"), Agent.X, MIN_int16);
	TestEqual(TEXT("negative yaw wraps"), Agent.Yaw, static_cast<uint8>(192));
	return true;
}

// Idle, run and the seven strafe clips go out as 4 bit indexes and come back as the same clips
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVA_SwarmMoveIndexTest, "VA_Swarm.Horde.Payload.MoveIndex", VA_SwarmHordeTests::TestFlags)

bool FVA_SwarmMoveIndexTest::RunTest(const FString& Parameters)
{
	const uint8 Clips[] = {VA_SwarmClip::Idle, VA_SwarmClip::Run, VA_SwarmClip::FirstStrafe, VA_SwarmClip::FirstStrafe + 6};
	for (const uint8 Clip : Clips)
	{
		const uint8 Index = VA_SwarmClip::ToMoveIndex(Clip);
		TestTrue(FString::Printf(TEXT("clip %d index fits"), Clip), Index < VA_SwarmClip::NumMoveIndexes);
		TestEqual(FString::Printf(TEXT("clip %d round trip"), Clip), VA_SwarmClip::FromMoveIndex(Index), Clip);
	}
	TestEqual(TEXT("last strafe takes the last index"), VA_SwarmClip::ToMoveIndex(VA_SwarmClip::FirstStrafe + 6),
		static_cast<uint8>(VA_SwarmClip::NumMoveIndexes - 1));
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

// A client gets a fodder again at once when its state changes, otherwise when its band's interval has passed and a packed field changed
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVA_SwarmNeedsSendTest, "VA_Swarm.Horde.Payload.NeedsSend", VA_SwarmHordeTests::TestFlags)

bool FVA_SwarmNeedsSendTest::RunTest(const FString& Parameters)
{
	VA_SwarmReplication::FBands Bands;
	Bands.NearSquared = FMath::Square(1500.f);
	Bands.MiddleSquared = FMath::Square(3000.f);
	Bands.NearInterval = 0.05;
	Bands.MiddleInterval = 0.2;
	Bands.FarInterval = 0.5;
	const float Near = FMath::Square(1000.f);
	const float Middle = FMath::Square(2000.f);
	const float Far = FMath::Square(5000.f);

	FVA_SwarmReplicatedAgent Sent;
	Sent.Pack(FVector2f(0.f, 0.f), 0.f, EVA_SwarmFodderState::Move, 255, VA_SwarmClip::Idle);
	FVA_SwarmReplicatedAgent Moved = Sent;
	Moved.Pack(FVector2f(100.f, 0.f), 0.f, EVA_SwarmFodderState::Move, 255, VA_SwarmClip::Idle);
	FVA_SwarmReplicatedAgent Attacking = Sent;
	Attacking.Pack(FVector2f(0.f, 0.f), 0.f, EVA_SwarmFodderState::Windup, 255, VA_SwarmClip::Idle);

	TestFalse(TEXT("near, before its interval"), VA_SwarmReplication::NeedsSend(Sent, 1.0, Moved, 1.04, Near, Bands));
	TestTrue(TEXT("near, after its interval"), VA_SwarmReplication::NeedsSend(Sent, 1.0, Moved, 1.06, Near, Bands));
	TestFalse(TEXT("middle, after the near interval"), VA_SwarmReplication::NeedsSend(Sent, 1.0, Moved, 1.1, Middle, Bands));
	TestTrue(TEXT("middle, after its interval"), VA_SwarmReplication::NeedsSend(Sent, 1.0, Moved, 1.21, Middle, Bands));
	TestFalse(TEXT("far, after the middle interval"), VA_SwarmReplication::NeedsSend(Sent, 1.0, Moved, 1.3, Far, Bands));
	TestTrue(TEXT("far, after its interval"), VA_SwarmReplication::NeedsSend(Sent, 1.0, Moved, 1.51, Far, Bands));
	TestFalse(TEXT("unchanged, interval passed"), VA_SwarmReplication::NeedsSend(Sent, 1.0, Sent, 2.0, Near, Bands));
	TestTrue(TEXT("state change goes at once"), VA_SwarmReplication::NeedsSend(Sent, 1.0, Attacking, 1.001, Far, Bands));
	FVA_SwarmReplicatedAgent Jogging = Sent;
	Jogging.Pack(FVector2f(0.f, 0.f), 0.f, EVA_SwarmFodderState::Move, 255, VA_SwarmClip::Run);
	TestFalse(TEXT("clip change waits for its interval"), VA_SwarmReplication::NeedsSend(Sent, 1.0, Jogging, 1.04, Near, Bands));
	TestTrue(TEXT("clip change after its interval"), VA_SwarmReplication::NeedsSend(Sent, 1.0, Jogging, 1.06, Near, Bands));
	return true;
}

#if UE_REPLICATION_COMPILE_SERVER_CODE
// A removal moves the last agent into the freed slot under the next shared ID
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVA_SwarmRenumberTest, "VA_Swarm.Horde.Payload.RemoveRenumbersMovedAgent", VA_SwarmHordeTests::TestFlags)

bool FVA_SwarmRenumberTest::RunTest(const FString& Parameters)
{
	FVA_SwarmClientBubbleSerializer Serializer;
	FVA_SwarmClientBubbleHandler& Bubble = Serializer.Bubble;
	FMassReplicatedAgentHandle Handles[3];
	for (int32 Index = 0; Index < 3; ++Index)
	{
		FVA_SwarmReplicatedAgent Agent;
		Agent.SetNetID(FMassNetworkID(Index + 1));
		Handles[Index] = Bubble.AddAgent(FMassEntityHandle(), Agent);
	}
	int32 LastReplicationID = 40;
	Bubble.RemoveAgentAndRenumber(Handles[0], LastReplicationID);
	TestEqual(TEXT("moved agent gets the next ID"), Bubble.GetAgentItem(Handles[2]).ReplicationID, 41);
	TestEqual(TEXT("counter advances"), LastReplicationID, 41);
	TestEqual(TEXT("agent that did not move keeps its ID"), Bubble.GetAgentItem(Handles[1]).ReplicationID, 2);

	Bubble.RemoveAgentAndRenumber(Handles[1], LastReplicationID);
	TestEqual(TEXT("removing the last agent moves none"), LastReplicationID, 41);
	TestEqual(TEXT("one agent left"), Bubble.Num(), 1);
	return true;
}
#endif

#endif
