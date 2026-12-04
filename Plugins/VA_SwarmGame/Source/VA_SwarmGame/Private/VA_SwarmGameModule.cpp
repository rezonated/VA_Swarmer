// Copyright (c) 2026 Vanan Andreas.

#include "GeneralProjectSettings.h"
#include "Misc/NetworkVersion.h"
#include "Modules/ModuleManager.h"
#include "VA_SwarmGameLog.h"

DEFINE_LOG_CATEGORY(LogVA_SwarmGame);

class FVA_SwarmGameModule : public IModuleInterface
{
public:
	virtual void StartupModule() override
	{
		// A build of another project version refuses to join
		FNetworkVersion::GetLocalNetworkVersionOverride.BindStatic(&FVA_SwarmGameModule::GetNetworkVersion);
		FNetworkVersion::InvalidateNetworkChecksum();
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
