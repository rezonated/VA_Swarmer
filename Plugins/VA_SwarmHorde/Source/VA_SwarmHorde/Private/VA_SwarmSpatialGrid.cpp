// Copyright (c) 2026 Vanan Andreas.

#include "VA_SwarmSpatialGrid.h"

void FVA_SwarmSpatialGrid::Init(const FVector2f& InOrigin, float InCellSize, int32 InWidth, int32 InHeight)
{
	Origin = InOrigin;
	InvCellSize = 1.f / InCellSize;
	Width = FMath::Max(InWidth, 1);
	Height = FMath::Max(InHeight, 1);
	CellStarts.Init(0, Width * Height + 1);
}

void FVA_SwarmSpatialGrid::Build(TConstArrayView<FVector2f> Positions, TConstArrayView<float> Radii)
{
	const int32 NumEntries = Positions.Num();
	const int32 NumCells = Width * Height;
	FMemory::Memzero(CellStarts.GetData(), CellStarts.Num() * sizeof(int32));
	EntryCells.SetNumUninitialized(NumEntries, EAllowShrinking::No);
	MaxRadius = 0.f;

	for (int32 Entry = 0; Entry < NumEntries; ++Entry)
	{
		const int32 Cell = ClampY(Positions[Entry].Y) * Width + ClampX(Positions[Entry].X);
		EntryCells[Entry] = Cell;
		++CellStarts[Cell + 1];
		MaxRadius = FMath::Max(MaxRadius, Radii[Entry]);
	}

	// Prefix sum: CellStarts[C + 1] is now the end of cell C
	for (int32 Cell = 1; Cell <= NumCells; ++Cell)
	{
		CellStarts[Cell] += CellStarts[Cell - 1];
	}

	// Fill each cell from its end, back to front, so entries keep their order within a cell. Afterwards CellStarts[C + 1] is the start of C.
	SortedEntries.SetNumUninitialized(NumEntries, EAllowShrinking::No);
	SortedPositions.SetNumUninitialized(NumEntries, EAllowShrinking::No);
	SortedRadii.SetNumUninitialized(NumEntries, EAllowShrinking::No);
	for (int32 Entry = NumEntries - 1; Entry >= 0; --Entry)
	{
		const int32 Sorted = --CellStarts[EntryCells[Entry] + 1];
		SortedEntries[Sorted] = Entry;
		SortedPositions[Sorted] = Positions[Entry];
		SortedRadii[Sorted] = Radii[Entry];
	}
	for (int32 Cell = 0; Cell < NumCells; ++Cell)
	{
		CellStarts[Cell] = CellStarts[Cell + 1];
	}
	CellStarts[NumCells] = NumEntries;
}
