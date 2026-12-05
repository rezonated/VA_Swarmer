// Copyright (c) 2026 Vanan Andreas.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "VA_SwarmGameSettings.generated.h"

class AVA_SwarmCharacter;
class AVA_SwarmElite;
class UAnimMontage;
class UMaterialInterface;
class UNiagaraSystem;
class UStaticMesh;
class UInputAction;
class UInputMappingContext;
class UUserWidget;

// Game tuning and content references, in Game config. Distances in cm, times in seconds.
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "VA Swarm Game"))
class VA_SWARMGAME_API UVA_SwarmGameSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	static const UVA_SwarmGameSettings& Get() { return *GetDefault<UVA_SwarmGameSettings>(); }

	UPROPERTY(Config, EditAnywhere, Category = "Players")
	float PlayerHealth = 1000.f;

	UPROPERTY(Config, EditAnywhere, Category = "Players")
	int32 MaxPlayers = 4;

	UPROPERTY(Config, EditAnywhere, Category = "Players")
	float RespawnSeconds = 15.f;

	// A respawn lands on a walkable cell this close to a living teammate
	UPROPERTY(Config, EditAnywhere, Category = "Players")
	float RespawnRadius = 300.f;

	UPROPERTY(Config, EditAnywhere, Category = "Players")
	float SpawnProtectionSeconds = 3.f;

	// A dead player's ragdoll stays this long
	UPROPERTY(Config, EditAnywhere, Category = "Players")
	float PlayerBodySeconds = 5.f;

	UPROPERTY(Config, EditAnywhere, Category = "Dash")
	float DashDistance = 600.f;

	UPROPERTY(Config, EditAnywhere, Category = "Dash")
	float DashSeconds = 0.25f;

	UPROPERTY(Config, EditAnywhere, Category = "Dash")
	float DashCooldown = 1.5f;

	UPROPERTY(Config, EditAnywhere, Category = "Dash")
	float DashInvulnerableSeconds = 0.3f;

	// Player flinch montages by the side a hit comes from: front, right, back, left. They are additive.
	UPROPERTY(Config, EditAnywhere, Category = "Players")
	TArray<TSoftObjectPtr<UAnimMontage>> HitReactMontages;

	// Dash montages by direction from the facing: forward first, then clockwise in 45 degree steps (F, FR, R, BR, B, BL, L, FL)
	UPROPERTY(Config, EditAnywhere, Category = "Dash")
	TArray<TSoftObjectPtr<UAnimMontage>> DashMontages;

	// Camera arm length range for the mouse wheel zoom, and the change per wheel notch
	UPROPERTY(Config, EditAnywhere, Category = "Camera")
	float CameraZoomMin = 800.f;

	UPROPERTY(Config, EditAnywhere, Category = "Camera")
	float CameraZoomMax = 2400.f;

	UPROPERTY(Config, EditAnywhere, Category = "Camera")
	float CameraZoomStep = 150.f;

	// Percent of the killer's max health
	UPROPERTY(Config, EditAnywhere, Category = "Heals")
	float FodderKillHealPercent = 0.5f;

	UPROPERTY(Config, EditAnywhere, Category = "Heals")
	float EliteKillHealPercent = 10.f;

	UPROPERTY(Config, EditAnywhere, Category = "Fodder")
	float FodderAttackDamage = 25.f;

	UPROPERTY(Config, EditAnywhere, Category = "Elites")
	float EliteHealth = 2000.f;

	UPROPERTY(Config, EditAnywhere, Category = "Elites")
	float EliteScale = 1.75f;

	UPROPERTY(Config, EditAnywhere, Category = "Elites")
	float EliteSpeed = 300.f;

	UPROPERTY(Config, EditAnywhere, Category = "Elites")
	float EliteTelegraphSeconds = 1.f;

	UPROPERTY(Config, EditAnywhere, Category = "Elites")
	float SlamDamage = 150.f;

	UPROPERTY(Config, EditAnywhere, Category = "Elites")
	float SlamRadius = 400.f;

	// An elite this close to its player starts a slam
	UPROPERTY(Config, EditAnywhere, Category = "Elites")
	float SlamStartDistance = 350.f;

	UPROPERTY(Config, EditAnywhere, Category = "Elites")
	float SlamCooldown = 4.f;

	// Elites alive at once for each living player
	UPROPERTY(Config, EditAnywhere, Category = "Elites")
	int32 ElitesPerPlayer = 1;

	UPROPERTY(Config, EditAnywhere, Category = "Elites")
	float EliteSpawnInterval = 20.f;

	UPROPERTY(Config, EditAnywhere, Category = "Elites")
	int32 ElitePoolSize = 8;

	UPROPERTY(Config, EditAnywhere, Category = "Elites")
	float EliteRagdollSeconds = 4.f;

	// Speed in cm/s the killing hit gives the ragdoll
	UPROPERTY(Config, EditAnywhere, Category = "Elites")
	float EliteDeathImpulse = 600.f;

	UPROPERTY(Config, EditAnywhere, Category = "Presentation")
	float BarSeconds = 3.f;

	UPROPERTY(Config, EditAnywhere, Category = "Presentation")
	int32 DamageNumbersPerRpc = 64;

	UPROPERTY(Config, EditAnywhere, Category = "Presentation")
	float HitstopSeconds = 0.06f;

	// An elite shows HitFlashMaterial this long after losing health. FLASH_SECONDS in make_fodder_vat.py is the fodder's.
	UPROPERTY(Config, EditAnywhere, Category = "Presentation")
	float HitFlashSeconds = 0.12f;

	// Damage numbers show this far above the arena floor
	UPROPERTY(Config, EditAnywhere, Category = "Presentation")
	float DamageNumberHeight = 200.f;

	UPROPERTY(Config, EditAnywhere, Category = "Content")
	TSoftClassPtr<AVA_SwarmCharacter> PlayerCharacterClass;

	UPROPERTY(Config, EditAnywhere, Category = "Content")
	TSoftClassPtr<AVA_SwarmElite> EliteClass;

	// Decal for the slam telegraph, sized to the slam radius
	UPROPERTY(Config, EditAnywhere, Category = "Content")
	TSoftObjectPtr<UMaterialInterface> TelegraphDecal;

	// Overlay material an elite shows when it loses health
	UPROPERTY(Config, EditAnywhere, Category = "Content")
	TSoftObjectPtr<UMaterialInterface> HitFlashMaterial;

	// Ribbon of the sword swish and the dash swoosh. AVA_SwarmCharacter sets each one's width, lifetime and color.
	UPROPERTY(Config, EditAnywhere, Category = "Content")
	TSoftObjectPtr<UNiagaraSystem> TrailSystem;

	// Disc under each player and elite when dynamic shadows are off (VA_SwarmBlobShadow.h)
	UPROPERTY(Config, EditAnywhere, Category = "Content")
	TSoftObjectPtr<UStaticMesh> BlobShadowMesh;

	// Widgets that AVA_SwarmHUD shows. VA_SwarmWidgetNames lists the widget names each one needs.
	UPROPERTY(Config, EditAnywhere, Category = "Content")
	TSoftClassPtr<UUserWidget> LobbyWidget;

	UPROPERTY(Config, EditAnywhere, Category = "Content")
	TSoftClassPtr<UUserWidget> HudWidget;

	UPROPERTY(Config, EditAnywhere, Category = "Content")
	TSoftClassPtr<UUserWidget> GameOverWidget;

	UPROPERTY(Config, EditAnywhere, Category = "Content")
	TSoftClassPtr<UUserWidget> MessageWidget;

	UPROPERTY(Config, EditAnywhere, Category = "Content")
	TSoftObjectPtr<UInputMappingContext> InputMapping;

	UPROPERTY(Config, EditAnywhere, Category = "Content")
	TSoftObjectPtr<UInputAction> MoveAction;

	UPROPERTY(Config, EditAnywhere, Category = "Content")
	TSoftObjectPtr<UInputAction> AimAction;

	UPROPERTY(Config, EditAnywhere, Category = "Content")
	TSoftObjectPtr<UInputAction> DashAction;

	// Mouse wheel camera zoom, one step per wheel notch
	UPROPERTY(Config, EditAnywhere, Category = "Content")
	TSoftObjectPtr<UInputAction> ZoomAction;
};
