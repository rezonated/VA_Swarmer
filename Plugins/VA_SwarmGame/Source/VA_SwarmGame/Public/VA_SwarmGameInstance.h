// Copyright (c) 2026 Vanan Andreas.

#pragma once

#include "CoreMinimal.h"
#include "Engine/GameInstance.h"

#include "VA_SwarmGameInstance.generated.h"

class UNetDriver;

/**
 * The game instance. Shipping game builds ignore a map on the command line (GameInstance.cpp,
 * UE_ALLOW_MAP_OVERRIDE_IN_SHIPPING), so after the default

 * * map loads, -SwarmHost opens the server default map with ?listen (alone in a browser)
 * and -SwarmJoin=<address> joins a host. Network and travel failures keep a readable
 *
 * message, which the HUD shows in the lobby that the
 * engine returns to.
 */
UCLASS()
class VA_SWARMGAME_API UVA_SwarmGameInstance : public UGameInstance
{
	GENERATED_BODY()

public:
	virtual void Init() override;
	virtual void Shutdown() override;

	// The last failure, empty after a successful join
	const FText& GetFailureMessage() const { return FailureMessage; }

	// A join is waiting for the host to answer, which can last until the 20 s connection timeout
	bool IsJoining() const;

	// Opens the arena as a listen server, or alone in a browser
	void HostMatch();

	// Travels to the host at Address
	void JoinMatch(const FString& Address);

protected:
	virtual void OnStart() override;

private:
	void HandleNetworkFailure(UWorld* World, UNetDriver* NetDriver, ENetworkFailure::Type FailureType, const FString& ErrorString);
	void HandleTravelFailure(UWorld* World, ETravelFailure::Type FailureType, const FString& ErrorString);
	void HandlePostLoadMap(UWorld* World);
	void Travel(const FString& Url);

	FText FailureMessage;
};
