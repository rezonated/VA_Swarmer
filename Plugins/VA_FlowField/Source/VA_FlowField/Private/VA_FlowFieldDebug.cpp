// Copyright (c) 2026 Vanan Andreas.

#include "DrawDebugHelpers.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "VA_FlowFieldSubsystem.h"

#if !UE_BUILD_SHIPPING && ENABLE_DRAW_DEBUG

namespace VA_FlowFieldDebug
{
	// Blocked cells as red crosses and each reached cell's direction as a green arrow, for Seconds (5 by default)
	void Draw(const TArray<FString>& Args, UWorld* World)
	{
		const UVA_FlowFieldSubsystem* Subsystem = World ? World->GetSubsystem<UVA_FlowFieldSubsystem>() : nullptr;
		if (!Subsystem)
		{
			return;
		}
		const float Seconds = Args.IsEmpty() ? 5.f : FCString::Atof(*Args[0]);
		const FVA_FlowFieldGrid& Grid = Subsystem->GetGrid();
		const TConstArrayView<uint8> Directions = Subsystem->GetDirections();
		const double Half = Grid.CellSize * 0.4;
		const FVector Lift(0.0, 0.0, 10.0);
		for (int32 Cell = 0; Cell < Grid.NumCells(); ++Cell)
		{
			const FVector Center = Grid.GetCellCenter(Cell) + Lift;
			if (!Grid.Walkable[Cell])
			{
				DrawDebugLine(World, Center - FVector(Half, Half, 0.0), Center + FVector(Half, Half, 0.0), FColor::Red, false, Seconds);
				DrawDebugLine(World, Center - FVector(Half, -Half, 0.0), Center + FVector(Half, -Half, 0.0), FColor::Red, false, Seconds);
			}
			else if (Directions.IsValidIndex(Cell) && Directions[Cell] != VA_FlowField::NoDirection)
			{
				const FVector2f Direction = VA_FlowField::GetDirectionVector(Directions[Cell]);
				DrawDebugDirectionalArrow(World, Center, Center + FVector(Direction.X, Direction.Y, 0.0) * Half * 2.0, 20.f, FColor::Green, false, Seconds);
			}
		}
	}

	FAutoConsoleCommandWithWorldAndArgs DrawCommand(TEXT("VA.FlowField.Draw"),
		TEXT("Draws the flow field: blocked cells red, directions green. Argument: seconds, 5 by default."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Draw));
} // namespace VA_FlowFieldDebug

#endif
