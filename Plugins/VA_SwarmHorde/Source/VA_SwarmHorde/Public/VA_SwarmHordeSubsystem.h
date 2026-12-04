// Copyright (c) 2026 Vanan Andreas.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "VA_SwarmHordeTypes.h"
#include "VA_TraceTargetProvider.h"
#include "VA_SwarmHordeSubsystem.generated.h"

class AActor;
class AController;
class APlayerController;
class UMassEntityConfigAsset;
class UNiagaraComponent;
struct FVA_SwarmHordeState;

DECLARE_MULTICAST_DELEGATE_OneParam(FVA_SwarmOnFodderAttacks, TConstArrayView<FVA_SwarmAttackEvent>);
DECLARE_MULTICAST_DELEGATE_FourParams(FVA_SwarmOnProviderQuery, const FVA_TraceTargetQuery&, double, bool, TConstArrayView<FVA_TraceHit>);

// The horde of one world: the fodder simulation on the host, the client mirror, the rewind history, the target provider and the render feed.
// Game registers players and elites and turns fodder attacks into Gameplay Effects. The horde has no GAS dependency.
UCLASS()
class VA_SWARMHORDE_API UVA_SwarmHordeSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void PostInitialize() override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	// Host. A player the horde chases, at most VA_SwarmHorde::MaxPlayers. Returns the player's index, or INDEX_NONE when the list is full.
	int32 RegisterPlayer(APlayerController& Controller);
	void UnregisterPlayer(const APlayerController& Controller);
	int32 FindPlayer(const AController* Controller) const;
	APlayerController* GetPlayerController(int32 Player) const;

	// Host. Dead, hidden-tab and spawn-protected players get no ring slots or tokens, and hidden players get no death records. The flow field
	// leads to every alive player.
	void SetPlayerFlags(int32 Player, bool bAlive, bool bHidden, bool bProtected);

	// Host and clients. An elite is a large neighbor in separation, a rewind target, and a target provider hit that names the elite.
	void RegisterElite(AActor& Elite);
	void UnregisterElite(const AActor& Elite);

	// Host. Elites take attack tokens from the same allocators as fodder.
	bool TryTakeToken(int32 Player);
	void ReturnToken(int32 Player);

	// Host and clients. The actor that fodder hits name: the horde's ability system proxy.
	void SetFodderHitActor(AActor* Actor);
	AActor* GetFodderHitActor() const { return FodderHitActor.Get(); }

	// Host. Subtracts Amount from a fodder's health. A killed fodder is removed at the start of the next frame and its death record goes to
	// the clients whose bubble holds it. HitDirection is the VA_SwarmQuantize angle the hit came from. A heavy kill launches the body.
	FVA_SwarmDamageResult DamageFodder(uint32 NetId, float Amount, uint8 HitDirection, bool bHeavy);

	// Host. Fodder hits on players, broadcast once per frame.
	FVA_SwarmOnFodderAttacks OnFodderAttacks;

	// Host. Spawning runs while enabled and VA.Swarm.MaxFodder is above the fodder count.
	void SetSpawningEnabled(bool bEnabled);
	int32 GetNumFodder() const;

	bool IsHost() const { return bHost; }

	// Height of the arena floor under its center
	float GetFloorZ() const;

	// Measurement access for the VA_SwarmBench spikes

	// Each target provider query with the time its targets were read at, true when that time is a rewind, and the hits the query added.
	// Broadcast only while bound.
	FVA_SwarmOnProviderQuery OnProviderQuery;

	// Seconds the target provider has spent finding targets, without the time spent in OnProviderQuery listeners
	double GetProviderSeconds() const;

	// Every fodder in the spatial grid at its grid position: simulated on the host, drawn on clients. On the host, RewindTime reads the rewind
	// history instead, as the target provider does for a remote attacker.
	void GetFodderSamples(TArray<FVA_SwarmFodderSample>& Out, TOptional<double> RewindTime = {}) const;

	// Host. The fodder's rewind history position at Time. False when the network id names no live fodder or no snapshot exists.
	bool SampleFodderHistory(uint32 NetId, double Time, FVector2f& OutPosition) const;

	// The render feed the render feed processor wrote this frame
	FVA_SwarmRenderFeedView GetRenderFeed() const;

	// For the horde's processors and replication
	FVA_SwarmHordeState& GetState() const { return *State; }
	bool HasState() const { return State.IsValid(); }
	UNiagaraComponent* GetFodderNiagara() const { return FodderNiagara; }

private:
	void OnWorldTickStart(UWorld* InWorld, ELevelTick TickType, float DeltaSeconds);
	void GatherPlayers();
	void FlushKills();
	void SpawnFodder(int32 Count);
	void CreateFodderConfig(UWorld& InWorld);
	void UpdateRings(int32 Player);

	UPROPERTY(Transient)
	TObjectPtr<UMassEntityConfigAsset> FodderConfig;

	UPROPERTY(Transient)
	TObjectPtr<UNiagaraComponent> FodderNiagara;

	TWeakObjectPtr<AActor> FodderHitActor;

	// Shared so the type stays private to the module
	TSharedPtr<FVA_SwarmHordeState> State;

	FDelegateHandle TickStartHandle;
	bool bHost = false;
	bool bBegun = false;

	// True when Mass built its observers while the world still reported standalone
	bool bObserversBuiltAsStandalone = false;
};
