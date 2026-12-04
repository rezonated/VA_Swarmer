// Copyright (c) 2026 Vanan Andreas.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "VA_SwarmHUD.generated.h"

class UEditableTextBox;
class UTextBlock;
class UUserWidget;

// Names the HUD looks up in the widget blueprints that UVA_SwarmGameSettings points to
namespace VA_SwarmWidgetNames
{
	// WBP_Lobby
	inline const FName AddressBox(TEXT("AddressBox"));
	inline const FName JoinButton(TEXT("JoinButton"));
	inline const FName HostButton(TEXT("HostButton"));

	// WBP_Hud
	inline const FName HealthText(TEXT("HealthText"));
	inline const FName StatusText(TEXT("StatusText"));
	inline const FName CountText(TEXT("CountText"));

	// WBP_GameOver. The host sees the restart button, clients see the wait text.
	inline const FName RestartButton(TEXT("RestartButton"));
	inline const FName WaitText(TEXT("WaitText"));

	// WBP_Message
	inline const FName MessageText(TEXT("MessageText"));
} // namespace VA_SwarmWidgetNames

// Shows the match widgets. The lobby gets WBP_Lobby, the arena WBP_Hud and WBP_GameOver. WBP_Message shows the last network failure
// and the host's quit confirmation in both.
UCLASS()
class VA_SWARMGAME_API AVA_SwarmHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;

protected:
	virtual void BeginPlay() override;

private:
	void AddLobbyWidgets(APlayerController& LocalController);
	void AddArenaWidgets(APlayerController& LocalController);

	UFUNCTION()
	void HandleJoinClicked();

	UFUNCTION()
	void HandleHostClicked();

	UFUNCTION()
	void HandleRestartClicked();

	UPROPERTY()
	TObjectPtr<UUserWidget> HudWidget;

	UPROPERTY()
	TObjectPtr<UUserWidget> GameOverWidget;

	UPROPERTY()
	TObjectPtr<UUserWidget> MessageWidget;

	UPROPERTY()
	TObjectPtr<UTextBlock> HealthText;

	UPROPERTY()
	TObjectPtr<UTextBlock> StatusText;

	UPROPERTY()
	TObjectPtr<UTextBlock> CountText;

	UPROPERTY()
	TObjectPtr<UTextBlock> MessageText;

	UPROPERTY()
	TObjectPtr<UEditableTextBox> AddressBox;

	// What is on screen, so text is rebuilt only when a value changes
	TWeakObjectPtr<const AActor> ShownViewTarget;
	FText ShownMessage;
	int32 ShownHealth = -1;
	int32 ShownMaxHealth = -1;
	int32 ShownRespawn = -1;
	int32 ShownFodder = -1;
	int32 ShownLiving = -1;
};
