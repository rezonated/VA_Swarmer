// Copyright (c) 2026 Vanan Andreas.

#include "VA_FlowFieldSubsystem.h"

#include "Engine/World.h"
#include "VA_FlowFieldSolver.h"

void UVA_FlowFieldSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	TickStartHandle = FWorldDelegates::OnWorldTickStart.AddUObject(this, &UVA_FlowFieldSubsystem::OnWorldTickStart);
}

void UVA_FlowFieldSubsystem::Deinitialize()
{
	FWorldDelegates::OnWorldTickStart.Remove(TickStartHandle);
	SolveTask.Wait();
	Super::Deinitialize();
}

void UVA_FlowFieldSubsystem::Bake(const FVector& Origin, float CellSize, int32 Width, int32 Height)
{
	SolveTask.Wait();
	SolveTask = {};
	Grid.Init(Origin, CellSize, Width, Height);
	Grid.Bake(*GetWorld());
	bHasSolve = false;
	SolveGoalCells.Reset();
	NextSolveTime = 0.0;
}

void UVA_FlowFieldSubsystem::SetGoals(TConstArrayView<FVector> Positions)
{
	GoalCells.Reset();
	for (const FVector& Position : Positions)
	{
		const int32 Cell = Grid.FindCell(Position);
		if (Cell != INDEX_NONE && Grid.Walkable[Cell])
		{
			GoalCells.AddUnique(Cell);
		}
	}

	// Sorted, so the same goals in another order are no change
	GoalCells.Sort();
}

void UVA_FlowFieldSubsystem::OnWorldTickStart(UWorld* World, ELevelTick TickType, float DeltaSeconds)
{
	if (World != GetWorld() || Grid.NumCells() == 0)
	{
		return;
	}

	if (SolveTask.IsValid() && SolveTask.IsCompleted())
	{
		SolveTask = {};
		ReadIndex ^= 1;
		bHasSolve = true;
	}

	const double Now = World->GetTimeSeconds();
	if (!SolveTask.IsValid() && Now >= NextSolveTime && (!bHasSolve || GoalCells != SolveGoalCells))
	{
		SolveGoalCells = GoalCells;
		NextSolveTime = Now + SolveSeconds;
		FResult& Write = Results[ReadIndex ^ 1];
		SolveTask =
			UE::Tasks::Launch(UE_SOURCE_LOCATION, [this, &Write] { VA_FlowFieldSolver::Solve(Grid, SolveGoalCells, Write.Directions, Write.Distances); });
	}
}

FVector2f UVA_FlowFieldSubsystem::Sample(const FVector& Position) const
{
	const int32 Cell = bHasSolve ? Grid.FindCell(Position) : INDEX_NONE;
	return Cell != INDEX_NONE ? VA_FlowField::GetDirectionVector(Results[ReadIndex].Directions[Cell]) : FVector2f::ZeroVector;
}

bool UVA_FlowFieldSubsystem::FindWalkableCellNear(const FVector& Position, float MaxDistance, FVector& OutLocation) const
{
	if (Grid.NumCells() == 0 || Grid.CellSize <= 0.f)
	{
		return false;
	}

	const int32 CenterX = FMath::FloorToInt32((Position.X - Grid.Origin.X) / Grid.CellSize);
	const int32 CenterY = FMath::FloorToInt32((Position.Y - Grid.Origin.Y) / Grid.CellSize);
	const int32 Reach = FMath::CeilToInt32(MaxDistance / Grid.CellSize);
	double BestDistanceSquared = FMath::Square(static_cast<double>(MaxDistance));
	int32 BestCell = INDEX_NONE;
	for (int32 Y = CenterY - Reach; Y <= CenterY + Reach; ++Y)
	{
		for (int32 X = CenterX - Reach; X <= CenterX + Reach; ++X)
		{
			if (!Grid.IsWalkable(X, Y))
			{
				continue;
			}
			const double DistanceSquared = FVector::DistSquared2D(Grid.GetCellCenter(Grid.ToIndex(X, Y)), Position);
			if (DistanceSquared <= BestDistanceSquared)
			{
				BestDistanceSquared = DistanceSquared;
				BestCell = Grid.ToIndex(X, Y);
			}
		}
	}
	if (BestCell == INDEX_NONE)
	{
		return false;
	}
	OutLocation = Grid.GetCellCenter(BestCell);
	return true;
}

TConstArrayView<uint8> UVA_FlowFieldSubsystem::GetDirections() const
{
	return bHasSolve ? TConstArrayView<uint8>(Results[ReadIndex].Directions) : TConstArrayView<uint8>();
}

TConstArrayView<uint16> UVA_FlowFieldSubsystem::GetDistances() const
{
	return bHasSolve ? TConstArrayView<uint16>(Results[ReadIndex].Distances) : TConstArrayView<uint16>();
}
