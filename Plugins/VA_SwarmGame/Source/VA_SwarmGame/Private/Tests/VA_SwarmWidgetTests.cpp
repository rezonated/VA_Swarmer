// Copyright (c) 2026 Vanan Andreas.

#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetBlueprintGeneratedClass.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/EditableTextBox.h"
#include "Components/TextBlock.h"
#include "VA_SwarmGameSettings.h"
#include "VA_SwarmGameTestFlags.h"
#include "VA_SwarmHUD.h"

#if WITH_DEV_AUTOMATION_TESTS

// AVA_SwarmHUD finds widgets by name, so each widget blueprint in the settings must have them with the right type
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVA_SwarmWidgetNamesTest, "VA_Swarm.Game.Widgets.Names", VA_SwarmGameTests::TestFlags)

bool FVA_SwarmWidgetNamesTest::RunTest(const FString& Parameters)
{
	auto Check = [this](const TSoftClassPtr<UUserWidget>& Class, std::initializer_list<TPair<FName, UClass*>> Widgets)
	{
		const UWidgetBlueprintGeneratedClass* Loaded = Cast<UWidgetBlueprintGeneratedClass>(Class.LoadSynchronous());
		if (!TestNotNull(*FString::Printf(TEXT("widget class '%s'"), *Class.ToString()), Loaded))
		{
			return;
		}
		const UWidgetTree* Tree = Loaded->GetWidgetTreeArchetype();
		for (const TPair<FName, UClass*>& Widget : Widgets)
		{
			const UWidget* Found = Tree ? Tree->FindWidget(Widget.Key) : nullptr;
			TestTrue(*FString::Printf(TEXT("%s has %s %s"), *Loaded->GetName(), *Widget.Value->GetName(), *Widget.Key.ToString()),
				Found && Found->IsA(Widget.Value));
		}
	};

	const UVA_SwarmGameSettings& Settings = UVA_SwarmGameSettings::Get();
	Check(Settings.LobbyWidget, {
									{VA_SwarmWidgetNames::AddressBox, UEditableTextBox::StaticClass()},
									{VA_SwarmWidgetNames::JoinButton,          UButton::StaticClass()},
                                    {VA_SwarmWidgetNames::HostButton,          UButton::StaticClass()}
    });
	Check(Settings.HudWidget, {
								  {VA_SwarmWidgetNames::HealthText, UTextBlock::StaticClass()},
                                  {VA_SwarmWidgetNames::StatusText, UTextBlock::StaticClass()},
								  { VA_SwarmWidgetNames::CountText, UTextBlock::StaticClass()}
    });
	Check(
		Settings.GameOverWidget, {
									 {VA_SwarmWidgetNames::RestartButton,    UButton::StaticClass()},
                                     {     VA_SwarmWidgetNames::WaitText, UTextBlock::StaticClass()}
    });
	Check(Settings.MessageWidget, {
									  {VA_SwarmWidgetNames::MessageText, UTextBlock::StaticClass()}
    });
	return true;
}

#endif
