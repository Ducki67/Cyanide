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
		int32_t UStructChildren;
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
		uint8_t NameLenShift;
		uint16_t NameLenXor;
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
		{
			.Name = "33.00",
			.BuildString = "++Fortnite+Release-33.00-CL-38324112",

			.GObjects = 0x136F9E40,
			.AppendString = 0x15D6C4C,
			.ElementsPerChunk = 0x10000,
			.FUObjectItemSize = 0x18,
			.FUObjectItemObject = 0x0,
			.NumElementsOffset = 0x10,

			.ObjectIndex = Ops(Xor(0x2064853A)),
			.NumElements = Ops(Xor(0xEF29D2BA)),
			.StructSize = Ops(Xor(0x4A318E3A)),
			.PropertyOffset = Ops(Xor(0x26D58B3A)),
			.ElementSize = Ops(Xor(0x23F13EBA)),

			.Chunks = Ops(Ror(41), Sub(0x748DA3A)),
			.ItemObject = Ops(Ror(41), Sub(0xA2FD6A3A)),
			.FieldPtr = Ops(Sub(1), Ror(41), Sub(0x27CE4B9)),
			.FieldClass = Ops(Ror(41), Sub(0x4D15DABA)),
			.PropertyFlags = Ops(Ror(41), Sub(0x8134D9BA)),
			.CastFlags = Ops(Ror(41), Sub(0x78E9E93A)),

			.Layout =
			{
				.UObjectFlags = 0x18, .UObjectName = 0xC, .UObjectOuter = 0x10, .UObjectIndex = 0x8, .UObjectClass = 0x20,
				.UClassCastFlags = 0x200,
				.UFieldNext = 0x28,
				.UStructChildrenFallback = 0x50, .UStructSuperFallback = 0x40, .UStructChildProperties = 0x60, .UStructMinAlignment = 0x5C, .UStructSize = 0x58,
				.FFieldClass = 0x08, .FFieldNext = 0x10, .FFieldOwner = 0x18, .FFieldFlags = 0x20, .FFieldName = 0x24,
				.FFieldClassId = 0x28, .FFieldClassSuper = 0x20, .FFieldClassFlags = 0x18, .FFieldClassCastFlags = 0x08, .FFieldClassName = 0x38,
				.PropertyArrayDim = 0x2C, .PropertyElementSize = 0x28, .PropertyOffset = 0x64, .PropertyFlags = 0x58, .PropertySize = 0x68,
				.BoolFieldMask = 0x6B, .BoolByteOffset = 0x6A,
				.UStructChildren = 0x48,
			},

			.NamePool = 0x1390D440,
			.NamePoolBlocks = 0x6FC8,
			.NameHeaderXor = 0,
			.NameEntryAppend = 0x15D899C,
			.NameLenShift = 1,
			.NameLenXor = 0xFFB7,
		},
		{
			.Name = "33.00 CL2",
			.BuildString = "++Fortnite+Release-33.00-CL-38504598",

			.GObjects = 0x13719F70,
			.AppendString = 0x165A858,
			.ElementsPerChunk = 0x10000,
			.FUObjectItemSize = 0x18,
			.FUObjectItemObject = 0x0,
			.NumElementsOffset = -0x8,

			.ObjectIndex = Ops(Xor(0xC2471FF), Ror(12)),
			.NumElements = Ops(Xor(0x1412BFFD), Ror(12)),
			.StructSize = Ops(Xor(0xEE9EB5B), Ror(12)),
			.PropertyOffset = Ops(Xor(0x8F54D6F), Ror(12)),
			.ElementSize = Ops(Xor(0x80B537D), Ror(12)),

			.Chunks = Ops(Ror(18), Sub(0x1429647F)),
			.ItemObject = Ops(Ror(22), Sub(0x3D404CB)),
			.FieldPtr = Ops(Sub(1), Ror(40), Sub(0xA8553DC)),
			.FieldClass = Ops(Ror(32), Sub(0xFD3E4DD)),
			.PropertyFlags = Ops(Sub(0x8C077FD)),
			.CastFlags = Ops(Ror(40), Sub(0x5C99DD1D)),

			.Layout =
			{
				.UObjectFlags = 0x18, .UObjectName = 0xC, .UObjectOuter = 0x20, .UObjectIndex = 0x8, .UObjectClass = 0x10,
				.UClassCastFlags = 0x128,
				.UFieldNext = 0x28,
				.UStructChildrenFallback = 0x50, .UStructSuperFallback = 0x40, .UStructChildProperties = 0x78, .UStructMinAlignment = 0x5C, .UStructSize = 0x58,
				.FFieldClass = 0x08, .FFieldNext = 0x10, .FFieldOwner = 0x18, .FFieldFlags = 0x24, .FFieldName = 0x20,
				.FFieldClassId = 0x28, .FFieldClassSuper = 0x20, .FFieldClassFlags = 0x38, .FFieldClassCastFlags = 0x30, .FFieldClassName = 0x18,
				.PropertyArrayDim = 0x60, .PropertyElementSize = 0x28, .PropertyOffset = 0x64, .PropertyFlags = 0x50, .PropertySize = 0x68,
				.BoolFieldMask = 0x6B, .BoolByteOffset = 0x6A,
				.UStructChildren = 0x98,
			},

			.NamePool = 0,
			.NamePoolBlocks = 0,
			.NameHeaderXor = 0,
			.NameEntryAppend = 0,
			.NameLenShift = 0,
			.NameLenXor = 0,
		},
		{
			.Name = "33.10",
			.BuildString = "++Fortnite+Release-33.10-CL-38630093",

			.GObjects = 0x170AFEE0,
			.AppendString = 0x22BAC10,
			.ElementsPerChunk = 0x10000,
			.FUObjectItemSize = 0x18,
			.FUObjectItemObject = 0x0,
			.NumElementsOffset = -0x4,

			.ObjectIndex = Ops(Xor(0x182DCA56), Not()),
			.NumElements = Ops(Xor(0xE7A9A9D2), Not()),
			.StructSize = Ops(Xor(0x3C40324E), Not()),
			.PropertyOffset = Ops(Xor(0x7C6D0CEE), Not()),
			.ElementSize = Ops(Xor(0xA17A0FEA), Not()),

			.Chunks = Ops(Xor(0xC75D9A96), Ror(14), Not()),
			.ItemObject = Ops(Xor(0xABF6926E), Ror(14), Not()),
			.FieldPtr = Ops(Sub(1), Xor(0xD16ED942), Ror(14), Neg()),
			.FieldClass = Ops(Xor(0x8A209102), Ror(14), Not()),
			.PropertyFlags = Ops(Xor(0x4095E236), Ror(14), Not()),
			.CastFlags = Ops(Xor(0x97AF0B9E), Ror(14), Not()),

			.Layout =
			{
				.UObjectFlags = 0xC, .UObjectName = 0x18, .UObjectOuter = 0x20, .UObjectIndex = 0x8, .UObjectClass = 0x10,
				.UClassCastFlags = 0x1E0,
				.UFieldNext = 0x28,
				.UStructChildrenFallback = 0x98, .UStructSuperFallback = 0x40, .UStructChildProperties = 0x90, .UStructMinAlignment = 0x64, .UStructSize = 0x60,
				.FFieldClass = 0x18, .FFieldNext = 0x08, .FFieldOwner = 0x10, .FFieldFlags = 0x20, .FFieldName = 0x24,
				.FFieldClassId = 0x10, .FFieldClassSuper = 0x20, .FFieldClassFlags = 0x18, .FFieldClassCastFlags = 0x30, .FFieldClassName = 0x00,
				.PropertyArrayDim = 0x60, .PropertyElementSize = 0x28, .PropertyOffset = 0x3C, .PropertyFlags = 0x30, .PropertySize = 0x68,
				.BoolFieldMask = 0x6B, .BoolByteOffset = 0x6A,
				.UStructChildren = 0x98,
			},

			.NamePool = 0,
			.NamePoolBlocks = 0,
			.NameHeaderXor = 0,
			.NameEntryAppend = 0,
			.NameLenShift = 0,
			.NameLenXor = 0,
		},
		{
			.Name = "33.11",
			.BuildString = "++Fortnite+Release-33.11-CL-38773622",

			.GObjects = 0x169AC260,
			.AppendString = 0x20E5C28,
			.ElementsPerChunk = 0x10000,
			.FUObjectItemSize = 0x18,
			.FUObjectItemObject = 0x10,
			.NumElementsOffset = -0x8,

			.ObjectIndex = Ops(Xor(0x11A69E33), Ror(12)),
			.NumElements = Ops(Xor(0xC2A34FF9), Ror(12)),
			.StructSize = Ops(Xor(0xACFC1D3F), Ror(12)),
			.PropertyOffset = Ops(Xor(0x240CD28B), Ror(12)),
			.ElementSize = Ops(Xor(0x459AFD87), Ror(12)),

			.Chunks = Ops(Ror(62), Sub(0x25AEB213)),
			.ItemObject = Ops(Ror(10), Sub(0x3FA6210F)),
			.FieldPtr = Ops(Sub(0x1B6417FD)),
			.FieldClass = Ops(Ror(44), Sub(0x3080EB19)),
			.PropertyFlags = Ops(Sub(0xFAEAAC3D)),
			.CastFlags = Ops(Ror(36), Sub(0x4C2ABDB1)),

			.Layout =
			{
				.UObjectFlags = 0xC, .UObjectName = 0x18, .UObjectOuter = 0x10, .UObjectIndex = 0x8, .UObjectClass = 0x20,
				.UClassCastFlags = 0x1F0,
				.UFieldNext = 0x28,
				.UStructChildrenFallback = 0x88, .UStructSuperFallback = 0x40, .UStructChildProperties = 0x80, .UStructMinAlignment = 0x64, .UStructSize = 0x60,
				.FFieldClass = 0x08, .FFieldNext = 0x18, .FFieldOwner = 0x10, .FFieldFlags = 0x28, .FFieldName = 0x20,
				.FFieldClassId = 0x10, .FFieldClassSuper = 0x20, .FFieldClassFlags = 0x18, .FFieldClassCastFlags = 0x30, .FFieldClassName = 0x38,
				.PropertyArrayDim = 0x28, .PropertyElementSize = 0x2C, .PropertyOffset = 0x64, .PropertyFlags = 0x48, .PropertySize = 0x68,
				.BoolFieldMask = 0x6B, .BoolByteOffset = 0x6A,
				.UStructChildren = 0x88,
			},

			.NamePool = 0,
			.NamePoolBlocks = 0,
			.NameHeaderXor = 0,
			.NameEntryAppend = 0,
			.NameLenShift = 0,
			.NameLenXor = 0,
		},
		{
			.Name = "33.20",
			.BuildString = "++Fortnite+Release-33.20-CL-39082670",

			.GObjects = 0x16810738,
			.AppendString = 0x1F0E3C4,
			.ElementsPerChunk = 0x10000,
			.FUObjectItemSize = 0x18,
			.FUObjectItemObject = 0x0,
			.NumElementsOffset = 0x8,

			.ObjectIndex = Ops(Xor(0xF1BBDE48), Ror(8)),
			.NumElements = Ops(Xor(0x3C59D7CE), Ror(8)),
			.StructSize = Ops(Xor(0x5F7F52BA), Ror(8)),
			.PropertyOffset = Ops(Xor(0x3E55120A), Ror(8)),
			.ElementSize = Ops(Xor(0x593114D0), Ror(8)),

			.Chunks = Ops(Ror(32), Xor(0xFC04F0C27427FB2C)),
			.ItemObject = Ops(Ror(32), Xor(0x617A8CF6DC78C4D0)),
			.FieldPtr = Ops(Sub(1), Ror(32), Xor(0x222573142CFCE8D6), Add(1)),
			.FieldClass = Ops(Ror(32), Xor(0x84F837007B0538D2)),
			.PropertyFlags = Ops(Ror(32), Xor(0x5D2BE96046696FB2)),
			.CastFlags = Ops(Ror(32), Xor(0xE289AA742860A0B6)),

			.Layout =
			{
				.UObjectFlags = 0xC, .UObjectName = 0x8, .UObjectOuter = 0x20, .UObjectIndex = 0x18, .UObjectClass = 0x10,
				.UClassCastFlags = 0xB0,
				.UFieldNext = 0x28,
				.UStructChildrenFallback = 0x90, .UStructSuperFallback = 0x40, .UStructChildProperties = 0x88, .UStructMinAlignment = 0x58, .UStructSize = 0x5C,
				.FFieldClass = 0x08, .FFieldNext = 0x10, .FFieldOwner = 0x18, .FFieldFlags = 0x20, .FFieldName = 0x24,
				.FFieldClassId = 0x28, .FFieldClassSuper = 0x10, .FFieldClassFlags = 0x18, .FFieldClassCastFlags = 0x08, .FFieldClassName = 0x38,
				.PropertyArrayDim = 0x2C, .PropertyElementSize = 0x28, .PropertyOffset = 0x64, .PropertyFlags = 0x50, .PropertySize = 0x68,
				.BoolFieldMask = 0x6B, .BoolByteOffset = 0x69,
				.UStructChildren = 0x90,
			},
		},
		{
			.Name = "34.10",
			.BuildString = "++Fortnite+Release-34.10-CL-40567068",

			.GObjects = 0x171229C0,
			.AppendString = 0x211B66C,
			.ElementsPerChunk = 0x10000,
			.FUObjectItemSize = 0x18,
			.FUObjectItemObject = 0x0,
			.NumElementsOffset = 0x18,

			.ObjectIndex = Ops(Xor(0x76AFEBC1)),
			.NumElements = Ops(Xor(0x70F18ED1)),
			.StructSize = Ops(Xor(0xFCE24CC1)),
			.PropertyOffset = Ops(Xor(0x580CBE91)),
			.ElementSize = Ops(Xor(0xFC9E0E21)),

			.Chunks = Ops(Ror(32), Xor(0x7D1FB8514BAED405)),
			.ItemObject = Ops(Ror(32), Xor(0xF0394C21782778C5)),
			.FieldPtr = Ops(Sub(1), Ror(32), Xor(0x64488E3193FCF485), Add(1)),
			.FieldClass = Ops(Ror(32), Xor(0x648CCCD12BCFA205)),
			.PropertyFlags = Ops(Ror(32), Xor(0x08C437A19806AAC5)),
			.CastFlags = Ops(Ror(32), Xor(0x8C4A38D129B4F205)),

			.Layout =
			{
				.UObjectFlags = 0x8, .UObjectName = 0xC, .UObjectOuter = 0x20, .UObjectIndex = 0x18, .UObjectClass = 0x10,
				.UClassCastFlags = 0xC8,
				.UFieldNext = 0x28,
				.UStructChildrenFallback = 0x70, .UStructSuperFallback = 0x40, .UStructChildProperties = 0x88, .UStructMinAlignment = 0x60, .UStructSize = 0x64,
				.FFieldClass = 0x08, .FFieldNext = 0x10, .FFieldOwner = 0x18, .FFieldFlags = 0x24, .FFieldName = 0x20,
				.FFieldClassId = 0x08, .FFieldClassSuper = 0x10, .FFieldClassFlags = 0x18, .FFieldClassCastFlags = 0x30, .FFieldClassName = 0x38,
				.PropertyArrayDim = 0x2C, .PropertyElementSize = 0x60, .PropertyOffset = 0x64, .PropertyFlags = 0x40, .PropertySize = 0x68,
				.BoolFieldMask = 0x6B, .BoolByteOffset = 0x6A,
			},
		},
		{
			.Name = "34.20",
			.BuildString = "++Fortnite+Release-34.20-CL-40965447",

			.GObjects = 0x176F1DC8,
			.AppendString = 0x2845D1C,
			.ElementsPerChunk = 0x10000,
			.FUObjectItemSize = 0x20,
			.FUObjectItemObject = 0x10,
			.NumElementsOffset = 0xC,

			.ObjectIndex = Ops(Ror(3), Add(0x2D03BA52)),
			.NumElements = Ops(Ror(3), Add(0xD158DC36)),
			.StructSize = Ops(Ror(3), Sub(0x8E8AD87C)),
			.PropertyOffset = Ops(Ror(3), Sub(0x191EC90E)),
			.ElementSize = Ops(Ror(3), Add(0xE2C511F8)),

			.Chunks = Ops(Ror(24), Sub(0x57B6F24E)),
			.ItemObject = Ops(Ror(17), Sub(0x59CEC914)),
			.FieldPtr = Ops(Sub(1), Ror(62), Sub(0xA61D3411)),
			.FieldClass = Ops(Ror(14), Sub(0x53BE81B2)),
			.PropertyFlags = Ops(Ror(10), Sub(0x61C0311A)),
			.CastFlags = Ops(Ror(53), Sub(0xEDED360C)),

			.Layout =
			{
				.UObjectFlags = 0x18, .UObjectName = 0xC, .UObjectOuter = 0x20, .UObjectIndex = 0x8, .UObjectClass = 0x10,
				.UClassCastFlags = 0x108,
				.UFieldNext = 0x28,
				.UStructChildrenFallback = 0x60, .UStructSuperFallback = 0x40, .UStructChildProperties = 0x48, .UStructMinAlignment = 0x58, .UStructSize = 0x5C,
				.FFieldClass = 0x18, .FFieldNext = 0x10, .FFieldOwner = 0x08, .FFieldFlags = 0x20, .FFieldName = 0x24,
				.FFieldClassId = 0x28, .FFieldClassSuper = 0x10, .FFieldClassFlags = 0x18, .FFieldClassCastFlags = 0x08, .FFieldClassName = 0x38,
				.PropertyArrayDim = 0x60, .PropertyElementSize = 0x28, .PropertyOffset = 0x3C, .PropertyFlags = 0x40, .PropertySize = 0x68,
				.BoolFieldMask = 0x6A, .BoolByteOffset = 0x68,
			},
		},
	};
}
