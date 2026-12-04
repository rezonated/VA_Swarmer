// Copyright (c) 2026 Vanan Andreas.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"

#include "VA_SwarmIsmFeed.generated.h"

class UInstancedStaticMeshComponent;

// Spike S4's other renderer: fodder drawn by one instanced static mesh component with vertex animation textures. VA.Swarm.Renderer 1 stops the
// Niagara fodder system and copies the horde's render feed into the instances each frame, with the clip value and clip start time as two custom data
// floats. VA.Swarm.Renderer 0 returns to Niagara. It moves into VA_SwarmHorde only if S4 picks it.
UCLASS()
class UVA_SwarmIsmFeed : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

private:
	bool CreateInstances();
	void DestroyInstances();

	UPROPERTY(Transient)
	TObjectPtr<AActor> Holder;

	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> Instances;

	/** Reused every frame */
	TArray<FTransform> Transforms;
	TArray<FTransform> Added;
	TArray<float> CustomData;
	TArray<int32> Removed;

	bool bWarnedMissingAssets = false;
};
