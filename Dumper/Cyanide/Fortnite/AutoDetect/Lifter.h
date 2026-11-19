#pragma once

#include <cstdint>
#include <vector>

#include "Cyanide/Fortnite/Cipher.h"

namespace Lifter
{
	struct FImage
	{
		uintptr_t Base = 0;
		uintptr_t TextStart = 0;
		uintptr_t TextEnd = 0;

		const uint32_t* Functions = nullptr;
		size_t NumFunctions = 0;
		size_t FunctionStride = 3;
	};

	struct FChain
	{
		uint8_t Width = 0;
		bool bRipRelative = false;
		int64_t Source = 0;
		FortCrypto::FCipher Cipher;
		uint32_t Count = 0;
	};

	FImage CurrentModule();
	FImage FromMapped(uintptr_t MappedBase);

	std::vector<FChain> LiftAll(const FImage& Image);

	bool SameFunction(const FortCrypto::FCipher& A, const FortCrypto::FCipher& B, uint8_t Width);
}
