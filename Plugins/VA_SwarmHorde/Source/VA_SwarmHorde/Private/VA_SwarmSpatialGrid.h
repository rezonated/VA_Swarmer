// Copyright (c) 2026 Vanan Andreas.

#pragma once

#include "CoreMinimal.h"

// A uniform grid over the arena, rebuilt each frame by a counting sort into flat arrays ordered by cell. Entries are circles: fodder, and
// elites with a larger radius. The arrays keep their capacity, so a rebuild does not allocate once they reach the horde cap.
class FVA_SwarmSpatialGrid
{
public:
	// Origin is the outer corner of cell 0 in the floor plane
	void Init(const FVector2f& InOrigin, float InCellSize, int32 InWidth, int32 InHeight);

	// Entry I has its center at Positions[I] and radius Radii[I]. Entries outside the grid go to the nearest edge cell.
	void Build(TConstArrayView<FVector2f> Positions, TConstArrayView<float> Radii);

	// Calls Visit(EntryIndex, Position, Radius) for every entry whose circle overlaps the circle at Center
	template <typename FuncType> void QueryCircle(const FVector2f& Center, float Radius, FuncType&& Visit) const
	{
		const float Reach = Radius + MaxRadius;
		const int32 MinX = ClampX(Center.X - Reach);
		const int32 MaxX = ClampX(Center.X + Reach);
		const int32 MinY = ClampY(Center.Y - Reach);
		const int32 MaxY = ClampY(Center.Y + Reach);
		for (int32 Y = MinY; Y <= MaxY; ++Y)
		{
			const int32 RowStart = CellStarts[Y * Width + MinX];
			const int32 RowEnd = CellStarts[Y * Width + MaxX + 1];
			for (int32 Sorted = RowStart; Sorted < RowEnd; ++Sorted)
			{
				const float Touch = Radius + SortedRadii[Sorted];
				if (FVector2f::DistSquared(SortedPositions[Sorted], Center) <= Touch * Touch)
				{
					Visit(SortedEntries[Sorted], SortedPositions[Sorted], SortedRadii[Sorted]);
				}
			}
		}
	}

	int32 Num() const { return SortedEntries.Num(); }

private:
	int32 ClampX(float X) const { return FMath::Clamp(FMath::FloorToInt32((X - Origin.X) * InvCellSize), 0, Width - 1); }
	int32 ClampY(float Y) const { return FMath::Clamp(FMath::FloorToInt32((Y - Origin.Y) * InvCellSize), 0, Height - 1); }

	FVector2f Origin = FVector2f::ZeroVector;
	float InvCellSize = 1.f;
	int32 Width = 1;
	int32 Height = 1;
	float MaxRadius = 0.f;

	// One more than cells: the entries of cell C are CellStarts[C] to CellStarts[C + 1]. Rows are contiguous, so a query walks one span per row.
	TArray<int32> CellStarts;
	TArray<int32> EntryCells;
	TArray<int32> SortedEntries;
	TArray<FVector2f> SortedPositions;
	TArray<float> SortedRadii;
};
