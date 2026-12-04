// Copyright (c) 2026 Vanan Andreas.

#include "Misc/AutomationTest.h"
#include "VA_SwarmQuantize.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace VA_SwarmQuantizeTests
{
	constexpr EAutomationTestFlags TestFlags =
		EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ServerContext | EAutomationTestFlags::EngineFilter;
} // namespace VA_SwarmQuantizeTests

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVA_SwarmQuantizePositionTest, "VA_Swarm.Core.Quantize.Position", VA_SwarmQuantizeTests::TestFlags)

bool FVA_SwarmQuantizePositionTest::RunTest(const FString& Parameters)
{
	using namespace VA_SwarmQuantize;

	TestEqual(TEXT("zero"), UnpackPosition(PackPosition(0.0)), 0.0);
	TestEqual(TEXT("a value off the grid rounds to the nearest step"), UnpackPosition(PackPosition(-1234.7)), -1234.0);
	TestTrue(TEXT("within a step"), FMath::Abs(UnpackPosition(PackPosition(777.3)) - 777.3) <= PositionStep * 0.5);

	// The arena edge: the largest packed values
	TestEqual(TEXT("positive edge"), UnpackPosition(PackPosition(65534.0)), 65534.0);
	TestEqual(TEXT("negative edge"), UnpackPosition(PackPosition(-65536.0)), -65536.0);
	TestEqual(TEXT("beyond the positive edge clamps"), PackPosition(100000.0), MAX_int16);
	TestEqual(TEXT("beyond the negative edge clamps"), PackPosition(-100000.0), MIN_int16);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVA_SwarmQuantizeAngleTest, "VA_Swarm.Core.Quantize.Angle", VA_SwarmQuantizeTests::TestFlags)

bool FVA_SwarmQuantizeAngleTest::RunTest(const FString& Parameters)
{
	using namespace VA_SwarmQuantize;

	TestEqual(TEXT("zero"), PackAngle(0.0), static_cast<uint8>(0));
	TestEqual(TEXT("90 degrees"), UnpackAngle(PackAngle(90.0)), 90.0);
	TestEqual(TEXT("just under 360 wraps to 0"), PackAngle(359.9), static_cast<uint8>(0));
	TestEqual(TEXT("360 wraps to 0"), PackAngle(360.0), static_cast<uint8>(0));
	TestEqual(TEXT("negative wraps"), PackAngle(-90.0), PackAngle(270.0));
	TestEqual(TEXT("past a turn wraps"), PackAngle(450.0), PackAngle(90.0));
	for (int32 Packed = 0; Packed < 256; ++Packed)
	{
		if (PackAngle(UnpackAngle(static_cast<uint8>(Packed))) != Packed)
		{
			AddError(FString::Printf(TEXT("byte %d does not round trip"), Packed));
		}
	}
	return true;
}

#endif
