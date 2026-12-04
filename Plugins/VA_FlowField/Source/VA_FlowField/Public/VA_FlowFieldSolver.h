// Copyright (c) 2026 Vanan Andreas.

#pragma once

#include "CoreMinimal.h"

struct FVA_FlowFieldGrid;

namespace VA_FlowFieldSolver
{
	inline constexpr int32 StraightCost = 10;
	inline constexpr int32 DiagonalCost = 14;

	// Dijkstra from all goal cells at once over the walkable cells, StraightCost per straight step and DiagonalCost per diagonal step. A
	// diagonal step needs both cells beside it walkable, so no path cuts a blocked corner. Each reached cell gets the direction code of its
	// first step toward the nearest goal and its distance in cost units. Goals get distance 0 and NoDirection, other cells NoDirection and
	// Unreachable. Reads only its arguments, so it runs on any thread.
	VA_FLOWFIELD_API void Solve(const FVA_FlowFieldGrid& Grid, TConstArrayView<int32> GoalCells, TArray<uint8>& OutDirections, TArray<uint16>& OutDistances);
} // namespace VA_FlowFieldSolver
