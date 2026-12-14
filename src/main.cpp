#define _CRT_SECURE_NO_WARNINGS

#include <Windows.h>
#include "injector/injector.hpp"
#include "ini.h"
#include "CrashPatch.h"

DWORD WINAPI MainTHREAD(LPVOID)
{
	Init();
	return 0;
}

BOOL WINAPI DllMain(HMODULE hModule, DWORD reason, LPVOID reserved)
{
	if (reason == DLL_PROCESS_ATTACH)
	{
		g_hModule = hModule;

		if (*(DWORD*)0x4000A8 != 0x29BB90) // Checking the entry point of 1.2 executable
			return FALSE;

		DisableThreadLibraryCalls(hModule);

		InstallEarlyHooks();

		InstallTextureHashInsertHooksEarly();
		ExtendTextureHashTableInitEarly();

		ExtendTexturesLimit();

		AnimatedVegetationPatch::Install();

		HANDLE thread = CreateThread(nullptr, 0, MainTHREAD, nullptr, 0, nullptr);
		if (thread)
			CloseHandle(thread);
	}
	else if (reason == DLL_PROCESS_DETACH)
	{
		g_running.store(false, std::memory_order_relaxed);
		if (reserved == nullptr)
		{
			Shutdown();
		}
	}

	return TRUE;
}
