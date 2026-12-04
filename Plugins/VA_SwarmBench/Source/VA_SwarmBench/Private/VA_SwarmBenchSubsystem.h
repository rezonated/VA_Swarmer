// Copyright (c) 2026 Vanan Andreas.

#pragma once

#include "Containers/Ticker.h"
#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "VA_SwarmFrameStatsComponent.h"

#include "VA_SwarmBenchSubsystem.generated.h"

class AGameModeBase;
class APlayerController;

/**
 * The measurement harness on the host. -SwarmScene=Fight5m waits 10 s, records every frame for 300 s, writes
 * Saved/Swarm/<scene>_<time>.csv and quits. -SwarmSceneSeconds=<n> shortens the recording. The file is written by this
 * subsystem, because the measured builds are Shipping builds, which have no CSV profiler (docs/implementation_log.md).
 */
UCLASS()
class UVA_SwarmBenchSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	/** Remote player slots: the host is slot 0, up to 3 clients take slots 1 to 3 in join order */
	static constexpr int32 MaxClients = 3;

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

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
		int32 OutBytesPerSecond[MaxClients] = {};
		float ClientP95Ms[MaxClients] = {};
		uint16 ClientFrames[MaxClients] = {};
		uint16 ClientSlowFrames[MaxClients] = {};
		uint8 Players = 0;
	};

	bool Tick(float DeltaTime);
	void OnPostLogin(AGameModeBase* GameMode, APlayerController* NewPlayer);
	void OnLogout(AGameModeBase* GameMode, AController* Exiting);
	void RecordFrame(double Now);
	void FinishScene();
	FString BuildMetadata() const;

	FTSTicker::FDelegateHandle TickHandle;
	FDelegateHandle PostLoginHandle;
	FDelegateHandle LogoutHandle;

	FString SceneName;
	double WarmupSeconds = 10.0;
	double CaptureSeconds = 300.0;
	double SceneStart = 0.0;
	double CaptureStart = 0.0;
	bool bCapturing = false;
	bool bFinished = false;

	TArray<FRow> Rows;
	TWeakObjectPtr<const APlayerController> ClientSlots[MaxClients];
	FVA_SwarmFrameReport PendingReports[MaxClients];
	bool bReportPending[MaxClients] = {};
};
