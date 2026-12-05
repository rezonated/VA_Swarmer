// Copyright (c) 2026 Vanan Andreas.

#include "VA_SwarmOverheadShaders.h"

#include "PipelineStateCache.h"
#include "VA_SwarmOverheadTypes.h"

IMPLEMENT_GLOBAL_SHADER(FVA_OverheadBarsVS, "/Plugin/VA_SwarmOverhead/Private/VA_OverheadBars.usf", "MainVS", SF_Vertex);
IMPLEMENT_GLOBAL_SHADER(FVA_OverheadBarsPS, "/Plugin/VA_SwarmOverhead/Private/VA_OverheadBars.usf", "MainPS", SF_Pixel);
IMPLEMENT_GLOBAL_SHADER(FVA_OverheadDigitsVS, "/Plugin/VA_SwarmOverhead/Private/VA_OverheadDigits.usf", "MainVS", SF_Vertex);
IMPLEMENT_GLOBAL_SHADER(FVA_OverheadDigitsPS, "/Plugin/VA_SwarmOverhead/Private/VA_OverheadDigits.usf", "MainPS", SF_Pixel);
IMPLEMENT_GLOBAL_SHADER(FVA_OverheadLabelsVS, "/Plugin/VA_SwarmOverhead/Private/VA_OverheadDigits.usf", "LabelVS", SF_Vertex);

TGlobalResource<FVA_OverheadVertexDeclarations> GVA_OverheadVertexDeclarations;

void FVA_OverheadVertexDeclarations::InitRHI(FRHICommandListBase& RHICmdList)
{
	{
		constexpr uint16 Stride = sizeof(FVA_OverheadBarInstance);
		FVertexDeclarationElementList Elements;
		Elements.Add(FVertexElement(0, STRUCT_OFFSET(FVA_OverheadBarInstance, Anchor), VET_Float3, 0, Stride, true));
		// Health, delayed health, style and flags as one normalized byte vector
		Elements.Add(FVertexElement(0, STRUCT_OFFSET(FVA_OverheadBarInstance, Health), VET_UByte4N, 1, Stride, true));
		Bars = PipelineStateCache::GetOrCreateVertexDeclaration(Elements);
	}
	{
		constexpr uint16 Stride = sizeof(FVA_OverheadNumberEntry);
		FVertexDeclarationElementList Elements;
		Elements.Add(FVertexElement(0, STRUCT_OFFSET(FVA_OverheadNumberEntry, Position), VET_Float3, 0, Stride, true));
		Elements.Add(FVertexElement(0, STRUCT_OFFSET(FVA_OverheadNumberEntry, SpawnTime), VET_Float1, 1, Stride, true));
		Elements.Add(FVertexElement(0, STRUCT_OFFSET(FVA_OverheadNumberEntry, ValueAndStyle), VET_Float1, 2, Stride, true));
		Numbers = PipelineStateCache::GetOrCreateVertexDeclaration(Elements);
	}
	{
		constexpr uint16 Stride = sizeof(FVA_OverheadLabelInstance);
		FVertexDeclarationElementList Elements;
		Elements.Add(FVertexElement(0, STRUCT_OFFSET(FVA_OverheadLabelInstance, Anchor), VET_Float3, 0, Stride, true));
		// Current and Max
		Elements.Add(FVertexElement(0, STRUCT_OFFSET(FVA_OverheadLabelInstance, Current), VET_Float2, 1, Stride, true));
		Elements.Add(FVertexElement(0, STRUCT_OFFSET(FVA_OverheadLabelInstance, BarStyle), VET_Float1, 2, Stride, true));
		Labels = PipelineStateCache::GetOrCreateVertexDeclaration(Elements);
	}
}

void FVA_OverheadVertexDeclarations::ReleaseRHI()
{
	Bars.SafeRelease();
	Numbers.SafeRelease();
	Labels.SafeRelease();
}
