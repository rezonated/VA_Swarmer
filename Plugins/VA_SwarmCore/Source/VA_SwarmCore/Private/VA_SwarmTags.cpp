// Copyright (c) 2026 Vanan Andreas.

#include "VA_SwarmTags.h"

namespace VA_SwarmTags
{
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Dead, "State.Dead", "A player or elite with no health left.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Invulnerable, "State.Invulnerable", "Damage effects skip this target, for example during a dash.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Protected, "State.Protected", "Damage effects skip this target, a player in spawn protection.");

	// Gameplay cue tags sit under GameplayCue, where the cue manager and the cue payload's tag picker look for them
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Cue_Hit_Spark, "GameplayCue.Hit.Spark", "Spark where a hit landed.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Cue_Elite_Telegraph, "GameplayCue.Elite.Telegraph", "The warning before an elite's slam.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Cue_Elite_Death, "GameplayCue.Elite.Death", "An elite's death.");

	UE_DEFINE_GAMEPLAY_TAG_COMMENT(SetByCaller_Heal, "SetByCaller.Heal", "Health a kill heal effect restores.");
} // namespace VA_SwarmTags
