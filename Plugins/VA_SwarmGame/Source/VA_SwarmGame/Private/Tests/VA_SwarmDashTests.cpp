// Copyright (c) 2026 Vanan Andreas.

#include "Animation/AnimMontage.h"
#include "GAS/VA_SwarmAbility_Dash.h"
#include "Misc/AutomationTest.h"
#include "VA_SwarmGameSettings.h"
#include "VA_SwarmGameTestFlags.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVA_SwarmDashDirectionTest, "VA_Swarm.Game.Dash.Directions", VA_SwarmGameTests::TestFlags)

bool FVA_SwarmDashDirectionTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("forward"), UVA_SwarmAbility_Dash::DirectionIndex(0.0), 0);
	TestEqual(TEXT("slightly left is forward"), UVA_SwarmAbility_Dash::DirectionIndex(-22.0), 0);
	TestEqual(TEXT("forward right"), UVA_SwarmAbility_Dash::DirectionIndex(23.0), 1);
	TestEqual(TEXT("right"), UVA_SwarmAbility_Dash::DirectionIndex(90.0), 2);
	TestEqual(TEXT("back right"), UVA_SwarmAbility_Dash::DirectionIndex(135.0), 3);
	TestEqual(TEXT("back from the right"), UVA_SwarmAbility_Dash::DirectionIndex(180.0), 4);
	TestEqual(TEXT("back from the left"), UVA_SwarmAbility_Dash::DirectionIndex(-170.0), 4);
	TestEqual(TEXT("back left"), UVA_SwarmAbility_Dash::DirectionIndex(-135.0), 5);
	TestEqual(TEXT("left"), UVA_SwarmAbility_Dash::DirectionIndex(-90.0), 6);
	TestEqual(TEXT("forward left"), UVA_SwarmAbility_Dash::DirectionIndex(-45.0), 7);

	// The ability moves the character, so montage root motion would fight it
	const TArray<TSoftObjectPtr<UAnimMontage>>& Montages = UVA_SwarmGameSettings::Get().DashMontages;
	TestEqual(TEXT("a montage per direction"), Montages.Num(), 8);
	for (const TSoftObjectPtr<UAnimMontage>& Soft : Montages)
	{
		const UAnimMontage* Montage = Soft.LoadSynchronous();
		if (TestNotNull(*FString::Printf(TEXT("%s loads"), *Soft.ToString()), Montage))
		{
			TestFalse(*FString::Printf(TEXT("%s has no root motion"), *Soft.ToString()), Montage->HasRootMotion());
		}
	}
	return true;
}

#endif
