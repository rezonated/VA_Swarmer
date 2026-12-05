// Copyright (c) 2026 Vanan Andreas.

#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"
#include "VA_SwarmCharacter.h"
#include "VA_SwarmGameSettings.h"
#include "VA_SwarmGameTestFlags.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVA_SwarmHitReactTest, "VA_Swarm.Game.HitReact.Directions", VA_SwarmGameTests::TestFlags)

bool FVA_SwarmHitReactTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("front"), AVA_SwarmCharacter::HitReactIndex(0.0), 0);
	TestEqual(TEXT("front right is front"), AVA_SwarmCharacter::HitReactIndex(44.0), 0);
	TestEqual(TEXT("right"), AVA_SwarmCharacter::HitReactIndex(90.0), 1);
	TestEqual(TEXT("back from the right"), AVA_SwarmCharacter::HitReactIndex(180.0), 2);
	TestEqual(TEXT("back from the left"), AVA_SwarmCharacter::HitReactIndex(-150.0), 2);
	TestEqual(TEXT("left"), AVA_SwarmCharacter::HitReactIndex(-90.0), 3);

	// Additive montages add the flinch to the current pose, so a swing keeps playing under it
	const TArray<TSoftObjectPtr<UAnimMontage>>& Montages = UVA_SwarmGameSettings::Get().HitReactMontages;
	TestEqual(TEXT("a montage per side"), Montages.Num(), 4);
	for (const TSoftObjectPtr<UAnimMontage>& Soft : Montages)
	{
		const UAnimMontage* Montage = Soft.LoadSynchronous();
		if (TestNotNull(*FString::Printf(TEXT("%s loads"), *Soft.ToString()), Montage))
		{
			TestTrue(*FString::Printf(TEXT("%s is additive"), *Soft.ToString()), Montage->IsValidAdditive());
			TestFalse(*FString::Printf(TEXT("%s has no root motion"), *Soft.ToString()), Montage->HasRootMotion());
		}
	}
	return true;
}

// A flinch during a swing plays on top of it: the swing montage stays active. A second hit during the flinch does not restart it.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVA_SwarmHitReactKeepsSwingTest, "VA_Swarm.Game.HitReact.KeepsSwing", VA_SwarmGameTests::TestFlags)

bool FVA_SwarmHitReactKeepsSwingTest::RunTest(const FString& Parameters)
{
	UClass* PlayerClass = UVA_SwarmGameSettings::Get().PlayerCharacterClass.LoadSynchronous();
	UAnimMontage* Swing = LoadObject<UAnimMontage>(nullptr, TEXT("/Game/Swarm/Combo/AM_Baton_Light1.AM_Baton_Light1"));
	UAnimMontage* FromFront = UVA_SwarmGameSettings::Get().HitReactMontages[0].LoadSynchronous();
	if (!TestNotNull(TEXT("player class"), PlayerClass) || !TestNotNull(TEXT("swing montage"), Swing) || !TestNotNull(TEXT("flinch"), FromFront))
	{
		return false;
	}

	UWorld* World = UWorld::CreateWorld(EWorldType::GamePreview, false);
	FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::GamePreview);
	Context.SetCurrentWorld(World);
	World->InitializeActorsForPlay(FURL());
	World->BeginPlay();
	World->GetWorldSettings()->NotifyBeginPlay();

	AVA_SwarmCharacter* Character = World->SpawnActor<AVA_SwarmCharacter>(PlayerClass);
	UAnimInstance* Anim = Character->GetMesh()->GetAnimInstance();
	if (TestNotNull(TEXT("anim instance"), Anim))
	{
		Anim->Montage_Play(Swing);
		Character->ReactToHit(Character->GetActorLocation() + Character->GetActorForwardVector() * 100.0);
		TestTrue(TEXT("the flinch plays"), Anim->Montage_IsActive(FromFront));
		TestTrue(TEXT("the swing keeps playing"), Anim->Montage_IsActive(Swing));

		const float Position = Anim->Montage_GetPosition(FromFront);
		World->Tick(LEVELTICK_All, 0.1f);
		Character->ReactToHit(Character->GetActorLocation() + Character->GetActorForwardVector() * 100.0);
		TestTrue(TEXT("a second hit does not restart the flinch"), Anim->Montage_GetPosition(FromFront) > Position);
	}

	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}

#endif
