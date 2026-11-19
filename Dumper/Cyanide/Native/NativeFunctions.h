#pragma once

#include <cstdint>
#include <filesystem>
#include <string>

namespace NativeFunctions
{
	enum class EKind : uint8_t
	{
		Direct,
		Virtual,
		Inlined,
		Unknown,
	};

	struct FInfo
	{
		std::string Class;
		std::string Function;
		uintptr_t Exec = 0;
		uintptr_t Impl = 0;
		int32_t VtableOffset = -1;
		EKind Kind = EKind::Unknown;
	};

	void Resolve();

	std::string Comment(const void* UFunction);

	void Write(const std::filesystem::path& DumperFolder);
}
