// Copyright (c) 2026 Vanan Andreas.

#include "HAL/IConsoleManager.h"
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

#if !UE_BUILD_SHIPPING && !UE_BUILD_TEST && !WITH_EDITOR
		// UE 5.9 PSO precache tasks for the mobile base pass read r.VRS.Enable on a worker thread, which fails the ensure in IsInParallelRenderingThread.
		// The ensure writes a minidump in process, and that deadlocks about one packaged Development start in four. Shipping and Test compile the ensure out.
		// This module is the project's only runtime module that starts before the engine precaches its default materials.
		if (IConsoleVariable* const PSOPrecaching = IConsoleManager::Get().FindConsoleVariable(TEXT("r.PSOPrecaching")))
		{
			PSOPrecaching->Set(0, ECVF_SetByCode);
		}
#endif
	}
};

IMPLEMENT_MODULE(FVA_SwarmOverheadModule, VA_SwarmOverhead)
