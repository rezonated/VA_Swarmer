// Copyright (c) 2026 Vanan Andreas.

#pragma once

#include "Components/ActorComponent.h"
#include "CoreMinimal.h"
#include "VA_SwarmHitstop.generated.h"

class USceneComponent;
class USkeletalMeshComponent;

// Attacker hitstop. For the hitstop time the mesh's own tick is off, so its pose is not evaluated and stays where it was, while this
// component advances its animation every frame the movement component did not. Montage time, root motion and the trace windows keep going,
// so the swing stays aligned with the host's copy. The camera boom holds its world position for the same time.
UCLASS(ClassGroup = (VA_Swarm))
class UVA_SwarmHitstopComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UVA_SwarmHitstopComponent();

	void Start(USkeletalMeshComponent& Mesh, USceneComponent* CameraBoom, float Seconds);
	bool IsHolding() const { return Remaining > 0.f; }

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	void Release();

	TWeakObjectPtr<USkeletalMeshComponent> HeldMesh;
	TWeakObjectPtr<USceneComponent> HeldBoom;
	FVector BoomRelativeLocation = FVector::ZeroVector;
	float Remaining = 0.f;
};
