#pragma once

#include <filesystem>
#include <string>

namespace Log
{
	void Init();
	void OpenFile(const std::filesystem::path& Root, const std::string& Override);
	void SetMirrorFolder(const std::filesystem::path& Folder);
	void SetVersion(const std::string& Version);

	void Printf(const char* Fmt, ...);

	void BeginSteps(int Total);
	void Step(const std::string& Name);
	void StepFailed(const std::string& Note);
	void StepSkipped(const std::string& Note);
	void EndSteps();

	bool WasConsoleClosed();
	const std::filesystem::path& GetFilePath();

	void Shutdown();
}
