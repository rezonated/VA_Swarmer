// Copyright (c) 2026 Vanan Andreas.

#include "VA_SwarmHordeSubsystem.h"

#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "HAL/IConsoleManager.h"
#include "MassCommonFragments.h"
#include "MassEntityConfigAsset.h"
#include "MassEntitySubsystem.h"
#include "MassEntityTemplateRegistry.h"
#include "MassNetworkFragments.h"
#include "MassReplicationSubsystem.h"
#include "MassReplicationTrait.h"
#include "MassSpawnerSubsystem.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "Replication/VA_SwarmReplicatedAgent.h"
#include "Replication/VA_SwarmReplicator.h"
#include "UObject/Package.h"
#include "VA_FlowFieldSubsystem.h"
#include "VA_SwarmBarTypes.h"
#include "VA_SwarmFodderTrait.h"
#include "VA_SwarmHordeSettings.h"
#include "VA_SwarmHordeState.h"
#include "VA_SwarmQuantize.h"
#include "VA_SwarmTargetProvider.h"
#include "VA_TraceTargetProvider.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(VA_SwarmHordeSubsystem)

DEFINE_LOG_CATEGORY_STATIC(LogVA_SwarmHorde, Log, All);

namespace VA_SwarmHordeCVars
{
	// The author set this from the solo stress test: the last count whose frame time p95 stayed within 16.7 ms at 3840x2560 on the test PC
	int32 MaxFodder = 5500;
	FAutoConsoleVariableRef CVarMaxFodder(TEXT("VA.Swarm.MaxFodder"), MaxFodder, TEXT("Fodder alive at once. The host stops spawning at this count."));

	// Death records per RPC, so one RPC stays near 1 KB
	constexpr int32 MaxRecordsPerRpc = 100;
} // namespace VA_SwarmHordeCVars

FVA_SwarmHordeState::FVA_SwarmHordeState()
{
	for (FVector2f& Position : PlayerPositions)
	{
		Position = FVector2f::ZeroVector;
	}
}

FVA_SwarmHordeState::~FVA_SwarmHordeState() = default;

bool UVA_SwarmHordeSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UVA_SwarmHordeSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	State = MakeShared<FVA_SwarmHordeState>();

	// UMassReplicationTrait needs the bubble class registered before it builds the template
	UMassReplicationSubsystem* ReplicationSubsystem = Collection.InitializeDependency<UMassReplicationSubsystem>();
	check(ReplicationSubsystem);
	ReplicationSubsystem->RegisterBubbleInfoClass(AVA_SwarmClientBubbleInfo::StaticClass());
	Collection.InitializeDependency<UVA_FlowFieldSubsystem>();
}

void UVA_SwarmHordeSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);

	const UVA_SwarmHordeSettings& Settings = UVA_SwarmHordeSettings::Get();
	FVA_SwarmHordeState& S = *State;
	bHost = InWorld.GetNetMode() != NM_Client;

	const float Half = Settings.ArenaSize * 0.5f;
	S.ArenaMin = FVector2f(-Half, -Half);
	S.ArenaMax = FVector2f(Half, Half);

	// The arena floor under its center
	FHitResult FloorHit;
	if (InWorld.LineTraceSingleByObjectType(FloorHit, FVector(0.0, 0.0, 100000.0), FVector(0.0, 0.0, -100000.0), FCollisionObjectQueryParams(ECC_WorldStatic)))
	{
		S.FloorZ = static_cast<float>(FloorHit.ImpactPoint.Z);
	}

	const int32 GridCells = FMath::CeilToInt32(Settings.ArenaSize / Settings.GridCellSize);
	S.Grid.Init(S.ArenaMin, Settings.GridCellSize, GridCells, GridCells);
	S.Corpses.Init(Settings.CorpseCap, Settings.CorpseLife, Settings.DeathRecordWait);
	S.Provider = MakeUnique<FVA_SwarmTargetProvider>(*this);
	VA_Tracer::RegisterTargetProvider(InWorld, *S.Provider);

	CreateFodderConfig(InWorld);

	if (InWorld.GetNetMode() != NM_DedicatedServer)
	{
		if (UNiagaraSystem* System = Settings.FodderSystem.LoadSynchronous())
		{
			FodderNiagara = UNiagaraFunctionLibrary::SpawnSystemAtLocation(&InWorld, System, FVector::ZeroVector, FRotator::ZeroRotator, FVector(1.0),
				/*bAutoDestroy*/ false, /*bAutoActivate*/ true, ENCPoolMethod::None, /*bPreCullCheck*/ false);
		}
	}

	if (bHost)
	{
		S.Rings.Init(Settings.RingSlotCounts, Settings.RingRadii);
		S.Rings.SetTokenTotal(Settings.TokenTotal);
		S.History.Init(Settings.HistorySnapshots, S.FodderRows + VA_SwarmHorde::MaxElites);
		S.FlowField = InWorld.GetSubsystem<UVA_FlowFieldSubsystem>();
		if (S.FlowField)
		{
			const int32 FlowCells = FMath::CeilToInt32(Settings.ArenaSize / Settings.FlowCellSize);
			S.FlowField->Bake(FVector(S.ArenaMin.X, S.ArenaMin.Y, S.FloorZ), Settings.FlowCellSize, FlowCells, FlowCells);
			S.Spawner.Init(S.FlowField->GetGrid(), Settings.SpawnSeed);
		}
	}

	TickStartHandle = FWorldDelegates::OnWorldTickStart.AddUObject(this, &UVA_SwarmHordeSubsystem::OnWorldTickStart);
	bBegun = true;
	UE_LOG(LogVA_SwarmHorde, Display, TEXT("Horde: %s, floor at %.0f cm, %d spawn cells"), bHost ? TEXT("host") : TEXT("client"), S.FloorZ,
		S.Spawner.NumEdgeCells());
}

void UVA_SwarmHordeSubsystem::CreateFodderConfig(UWorld& InWorld)
{
	// The template ID is the config GUID, which FMassEntityConfig derives from the owning asset's path. A fixed path in the transient package
	// gives the host and every client the same template ID.
	const TCHAR* ConfigName = TEXT("VA_SwarmFodderConfig");
	FodderConfig = FindObject<UMassEntityConfigAsset>(GetTransientPackage(), ConfigName);
	if (!FodderConfig)
	{
		const UVA_SwarmHordeSettings& Settings = UVA_SwarmHordeSettings::Get();
		FodderConfig = NewObject<UMassEntityConfigAsset>(GetTransientPackage(), ConfigName);
		FMassEntityConfig& Config = FodderConfig->GetMutableConfig();
		Config.AddTrait(*NewObject<UVA_SwarmFodderTrait>(FodderConfig));

		UMassReplicationTrait* ReplicationTrait = NewObject<UMassReplicationTrait>(FodderConfig);
		FMassReplicationParameters& Params = ReplicationTrait->Params;
		Params.BubbleInfoClass = AVA_SwarmClientBubbleInfo::StaticClass();
		Params.ReplicatorClass = UVA_SwarmReplicator::StaticClass();

		// Every fodder replicates to every client. The bands set the update rate in UVA_SwarmReplicator.
		Params.LODDistance[EMassLOD::High] = 0.f;
		Params.LODDistance[EMassLOD::Medium] = Settings.NearDistance;
		Params.LODDistance[EMassLOD::Low] = Settings.MiddleDistance;
		Params.LODDistance[EMassLOD::Off] = 1000000.f;
		for (int32 LOD = EMassLOD::High; LOD < EMassLOD::Off; ++LOD)
		{
			Params.LODMaxCount[LOD] = 100000;
			Params.LODMaxCountPerViewer[LOD] = 100000;
		}
		Config.AddTrait(*ReplicationTrait);
	}
	State->FodderTemplateID = FodderConfig->GetOrCreateEntityTemplate(InWorld).GetTemplateID();
}

void UVA_SwarmHordeSubsystem::Deinitialize()
{
	FWorldDelegates::OnWorldTickStart.Remove(TickStartHandle);
	if (State && State->Provider)
	{
		if (UWorld* World = GetWorld())
		{
			VA_Tracer::UnregisterTargetProvider(*World, *State->Provider);
		}
	}
	State.Reset();
	bBegun = false;
	Super::Deinitialize();
}

void UVA_SwarmHordeSubsystem::OnWorldTickStart(UWorld* InWorld, ELevelTick TickType, float DeltaSeconds)
{
	if (InWorld != GetWorld() || !bBegun)
	{
		return;
	}
	GatherPlayers();
	if (bHost)
	{
		FlushKills();
	}
}

void UVA_SwarmHordeSubsystem::GatherPlayers()
{
	FVA_SwarmHordeState& S = *State;
	TArray<FVector, TInlineAllocator<VA_SwarmHorde::MaxPlayers>> Goals;
	for (int32 Index = 0; Index < VA_SwarmHorde::MaxPlayers; ++Index)
	{
		FVA_SwarmPlayer& Player = S.Players[Index];
		if (!Player.bRegistered)
		{
			continue;
		}
		const APlayerController* Controller = Player.Controller.Get();
		if (!Controller)
		{
			S.Rings.SetPlayerActive(Index, false);
			Player = FVA_SwarmPlayer();
			continue;
		}
		if (const APawn* Pawn = Controller->GetPawn())
		{
			Player.Location = Pawn->GetActorLocation();
		}
		FRotator ViewRotation;
		Controller->GetPlayerViewPoint(Player.ViewLocation, ViewRotation);
		Player.ViewForward = ViewRotation.Vector();
		S.PlayerPositions[Index] = FVector2f(static_cast<float>(Player.Location.X), static_cast<float>(Player.Location.Y));
		if (Player.bAlive)
		{
			Goals.Add(Player.Location);
		}
	}
	if (bHost && S.FlowField && !Goals.IsEmpty())
	{
		S.FlowField->SetGoals(Goals);
	}

	for (int32 Index = S.Elites.Num() - 1; Index >= 0; --Index)
	{
		const AActor* Elite = S.Elites[Index].Actor.Get();
		if (!Elite)
		{
			S.Elites.RemoveAt(Index);
			continue;
		}
		const FVector Location = Elite->GetActorLocation();
		S.Elites[Index].Position = FVector2f(static_cast<float>(Location.X), static_cast<float>(Location.Y));
	}

	S.PawnPositions.Reset();
	S.bHasLocalPawn = false;
	UWorld* World = GetWorld();
	if (const AGameStateBase* GameState = World->GetGameState())
	{
		for (const APlayerState* PlayerState : GameState->PlayerArray)
		{
			if (const APawn* Pawn = PlayerState ? PlayerState->GetPawn() : nullptr)
			{
				const FVector Location = Pawn->GetActorLocation();
				S.PawnPositions.Add(FVector2f(static_cast<float>(Location.X), static_cast<float>(Location.Y)));
			}
		}
	}
	if (const APlayerController* Local = World->GetFirstPlayerController(); Local && Local->GetPawn())
	{
		const FVector Location = Local->GetPawn()->GetActorLocation();
		S.LocalPawnPosition = FVector2f(static_cast<float>(Location.X), static_cast<float>(Location.Y));
		S.bHasLocalPawn = true;
	}
}

void UVA_SwarmHordeSubsystem::FlushKills()
{
	FVA_SwarmHordeState& S = *State;
	if (S.PendingKills.IsEmpty())
	{
		return;
	}
	UWorld* World = GetWorld();
	FMassEntityManager& EntityManager = World->GetSubsystem<UMassEntitySubsystem>()->GetMutableEntityManager();
	UMassReplicationSubsystem* Replication = World->GetSubsystem<UMassReplicationSubsystem>();
	const TArray<FMassClientHandle> NoClients;
	const TArray<FMassClientHandle>& Clients = Replication ? Replication->GetClientReplicationHandles() : NoClients;
	// The handle list keeps an invalid entry where a client left
	for (const FMassClientHandle& Client : Clients)
	{
		if (Replication->IsValidClientHandle(Client) && S.DeathBatches.Num() <= Client.GetIndex())
		{
			S.DeathBatches.SetNum(Client.GetIndex() + 1);
		}
	}

	const FMassBubbleInfoClassHandle BubbleClass =
		Replication ? Replication->GetBubbleInfoClassHandle(AVA_SwarmClientBubbleInfo::StaticClass()) : FMassBubbleInfoClassHandle();
	const float Now = World->GetTimeSeconds();
	S.KillEntities.Reset();
	for (const FVA_SwarmKill& Kill : S.PendingKills)
	{
		if (!EntityManager.IsEntityActive(Kill.Entity))
		{
			continue;
		}
		const FVA_SwarmBrainFragment& Brain = EntityManager.GetFragmentDataChecked<FVA_SwarmBrainFragment>(Kill.Entity);
		if (Brain.TargetPlayer != VA_SwarmHorde::NoPlayer && S.Rings.IsPlayerActive(Brain.TargetPlayer))
		{
			if (Brain.bHasToken)
			{
				S.Rings.ReturnToken(Brain.TargetPlayer);
			}
			S.Rings.ReleaseSlot(Brain.TargetPlayer, Brain.Slot);
		}

		const FVector2f Position = EntityManager.GetFragmentDataChecked<FVA_SwarmMoveFragment>(Kill.Entity).Position;
		FVA_SwarmDeathRecord Record;
		Record.NetId = Kill.NetId;
		Record.X = VA_SwarmQuantize::PackPosition(Position.X);
		Record.Y = VA_SwarmQuantize::PackPosition(Position.Y);
		Record.HitDirection = Kill.HitDirection;
		Record.ClipAndLaunch = static_cast<uint8>(Kill.NetId % VA_SwarmClip::NumDeaths) | (Kill.bHeavy ? FVA_SwarmDeathRecord::LaunchFlag : 0);

		// The host view draws the body at once
		S.Corpses.AddRecord(Record, Now);
		S.Corpses.AddRemoval(Kill.NetId, Position, Now);

		// The fodder leaves every bubble that holds it. The replication processor set the handles for the client it last saw at each index.
		const FVA_SwarmReplicationFragment* Replicated = EntityManager.GetFragmentDataPtr<FVA_SwarmReplicationFragment>(Kill.Entity);
		for (const FMassClientHandle& Client : Clients)
		{
			const int32 Slot = Client.GetIndex();
			if (!Replicated || !Replication->IsValidClientHandle(Client) || Slot >= VA_SwarmReplication::MaxClients || !(S.ReplicationClients[Slot] == Client)
				|| !Replicated->Handles[Slot].IsValid())
			{
				continue;
			}
			if (AVA_SwarmClientBubbleInfo* Bubble = Replication->GetTypedClientBubble<AVA_SwarmClientBubbleInfo>(BubbleClass, Client))
			{
				Bubble->RemoveAgent(Replicated->Handles[Slot]);
				S.DeathBatches[Slot].Add(Record);
			}
		}
		S.KillEntities.Add(Kill.Entity);
	}
	S.PendingKills.Reset();
	EntityManager.BatchDestroyEntities(S.KillEntities);

	if (!Replication)
	{
		return;
	}
	for (const FMassClientHandle& Client : Clients)
	{
		if (!Replication->IsValidClientHandle(Client))
		{
			continue;
		}
		TArray<FVA_SwarmDeathRecord>& Batch = S.DeathBatches[Client.GetIndex()];
		if (Batch.IsEmpty())
		{
			continue;
		}
		AVA_SwarmClientBubbleInfo* Bubble = Replication->GetTypedClientBubble<AVA_SwarmClientBubbleInfo>(BubbleClass, Client);
		const APlayerController* Owner = Bubble ? Cast<APlayerController>(Bubble->GetOwner()) : nullptr;
		const int32 Player = FindPlayer(Owner);
		const bool bHidden = Player != INDEX_NONE && S.Players[Player].bHidden;
		if (Owner && !Owner->IsLocalController() && !bHidden)
		{
			if (Batch.Num() <= VA_SwarmHordeCVars::MaxRecordsPerRpc)
			{
				Bubble->ClientReceiveDeaths(Batch);
			}
			else
			{
				for (int32 Start = 0; Start < Batch.Num(); Start += VA_SwarmHordeCVars::MaxRecordsPerRpc)
				{
					const int32 Count = FMath::Min(VA_SwarmHordeCVars::MaxRecordsPerRpc, Batch.Num() - Start);
					Bubble->ClientReceiveDeaths(TArray<FVA_SwarmDeathRecord>(Batch.GetData() + Start, Count));
				}
			}
		}
		Batch.Reset();
	}
}

void UVA_SwarmHordeSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (!bBegun || !State || !bHost)
	{
		return;
	}

	FVA_SwarmHordeState& S = *State;
	const UVA_SwarmHordeSettings& Settings = UVA_SwarmHordeSettings::Get();
	int32 NumAlive = 0;
	for (const FVA_SwarmPlayer& Player : S.Players)
	{
		NumAlive += Player.bRegistered && Player.bAlive ? 1 : 0;
	}
	const int32 Room = VA_SwarmHordeCVars::MaxFodder - S.NetIdToEntity.Num();
	if (!S.bSpawning || NumAlive == 0 || Room <= 0 || !S.FlowField || !FodderConfig)
	{
		S.SpawnBudget = 0.f;
	}
	else
	{
		S.SpawnBudget = FMath::Min(S.SpawnBudget + Settings.SpawnRatePerPlayer * NumAlive * DeltaTime, static_cast<float>(Settings.SpawnBatch));
		const int32 Count = FMath::Min3(FMath::FloorToInt32(S.SpawnBudget), Settings.SpawnBatch, Room);
		const FMassEntityManager& EntityManager = GetWorld()->GetSubsystem<UMassEntitySubsystem>()->GetEntityManager();
		if (Count > 0 && !EntityManager.IsProcessing())
		{
			SpawnFodder(Count);
			S.SpawnBudget -= Count;
		}
	}

	if (!S.AttackEvents.IsEmpty())
	{
		OnFodderAttacks.Broadcast(S.AttackEvents);
		S.AttackEvents.Reset();
	}
}

void UVA_SwarmHordeSubsystem::SpawnFodder(int32 Count)
{
	FVA_SwarmHordeState& S = *State;
	UWorld* World = GetWorld();
	const UVA_SwarmHordeSettings& Settings = UVA_SwarmHordeSettings::Get();

	S.SpawnViews.Reset();
	for (const FVA_SwarmPlayer& Player : S.Players)
	{
		if (Player.bRegistered)
		{
			S.SpawnViews.Add({Player.ViewLocation, Player.ViewForward});
		}
	}
	S.Spawner.PickPoints(S.FlowField->GetGrid(), S.SpawnViews, Count, S.SpawnPoints);
	if (S.SpawnPoints.IsEmpty())
	{
		return;
	}

	const FMassEntityTemplate& Template = FodderConfig->GetOrCreateEntityTemplate(*World);
	S.Spawned.Reset();
	World->GetSubsystem<UMassSpawnerSubsystem>()->SpawnEntities(Template, S.SpawnPoints.Num(), S.Spawned);

	FMassEntityManager& EntityManager = World->GetSubsystem<UMassEntitySubsystem>()->GetMutableEntityManager();
	const double Now = World->GetTimeSeconds();
	for (int32 Index = 0; Index < S.Spawned.Num(); ++Index)
	{
		const FMassEntityHandle Entity = S.Spawned[Index];
		const FVector2f Position = S.SpawnPoints[Index];
		EntityManager.GetFragmentDataChecked<FVA_SwarmMoveFragment>(Entity).Position = Position;
		EntityManager.GetFragmentDataChecked<FVA_SwarmHealthFragment>(Entity).Health = Settings.FodderHealth;
		EntityManager.GetFragmentDataChecked<FTransformFragment>(Entity).GetMutableTransform().SetLocation(FVector(Position.X, Position.Y, S.FloorZ));
		FMassNetworkIDFragment& NetIdFragment = EntityManager.GetFragmentDataChecked<FMassNetworkIDFragment>(Entity);
		if (!NetIdFragment.NetID.IsValid() && World->IsNetMode(NM_Standalone))
		{
			// Standalone runs no replication observer to hand out ids
			NetIdFragment.NetID = UMassReplicationSubsystem::GetNextAvailableMassNetID();
		}
		const uint32 NetId = NetIdFragment.NetID.GetValue();
		UE_CLOG(NetId == 0, LogVA_SwarmHorde, Error, TEXT("Horde: a spawned fodder has no network id"));
		S.NetIdToEntity.Add(NetId, Entity);

		if (Entity.Index >= S.FodderRows)
		{
			// Rare: more entity indices than rows. The rows grow and the rewind history starts over.
			S.FodderRows = FMath::RoundUpToPowerOfTwo(Entity.Index + 1);
			S.History.Init(Settings.HistorySnapshots, S.FodderRows + VA_SwarmHorde::MaxElites);
			S.LastSnapshotTime = -1.0;
			UE_LOG(LogVA_SwarmHorde, Warning, TEXT("Horde: history rows grown to %d, rewind history cleared"), S.FodderRows);
		}
		S.History.SetSpawnTime(Entity.Index, Now);
	}
}

int32 UVA_SwarmHordeSubsystem::RegisterPlayer(APlayerController& Controller)
{
	FVA_SwarmHordeState& S = *State;
	const int32 Existing = FindPlayer(&Controller);
	if (Existing != INDEX_NONE)
	{
		return Existing;
	}
	for (int32 Index = 0; Index < VA_SwarmHorde::MaxPlayers; ++Index)
	{
		if (!S.Players[Index].bRegistered)
		{
			S.Players[Index] = FVA_SwarmPlayer();
			S.Players[Index].Controller = &Controller;
			S.Players[Index].bRegistered = true;
			UpdateRings(Index);
			return Index;
		}
	}
	return INDEX_NONE;
}

void UVA_SwarmHordeSubsystem::UnregisterPlayer(const APlayerController& Controller)
{
	const int32 Player = FindPlayer(&Controller);
	if (Player != INDEX_NONE)
	{
		State->Players[Player] = FVA_SwarmPlayer();
		UpdateRings(Player);
	}
}

int32 UVA_SwarmHordeSubsystem::FindPlayer(const AController* Controller) const
{
	if (!Controller || !State)
	{
		return INDEX_NONE;
	}
	for (int32 Index = 0; Index < VA_SwarmHorde::MaxPlayers; ++Index)
	{
		if (State->Players[Index].bRegistered && State->Players[Index].Controller.Get() == Controller)
		{
			return Index;
		}
	}
	return INDEX_NONE;
}

void UVA_SwarmHordeSubsystem::SetPlayerFlags(int32 Player, bool bAlive, bool bHidden, bool bProtected)
{
	if (Player < 0 || Player >= VA_SwarmHorde::MaxPlayers || !State->Players[Player].bRegistered)
	{
		return;
	}
	FVA_SwarmPlayer& Entry = State->Players[Player];
	Entry.bAlive = bAlive;
	Entry.bHidden = bHidden;
	Entry.bProtected = bProtected;
	UpdateRings(Player);
}

void UVA_SwarmHordeSubsystem::UpdateRings(int32 Player)
{
	const FVA_SwarmPlayer& Entry = State->Players[Player];
	State->Rings.SetPlayerActive(Player, Entry.bRegistered && Entry.bAlive && !Entry.bHidden && !Entry.bProtected);
}

void UVA_SwarmHordeSubsystem::RegisterElite(AActor& Elite)
{
	FVA_SwarmHordeState& S = *State;
	if (S.Elites.ContainsByPredicate([&Elite](const FVA_SwarmElite& Entry) { return Entry.Actor.Get() == &Elite; }))
	{
		return;
	}
	if (S.Elites.Num() >= VA_SwarmHorde::MaxElites)
	{
		UE_LOG(LogVA_SwarmHorde, Warning, TEXT("Horde: more than %d elites, %s is not tracked"), VA_SwarmHorde::MaxElites, *Elite.GetName());
		return;
	}
	FVA_SwarmElite& Entry = S.Elites.AddDefaulted_GetRef();
	Entry.Actor = &Elite;
	Elite.GetSimpleCollisionCylinder(Entry.Radius, Entry.HalfHeight);
	const FVector Location = Elite.GetActorLocation();
	Entry.Position = FVector2f(static_cast<float>(Location.X), static_cast<float>(Location.Y));
	if (bHost && GetWorld())
	{
		S.History.SetSpawnTime(S.FodderRows + S.Elites.Num() - 1, GetWorld()->GetTimeSeconds());
	}
}

void UVA_SwarmHordeSubsystem::UnregisterElite(const AActor& Elite)
{
	if (State)
	{
		State->Elites.RemoveAll([&Elite](const FVA_SwarmElite& Entry) { return Entry.Actor.Get() == &Elite; });
	}
}

bool UVA_SwarmHordeSubsystem::TryTakeToken(int32 Player)
{
	return bHost && Player >= 0 && Player < VA_SwarmHorde::MaxPlayers && State->Rings.TryTakeToken(Player);
}

void UVA_SwarmHordeSubsystem::ReturnToken(int32 Player)
{
	if (bHost && Player >= 0 && Player < VA_SwarmHorde::MaxPlayers)
	{
		State->Rings.ReturnToken(Player);
	}
}

void UVA_SwarmHordeSubsystem::SetFodderHitActor(AActor* Actor)
{
	FodderHitActor = Actor;
}

FVA_SwarmDamageResult UVA_SwarmHordeSubsystem::DamageFodder(uint32 NetId, float Amount, uint8 HitDirection, bool bHeavy)
{
	FVA_SwarmDamageResult Result;
	if (!bHost || !State)
	{
		return Result;
	}
	FVA_SwarmHordeState& S = *State;
	const FMassEntityHandle* Found = S.NetIdToEntity.Find(NetId);
	if (!Found)
	{
		return Result;
	}
	const FMassEntityHandle Entity = *Found;
	UWorld* World = GetWorld();
	const FMassEntityManager& EntityManager = World->GetSubsystem<UMassEntitySubsystem>()->GetEntityManager();
	if (!EntityManager.IsEntityActive(Entity))
	{
		return Result;
	}

	const FVector2f Position = EntityManager.GetFragmentDataChecked<FVA_SwarmMoveFragment>(Entity).Position;
	Result.Position = FVector(Position.X, Position.Y, S.FloorZ);
	Result.bHit = true;

	const float Now = World->GetTimeSeconds();
	FVA_SwarmHealthFragment& Health = EntityManager.GetFragmentDataChecked<FVA_SwarmHealthFragment>(Entity);
	Health.Health -= Amount;
	FVA_SwarmBarFragment& Bar = EntityManager.GetFragmentDataChecked<FVA_SwarmBarFragment>(Entity);
	const float MaxHealth = FMath::Max(UVA_SwarmHordeSettings::Get().FodderHealth, 1.f);
	Bar.Health = static_cast<uint8>(FMath::Clamp(FMath::CeilToInt32(Health.Health / MaxHealth * 255.f), 0, 255));
	Bar.LastHitTime = Now;
	// The overhead gather walks only fodder with this tag
	EntityManager.Defer().AddTag<FVA_SwarmBarVisibleTag>(Entity);
	EntityManager.GetFragmentDataChecked<FVA_SwarmClientAnimFragment>(Entity).FlinchTime = Now;

	if (Health.Health <= 0.f)
	{
		Result.bKilled = true;
		S.NetIdToEntity.Remove(NetId);
		S.PendingKills.Add({Entity, NetId, HitDirection, bHeavy});
	}
	return Result;
}

void UVA_SwarmHordeSubsystem::SetSpawningEnabled(bool bEnabled)
{
	State->bSpawning = bEnabled;
}

APlayerController* UVA_SwarmHordeSubsystem::GetPlayerController(int32 Player) const
{
	return State && Player >= 0 && Player < VA_SwarmHorde::MaxPlayers ? State->Players[Player].Controller.Get() : nullptr;
}

float UVA_SwarmHordeSubsystem::GetFloorZ() const
{
	return State ? State->FloorZ : 0.f;
}

double UVA_SwarmHordeSubsystem::GetProviderSeconds() const
{
	return State && State->Provider ? State->Provider->GetBusySeconds() : 0.0;
}

void UVA_SwarmHordeSubsystem::GetFodderSamples(TArray<FVA_SwarmFodderSample>& Out, TOptional<double> RewindTime) const
{
	Out.Reset();
	if (!State)
	{
		return;
	}
	const FVA_SwarmHordeState& S = *State;
	const bool bRewind = RewindTime.IsSet() && bHost;
	Out.SetNumUninitialized(S.NumGridFodder);
	for (int32 Entry = 0; Entry < S.NumGridFodder; ++Entry)
	{
		FVA_SwarmFodderSample& Sample = Out[Entry];
		Sample.NetId = S.GridNetIds[Entry];
		Sample.Position = S.GridPositions[Entry];
		if (bRewind)
		{
			S.History.Sample(S.GridEntities[Entry].Index, RewindTime.GetValue(), Sample.Position);
		}
	}
}

bool UVA_SwarmHordeSubsystem::SampleFodderHistory(uint32 NetId, double Time, FVector2f& OutPosition) const
{
	const FMassEntityHandle* Entity = State && bHost ? State->NetIdToEntity.Find(NetId) : nullptr;
	return Entity && Entity->Index < State->History.NumRows() && State->History.Sample(Entity->Index, Time, OutPosition);
}

FVA_SwarmRenderFeedView UVA_SwarmHordeSubsystem::GetRenderFeed() const
{
	FVA_SwarmRenderFeedView View;
	if (State)
	{
		View.Positions = State->FeedPositions;
		View.Yaws = State->FeedYaws;
		View.Clips = State->FeedClips;
		View.ClipStarts = State->FeedClipStarts;
	}
	return View;
}

int32 UVA_SwarmHordeSubsystem::GetNumFodder() const
{
	return !State ? 0 : bHost ? State->NetIdToEntity.Num() : State->NumGridFodder;
}

TStatId UVA_SwarmHordeSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UVA_SwarmHordeSubsystem, STATGROUP_Tickables);
}
