// Copyright (c) 2026 Vanan Andreas.

#include "VA_SwarmFodderTrait.h"

#include "Engine/World.h"
#include "MassCommonFragments.h"
#include "MassEntityTemplateRegistry.h"
#include "MassNetworkFragments.h"
#include "Replication/VA_SwarmReplicatedAgent.h"
#include "VA_SwarmBarTypes.h"
#include "VA_SwarmHordeTypes.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(VA_SwarmFodderTrait)

void UVA_SwarmFodderTrait::BuildTemplate(FMassEntityTemplateBuildContext& BuildContext, const UWorld& World) const
{
	BuildContext.AddTag<FVA_SwarmFodderTag>();
	BuildContext.AddFragment<FTransformFragment>();
	BuildContext.AddFragment<FVA_SwarmBarFragment>();
	BuildContext.AddFragment<FVA_SwarmClientAnimFragment>();
	if (World.IsNetMode(NM_Client))
	{
		BuildContext.AddFragment<FVA_SwarmNetSampleFragment>();
	}
	else
	{
		BuildContext.AddFragment<FVA_SwarmMoveFragment>();
		BuildContext.AddFragment<FVA_SwarmBrainFragment>();
		BuildContext.AddFragment<FVA_SwarmFacingFragment>();
		BuildContext.AddFragment<FVA_SwarmHealthFragment>();
		BuildContext.AddFragment<FVA_SwarmReplicationFragment>();
		if (World.IsNetMode(NM_Standalone))
		{
			// UMassReplicationTrait adds no network id in standalone, and the horde names every fodder by its id
			BuildContext.AddFragment<FMassNetworkIDFragment>();
		}
	}
}
