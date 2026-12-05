// Copyright (c) 2026 Vanan Andreas.

#pragma once

#include "Containers/Ticker.h"
#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "VA_SwarmFrameStatsComponent.h"

#include "VA_SwarmBenchSubsystem.generated.h"

class AGameModeBase;
class APlayerController;
class IConsoleVariable;
class UVA_SwarmAutopilotComponent;

// The measurement harness. The files are written by this subsystem, because the measured builds are Shipping builds, which have no CSV profiler.
//
// Host: -SwarmScene=Fight5m waits 10 s, records every frame for 300 s, writes Saved/Swarm/<scene>_<time>.csv and quits. -SwarmSceneSeconds=<n>
// shortens the recording.
//
// Host: -SwarmRamp sets VA.Swarm.MaxFodder to -SwarmRampStart (250) and raises it by -SwarmRampStep (250) each time the live count has reached the
// cap and held it for -SwarmRampHold seconds (20). It stops at the first limit over a hold: the host's 95th percentile frame time over 16.7 ms, more
// than 5% of a client's frames over 16.7 ms, a connection's mean outgoing bytes per second over the budget, the cap not reached in 60 s, or the next
// cap over -SwarmRampMax (8000). The budget is 80% of -SwarmUploadKbps, the host's measured upload in kbit/s, over 3 connections. It writes
// Saved/Swarm/Ramp_<time>.csv and Saved/Swarm/ramp_result.json with the last passing cap, and quits.
//
// Host: -SwarmPlayers=<n> waits for n players before the scene or the ramp starts. -SwarmSpikeS8 adds the S8 component to each remote player.
//
// Host: -SwarmExec="<command>,<command>" runs console commands once the arena has fodder, in the format of -ExecCmds, which Shipping builds ignore.
//
// Any machine: -SwarmAutopilot=<seed> drives the local player (UVA_SwarmAutopilotComponent), -SwarmAutopilotRadius=<cm> sets its range, and
// -SwarmAutopilotHold=<s> makes it stand that long at each waypoint. VA.Swarm.Autopilot turns it on or off in a running game.
UCLASS()
class UVA_SwarmBenchSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	/** Remote player slots: the host is slot 0, up to 3 clients take slots 1 to 3 in join order */
	static constexpr int32 MaxClients = 3;

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** Adds the autopilot to the local player now and after each map change, or removes it */
	void SetAutopilot(bool bEnable);
	bool IsAutopilotOn() const { return bAutopilot; }

	/** Host: one second of a client's frames */
	void ReceiveClientReport(const APlayerController* Controller, const FVA_SwarmFrameReport& Report);

private:
	/** One recorded frame. Client columns hold the report that arrived on this frame, zero otherwise */
	struct FRow
	{
		float Seconds = 0.f;
		float FrameMs = 0.f;
		float GameMs = 0.f;
		float RenderMs = 0.f;
		float RhiMs = 0.f;
		float GpuMs = 0.f;
		int32 Fodder = 0;
		int32 Cap = 0;
		int32 OutBytesPerSecond[MaxClients] = {};
		float ClientP95Ms[MaxClients] = {};
		uint16 ClientFrames[MaxClients] = {};
		uint16 ClientSlowFrames[MaxClients] = {};
		uint8 Players = 0;
	};

	/** One ramp cap and what its hold measured */
	struct FRampStep
	{
		int32 Cap = 0;
		float HostP95Ms = 0.f;
		float ClientSlowShare[MaxClients] = {};
		float ClientOutBytesPerSecond[MaxClients] = {};
		FString Failure;
	};

	bool Tick(float DeltaTime);
	void TickScene(double Now);
	void TickRamp(double Now);
	void StartRampStep(int32 Cap, double Now);
	void MeasureRampHold(FRampStep& Step);
	void EnsureAutopilot(UWorld& World);
	void OnPostLogin(AGameModeBase* GameMode, APlayerController* NewPlayer);
	void OnLogout(AGameModeBase* GameMode, AController* Exiting);
	void RecordFrame(double Now);
	void FinishScene();
	void FinishRamp(const FString& Reason);
	FString BuildCsv(const TCHAR* Mode) const;
	FString SaveCsv(const FString& Prefix, const TCHAR* Mode) const;
	IConsoleVariable* GetFodderCap() const;

	FTSTicker::FDelegateHandle TickHandle;
	FDelegateHandle PostLoginHandle;
	FDelegateHandle LogoutHandle;

	FString SceneName;
	double WarmupSeconds = 10.0;
	double CaptureSeconds = 300.0;
	double SceneStart = 0.0;
	double CaptureStart = 0.0;
	int32 RequiredPlayers = 1;
	bool bCapturing = false;
	bool bFinished = false;
	bool bSpikeS8 = false;
	TArray<FString> PendingExec;

	bool bRamp = false;
	bool bRampHolding = false;
	int32 RampCap = 250;
	int32 RampStep = 250;
	int32 RampMax = 8000;
	int32 LastPassingCap = 0;
	int32 HoldFirstRow = 0;
	double RampHoldSeconds = 20.0;
	double RampPhaseStart = 0.0;
	double UploadBudgetBytes = 0.0;
	TArray<FRampStep> RampSteps;
	TArray<float> Scratch;

	bool bAutopilot = false;
	int32 AutopilotSeed = 1;
	float AutopilotRadius = 3000.f;
	float AutopilotHold = 0.f;
	TWeakObjectPtr<UVA_SwarmAutopilotComponent> Autopilot;

	TArray<FRow> Rows;
	TWeakObjectPtr<const APlayerController> ClientSlots[MaxClients];
	FVA_SwarmFrameReport PendingReports[MaxClients];
	bool bReportPending[MaxClients] = {};
};
