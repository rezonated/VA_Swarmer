// Copyright (c) 2026 Vanan Andreas.

#include "VA_SwarmOverheadStyleSet.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(VA_SwarmOverheadStyleSet)

UVA_SwarmOverheadStyleSet::UVA_SwarmOverheadStyleSet()
{
	MakeDefaults(BarStyles, NumberStyles);
}

void UVA_SwarmOverheadStyleSet::MakeDefaults(TArray<FVA_SwarmOverheadBarStyle>& OutBars, TArray<FVA_SwarmOverheadNumberStyle>& OutNumbers)
{
	const FLinearColor Delayed(1.f, 0.8f, 0.25f);
	const FLinearColor Back(0.02f, 0.02f, 0.02f, 0.75f);
	const auto Bar = [&Delayed, &Back](FVector2D Size, float PixelOffset, float AnchorHeight, FLinearColor Fill)
	{
		FVA_SwarmOverheadBarStyle Style;
		Style.Size = Size;
		Style.PixelOffset = PixelOffset;
		Style.AnchorHeight = AnchorHeight;
		Style.Fill = Fill;
		Style.DelayedFill = Delayed;
		Style.Background = Back;
		return Style;
	};
	OutBars.Reset();
	// 0 fodder: the anchor is the fodder's feet on the floor
	OutBars.Add(Bar(FVector2D(56.0, 6.0), 4.f, 190.f, FLinearColor(0.85f, 0.1f, 0.08f)));
	// 1 elite
	OutBars.Add(Bar(FVector2D(120.0, 10.0), 6.f, 0.f, FLinearColor(0.95f, 0.3f, 0.05f)));
	// 2 other players
	OutBars.Add(Bar(FVector2D(90.0, 8.0), 6.f, 0.f, FLinearColor(0.15f, 0.55f, 1.f)));
	// 3 the local player
	OutBars.Add(Bar(FVector2D(100.0, 10.0), 6.f, 0.f, FLinearColor(0.2f, 0.85f, 0.3f)));
	// 4 the crowd benchmark, sized like the stock plugin's default bar
	OutBars.Add(Bar(FVector2D(96.0, 9.0), 48.f, 0.f, FLinearColor(0.2f, 0.85f, 0.3f)));

	const auto Number = [](float DigitHeight, FLinearColor Color, float RiseDistance, float Lifetime)
	{
		FVA_SwarmOverheadNumberStyle Style;
		Style.DigitHeight = DigitHeight;
		Style.Color = Color;
		Style.RiseDistance = RiseDistance;
		Style.Lifetime = Lifetime;
		return Style;
	};
	OutNumbers.Reset();
	OutNumbers.Add(Number(22.f, FLinearColor(1.f, 0.95f, 0.6f), 50.f, 0.9f));
	OutNumbers.Add(Number(30.f, FLinearColor(1.f, 0.5f, 0.08f), 70.f, 1.1f));
	OutNumbers.Add(Number(24.f, FLinearColor(1.f, 0.2f, 0.2f), 40.f, 0.9f));
	OutNumbers.Add(Number(20.f, FLinearColor(1.f, 1.f, 1.f), 60.f, 1.5f));
	OutNumbers.Add(Number(18.f, FLinearColor(1.f, 1.f, 1.f), 0.f, 1.f));
}

#if WITH_EDITOR
void UVA_SwarmOverheadStyleSet::PostEditChangeProperty(FPropertyChangedEvent& Event)
{
	Super::PostEditChangeProperty(Event);
	++Version;
}
#endif

UVA_SwarmOverheadSettings::UVA_SwarmOverheadSettings()
{
	StyleSet = TSoftObjectPtr<UVA_SwarmOverheadStyleSet>(FSoftObjectPath(TEXT("/VA_SwarmOverhead/DA_OverheadStyles_Default.DA_OverheadStyles_Default")));
}
