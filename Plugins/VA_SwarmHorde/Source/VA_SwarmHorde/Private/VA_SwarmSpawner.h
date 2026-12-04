// Copyright (c) 2026 Vanan Andreas.

#pragma once

#include "CoreMinimal.h"

struct FVA_FlowFieldGrid;

// Spawn points on the walkable edge of the arena, away from every player's camera view, from a fixed seed
class FVA_SwarmSpawner
{
public:
	struct FView
	{
		FVector Location = FVector::ZeroVector;

		// Unit vector
		FVector Forward = FVector::ForwardVector;
	};

	// The edge cells are the first walkable cell from each side of every row and column
	void Init(const FVA_FlowFieldGrid& Grid, int32 Seed);

	// Count points in edge cells no view sees, inside a cone of 60 degrees each side of its forward. When every edge cell is seen, any edge cell.
	void PickPoints(const FVA_FlowFieldGrid& Grid, TConstArrayView<FView> Views, int32 Count, TArray<FVector2f>& OutPoints);

	int32 NumEdgeCells() const { return EdgeCells.Num(); }

private:
	TArray<int32> EdgeCells;
	TArray<int32> Candidates;
	FRandomStream Random;
};
