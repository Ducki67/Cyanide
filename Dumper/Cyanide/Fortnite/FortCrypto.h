#pragma once

#include <cstdint>
#include <cstring>
#include <Windows.h>

#include "Cyanide/Fortnite/Profiles.h"

namespace FortCrypto
{
	inline bool bEnabled = false;
	inline const FBuildProfile* Active = nullptr;

	inline bool FindInSection(const char* SectionName, const char* Needle)
	{
		uint8_t* Base = reinterpret_cast<uint8_t*>(GetModuleHandleW(nullptr));
		IMAGE_NT_HEADERS* Nt = reinterpret_cast<IMAGE_NT_HEADERS*>(Base + reinterpret_cast<IMAGE_DOS_HEADER*>(Base)->e_lfanew);
		IMAGE_SECTION_HEADER* Section = IMAGE_FIRST_SECTION(Nt);

		const size_t NeedleLength = strlen(Needle);

		for (int i = 0; i < Nt->FileHeader.NumberOfSections; i++)
		{
			if (strncmp(reinterpret_cast<const char*>(Section[i].Name), SectionName, 8) != 0)
				continue;

			const uint8_t* Start = Base + Section[i].VirtualAddress;
			const size_t Size = Section[i].Misc.VirtualSize;

			for (size_t j = 0; j + NeedleLength <= Size; j++)
			{
				if (Start[j] == static_cast<uint8_t>(Needle[0]) && memcmp(Start + j, Needle, NeedleLength) == 0)
					return true;
			}
		}

		return false;
	}

	inline void Use(const FBuildProfile* Profile)
	{
		Active = Profile;
		bEnabled = Profile != nullptr;
	}

	inline bool Detect()
	{
		for (const FBuildProfile& Profile : Profiles)
		{
			if (FindInSection(".rdata", Profile.BuildString))
			{
				Use(&Profile);
				return true;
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

	inline int32_t ObjectIndex(uint32_t Stored) { return static_cast<int32_t>(Apply<uint32_t>(Active->ObjectIndex, Stored)); }
	inline int32_t NumElements(uint32_t Stored) { return static_cast<int32_t>(Apply<uint32_t>(Active->NumElements, Stored)); }
	inline int32_t StructSize(uint32_t Stored) { return static_cast<int32_t>(Apply<uint32_t>(Active->StructSize, Stored)); }
	inline int32_t PropertyOffset(uint32_t Stored) { return static_cast<int32_t>(Apply<uint32_t>(Active->PropertyOffset, Stored)); }
	inline int32_t ElementSize(uint32_t Stored) { return static_cast<int32_t>(Apply<uint32_t>(Active->ElementSize, Stored)); }

	inline uint64_t PropertyFlags(uint64_t Stored) { return Apply<uint64_t>(Active->PropertyFlags, Stored); }
	inline uint64_t CastFlags(uint64_t Stored) { return Apply<uint64_t>(Active->CastFlags, Stored); }

	inline void* DecodePtr(const FCipher& Cipher, uint64_t Stored)
	{
		return Stored ? reinterpret_cast<void*>(Apply<uint64_t>(Cipher, Stored)) : nullptr;
	}

	inline uint8_t** Chunks(uint64_t Stored) { return reinterpret_cast<uint8_t**>(DecodePtr(Active->Chunks, Stored)); }
	inline void* ItemObject(uint64_t Stored) { return DecodePtr(Active->ItemObject, Stored); }
	inline void* FieldPtr(uint64_t Stored) { return DecodePtr(Active->FieldPtr, Stored); }
	inline void* FieldClass(uint64_t Stored) { return DecodePtr(Active->FieldClass, Stored); }

	inline void* AutoFieldPtr(uint64_t Stored)
	{
		if (!Stored || !IsBadPtr(reinterpret_cast<void*>(Stored)))
			return reinterpret_cast<void*>(Stored);

		void* Decoded = FieldPtr(Stored);
		return IsBadPtr(Decoded) ? nullptr : Decoded;
	}
}
