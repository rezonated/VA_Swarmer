// Copyright (c) 2026 Vanan Andreas.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "VA_SwarmPresentationSubsystem.generated.h"

class IVA_SwarmBarSource;

enum class EVA_SwarmDamageNumberFlags : uint8
{
	None = 0,

	// From a heavy attack
	Heavy = 1 << 0,

	// Damage the local player took, not dealt
	Taken = 1 << 1
};
ENUM_CLASS_FLAGS(EVA_SwarmDamageNumberFlags);

// One damage number to show
struct FVA_SwarmDamageNumber
{
	FVector3f Position = FVector3f::ZeroVector;
	float Amount = 0.f;
	EVA_SwarmDamageNumberFlags Flags = EVA_SwarmDamageNumberFlags::None;
};

DECLARE_MULTICAST_DELEGATE_OneParam(FVA_SwarmOnDamageNumbers, TConstArrayView<FVA_SwarmDamageNumber>);

// What the game hands to presentation: the actors with bars and the damage numbers to show. The game writes, the overhead plugin reads, and
// neither depends on the other.
UCLASS()
class VA_SWARMCORE_API UVA_SwarmPresentationSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	// Source must unregister before it is destroyed
	void RegisterBarSource(IVA_SwarmBarSource& Source);
	void UnregisterBarSource(IVA_SwarmBarSource& Source);
	TConstArrayView<IVA_SwarmBarSource*> GetBarSources() const { return BarSources; }

	// Broadcasts Numbers to OnDamageNumbers. Numbers is only valid during the broadcast.
	void RaiseDamageNumbers(TConstArrayView<FVA_SwarmDamageNumber> Numbers);
	FVA_SwarmOnDamageNumbers OnDamageNumbers;

private:
	TArray<IVA_SwarmBarSource*> BarSources;
};
