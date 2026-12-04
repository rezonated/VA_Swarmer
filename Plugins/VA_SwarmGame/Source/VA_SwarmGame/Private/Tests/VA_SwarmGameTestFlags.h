// Copyright (c) 2026 Vanan Andreas.

#pragma once

#include "Misc/AutomationTest.h"

namespace VA_SwarmGameTests
{
	constexpr EAutomationTestFlags TestFlags =
		EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ServerContext | EAutomationTestFlags::EngineFilter;
}
