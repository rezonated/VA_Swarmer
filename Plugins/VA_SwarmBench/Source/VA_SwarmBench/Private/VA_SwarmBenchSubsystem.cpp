// Copyright (c) 2026 Vanan Andreas.

#include "VA_SwarmBenchSubsystem.h"

#include "DynamicRHI.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/NetConnection.h"
#include "Engine/World.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/DateTime.h"
#include "Misc/EngineVersion.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "RHI.h"
#include "RHIStrings.h"
#include "RenderCore.h"
#include "UnrealClient.h"

DEFINE_LOG_CATEGORY_STATIC(LogVA_SwarmBench, Log, All);

void UVA_SwarmBenchSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	if (!FParse::Value(FCommandLine::Get(), TEXT("SwarmScene="), SceneName))
	{
		return;
	}
	if (SceneName != TEXT("Fight5m"))
	{
		UE_LOG(LogVA_SwarmBench, Warning, TEXT("Unknown scene %s, recording it with the Fight5m timeline"), *SceneName);
	}
	FParse::Value(FCommandLine::Get(), TEXT("SwarmSceneSeconds="), CaptureSeconds);

	// At 120 FPS for the whole scene, so no frame of the recording allocates
	Rows.Reserve(FMath::CeilToInt32(CaptureSeconds * 120.0) + 1024);
	TickHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &UVA_SwarmBenchSubsystem::Tick));
	PostLoginHandle = FGameModeEvents::GameModePostLoginEvent.AddUObject(this, &UVA_SwarmBenchSubsystem::OnPostLogin);
	LogoutHandle = FGameModeEvents::GameModeLogoutEvent.AddUObject(this, &UVA_SwarmBenchSubsystem::OnLogout);
}

void UVA_SwarmBenchSubsystem::Deinitialize()
{
	FTSTicker::GetCoreTicker().RemoveTicker(TickHandle);
	FGameModeEvents::GameModePostLoginEvent.Remove(PostLoginHandle);
	FGameModeEvents::GameModeLogoutEvent.Remove(LogoutHandle);
	Super::Deinitialize();
}

void UVA_SwarmBenchSubsystem::OnPostLogin(AGameModeBase* GameMode, APlayerController* NewPlayer)
{
	if (!NewPlayer || NewPlayer->IsLocalController())
	{
		return;
	}
	UVA_SwarmFrameStatsComponent* Stats = NewObject<UVA_SwarmFrameStatsComponent>(NewPlayer);
	Stats->RegisterComponent();
	for (TWeakObjectPtr<const APlayerController>& Slot : ClientSlots)
	{
		if (!Slot.IsValid())
		{
			Slot = NewPlayer;
			break;
		}
	}
}

void UVA_SwarmBenchSubsystem::OnLogout(AGameModeBase* GameMode, AController* Exiting)
{
	for (TWeakObjectPtr<const APlayerController>& Slot : ClientSlots)
	{
		if (Slot.Get() == Exiting)
		{
			Slot.Reset();
		}
	}
}

void UVA_SwarmBenchSubsystem::ReceiveClientReport(const APlayerController* Controller, const FVA_SwarmFrameReport& Report)
{
	for (int32 Index = 0; Index < MaxClients; ++Index)
	{
		if (ClientSlots[Index].Get() == Controller)
		{
			PendingReports[Index] = Report;
			bReportPending[Index] = true;
		}
	}
}

bool UVA_SwarmBenchSubsystem::Tick(float DeltaTime)
{
	const UWorld* World = GetGameInstance()->GetWorld();
	if (bFinished || !World || !World->HasBegunPlay() || World->GetNetMode() == NM_Client)
	{
		return true;
	}

	const double Now = FPlatformTime::Seconds();
	if (SceneStart == 0.0)
	{
		SceneStart = Now;
		UE_LOG(LogVA_SwarmBench, Display, TEXT("Scene %s: recording starts in %.0f s and lasts %.0f s"), *SceneName, WarmupSeconds, CaptureSeconds);
	}
	if (!bCapturing && Now - SceneStart >= WarmupSeconds)
	{
		bCapturing = true;
		CaptureStart = Now;
	}
	if (bCapturing)
	{
		RecordFrame(Now);
		if (Now - CaptureStart >= CaptureSeconds)
		{
			FinishScene();
		}
	}
	return true;
}

void UVA_SwarmBenchSubsystem::RecordFrame(double Now)
{
	FRow& Row = Rows.AddDefaulted_GetRef();
	Row.Seconds = static_cast<float>(Now - CaptureStart);
	Row.FrameMs = static_cast<float>(FApp::GetDeltaTime() * 1000.0);
	Row.GameMs = static_cast<float>(FPlatformTime::ToMilliseconds(GGameThreadTime));
	Row.RenderMs = static_cast<float>(FPlatformTime::ToMilliseconds(GRenderThreadTime));
	Row.RhiMs = static_cast<float>(FPlatformTime::ToMilliseconds(GRHIThreadTime));
	Row.GpuMs = static_cast<float>(FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles(0)));

	const UWorld* World = GetGameInstance()->GetWorld();
	const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
	Row.Players = GameState ? static_cast<uint8>(GameState->PlayerArray.Num()) : 0;

	for (int32 Index = 0; Index < MaxClients; ++Index)
	{
		const APlayerController* Controller = ClientSlots[Index].Get();
		const UNetConnection* Connection = Controller ? Controller->GetNetConnection() : nullptr;
		Row.OutBytesPerSecond[Index] = Connection ? Connection->OutBytesPerSecond : 0;
		if (bReportPending[Index])
		{
			Row.ClientP95Ms[Index] = PendingReports[Index].P95Ms;
			Row.ClientFrames[Index] = PendingReports[Index].Frames;
			Row.ClientSlowFrames[Index] = PendingReports[Index].SlowFrames;
			bReportPending[Index] = false;
		}
	}
}

FString UVA_SwarmBenchSubsystem::BuildMetadata() const
{
	FIntPoint Resolution = FIntPoint::ZeroValue;
	if (GEngine && GEngine->GameViewport && GEngine->GameViewport->Viewport)
	{
		Resolution = GEngine->GameViewport->Viewport->GetSizeXY();
	}
	FString FeatureLevel;
	GetFeatureLevelName(GMaxRHIFeatureLevel, FeatureLevel);
	const IConsoleVariable* FodderCap = IConsoleManager::Get().FindConsoleVariable(TEXT("VA.Swarm.MaxFodder"));

	TStringBuilder<1024> Text;
	Text << TEXT("# VA_Swarmer bench capture\n");
	Text << TEXT("# Scene=") << SceneName << TEXT("\n");
	Text << TEXT("# RHI=") << (GDynamicRHI ? GDynamicRHI->GetName() : TEXT("None")) << TEXT("\n");
	Text << TEXT("# FeatureLevel=") << FeatureLevel << TEXT("\n");
	Text << TEXT("# ShaderPlatform=") << LexToString(GMaxRHIShaderPlatform) << TEXT("\n");
	Text << TEXT("# RenderResolution=") << Resolution.X << TEXT("x") << Resolution.Y << TEXT("\n");
	Text << TEXT("# BuildConfiguration=") << LexToString(FApp::GetBuildConfiguration()) << TEXT("\n");
	Text << TEXT("# EngineChangelist=") << FEngineVersion::Current().GetChangelist() << TEXT("\n");
	Text << TEXT("# FodderCap=") << (FodderCap ? FodderCap->GetInt() : 0) << TEXT("\n");
	Text << TEXT("# CaptureSeconds=") << CaptureSeconds << TEXT("\n");
	return FString(Text.ToView());
}

void UVA_SwarmBenchSubsystem::FinishScene()
{
	bFinished = true;
	bCapturing = false;

	FString Text = BuildMetadata();
	Text.Reserve(Text.Len() + Rows.Num() * 160);
	Text += TEXT("Seconds,FrameMs,GameMs,RenderMs,RhiMs,GpuMs,Players");
	for (int32 Index = 1; Index <= MaxClients; ++Index)
	{
		Text += FString::Printf(TEXT(",C%dOutBytesPerSecond,C%dP95Ms,C%dFrames,C%dSlowFrames"), Index, Index, Index, Index);
	}
	Text += TEXT("\n");
	for (const FRow& Row : Rows)
	{
		Text += FString::Printf(TEXT("%.4f,%.3f,%.3f,%.3f,%.3f,%.3f,%d"), Row.Seconds, Row.FrameMs, Row.GameMs, Row.RenderMs, Row.RhiMs, Row.GpuMs,
			static_cast<int32>(Row.Players));
		for (int32 Index = 0; Index < MaxClients; ++Index)
		{
			Text += FString::Printf(TEXT(",%d,%.3f,%d,%d"), Row.OutBytesPerSecond[Index], Row.ClientP95Ms[Index], static_cast<int32>(Row.ClientFrames[Index]),
				static_cast<int32>(Row.ClientSlowFrames[Index]));
		}
		Text += TEXT("\n");
	}

	const FString Path =
		FPaths::ProjectSavedDir() / TEXT("Swarm") / FString::Printf(TEXT("%s_%s.csv"), *SceneName, *FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
	const bool bSaved = FFileHelper::SaveStringToFile(Text, *Path);
	UE_LOG(LogVA_SwarmBench, Display, TEXT("Scene %s: %d frames written to %s (%s)"), *SceneName, Rows.Num(), *Path, bSaved ? TEXT("saved") : TEXT("FAILED"));

	// The file is complete once SaveStringToFile returns, so the game can quit now
	FPlatformMisc::RequestExit(false, TEXT("VA_SwarmBench scene finished"));
}
