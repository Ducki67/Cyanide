#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace GameOffsets
{
	struct FResult
	{
		const char* Group;
		const char* Name;
		uint64_t Rva;
		bool bScanned;
	};

	std::vector<FResult> Find(double EngineVersion, double FortniteVersion, uint64_t CL);

	/* Finds the engine and gameserver functions a Fortnite gameserver needs to get in-game, and writes GameOffsets.h/.json/.txt into Folder. */
	void Dump(const std::filesystem::path& Folder, const std::string& GameVersion);
}
