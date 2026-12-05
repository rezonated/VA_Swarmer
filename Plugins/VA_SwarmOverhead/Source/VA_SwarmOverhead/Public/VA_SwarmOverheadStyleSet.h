// Copyright (c) 2026 Vanan Andreas.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Engine/DeveloperSettings.h"
#include "VA_SwarmOverheadStyleSet.generated.h"

// How one kind of bar looks. Pixel sizes are for a view whose shorter side is 1080 pixels and scale with it.
USTRUCT(BlueprintType)
struct VA_SWARMOVERHEAD_API FVA_SwarmOverheadBarStyle
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Bar")
	FVector2D Size = FVector2D(96.0, 9.0);

	// Pixels between the anchor and the bottom of the bar
	UPROPERTY(EditAnywhere, Category = "Bar")
	float PixelOffset = 8.f;

	// Centimeters added to the anchor's height before projection, for anchors on the floor
	UPROPERTY(EditAnywhere, Category = "Bar")
	float AnchorHeight = 0.f;

	UPROPERTY(EditAnywhere, Category = "Bar")
	FLinearColor Fill = FLinearColor(0.85f, 0.1f, 0.08f);

	// Shows the health just lost, until the delayed health catches up
	UPROPERTY(EditAnywhere, Category = "Bar")
	FLinearColor DelayedFill = FLinearColor(1.f, 0.8f, 0.25f);

	UPROPERTY(EditAnywhere, Category = "Bar")
	FLinearColor Background = FLinearColor(0.02f, 0.02f, 0.02f, 0.75f);
};

// How one kind of damage number looks
USTRUCT(BlueprintType)
struct VA_SWARMOVERHEAD_API FVA_SwarmOverheadNumberStyle
{
	GENERATED_BODY()

	// Pixels at 1080 lines
	UPROPERTY(EditAnywhere, Category = "Number")
	float DigitHeight = 22.f;

	UPROPERTY(EditAnywhere, Category = "Number")
	FLinearColor Color = FLinearColor(1.f, 0.95f, 0.6f);

	// Pixels the number rises over its lifetime
	UPROPERTY(EditAnywhere, Category = "Number")
	float RiseDistance = 50.f;

	UPROPERTY(EditAnywhere, Category = "Number", meta = (ClampMin = "0.05"))
	float Lifetime = 0.9f;
};

// Up to 16 bar styles and 8 number styles. A bar's or a number's style byte picks the entry. The game's bar style indices are in
// VA_SwarmBarStyles. Number styles: 0 damage dealt, 1 heavy damage dealt, 2 damage taken, 3 the floating text benchmark, 4 the
// "Current / Max" label above a bar, which uses only the digit height and color.
UCLASS(BlueprintType)
class VA_SWARMOVERHEAD_API UVA_SwarmOverheadStyleSet : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UVA_SwarmOverheadStyleSet();

	UPROPERTY(EditAnywhere, Category = "Styles")
	TArray<FVA_SwarmOverheadBarStyle> BarStyles;

	UPROPERTY(EditAnywhere, Category = "Styles")
	TArray<FVA_SwarmOverheadNumberStyle> NumberStyles;

	// Changes when the asset is edited, so the overhead subsystem uploads it again
	uint32 GetVersion() const { return Version; }

	static void MakeDefaults(TArray<FVA_SwarmOverheadBarStyle>& OutBars, TArray<FVA_SwarmOverheadNumberStyle>& OutNumbers);

#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& Event) override;
#endif

private:
	uint32 Version = 0;
};

UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "VA Swarm Overhead"))
class VA_SWARMOVERHEAD_API UVA_SwarmOverheadSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UVA_SwarmOverheadSettings();

	// Without it the overhead uses the built-in default styles
	UPROPERTY(Config, EditAnywhere, Category = "Styles")
	TSoftObjectPtr<UVA_SwarmOverheadStyleSet> StyleSet;
};
