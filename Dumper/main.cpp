#include <Windows.h>
#include <iostream>
#include <chrono>
#include <format>
#include <fstream>

#include "Generators/CppGenerator.h"
#include "Generators/MappingGenerator.h"
#include "Generators/IDAMappingGenerator.h"
#include "Generators/DumpspaceGenerator.h"

#include "Generators/Generator.h"
#include "Cyanide/Offsets/GameOffsets.h"
#include "Cyanide/Check/SdkCheck.h"
#include "Cyanide/Native/NativeFunctions.h"
#include "Cyanide/Content/ContentDump.h"
#include "Cyanide/Logging/Log.h"
#include "OffsetFinder/Offsets.h"

extern "C" IMAGE_DOS_HEADER __ImageBase;

enum class EFortToastType : uint8
{
    Default                                  = 0,
    Subdued                                  = 1,
    Impactful                                = 2,
    Lock                                     = 3,
    EFortToastType_MAX                       = 4,
};

namespace
{
	struct FCrash
	{
		DWORD Code = 0;
		void* Address = nullptr;
		DWORD NumParams = 0;
		ULONG_PTR Info[2] = {};
		DWORD64 Frames[16] = {};
		int NumFrames = 0;
	};

	FCrash LastCrash;

	int CrashFilter(EXCEPTION_POINTERS* Exception)
	{
		const EXCEPTION_RECORD* Record = Exception->ExceptionRecord;

		CONTEXT Context = *Exception->ContextRecord;
		LastCrash.NumFrames = 0;
		while (LastCrash.NumFrames < 16 && Context.Rip)
		{
			LastCrash.Frames[LastCrash.NumFrames++] = Context.Rip;

			DWORD64 ImageBase = 0;
			RUNTIME_FUNCTION* Function = RtlLookupFunctionEntry(Context.Rip, &ImageBase, nullptr);
			if (!Function)
			{
				Context.Rip = *reinterpret_cast<DWORD64*>(Context.Rsp);
				Context.Rsp += 8;
				continue;
			}

			void* HandlerData = nullptr;
			DWORD64 EstablisherFrame = 0;
			RtlVirtualUnwind(UNW_FLAG_NHANDLER, ImageBase, Context.Rip, Function, &Context, &HandlerData, &EstablisherFrame, nullptr);
		}

		LastCrash.Code = Record->ExceptionCode;
		LastCrash.Address = Record->ExceptionAddress;
		LastCrash.NumParams = Record->NumberParameters;
		LastCrash.Info[0] = Record->NumberParameters > 0 ? Record->ExceptionInformation[0] : 0;
		LastCrash.Info[1] = Record->NumberParameters > 1 ? Record->ExceptionInformation[1] : 0;

		return EXCEPTION_EXECUTE_HANDLER;
	}

	bool RunGuarded(void(*Fn)())
	{
		__try
		{
			Fn();
			return true;
		}
		__except (CrashFilter(GetExceptionInformation()))
		{
			return false;
		}
	}

	std::string DescribeCrash()
	{
		HMODULE Module = nullptr;
		char ModulePath[MAX_PATH] = "?";

		if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, static_cast<LPCSTR>(LastCrash.Address), &Module))
			GetModuleFileNameA(Module, ModulePath, MAX_PATH);

		std::string ModuleName = ModulePath;
		if (const size_t Slash = ModuleName.find_last_of("\\/"); Slash != std::string::npos)
			ModuleName = ModuleName.substr(Slash + 1);

		std::string Where = std::format("{}+0x{:X}", ModuleName, reinterpret_cast<uintptr_t>(LastCrash.Address) - reinterpret_cast<uintptr_t>(Module));

		const uintptr_t Self = reinterpret_cast<uintptr_t>(&__ImageBase);
		std::string Stack;
		for (int i = 0; i < LastCrash.NumFrames; i++)
		{
			HMODULE FrameModule = nullptr;
			if (!GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, reinterpret_cast<LPCSTR>(LastCrash.Frames[i]), &FrameModule))
				continue;

			const uintptr_t Base = reinterpret_cast<uintptr_t>(FrameModule);
			Stack += std::format(" {}+0x{:X}", Base == Self ? "Cyanide" : "Game", LastCrash.Frames[i] - Base);
		}
		if (!Stack.empty())
			Where += ", stack" + Stack;

		if (LastCrash.Code == EXCEPTION_ACCESS_VIOLATION && LastCrash.NumParams >= 2)
		{
			const char* Kind = LastCrash.Info[0] == 1 ? "writing" : LastCrash.Info[0] == 8 ? "executing" : "reading";
			return std::format("access violation {} 0x{:X} at {}", Kind, LastCrash.Info[1], Where);
		}

		if (LastCrash.Code == 0xE06D7363)
			return "unhandled C++ exception at " + Where;

		return std::format("exception 0x{:08X} at {}", LastCrash.Code, Where);
	}

	bool RunStep(const char* Name, void(*Fn)())
	{
		Log::Step(Name);

		if (RunGuarded(Fn))
			return true;

		Log::StepFailed("crashed (" + DescribeCrash() + "), step skipped, the game is fine");
		return false;
	}

	bool NeedDumperFolder()
	{
		if (!Generator::GetDumperFolder().empty())
			return true;

		Log::StepSkipped("no output folder, the C++ SDK step never created it");
		return false;
	}

	[[noreturn]] void Unload(HMODULE Module)
	{
		std::cerr << "\nUnloading Cyanide, the game keeps running.\n";

		Log::Shutdown();
		FreeLibraryAndExitThread(Module, 0);
	}

	[[noreturn]] void WaitForUnload(HMODULE Module)
	{
		std::cerr << "\nPress F6 to unload (the game keeps running)\n\n";

		while (true)
		{
			if ((GetAsyncKeyState(VK_F6) & 1) || Settings::Config::bShouldAutoUnload || Log::WasConsoleClosed())
				Unload(Module);

			Sleep(100);
		}
	}
}

DWORD MainThread(HMODULE Module)
{
	Log::Init();
	std::cerr << std::boolalpha << std::hex;

	std::cerr << "Initializing [Cyanide]\n";

	Settings::Config::Load();
	Log::OpenFile(Settings::Generator::SDKGenerationPath, Settings::Config::LogFilePath);
	Settings::Config::DelayDumperStart();

	Log::BeginSteps(11);

	const bool bEngineOk = RunStep("Engine core", [] { Generator::InitEngineCore(); });

	if (!bEngineOk || Off::InSDK::Name::bFailedToResolveNames)
	{
		std::cerr << "[FAIL] Aborted before generation. No SDK was written.\n";
		Log::EndSteps();
		WaitForUnload(Module);
	}

	if (!RunStep("Reflection setup", [] { Generator::InitInternal(); FetchGameNameAndVersion(); }))
	{
		std::cerr << "[FAIL] Aborted, the reflection layer did not come up. No SDK was written.\n";
		Log::EndSteps();
		WaitForUnload(Module);
	}

	Log::SetVersion(Settings::Generator::GameVersion);

	std::cerr << "GameName: " << Settings::Generator::GameName << "\n";
	std::cerr << "GameVersion: " << Settings::Generator::GameVersion << "\n";
	std::cerr << "FolderName: " << (Settings::Generator::GameVersion + '-' + Settings::Generator::GameName) << "\n";

	RunStep("SDK self-check", [] { SdkCheck::Run(); });
	RunStep("Native functions", [] { NativeFunctions::Resolve(); });

	RunStep("C++ SDK", [] { Generator::Generate<CppGenerator>(); });
	Log::SetMirrorFolder(Generator::GetDumperFolder());

	RunStep("Mappings (usmap)", [] { Generator::Generate<MappingGenerator>(); });
	RunStep("IDA mappings", [] { Generator::Generate<IDAMappingGenerator>(); });
	RunStep("Dumpspace", [] { Generator::Generate<DumpspaceGenerator>(); });
	Log::SetMirrorFolder(Generator::GetDumperFolder());

	RunStep("Game offsets", [] {
		if (NeedDumperFolder())
			GameOffsets::Dump(Generator::GetDumperFolder(), Settings::Generator::GameVersion);
	});

	RunStep("Game content", [] {
		if (NeedDumperFolder())
			ContentDump::Run(Generator::GetDumperFolder());
	});

	RunStep("Reports", [] {
		if (!NeedDumperFolder())
			return;

		NativeFunctions::Write(Generator::GetDumperFolder());
		SdkCheck::Write(Generator::GetDumperFolder());
	});

	Log::EndSteps();

	if (Settings::Debug::bExecuteSDKTestScript)
	{
		/* Executes a python script to test if the SDK compiles correctly. */
		CppGenerator::ExecuteSDKCompilationTestScript();
	}

	WaitForUnload(Module);
}

BOOL APIENTRY DllMain(HMODULE hModule, DWORD reason, LPVOID lpReserved)
{
	switch (reason)
	{
	case DLL_PROCESS_ATTACH:
		CreateThread(0, 0, (LPTHREAD_START_ROUTINE)MainThread, hModule, 0, 0);
		break;
	}

	return TRUE;
}
