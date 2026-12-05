// Copyright (c) 2026 Vanan Andreas.

#include "VA_SwarmGameInstance.h"

#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameMapsSettings.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "VA_SwarmGameLog.h"

void UVA_SwarmGameInstance::Init()
{
	Super::Init();
	GetEngine()->OnNetworkFailure().AddUObject(this, &UVA_SwarmGameInstance::HandleNetworkFailure);
	GetEngine()->OnTravelFailure().AddUObject(this, &UVA_SwarmGameInstance::HandleTravelFailure);
	FCoreUObjectDelegates::PostLoadMapWithWorld.AddUObject(this, &UVA_SwarmGameInstance::HandlePostLoadMap);
}

void UVA_SwarmGameInstance::Shutdown()
{
	GetEngine()->OnNetworkFailure().RemoveAll(this);
	GetEngine()->OnTravelFailure().RemoveAll(this);
	FCoreUObjectDelegates::PostLoadMapWithWorld.RemoveAll(this);
	Super::Shutdown();
}

void UVA_SwarmGameInstance::OnStart()
{
	Super::OnStart();

	FString Address;
	if (FParse::Param(FCommandLine::Get(), TEXT("SwarmHost")))
	{
		HostMatch();
	}
	else if (FParse::Value(FCommandLine::Get(), TEXT("SwarmJoin="), Address))
	{
		JoinMatch(Address);
	}
}

void UVA_SwarmGameInstance::HostMatch()
{
	// A browser cannot listen for connections, so there the match runs alone, with the simulation in the browser
	Travel(UGameMapsSettings::GetGameDefaultMap(EDefaultMapRequestType::Server) + (PLATFORM_WASM ? TEXT("") : TEXT("?listen")));
}

void UVA_SwarmGameInstance::JoinMatch(const FString& Address)
{
	Travel(Address);
}

void UVA_SwarmGameInstance::Travel(const FString& Url)
{
	// A new attempt replaces the last failure
	FailureMessage = FText::GetEmpty();
	UE_LOG(LogVA_SwarmGame, Display, TEXT("Launch travel to %s"), *Url);
	GetEngine()->SetClientTravel(GetWorld(), *Url, TRAVEL_Absolute);
}

bool UVA_SwarmGameInstance::IsJoining() const
{
	const FWorldContext* Context = GetWorldContext();
	return Context && Context->PendingNetGame != nullptr;
}

void UVA_SwarmGameInstance::HandleNetworkFailure(UWorld* World, UNetDriver* NetDriver, ENetworkFailure::Type FailureType, const FString& ErrorString)
{
	const FText VersionMismatch = NSLOCTEXT("VA_Swarm", "VersionMismatch", "The host runs another version of the game.");
	switch (FailureType)
	{
		case ENetworkFailure::OutdatedClient:
		case ENetworkFailure::OutdatedServer:
			FailureMessage = VersionMismatch;
			break;
		case ENetworkFailure::ConnectionLost:
			FailureMessage = NSLOCTEXT("VA_Swarm", "HostLeft", "The connection to the host was lost. The host may have quit.");
			break;
		default:
			// The engine follows a version mismatch with a pending connection failure for the same join, so the version message stays
			if (!FailureMessage.EqualTo(VersionMismatch))
			{
				FailureMessage = ErrorString.Contains(TEXT("Server full")) ? NSLOCTEXT("VA_Swarm", "ServerFull", "The match is full.")
																		   : NSLOCTEXT("VA_Swarm", "ConnectFailed", "Could not connect to the host.");
			}
			break;
	}
	UE_LOG(LogVA_SwarmGame, Warning, TEXT("Network failure %s: %s"), ENetworkFailure::ToString(FailureType), *ErrorString);
}

void UVA_SwarmGameInstance::HandleTravelFailure(UWorld* World, ETravelFailure::Type FailureType, const FString& ErrorString)
{
	FailureMessage = NSLOCTEXT("VA_Swarm", "TravelFailed", "Could not load the match.");
	UE_LOG(LogVA_SwarmGame, Warning, TEXT("Travel failure %s: %s"), ETravelFailure::ToString(FailureType), *ErrorString);
}

void UVA_SwarmGameInstance::HandlePostLoadMap(UWorld* World)
{
	// A client that reached a match has no failure to show
	if (World && World->GetNetMode() == NM_Client)
	{
		FailureMessage = FText::GetEmpty();
	}
}
