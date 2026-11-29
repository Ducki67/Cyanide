#pragma once

#include <cstdint>

namespace KnownBuilds
{
	struct FEntry
	{
		uint32_t CL;
		const char* Name;
		uint32_t Rva;
		uint8_t Source;
	};

	inline constexpr FEntry Entries[] =
	{
		{ 0, "", 0, 0 },
	};
}
