// Copyright (c) 2026 Vanan Andreas.

#include "Misc/AutomationTest.h"
#include "VA_SwarmHordeTestFlags.h"
#include "VA_SwarmRings.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace VA_SwarmRingsTests
{
	void InitDesignRings(FVA_SwarmRings& Rings)
	{
		const int32 Counts[] = {8, 14, 20};
		const float Radii[] = {150.f, 280.f, 410.f};
		Rings.Init(Counts, Radii);
	}
} // namespace VA_SwarmRingsTests

// 12 tokens over 1 to 4 active players, and 8 players still get 1 each
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVA_SwarmRingsTokenSplitTest, "VA_Swarm.Horde.Rings.TokenSplit", VA_SwarmHordeTests::TestFlags)

bool FVA_SwarmRingsTokenSplitTest::RunTest(const FString& Parameters)
{
	FVA_SwarmRings Rings;
	VA_SwarmRingsTests::InitDesignRings(Rings);
	Rings.SetTokenTotal(12);
	TestEqual(TEXT("no active player"), Rings.GetTokensPerPlayer(), 0);

	const int32 Expected[] = {12, 6, 4, 3};
	for (int32 Player = 0; Player < 4; ++Player)
	{
		Rings.SetPlayerActive(Player, true);
		TestEqual(FString::Printf(TEXT("%d players"), Player + 1), Rings.GetTokensPerPlayer(), Expected[Player]);
	}
	for (int32 Player = 4; Player < VA_SwarmHorde::MaxPlayers; ++Player)
	{
		Rings.SetPlayerActive(Player, true);
	}
	TestEqual(TEXT("8 players"), Rings.GetTokensPerPlayer(), 1);

	// A player at its share gets no more
	for (int32 Player = 1; Player < VA_SwarmHorde::MaxPlayers; ++Player)
	{
		Rings.SetPlayerActive(Player, false);
	}
	int32 Taken = 0;
	while (Rings.TryTakeToken(0) && Taken < 100)
	{
		++Taken;
	}
	TestEqual(TEXT("tokens one player can take"), Taken, 12);
	Rings.ReturnToken(0);
	TestTrue(TEXT("a returned token can be taken again"), Rings.TryTakeToken(0));
	return true;
}

// Hiding a player frees its slots and tokens, and a hidden player hands out neither
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVA_SwarmRingsReleaseOnHideTest, "VA_Swarm.Horde.Rings.ReleaseOnHide", VA_SwarmHordeTests::TestFlags)

bool FVA_SwarmRingsReleaseOnHideTest::RunTest(const FString& Parameters)
{
	FVA_SwarmRings Rings;
	VA_SwarmRingsTests::InitDesignRings(Rings);
	Rings.SetTokenTotal(12);
	Rings.SetPlayerActive(0, true);
	Rings.SetPlayerActive(1, true);
	TestEqual(TEXT("slots"), Rings.NumSlots(), 42);

	const FVector2f Player(1000.f, 0.f);
	const uint8 First = Rings.ClaimNearestSlot(0, Player, Player + FVector2f(600.f, 10.f), true);
	TestEqual(TEXT("nearest inner slot is on +X"), First, static_cast<uint8>(0));
	TestTrue(TEXT("slot 0 is inner"), Rings.IsInnerSlot(First));
	const uint8 Second = Rings.ClaimNearestSlot(0, Player, Player + FVector2f(600.f, 10.f), false);
	TestTrue(TEXT("next nearest is in an outer ring"), Second != VA_SwarmHorde::NoSlot && !Rings.IsInnerSlot(Second));
	TestTrue(TEXT("token"), Rings.TryTakeToken(0));

	for (int32 Slot = 0; Slot < 7; ++Slot)
	{
		Rings.ClaimNearestSlot(0, Player, Player, true);
	}
	TestEqual(TEXT("all inner slots taken"), Rings.ClaimNearestSlot(0, Player, Player, true), VA_SwarmHorde::NoSlot);

	Rings.SetPlayerActive(0, false);
	TestEqual(TEXT("the other player gets all tokens"), Rings.GetTokensPerPlayer(), 12);
	TestEqual(TEXT("hidden player's tokens are back"), Rings.GetTokensInUse(0), 0);
	TestFalse(TEXT("no token from a hidden player"), Rings.TryTakeToken(0));
	TestEqual(TEXT("no slot from a hidden player"), Rings.ClaimNearestSlot(0, Player, Player, false), VA_SwarmHorde::NoSlot);

	Rings.SetPlayerActive(0, true);
	TestEqual(TEXT("slots are free on return"), Rings.ClaimNearestSlot(0, Player, Player + FVector2f(600.f, 10.f), true), static_cast<uint8>(0));
	return true;
}

// A fodder within the radius of an active player waits for that player. Inactive players, which sit at the origin here, do not count.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVA_SwarmRingsWaitPlayerTest, "VA_Swarm.Horde.Rings.WaitPlayer", VA_SwarmHordeTests::TestFlags)

bool FVA_SwarmRingsWaitPlayerTest::RunTest(const FString& Parameters)
{
	FVA_SwarmRings Rings;
	VA_SwarmRingsTests::InitDesignRings(Rings);
	FVector2f Positions[VA_SwarmHorde::MaxPlayers];
	for (FVector2f& Position : Positions)
	{
		Position = FVector2f::ZeroVector;
	}
	Positions[1] = FVector2f(2000.f, 0.f);
	Rings.SetPlayerActive(1, true);

	TestEqual(TEXT("an inactive player"), Rings.FindWaitPlayer(FVector2f(100.f, 0.f), Positions, 500.f), INDEX_NONE);
	TestEqual(TEXT("an active player in range"), Rings.FindWaitPlayer(FVector2f(1600.f, 0.f), Positions, 500.f), 1);
	TestEqual(TEXT("an active player out of range"), Rings.FindWaitPlayer(FVector2f(1400.f, 0.f), Positions, 500.f), INDEX_NONE);
	return true;
}

#endif
