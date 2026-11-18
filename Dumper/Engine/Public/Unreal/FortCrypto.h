#pragma once

#include <cstdint>
#include <cstring>
#include <Windows.h>

namespace FortCrypto
{
	inline bool bEnabled = false;

	constexpr int32_t GObjects = 0x178025B8;
	constexpr int32_t AppendString = 0x2698AB4;
	constexpr int32_t ElementsPerChunk = 0x10000;
	constexpr int32_t FUObjectItemSize = 0x20;
	constexpr int32_t FUObjectItemObject = 0x8;

	inline uint32_t Ror32(uint32_t Value, int Count)
	{
		return (Value >> Count) | (Value << (32 - Count));
	}

	inline bool Detect()
	{
		uint8_t* Base = reinterpret_cast<uint8_t*>(GetModuleHandleW(nullptr));
		IMAGE_NT_HEADERS* Nt = reinterpret_cast<IMAGE_NT_HEADERS*>(Base + reinterpret_cast<IMAGE_DOS_HEADER*>(Base)->e_lfanew);
		IMAGE_SECTION_HEADER* Section = IMAGE_FIRST_SECTION(Nt);

		static constexpr char Needle[] = "++Fortnite+Release-34.40-CL-41753727";
		constexpr size_t NeedleLength = sizeof(Needle) - 1;

		for (int i = 0; i < Nt->FileHeader.NumberOfSections; i++)
		{
			if (strncmp(reinterpret_cast<const char*>(Section[i].Name), ".rdata", 8) != 0)
				continue;

			const uint8_t* Start = Base + Section[i].VirtualAddress;
			const size_t Size = Section[i].Misc.VirtualSize;

			for (size_t j = 0; j + NeedleLength <= Size; j++)
			{
				if (Start[j] == '+' && memcmp(Start + j, Needle, NeedleLength) == 0)
				{
					bEnabled = true;
					return true;
				}
			}
		}

		return false;
	}

	inline bool IsBadPtr(const void* Ptr)
	{
		const uintptr_t Value = reinterpret_cast<uintptr_t>(Ptr);

		if (Value < 0x10000 || Value > 0x7FFFFFFFFFFF || (Value & 0x7))
			return true;

		MEMORY_BASIC_INFORMATION Info;
		if (!VirtualQuery(Ptr, &Info, sizeof(Info)) || Info.State != MEM_COMMIT || (Info.Protect & (PAGE_NOACCESS | PAGE_GUARD)))
			return true;

		return false;
	}

	inline int32_t ObjectIndex(uint32_t Stored)
	{
		return static_cast<int32_t>(Ror32(Stored, 3) - 0xF4F65A2Eu);
	}

	inline int32_t NumElements(uint32_t Stored)
	{
		return static_cast<int32_t>(Ror32(Stored, 3) + 0x93E9A9AAu);
	}

	inline uint8_t** Chunks(uint64_t Stored)
	{
		return reinterpret_cast<uint8_t**>(~Stored ^ 0xAF96B086ull);
	}

	inline void* ItemObject(uint64_t Stored)
	{
		const uint64_t Decoded = Stored ^ 0xFFFFFFFF232FCB19ull;
		return Stored && Decoded ? reinterpret_cast<void*>(Decoded) : nullptr;
	}

	inline void* FieldPtr(uint64_t Stored)
	{
		if (!Stored)
			return nullptr;

		const uint64_t Decoded = ((Stored - 1) ^ 0xFFFFFFFF3BAD836Full) + 1;
		return Decoded ? reinterpret_cast<void*>(Decoded) : nullptr;
	}

	inline void* AutoFieldPtr(uint64_t Stored)
	{
		if (!Stored || !IsBadPtr(reinterpret_cast<void*>(Stored)))
			return reinterpret_cast<void*>(Stored);

		void* Decoded = FieldPtr(Stored);
		return IsBadPtr(Decoded) ? nullptr : Decoded;
	}

	inline void* FieldClass(uint64_t Stored)
	{
		return Stored ? reinterpret_cast<void*>(Stored ^ 0xFFFFFFFF923112ABull) : nullptr;
	}

	inline int32_t StructSize(uint32_t Stored)
	{
		return static_cast<int32_t>(Ror32(Stored, 3) - 0x1CA50DE6u);
	}

	inline int32_t PropertyOffset(uint32_t Stored)
	{
		return static_cast<int32_t>(Ror32(Stored, 3) + 0x50637830u);
	}

	inline int32_t ElementSize(uint32_t Stored)
	{
		return static_cast<int32_t>(Ror32(Stored, 3) - 0x938720F0u);
	}

	inline uint64_t PropertyFlags(uint64_t Stored)
	{
		return ~Stored ^ 0xA6F98E78ull;
	}

	inline uint64_t CastFlags(uint64_t Stored)
	{
		return ~Stored ^ 0x6CCF0F58ull;
	}
}
