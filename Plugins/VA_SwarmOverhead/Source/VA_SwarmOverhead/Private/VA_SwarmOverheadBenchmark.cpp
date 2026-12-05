// Copyright (c) 2026 Vanan Andreas.

// CoreMinimal defines UE_BUILD_SHIPPING, so it comes before the check
#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "Containers/Ticker.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "MassCommonFragments.h"
#include "MassEntityManager.h"
#include "MassEntityUtils.h"
#include "Misc/App.h"
#include "ProfilingDebugging/CsvProfiler.h"
#include "SceneView.h"
#include "UnrealClient.h"
#include "VA_SwarmBarTypes.h"
#include "VA_SwarmOverheadSubsystem.h"

// VA.Overhead.RunCrowdBenchmark and VA.Overhead.RunFloatingTextBenchmark repeat the stock Mass Overhead benchmark steps on this plugin,
// with the same unit counts, layout, settle and measure lengths and log line format, so run_bench.cmd can run both plugins the same way.
// Each quits a standalone game when it finishes, after the CSV capture file is closed. CSV events mark where each measurement begins and ends.

namespace VA_SwarmOverheadBenchmark
{
	// The bar style that matches the stock default bar (96x9 pixels, 48 above the anchor) and the number style that lives 1.5 s
	constexpr uint8 BenchBarStyle = 4;
	constexpr uint8 BenchNumberStyle = 3;

	UWorld* FindGameWorld()
	{
		if (!GEngine)
		{
			return nullptr;
		}
		for (const FWorldContext& Context : GEngine->GetWorldContexts())
		{
			UWorld* World = Context.World();
			if ((Context.WorldType == EWorldType::Game || Context.WorldType == EWorldType::PIE) && World && World->GetFirstPlayerController())
			{
				return World;
			}
		}
		return nullptr;
	}

	// Ends the CSV capture, then quits a standalone game once the file is written. Returns false when the caller can stop ticking.
	struct FExit
	{
#if CSV_PROFILER
		TSharedFuture<FString> CsvFile;
#endif
		bool bStarted = false;

		bool Tick()
		{
			if (!bStarted)
			{
				bStarted = true;
#if CSV_PROFILER
				if (FCsvProfiler::Get()->IsCapturing())
				{
					CsvFile = FCsvProfiler::Get()->EndCapture();
				}
#endif
			}
#if CSV_PROFILER
			if (CsvFile.IsValid() && !CsvFile.IsReady())
			{
				return true;
			}
#endif
			if (!GIsEditor)
			{
				FPlatformMisc::RequestExit(false);
			}
			return false;
		}
	};

	// Crowd: synthetic fodder entities with the bar-visible tag, laid out on a screen grid 15 m in front of the camera
	struct FCrowdStep
	{
		int32 Units;
		int32 MeasureFrames;
	};

	constexpr FCrowdStep CrowdSteps[] = {
		{ 1000, 200},
        { 5000, 200},
        {20000, 120}
    };
	constexpr int32 CrowdSettleFrames = 90;
	constexpr int32 CrowdCaptureFrames = 10;

	struct FCrowdRun
	{
		enum class EPhase : uint8
		{
			Settle,
			Measure,
			Capture,
			Exit
		};

		bool bActive = false;
		int32 StepIndex = -1;
		EPhase Phase = EPhase::Settle;
		int32 FramesLeft = 0;
		int32 MeasuredFrames = 0;
		double FrameSeconds = 0.0;
		double CpuMs = 0.0;
		double BarSum = 0.0;
		int32 SavedMaxBars = 0;
		TArray<FMassEntityHandle> Entities;
		FExit Exit;
	};

	FCrowdRun GCrowd;

	void DestroyCrowd(UWorld& World)
	{
		if (!GCrowd.Entities.IsEmpty())
		{
			UE::Mass::Utils::GetEntityManagerChecked(World).BatchDestroyEntities(GCrowd.Entities);
			GCrowd.Entities.Reset();
		}
	}

	bool SpawnCrowd(UWorld& World, int32 Units)
	{
		ULocalPlayer* LocalPlayer = World.GetFirstLocalPlayerFromController();
		FSceneViewProjectionData Projection;
		if (!LocalPlayer || !LocalPlayer->ViewportClient || !LocalPlayer->GetProjectionData(LocalPlayer->ViewportClient->Viewport, Projection))
		{
			return false;
		}
		const FIntRect ViewRect = Projection.GetConstrainedViewRect();
		if (ViewRect.Width() <= 0 || ViewRect.Height() <= 0)
		{
			return false;
		}

		FMassEntityManager& EntityManager = UE::Mass::Utils::GetEntityManagerChecked(World);
		const FMassArchetypeHandle Archetype =
			EntityManager.CreateArchetype({FTransformFragment::StaticStruct(), FVA_SwarmBarFragment::StaticStruct(), FVA_SwarmBarVisibleTag::StaticStruct()});
		EntityManager.BatchCreateEntities(Archetype, Units, GCrowd.Entities);

		// The stock layout: a grid over the whole view, each unit 1500 cm along its pixel's ray
		constexpr double DistanceCm = 1500.0;
		const FMatrix InverseViewProjection = Projection.ComputeViewProjectionMatrix().Inverse();
		const double Aspect = static_cast<double>(ViewRect.Width()) / ViewRect.Height();
		const int32 Columns = FMath::Max(1, FMath::CeilToInt(FMath::Sqrt(Units * Aspect)));
		const int32 Rows = FMath::Max(1, FMath::DivideAndRoundUp(Units, Columns));
		for (int32 Index = 0; Index < GCrowd.Entities.Num(); ++Index)
		{
			const double U = (Index % Columns + 0.5) / Columns;
			const double V = (Index / Columns + 0.5) / Rows;
			const FVector2D ScreenPixel(ViewRect.Min.X + U * ViewRect.Width(), ViewRect.Min.Y + V * ViewRect.Height());
			FVector RayOrigin;
			FVector RayDirection;
			FSceneView::DeprojectScreenToWorld(ScreenPixel, ViewRect, InverseViewProjection, RayOrigin, RayDirection);

			const FMassEntityHandle Entity = GCrowd.Entities[Index];
			EntityManager.GetFragmentDataChecked<FTransformFragment>(Entity).GetMutableTransform().SetLocation(
				Projection.ViewOrigin + RayDirection * DistanceCm);
			FVA_SwarmBarFragment& Bar = EntityManager.GetFragmentDataChecked<FVA_SwarmBarFragment>(Entity);
			const float MainRatio = static_cast<float>((Index * 37) % 101) / 100.f;
			Bar.Health = static_cast<uint8>(FMath::RoundToInt32(MainRatio * 255.f));
			Bar.DelayedHealth = static_cast<uint8>(FMath::RoundToInt32(FMath::Min(1.f, MainRatio + 0.1f) * 255.f));
			Bar.Style = BenchBarStyle;

			// A hit time in the future keeps the bar from expiring or its delayed fill from falling
			Bar.LastHitTime = 1e9f;
		}
		return true;
	}

	IConsoleVariable* MaxBarsVariable()
	{
		return IConsoleManager::Get().FindConsoleVariable(TEXT("VA.Overhead.MaxBars"));
	}

	void FinishCrowd(UWorld* World)
	{
		if (World)
		{
			DestroyCrowd(*World);
		}
		if (IConsoleVariable* MaxBars = MaxBarsVariable())
		{
			MaxBars->Set(GCrowd.SavedMaxBars, ECVF_SetByCode);
		}
		UE_LOG(LogTemp, Display, TEXT("VAMOBENCH done"));
		GCrowd.Phase = FCrowdRun::EPhase::Exit;
	}

	bool StartCrowdStep(UWorld& World)
	{
		DestroyCrowd(World);
		if (++GCrowd.StepIndex >= UE_ARRAY_COUNT(CrowdSteps))
		{
			FinishCrowd(&World);
			return true;
		}
		const FCrowdStep& Step = CrowdSteps[GCrowd.StepIndex];
		if (IConsoleVariable* MaxBars = MaxBarsVariable())
		{
			MaxBars->Set(Step.Units, ECVF_SetByCode);
		}
		if (!SpawnCrowd(World, Step.Units))
		{
			return false;
		}
		GCrowd.Phase = FCrowdRun::EPhase::Settle;
		GCrowd.FramesLeft = CrowdSettleFrames;
		return true;
	}

	bool TickCrowd(float DeltaSeconds)
	{
		if (GCrowd.Phase == FCrowdRun::EPhase::Exit)
		{
			const bool bKeepTicking = GCrowd.Exit.Tick();
			GCrowd.bActive = bKeepTicking;
			return bKeepTicking;
		}
		UWorld* World = FindGameWorld();
		UVA_SwarmOverheadSubsystem* Overhead = World ? World->GetSubsystem<UVA_SwarmOverheadSubsystem>() : nullptr;
		if (!Overhead)
		{
			// The level is still loading
			return true;
		}
		if (GCrowd.StepIndex < 0)
		{
			StartCrowdStep(*World);
			return true;
		}

		const FCrowdStep& Step = CrowdSteps[GCrowd.StepIndex];
		switch (GCrowd.Phase)
		{
			case FCrowdRun::EPhase::Settle:
				if (--GCrowd.FramesLeft <= 0)
				{
					GCrowd.Phase = FCrowdRun::EPhase::Measure;
					GCrowd.FramesLeft = Step.MeasureFrames;
					CSV_EVENT_GLOBAL(TEXT("VAMOBENCH begin %d"), Step.Units);
					GCrowd.MeasuredFrames = 0;
					GCrowd.FrameSeconds = 0.0;
					GCrowd.CpuMs = 0.0;
					GCrowd.BarSum = 0.0;
				}
				break;

			case FCrowdRun::EPhase::Measure:
			{
				++GCrowd.MeasuredFrames;
				GCrowd.FrameSeconds += FApp::GetDeltaTime();
				GCrowd.CpuMs += Overhead->GetLastCpuMs();
				GCrowd.BarSum += Overhead->GetLastBarCount();
				if (--GCrowd.FramesLeft > 0)
				{
					break;
				}
				CSV_EVENT_GLOBAL(TEXT("VAMOBENCH end %d"), Step.Units);
				const double Frames = FMath::Max(1, GCrowd.MeasuredFrames);
				const double CpuMs = GCrowd.CpuMs / Frames;
				const double Bars = GCrowd.BarSum / Frames;

				// The stock line format. The GPU projects and culls, so projected and visible are the bars sent, and the stock stages this
				// plugin does not have read 0.
				UE_LOG(LogTemp, Display,
					TEXT("VAMOBENCH units=%d mode=%s frames=%d active=%d projected=%.0f visible=%.0f | frame=%.2f total=%.3f cull=%.3f density=%.3f ")
						TEXT("sort=%.3f panels=%.3f bars=%.3f icons=%.3f glyphs=%.3f style=%.3f ms/frame"),
					Step.Units, TEXT("gpu"), GCrowd.MeasuredFrames, GCrowd.Entities.Num(), Bars, Bars, GCrowd.FrameSeconds / Frames * 1000.0, CpuMs, 0.0, 0.0,
					0.0, 0.0, CpuMs, 0.0, 0.0, 0.0);
				FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("VAOverheadBench_%d.png"), Step.Units), true, false);
				GCrowd.Phase = FCrowdRun::EPhase::Capture;
				GCrowd.FramesLeft = CrowdCaptureFrames;
				break;
			}

			case FCrowdRun::EPhase::Capture:
				if (--GCrowd.FramesLeft <= 0)
				{
					StartCrowdStep(*World);
				}
				break;

			default:
				break;
		}
		return true;
	}

	FAutoConsoleCommand CmdRunCrowdBenchmark(TEXT("VA.Overhead.RunCrowdBenchmark"),
		TEXT("Draws 1000, 5000 and 20000 synthetic bars on a screen grid, logs VAMOBENCH lines, writes screenshots, closes the CSV capture and ")
			TEXT("quits a standalone game. Not in Shipping builds."),
		FConsoleCommandDelegate::CreateLambda(
			[]()
			{
				if (GCrowd.bActive)
				{
					return;
				}
				GCrowd = FCrowdRun();
				GCrowd.bActive = true;
				const IConsoleVariable* MaxBars = MaxBarsVariable();
				GCrowd.SavedMaxBars = MaxBars ? MaxBars->GetInt() : 2048;
				UE_LOG(LogTemp, Display, TEXT("VAMOBENCH start: %d steps"), static_cast<int32>(UE_ARRAY_COUNT(CrowdSteps)));
				FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateStatic(&TickCrowd), 0.f);
			}));

	// Floating text: a steady count of damage numbers in front of the camera
	struct FTextStep
	{
		int32 TargetActive;
		double SettleSeconds;
		double MeasureSeconds;
		bool bScreenshot;
		const TCHAR* Name;
	};

	// The stock steps without atlas, font and font3k, which draw words with font assets this plugin does not have
	constexpr FTextStep TextSteps[] = {
		{  120, 2.0, 1.0,  true, TEXT("demo")},
		{ 1000, 2.5, 3.0, false,   TEXT("1k")},
		{ 3000, 2.5, 3.0,  true,   TEXT("3k")},
		{10000, 2.5, 3.0,  true,  TEXT("10k")},
	};

	// Number style 3 lives this long, so spawning target / lifetime per second keeps the count steady
	constexpr float TextLifetime = 1.5f;
	constexpr int32 TextCaptureFrames = 12;

	struct FTextRun
	{
		enum class EPhase : uint8
		{
			Settle,
			Measure,
			Capture,
			Exit
		};

		bool bActive = false;
		int32 StepIndex = 0;
		EPhase Phase = EPhase::Settle;
		double PhaseStart = 0.0;
		double SpawnCarry = 0.0;
		int32 CaptureFramesLeft = 0;
		int64 MeasuredFrames = 0;
		double MeasuredSeconds = 0.0;
		double SpawnSeconds = 0.0;
		double CollectMs = 0.0;
		double ActiveSum = 0.0;
		int64 SpawnedDigits = 0;
		int64 Spawned = 0;
		FRandomStream Random{1234};
		FExit Exit;
	};

	FTextRun GText;

	int32 CountDigits(uint32 Value)
	{
		int32 Digits = 1;
		while (Value >= 10)
		{
			Value /= 10;
			++Digits;
		}
		return Digits;
	}

	void SpawnText(UVA_SwarmOverheadSubsystem& Overhead, const FVector& ViewLocation, const FRotator& ViewRotation)
	{
		const FRotationMatrix Axes(ViewRotation);
		const float Distance = GText.Random.FRandRange(600.f, 3500.f);
		const FVector Location = ViewLocation + Axes.GetScaledAxis(EAxis::X) * Distance
							   + Axes.GetScaledAxis(EAxis::Y) * (Distance * GText.Random.FRandRange(-0.6f, 0.6f))
							   + Axes.GetScaledAxis(EAxis::Z) * (Distance * GText.Random.FRandRange(-0.35f, 0.3f));

		// The stock mix: 1 in 10 is a critical hit of up to 5 digits
		const bool bCritical = GText.Random.FRand() >= 0.9f;
		const uint32 Amount = static_cast<uint32>(GText.Random.RandRange(1, bCritical ? 99999 : 9999));
		Overhead.AddNumber(FVector3f(Location), Amount, BenchNumberStyle);
		GText.SpawnedDigits += CountDigits(Amount);
		++GText.Spawned;
	}

	void FinishText()
	{
		UE_LOG(LogTemp, Display, TEXT("VAMOFTBENCH done"));
		GText.Phase = FTextRun::EPhase::Exit;
	}

	bool NextTextStep(double Now)
	{
		if (++GText.StepIndex >= UE_ARRAY_COUNT(TextSteps))
		{
			FinishText();
			return true;
		}
		GText.Phase = FTextRun::EPhase::Settle;
		GText.PhaseStart = Now;
		return true;
	}

	bool TickText(float DeltaSeconds)
	{
		if (GText.Phase == FTextRun::EPhase::Exit)
		{
			const bool bKeepTicking = GText.Exit.Tick();
			GText.bActive = bKeepTicking;
			return bKeepTicking;
		}
		UWorld* World = FindGameWorld();
		UVA_SwarmOverheadSubsystem* Overhead = World ? World->GetSubsystem<UVA_SwarmOverheadSubsystem>() : nullptr;
		if (!Overhead)
		{
			return true;
		}
		const double Now = FPlatformTime::Seconds();
		if (GText.PhaseStart == 0.0)
		{
			GText.PhaseStart = Now;
		}

		const FTextStep& Step = TextSteps[GText.StepIndex];
		FVector ViewLocation;
		FRotator ViewRotation;
		World->GetFirstPlayerController()->GetPlayerViewPoint(ViewLocation, ViewRotation);

		// Spawning counts toward the cost, and goes on while a screenshot is pending so the picture shows the steady state
		const double SpawnStart = FPlatformTime::Seconds();
		GText.SpawnCarry += static_cast<double>(Step.TargetActive) / TextLifetime * DeltaSeconds;
		const int32 SpawnCount = FMath::FloorToInt(GText.SpawnCarry);
		GText.SpawnCarry -= SpawnCount;
		for (int32 Index = 0; Index < SpawnCount; ++Index)
		{
			SpawnText(*Overhead, ViewLocation, ViewRotation);
		}
		const double SpawnElapsed = FPlatformTime::Seconds() - SpawnStart;

		switch (GText.Phase)
		{
			case FTextRun::EPhase::Capture:
				if (--GText.CaptureFramesLeft <= 0)
				{
					NextTextStep(Now);
				}
				return true;

			case FTextRun::EPhase::Settle:
				if (Now - GText.PhaseStart >= Step.SettleSeconds)
				{
					GText.Phase = FTextRun::EPhase::Measure;
					CSV_EVENT_GLOBAL(TEXT("VAMOFTBENCH begin %s"), Step.Name);
					GText.PhaseStart = Now;
					GText.MeasuredFrames = 0;
					GText.MeasuredSeconds = 0.0;
					GText.SpawnSeconds = 0.0;
					GText.CollectMs = 0.0;
					GText.ActiveSum = 0.0;
					GText.SpawnedDigits = 0;
					GText.Spawned = 0;
				}
				return true;

			default:
				break;
		}

		++GText.MeasuredFrames;
		GText.MeasuredSeconds += DeltaSeconds;
		GText.SpawnSeconds += SpawnElapsed;
		GText.CollectMs += Overhead->GetLastCpuMs();
		GText.ActiveSum += Overhead->GetLiveNumberCount();
		if (Now - GText.PhaseStart < Step.MeasureSeconds)
		{
			return true;
		}

		CSV_EVENT_GLOBAL(TEXT("VAMOFTBENCH end %s"), Step.Name);
		const double Frames = FMath::Max<int64>(1, GText.MeasuredFrames);
		const double Active = GText.ActiveSum / Frames;
		const double DigitsPerText = GText.Spawned > 0 ? static_cast<double>(GText.SpawnedDigits) / GText.Spawned : 0.0;

		// The stock line format. Every live number draws, so texts is the active count, and nothing is culled by a budget.
		UE_LOG(LogTemp, Display,
			TEXT("VAMOFTBENCH step=%s target=%d active=%.0f frames=%lld | frame=%.2f spawn=%.3f collect=%.3f ms/frame texts=%.0f glyphs=%.0f ")
				TEXT("budgetCulled=%.0f"),
			Step.Name, Step.TargetActive, Active, GText.MeasuredFrames, GText.MeasuredSeconds / Frames * 1000.0, GText.SpawnSeconds / Frames * 1000.0,
			GText.CollectMs / Frames, Active, Active * DigitsPerText, 0.0);
		if (Step.bScreenshot)
		{
			FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("VAOverheadFT_%s.png"), Step.Name), true, false);
			GText.Phase = FTextRun::EPhase::Capture;
			GText.CaptureFramesLeft = TextCaptureFrames;
		}
		else
		{
			NextTextStep(Now);
		}
		return true;
	}

	FAutoConsoleCommand CmdRunFloatingTextBenchmark(TEXT("VA.Overhead.RunFloatingTextBenchmark"),
		TEXT("Keeps 120, 1000, 3000 and 10000 damage numbers alive in front of the camera, logs VAMOFTBENCH lines, writes screenshots, closes ")
			TEXT("the CSV capture and quits a standalone game. The ring holds 4096 numbers. Not in Shipping builds."),
		FConsoleCommandDelegate::CreateLambda(
			[]()
			{
				if (GText.bActive)
				{
					return;
				}
				GText = FTextRun();
				GText.bActive = true;
				UE_LOG(LogTemp, Display, TEXT("VAMOFTBENCH start: %d steps"), static_cast<int32>(UE_ARRAY_COUNT(TextSteps)));
				FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateStatic(&TickText), 0.f);
			}));
	// Spike S5: 2,000 bars on the crowd layout and 1,000 live damage numbers on the text layout, at the same time, for a GPU stat capture. It uses
	// the crowd and text state above, so it does not run with those benchmarks.
	constexpr int32 S5Bars = 2000;
	constexpr int32 S5Numbers = 1000;
	constexpr float S5WarmupSeconds = 3.f;
	constexpr double S5SettleSeconds = 3.0;
	constexpr double S5MeasureSeconds = 10.0;

	struct FS5Run
	{
		bool bActive = false;
		bool bMeasuring = false;
		bool bExiting = false;
		TWeakObjectPtr<UWorld> SpawnWorld;
		double PhaseStart = 0.0;
		int64 Frames = 0;
		double Seconds = 0.0;
		double BarSum = 0.0;
		double NumberSum = 0.0;
		int32 SavedMaxBars = 0;
		FExit Exit;
	};

	FS5Run GS5;

	bool TickS5(float DeltaSeconds)
	{
		if (GS5.bExiting)
		{
			const bool bKeepTicking = GS5.Exit.Tick();
			GS5.bActive = bKeepTicking;
			return bKeepTicking;
		}
		UWorld* World = FindGameWorld();
		UVA_SwarmOverheadSubsystem* Overhead = World ? World->GetSubsystem<UVA_SwarmOverheadSubsystem>() : nullptr;
		if (!Overhead || World->GetTimeSeconds() < S5WarmupSeconds)
		{
			// A host loads the lobby, then travels to the arena
			return true;
		}
		const double Now = FPlatformTime::Seconds();
		if (GS5.SpawnWorld.Get() != World)
		{
			GCrowd.Entities.Reset();
			if (!SpawnCrowd(*World, S5Bars))
			{
				return true;
			}
			GS5.SpawnWorld = World;
			GS5.bMeasuring = false;
			GS5.PhaseStart = Now;
		}

		FVector ViewLocation;
		FRotator ViewRotation;
		World->GetFirstPlayerController()->GetPlayerViewPoint(ViewLocation, ViewRotation);
		GText.SpawnCarry += static_cast<double>(S5Numbers) / TextLifetime * DeltaSeconds;
		const int32 SpawnCount = FMath::FloorToInt(GText.SpawnCarry);
		GText.SpawnCarry -= SpawnCount;
		for (int32 Index = 0; Index < SpawnCount; ++Index)
		{
			SpawnText(*Overhead, ViewLocation, ViewRotation);
		}

		if (!GS5.bMeasuring)
		{
			if (Now - GS5.PhaseStart >= S5SettleSeconds)
			{
				GS5.bMeasuring = true;
				GS5.PhaseStart = Now;
				CSV_EVENT_GLOBAL(TEXT("VAS5 begin"));
			}
			return true;
		}

		++GS5.Frames;
		GS5.Seconds += DeltaSeconds;
		GS5.BarSum += Overhead->GetLastBarCount();
		GS5.NumberSum += Overhead->GetLiveNumberCount();
		if (Now - GS5.PhaseStart < S5MeasureSeconds)
		{
			return true;
		}

		CSV_EVENT_GLOBAL(TEXT("VAS5 end"));
		const double Frames = FMath::Max<int64>(1, GS5.Frames);
		UE_LOG(LogTemp, Display, TEXT("VAS5 frames=%lld frame=%.2f ms bars=%.0f numbers=%.0f"), GS5.Frames, GS5.Seconds / Frames * 1000.0, GS5.BarSum / Frames,
			GS5.NumberSum / Frames);
		FScreenshotRequest::RequestScreenshot(TEXT("VAOverheadS5.png"), true, false);
		if (IConsoleVariable* MaxBars = MaxBarsVariable())
		{
			MaxBars->Set(GS5.SavedMaxBars, ECVF_SetByCode);
		}
		GS5.bExiting = true;
		return true;
	}

	FAutoConsoleCommand CmdRunS5(TEXT("VA.Overhead.RunS5"),
		TEXT("Spike S5: keeps 2000 bars and 1000 damage numbers on screen, measures for 10 s between the CSV events VAS5 begin and VAS5 end, logs ")
			TEXT("a VAS5 line, writes a screenshot, closes the CSV capture and quits a standalone game. Not in Shipping builds."),
		FConsoleCommandDelegate::CreateLambda(
			[]()
			{
				if (GS5.bActive || GCrowd.bActive || GText.bActive)
				{
					return;
				}
				GS5 = FS5Run();
				GS5.bActive = true;
				IConsoleVariable* MaxBars = MaxBarsVariable();
				GS5.SavedMaxBars = MaxBars ? MaxBars->GetInt() : 2048;
				if (MaxBars)
				{
					MaxBars->Set(FMath::Max(GS5.SavedMaxBars, S5Bars), ECVF_SetByCode);
				}
				GText = FTextRun();
				FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateStatic(&TickS5), 0.f);
			}));
} // namespace VA_SwarmOverheadBenchmark

#endif // !UE_BUILD_SHIPPING
