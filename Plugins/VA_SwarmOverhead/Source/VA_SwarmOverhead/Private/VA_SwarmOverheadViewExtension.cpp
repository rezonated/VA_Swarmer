// Copyright (c) 2026 Vanan Andreas.

#include "VA_SwarmOverheadViewExtension.h"

#include "GlobalShader.h"
#include "PipelineStateCache.h"
#include "PostProcess/PostProcessMaterialInputs.h"
#include "ProfilingDebugging/RealtimeGPUProfiler.h"
#include "RHIStaticStates.h"
#include "RenderGraphBuilder.h"
#include "RenderGraphEvent.h"
#include "RenderingThread.h"
#include "SceneView.h"
#include "ScreenPass.h"
#include "VA_SwarmOverheadShaders.h"

DECLARE_GPU_STAT(VA_OverheadBars);

BEGIN_SHADER_PARAMETER_STRUCT(FVA_OverheadPassParameters, )
SHADER_PARAMETER_STRUCT_INCLUDE(FVA_OverheadShaderParameters, Shader)
RENDER_TARGET_BINDING_SLOTS()
END_SHADER_PARAMETER_STRUCT()

namespace VA_SwarmOverheadDraw
{
	// Two triangles per quad. Digits draw six quads per number, one per digit.
	constexpr uint32 BarPrimitives = 2;
	constexpr uint32 NumberPrimitives = 12;

	// A label draws up to 13 quads: six digits, the slash and six digits
	constexpr uint32 LabelPrimitives = 26;

	// Sizes in the style set are pixels for a view whose shorter side has this many
	constexpr float ReferenceLines = 1080.f;

	void FillParameters(FVA_OverheadShaderParameters& Out, const FSceneView& View, const FIntRect& ViewRect, const FVA_OverheadStyleConstants& Styles)
	{
		using namespace VA_SwarmOverhead;
		const FViewMatrices& Matrices = View.ViewMatrices;

		// Without the temporal jitter, which would shake the bars after tonemapping
		Out.TranslatedWorldToClip = FMatrix44f(Matrices.GetTranslatedViewMatrix() * Matrices.GetViewToClipNoAA());
		Out.PreViewTranslation = FVector3f(Matrices.GetPreViewTranslation());
		const FIntPoint Size(FMath::Max(ViewRect.Width(), 1), FMath::Max(ViewRect.Height(), 1));
		Out.PixelScale = FMath::Min(Size.X, Size.Y) / ReferenceLines;
		Out.InvViewSize = FVector2f(1.f / Size.X, 1.f / Size.Y);
		Out.Time = View.Family ? View.Family->Time.GetWorldTimeSeconds() : 0.f;
		for (int32 Index = 0; Index < MaxBarStyles; ++Index)
		{
			Out.BarSize[Index] = Styles.BarSize[Index];
			Out.BarFill[Index] = Styles.BarFill[Index];
			Out.BarDelayed[Index] = Styles.BarDelayed[Index];
			Out.BarBack[Index] = Styles.BarBack[Index];
		}
		for (int32 Index = 0; Index < MaxNumberStyles; ++Index)
		{
			Out.NumberSize[Index] = Styles.NumberSize[Index];
			Out.NumberColor[Index] = Styles.NumberColor[Index];
		}
	}

	// Copies one frame's instances into a dynamic vertex buffer, which grows to the next power of two when they do not fit
	template <typename InstanceType>
	int32 UploadInstances(FRHICommandListImmediate& RHICmdList, FBufferRHIRef& Buffer, int32& Capacity, const TArray<InstanceType>& Instances,
		int32 MinCapacity, const TCHAR* Name)
	{
		const int32 Num = Instances.Num();
		if (Num == 0)
		{
			return 0;
		}
		if (!Buffer.IsValid() || Capacity < Num)
		{
			Capacity = FMath::RoundUpToPowerOfTwo(FMath::Max(Num, MinCapacity));
			const FRHIBufferCreateDesc Desc = FRHIBufferCreateDesc::CreateVertex<InstanceType>(Name, Capacity)
												  .AddUsage(EBufferUsageFlags::Dynamic)
												  .SetInitialState(ERHIAccess::VertexOrIndexBuffer)
												  .SetInitActionNone();
			Buffer = RHICmdList.CreateBuffer(Desc);
		}
		const uint32 Size = Num * sizeof(InstanceType);
		void* Data = RHICmdList.LockBuffer(Buffer, 0, Size, RLM_WriteOnly);
		FMemory::Memcpy(Data, Instances.GetData(), Size);
		RHICmdList.UnlockBuffer(Buffer);
		return Num;
	}
} // namespace VA_SwarmOverheadDraw

FVA_OverheadViewExtension::FVA_OverheadViewExtension(const FAutoRegister& AutoRegister, UWorld* InWorld) : FWorldSceneViewExtension(AutoRegister, InWorld) {}

void FVA_OverheadViewExtension::SubmitFrame()
{
	const int32 Slot = WriteSlot;
	WriteSlot = (WriteSlot + 1) % UE_ARRAY_COUNT(Frames);
	TSharedRef<FVA_OverheadViewExtension, ESPMode::ThreadSafe> Self = StaticCastSharedRef<FVA_OverheadViewExtension>(AsShared());
	ENQUEUE_RENDER_COMMAND(VA_OverheadUpload)
	([Self, Slot](FRHICommandListImmediate& RHICmdList) { Self->Upload_RenderThread(RHICmdList, Self->Frames[Slot]); });
}

void FVA_OverheadViewExtension::Upload_RenderThread(FRHICommandListImmediate& RHICmdList, const FVA_OverheadFrame& Frame)
{
	using namespace VA_SwarmOverhead;
	if (Frame.bStylesChanged)
	{
		Styles = Frame.Styles;
		bHasStyles = true;
	}

	NumBars = VA_SwarmOverheadDraw::UploadInstances(RHICmdList, BarBuffer, BarCapacity, Frame.Bars, 256, TEXT("VA_OverheadBars"));
	NumLabels = VA_SwarmOverheadDraw::UploadInstances(RHICmdList, LabelBuffer, LabelCapacity, Frame.Labels, 4, TEXT("VA_OverheadLabels"));

	if (!NumberBuffer.IsValid())
	{
		const FRHIBufferCreateDesc Desc = FRHIBufferCreateDesc::CreateVertex<FVA_OverheadNumberEntry>(TEXT("VA_OverheadNumbers"), NumberRingCapacity)
											  .AddUsage(EBufferUsageFlags::Static)
											  .SetInitialState(ERHIAccess::VertexOrIndexBuffer)
											  .SetInitActionZeroData();
		NumberBuffer = RHICmdList.CreateBuffer(Desc);
	}
	int32 Copied = 0;
	for (int32 RangeIndex = 0; RangeIndex < Frame.NumNewRanges; ++RangeIndex)
	{
		const FVA_SwarmOverheadNumberRing::FRange& Range = Frame.NewRanges[RangeIndex];
		const uint32 Size = Range.Count * sizeof(FVA_OverheadNumberEntry);
		void* Data = RHICmdList.LockBuffer(NumberBuffer, Range.Start * sizeof(FVA_OverheadNumberEntry), Size, RLM_WriteOnly);
		FMemory::Memcpy(Data, Frame.NewNumbers.GetData() + Copied, Size);
		RHICmdList.UnlockBuffer(NumberBuffer);
		Copied += Range.Count;
	}
	NumLiveRanges = Frame.NumLiveRanges;
	for (int32 RangeIndex = 0; RangeIndex < NumLiveRanges; ++RangeIndex)
	{
		LiveRanges[RangeIndex] = Frame.LiveRanges[RangeIndex];
	}
}

void FVA_OverheadViewExtension::SubscribeToPostProcessingPass(
	EPostProcessingPass Pass, const FSceneView& View, FPostProcessingPassDelegateArray& InOutPassCallbacks, bool bIsPassEnabled)
{
	if (Pass == EPostProcessingPass::Tonemap)
	{
		InOutPassCallbacks.Add(FPostProcessingPassDelegate::CreateRaw(this, &FVA_OverheadViewExtension::Draw_RenderThread));
	}
}

FScreenPassTexture FVA_OverheadViewExtension::Draw_RenderThread(FRDGBuilder& GraphBuilder, const FSceneView& View, const FPostProcessMaterialInputs& Inputs)
{
	using namespace VA_SwarmOverheadDraw;
	if (!bHasStyles || (NumBars == 0 && NumLabels == 0 && NumLiveRanges == 0))
	{
		return Inputs.ReturnUntouchedSceneColorForPostProcessing(GraphBuilder);
	}

	RDG_EVENT_SCOPE_STAT(GraphBuilder, VA_OverheadBars, "VA_OverheadBars");
	const FScreenPassTexture SceneColor = FScreenPassTexture::CopyFromSlice(GraphBuilder, Inputs.GetInput(EPostProcessMaterialInput::SceneColor));
	FScreenPassRenderTarget Output = Inputs.OverrideOutput;
	if (Output.IsValid())
	{
		// Tonemap was the last pass, so the draw goes to the final target after a copy
		AddDrawTexturePass(GraphBuilder, FScreenPassViewInfo(View), SceneColor, Output);
		Output.LoadAction = ERenderTargetLoadAction::ELoad;
	}
	else
	{
		Output = FScreenPassRenderTarget(SceneColor, ERenderTargetLoadAction::ELoad);
	}

	FVA_OverheadPassParameters* PassParameters = GraphBuilder.AllocParameters<FVA_OverheadPassParameters>();
	FillParameters(PassParameters->Shader, View, Output.ViewRect, Styles);
	PassParameters->RenderTargets[0] = Output.GetRenderTargetBinding();

	const FGlobalShaderMap* ShaderMap = GetGlobalShaderMap(View.GetFeatureLevel());
	TShaderMapRef<FVA_OverheadBarsVS> BarsVS(ShaderMap);
	TShaderMapRef<FVA_OverheadBarsPS> BarsPS(ShaderMap);
	TShaderMapRef<FVA_OverheadDigitsVS> DigitsVS(ShaderMap);
	TShaderMapRef<FVA_OverheadDigitsPS> DigitsPS(ShaderMap);
	TShaderMapRef<FVA_OverheadLabelsVS> LabelsVS(ShaderMap);

	FVA_SwarmOverheadNumberRing::FRange Ranges[2];
	for (int32 RangeIndex = 0; RangeIndex < NumLiveRanges; ++RangeIndex)
	{
		Ranges[RangeIndex] = LiveRanges[RangeIndex];
	}
	GraphBuilder.AddPass(RDG_EVENT_NAME("VA_Overhead %d bars", NumBars), PassParameters, ERDGPassFlags::Raster,
		[PassParameters, BarsVS, BarsPS, DigitsVS, DigitsPS, LabelsVS, ViewRect = Output.ViewRect, BarBuffer = BarBuffer, NumBars = NumBars,
			LabelBuffer = LabelBuffer, NumLabels = NumLabels, NumberBuffer = NumberBuffer, Ranges, NumRanges = NumLiveRanges](FRHICommandList& RHICmdList)
		{
			RHICmdList.SetViewport(ViewRect.Min.X, ViewRect.Min.Y, 0.f, ViewRect.Max.X, ViewRect.Max.Y, 1.f);

			FGraphicsPipelineStateInitializer PSOInit;
			RHICmdList.ApplyCachedRenderTargets(PSOInit);
			// Color blends over the scene, and the target's alpha stays as it was
			PSOInit.BlendState = TStaticBlendState<CW_RGBA, BO_Add, BF_SourceAlpha, BF_InverseSourceAlpha, BO_Add, BF_Zero, BF_One>::GetRHI();
			PSOInit.RasterizerState = TStaticRasterizerState<FM_Solid, CM_None>::GetRHI();
			PSOInit.DepthStencilState = TStaticDepthStencilState<false, CF_Always>::GetRHI();
			PSOInit.PrimitiveType = PT_TriangleList;

			if (NumBars > 0 && BarBuffer.IsValid())
			{
				PSOInit.BoundShaderState.VertexDeclarationRHI = GVA_OverheadVertexDeclarations.Bars;
				PSOInit.BoundShaderState.VertexShaderRHI = BarsVS.GetVertexShader();
				PSOInit.BoundShaderState.PixelShaderRHI = BarsPS.GetPixelShader();
				SetGraphicsPipelineState(RHICmdList, PSOInit, 0);
				SetShaderParameters(RHICmdList, BarsVS, BarsVS.GetVertexShader(), PassParameters->Shader);
				SetShaderParameters(RHICmdList, BarsPS, BarsPS.GetPixelShader(), PassParameters->Shader);
				RHICmdList.SetStreamSource(0, BarBuffer, 0);
				RHICmdList.DrawPrimitive(0, BarPrimitives, NumBars);
			}

			if (NumRanges > 0 && NumberBuffer.IsValid())
			{
				PSOInit.BoundShaderState.VertexDeclarationRHI = GVA_OverheadVertexDeclarations.Numbers;
				PSOInit.BoundShaderState.VertexShaderRHI = DigitsVS.GetVertexShader();
				PSOInit.BoundShaderState.PixelShaderRHI = DigitsPS.GetPixelShader();
				SetGraphicsPipelineState(RHICmdList, PSOInit, 0);
				SetShaderParameters(RHICmdList, DigitsVS, DigitsVS.GetVertexShader(), PassParameters->Shader);
				SetShaderParameters(RHICmdList, DigitsPS, DigitsPS.GetPixelShader(), PassParameters->Shader);
				for (int32 RangeIndex = 0; RangeIndex < NumRanges; ++RangeIndex)
				{
					RHICmdList.SetStreamSource(0, NumberBuffer, Ranges[RangeIndex].Start * sizeof(FVA_OverheadNumberEntry));
					RHICmdList.DrawPrimitive(0, NumberPrimitives, Ranges[RangeIndex].Count);
				}
			}

			// Labels draw last, so damage numbers do not cover them
			if (NumLabels > 0 && LabelBuffer.IsValid())
			{
				PSOInit.BoundShaderState.VertexDeclarationRHI = GVA_OverheadVertexDeclarations.Labels;
				PSOInit.BoundShaderState.VertexShaderRHI = LabelsVS.GetVertexShader();
				PSOInit.BoundShaderState.PixelShaderRHI = DigitsPS.GetPixelShader();
				SetGraphicsPipelineState(RHICmdList, PSOInit, 0);
				SetShaderParameters(RHICmdList, LabelsVS, LabelsVS.GetVertexShader(), PassParameters->Shader);
				SetShaderParameters(RHICmdList, DigitsPS, DigitsPS.GetPixelShader(), PassParameters->Shader);
				RHICmdList.SetStreamSource(0, LabelBuffer, 0);
				RHICmdList.DrawPrimitive(0, LabelPrimitives, NumLabels);
			}
		});
	return FScreenPassTexture(Output);
}
