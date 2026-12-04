// Copyright (c) 2026 Vanan Andreas.

#pragma once

#include "CoreMinimal.h"

class AController;

// Kill heals and health clamping, kept apart from GAS so tests can run them
namespace VA_SwarmHealMath
{
	// Health after a heal: clamped to MaxHealth, and none for a dead target
	inline float ApplyHeal(float Health, float MaxHealth, float Heal, bool bDead)
	{
		return bDead || Heal <= 0.f ? Health : FMath::Min(Health + Heal, MaxHealth);
	}

	inline float ApplyDamage(float Health, float MaxHealth, float Damage)
	{
		return FMath::Clamp(Health - FMath::Max(Damage, 0.f), 0.f, MaxHealth);
	}
} // namespace VA_SwarmHealMath

// Heal amounts summed per killer over one frame, so each killer gets one heal effect
struct FVA_SwarmHealLedger
{
	struct FEntry
	{
		TWeakObjectPtr<AController> Killer;
		float Percent = 0.f;
	};

	void Add(AController* Killer, float Percent)
	{
		if (!Killer || Percent <= 0.f)
		{
			return;
		}
		for (FEntry& Entry : Entries)
		{
			if (Entry.Killer.Get() == Killer)
			{
				Entry.Percent += Percent;
				return;
			}
		}
		Entries.Add({Killer, Percent});
	}

	TArray<FEntry> Entries;
};
