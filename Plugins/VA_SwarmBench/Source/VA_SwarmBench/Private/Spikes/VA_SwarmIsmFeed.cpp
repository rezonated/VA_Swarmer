// Copyright (c) 2026 Vanan Andreas.

#include "Spikes/VA_SwarmIsmFeed.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInterface.h"
#include "NiagaraComponent.h"
#include "VA_SwarmHordeSubsystem.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(VA_SwarmIsmFeed)

DEFINE_LOG_CATEGORY_STATIC(LogVA_SwarmIsmFeed, Log, All);

namespace VA_SwarmIsmFeed
{
	TAutoConsoleVariable<int32> CVarRenderer(TEXT("VA.Swarm.Renderer"), 0,
		TEXT("Fodder renderer for spike S4: 0 Niagara with vertex animation textures, 1 an instanced static mesh with vertex animation textures"));

	/** Tools/Editor/make_fodder_vat.py makes the mesh and the material, which reads the clip from per-instance custom data */
	const TCHAR* const MeshPath = TEXT("/Game/Swarm/Characters/Fodder/SM_Fodder.SM_Fodder");
	const TCHAR* const MaterialPath = TEXT("/Game/Swarm/Characters/Fodder/MI_Fodder_Red_Ism.MI_Fodder_Red_Ism");

	constexpr int32 NumCustomFloats = 2;
} // namespace VA_SwarmIsmFeed

bool UVA_SwarmIsmFeed::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UVA_SwarmIsmFeed::Deinitialize()
{
	DestroyInstances();
	Super::Deinitialize();
}

TStatId UVA_SwarmIsmFeed::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UVA_SwarmIsmFeed, STATGROUP_Tickables);
}

bool UVA_SwarmIsmFeed::CreateInstances()
{
	UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, VA_SwarmIsmFeed::MeshPath, nullptr, LOAD_NoWarn | LOAD_Quiet);
	UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr, VA_SwarmIsmFeed::MaterialPath, nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Mesh || !Material)
	{
		if (!bWarnedMissingAssets)
		{
			bWarnedMissingAssets = true;
			UE_LOG(LogVA_SwarmIsmFeed, Warning, TEXT("VA.Swarm.Renderer 1 needs %s and %s"), VA_SwarmIsmFeed::MeshPath, VA_SwarmIsmFeed::MaterialPath);
		}
		return false;
	}

	FActorSpawnParameters Params;
	Params.ObjectFlags |= RF_Transient;
	Holder = GetWorld()->SpawnActor<AActor>(Params);
	Instances = NewObject<UInstancedStaticMeshComponent>(Holder);
	Instances->SetMobility(EComponentMobility::Movable);
	Instances->SetStaticMesh(Mesh);
	Instances->SetMaterial(0, Material);
	Instances->SetNumCustomDataFloats(VA_SwarmIsmFeed::NumCustomFloats);
	Instances->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Instances->SetCanEverAffectNavigation(false);
	Instances->SetCastShadow(false);
	Holder->SetRootComponent(Instances);
	Instances->RegisterComponent();
	UE_LOG(LogVA_SwarmIsmFeed, Display, TEXT("Fodder drawn by instanced static mesh"));
	return true;
}

void UVA_SwarmIsmFeed::DestroyInstances()
{
	if (Holder)
	{
		Holder->Destroy();
	}
	Holder = nullptr;
	Instances = nullptr;
}

void UVA_SwarmIsmFeed::Tick(float DeltaTime)
{
	UVA_SwarmHordeSubsystem* Horde = GetWorld()->GetSubsystem<UVA_SwarmHordeSubsystem>();
	UNiagaraComponent* Niagara = Horde ? Horde->GetFodderNiagara() : nullptr;
	if (VA_SwarmIsmFeed::CVarRenderer.GetValueOnGameThread() != 1)
	{
		if (Instances)
		{
			DestroyInstances();
			if (Niagara)
			{
				Niagara->Activate(true);
			}
			UE_LOG(LogVA_SwarmIsmFeed, Display, TEXT("Fodder drawn by Niagara"));
		}
		return;
	}
	if (!Niagara || (!Instances && !CreateInstances()))
	{
		return;
	}
	// The render feed processor still fills the feed while the system is inactive
	if (Niagara->IsActive())
	{
		Niagara->DeactivateImmediate();
	}

	const FVA_SwarmRenderFeedView Feed = Horde->GetRenderFeed();
	const int32 Num = Feed.Positions.Num();
	Transforms.SetNumUninitialized(Num);
	CustomData.SetNumUninitialized(Num * VA_SwarmIsmFeed::NumCustomFloats);
	for (int32 Index = 0; Index < Num; ++Index)
	{
		Transforms[Index] = FTransform(FRotator(0.0, Feed.Yaws[Index], 0.0), FVector(Feed.Positions[Index]));
		CustomData[Index * 2] = static_cast<float>(Feed.Clips[Index]);
		CustomData[Index * 2 + 1] = Feed.ClipStarts[Index];
	}

	const int32 Have = Instances->GetInstanceCount();
	if (Num < Have)
	{
		Removed.Reset();
		for (int32 Index = Have - 1; Index >= Num; --Index)
		{
			Removed.Add(Index);
		}
		Instances->RemoveInstances(Removed, true);
	}
	else if (Num > Have)
	{
		Added.Reset();
		Added.Append(Transforms.GetData() + Have, Num - Have);
		Instances->AddInstances(Added, false, false, false);
	}
	if (Num > 0)
	{
		Instances->BatchUpdateInstancesTransforms(0, TArrayView<const FTransform>(Transforms), false, false, true);
		Instances->SetCustomData(0, Num - 1, CustomData, true);
	}
}
