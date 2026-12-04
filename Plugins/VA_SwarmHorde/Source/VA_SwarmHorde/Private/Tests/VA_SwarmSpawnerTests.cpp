// Copyright (c) 2026 Vanan Andreas.

#include "Misc/AutomationTest.h"
#include "VA_FlowFieldGrid.h"
#include "VA_SwarmHordeTestFlags.h"
#include "VA_SwarmSpawner.h"

#if WITH_DEV_AUTOMATION_TESTS

// A 10 by 10 grid with a blocked outer ring: the edge cells are the ring inside it. A view at the center looking along +X keeps spawns out of
// the cone in front of it, and the same seed gives the same points.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVA_SwarmSpawnerEdgeTest, "VA_Swarm.Horde.Spawner.EdgeOutsideView", VA_SwarmHordeTests::TestFlags)

bool FVA_SwarmSpawnerEdgeTest::RunTest(const FString& Parameters)
{
	FVA_FlowFieldGrid Grid;
	Grid.Init(FVector::ZeroVector, 100.f, 10, 10);
	for (int32 Index = 0; Index < 10; ++Index)
	{
		Grid.Walkable[Grid.ToIndex(Index, 0)] = false;
		Grid.Walkable[Grid.ToIndex(Index, 9)] = false;
		Grid.Walkable[Grid.ToIndex(0, Index)] = false;
		Grid.Walkable[Grid.ToIndex(9, Index)] = false;
	}

	FVA_SwarmSpawner Spawner;
	Spawner.Init(Grid, 7);
	TestEqual(TEXT("edge cells"), Spawner.NumEdgeCells(), 28);

	FVA_SwarmSpawner::FView View;
	View.Location = FVector(500.0, 500.0, 0.0);
	View.Forward = FVector::ForwardVector;
	TArray<FVector2f> Points;
	Spawner.PickPoints(Grid, MakeArrayView(&View, 1), 200, Points);
	TestEqual(TEXT("count"), Points.Num(), 200);
	for (const FVector2f& Point : Points)
	{
		const FVector2f ToPoint = (Point - FVector2f(500.f, 500.f)).GetSafeNormal();
		if (!TestTrue(TEXT("outside the view cone"), ToPoint.X <= 0.5f + 0.15f))
		{
			break;
		}
		const int32 Cell = Grid.FindCell(FVector(Point.X, Point.Y, 0.0));
		if (!TestTrue(TEXT("on a walkable cell"), Cell != INDEX_NONE && Grid.Walkable[Cell]))
		{
			break;
		}
	}

	FVA_SwarmSpawner Again;
	Again.Init(Grid, 7);
	TArray<FVector2f> SamePoints;
	Again.PickPoints(Grid, MakeArrayView(&View, 1), 200, SamePoints);
	TestTrue(TEXT("same seed, same points"), SamePoints == Points);
	return true;
}

#endif
