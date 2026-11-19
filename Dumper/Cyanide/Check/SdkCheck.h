#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace SdkCheck
{
	enum class EStatus
	{
		Pass,
		Warn,
		Fail,
	};

	struct FResult
	{
		std::string Name;
		EStatus Status;
		std::string Detail;
	};

	const std::vector<FResult>& Run();
	const std::vector<FResult>& GetResults();

	int32_t NumWithStatus(EStatus Status);

	void Write(const std::filesystem::path& DumperFolder);
}
