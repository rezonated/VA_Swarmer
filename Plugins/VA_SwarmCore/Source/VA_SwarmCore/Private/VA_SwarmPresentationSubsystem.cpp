// Copyright (c) 2026 Vanan Andreas.

#include "VA_SwarmPresentationSubsystem.h"

void UVA_SwarmPresentationSubsystem::RegisterBarSource(IVA_SwarmBarSource& Source)
{
	BarSources.AddUnique(&Source);
}

void UVA_SwarmPresentationSubsystem::UnregisterBarSource(IVA_SwarmBarSource& Source)
{
	BarSources.RemoveSingleSwap(&Source);
}

void UVA_SwarmPresentationSubsystem::RaiseDamageNumbers(TConstArrayView<FVA_SwarmDamageNumber> Numbers)
{
	if (!Numbers.IsEmpty())
	{
		OnDamageNumbers.Broadcast(Numbers);
	}
}
