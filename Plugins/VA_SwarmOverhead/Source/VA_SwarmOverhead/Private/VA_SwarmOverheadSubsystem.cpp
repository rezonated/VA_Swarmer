// Copyright (c) 2026 Vanan Andreas.

#include "VA_SwarmOverheadSubsystem.h"

#include "Algo/Sort.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "SceneViewExtension.h"
#include "VA_SwarmBarSource.h"
#include "VA_SwarmOverheadStyleSet.h"
#include "VA_SwarmOverheadViewExtension.h"
#include "VA_SwarmPresentationSubsystem.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(VA_SwarmOverheadSubsystem)

namespace VA_SwarmOverheadSubsystem
{
	static int32 MaxBars = 2048;
	static FAutoConsoleVariableRef CVarMaxBars(
		TEXT("VA.Overhead.MaxBars"), MaxBars, TEXT("Most bars drawn in a frame. Past it, the fodder bars with the oldest hits are dropped first."));

	static float BarSeconds = 3.f;
	static FAutoConsoleVariableRef CVarBarSeconds(TEXT("VA.Overhead.BarSeconds"), BarSeconds, TEXT("Seconds a fodder or elite bar shows after a hit."));

	// Share of a number's lifetime spent fading out
	constexpr float NumberFadeShare = 0.3f;

	// sRGB values, because the draw happens after tonemapping
	FVector4f EncodeColor(const FLinearColor& Color)
	{
		const FColor Encoded = Color.ToFColorSRGB();
		return FVector4f(Encoded.R / 255.f, Encoded.G / 255.f, Encoded.B / 255.f, FMath::Clamp(Color.A, 0.f, 1.f));
	}
} // namespace VA_SwarmOverheadSubsystem

bool UVA_SwarmOverheadSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	return !IsRunningDedicatedServer() && Super::ShouldCreateSubsystem(Outer);
}

bool UVA_SwarmOverheadSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UVA_SwarmOverheadSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Presentation = Collection.InitializeDependency<UVA_SwarmPresentationSubsystem>();
	if (Presentation)
	{
		DamageNumbersHandle = Presentation->OnDamageNumbers.AddUObject(this, &UVA_SwarmOverheadSubsystem::HandleDamageNumbers);
	}
	StyleSet = GetDefault<UVA_SwarmOverheadSettings>()->StyleSet.LoadSynchronous();
	ViewExtension = FSceneViewExtensions::NewExtension<FVA_OverheadViewExtension>(GetWorld());
}

void UVA_SwarmOverheadSubsystem::Deinitialize()
{
	if (Presentation)
	{
		Presentation->OnDamageNumbers.Remove(DamageNumbersHandle);
	}
	ViewExtension.Reset();
	Super::Deinitialize();
}

TStatId UVA_SwarmOverheadSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UVA_SwarmOverheadSubsystem, STATGROUP_Tickables);
}

float UVA_SwarmOverheadSubsystem::GetBarSeconds()
{
	return VA_SwarmOverheadSubsystem::BarSeconds;
}

void UVA_SwarmOverheadSubsystem::AddNumber(const FVector3f& Position, uint32 Value, uint8 Style)
{
	using namespace VA_SwarmOverhead;
	FVA_OverheadNumberEntry Entry;
	Entry.Position = Position;
	Entry.SpawnTime = GetWorld()->GetTimeSeconds();
	const uint32 Packed = FMath::Min(Value, MaxNumberValue) | (FMath::Min<uint32>(Style, MaxNumberStyles - 1) << NumberValueBits);
	Entry.ValueAndStyle = static_cast<float>(Packed);
	Ring.Add(Entry);
}

void UVA_SwarmOverheadSubsystem::HandleDamageNumbers(TConstArrayView<FVA_SwarmDamageNumber> Numbers)
{
	// Number styles: 0 dealt, 1 heavy dealt, 2 taken
	for (const FVA_SwarmDamageNumber& Number : Numbers)
	{
		const uint8 Style = EnumHasAnyFlags(Number.Flags, EVA_SwarmDamageNumberFlags::Taken) ? 2
						  : EnumHasAnyFlags(Number.Flags, EVA_SwarmDamageNumberFlags::Heavy) ? 1
																							 : 0;
		AddNumber(Number.Position, static_cast<uint32>(FMath::Max(FMath::RoundToInt32(Number.Amount), 0)), Style);
	}
}

void UVA_SwarmOverheadSubsystem::Tick(float DeltaTime)
{
	const double StartSeconds = FPlatformTime::Seconds();
	if (!ViewExtension.IsValid())
	{
		return;
	}
	FVA_OverheadFrame& Frame = ViewExtension->BeginFrame();
	Frame.bStylesChanged = RefreshStyles(Frame.Styles);
	GatherBars(Frame.Bars, Frame.Labels);

	Ring.Expire(GetWorld()->GetTimeSeconds() - MaxNumberLifetime);
	Frame.NumNewRanges = Ring.GetDirtyRanges(Frame.NewRanges);
	Frame.NewNumbers.Reset();
	for (int32 RangeIndex = 0; RangeIndex < Frame.NumNewRanges; ++RangeIndex)
	{
		const FVA_SwarmOverheadNumberRing::FRange& Range = Frame.NewRanges[RangeIndex];
		for (int32 Slot = Range.Start; Slot < Range.Start + Range.Count; ++Slot)
		{
			Frame.NewNumbers.Add(Ring[Slot]);
		}
	}
	Ring.ClearDirty();
	Frame.NumLiveRanges = Ring.GetLiveRanges(Frame.LiveRanges);
	ViewExtension->SubmitFrame();

	LastBarCount = Frame.Bars.Num();
	LastCpuMs = (FPlatformTime::Seconds() - StartSeconds + GatherSeconds) * 1000.0;
	GatherSeconds = 0.0;
}

bool UVA_SwarmOverheadSubsystem::RefreshStyles(FVA_OverheadStyleConstants& OutStyles)
{
	using namespace VA_SwarmOverhead;
	const UVA_SwarmOverheadStyleSet* Set = StyleSet.Get();
	const uint32 Version = Set ? Set->GetVersion() : 0;
	if (bStylesUploaded && Set == UploadedStyleSet && Version == UploadedStyleVersion)
	{
		return false;
	}
	bStylesUploaded = true;
	UploadedStyleSet = Set;
	UploadedStyleVersion = Version;

	TArray<FVA_SwarmOverheadBarStyle> DefaultBars;
	TArray<FVA_SwarmOverheadNumberStyle> DefaultNumbers;
	if (!Set)
	{
		UVA_SwarmOverheadStyleSet::MakeDefaults(DefaultBars, DefaultNumbers);
	}
	const TArray<FVA_SwarmOverheadBarStyle>& Bars = Set ? Set->BarStyles : DefaultBars;
	const TArray<FVA_SwarmOverheadNumberStyle>& Numbers = Set ? Set->NumberStyles : DefaultNumbers;

	// A style index past the end of the set draws with the last style
	for (int32 Index = 0; Index < MaxBarStyles; ++Index)
	{
		const FVA_SwarmOverheadBarStyle Style = Bars.IsEmpty() ? FVA_SwarmOverheadBarStyle() : Bars[FMath::Min(Index, Bars.Num() - 1)];
		OutStyles.BarSize[Index] = FVector4f(Style.Size.X, Style.Size.Y, Style.PixelOffset, Style.AnchorHeight);
		OutStyles.BarFill[Index] = VA_SwarmOverheadSubsystem::EncodeColor(Style.Fill);
		OutStyles.BarDelayed[Index] = VA_SwarmOverheadSubsystem::EncodeColor(Style.DelayedFill);
		OutStyles.BarBack[Index] = VA_SwarmOverheadSubsystem::EncodeColor(Style.Background);
	}
	MaxNumberLifetime = 0.f;
	for (int32 Index = 0; Index < MaxNumberStyles; ++Index)
	{
		const FVA_SwarmOverheadNumberStyle Style = Numbers.IsEmpty() ? FVA_SwarmOverheadNumberStyle() : Numbers[FMath::Min(Index, Numbers.Num() - 1)];
		const float Lifetime = FMath::Max(Style.Lifetime, 0.05f);
		OutStyles.NumberSize[Index] = FVector4f(Style.DigitHeight, Style.RiseDistance, Lifetime, VA_SwarmOverheadSubsystem::NumberFadeShare);
		OutStyles.NumberColor[Index] = VA_SwarmOverheadSubsystem::EncodeColor(Style.Color);
		MaxNumberLifetime = FMath::Max(MaxNumberLifetime, Lifetime);
	}
	return true;
}

void UVA_SwarmOverheadSubsystem::GatherBars(TArray<FVA_OverheadBarInstance>& OutBars, TArray<FVA_OverheadLabelInstance>& OutLabels)
{
	OutBars.Reset();
	OutLabels.Reset();
	const int32 MaxBars = FMath::Max(VA_SwarmOverheadSubsystem::MaxBars, 0);
	if (Presentation)
	{
		const UWorld* World = GetWorld();
		const float Now = World ? static_cast<float>(World->GetTimeSeconds()) : 0.f;
		for (const IVA_SwarmBarSource* Source : Presentation->GetBarSources())
		{
			if (OutBars.Num() >= MaxBars)
			{
				break;
			}
			float HitTime = 0.f;
			if (Source->GetBarHitTime(HitTime) && Now - HitTime > VA_SwarmOverheadSubsystem::BarSeconds)
			{
				continue;
			}
			FVA_OverheadBarInstance& Bar = OutBars.AddDefaulted_GetRef();
			Bar.Anchor = FVector3f(Source->GetBarAnchor());
			Bar.Health = Source->GetBarHealth();
			Bar.DelayedHealth = Bar.Health;
			Bar.Style = Source->GetBarStyle();

			uint32 Current = 0;
			uint32 Max = 0;
			if (Source->GetBarNumbers(Current, Max))
			{
				FVA_OverheadLabelInstance& Label = OutLabels.AddDefaulted_GetRef();
				Label.Anchor = Bar.Anchor;
				Label.Current = static_cast<float>(FMath::Min(Current, VA_SwarmOverhead::MaxNumberValue));
				Label.Max = static_cast<float>(FMath::Min(Max, VA_SwarmOverhead::MaxNumberValue));
				Label.BarStyle = Bar.Style;
			}
		}
	}

	const int32 Room = MaxBars - OutBars.Num();
	if (FodderBars.Num() <= Room)
	{
		OutBars.Append(FodderBars);
		return;
	}
	if (Room <= 0)
	{
		return;
	}
	CapOrder.Reset();
	for (int32 Index = 0; Index < FodderBars.Num(); ++Index)
	{
		CapOrder.Add(Index);
	}
	Algo::Sort(CapOrder, [this](int32 A, int32 B) { return FodderHitTimes[A] > FodderHitTimes[B]; });
	for (int32 Order = 0; Order < Room; ++Order)
	{
		OutBars.Add(FodderBars[CapOrder[Order]]);
	}
}
