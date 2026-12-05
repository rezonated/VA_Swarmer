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
#include "ParseExecCommands.h"
#include "RHI.h"
#include "RHIStrings.h"
#include "RenderCore.h"
#include "Spikes/VA_SwarmSpikeS8.h"
#include "UnrealClient.h"
#include "VA_SwarmAutopilotComponent.h"
#include "VA_SwarmHordeSubsystem.h"

DEFINE_LOG_CATEGORY_STATIC(LogVA_SwarmBench, Log, All);

namespace VA_SwarmBench
{
	/** Goal 2: 95% of frames take 16.7 ms or less */
	constexpr float FrameBudgetMs = 16.7f;
	constexpr float MaxSlowShare = 0.05f;
	constexpr double RampFillSeconds = 60.0;
	constexpr double UploadShare = 0.8;

	// Shipping builds have no console. There, -SwarmAutopilot=<seed> starts the autopilot, and a host can run this command with -SwarmExec.
	FAutoConsoleCommandWithWorldAndArgs AutopilotCommand(TEXT("VA.Swarm.Autopilot"),
		TEXT("Turns the autopilot for the local player on (1) or off (0). With no argument it switches it."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda(
			[](const TArray<FString>& Args, UWorld* World)
			{
				UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
				if (UVA_SwarmBenchSubsystem* Bench = GameInstance ? GameInstance->GetSubsystem<UVA_SwarmBenchSubsystem>() : nullptr)
				{
					Bench->SetAutopilot(Args.IsEmpty() ? !Bench->IsAutopilotOn() : FCString::Atoi(*Args[0]) != 0);
				}
			}));
} // namespace VA_SwarmBench

void UVA_SwarmBenchSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	const TCHAR* CommandLine = FCommandLine::Get();
	bAutopilot = FParse::Value(CommandLine, TEXT("SwarmAutopilot="), AutopilotSeed) || FParse::Param(CommandLine, TEXT("SwarmAutopilot"));
	FParse::Value(CommandLine, TEXT("SwarmAutopilotRadius="), AutopilotRadius);
	FParse::Value(CommandLine, TEXT("SwarmAutopilotHold="), AutopilotHold);
	bSpikeS8 = FParse::Param(CommandLine, TEXT("SwarmSpikeS8"));
	bRamp = FParse::Param(CommandLine, TEXT("SwarmRamp"));
	const bool bScene = FParse::Value(CommandLine, TEXT("SwarmScene="), SceneName);
	FParse::Value(CommandLine, TEXT("SwarmPlayers="), RequiredPlayers);
	PendingExec = ParseExecCommands::ParseExecCmdsFromCommandLine(TEXT("SwarmExec"));

	if (bRamp)
	{
		FParse::Value(CommandLine, TEXT("SwarmRampStart="), RampCap);
		FParse::Value(CommandLine, TEXT("SwarmRampStep="), RampStep);
		FParse::Value(CommandLine, TEXT("SwarmRampMax="), RampMax);
		FParse::Value(CommandLine, TEXT("SwarmRampHold="), RampHoldSeconds);
		double UploadKbps = 0.0;
		if (FParse::Value(CommandLine, TEXT("SwarmUploadKbps="), UploadKbps) && UploadKbps > 0.0)
		{
			UploadBudgetBytes = UploadKbps * 1000.0 / 8.0 * VA_SwarmBench::UploadShare / MaxClients;
		}
		else
		{
			UE_LOG(LogVA_SwarmBench, Warning, TEXT("Ramp: no -SwarmUploadKbps, so the bandwidth limit is off"));
		}
		SceneName = TEXT("Ramp");
		// The horde fills to the start cap during the warmup, not to the default cap
		if (IConsoleVariable* FodderCap = GetFodderCap())
		{
			FodderCap->Set(RampCap, ECVF_SetByCode);
		}
		// 20 minutes at 120 FPS
		Rows.Reserve(144000);
	}
	else if (bScene)
	{
		if (SceneName != TEXT("Fight5m"))
		{
			UE_LOG(LogVA_SwarmBench, Warning, TEXT("Unknown scene %s, recording it with the Fight5m timeline"), *SceneName);
		}
		FParse::Value(CommandLine, TEXT("SwarmSceneSeconds="), CaptureSeconds);
		// At 120 FPS for the whole scene, so no frame of the recording allocates
		Rows.Reserve(FMath::CeilToInt32(CaptureSeconds * 120.0) + 1024);
	}

	if (bRamp || bScene || bAutopilot || !PendingExec.IsEmpty())
	{
		TickHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &UVA_SwarmBenchSubsystem::Tick));
	}
	if (bRamp || bScene || bSpikeS8)
	{
		PostLoginHandle = FGameModeEvents::GameModePostLoginEvent.AddUObject(this, &UVA_SwarmBenchSubsystem::OnPostLogin);
		LogoutHandle = FGameModeEvents::GameModeLogoutEvent.AddUObject(this, &UVA_SwarmBenchSubsystem::OnLogout);
	}
}

void UVA_SwarmBenchSubsystem::Deinitialize()
{
	FTSTicker::GetCoreTicker().RemoveTicker(TickHandle);
	FGameModeEvents::GameModePostLoginEvent.Remove(PostLoginHandle);
	FGameModeEvents::GameModeLogoutEvent.Remove(LogoutHandle);
	Super::Deinitialize();
}

IConsoleVariable* UVA_SwarmBenchSubsystem::GetFodderCap() const
{
	static IConsoleVariable* const FodderCap = IConsoleManager::Get().FindConsoleVariable(TEXT("VA.Swarm.MaxFodder"));
	return FodderCap;
}

void UVA_SwarmBenchSubsystem::OnPostLogin(AGameModeBase* GameMode, APlayerController* NewPlayer)
{
	if (!NewPlayer || NewPlayer->IsLocalController())
	{
		return;
	}
	if (bSpikeS8)
	{
		NewObject<UVA_SwarmSpikeS8Component>(NewPlayer)->RegisterComponent();
	}
	if (!bRamp && SceneName.IsEmpty())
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

void UVA_SwarmBenchSubsystem::SetAutopilot(bool bEnable)
{
	bAutopilot = bEnable;
	if (bEnable && !TickHandle.IsValid())
	{
		TickHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &UVA_SwarmBenchSubsystem::Tick));
	}
	if (!bEnable && Autopilot.IsValid())
	{
		Autopilot->DestroyComponent();
	}
	if (!bEnable)
	{
		Autopilot.Reset();
	}
	UE_LOG(LogVA_SwarmBench, Display, TEXT("Autopilot %s"), bEnable ? TEXT("on") : TEXT("off"));
}

void UVA_SwarmBenchSubsystem::EnsureAutopilot(UWorld& World)
{
	if (Autopilot.IsValid())
	{
		return;
	}
	if (APlayerController* Controller = GetGameInstance()->GetFirstLocalPlayerController(&World))
	{
		UVA_SwarmAutopilotComponent* Component = NewObject<UVA_SwarmAutopilotComponent>(Controller);
		Component->Configure(AutopilotSeed, AutopilotRadius, AutopilotHold);
		Component->RegisterComponent();
		Autopilot = Component;
	}
}

bool UVA_SwarmBenchSubsystem::Tick(float DeltaTime)
{
	UWorld* World = GetGameInstance()->GetWorld();
	if (!World || !World->HasBegunPlay())
	{
		return true;
	}
	if (bAutopilot)
	{
		EnsureAutopilot(*World);
	}
	const UVA_SwarmHordeSubsystem* Horde = World->GetSubsystem<UVA_SwarmHordeSubsystem>();
	if (!PendingExec.IsEmpty() && Horde && Horde->IsHost() && Horde->GetNumFodder() > 0)
	{
		for (const FString& Command : PendingExec)
		{
			UE_LOG(LogVA_SwarmBench, Display, TEXT("SwarmExec: %s"), *Command);
			GEngine->Exec(World, *Command);
		}
		PendingExec.Empty();
	}
	if (bFinished || (!bRamp && SceneName.IsEmpty()) || World->GetNetMode() == NM_Client)
	{
		return true;
	}

	const double Now = FPlatformTime::Seconds();
	if (SceneStart == 0.0)
	{
		const AGameStateBase* GameState = World->GetGameState();
		if (!GameState || GameState->PlayerArray.Num() < RequiredPlayers)
		{
			return true;
		}
		SceneStart = Now;
		UE_LOG(LogVA_SwarmBench, Display, TEXT("%s: %d players, recording starts in %.0f s"), *SceneName, GameState->PlayerArray.Num(), WarmupSeconds);
	}
	if (bRamp)
	{
		TickRamp(Now);
	}
	else
	{
		TickScene(Now);
	}
	return true;
}

void UVA_SwarmBenchSubsystem::TickScene(double Now)
{
	if (!bCapturing && Now - SceneStart >= WarmupSeconds)
	{
		bCapturing = true;
		CaptureStart = Now;
		UE_LOG(LogVA_SwarmBench, Display, TEXT("Scene %s: recording for %.0f s"), *SceneName, CaptureSeconds);
	}
	if (bCapturing)
	{
		RecordFrame(Now);
		if (Now - CaptureStart >= CaptureSeconds)
		{
			FinishScene();
		}
	}
}

void UVA_SwarmBenchSubsystem::StartRampStep(int32 Cap, double Now)
{
	RampCap = Cap;
	bRampHolding = false;
	RampPhaseStart = Now;
	if (IConsoleVariable* FodderCap = GetFodderCap())
	{
		FodderCap->Set(Cap, ECVF_SetByCode);
	}
	UE_LOG(LogVA_SwarmBench, Display, TEXT("Ramp: cap %d"), Cap);
}

void UVA_SwarmBenchSubsystem::TickRamp(double Now)
{
	if (!bCapturing)
	{
		if (Now - SceneStart < WarmupSeconds)
		{
			return;
		}
		bCapturing = true;
		CaptureStart = Now;
		StartRampStep(RampCap, Now);
	}
	RecordFrame(Now);

	const UWorld* World = GetGameInstance()->GetWorld();
	const UVA_SwarmHordeSubsystem* Horde = World ? World->GetSubsystem<UVA_SwarmHordeSubsystem>() : nullptr;
	const int32 Live = Horde ? Horde->GetNumFodder() : 0;
	if (!bRampHolding)
	{
		if (Live >= RampCap)
		{
			bRampHolding = true;
			RampPhaseStart = Now;
			HoldFirstRow = Rows.Num();
		}
		else if (Now - RampPhaseStart > VA_SwarmBench::RampFillSeconds)
		{
			FinishRamp(FString::Printf(TEXT("the live count stayed at %d under the cap of %d for %.0f s"), Live, RampCap, VA_SwarmBench::RampFillSeconds));
		}
		return;
	}
	if (Now - RampPhaseStart < RampHoldSeconds)
	{
		return;
	}

	FRampStep& Step = RampSteps.AddDefaulted_GetRef();
	Step.Cap = RampCap;
	MeasureRampHold(Step);
	UE_LOG(LogVA_SwarmBench, Display, TEXT("Ramp: cap %d host p95 %.2f ms, client slow shares %.3f %.3f %.3f, out bytes/s %.0f %.0f %.0f: %s"), Step.Cap,
		Step.HostP95Ms, Step.ClientSlowShare[0], Step.ClientSlowShare[1], Step.ClientSlowShare[2], Step.ClientOutBytesPerSecond[0],
		Step.ClientOutBytesPerSecond[1], Step.ClientOutBytesPerSecond[2], Step.Failure.IsEmpty() ? TEXT("pass") : *Step.Failure);
	if (!Step.Failure.IsEmpty())
	{
		FinishRamp(Step.Failure);
		return;
	}
	LastPassingCap = RampCap;
	if (RampCap + RampStep > RampMax)
	{
		FinishRamp(FString::Printf(TEXT("the next cap is over -SwarmRampMax=%d"), RampMax));
		return;
	}
	StartRampStep(RampCap + RampStep, Now);
}

void UVA_SwarmBenchSubsystem::MeasureRampHold(FRampStep& Step)
{
	const TConstArrayView<FRow> Hold = TConstArrayView<FRow>(Rows).RightChop(HoldFirstRow);
	Scratch.Reset();
	for (const FRow& Row : Hold)
	{
		Scratch.Add(Row.FrameMs);
	}
	Scratch.Sort();
	Step.HostP95Ms = Scratch.IsEmpty() ? 0.f : Scratch[FMath::Min(Scratch.Num() - 1, FMath::FloorToInt32(Scratch.Num() * 0.95f))];
	if (Step.HostP95Ms > VA_SwarmBench::FrameBudgetMs)
	{
		Step.Failure = FString::Printf(TEXT("host p95 %.2f ms over %.1f ms"), Step.HostP95Ms, VA_SwarmBench::FrameBudgetMs);
	}

	for (int32 Client = 0; Client < MaxClients; ++Client)
	{
		int32 Frames = 0;
		int32 SlowFrames = 0;
		double OutBytes = 0.0;
		int32 OutRows = 0;
		for (const FRow& Row : Hold)
		{
			Frames += Row.ClientFrames[Client];
			SlowFrames += Row.ClientSlowFrames[Client];
			if (Row.OutBytesPerSecond[Client] > 0)
			{
				OutBytes += Row.OutBytesPerSecond[Client];
				++OutRows;
			}
		}
		Step.ClientSlowShare[Client] = Frames > 0 ? static_cast<float>(SlowFrames) / Frames : 0.f;
		Step.ClientOutBytesPerSecond[Client] = OutRows > 0 ? static_cast<float>(OutBytes / OutRows) : 0.f;
		if (!Step.Failure.IsEmpty())
		{
			continue;
		}
		if (Step.ClientSlowShare[Client] > VA_SwarmBench::MaxSlowShare)
		{
			Step.Failure = FString::Printf(
				TEXT("client %d has %.1f%% of frames over %.1f ms"), Client + 1, Step.ClientSlowShare[Client] * 100.f, VA_SwarmBench::FrameBudgetMs);
		}
		else if (UploadBudgetBytes > 0.0 && Step.ClientOutBytesPerSecond[Client] > UploadBudgetBytes)
		{
			Step.Failure = FString::Printf(
				TEXT("client %d connection sends %.0f bytes/s, over the budget of %.0f"), Client + 1, Step.ClientOutBytesPerSecond[Client], UploadBudgetBytes);
		}
	}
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
	const UVA_SwarmHordeSubsystem* Horde = World ? World->GetSubsystem<UVA_SwarmHordeSubsystem>() : nullptr;
	Row.Fodder = Horde ? Horde->GetNumFodder() : 0;
	const IConsoleVariable* FodderCap = GetFodderCap();
	Row.Cap = FodderCap ? FodderCap->GetInt() : 0;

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

FString UVA_SwarmBenchSubsystem::BuildCsv(const TCHAR* Mode) const
{
	FIntPoint Resolution = FIntPoint::ZeroValue;
	if (GEngine && GEngine->GameViewport && GEngine->GameViewport->Viewport)
	{
		Resolution = GEngine->GameViewport->Viewport->GetSizeXY();
	}
	FString FeatureLevel;
	GetFeatureLevelName(GMaxRHIFeatureLevel, FeatureLevel);
	const IConsoleVariable* FodderCap = GetFodderCap();

	TStringBuilder<1024> Header;
	Header << TEXT("# VA_Swarmer bench capture\n");
	Header << TEXT("# Mode=") << Mode << TEXT("\n");
	Header << TEXT("# Scene=") << SceneName << TEXT("\n");
	Header << TEXT("# RHI=") << (GDynamicRHI ? GDynamicRHI->GetName() : TEXT("None")) << TEXT("\n");
	Header << TEXT("# FeatureLevel=") << FeatureLevel << TEXT("\n");
	Header << TEXT("# ShaderPlatform=") << LexToString(GMaxRHIShaderPlatform) << TEXT("\n");
	Header << TEXT("# RenderResolution=") << Resolution.X << TEXT("x") << Resolution.Y << TEXT("\n");
	Header << TEXT("# BuildConfiguration=") << LexToString(FApp::GetBuildConfiguration()) << TEXT("\n");
	Header << TEXT("# EngineChangelist=") << FEngineVersion::Current().GetChangelist() << TEXT("\n");
	Header << TEXT("# FodderCap=") << (FodderCap ? FodderCap->GetInt() : 0) << TEXT("\n");
	Header << TEXT("# CaptureSeconds=") << CaptureSeconds << TEXT("\n");
	if (bRamp)
	{
		Header << TEXT("# RampStep=") << RampStep << TEXT("\n");
		Header << TEXT("# RampHoldSeconds=") << RampHoldSeconds << TEXT("\n");
		Header << TEXT("# UploadBudgetBytesPerSecond=") << UploadBudgetBytes << TEXT("\n");
	}

	FString Text(Header.ToView());
	Text.Reserve(Text.Len() + Rows.Num() * 180);
	Text += TEXT("Seconds,FrameMs,GameMs,RenderMs,RhiMs,GpuMs,Players,Fodder,Cap");
	for (int32 Index = 1; Index <= MaxClients; ++Index)
	{
		Text += FString::Printf(TEXT(",C%dOutBytesPerSecond,C%dP95Ms,C%dFrames,C%dSlowFrames"), Index, Index, Index, Index);
	}
	Text += TEXT("\n");
	for (const FRow& Row : Rows)
	{
		Text += FString::Printf(TEXT("%.4f,%.3f,%.3f,%.3f,%.3f,%.3f,%d,%d,%d"), Row.Seconds, Row.FrameMs, Row.GameMs, Row.RenderMs, Row.RhiMs, Row.GpuMs,
			static_cast<int32>(Row.Players), Row.Fodder, Row.Cap);
		for (int32 Index = 0; Index < MaxClients; ++Index)
		{
			Text += FString::Printf(TEXT(",%d,%.3f,%d,%d"), Row.OutBytesPerSecond[Index], Row.ClientP95Ms[Index], static_cast<int32>(Row.ClientFrames[Index]),
				static_cast<int32>(Row.ClientSlowFrames[Index]));
		}
		Text += TEXT("\n");
	}
	return Text;
}

FString UVA_SwarmBenchSubsystem::SaveCsv(const FString& Prefix, const TCHAR* Mode) const
{
	const FString Path =
		FPaths::ProjectSavedDir() / TEXT("Swarm") / FString::Printf(TEXT("%s_%s.csv"), *Prefix, *FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
	const bool bSaved = FFileHelper::SaveStringToFile(BuildCsv(Mode), *Path);
	UE_LOG(LogVA_SwarmBench, Display, TEXT("%s: %d frames written to %s (%s)"), *Prefix, Rows.Num(), *Path, bSaved ? TEXT("saved") : TEXT("FAILED"));
	return Path;
}

void UVA_SwarmBenchSubsystem::FinishScene()
{
	bFinished = true;
	bCapturing = false;

	// A browser keeps the file in its own storage, so the log carries a summary
	Scratch.Reset();
	int32 SlowFrames = 0;
	double GameMs = 0.0;
	double Fodder = 0.0;
	for (const FRow& Row : Rows)
	{
		Scratch.Add(Row.FrameMs);
		SlowFrames += Row.FrameMs > VA_SwarmBench::FrameBudgetMs ? 1 : 0;
		GameMs += Row.GameMs;
		Fodder += Row.Fodder;
	}
	Scratch.Sort();
	const int32 NumFrames = Scratch.Num();
	if (NumFrames > 0)
	{
		UE_LOG(LogVA_SwarmBench, Display,
			TEXT("%s summary: %d frames, frame median %.2f ms, 95th percentile %.2f ms, %.1f%% over %.1f ms, mean game thread %.2f ms, mean fodder %.0f"),
			*SceneName, NumFrames, Scratch[NumFrames / 2], Scratch[FMath::Min(NumFrames - 1, FMath::FloorToInt32(NumFrames * 0.95f))],
			100.0 * SlowFrames / NumFrames, VA_SwarmBench::FrameBudgetMs, GameMs / NumFrames, Fodder / NumFrames);
	}
	SaveCsv(SceneName, TEXT("Scene"));

	// The file is complete once SaveStringToFile returns, so the game can quit now
	FPlatformMisc::RequestExit(false, TEXT("VA_SwarmBench scene finished"));
}

void UVA_SwarmBenchSubsystem::FinishRamp(const FString& Reason)
{
	bFinished = true;
	bCapturing = false;
	const FString CsvPath = SaveCsv(TEXT("Ramp"), TEXT("Ramp"));

	TStringBuilder<4096> Json;
	Json << TEXT("{\n  \"last_passing_cap\": ") << LastPassingCap;
	Json << TEXT(",\n  \"stop_reason\": \"") << Reason.ReplaceCharWithEscapedChar() << TEXT("\"");
	Json << TEXT(",\n  \"upload_budget_bytes_per_second\": ") << FString::Printf(TEXT("%.0f"), UploadBudgetBytes);
	Json << TEXT(",\n  \"csv\": \"") << FPaths::GetCleanFilename(CsvPath) << TEXT("\"");
	Json << TEXT(",\n  \"steps\": [");
	for (int32 Index = 0; Index < RampSteps.Num(); ++Index)
	{
		const FRampStep& Step = RampSteps[Index];
		Json << (Index == 0 ? TEXT("\n") : TEXT(",\n"));
		Json << FString::Printf(TEXT("    {\"cap\": %d, \"passed\": %s, \"host_p95_ms\": %.3f, \"client_slow_share\": [%.4f, %.4f, %.4f], ")
									TEXT("\"client_out_bytes_per_second\": [%.0f, %.0f, %.0f]}"),
			Step.Cap, Step.Failure.IsEmpty() ? TEXT("true") : TEXT("false"), Step.HostP95Ms, Step.ClientSlowShare[0], Step.ClientSlowShare[1],
			Step.ClientSlowShare[2], Step.ClientOutBytesPerSecond[0], Step.ClientOutBytesPerSecond[1], Step.ClientOutBytesPerSecond[2]);
	}
	Json << TEXT("\n  ]\n}\n");
	const FString JsonPath = FPaths::ProjectSavedDir() / TEXT("Swarm") / TEXT("ramp_result.json");
	const bool bSaved = FFileHelper::SaveStringToFile(Json.ToView(), *JsonPath);
	UE_LOG(LogVA_SwarmBench, Display, TEXT("Ramp result: last passing cap %d, stopped because %s. %s (%s)"), LastPassingCap, *Reason, *JsonPath,
		bSaved ? TEXT("saved") : TEXT("FAILED"));

	FPlatformMisc::RequestExit(false, TEXT("VA_SwarmBench ramp finished"));
}
