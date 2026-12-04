// Copyright (c) 2026 Vanan Andreas.

#include "Interfaces/IPluginManager.h"
#include "Misc/Paths.h"
#include "Modules/ModuleManager.h"
#include "ShaderCore.h"

class FVA_SwarmOverheadModule : public IModuleInterface
{
public:
	virtual void StartupModule() override
	{
		// Shaders must be mapped before the engine compiles global shaders, which is why the module loads at PostConfigInit
		const TSharedPtr<IPlugin> Plugin = IPluginManager::Get().FindPlugin(TEXT("VA_SwarmOverhead"));
		AddShaderSourceDirectoryMapping(TEXT("/Plugin/VA_SwarmOverhead"), FPaths::Combine(Plugin->GetBaseDir(), TEXT("Shaders")));
	}
};

IMPLEMENT_MODULE(FVA_SwarmOverheadModule, VA_SwarmOverhead)
