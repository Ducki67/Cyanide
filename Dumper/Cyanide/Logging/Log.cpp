#include <Windows.h>

#include <chrono>
#include <cstdarg>
#include <cstdio>
#include <ctime>
#include <format>
#include <fstream>
#include <iostream>
#include <streambuf>
#include <string>
#include <vector>

#include "Cyanide/Logging/Log.h"

namespace Log
{
	namespace
	{
		using Clock = std::chrono::steady_clock;

		enum EColor : WORD
		{
			Gray = 7,
			Dark = 8,
			Green = 10,
			Cyan = 11,
			Red = 12,
			Yellow = 14,
			White = 15,
		};

		enum class EResult
		{
			Ok,
			Failed,
			Skipped,
		};

		struct FStep
		{
			std::string Name;
			double Seconds = 0.0;
			EResult Result = EResult::Ok;
			std::string Note;
		};

		SRWLOCK Lock = SRWLOCK_INIT;
		HANDLE ConsoleOut = INVALID_HANDLE_VALUE;
		bool bConsoleAlive = false;
		volatile LONG bConsoleClosed = 0;

		Clock::time_point StartTime = Clock::now();
		std::ofstream File;
		std::filesystem::path FilePath;
		std::filesystem::path MirrorFolder;
		std::vector<std::string> EarlyLines;

		std::streambuf* OldCerr = nullptr;
		std::streambuf* OldCout = nullptr;

		std::string Version;
		std::string CurrentStep;
		std::vector<FStep> Steps;
		int TotalSteps = 0;
		bool bStepOpen = false;
		Clock::time_point StepStart;

		std::string Elapsed(Clock::time_point From)
		{
			const auto Ms = std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - From).count();
			return std::format("{:02}:{:02}", Ms / 60000, (Ms / 1000) % 60);
		}

		std::string WallClock()
		{
			SYSTEMTIME T;
			GetLocalTime(&T);
			return std::format("{:02}:{:02}:{:02}.{:03}", T.wHour, T.wMinute, T.wSecond, T.wMilliseconds);
		}

		std::string Lower(std::string S)
		{
			for (char& C : S)
				C = static_cast<char>(tolower(static_cast<unsigned char>(C)));
			return S;
		}

		bool Has(const std::string& S, const char* Needle)
		{
			return S.find(Needle) != std::string::npos;
		}

		WORD PickColor(const std::string& Line)
		{
			if (Line.starts_with("=="))
				return Cyan;

			const std::string L = Lower(Line);

			if (Has(L, "[fail]") || Has(L, "crashed"))
				return Red;
			if (Has(L, "[warn]"))
				return Yellow;
			if (Has(L, "[pass]") || Has(L, "[ ok ]"))
				return Green;
			if (Has(L, " passed,"))
				return Has(L, " 0 failed") ? Green : Red;
			if (Has(L, "[skip]"))
				return Yellow;
			if (Has(L, "error") || Has(L, "failed") || Has(L, "aborted") || Has(L, "couldn't") || Has(L, "could not") || Has(L, "invalid"))
				return Red;
			if (Has(L, "warning") || Has(L, "not found") || Has(L, "skipped") || Has(L, "0x-1"))
				return Yellow;
			if (Has(L, "took (") || Has(L, "done") || Has(L, "success") || Has(L, "saved"))
				return Green;

			return Gray;
		}

		void ConsoleWrite(const std::string& Text, WORD Color)
		{
			if (!bConsoleAlive || Text.empty())
				return;

			const int WideLen = MultiByteToWideChar(CP_UTF8, 0, Text.data(), static_cast<int>(Text.size()), nullptr, 0);
			if (WideLen <= 0)
				return;

			std::wstring Wide(WideLen, L'\0');
			MultiByteToWideChar(CP_UTF8, 0, Text.data(), static_cast<int>(Text.size()), Wide.data(), WideLen);

			SetConsoleTextAttribute(ConsoleOut, Color);
			DWORD Written = 0;
			WriteConsoleW(ConsoleOut, Wide.data(), static_cast<DWORD>(Wide.size()), &Written, nullptr);
		}

		void FileWrite(const std::string& Line)
		{
			if (!File.is_open())
			{
				EarlyLines.push_back(Line);
				return;
			}

			File << Line << '\n';
			File.flush();
		}

		void UpdateTitle()
		{
			if (!bConsoleAlive)
				return;

			std::string Title = "Cyanide";
			if (!Version.empty())
				Title += " | " + Version;
			if (!CurrentStep.empty())
				Title += " | " + CurrentStep;

			SetConsoleTitleA(Title.c_str());
		}

		void EmitLineLocked(const std::string& Line)
		{
			if (Line.empty())
			{
				ConsoleWrite("\n", Gray);
				FileWrite("");
				return;
			}

			ConsoleWrite("[" + Elapsed(StartTime) + "] ", Dark);
			ConsoleWrite(Line + "\n", PickColor(Line));

			if (bConsoleAlive)
				SetConsoleTextAttribute(ConsoleOut, Gray);

			FileWrite("[" + WallClock() + "] " + Line);
		}

		class FTeeBuf : public std::streambuf
		{
		private:
			std::string Pending;

		private:
			void Put(char C)
			{
				if (C == '\r')
					return;

				if (C == '\n')
				{
					EmitLineLocked(Pending);
					Pending.clear();
					return;
				}

				Pending.push_back(C);
			}

		public:
			void FlushPending()
			{
				if (!Pending.empty())
				{
					EmitLineLocked(Pending);
					Pending.clear();
				}
			}

		protected:
			int_type overflow(int_type C) override
			{
				if (C == traits_type::eof())
					return traits_type::not_eof(C);

				AcquireSRWLockExclusive(&Lock);
				Put(static_cast<char>(C));
				ReleaseSRWLockExclusive(&Lock);

				return C;
			}

			std::streamsize xsputn(const char* S, std::streamsize N) override
			{
				AcquireSRWLockExclusive(&Lock);
				for (std::streamsize i = 0; i < N; i++)
					Put(S[i]);
				ReleaseSRWLockExclusive(&Lock);

				return N;
			}

			int sync() override
			{
				return 0;
			}
		};

		FTeeBuf TeeBuf;

		BOOL WINAPI CtrlHandler(DWORD Type)
		{
			switch (Type)
			{
			case CTRL_C_EVENT:
			case CTRL_BREAK_EVENT:
				return TRUE;

			case CTRL_CLOSE_EVENT:
				InterlockedExchange(&bConsoleClosed, 1);

				AcquireSRWLockExclusive(&Lock);
				FileWrite("[" + WallClock() + "] Console window was closed. Detaching from it so the game keeps running, the log file keeps going.");
				bConsoleAlive = false;
				ReleaseSRWLockExclusive(&Lock);

				FreeConsole();
				ExitThread(0);

			default:
				return FALSE;
			}
		}

		void CopyToMirror()
		{
			if (MirrorFolder.empty() || FilePath.empty())
				return;

			std::error_code Ec;
			std::filesystem::copy_file(FilePath, MirrorFolder / "Cyanide.log", std::filesystem::copy_options::overwrite_existing, Ec);
		}

		void CloseStepLocked()
		{
			if (!bStepOpen)
				return;

			Steps.back().Seconds = std::chrono::duration<double>(Clock::now() - StepStart).count();
			bStepOpen = false;
		}
	}

	void Init()
	{
		StartTime = Clock::now();

		AllocConsole();

		ConsoleOut = CreateFileW(L"CONOUT$", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
		bConsoleAlive = ConsoleOut != INVALID_HANDLE_VALUE;

		HANDLE ConsoleIn = CreateFileW(L"CONIN$", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
		if (ConsoleIn != INVALID_HANDLE_VALUE)
		{
			DWORD Mode = 0;
			if (GetConsoleMode(ConsoleIn, &Mode))
				SetConsoleMode(ConsoleIn, (Mode & ~ENABLE_QUICK_EDIT_MODE) | ENABLE_EXTENDED_FLAGS);

			CloseHandle(ConsoleIn);
		}

		if (bConsoleAlive)
		{
			CONSOLE_SCREEN_BUFFER_INFO Info;
			if (GetConsoleScreenBufferInfo(ConsoleOut, &Info) && Info.dwSize.Y < 9999)
			{
				Info.dwSize.Y = 9999;
				SetConsoleScreenBufferSize(ConsoleOut, Info.dwSize);
			}
		}

		SetConsoleCtrlHandler(CtrlHandler, TRUE);

		if (HWND Window = GetConsoleWindow())
		{
			if (HMENU Menu = GetSystemMenu(Window, FALSE))
				DeleteMenu(Menu, SC_CLOSE, MF_BYCOMMAND);
		}

		OldCerr = std::cerr.rdbuf(&TeeBuf);
		OldCout = std::cout.rdbuf(&TeeBuf);
		std::cerr.clear();
		std::cout.clear();

		UpdateTitle();
	}

	void OpenFile(const std::filesystem::path& Root, const std::string& Override)
	{
		std::error_code Ec;

		SYSTEMTIME T;
		GetLocalTime(&T);
		const std::string Name = std::format("Cyanide_{:04}-{:02}-{:02}_{:02}-{:02}-{:02}.log", T.wYear, T.wMonth, T.wDay, T.wHour, T.wMinute, T.wSecond);

		const std::filesystem::path Target = Override.empty() ? Root / "Cyanide-Logs" / Name : std::filesystem::path(Override);
		const std::filesystem::path Dir = Target.parent_path();
		std::filesystem::create_directories(Dir, Ec);

		AcquireSRWLockExclusive(&Lock);

		FilePath = Target;
		File.open(FilePath, std::ios::out | std::ios::trunc);

		if (File.is_open())
		{
			for (const std::string& Line : EarlyLines)
				File << Line << '\n';
			File.flush();
		}

		EarlyLines.clear();

		ReleaseSRWLockExclusive(&Lock);

		if (File.is_open())
			std::cerr << "Log file: " << FilePath.generic_string() << "\n";
		else
			std::cerr << "[WARN] Could not open a log file in " << Dir.generic_string() << ", logging to the console only.\n";
	}

	void SetMirrorFolder(const std::filesystem::path& Folder)
	{
		AcquireSRWLockExclusive(&Lock);
		MirrorFolder = Folder;
		ReleaseSRWLockExclusive(&Lock);
	}

	void SetVersion(const std::string& NewVersion)
	{
		AcquireSRWLockExclusive(&Lock);
		Version = NewVersion;
		UpdateTitle();
		ReleaseSRWLockExclusive(&Lock);
	}

	void Printf(const char* Fmt, ...)
	{
		char Buffer[2048];

		va_list Args;
		va_start(Args, Fmt);
		vsnprintf(Buffer, sizeof(Buffer), Fmt, Args);
		va_end(Args);

		std::cerr << Buffer;
	}

	void BeginSteps(int Total)
	{
		TotalSteps = Total;
	}

	void Step(const std::string& Name)
	{
		AcquireSRWLockExclusive(&Lock);

		TeeBuf.FlushPending();
		CloseStepLocked();

		Steps.push_back({ Name });
		bStepOpen = true;
		StepStart = Clock::now();
		CurrentStep = std::format("[{}/{}] {}", Steps.size(), TotalSteps, Name);
		UpdateTitle();

		ReleaseSRWLockExclusive(&Lock);

		std::cerr << "\n== " << CurrentStep << " ==\n";
	}

	void StepFailed(const std::string& Note)
	{
		AcquireSRWLockExclusive(&Lock);
		if (!Steps.empty())
		{
			Steps.back().Result = EResult::Failed;
			Steps.back().Note = Note;
		}
		ReleaseSRWLockExclusive(&Lock);

		std::cerr << "[FAIL] " << Note << "\n";
	}

	void StepSkipped(const std::string& Note)
	{
		AcquireSRWLockExclusive(&Lock);
		if (!Steps.empty())
		{
			Steps.back().Result = EResult::Skipped;
			Steps.back().Note = Note;
		}
		ReleaseSRWLockExclusive(&Lock);

		std::cerr << "[SKIP] " << Note << "\n";
	}

	void EndSteps()
	{
		AcquireSRWLockExclusive(&Lock);
		TeeBuf.FlushPending();
		CloseStepLocked();
		CurrentStep = "done";
		UpdateTitle();
		const std::vector<FStep> Copy = Steps;
		ReleaseSRWLockExclusive(&Lock);

		int NumFailed = 0;

		std::cerr << "\n== Summary ==\n";

		for (const FStep& S : Copy)
		{
			const char* Tag = S.Result == EResult::Ok ? "[ OK ]" : S.Result == EResult::Failed ? "[FAIL]" : "[SKIP]";
			NumFailed += S.Result == EResult::Failed;

			std::string Line = std::format("{} {:<22} {:>8.1f}s", Tag, S.Name, S.Seconds);
			if (!S.Note.empty())
				Line += "  " + S.Note;

			std::cerr << Line << "\n";
		}

		std::cerr << std::format("Total {} ({} step(s) failed)\n", Elapsed(StartTime), NumFailed);

		if (!MirrorFolder.empty())
			std::cerr << "Log saved to " << (MirrorFolder / "Cyanide.log").generic_string() << "\n";

		AcquireSRWLockExclusive(&Lock);
		CopyToMirror();
		ReleaseSRWLockExclusive(&Lock);
	}

	bool WasConsoleClosed()
	{
		return bConsoleClosed != 0;
	}

	const std::filesystem::path& GetFilePath()
	{
		return FilePath;
	}

	void Shutdown()
	{
		AcquireSRWLockExclusive(&Lock);

		TeeBuf.FlushPending();

		if (OldCerr)
			std::cerr.rdbuf(OldCerr);
		if (OldCout)
			std::cout.rdbuf(OldCout);

		CopyToMirror();

		if (File.is_open())
			File.close();

		const bool bDetach = bConsoleAlive;
		bConsoleAlive = false;

		ReleaseSRWLockExclusive(&Lock);

		SetConsoleCtrlHandler(CtrlHandler, FALSE);

		if (bDetach)
		{
			CloseHandle(ConsoleOut);
			ConsoleOut = INVALID_HANDLE_VALUE;
			FreeConsole();
		}
	}
}
