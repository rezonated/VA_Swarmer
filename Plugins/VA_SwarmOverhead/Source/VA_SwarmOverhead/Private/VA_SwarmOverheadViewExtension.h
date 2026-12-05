// Copyright (c) 2026 Vanan Andreas.

#pragma once

#include "CoreMinimal.h"
#include "RHIResources.h"
#include "SceneViewExtension.h"
#include "VA_SwarmOverheadNumberRing.h"
#include "VA_SwarmOverheadTypes.h"

struct FPostProcessMaterialInputs;
struct FScreenPassTexture;

// What the game thread hands the render thread each frame
struct FVA_OverheadFrame
{
	TArray<FVA_OverheadBarInstance> Bars;
	TArray<FVA_OverheadLabelInstance> Labels;

	// Ring entries written since the last frame, in ring order, and the ring slots they go to
	TArray<FVA_OverheadNumberEntry> NewNumbers;
	FVA_SwarmOverheadNumberRing::FRange NewRanges[2];
	int32 NumNewRanges = 0;

	FVA_SwarmOverheadNumberRing::FRange LiveRanges[2];
	int32 NumLiveRanges = 0;

	// Styles holds new constants only when this is set
	bool bStylesChanged = false;
	FVA_OverheadStyleConstants Styles;
};

// Draws the bars, their labels and the damage numbers into scene color after tonemapping: one raster pass with an instanced draw for each.
// Instance data lives in persistent vertex buffers, and only the new damage number entries are copied each frame.
class FVA_OverheadViewExtension : public FWorldSceneViewExtension
{
public:
	FVA_OverheadViewExtension(const FAutoRegister& AutoRegister, UWorld* InWorld);

	// Game thread: fill the frame BeginFrame returns, then call SubmitFrame
	FVA_OverheadFrame& BeginFrame() { return Frames[WriteSlot]; }
	void SubmitFrame();

	virtual void SubscribeToPostProcessingPass(
		EPostProcessingPass Pass, const FSceneView& View, FPostProcessingPassDelegateArray& InOutPassCallbacks, bool bIsPassEnabled) override;

private:
	void Upload_RenderThread(FRHICommandListImmediate& RHICmdList, const FVA_OverheadFrame& Frame);
	FScreenPassTexture Draw_RenderThread(FRDGBuilder& GraphBuilder, const FSceneView& View, const FPostProcessMaterialInputs& Inputs);

	// The game thread waits for the render thread at the end of each frame, so it is at most one frame ahead and three slots never overlap
	FVA_OverheadFrame Frames[3];
	int32 WriteSlot = 0;

	// Render thread from here
	FBufferRHIRef BarBuffer;
	int32 BarCapacity = 0;
	int32 NumBars = 0;

	FBufferRHIRef LabelBuffer;
	int32 LabelCapacity = 0;
	int32 NumLabels = 0;

	FBufferRHIRef NumberBuffer;
	FVA_SwarmOverheadNumberRing::FRange LiveRanges[2];
	int32 NumLiveRanges = 0;

	FVA_OverheadStyleConstants Styles;
	bool bHasStyles = false;
};
