// Copyright (c) 2026 Vanan Andreas.

#include "VA_SwarmReplicatedAgent.h"

#include "VA_SwarmQuantize.h"

bool FVA_SwarmReplicatedAgent::Pack(const FVector2f& Position, float YawDegrees, EVA_SwarmFodderState InState, uint8 InHealth)
{
	const int16 NewX = VA_SwarmQuantize::PackPosition(Position.X);
	const int16 NewY = VA_SwarmQuantize::PackPosition(Position.Y);
	const uint8 NewYaw = VA_SwarmQuantize::PackAngle(YawDegrees);
	const uint8 NewState = static_cast<uint8>(InState);
	const bool bChanged = NewX != X || NewY != Y || NewYaw != Yaw || NewState != State || InHealth != Health;
	X = NewX;
	Y = NewY;
	Yaw = NewYaw;
	State = NewState;
	Health = InHealth;
	return bChanged;
}

FVector2f FVA_SwarmReplicatedAgent::GetPosition() const
{
	return FVector2f(static_cast<float>(VA_SwarmQuantize::UnpackPosition(X)), static_cast<float>(VA_SwarmQuantize::UnpackPosition(Y)));
}

float FVA_SwarmReplicatedAgent::GetYawDegrees() const
{
	return static_cast<float>(VA_SwarmQuantize::UnpackAngle(Yaw));
}
