// Copyright (c) 2026 Vanan Andreas.

#include "Misc/AutomationTest.h"
#include "VA_FlowFieldGrid.h"
#include "VA_FlowFieldSolver.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace VA_FlowFieldTests
{
	constexpr EAutomationTestFlags TestFlags =
		EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ServerContext | EAutomationTestFlags::EngineFilter;

	enum : uint8
	{
		East = 0,
		North = 2,
		West = 4,
		SouthWest = 5
	};

	struct FSolved
	{
		FVA_FlowFieldGrid Grid;
		TArray<uint8> Directions;
		TArray<uint16> Distances;

		FSolved(int32 Width, int32 Height, TConstArrayView<FIntPoint> Blocked, TConstArrayView<FIntPoint> Goals)
		{
			Grid.Init(FVector::ZeroVector, 100.f, Width, Height);
			for (const FIntPoint& Cell : Blocked)
			{
				Grid.Walkable[Grid.ToIndex(Cell.X, Cell.Y)] = false;
			}
			TArray<int32> GoalCells;
			for (const FIntPoint& Goal : Goals)
			{
				GoalCells.Add(Grid.ToIndex(Goal.X, Goal.Y));
			}
			VA_FlowFieldSolver::Solve(Grid, GoalCells, Directions, Distances);
		}

		uint16 Distance(int32 X, int32 Y) const { return Distances[Grid.ToIndex(X, Y)]; }
		uint8 Direction(int32 X, int32 Y) const { return Directions[Grid.ToIndex(X, Y)]; }
	};
} // namespace VA_FlowFieldTests

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVA_FlowFieldOpenGridTest, "VA_FlowField.Solver.OpenGrid", VA_FlowFieldTests::TestFlags)

bool FVA_FlowFieldOpenGridTest::RunTest(const FString& Parameters)
{
	using namespace VA_FlowFieldTests;
	const FSolved Solved(5, 5, {}, {FIntPoint(0, 0)});

	TestEqual(TEXT("goal distance"), Solved.Distance(0, 0), static_cast<uint16>(0));
	TestEqual(TEXT("goal direction"), Solved.Direction(0, 0), VA_FlowField::NoDirection);
	TestEqual(TEXT("four straight steps"), Solved.Distance(4, 0), static_cast<uint16>(40));
	TestEqual(TEXT("straight back"), Solved.Direction(4, 0), static_cast<uint8>(West));
	TestEqual(TEXT("four diagonal steps"), Solved.Distance(4, 4), static_cast<uint16>(56));
	TestEqual(TEXT("diagonal back"), Solved.Direction(4, 4), static_cast<uint8>(SouthWest));
	TestEqual(TEXT("one diagonal and one straight step"), Solved.Distance(2, 1), static_cast<uint16>(24));

	FVA_FlowFieldGrid Grid;
	Grid.Init(FVector(-250.0, -250.0, 0.0), 100.f, 5, 5);
	TestEqual(TEXT("the cell under a point"), Grid.FindCell(FVector(-249.0, 0.0, 30.0)), Grid.ToIndex(0, 2));
	TestEqual(TEXT("outside the grid"), Grid.FindCell(FVector(260.0, 0.0, 0.0)), INDEX_NONE);
	TestEqual(TEXT("cell center"), Grid.GetCellCenter(Grid.ToIndex(4, 0)), FVector(200.0, -200.0, 0.0));
	return true;
}

// A wall at X 2 from Y 0 to 3. The way from (4, 0) to the goal at (0, 0) goes round its end at Y 4.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVA_FlowFieldWallTest, "VA_FlowField.Solver.Wall", VA_FlowFieldTests::TestFlags)

bool FVA_FlowFieldWallTest::RunTest(const FString& Parameters)
{
	using namespace VA_FlowFieldTests;
	const FSolved Solved(5, 5, {FIntPoint(2, 0), FIntPoint(2, 1), FIntPoint(2, 2), FIntPoint(2, 3)}, {FIntPoint(0, 0)});

	TestEqual(TEXT("blocked cell distance"), Solved.Distance(2, 1), VA_FlowField::Unreachable);
	TestEqual(TEXT("blocked cell direction"), Solved.Direction(2, 1), VA_FlowField::NoDirection);
	TestEqual(TEXT("round the wall"), Solved.Distance(4, 0), static_cast<uint16>(108));
	TestEqual(TEXT("up toward the wall's end"), Solved.Direction(3, 0), static_cast<uint8>(North));
	TestEqual(TEXT("past the wall's end"), Solved.Distance(4, 4), static_cast<uint16>(74));
	TestEqual(TEXT("along the top row"), Solved.Direction(4, 4), static_cast<uint8>(West));
	return true;
}

// Goals at both ends of a row: each cell heads for the nearer one
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVA_FlowFieldTwoGoalsTest, "VA_FlowField.Solver.NearestOfTwoGoals", VA_FlowFieldTests::TestFlags)

bool FVA_FlowFieldTwoGoalsTest::RunTest(const FString& Parameters)
{
	using namespace VA_FlowFieldTests;
	const FSolved Solved(9, 1, {}, {FIntPoint(0, 0), FIntPoint(8, 0)});

	TestEqual(TEXT("near the first goal"), Solved.Distance(3, 0), static_cast<uint16>(30));
	TestEqual(TEXT("toward the first goal"), Solved.Direction(3, 0), static_cast<uint8>(West));
	TestEqual(TEXT("near the second goal"), Solved.Distance(5, 0), static_cast<uint16>(30));
	TestEqual(TEXT("toward the second goal"), Solved.Direction(5, 0), static_cast<uint8>(East));
	TestEqual(TEXT("halfway"), Solved.Distance(4, 0), static_cast<uint16>(40));
	return true;
}

// (1, 0) is blocked, so (1, 1) cannot step diagonally to the goal at (0, 0) past its corner and goes through (0, 1)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVA_FlowFieldCornerTest, "VA_FlowField.Solver.NoCornerCutting", VA_FlowFieldTests::TestFlags)

bool FVA_FlowFieldCornerTest::RunTest(const FString& Parameters)
{
	using namespace VA_FlowFieldTests;
	const FSolved Solved(3, 3, {FIntPoint(1, 0)}, {FIntPoint(0, 0)});

	TestEqual(TEXT("two straight steps, not one diagonal"), Solved.Distance(1, 1), static_cast<uint16>(20));
	TestEqual(TEXT("toward the open side"), Solved.Direction(1, 1), static_cast<uint8>(West));
	return true;
}

#endif
