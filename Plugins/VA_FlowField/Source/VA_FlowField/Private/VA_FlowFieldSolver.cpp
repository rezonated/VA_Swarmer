// Copyright (c) 2026 Vanan Andreas.

#include "VA_FlowFieldSolver.h"

#include "VA_FlowFieldGrid.h"

void VA_FlowFieldSolver::Solve(const FVA_FlowFieldGrid& Grid, TConstArrayView<int32> GoalCells, TArray<uint8>& OutDirections, TArray<uint16>& OutDistances)
{
	using namespace VA_FlowField;

	const int32 NumCells = Grid.NumCells();
	OutDirections.SetNumUninitialized(NumCells, EAllowShrinking::No);
	FMemory::Memset(OutDirections.GetData(), NoDirection, NumCells);

	TArray<int32> Best;
	Best.Init(MAX_int32, NumCells);

	struct FOpen
	{
		int32 Cost;
		int32 Cell;
	};
	const auto Cheaper = [](const FOpen& A, const FOpen& B)
	{
		return A.Cost < B.Cost;
	};
	TArray<FOpen> Open;
	Open.Reserve(NumCells);
	for (const int32 Goal : GoalCells)
	{
		if (Goal >= 0 && Goal < NumCells && Grid.Walkable[Goal] && Best[Goal] != 0)
		{
			Best[Goal] = 0;
			Open.HeapPush({0, Goal}, Cheaper);
		}
	}

	while (!Open.IsEmpty())
	{
		FOpen Top;
		Open.HeapPop(Top, Cheaper, EAllowShrinking::No);
		if (Top.Cost > Best[Top.Cell])
		{
			continue;
		}
		const int32 X = Top.Cell % Grid.Width;
		const int32 Y = Top.Cell / Grid.Width;
		for (int32 Code = 0; Code < NumDirections; ++Code)
		{
			const int32 StepX = DirectionX[Code];
			const int32 StepY = DirectionY[Code];
			if (!Grid.IsWalkable(X + StepX, Y + StepY))
			{
				continue;
			}
			const bool bDiagonal = StepX != 0 && StepY != 0;
			if (bDiagonal && (!Grid.IsWalkable(X + StepX, Y) || !Grid.IsWalkable(X, Y + StepY)))
			{
				continue;
			}
			const int32 Cost = Top.Cost + (bDiagonal ? DiagonalCost : StraightCost);
			const int32 Next = Grid.ToIndex(X + StepX, Y + StepY);
			if (Cost < Best[Next])
			{
				Best[Next] = Cost;

				// The neighbor's first step goes back the way this step came
				OutDirections[Next] = static_cast<uint8>((Code + NumDirections / 2) % NumDirections);
				Open.HeapPush({Cost, Next}, Cheaper);
			}
		}
	}

	OutDistances.SetNumUninitialized(NumCells, EAllowShrinking::No);
	for (int32 Cell = 0; Cell < NumCells; ++Cell)
	{
		OutDistances[Cell] = Best[Cell] == MAX_int32 ? Unreachable : static_cast<uint16>(FMath::Min(Best[Cell], Unreachable - 1));
	}
}
