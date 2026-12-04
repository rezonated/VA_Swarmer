// Copyright (c) 2026 Vanan Andreas.

#pragma once

#include "CoreMinimal.h"
#include "MassEntityTraitBase.h"
#include "VA_SwarmFodderTrait.generated.h"

// The fodder's fragments: simulation fragments on the host, sample fragments on clients, and the transform, bar and animation fragments on both.
// The fodder config pairs it with UMassReplicationTrait.
UCLASS()
class VA_SWARMHORDE_API UVA_SwarmFodderTrait : public UMassEntityTraitBase
{
	GENERATED_BODY()

protected:
	virtual void BuildTemplate(FMassEntityTemplateBuildContext& BuildContext, const UWorld& World) const override;
};
