// Copyright (c) 2026 Vanan Andreas.

#include "Misc/AutomationTest.h"
#include "VA_SwarmHordeTestFlags.h"
#include "VA_SwarmSpatialGrid.h"

#if WITH_DEV_AUTOMATION_TESTS

// 500 random circles, some outside the grid and some larger, queried at 50 random points. The grid finds the same entries as checking all.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVA_SwarmSpatialGridBruteForceTest, "VA_Swarm.Horde.SpatialGrid.MatchesBruteForce", VA_SwarmHordeTests::TestFlags)

bool FVA_SwarmSpatialGridBruteForceTest::RunTest(const FString& Parameters)
{
	FRandomStream Random(1234);
	TArray<FVector2f> Positions;
	TArray<float> Radii;
	for (int32 Index = 0; Index < 500; ++Index)
	{
		Positions.Add(FVector2f(Random.FRandRange(-1200.f, 1200.f), Random.FRandRange(-1200.f, 1200.f)));
		Radii.Add(Index % 50 == 0 ? 150.f : 35.f);
	}

	FVA_SwarmSpatialGrid Grid;
	Grid.Init(FVector2f(-1000.f, -1000.f), 200.f, 10, 10);
	Grid.Build(Positions, Radii);
	TestEqual(TEXT("every entry is in the grid"), Grid.Num(), Positions.Num());

	for (int32 Query = 0; Query < 50; ++Query)
	{
		const FVector2f Center(Random.FRandRange(-1100.f, 1100.f), Random.FRandRange(-1100.f, 1100.f));
		const float Radius = Random.FRandRange(10.f, 300.f);
		TArray<int32> Found;
		Grid.QueryCircle(Center, Radius, [&Found](int32 Entry, const FVector2f&, float) { Found.Add(Entry); });
		TArray<int32> Expected;
		for (int32 Index = 0; Index < Positions.Num(); ++Index)
		{
			const float Touch = Radius + Radii[Index];
			if (FVector2f::DistSquared(Positions[Index], Center) <= Touch * Touch)
			{
				Expected.Add(Index);
			}
		}
		Found.Sort();
		if (!TestEqual(FString::Printf(TEXT("query %d"), Query), Found, Expected))
		{
			break;
		}
	}

	// A rebuild with fewer entries leaves none of the old ones behind
	Grid.Build(TConstArrayView<FVector2f>(Positions).Left(3), TConstArrayView<float>(Radii).Left(3));
	int32 NumFound = 0;
	Grid.QueryCircle(FVector2f::ZeroVector, 5000.f, [&NumFound](int32, const FVector2f&, float) { ++NumFound; });
	TestEqual(TEXT("entries after a smaller rebuild"), NumFound, 3);
	return true;
}

#endif
