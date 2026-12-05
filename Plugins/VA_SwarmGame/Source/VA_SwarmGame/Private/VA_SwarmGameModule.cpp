// Copyright (c) 2026 Vanan Andreas.

#include "GeneralProjectSettings.h"
#include "Misc/NetworkVersion.h"
#include "Modules/ModuleManager.h"
#include "VA_SwarmGameLog.h"

#if PLATFORM_WINDOWS
#include "Windows/WindowsHWrapper.h"

// The engine's Windows SDK predates Windows 11 and lacks it
#ifndef PROCESS_POWER_THROTTLING_IGNORE_TIMER_RESOLUTION
#define PROCESS_POWER_THROTTLING_IGNORE_TIMER_RESOLUTION 0x4
#endif
#endif

DEFINE_LOG_CATEGORY(LogVA_SwarmGame);

class FVA_SwarmGameModule : public IModuleInterface
{
public:
	virtual void StartupModule() override
	{
		// A build of another project version refuses to join
		FNetworkVersion::GetLocalNetworkVersionOverride.BindStatic(&FVA_SwarmGameModule::GetNetworkVersion);
		FNetworkVersion::InvalidateNetworkChecksum();

#if PLATFORM_WINDOWS
		// Windows 11 moves a process without the focus to slower cores at lower clock speeds, and ignores its 1 ms timer while its window is
		// covered or minimized. A background host or client then runs slower and its frame pacing steps. Opt out of both.
		PROCESS_POWER_THROTTLING_STATE Throttling = {};
		Throttling.Version = PROCESS_POWER_THROTTLING_CURRENT_VERSION;
		Throttling.ControlMask = PROCESS_POWER_THROTTLING_EXECUTION_SPEED | PROCESS_POWER_THROTTLING_IGNORE_TIMER_RESOLUTION;
		Throttling.StateMask = 0;
		bool bSet = ::SetProcessInformation(::GetCurrentProcess(), ProcessPowerThrottling, &Throttling, sizeof(Throttling));
		if (!bSet)
		{
			// Windows 10 rejects the timer flag
			Throttling.ControlMask = PROCESS_POWER_THROTTLING_EXECUTION_SPEED;
			bSet = ::SetProcessInformation(::GetCurrentProcess(), ProcessPowerThrottling, &Throttling, sizeof(Throttling));
		}
		if (!bSet)
		{
			UE_LOG(LogVA_SwarmGame, Warning, TEXT("Could not turn off Windows power throttling, error %u"), ::GetLastError());
		}
#endif
	}

	virtual void ShutdownModule() override { FNetworkVersion::GetLocalNetworkVersionOverride.Unbind(); }

private:
	static uint32 GetNetworkVersion()
	{
		const UGeneralProjectSettings* Settings = GetDefault<UGeneralProjectSettings>();
		return FCrc::StrCrc32(*FString::Printf(TEXT("%s %s"), *Settings->ProjectName, *Settings->ProjectVersion));
	}
};

IMPLEMENT_MODULE(FVA_SwarmGameModule, VA_SwarmGame)
