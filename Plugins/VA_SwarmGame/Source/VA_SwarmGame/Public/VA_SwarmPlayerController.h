// Copyright (c) 2026 Vanan Andreas.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "VA_SwarmPresentationSubsystem.h"
#include "VA_SwarmPlayerController.generated.h"

struct FInputActionValue;

// Enhanced Input, aim toward the cursor's ground point or the right stick, spectating while dead, damage numbers from the host, quitting,
// and the tab hide signal of browser clients. Combo inputs are bound by the pawn's combo component.
UCLASS()
class VA_SWARMGAME_API AVA_SwarmPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	AVA_SwarmPlayerController();

	// Host. Sends the first DamageNumbersPerRpc of Numbers in one unreliable RPC, 7 bytes each.
	void SendDamageNumbers(TConstArrayView<FVA_SwarmDamageNumber> Numbers);

	// True while a host quit waits for the second press
	bool IsQuitPending() const;

	// Host, at game over: starts a new match. Bound to R and the game-over widget's restart button.
	void RestartMatch();

	// The local tab was hidden or shown. Sends the change to the host.
	void ReportTabHidden(bool bIsHidden);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void SetupInputComponent() override;
	virtual void PlayerTick(float DeltaTime) override;

	UFUNCTION(Client, Unreliable)
	void ClientReceiveDamageNumbers(const TArray<uint8>& Packed);

	UFUNCTION(Server, Reliable)
	void ServerSetTabHidden(bool bIsHidden);

private:
	void Move(const FInputActionValue& Value);
	void Aim(const FInputActionValue& Value);
	void Dash();
	void Zoom(const FInputActionValue& Value);
	void Quit();
	void UpdateAim();
	void UpdateSpectating();

	FVector2D StickAim = FVector2D::ZeroVector;
	double StickAimTime = -100.0;
	double QuitPendingUntil = 0.0;
	bool bTabHidden = false;
	TArray<uint8> PackBuffer;
	TArray<FVA_SwarmDamageNumber> ReceivedNumbers;
};
