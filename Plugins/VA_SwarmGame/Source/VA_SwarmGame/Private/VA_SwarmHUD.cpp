// Copyright (c) 2026 Vanan Andreas.

#include "VA_SwarmHUD.h"

#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/World.h"
#include "GAS/VA_SwarmAttributeSets.h"
#include "VA_SwarmGameInstance.h"
#include "VA_SwarmGameState.h"
#include "VA_SwarmHordeSubsystem.h"
#include "VA_SwarmPlayerController.h"
#include "VA_SwarmPlayerState.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(VA_SwarmHUD)

void AVA_SwarmHUD::DrawHUD()
{
	Super::DrawHUD();
	UFont* Font = GEngine->GetLargeFont();
	float Y = 40.f;
	auto Line = [this, Font, &Y](const FString& Text, const FLinearColor& Color)
	{
		DrawText(Text, Color, 40.f, Y, Font);
		Y += 32.f;
	};

	if (const UVA_SwarmGameInstance* Instance = GetGameInstance<UVA_SwarmGameInstance>(); Instance && !Instance->GetFailureMessage().IsEmpty())
	{
		Line(Instance->GetFailureMessage().ToString(), FLinearColor(1.f, 0.3f, 0.3f));
	}

	const AVA_SwarmPlayerController* Controller = Cast<AVA_SwarmPlayerController>(GetOwningPlayerController());
	const AVA_SwarmPlayerState* State = Controller ? Controller->GetPlayerState<AVA_SwarmPlayerState>() : nullptr;
	const AVA_SwarmGameState* SwarmState = GetWorld()->GetGameState<AVA_SwarmGameState>();
	if (State && SwarmState)
	{
		const UVA_SwarmHealthSet* Health = State->GetHealthSet();
		Line(FString::Printf(TEXT("Health %.0f / %.0f"), Health->GetHealth(), Health->GetMaxHealth()), FLinearColor::White);
		if (SwarmState->GetPhase() == EVA_SwarmMatchPhase::GameOver)
		{
			Line(TEXT("Game over"), FLinearColor(1.f, 0.8f, 0.2f));
			if (Controller->HasAuthority())
			{
				Line(TEXT("Press R to restart"), FLinearColor(1.f, 0.8f, 0.2f));
			}
		}
		else if (State->IsDead())
		{
			const double Wait = FMath::Max(0.0, State->GetRespawnTime() - SwarmState->GetServerWorldTimeSeconds());
			Line(FString::Printf(TEXT("Respawn in %.0f s"), Wait), FLinearColor(0.8f, 0.8f, 1.f));
		}
		if (const UVA_SwarmHordeSubsystem* Horde = GetWorld()->GetSubsystem<UVA_SwarmHordeSubsystem>())
		{
			Line(FString::Printf(TEXT("Fodder %d, players alive %d"), Horde->GetNumFodder(), SwarmState->GetLivingPlayers()), FLinearColor::Gray);
		}
	}
	if (Controller && Controller->IsQuitPending())
	{
		Line(TEXT("Other players are connected. Press Escape again to quit."), FLinearColor(1.f, 0.8f, 0.2f));
	}
}
