// Copyright (c) 2026 Vanan Andreas.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Tasks/Task.h"
#include "VA_FlowFieldGrid.h"
#include "VA_FlowFieldSubsystem.generated.h"

// The arena grid and the flow field toward the goals, for the server. A worker solves at most every SolveSeconds when the goals change, and
// the frame start swaps in the finished solve, so Sample reads one solve for the whole frame.
UCLASS()
class VA_FLOWFIELD_API UVA_FlowFieldSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	static constexpr double SolveSeconds = 0.25;

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// Lays the grid over the arena and bakes it against static collision. Origin is the outer corner of cell 0 at floor height. Drops the
	// last solve.
	void Bake(const FVector& Origin, float CellSize, int32 Width, int32 Height);

	// The goals of the next solve. Positions outside the grid or in blocked cells count for nothing.
	void SetGoals(TConstArrayView<FVector> Positions);

	// The unit direction toward the nearest goal from the last finished solve. Zero outside the grid, in a blocked cell, at a goal, where no
	// goal is reachable and before the first solve. Any thread, during the frame.
	FVector2f Sample(const FVector& Position) const;

	// The center of the walkable cell nearest to Position within MaxDistance, at floor height
	bool FindWalkableCellNear(const FVector& Position, float MaxDistance, FVector& OutLocation) const;

	const FVA_FlowFieldGrid& GetGrid() const { return Grid; }
	bool HasSolve() const { return bHasSolve; }

	// The last finished solve, one entry per cell. Empty before the first solve.
	TConstArrayView<uint8> GetDirections() const;
	TConstArrayView<uint16> GetDistances() const;

private:
	void OnWorldTickStart(UWorld* World, ELevelTick TickType, float DeltaSeconds);

	struct FResult
	{
		TArray<uint8> Directions;
		TArray<uint16> Distances;
	};

	FVA_FlowFieldGrid Grid;

	// Sample reads Results[ReadIndex]. The worker writes the other one.
	FResult Results[2];
	int32 ReadIndex = 0;
	bool bHasSolve = false;

	// From SetGoals, and the goals of the running or last solve
	TArray<int32> GoalCells;
	TArray<int32> SolveGoalCells;

	UE::Tasks::FTask SolveTask;
	double NextSolveTime = 0.0;
	FDelegateHandle TickStartHandle;
};
