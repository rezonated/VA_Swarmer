// Copyright (c) 2026 Vanan Andreas.

#include "VA_SwarmTargetProvider.h"

#include "Engine/World.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"
#include "MassEntitySubsystem.h"
#include "VA_SwarmHordeSettings.h"
#include "VA_SwarmHordeState.h"
#include "VA_SwarmHordeSubsystem.h"

double VA_SwarmTargeting::GetViewTime(double PoseTime, double RoundTripTime, double InterpolationDelay, double Now, double RewindCap)
{
	return FMath::Clamp(PoseTime - RoundTripTime - InterpolationDelay, Now - RewindCap, Now);
}

bool VA_SwarmTargeting::SweepTouchesCapsule(const FVA_TraceTargetQuery& Query, const FVector& Center, float Radius, float HalfHeight, FVector& OutImpact)
{
	// The shape as a radius around a segment from -Axis to +Axis
	float ShapeRadius = 0.f;
	FVector Axis = FVector::ZeroVector;
	const FCollisionShape& Shape = Query.Shape;
	if (Shape.IsSphere())
	{
		ShapeRadius = Shape.GetSphereRadius();
	}
	else if (Shape.IsCapsule())
	{
		ShapeRadius = Shape.GetCapsuleRadius();
		Axis = Query.Rotation.GetAxisZ() * Shape.GetCapsuleAxisHalfLength();
	}
	else if (Shape.IsBox())
	{
		const FVector Extent = Shape.GetBox();
		const int32 Longest = Extent.X >= Extent.Y && Extent.X >= Extent.Z ? 0 : Extent.Y >= Extent.Z ? 1 : 2;
		const FVector LocalAxes[3] = {FVector::XAxisVector, FVector::YAxisVector, FVector::ZAxisVector};
		const double Along = Extent[Longest];
		ShapeRadius = static_cast<float>(FMath::Sqrt(Extent.SizeSquared() - Along * Along));
		Axis = Query.Rotation.RotateVector(LocalAxes[Longest]) * Along;
	}
	else
	{
		// A line trace
		ShapeRadius = 0.f;
	}

	const float Core = FMath::Max(HalfHeight - Radius, 0.f);
	const FVector Bottom = Center - FVector(0.0, 0.0, Core);
	const FVector Top = Center + FVector(0.0, 0.0, Core);
	const double Touch = ShapeRadius + Radius;

	// The swept segment's center path and the shape's segment at both ends, and its ends' paths
	const FVector Segments[5][2] = {
		{       Query.Start,          Query.End},
		{Query.Start - Axis, Query.Start + Axis},
		{  Query.End - Axis,   Query.End + Axis},
		{Query.Start - Axis,   Query.End - Axis},
		{Query.Start + Axis,   Query.End + Axis},
	};
	const int32 NumSegments = Axis.IsZero() ? 1 : 5;
	double Best = MAX_dbl;
	FVector OnTarget;
	FVector OnSweep;
	for (int32 Index = 0; Index < NumSegments; ++Index)
	{
		FVector TargetPoint;
		FVector SweepPoint;
		FMath::SegmentDistToSegmentSafe(Bottom, Top, Segments[Index][0], Segments[Index][1], TargetPoint, SweepPoint);
		const double DistanceSquared = FVector::DistSquared(TargetPoint, SweepPoint);
		if (DistanceSquared < Best)
		{
			Best = DistanceSquared;
			OnTarget = TargetPoint;
			OnSweep = SweepPoint;
		}
	}
	if (Best > Touch * Touch)
	{
		return false;
	}
	// The surface point toward the sweep, or toward its start when it passes through the axis
	FVector Toward = (OnSweep - OnTarget).GetSafeNormal2D();
	if (Toward.IsZero())
	{
		Toward = (Query.Start - OnTarget).GetSafeNormal2D();
	}
	if (Toward.IsZero())
	{
		Toward = FVector::XAxisVector;
	}
	OutImpact = OnTarget + Toward * Radius;
	return true;
}

FVA_SwarmTargetProvider::FVA_SwarmTargetProvider(UVA_SwarmHordeSubsystem& InHorde) : Horde(&InHorde) {}

void FVA_SwarmTargetProvider::FindTargets(TConstArrayView<FVA_TraceTargetQuery> Queries, TArray<FVA_TraceHit>& OutHits)
{
	UVA_SwarmHordeSubsystem* HordePtr = Horde.Get();
	const UWorld* World = HordePtr ? HordePtr->GetWorld() : nullptr;
	if (!World || !HordePtr->HasState())
	{
		return;
	}
	const double StartTime = FPlatformTime::Seconds();
	double ListenerSeconds = 0.0;
	FVA_SwarmHordeState& S = HordePtr->GetState();
	const UVA_SwarmHordeSettings& Settings = UVA_SwarmHordeSettings::Get();
	const double Now = World->GetTimeSeconds();
	const bool bHost = HordePtr->IsHost();
	AActor* FodderActor = HordePtr->GetFodderHitActor();
	const FMassEntityManager* EntityManager = nullptr;
	if (const UMassEntitySubsystem* EntitySubsystem = World->GetSubsystem<UMassEntitySubsystem>())
	{
		EntityManager = &EntitySubsystem->GetEntityManager();
	}

	for (const FVA_TraceTargetQuery& Query : Queries)
	{
		// The pawn that swings: the tracer's actor, its instigator or its owner
		const APawn* Pawn = Cast<APawn>(Query.Owner);
		if (!Pawn && Query.Owner)
		{
			Pawn = Query.Owner->GetInstigator() ? Query.Owner->GetInstigator() : Cast<APawn>(Query.Owner->GetOwner());
		}
		const AController* Controller = Pawn ? Pawn->GetController() : nullptr;
		const bool bLocal = Pawn && Pawn->IsLocallyControlled();

		// The host rewinds remote players' sweeps to what they saw
		double ViewTime = Now;
		bool bRewind = false;
		if (bHost && Controller && !bLocal && Controller->PlayerState)
		{
			const double RoundTrip = Controller->PlayerState->GetPingInMilliseconds() * 0.001;
			ViewTime = VA_SwarmTargeting::GetViewTime(Query.PoseTime, RoundTrip, Settings.InterpolationDelay, Now, Settings.RewindCap);
			bRewind = true;
		}

		const int32 FirstHit = OutHits.Num();
		float Reach = static_cast<float>(Query.Shape.GetExtent().Size());
		if (bRewind)
		{
			Reach += Settings.FodderSpeed * static_cast<float>(Now - ViewTime);
		}
		const FVector Mid = (Query.Start + Query.End) * 0.5;
		Reach += static_cast<float>(FVector::Dist(Query.Start, Query.End)) * 0.5f;
		Candidates.Reset();
		S.Grid.QueryCircle(
			FVector2f(static_cast<float>(Mid.X), static_cast<float>(Mid.Y)), Reach, [this](int32 Entry, const FVector2f&, float) { Candidates.Add(Entry); });

		for (const int32 Entry : Candidates)
		{
			const bool bFodder = Entry < S.NumGridFodder;
			const FVA_SwarmElite* Elite = bFodder ? nullptr : &S.Elites[Entry - S.NumGridFodder];
			AActor* Actor = bFodder ? FodderActor : Elite->Actor.Get();
			if (!Actor || Actor == Query.Owner || Actor == Pawn)
			{
				continue;
			}

			FVector2f Position = S.GridPositions[Entry];
			if (bRewind)
			{
				const int32 Row = bFodder ? S.GridEntities[Entry].Index : S.FodderRows + (Entry - S.NumGridFodder);
				S.History.Sample(Row, ViewTime, Position);
			}
			const float Radius = bFodder ? Settings.FodderRadius : Elite->Radius;
			const float HalfHeight = bFodder ? Settings.FodderHalfHeight : Elite->HalfHeight;
			const FVector Center(Position.X, Position.Y, S.FloorZ + HalfHeight);
			FVector Impact;
			if (!VA_SwarmTargeting::SweepTouchesCapsule(Query, Center, Radius, HalfHeight, Impact))
			{
				continue;
			}

			FVA_TraceHit& Hit = OutHits.AddDefaulted_GetRef();
			Hit.Hit = FHitResult(Actor, nullptr, Impact, (Impact - Center).GetSafeNormal2D());
			Hit.Hit.TraceStart = Query.Start;
			Hit.Hit.TraceEnd = Query.End;
			Hit.Hit.bBlockingHit = true;
			Hit.WindowId = Query.WindowId;
			Hit.ShapeIndex = Query.ShapeIndex;
			if (bFodder)
			{
				const uint32 NetId = S.GridNetIds[Entry];
				Hit.TargetId = NetId;
				Hit.Hit.Item = static_cast<int32>(NetId);

				// The attacker's own machine flinches what its sweep touched
				if (bLocal && EntityManager && EntityManager->IsEntityActive(S.GridEntities[Entry]))
				{
					if (FVA_SwarmClientAnimFragment* Anim = EntityManager->GetFragmentDataPtr<FVA_SwarmClientAnimFragment>(S.GridEntities[Entry]))
					{
						Anim->FlinchTime = static_cast<float>(Now);
					}
				}
			}
			else
			{
				// Any id that is not 0: the tracer's filter keys on the actor and the id
				Hit.TargetId = 1;
			}
		}

		if (HordePtr->OnProviderQuery.IsBound())
		{
			const double ListenerStart = FPlatformTime::Seconds();
			HordePtr->OnProviderQuery.Broadcast(Query, ViewTime, bRewind, TConstArrayView<FVA_TraceHit>(OutHits).RightChop(FirstHit));
			ListenerSeconds += FPlatformTime::Seconds() - ListenerStart;
		}
	}
	BusySeconds += FPlatformTime::Seconds() - StartTime - ListenerSeconds;
}
