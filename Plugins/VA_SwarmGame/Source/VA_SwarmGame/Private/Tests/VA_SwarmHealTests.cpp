// Copyright (c) 2026 Vanan Andreas.

#include "GameFramework/Controller.h"
#include "GameFramework/PlayerController.h"
#include "GAS/VA_SwarmHealMath.h"
#include "Misc/AutomationTest.h"
#include "VA_SwarmGameTestFlags.h"

#if WITH_DEV_AUTOMATION_TESTS

// Kills in one frame sum into one heal per killer
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVA_SwarmHealLedgerTest, "VA_Swarm.Game.Heal.SumsPerKiller", VA_SwarmGameTests::TestFlags)

bool FVA_SwarmHealLedgerTest::RunTest(const FString& Parameters)
{
	// Two distinct controllers without a world
	AController* First = GetMutableDefault<AController>();
	AController* Second = GetMutableDefault<APlayerController>();

	FVA_SwarmHealLedger Ledger;
	Ledger.Add(First, 0.5f);
	Ledger.Add(Second, 10.f);
	Ledger.Add(First, 0.5f);
	Ledger.Add(nullptr, 0.5f);
	Ledger.Add(Second, 0.f);
	TestEqual(TEXT("one entry per killer"), Ledger.Entries.Num(), 2);
	TestEqual(TEXT("first killer's sum"), Ledger.Entries[0].Percent, 1.f);
	TestEqual(TEXT("second killer's sum"), Ledger.Entries[1].Percent, 10.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVA_SwarmHealClampTest, "VA_Swarm.Game.Heal.ClampAndDead", VA_SwarmGameTests::TestFlags)

bool FVA_SwarmHealClampTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("heal adds"), VA_SwarmHealMath::ApplyHeal(500.f, 1000.f, 100.f, false), 600.f);
	TestEqual(TEXT("heal clamps to max"), VA_SwarmHealMath::ApplyHeal(950.f, 1000.f, 100.f, false), 1000.f);
	TestEqual(TEXT("dead players do not heal"), VA_SwarmHealMath::ApplyHeal(0.f, 1000.f, 100.f, true), 0.f);
	TestEqual(TEXT("damage subtracts"), VA_SwarmHealMath::ApplyDamage(500.f, 1000.f, 120.f), 380.f);
	TestEqual(TEXT("damage stops at 0"), VA_SwarmHealMath::ApplyDamage(50.f, 1000.f, 120.f), 0.f);
	TestEqual(TEXT("negative damage does nothing"), VA_SwarmHealMath::ApplyDamage(50.f, 1000.f, -10.f), 50.f);
	return true;
}

#endif
