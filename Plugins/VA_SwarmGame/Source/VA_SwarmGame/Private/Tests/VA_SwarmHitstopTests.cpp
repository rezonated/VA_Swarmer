// Copyright (c) 2026 Vanan Andreas.

#include "Animation/AnimInstance.h"
#include "Animation/AnimSequence.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"
#include "VA_SwarmGameTestFlags.h"
#include "VA_SwarmHitstop.h"

#if WITH_DEV_AUTOMATION_TESTS

// Hitstop holds the pose but not the montage: after the same frames, a mesh with hitstop is at the same montage time as one without
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVA_SwarmHitstopMontageTimeTest, "VA_Swarm.Game.Hitstop.MontageTime", VA_SwarmGameTests::TestFlags)

bool FVA_SwarmHitstopMontageTimeTest::RunTest(const FString& Parameters)
{
	USkeletalMesh* MeshAsset = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple"));
	UAnimSequence* Sequence = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/Characters/Mannequins/Anims/Unarmed/MM_Idle.MM_Idle"));
	if (!TestNotNull(TEXT("mannequin mesh"), MeshAsset) || !TestNotNull(TEXT("idle sequence"), Sequence))
	{
		return false;
	}

	UWorld* World = UWorld::CreateWorld(EWorldType::GamePreview, false);
	FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::GamePreview);
	Context.SetCurrentWorld(World);
	World->InitializeActorsForPlay(FURL());
	World->BeginPlay();
	// Without a game mode the world does not start play by itself, and actors do not register their tick functions
	World->GetWorldSettings()->NotifyBeginPlay();

	auto MakeMesh = [World, MeshAsset](AActor*& OutActor)
	{
		OutActor = World->SpawnActor<AActor>();
		USkeletalMeshComponent* Mesh = NewObject<USkeletalMeshComponent>(OutActor);
		Mesh->SetSkeletalMesh(MeshAsset);
		Mesh->SetAnimInstanceClass(UAnimInstance::StaticClass());
		Mesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
		OutActor->SetRootComponent(Mesh);
		Mesh->RegisterComponent();
		return Mesh;
	};
	AActor* PlainActor = nullptr;
	AActor* HeldActor = nullptr;
	USkeletalMeshComponent* Plain = MakeMesh(PlainActor);
	USkeletalMeshComponent* Held = MakeMesh(HeldActor);
	UVA_SwarmHitstopComponent* Hitstop = NewObject<UVA_SwarmHitstopComponent>(HeldActor);
	Hitstop->RegisterComponent();

	UAnimMontage* PlainMontage = Plain->GetAnimInstance()->PlaySlotAnimationAsDynamicMontage(Sequence, TEXT("DefaultSlot"), 0.f, 0.f, 1.f, 100);
	UAnimMontage* HeldMontage = Held->GetAnimInstance()->PlaySlotAnimationAsDynamicMontage(Sequence, TEXT("DefaultSlot"), 0.f, 0.f, 1.f, 100);
	TestNotNull(TEXT("montages play"), PlainMontage);

	constexpr float DeltaTime = 1.f / 60.f;
	bool bMeshHeld = false;
	for (int32 Frame = 0; Frame < 30; ++Frame)
	{
		if (Frame == 5)
		{
			Hitstop->Start(*Held, nullptr, 0.06f);
		}
		// Tick functions and PoseTickedThisFrame count frames with GFrameCounter, which the engine loop advances
		++GFrameCounter;
		World->Tick(LEVELTICK_All, DeltaTime);
		bMeshHeld |= !Held->IsComponentTickEnabled();
	}

	const float PlainTime = Plain->GetAnimInstance()->Montage_GetPosition(PlainMontage);
	const float HeldTime = Held->GetAnimInstance()->Montage_GetPosition(HeldMontage);
	TestTrue(TEXT("the mesh tick was held"), bMeshHeld);
	TestFalse(TEXT("hitstop ended"), Hitstop->IsHolding());
	TestTrue(TEXT("montage time advanced"), PlainTime > 0.3f);
	TestEqual(TEXT("same montage time"), HeldTime, PlainTime, 0.001f);

	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}

// The camera boom stays where it was while the pawn moves during a hold, and returns to its attached offset after it, also when the pawn
// did not move
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVA_SwarmHitstopCameraBoomTest, "VA_Swarm.Game.Hitstop.CameraBoom", VA_SwarmGameTests::TestFlags)

bool FVA_SwarmHitstopCameraBoomTest::RunTest(const FString& Parameters)
{
	USkeletalMesh* MeshAsset = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple"));
	if (!TestNotNull(TEXT("mannequin mesh"), MeshAsset))
	{
		return false;
	}

	UWorld* World = UWorld::CreateWorld(EWorldType::GamePreview, false);
	FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::GamePreview);
	Context.SetCurrentWorld(World);
	World->InitializeActorsForPlay(FURL());
	World->BeginPlay();
	World->GetWorldSettings()->NotifyBeginPlay();

	AActor* Actor = World->SpawnActor<AActor>();
	USkeletalMeshComponent* Mesh = NewObject<USkeletalMeshComponent>(Actor);
	Mesh->SetSkeletalMesh(MeshAsset);
	Actor->SetRootComponent(Mesh);
	Mesh->RegisterComponent();
	USceneComponent* Boom = NewObject<USceneComponent>(Actor);
	Boom->SetupAttachment(Mesh);
	Boom->SetRelativeLocation(FVector(0.0, 0.0, 50.0));
	Boom->RegisterComponent();
	UVA_SwarmHitstopComponent* Hitstop = NewObject<UVA_SwarmHitstopComponent>(Actor);
	Hitstop->RegisterComponent();
	Actor->SetActorLocation(FVector(1000.0, 2000.0, 0.0));

	constexpr float DeltaTime = 1.f / 60.f;
	auto TickUntilReleased = [World, Hitstop]()
	{
		for (int32 Frame = 0; Frame < 30 && Hitstop->IsHolding(); ++Frame)
		{
			++GFrameCounter;
			World->Tick(LEVELTICK_All, DeltaTime);
		}
	};

	Hitstop->Start(*Mesh, Boom, 0.06f);
	Actor->SetActorLocation(FVector(1300.0, 2000.0, 0.0));
	TestEqual(TEXT("the boom holds its world location"), Boom->GetComponentLocation(), FVector(1000.0, 2000.0, 50.0));
	TickUntilReleased();
	TestFalse(TEXT("hitstop ended"), Hitstop->IsHolding());
	TestEqual(TEXT("the boom follows again"), Boom->GetComponentLocation(), FVector(1300.0, 2000.0, 50.0));

	Hitstop->Start(*Mesh, Boom, 0.06f);
	TestEqual(TEXT("a hold without a move keeps the boom in place"), Boom->GetComponentLocation(), FVector(1300.0, 2000.0, 50.0));
	TickUntilReleased();
	TestEqual(TEXT("the boom is back at its offset"), Boom->GetRelativeLocation(), FVector(0.0, 0.0, 50.0));
	Actor->SetActorLocation(FVector(1500.0, 2000.0, 0.0));
	TestEqual(TEXT("the boom follows after a hold without a move"), Boom->GetComponentLocation(), FVector(1500.0, 2000.0, 50.0));

	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}

#endif
