// Copyright (c) 2026 Vanan Andreas.

#include "VA_SwarmBlobShadow.h"

#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Character.h"
#include "HAL/IConsoleManager.h"
#include "VA_SwarmGameSettings.h"

namespace VA_SwarmBlobShadow
{
	// The scale of NS_Fodder's blob renderer. An elite's actor scale applies on top.
	constexpr double Scale = 0.9;
	// Height above the capsule bottom, so the floor does not hide the disc
	constexpr double FloorOffset = 1.0;

	UStaticMeshComponent* Add(ACharacter& Character)
	{
		static const IConsoleVariable* ShadowQuality = IConsoleManager::Get().FindConsoleVariable(TEXT("r.ShadowQuality"));
		if (Character.GetNetMode() == NM_DedicatedServer || !ShadowQuality || ShadowQuality->GetInt() > 0)
		{
			return nullptr;
		}
		UStaticMesh* Mesh = UVA_SwarmGameSettings::Get().BlobShadowMesh.LoadSynchronous();
		if (!Mesh)
		{
			return nullptr;
		}
		UCapsuleComponent* Capsule = Character.GetCapsuleComponent();
		UStaticMeshComponent* Blob = NewObject<UStaticMeshComponent>(&Character, TEXT("BlobShadow"));
		Blob->SetStaticMesh(Mesh);
		Blob->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Blob->SetCastShadow(false);
		Blob->SetReceivesDecals(false);
		Blob->SetCanEverAffectNavigation(false);
		Blob->SetupAttachment(Capsule);
		Blob->SetRelativeLocation(FVector(0.0, 0.0, FloorOffset - Capsule->GetUnscaledCapsuleHalfHeight()));
		Blob->SetRelativeScale3D(FVector(Scale, Scale, 1.0));
		Blob->RegisterComponent();
		return Blob;
	}
} // namespace VA_SwarmBlobShadow
