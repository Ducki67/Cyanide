#pragma once

#include <cstdint>
#include <cstring>
#include <Windows.h>

namespace FortCrypto
{
	struct FCipher32
	{
		bool bNot = false;
		uint32_t Xor = 0x0;
		int32_t Ror = 0x0;
		uint32_t Add = 0x0;
	};

	struct FCipher64
	{
		bool bNot = false;
		uint64_t Xor = 0x0;
		uint64_t Bias = 0x0;
	};

	struct FLayout
	{
		int32_t UObjectFlags, UObjectName, UObjectOuter, UObjectIndex, UObjectClass;
		int32_t UClassCastFlags;
		int32_t UFieldNext;
		int32_t UStructChildrenFallback, UStructSuperFallback, UStructChildProperties, UStructMinAlignment, UStructSize;
		int32_t FFieldClass, FFieldNext, FFieldOwner, FFieldFlags, FFieldName;
		int32_t FFieldClassId, FFieldClassSuper, FFieldClassFlags, FFieldClassCastFlags, FFieldClassName;
		int32_t PropertyArrayDim, PropertyElementSize, PropertyOffset, PropertyFlags, PropertySize;
		int32_t BoolFieldMask, BoolByteOffset;
	};

	struct FBuildProfile
	{
		const char* Name;
		const char* BuildString;

		int32_t GObjects;
		int32_t AppendString;
		int32_t ElementsPerChunk;
		int32_t FUObjectItemSize;
		int32_t FUObjectItemObject;
		int32_t NumElementsOffset;

		FCipher32 ObjectIndex;
		FCipher32 NumElements;
		FCipher32 StructSize;
		FCipher32 PropertyOffset;
		FCipher32 ElementSize;

		FCipher64 Chunks;
		FCipher64 ItemObject;
		FCipher64 FieldPtr;
		FCipher64 FieldClass;
		FCipher64 PropertyFlags;
		FCipher64 CastFlags;

		FLayout Layout;
	};

	inline constexpr FBuildProfile Profiles[] =
	{
		{
			.Name = "34.40",
			.BuildString = "++Fortnite+Release-34.40-CL-41753727",

			.GObjects = 0x178025B8,
			.AppendString = 0x2698AB4,
			.ElementsPerChunk = 0x10000,
			.FUObjectItemSize = 0x20,
			.FUObjectItemObject = 0x8,
			.NumElementsOffset = 0x8,

			.ObjectIndex = { .Ror = 3, .Add = 0u - 0xF4F65A2Eu },
			.NumElements = { .Ror = 3, .Add = 0x93E9A9AAu },
			.StructSize = { .Ror = 3, .Add = 0u - 0x1CA50DE6u },
			.PropertyOffset = { .Ror = 3, .Add = 0x50637830u },
			.ElementSize = { .Ror = 3, .Add = 0u - 0x938720F0u },

			.Chunks = { .bNot = true, .Xor = 0xAF96B086ull },
			.ItemObject = { .Xor = 0xFFFFFFFF232FCB19ull },
			.FieldPtr = { .Xor = 0xFFFFFFFF3BAD836Full, .Bias = 0x1 },
			.FieldClass = { .Xor = 0xFFFFFFFF923112ABull },
			.PropertyFlags = { .bNot = true, .Xor = 0xA6F98E78ull },
			.CastFlags = { .bNot = true, .Xor = 0x6CCF0F58ull },

			.Layout =
			{
				.UObjectFlags = 0x8, .UObjectName = 0xC, .UObjectOuter = 0x10, .UObjectIndex = 0x18, .UObjectClass = 0x20,
				.UClassCastFlags = 0x118,
				.UFieldNext = 0x28,
				.UStructChildrenFallback = 0x50, .UStructSuperFallback = 0x40, .UStructChildProperties = 0x48, .UStructMinAlignment = 0x58, .UStructSize = 0x5C,
				.FFieldClass = 0x08, .FFieldNext = 0x10, .FFieldOwner = 0x18, .FFieldFlags = 0x20, .FFieldName = 0x24,
				.FFieldClassId = 0x08, .FFieldClassSuper = 0x10, .FFieldClassFlags = 0x18, .FFieldClassCastFlags = 0x30, .FFieldClassName = 0x38,
				.PropertyArrayDim = 0x28, .PropertyElementSize = 0x2C, .PropertyOffset = 0x3C, .PropertyFlags = 0x40, .PropertySize = 0x68,
				.BoolFieldMask = 0x6A, .BoolByteOffset = 0x6B,
			},
		},
		{
			.Name = "34.30",
			.BuildString = "++Fortnite+Release-34.30-CL-41588354",

			.GObjects = 0x16D7D6D0,
			.AppendString = 0x203FB94,
			.ElementsPerChunk = 0x10000,
			.FUObjectItemSize = 0x20,
			.FUObjectItemObject = 0x8,
			.NumElementsOffset = 0x1C,

			.ObjectIndex = { .Xor = 0xA5A59257u, .Ror = 14 },
			.NumElements = { .Xor = 0xDEC7D55Bu, .Ror = 14 },
			.StructSize = { .Xor = 0xE44E583Bu, .Ror = 14 },
			.PropertyOffset = { .Xor = 0x88C13BF5u, .Ror = 14 },
			.ElementSize = { .Xor = 0x891470D5u, .Ror = 14 },

			.Chunks = { .bNot = true, .Xor = 0x9EFBD667ull },
			.ItemObject = { .Xor = 0xFFFFFFFF14618214ull },
			.FieldPtr = { .Xor = 0xFFFFFFFF783862AAull, .Bias = 0x1 },
			.FieldClass = { .Xor = 0xFFFFFFFF7D187BCAull },
			.PropertyFlags = { .bNot = true, .Xor = 0xC90A0A39ull },
			.CastFlags = { .bNot = true, .Xor = 0x6D17A217ull },

			.Layout =
			{
				.UObjectFlags = 0xC, .UObjectName = 0x8, .UObjectOuter = 0x20, .UObjectIndex = 0x18, .UObjectClass = 0x10,
				.UClassCastFlags = 0x1F8,
				.UFieldNext = 0x28,
				.UStructChildrenFallback = 0x68, .UStructSuperFallback = 0x40, .UStructChildProperties = 0x78, .UStructMinAlignment = 0x64, .UStructSize = 0x60,
				.FFieldClass = 0x18, .FFieldNext = 0x10, .FFieldOwner = 0x08, .FFieldFlags = 0x24, .FFieldName = 0x20,
				.FFieldClassId = 0x20, .FFieldClassSuper = 0x30, .FFieldClassFlags = 0x18, .FFieldClassCastFlags = 0x10, .FFieldClassName = 0x00,
				.PropertyArrayDim = 0x28, .PropertyElementSize = 0x2C, .PropertyOffset = 0x3C, .PropertyFlags = 0x30, .PropertySize = 0x68,
				.BoolFieldMask = 0x68, .BoolByteOffset = 0x6A,
			},
		},
	};

	inline bool bEnabled = false;
	inline const FBuildProfile* Active = nullptr;

	inline uint32_t Ror32(uint32_t Value, int32_t Count)
	{
		Count &= 31;
		return Count ? (Value >> Count) | (Value << (32 - Count)) : Value;
	}

	inline uint32_t Decode(const FCipher32& C, uint32_t Stored)
	{
		return Ror32((C.bNot ? ~Stored : Stored) ^ C.Xor, C.Ror) + C.Add;
	}

	inline uint64_t Decode(const FCipher64& C, uint64_t Stored)
	{
		return (((C.bNot ? ~Stored : Stored) - C.Bias) ^ C.Xor) + C.Bias;
	}

	inline bool Detect()
	{
		uint8_t* Base = reinterpret_cast<uint8_t*>(GetModuleHandleW(nullptr));
		IMAGE_NT_HEADERS* Nt = reinterpret_cast<IMAGE_NT_HEADERS*>(Base + reinterpret_cast<IMAGE_DOS_HEADER*>(Base)->e_lfanew);
		IMAGE_SECTION_HEADER* Section = IMAGE_FIRST_SECTION(Nt);

		for (int i = 0; i < Nt->FileHeader.NumberOfSections; i++)
		{
			if (strncmp(reinterpret_cast<const char*>(Section[i].Name), ".rdata", 8) != 0)
				continue;

			const uint8_t* Start = Base + Section[i].VirtualAddress;
			const size_t Size = Section[i].Misc.VirtualSize;

			for (const FBuildProfile& Profile : Profiles)
			{
				const size_t NeedleLength = strlen(Profile.BuildString);

				for (size_t j = 0; j + NeedleLength <= Size; j++)
				{
					if (Start[j] == '+' && memcmp(Start + j, Profile.BuildString, NeedleLength) == 0)
					{
						Active = &Profile;
						bEnabled = true;
						return true;
					}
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

	inline int32_t ObjectIndex(uint32_t Stored) { return static_cast<int32_t>(Decode(Active->ObjectIndex, Stored)); }
	inline int32_t NumElements(uint32_t Stored) { return static_cast<int32_t>(Decode(Active->NumElements, Stored)); }
	inline int32_t StructSize(uint32_t Stored) { return static_cast<int32_t>(Decode(Active->StructSize, Stored)); }
	inline int32_t PropertyOffset(uint32_t Stored) { return static_cast<int32_t>(Decode(Active->PropertyOffset, Stored)); }
	inline int32_t ElementSize(uint32_t Stored) { return static_cast<int32_t>(Decode(Active->ElementSize, Stored)); }

	inline uint8_t** Chunks(uint64_t Stored) { return reinterpret_cast<uint8_t**>(Decode(Active->Chunks, Stored)); }
	inline uint64_t PropertyFlags(uint64_t Stored) { return Decode(Active->PropertyFlags, Stored); }
	inline uint64_t CastFlags(uint64_t Stored) { return Decode(Active->CastFlags, Stored); }

	inline void* ItemObject(uint64_t Stored)
	{
		const uint64_t Decoded = Decode(Active->ItemObject, Stored);
		return Stored && Decoded ? reinterpret_cast<void*>(Decoded) : nullptr;
	}

	inline void* FieldPtr(uint64_t Stored)
	{
		if (!Stored)
			return nullptr;

		const uint64_t Decoded = Decode(Active->FieldPtr, Stored);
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
		return Stored ? reinterpret_cast<void*>(Decode(Active->FieldClass, Stored)) : nullptr;
	}
}
