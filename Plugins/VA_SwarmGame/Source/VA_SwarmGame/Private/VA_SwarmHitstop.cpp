// Copyright (c) 2026 Vanan Andreas.

#include "VA_SwarmHitstop.h"

#include "Components/SkeletalMeshComponent.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(VA_SwarmHitstop)

UVA_SwarmHitstopComponent::UVA_SwarmHitstopComponent()
{
	// After the movement component, which ticks the pose itself while root motion plays
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

void UVA_SwarmHitstopComponent::Start(USkeletalMeshComponent& Mesh, USceneComponent* CameraBoom, float Seconds)
{
	if (Seconds <= 0.f)
	{
		return;
	}
	if (!IsHolding())
	{
		HeldMesh = &Mesh;
		Mesh.SetComponentTickEnabled(false);
		if (CameraBoom)
		{
			HeldBoom = CameraBoom;
			BoomRelativeLocation = CameraBoom->GetRelativeLocation();
			// An absolute component's relative location is its world location. Written directly, because SetWorldLocation sees a zero move
			// here and keeps the attached offset, which then reads as a world location near the origin.
			CameraBoom->SetRelativeLocation_Direct(CameraBoom->GetComponentLocation());
			CameraBoom->SetUsingAbsoluteLocation(true);
			CameraBoom->UpdateComponentToWorld();
		}
		SetComponentTickEnabled(true);
	}
	Remaining = FMath::Max(Remaining, Seconds);
}

void UVA_SwarmHitstopComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	USkeletalMeshComponent* Mesh = HeldMesh.Get();
	if (Mesh && !Mesh->PoseTickedThisFrame())
	{
		Mesh->TickPose(DeltaTime, false);
	}
	Remaining -= DeltaTime;
	if (Remaining <= 0.f || !Mesh)
	{
		Release();
	}
}

void UVA_SwarmHitstopComponent::Release()
{
	Remaining = 0.f;
	if (USkeletalMeshComponent* Mesh = HeldMesh.Get())
	{
		Mesh->SetComponentTickEnabled(true);
	}
	if (USceneComponent* Boom = HeldBoom.Get())
	{
		// Written directly for the same reason as in Start: when the pawn has not moved, SetRelativeLocation sees a zero move
		Boom->SetRelativeLocation_Direct(BoomRelativeLocation);
		Boom->SetUsingAbsoluteLocation(false);
		Boom->UpdateComponentToWorld();
	}
	HeldMesh.Reset();
	HeldBoom.Reset();
	SetComponentTickEnabled(false);
}
