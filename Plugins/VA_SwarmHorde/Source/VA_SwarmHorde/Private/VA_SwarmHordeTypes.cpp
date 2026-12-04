// Copyright (c) 2026 Vanan Andreas.

#include "VA_SwarmHordeTypes.h"

void FVA_SwarmNetSampleFragment::AddSample(const FVA_SwarmNetSample& Sample)
{
	if (NumSamples == MaxSamples)
	{
		for (int32 Index = 1; Index < MaxSamples; ++Index)
		{
			Samples[Index - 1] = Samples[Index];
		}
		--NumSamples;
	}
	Samples[NumSamples++] = Sample;
}
