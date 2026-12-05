// Copyright (c) 2026 Vanan Andreas.

#pragma once

#include "CoreMinimal.h"
#include "GlobalShader.h"
#include "RenderResource.h"
#include "ShaderParameterStruct.h"

// Shared by the bar and digit shaders. Style arrays hold VA_SwarmOverhead::MaxBarStyles and MaxNumberStyles entries.
BEGIN_SHADER_PARAMETER_STRUCT(FVA_OverheadShaderParameters, )
SHADER_PARAMETER(FMatrix44f, TranslatedWorldToClip)
SHADER_PARAMETER(FVector3f, PreViewTranslation)
SHADER_PARAMETER(float, PixelScale)
SHADER_PARAMETER(FVector2f, InvViewSize)
SHADER_PARAMETER(float, Time)
SHADER_PARAMETER_ARRAY(FVector4f, BarSize, [16])
SHADER_PARAMETER_ARRAY(FVector4f, BarFill, [16])
SHADER_PARAMETER_ARRAY(FVector4f, BarDelayed, [16])
SHADER_PARAMETER_ARRAY(FVector4f, BarBack, [16])
SHADER_PARAMETER_ARRAY(FVector4f, NumberSize, [8])
SHADER_PARAMETER_ARRAY(FVector4f, NumberColor, [8])
END_SHADER_PARAMETER_STRUCT()

#define VA_OVERHEAD_DECLARE_SHADER(Name)                                                           \
	class Name : public FGlobalShader                                                              \
	{                                                                                              \
	public:                                                                                        \
		DECLARE_GLOBAL_SHADER(Name);                                                               \
		using FParameters = FVA_OverheadShaderParameters;                                          \
		SHADER_USE_PARAMETER_STRUCT(Name, FGlobalShader);                                          \
		static bool ShouldCompilePermutation(const FGlobalShaderPermutationParameters& Parameters) \
		{                                                                                          \
			return IsFeatureLevelSupported(Parameters.Platform, ERHIFeatureLevel::ES3_1);          \
		}                                                                                          \
	};

VA_OVERHEAD_DECLARE_SHADER(FVA_OverheadBarsVS)
VA_OVERHEAD_DECLARE_SHADER(FVA_OverheadBarsPS)
VA_OVERHEAD_DECLARE_SHADER(FVA_OverheadDigitsVS)
VA_OVERHEAD_DECLARE_SHADER(FVA_OverheadDigitsPS)
VA_OVERHEAD_DECLARE_SHADER(FVA_OverheadLabelsVS)

#undef VA_OVERHEAD_DECLARE_SHADER

// Per-instance streams: bars read FVA_OverheadBarInstance, digits read FVA_OverheadNumberEntry, labels read FVA_OverheadLabelInstance
class FVA_OverheadVertexDeclarations : public FRenderResource
{
public:
	FVertexDeclarationRHIRef Bars;
	FVertexDeclarationRHIRef Numbers;
	FVertexDeclarationRHIRef Labels;

	virtual void InitRHI(FRHICommandListBase& RHICmdList) override;
	virtual void ReleaseRHI() override;
};

extern TGlobalResource<FVA_OverheadVertexDeclarations> GVA_OverheadVertexDeclarations;
