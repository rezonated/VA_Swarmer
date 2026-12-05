// Copyright (c) 2026 Vanan Andreas.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "VA_SwarmOverheadNumberRing.h"
#include "VA_SwarmOverheadTypes.h"
#include "VA_SwarmOverheadSubsystem.generated.h"

class FVA_OverheadViewExtension;
class UVA_SwarmOverheadStyleSet;
class UVA_SwarmPresentationSubsystem;
struct FVA_SwarmDamageNumber;

// Collects the bars and damage numbers on the game thread each frame and hands them to the view extension, which draws them after
// tonemapping. Game and Play In Editor worlds only, not on a dedicated server.
UCLASS()
class UVA_SwarmOverheadSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	// Value stops at VA_SwarmOverhead::MaxNumberValue
	void AddNumber(const FVector3f& Position, uint32 Value, uint8 Style);

	// The gather processor rewrites both each frame: one bar and its hit time per fodder with a visible bar
	TArray<FVA_OverheadBarInstance>& GetFodderBars() { return FodderBars; }
	TArray<float>& GetFodderHitTimes() { return FodderHitTimes; }
	void AddGatherTime(double Seconds) { GatherSeconds += Seconds; }

	// Seconds a fodder or elite bar shows after a hit (VA.Overhead.BarSeconds)
	static float GetBarSeconds();

	// For the benchmark: CPU time of the last gather and tick, and the bars drawn
	double GetLastCpuMs() const { return LastCpuMs; }
	int32 GetLastBarCount() const { return LastBarCount; }
	int32 GetLiveNumberCount() const { return Ring.GetLiveCount(); }

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	void HandleDamageNumbers(TConstArrayView<FVA_SwarmDamageNumber> Numbers);
	bool RefreshStyles(FVA_OverheadStyleConstants& OutStyles);
	void GatherBars(TArray<FVA_OverheadBarInstance>& OutBars, TArray<FVA_OverheadLabelInstance>& OutLabels);

	TSharedPtr<FVA_OverheadViewExtension, ESPMode::ThreadSafe> ViewExtension;

	UPROPERTY(Transient)
	TObjectPtr<UVA_SwarmOverheadStyleSet> StyleSet;

	UPROPERTY(Transient)
	TObjectPtr<UVA_SwarmPresentationSubsystem> Presentation;

	FDelegateHandle DamageNumbersHandle;
	FVA_SwarmOverheadNumberRing Ring;
	TArray<FVA_OverheadBarInstance> FodderBars;
	TArray<float> FodderHitTimes;

	// Fodder bar indices by newest hit, used only when the bars pass VA.Overhead.MaxBars
	TArray<int32> CapOrder;

	// The longest number lifetime in the styles, which is when the ring drops an entry
	float MaxNumberLifetime = 1.f;
	bool bStylesUploaded = false;
	const UVA_SwarmOverheadStyleSet* UploadedStyleSet = nullptr;
	uint32 UploadedStyleVersion = 0;

	double GatherSeconds = 0.0;
	double LastCpuMs = 0.0;
	int32 LastBarCount = 0;
};
