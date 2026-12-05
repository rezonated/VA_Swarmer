// Copyright (c) 2026 Vanan Andreas.

#include "Misc/AutomationTest.h"
#include "VA_SwarmHordeTestFlags.h"
#include "VA_SwarmHordeTypes.h"

#if WITH_DEV_AUTOMATION_TESTS

// The jog clip for a walk direction relative to the facing, in the bake order of make_fodder_vat.py, and how long a current jog clip holds
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVA_SwarmMoveClipTest, "VA_Swarm.Horde.Clips.MoveDirections", VA_SwarmHordeTests::TestFlags)

bool FVA_SwarmMoveClipTest::RunTest(const FString& Parameters)
{
	using namespace VA_SwarmClip;
	const FVector2f East(1.f, 0.f);
	TestEqual(TEXT("forward"), GetMoveClip(East, 0.f), Run);
	TestEqual(TEXT("forward within 22 degrees"), GetMoveClip(FVector2f(1.f, 0.4f), 0.f), Run);
	TestEqual(TEXT("forward right"), GetMoveClip(FVector2f(1.f, 1.f), 0.f), FirstStrafe);
	// Facing north (+Y), walking east is to the left
	TestEqual(TEXT("left"), GetMoveClip(East, 90.f), static_cast<uint8>(FirstStrafe + 5));
	TestEqual(TEXT("right"), GetMoveClip(East, -90.f), static_cast<uint8>(FirstStrafe + 1));
	TestEqual(TEXT("back"), GetMoveClip(East, 180.f), static_cast<uint8>(FirstStrafe + 3));
	TestEqual(TEXT("back across the wrap"), GetMoveClip(FVector2f(-1.f, -0.1f), 0.f), static_cast<uint8>(FirstStrafe + 3));
	TestEqual(TEXT("forward left"), GetMoveClip(FVector2f(1.f, -1.f), 0.f), static_cast<uint8>(FirstStrafe + 6));
	const FVector2f At30(FMath::Cos(FMath::DegreesToRadians(30.f)), FMath::Sin(FMath::DegreesToRadians(30.f)));
	const FVector2f At40(FMath::Cos(FMath::DegreesToRadians(40.f)), FMath::Sin(FMath::DegreesToRadians(40.f)));
	TestEqual(TEXT("no current clip switches at 30 degrees"), GetMoveClip(At30, 0.f), FirstStrafe);
	TestEqual(TEXT("run holds at 30 degrees"), GetMoveClip(At30, 0.f, Run), Run);
	TestEqual(TEXT("run gives way at 40 degrees"), GetMoveClip(At40, 0.f, Run), FirstStrafe);
	const uint8 Back = FirstStrafe + 3;
	TestEqual(TEXT("back holds 27 degrees across the wrap"), GetMoveClip(FVector2f(-1.f, -0.5f), 0.f, Back), Back);
	TestTrue(TEXT("strafe clips loop"), IsLocomotion(FirstStrafe + 6));
	TestFalse(TEXT("deaths do not loop"), IsLocomotion(FirstDeath + NumDeaths - 1));
	return true;
}

#endif
