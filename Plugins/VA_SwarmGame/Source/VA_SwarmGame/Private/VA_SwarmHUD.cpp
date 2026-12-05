// Copyright (c) 2026 Vanan Andreas.

#include "VA_SwarmHUD.h"

#include "Blueprint/UserWidget.h"
#include "Components/Button.h"
#include "Components/EditableTextBox.h"
#include "Components/TextBlock.h"
#include "Engine/World.h"
#include "GAS/VA_SwarmAttributeSets.h"
#include "VA_SwarmGameInstance.h"
#include "VA_SwarmGameLog.h"
#include "VA_SwarmGameMode.h"
#include "VA_SwarmGameSettings.h"
#include "VA_SwarmGameState.h"
#include "VA_SwarmHordeSubsystem.h"
#include "VA_SwarmPlayerController.h"
#include "VA_SwarmPlayerState.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(VA_SwarmHUD)

#define LOCTEXT_NAMESPACE "VA_SwarmHUD"

namespace VA_SwarmHUDPrivate
{
	UUserWidget* AddWidget(APlayerController& LocalController, const TSoftClassPtr<UUserWidget>& Class, int32 ZOrder)
	{
		UClass* Loaded = Class.LoadSynchronous();
		UUserWidget* Widget = Loaded ? CreateWidget<UUserWidget>(&LocalController, Loaded) : nullptr;
		if (!Widget)
		{
			UE_LOG(LogVA_SwarmGame, Warning, TEXT("No widget class at '%s'"), *Class.ToString());
			return nullptr;
		}
		Widget->AddToViewport(ZOrder);
		return Widget;
	}

	template <typename T> T* FindWidget(const UUserWidget* Widget, FName Name)
	{
		T* Found = Widget ? Cast<T>(Widget->GetWidgetFromName(Name)) : nullptr;
		UE_CLOG(Widget && !Found, LogVA_SwarmGame, Warning, TEXT("%s has no %s named %s"), *Widget->GetClass()->GetName(), *T::StaticClass()->GetName(),
			*Name.ToString());
		return Found;
	}

	void Show(UWidget* Widget, bool bShow, ESlateVisibility Shown = ESlateVisibility::HitTestInvisible)
	{
		const ESlateVisibility Visibility = bShow ? Shown : ESlateVisibility::Collapsed;
		if (Widget && Widget->GetVisibility() != Visibility)
		{
			Widget->SetVisibility(Visibility);
		}
	}

	void SetPair(UTextBlock* Text, const FText& Format, int32& ShownA, int32 A, int32& ShownB, int32 B)
	{
		if (Text && (A != ShownA || B != ShownB))
		{
			ShownA = A;
			ShownB = B;
			Text->SetText(FText::Format(Format, A, B));
		}
	}
} // namespace VA_SwarmHUDPrivate

void AVA_SwarmHUD::BeginPlay()
{
	using namespace VA_SwarmHUDPrivate;
	Super::BeginPlay();
	APlayerController* LocalController = GetOwningPlayerController();
	if (!LocalController)
	{
		return;
	}

	MessageWidget = AddWidget(*LocalController, UVA_SwarmGameSettings::Get().MessageWidget, 10);
	MessageText = FindWidget<UTextBlock>(MessageWidget, VA_SwarmWidgetNames::MessageText);
	Show(MessageWidget, false);

	if (GetWorld()->GetAuthGameMode<AVA_SwarmLobbyGameMode>())
	{
		AddLobbyWidgets(*LocalController);
	}
	else
	{
		AddArenaWidgets(*LocalController);
	}
}

void AVA_SwarmHUD::AddLobbyWidgets(APlayerController& LocalController)
{
	using namespace VA_SwarmHUDPrivate;
	const UUserWidget* Lobby = AddWidget(LocalController, UVA_SwarmGameSettings::Get().LobbyWidget, 0);
	AddressBox = FindWidget<UEditableTextBox>(Lobby, VA_SwarmWidgetNames::AddressBox);
	if (UButton* Join = FindWidget<UButton>(Lobby, VA_SwarmWidgetNames::JoinButton))
	{
		Join->OnClicked.AddDynamic(this, &AVA_SwarmHUD::HandleJoinClicked);
	}
	if (UButton* Host = FindWidget<UButton>(Lobby, VA_SwarmWidgetNames::HostButton))
	{
		Host->OnClicked.AddDynamic(this, &AVA_SwarmHUD::HandleHostClicked);
#if PLATFORM_WASM
		// A browser cannot listen for connections, so the button starts a match alone
		if (UTextBlock* Label = Cast<UTextBlock>(Host->GetChildAt(0)))
		{
			Label->SetText(LOCTEXT("PlaySolo", "Play solo"));
		}
#endif
	}

	FInputModeGameAndUI InputMode;
	if (AddressBox)
	{
		InputMode.SetWidgetToFocus(AddressBox->TakeWidget());
	}
	LocalController.SetInputMode(InputMode);
}

void AVA_SwarmHUD::AddArenaWidgets(APlayerController& LocalController)
{
	using namespace VA_SwarmHUDPrivate;
	const UVA_SwarmGameSettings& Settings = UVA_SwarmGameSettings::Get();
	HudWidget = AddWidget(LocalController, Settings.HudWidget, 0);
	HealthText = FindWidget<UTextBlock>(HudWidget, VA_SwarmWidgetNames::HealthText);
	StatusText = FindWidget<UTextBlock>(HudWidget, VA_SwarmWidgetNames::StatusText);
	CountText = FindWidget<UTextBlock>(HudWidget, VA_SwarmWidgetNames::CountText);
	Show(HudWidget, true);
	Show(StatusText, false);

	GameOverWidget = AddWidget(LocalController, Settings.GameOverWidget, 5);
	const bool bHost = LocalController.HasAuthority();
	if (UButton* Restart = FindWidget<UButton>(GameOverWidget, VA_SwarmWidgetNames::RestartButton))
	{
		Restart->OnClicked.AddDynamic(this, &AVA_SwarmHUD::HandleRestartClicked);
		Show(Restart, bHost, ESlateVisibility::Visible);
	}
	Show(FindWidget<UWidget>(GameOverWidget, VA_SwarmWidgetNames::WaitText), !bHost);
	Show(GameOverWidget, false);
}

void AVA_SwarmHUD::DrawHUD()
{
	using namespace VA_SwarmHUDPrivate;
	Super::DrawHUD();
	const AVA_SwarmPlayerController* Controller = Cast<AVA_SwarmPlayerController>(GetOwningPlayerController());
	const UVA_SwarmGameInstance* Instance = GetGameInstance<UVA_SwarmGameInstance>();

	// The quit confirmation replaces the other messages while it waits for the second press. A join in progress replaces the last failure.
	static const FText QuitText = LOCTEXT("QuitConfirm", "Other players are connected. Press Escape again to quit.");
	static const FText ConnectingText = LOCTEXT("Connecting", "Connecting to the host...");
	const FText& Message = Controller && Controller->IsQuitPending() ? QuitText
						 : !Instance                                 ? FText::GetEmpty()
						 : Instance->IsJoining()                     ? ConnectingText
																	 : Instance->GetFailureMessage();
	if (MessageText && !Message.IdenticalTo(ShownMessage))
	{
		ShownMessage = Message;
		MessageText->SetText(Message);
		Show(MessageWidget, !Message.IsEmpty());
	}

	const AVA_SwarmPlayerState* State = Controller ? Controller->GetPlayerState<AVA_SwarmPlayerState>() : nullptr;
	const AVA_SwarmGameState* SwarmState = GetWorld()->GetGameState<AVA_SwarmGameState>();
	if (!HudWidget || !State || !SwarmState)
	{
		return;
	}

	static const FText HealthFormat = LOCTEXT("Health", "Health {0} / {1}");
	const UVA_SwarmHealthSet* Health = State->GetHealthSet();
	SetPair(HealthText, HealthFormat, ShownHealth, FMath::CeilToInt32(Health->GetHealth()), ShownMaxHealth, FMath::RoundToInt32(Health->GetMaxHealth()));

	const bool bGameOver = SwarmState->GetPhase() == EVA_SwarmMatchPhase::GameOver;
	Show(GameOverWidget, bGameOver, ESlateVisibility::SelfHitTestInvisible);

	// The respawn countdown, and the teammate the camera follows meanwhile
	const bool bWaiting = !bGameOver && State->IsDead();
	const int32 Respawn = bWaiting ? FMath::CeilToInt32(FMath::Max(0.0, State->GetRespawnTime() - SwarmState->GetServerWorldTimeSeconds())) : -1;
	const AActor* ViewTarget = Controller->GetViewTarget();
	if (StatusText && (Respawn != ShownRespawn || ViewTarget != ShownViewTarget.Get()))
	{
		ShownRespawn = Respawn;
		ShownViewTarget = ViewTarget;
		Show(StatusText, bWaiting);
		const APawn* Watched = Cast<APawn>(ViewTarget);
		const APlayerState* WatchedState = Watched ? Watched->GetPlayerState() : nullptr;
		if (!bWaiting)
		{
			StatusText->SetText(FText::GetEmpty());
		}
		else if (WatchedState && WatchedState != State)
		{
			StatusText->SetText(
				FText::Format(LOCTEXT("RespawnWatching", "Respawn in {0} s. Watching {1}."), Respawn, FText::FromString(WatchedState->GetPlayerName())));
		}
		else
		{
			StatusText->SetText(FText::Format(LOCTEXT("Respawn", "Respawn in {0} s"), Respawn));
		}
	}

	if (const UVA_SwarmHordeSubsystem* Horde = GetWorld()->GetSubsystem<UVA_SwarmHordeSubsystem>())
	{
		static const FText CountFormat = LOCTEXT("Counts", "Fodder {0}, players alive {1}");
		SetPair(CountText, CountFormat, ShownFodder, Horde->GetNumFodder(), ShownLiving, SwarmState->GetLivingPlayers());
	}
}

void AVA_SwarmHUD::HandleJoinClicked()
{
	UVA_SwarmGameInstance* Instance = GetGameInstance<UVA_SwarmGameInstance>();
	const FString Address = AddressBox ? AddressBox->GetText().ToString().TrimStartAndEnd() : FString();
	if (Instance && !Address.IsEmpty())
	{
		Instance->JoinMatch(Address);
	}
}

void AVA_SwarmHUD::HandleHostClicked()
{
	if (UVA_SwarmGameInstance* Instance = GetGameInstance<UVA_SwarmGameInstance>())
	{
		Instance->HostMatch();
	}
}

void AVA_SwarmHUD::HandleRestartClicked()
{
	if (AVA_SwarmPlayerController* Controller = Cast<AVA_SwarmPlayerController>(GetOwningPlayerController()))
	{
		Controller->RestartMatch();
	}
}

#undef LOCTEXT_NAMESPACE
