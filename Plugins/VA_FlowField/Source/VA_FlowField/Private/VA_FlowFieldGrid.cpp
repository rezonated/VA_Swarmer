// Copyright (c) 2026 Vanan Andreas.

#include "VA_FlowFieldGrid.h"

#include "CollisionQueryParams.h"
#include "Engine/World.h"

FVector2f VA_FlowField::GetDirectionVector(uint8 Code)
{
	// Steering samples once per fodder per frame, so the unit vectors are worked out once
	static const FVector2f Vectors[NumDirections] = {FVector2f(1.f, 0.f), FVector2f(UE_INV_SQRT_2, UE_INV_SQRT_2), FVector2f(0.f, 1.f),
		FVector2f(-UE_INV_SQRT_2, UE_INV_SQRT_2), FVector2f(-1.f, 0.f), FVector2f(-UE_INV_SQRT_2, -UE_INV_SQRT_2), FVector2f(0.f, -1.f),
		FVector2f(UE_INV_SQRT_2, -UE_INV_SQRT_2)};
	return Code < NumDirections ? Vectors[Code] : FVector2f::ZeroVector;
}

void FVA_FlowFieldGrid::Init(const FVector& InOrigin, float InCellSize, int32 InWidth, int32 InHeight)
{
	Origin = InOrigin;
	CellSize = InCellSize;
	Width = FMath::Max(InWidth, 0);
	Height = FMath::Max(InHeight, 0);
	Walkable.Init(true, NumCells());
}

void FVA_FlowFieldGrid::Bake(const UWorld& World)
{
	constexpr double FloorClearance = 20.0;
	constexpr double BoxHalfHeight = 90.0;

	// A hair inside the cell, so a wall on a cell border blocks only the cells it enters
	const double HalfCell = CellSize * 0.5 - 1.0;
	const FCollisionShape Box = FCollisionShape::MakeBox(FVector(HalfCell, HalfCell, BoxHalfHeight));
	const FCollisionObjectQueryParams ObjectParams(ECC_WorldStatic);
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(VA_FlowFieldBake));
	for (int32 Index = 0; Index < NumCells(); ++Index)
	{
		const FVector Center = GetCellCenter(Index) + FVector(0.0, 0.0, FloorClearance + BoxHalfHeight);
		Walkable[Index] = !World.OverlapAnyTestByObjectType(Center, FQuat::Identity, ObjectParams, Box, Params);
	}
}

int32 FVA_FlowFieldGrid::FindCell(const FVector& Position) const
{
	const int32 X = FMath::FloorToInt32((Position.X - Origin.X) / CellSize);
	const int32 Y = FMath::FloorToInt32((Position.Y - Origin.Y) / CellSize);
	return IsInside(X, Y) ? ToIndex(X, Y) : INDEX_NONE;
}

FVector FVA_FlowFieldGrid::GetCellCenter(int32 Index) const
{
	const int32 X = Index % Width;
	const int32 Y = Index / Width;
	return Origin + FVector((X + 0.5) * CellSize, (Y + 0.5) * CellSize, 0.0);
}
