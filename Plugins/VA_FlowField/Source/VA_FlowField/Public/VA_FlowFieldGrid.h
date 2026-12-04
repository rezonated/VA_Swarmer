// Copyright (c) 2026 Vanan Andreas.

#pragma once

#include "CoreMinimal.h"

class UWorld;

namespace VA_FlowField
{
	// Direction codes: 0 is +X, then counterclockwise seen from above in 45 degree steps, so 2 is +Y, 4 is -X and 6 is -Y
	inline constexpr int32 NumDirections = 8;
	inline constexpr int32 DirectionX[NumDirections] = {1, 1, 0, -1, -1, -1, 0, 1};
	inline constexpr int32 DirectionY[NumDirections] = {0, 1, 1, 1, 0, -1, -1, -1};

	// The code of a goal cell, a blocked cell, and a cell no goal reaches
	inline constexpr uint8 NoDirection = 0xFF;

	// The distance of a blocked cell and of a cell no goal reaches
	inline constexpr uint16 Unreachable = MAX_uint16;

	// The unit vector of a direction code, zero for NoDirection
	VA_FLOWFIELD_API FVector2f GetDirectionVector(uint8 Code);
} // namespace VA_FlowField

// A flat grid of square cells over an arena with one walkable bit per cell. Cell X runs along +X and row Y along +Y.
struct VA_FLOWFIELD_API FVA_FlowFieldGrid
{
	// The outer corner of cell 0, at floor height
	FVector Origin = FVector::ZeroVector;
	float CellSize = 100.f;
	int32 Width = 0;
	int32 Height = 0;

	// Set for walkable cells
	TBitArray<> Walkable;

	// Every cell walkable
	void Init(const FVector& InOrigin, float InCellSize, int32 InWidth, int32 InHeight);

	// Blocks each cell where a box over it, from 20 cm to 200 cm above the floor, overlaps static collision
	void Bake(const UWorld& World);

	int32 NumCells() const { return Width * Height; }
	bool IsInside(int32 X, int32 Y) const { return X >= 0 && Y >= 0 && X < Width && Y < Height; }
	int32 ToIndex(int32 X, int32 Y) const { return Y * Width + X; }
	bool IsWalkable(int32 X, int32 Y) const { return IsInside(X, Y) && Walkable[ToIndex(X, Y)]; }

	// The cell under Position, or INDEX_NONE outside the grid
	int32 FindCell(const FVector& Position) const;

	// At floor height
	FVector GetCellCenter(int32 Index) const;
};
