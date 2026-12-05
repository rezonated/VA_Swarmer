// Copyright (c) 2026 Vanan Andreas.

#include "VA_SwarmGameState.h"

#include "Engine/World.h"
#include "Net/UnrealNetwork.h"
#include "VA_SwarmGameLog.h"
#include "VA_SwarmHordeSubsystem.h"
#include "VA_SwarmPlayerState.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(VA_SwarmGameState)

void AVA_SwarmGameState::RefreshLiving()
{
	int32 Living = 0;
	for (const APlayerState* PlayerState : PlayerArray)
	{
		const AVA_SwarmPlayerState* SwarmState = Cast<AVA_SwarmPlayerState>(PlayerState);
		Living += SwarmState && !SwarmState->IsDead() ? 1 : 0;
	}
	NetState.LivingPlayers = static_cast<uint8>(Living);

	if (NetState.Phase == EVA_SwarmMatchPhase::Playing && Living == 0 && !PlayerArray.IsEmpty())
	{
		NetState.Phase = EVA_SwarmMatchPhase::GameOver;
		UE_LOG(LogVA_SwarmGame, Display, TEXT("Game over"));
		if (UVA_SwarmHordeSubsystem* Horde = GetWorld()->GetSubsystem<UVA_SwarmHordeSubsystem>())
		{
			Horde->SetSpawningEnabled(false);
		}
		OnPhaseChanged.Broadcast();
	}
}

void AVA_SwarmGameState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AVA_SwarmGameState, NetState);
}

void AVA_SwarmGameState::OnRep_NetState(const FVA_SwarmMatchNetState& Previous)
{
	if (NetState.Phase != Previous.Phase)
	{
		OnPhaseChanged.Broadcast();
	}
}
