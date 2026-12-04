// Copyright (c) 2026 Vanan Andreas.

#include "VA_SwarmGameInstance.h"

#include "Engine/Engine.h"
#include "GameMapsSettings.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

DEFINE_LOG_CATEGORY_STATIC(LogVA_SwarmGame, Log, All);

void UVA_SwarmGameInstance::OnStart()
{
	Super::OnStart();

	FString Url;
	if (FParse::Param(FCommandLine::Get(), TEXT("SwarmHost")))
	{
		Url = UGameMapsSettings::GetGameDefaultMap(EDefaultMapRequestType::Server) + TEXT("?listen");
	}
	else if (!FParse::Value(FCommandLine::Get(), TEXT("SwarmJoin="), Url))
	{
		return;
	}

	UE_LOG(LogVA_SwarmGame, Display, TEXT("Launch travel to %s"), *Url);
	GetEngine()->SetClientTravel(GetWorld(), *Url, TRAVEL_Absolute);
}
