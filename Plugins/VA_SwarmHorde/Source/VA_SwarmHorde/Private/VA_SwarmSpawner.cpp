// Copyright (c) 2026 Vanan Andreas.

#include "VA_SwarmSpawner.h"

#include "VA_FlowFieldGrid.h"

void FVA_SwarmSpawner::Init(const FVA_FlowFieldGrid& Grid, int32 Seed)
{
	Random.Initialize(Seed);
	EdgeCells.Reset();
	TBitArray<> IsEdge(false, Grid.NumCells());
	auto AddFirstWalkable = [&](int32 X, int32 Y, int32 StepX, int32 StepY)
	{
		for (; Grid.IsInside(X, Y); X += StepX, Y += StepY)
		{
			if (Grid.IsWalkable(X, Y))
			{
				IsEdge[Grid.ToIndex(X, Y)] = true;
				return;
			}
		}
	};
	for (int32 Y = 0; Y < Grid.Height; ++Y)
	{
		AddFirstWalkable(0, Y, 1, 0);
		AddFirstWalkable(Grid.Width - 1, Y, -1, 0);
	}
	for (int32 X = 0; X < Grid.Width; ++X)
	{
		AddFirstWalkable(X, 0, 0, 1);
		AddFirstWalkable(X, Grid.Height - 1, 0, -1);
	}
	for (TConstSetBitIterator<> It(IsEdge); It; ++It)
	{
		EdgeCells.Add(It.GetIndex());
	}
}

void FVA_SwarmSpawner::PickPoints(const FVA_FlowFieldGrid& Grid, TConstArrayView<FView> Views, int32 Count, TArray<FVector2f>& OutPoints)
{
	OutPoints.Reset();
	if (EdgeCells.IsEmpty())
	{
		return;
	}

	// cos(60 degrees): half of a 90 degree field of view plus a margin
	constexpr double CosHalfCone = 0.5;
	Candidates.Reset();
	for (const int32 Cell : EdgeCells)
	{
		const FVector Center = Grid.GetCellCenter(Cell);
		bool bSeen = false;
		for (const FView& View : Views)
		{
			const FVector ToCell = (Center - View.Location).GetSafeNormal2D();
			bSeen |= FVector::DotProduct(ToCell, View.Forward.GetSafeNormal2D()) > CosHalfCone;
		}
		if (!bSeen)
		{
			Candidates.Add(Cell);
		}
	}
	const TArray<int32>& Pool = Candidates.IsEmpty() ? EdgeCells : Candidates;

	const float Jitter = Grid.CellSize * 0.4f;
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const FVector Center = Grid.GetCellCenter(Pool[Random.RandHelper(Pool.Num())]);
		OutPoints.Add(
			FVector2f(static_cast<float>(Center.X) + Random.FRandRange(-Jitter, Jitter), static_cast<float>(Center.Y) + Random.FRandRange(-Jitter, Jitter)));
	}
}
