#pragma once

#include "Cyanide/Fortnite/Cipher.h"

namespace FortCrypto
{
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

		FCipher ObjectIndex;
		FCipher NumElements;
		FCipher StructSize;
		FCipher PropertyOffset;
		FCipher ElementSize;

		FCipher Chunks;
		FCipher ItemObject;
		FCipher FieldPtr;
		FCipher FieldClass;
		FCipher PropertyFlags;
		FCipher CastFlags;

		FLayout Layout;

		int32_t NamePool;
		int32_t NamePoolBlocks;
		uint16_t NameHeaderXor;
		int32_t NameEntryAppend;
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

			.ObjectIndex = Ops(Ror(3), Sub(0xF4F65A2E)),
			.NumElements = Ops(Ror(3), Add(0x93E9A9AA)),
			.StructSize = Ops(Ror(3), Sub(0x1CA50DE6)),
			.PropertyOffset = Ops(Ror(3), Add(0x50637830)),
			.ElementSize = Ops(Ror(3), Sub(0x938720F0)),

			.Chunks = Ops(Not(), Xor(0xAF96B086)),
			.ItemObject = Ops(Xor(0xFFFFFFFF232FCB19)),
			.FieldPtr = Ops(Sub(1), Xor(0xFFFFFFFF3BAD836F), Add(1)),
			.FieldClass = Ops(Xor(0xFFFFFFFF923112AB)),
			.PropertyFlags = Ops(Not(), Xor(0xA6F98E78)),
			.CastFlags = Ops(Not(), Xor(0x6CCF0F58)),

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

			.ObjectIndex = Ops(Xor(0xA5A59257), Ror(14)),
			.NumElements = Ops(Xor(0xDEC7D55B), Ror(14)),
			.StructSize = Ops(Xor(0xE44E583B), Ror(14)),
			.PropertyOffset = Ops(Xor(0x88C13BF5), Ror(14)),
			.ElementSize = Ops(Xor(0x891470D5), Ror(14)),

			.Chunks = Ops(Not(), Xor(0x9EFBD667)),
			.ItemObject = Ops(Xor(0xFFFFFFFF14618214)),
			.FieldPtr = Ops(Sub(1), Xor(0xFFFFFFFF783862AA), Add(1)),
			.FieldClass = Ops(Xor(0xFFFFFFFF7D187BCA)),
			.PropertyFlags = Ops(Not(), Xor(0xC90A0A39)),
			.CastFlags = Ops(Not(), Xor(0x6D17A217)),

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

			.NamePool = 0x16FB0000,
			.NamePoolBlocks = 0x4B50,
			.NameHeaderXor = 0x200,
			.NameEntryAppend = 0x20418EC,
		},
	};
}
