// Copyright (c) 2026 Vanan Andreas.

#pragma once

#include "CoreMinimal.h"

namespace VA_SwarmOverhead
{
	inline constexpr int32 MaxBarStyles = 16;
	inline constexpr int32 MaxNumberStyles = 8;
	inline constexpr int32 NumberRingCapacity = 4096;

	// A number shows at most this many digits, so values stop at 999999
	inline constexpr uint32 MaxNumberValue = 999999;

	// The value takes the low 20 bits of the packed float, the style the 3 bits above, which keeps the whole number exact in a float
	inline constexpr uint32 NumberValueBits = 20;

	// Number style of the "Current / Max" labels above bars. VA_OverheadDigits.usf has the same value.
	inline constexpr uint8 LabelNumberStyle = 4;
} // namespace VA_SwarmOverhead

// One bar, read by the vertex shader as a per-instance vertex stream
struct FVA_OverheadBarInstance
{
	FVector3f Anchor = FVector3f::ZeroVector;

	// 0 to 255 of max health
	uint8 Health = 255;
	uint8 DelayedHealth = 255;
	uint8 Style = 0;
	uint8 Flags = 0;
};
static_assert(sizeof(FVA_OverheadBarInstance) == 16, "Bar instances are a 16-byte vertex stream");

// One damage number in the GPU ring
struct FVA_OverheadNumberEntry
{
	FVector3f Position = FVector3f::ZeroVector;
	float SpawnTime = 0.f;

	// Value | Style << NumberValueBits, stored as a float so the vertex stream needs no integer attributes
	float ValueAndStyle = 0.f;
};
static_assert(sizeof(FVA_OverheadNumberEntry) == 20, "Number entries are a 20-byte vertex stream");

// Two numbers above a bar, read by the label vertex shader as a per-instance vertex stream
struct FVA_OverheadLabelInstance
{
	FVector3f Anchor = FVector3f::ZeroVector;

	// Whole numbers up to MaxNumberValue, stored as floats so the vertex stream needs no integer attributes
	float Current = 0.f;
	float Max = 0.f;

	// The bar's style, which places the label on top of the bar
	float BarStyle = 0.f;
};
static_assert(sizeof(FVA_OverheadLabelInstance) == 24, "Label instances are a 24-byte vertex stream");

// The style set as shader constants, colors already encoded for the post-tonemap target
struct FVA_OverheadStyleConstants
{
	// x, y: bar size in pixels at 1080 lines. z: pixels above the anchor. w: cm above the anchor point.
	FVector4f BarSize[VA_SwarmOverhead::MaxBarStyles];
	FVector4f BarFill[VA_SwarmOverhead::MaxBarStyles];
	FVector4f BarDelayed[VA_SwarmOverhead::MaxBarStyles];
	FVector4f BarBack[VA_SwarmOverhead::MaxBarStyles];

	// x: digit height in pixels at 1080 lines. y: rise in pixels. z: lifetime in seconds. w: share of the lifetime spent fading.
	FVector4f NumberSize[VA_SwarmOverhead::MaxNumberStyles];
	FVector4f NumberColor[VA_SwarmOverhead::MaxNumberStyles];
};
