// Copyright (c) 2026 Vanan Andreas.

#include "AbilitySystemComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Elites/VA_SwarmElite.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GAS/VA_SwarmAttributeSets.h"
#include "GameFramework/WorldSettings.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "VA_SwarmCharacter.h"
#include "VA_SwarmGameSettings.h"
#include "VA_SwarmGameTestFlags.h"

#if WITH_DEV_AUTOMATION_TESTS

// An elite that loses health shows the hit flash overlay for HitFlashSeconds. Activation and healing do not flash. After a local hit
// flash, the same hit's health change arriving from the host does not flash again. The bar shows from the first health loss.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVA_SwarmEliteHitFlashTest, "VA_Swarm.Game.Elite.HitFlash", VA_SwarmGameTests::TestFlags)

bool FVA_SwarmEliteHitFlashTest::RunTest(const FString& Parameters)
{
	const UVA_SwarmGameSettings& Settings = UVA_SwarmGameSettings::Get();
	UMaterialInterface* Flash = Settings.HitFlashMaterial.LoadSynchronous();
	if (!TestNotNull(TEXT("hit flash material"), Flash))
	{
		return false;
	}

	UWorld* World = UWorld::CreateWorld(EWorldType::GamePreview, false);
	FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::GamePreview);
	Context.SetCurrentWorld(World);
	World->InitializeActorsForPlay(FURL());
	World->BeginPlay();
	World->GetWorldSettings()->NotifyBeginPlay();

	AVA_SwarmElite* Elite = World->SpawnActor<AVA_SwarmElite>();
	Elite->Activate(FVector::ZeroVector);
	const USkeletalMeshComponent* Mesh = Elite->GetMesh();
	UAbilitySystemComponent* AbilitySystem = Elite->GetAbilitySystemComponent();
	TestNull(TEXT("no flash after activation"), Mesh->GetOverlayMaterial());
	float BarHitTime = 0.f;
	TestTrue(TEXT("the elite bar shows after hits only"), Elite->GetBarHitTime(BarHitTime));
	TestTrue(TEXT("no bar after activation"), World->GetTimeSeconds() - BarHitTime > 1000.f);

	AbilitySystem->SetNumericAttributeBase(UVA_SwarmHealthSet::GetHealthAttribute(), Settings.EliteHealth - 100.f);
	TestEqual(TEXT("flash after a health loss"), Mesh->GetOverlayMaterial(), Flash);
	Elite->GetBarHitTime(BarHitTime);
	TestEqual(TEXT("bar from the health loss"), BarHitTime, static_cast<float>(World->GetTimeSeconds()));

	constexpr float DeltaTime = 1.f / 60.f;
	for (float Elapsed = 0.f; Elapsed < Settings.HitFlashSeconds + 0.05f; Elapsed += DeltaTime)
	{
		++GFrameCounter;
		World->Tick(LEVELTICK_All, DeltaTime);
	}
	TestNull(TEXT("flash ends"), Mesh->GetOverlayMaterial());

	AbilitySystem->SetNumericAttributeBase(UVA_SwarmHealthSet::GetHealthAttribute(), Settings.EliteHealth);
	TestNull(TEXT("no flash on a heal"), Mesh->GetOverlayMaterial());

	Elite->FlashLocalHit();
	TestEqual(TEXT("flash at a local hit"), Mesh->GetOverlayMaterial(), Flash);
	for (float Elapsed = 0.f; Elapsed < Settings.HitFlashSeconds + 0.05f; Elapsed += DeltaTime)
	{
		++GFrameCounter;
		World->Tick(LEVELTICK_All, DeltaTime);
	}
	AbilitySystem->SetNumericAttributeBase(UVA_SwarmHealthSet::GetHealthAttribute(), Settings.EliteHealth - 100.f);
	TestNull(TEXT("no second flash when the local hit's health change arrives"), Mesh->GetOverlayMaterial());

	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}

// Players block elites with their capsules only. The animated mesh and ragdolls must not push an elite, or its movement launches it.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVA_SwarmEliteCollisionTest, "VA_Swarm.Game.Elite.Collision", VA_SwarmGameTests::TestFlags)

bool FVA_SwarmEliteCollisionTest::RunTest(const FString& Parameters)
{
	const UVA_SwarmGameSettings& Settings = UVA_SwarmGameSettings::Get();
	const UClass* PlayerClass = Settings.PlayerCharacterClass.LoadSynchronous();
	const UClass* EliteClass = Settings.EliteClass.LoadSynchronous();
	if (!TestNotNull(TEXT("player class"), PlayerClass) || !TestNotNull(TEXT("elite class"), EliteClass))
	{
		return false;
	}
	const ACharacter* Player = PlayerClass->GetDefaultObject<ACharacter>();
	const ACharacter* Elite = EliteClass->GetDefaultObject<ACharacter>();
	TestEqual(TEXT("player capsule blocks elites"), Player->GetCapsuleComponent()->GetCollisionResponseToChannel(AVA_SwarmElite::CollisionChannel), ECR_Block);
	TestEqual(TEXT("player mesh ignores elites"), Player->GetMesh()->GetCollisionResponseToChannel(AVA_SwarmElite::CollisionChannel), ECR_Ignore);
	TestEqual(TEXT("elite capsule blocks pawns"), Elite->GetCapsuleComponent()->GetCollisionResponseToChannel(ECC_Pawn), ECR_Block);
	TestEqual(TEXT("elite capsule ignores ragdolls"), Elite->GetCapsuleComponent()->GetCollisionResponseToChannel(ECC_PhysicsBody), ECR_Ignore);
	return true;
}

#endif
