
#include <format>
#include <vector>
#include <array>

#include "Unreal/ObjectArray.h"
#include "Unreal/NameArray.h"

#include "Platform.h"
#include "Architecture.h"

uint8* NameArray::GNames = nullptr;

namespace
{
	inline bool IsPlausibleNameChar(uint8 Char)
	{
		return Char >= 0x20 && Char <= 0x7E;
	}

	inline bool IsIdentifierChar(uint8 Char)
	{
		return (Char >= 'A' && Char <= 'Z') || (Char >= 'a' && Char <= 'z') || (Char >= '0' && Char <= '9') || Char == '_';
	}

	/* Names that exist in every UE build before any game content is registered. Used as known-plaintext to recover the key. */
	static constexpr const char* KnownEarlyNames[] =
	{
		"None",
		"IntProperty", "StrProperty", "SetProperty", "MapProperty",
		"ByteProperty", "BoolProperty", "NameProperty", "TextProperty", "EnumProperty", "Int8Property", "QuatProperty",
		"FloatProperty", "ArrayProperty", "ClassProperty", "Int64Property", "Int16Property",
		"ObjectProperty", "DoubleProperty", "StructProperty", "VectorProperty", "UInt16Property", "UInt32Property", "UInt64Property",
		"RotatorProperty",
		"DelegateProperty", "DelegateFunction", "ObjectRedirector",
		"SoftClassProperty", "InterfaceProperty", "FieldPathProperty", "ObjectPtrProperty",
		"WeakObjectProperty", "LazyObjectProperty", "SoftObjectProperty",
		"/Script/CoreUObject", "LinearColorProperty",
		"SparseDelegateFunction", "BlueprintGeneratedClass",
		"MulticastDelegateProperty",
		"bIsOverridingSelectedColor",
		"bEnableOnScreenDebugMessages",
		"bAutoManageActiveCameraTarget",
		"MulticastInlineDelegateProperty", "MulticastSparseDelegateProperty",
		"bEnableOnScreenDebugMessagesDisplay",

		/* Target-specific, but harmless elsewhere: they simply never match. These carry the key past 0x23, which
		   plain UE names cannot reach - the longest guaranteed engine name is 35 characters. */
		"FortControllerComponent_CosmeticLoadout",
		"FortControllerComponent_AthenaStreamingSources",
		"FortControllerComponent_ClientsideLeaderboardLogic",
		"FortControllerComponent_AugmentDynamicRollPlayerComponent",
	};

	inline uint8 NameKeyFrom(uint8 Cipher, uint8 Plain, bool bSubtractive)
	{
		return bSubtractive ? static_cast<uint8>(Cipher + Plain) : static_cast<uint8>(Cipher ^ Plain);
	}

	inline uint8 NameDecode(uint8 Cipher, uint8 Key, bool bSubtractive)
	{
		return bSubtractive ? static_cast<uint8>(Key - Cipher) : static_cast<uint8>(Cipher ^ Key);
	}

	/* Walks the entries of a block assuming 'Len = Header >> Shift' and returns the shift for which the walk stays consistent. */
	int32 DeriveLengthShiftCount(const uint8_t* Block, int32 ScanLimit, int32 StringOffset)
	{
		constexpr int32 NoneStrLen = 0x4;

		const uint16 FirstHeader = *reinterpret_cast<const uint16*>(Block);

		for (int32 Shift = 0x1; Shift < 0x10; Shift++)
		{
			/* Name index 0 is always "None". */
			if ((FirstHeader >> Shift) != NoneStrLen)
				continue;

			int32 Offset = 0x0;
			int32 NumParsed = 0x0;

			while ((Offset + StringOffset + 0x2) < ScanLimit && NumParsed < 0x40)
			{
				const int32 Len = *reinterpret_cast<const uint16*>(Block + Offset) >> Shift;

				if (Len <= 0x0 || Len > 0x80)
					break;

				Offset = (Offset + StringOffset + Len + 0x1) & ~0x1;
				NumParsed++;
			}

			if (NumParsed >= 0x20)
				return Shift;
		}

		return -0x1;
	}

	/*
	* Recovers a key indexed by the position of a character inside the name, without knowing how it was generated.
	*
	* Statistics alone cannot do this: "all uppercase" and "all lowercase" differ by a constant, so both score
	* identically and the wrong one gets picked. Known plaintext has no such ambiguity, so the key is grown from
	* "None" outwards, each newly decoded name unlocking the positions past the previous longest one.
	*/
	bool DeriveNameDecryptionKey(uint8_t* const* Blocks, int32 NumBlocksToScan, int32 ScanLimit, int32 StringOffset, int32 LengthShift, uint8* OutKey, int32 KeySize, int32& OutKnownLength, bool bSubtractive)
	{
		constexpr int32 MaxEntriesToScan = 0x4000;

		const uint8* const FirstChars = Blocks[0] + StringOffset;

		if ((*reinterpret_cast<const uint16*>(Blocks[0]) >> LengthShift) != 0x4)
			return false;

		/* Name index 0 is "None" in every build. */
		for (int32 i = 0x0; i < 0x4; i++)
			OutKey[i] = NameKeyFrom(FirstChars[i], static_cast<uint8>("None"[i]), bSubtractive);

		int32 KnownLength = 0x4;

		for (bool bMadeProgress = true; bMadeProgress && KnownLength < KeySize; )
		{
			bMadeProgress = false;

			for (int32 BlockIdx = 0x0; BlockIdx < NumBlocksToScan; BlockIdx++)
			{
			uint8_t* const Block = Blocks[BlockIdx];

			if (!Block || Platform::IsBadReadPtr(Block))
				continue;

			int32 Offset = 0x0;
			int32 NumEntries = 0x0;

			while ((Offset + StringOffset + 0x2) < ScanLimit && NumEntries < MaxEntriesToScan)
			{
				const uint16 Header = *reinterpret_cast<const uint16*>(Block + Offset);
				const int32 Len = Header >> LengthShift;

				if (Len <= 0x0 || Len > 0x80)
					break;

				const uint8* const Chars = Block + Offset + StringOffset;

				Offset = (Offset + StringOffset + Len + 0x1) & ~0x1;
				NumEntries++;

				if ((Header & 0x1) || Len <= KnownLength || Len > KeySize)
					continue;

				const char* Match = nullptr;
				int32 NumMatches = 0x0;

				for (const char* const Candidate : KnownEarlyNames)
				{
					if (static_cast<int32>(strlen(Candidate)) != Len)
						continue;

					bool bPrefixMatches = true;

					for (int32 i = 0x0; i < KnownLength; i++)
					{
						if (NameDecode(Chars[i], OutKey[i], bSubtractive) != static_cast<uint8>(Candidate[i]))
						{
							bPrefixMatches = false;
							break;
						}
					}

					if (bPrefixMatches)
					{
						Match = Candidate;
						NumMatches++;
					}
				}

				/* Only extend on an unambiguous match, otherwise a wrong guess poisons every later position. */
				if (NumMatches != 0x1)
					continue;

				for (int32 i = KnownLength; i < Len; i++)
					OutKey[i] = NameKeyFrom(Chars[i], static_cast<uint8>(Match[i]), bSubtractive);

				KnownLength = Len;
				bMadeProgress = true;
			}
			}
		}

		OutKnownLength = KnownLength;

		if (KnownLength < 0xC)
			return false;

		/*
		* Past the longest known name the key is extrapolated. If it is periodic the period shows up inside the part
		* that was recovered from plaintext, so test that first and only fall back to repeating the tail.
		*/
		/*
		* The key opens with a prologue that is not part of the repeat, so testing periodicity from index 0 finds
		* nothing. Measure how far the period holds backwards from the deepest known byte instead, and take the
		* smallest period that is confirmed by enough trailing bytes to not be a coincidence.
		*/
		/*
		* Some builds (Fortnite 31.30) derive every key byte from the previous one by adding a constant, so the key only
		* repeats after 0x100 bytes. Detect that arithmetic progression first and continue it instead of guessing.
		*/
		{
			const uint8 Step = static_cast<uint8>(OutKey[KnownLength - 0x1] - OutKey[KnownLength - 0x2]);

			int32 Run = 0x0;

			for (int32 i = KnownLength - 0x1; i >= 0x1 && static_cast<uint8>(OutKey[i] - OutKey[i - 0x1]) == Step; i--)
				Run++;

			if (Run >= 0x10)
			{
				std::cerr << std::format("NameArray: key is an arithmetic progression with step 0x{:02X}, confirmed over the last 0x{:X} known bytes.", Step, Run) << std::endl;

				for (int32 i = KnownLength; i < KeySize; i++)
					OutKey[i] = static_cast<uint8>(OutKey[i - 0x1] + Step);

				return true;
			}
		}

		{
			const uint8 Accel = static_cast<uint8>((OutKey[KnownLength - 0x1] - OutKey[KnownLength - 0x2]) - (OutKey[KnownLength - 0x2] - OutKey[KnownLength - 0x3]));

			int32 Run = 0x0;

			for (int32 i = KnownLength - 0x1; i >= 0x2 && static_cast<uint8>((OutKey[i] - OutKey[i - 0x1]) - (OutKey[i - 0x1] - OutKey[i - 0x2])) == Accel; i--)
				Run++;

			if (Accel != 0x0 && Run >= 0x10)
			{
				std::cerr << std::format("NameArray: key step grows by 0x{:02X} per byte, confirmed over the last 0x{:X} known bytes.", Accel, Run) << std::endl;

				for (int32 i = KnownLength; i < KeySize; i++)
					OutKey[i] = static_cast<uint8>(OutKey[i - 0x1] + (OutKey[i - 0x1] - OutKey[i - 0x2]) + Accel);

				return true;
			}
		}

		for (const int32 Period : { 0x4, 0x8, 0x10, 0x20 })
		{
			if (Period >= KnownLength)
				continue;

			int32 Run = 0x0;

			for (int32 i = KnownLength - 0x1; (i - Period) >= 0x0 && OutKey[i] == OutKey[i - Period]; i--)
				Run++;

			if (Run < 0x6)
				continue;

			std::cerr << std::format("NameArray: key repeats with period 0x{:X}, confirmed over the last 0x{:X} known bytes.", Period, Run) << std::endl;

			for (int32 i = KnownLength; i < KeySize; i++)
				OutKey[i] = OutKey[i - Period];

			return true;
		}

		std::vector<std::array<uint32, 0x100>> Histogram(KeySize, std::array<uint32, 0x100>{});

		for (int32 BlockIdx = 0x0; BlockIdx < NumBlocksToScan; BlockIdx++)
		{
			uint8_t* const Block = Blocks[BlockIdx];

			if (!Block || Platform::IsBadReadPtr(Block))
				continue;

			int32 Offset = 0x0;

			while ((Offset + StringOffset + 0x2) < ScanLimit)
			{
				const uint16 Header = *reinterpret_cast<const uint16*>(Block + Offset);
				const int32 Len = Header >> LengthShift;

				if (Len <= 0x0 || Len > 0x400)
					break;

				const uint8* const Chars = Block + Offset + StringOffset;

				Offset = (Offset + StringOffset + Len + 0x1) & ~0x1;

				if (Header & 0x1)
					continue;

				for (int32 i = KnownLength; i < Len && i < KeySize; i++)
					Histogram[i][Chars[i]]++;
			}
		}

		auto CharScore = [](uint8 C) -> int32
		{
			if (C >= 'a' && C <= 'z') return 0x4;
			if (C >= 'A' && C <= 'Z') return 0x2;
			if ((C >= '0' && C <= '9') || C == '_') return 0x1;
			return -0x8;
		};

		int32 NumFromStatistics = 0x0;

		for (int32 i = KnownLength; i < KeySize; i++)
		{
			uint32 NumSamples = 0x0;

			for (const uint32 Count : Histogram[i])
				NumSamples += Count;

			if (NumSamples < 0x8)
			{
				OutKey[i] = OutKey[i - 0x1];
				continue;
			}

			int64 BestScore = INT64_MIN;
			uint8 BestKey = 0x0;

			for (int32 Key = 0x0; Key < 0x100; Key++)
			{
				int64 Score = 0x0;

				for (int32 C = 0x0; C < 0x100; C++)
				{
					if (Histogram[i][C])
						Score += static_cast<int64>(Histogram[i][C]) * CharScore(NameDecode(static_cast<uint8>(C), static_cast<uint8>(Key), bSubtractive));
				}

				if (Score > BestScore)
				{
					BestScore = Score;
					BestKey = static_cast<uint8>(Key);
				}
			}

			OutKey[i] = BestKey;
			NumFromStatistics++;
		}

		std::cerr << std::format("NameArray: key has no visible structure, recovered 0x{:X} more bytes from character statistics.", NumFromStatistics) << std::endl;

		return true;
	}
}

FNameEntry::FNameEntry(void* Ptr)
	: Address((uint8*)Ptr)
{
}

std::wstring FNameEntry::GetWString()
{
	if (!Address)
		return L"";

	return GetStr(Address);
}

std::string FNameEntry::GetString()
{
	if (!Address)
		return "";

	return UtfN::WStringToString(GetWString());
}

void* FNameEntry::GetAddress()
{
	return Address;
}

void FNameEntry::Init(const uint8_t* FirstChunkPtr, int64 NameEntryStringOffset)
{
	if (Settings::Internal::bUseNamePool)
	{
		constexpr int64 NoneStrLen = 0x4;
		constexpr uint16 BytePropertyStrLen = 0xC;

		constexpr uint32 BytePropertyStartAsUint32 = 'etyB'; // "Byte" part of "ByteProperty"

		Off::FNameEntry::NamePool::StringOffset = NameEntryStringOffset;
		Off::FNameEntry::NamePool::HeaderOffset = NameEntryStringOffset == 6 ? 4 : 0;

		const uint8* AssumedBytePropertyEntry = *reinterpret_cast<uint8* const*>(FirstChunkPtr) + NameEntryStringOffset + NoneStrLen;

		/* Check if there's pading after an FNameEntry. Check if there's up to 0x4 bytes padding. */
		for (int i = 0; i < 0x4; i++)
		{
			const uint32 FirstPartOfByteProperty = *reinterpret_cast<const uint32*>(AssumedBytePropertyEntry + NameEntryStringOffset);

			if (FirstPartOfByteProperty == BytePropertyStartAsUint32)
				break;

			AssumedBytePropertyEntry += 0x1;
		}

		uint16 BytePropertyHeader = *reinterpret_cast<const uint16*>(AssumedBytePropertyEntry + Off::FNameEntry::NamePool::HeaderOffset);

		/* Shifiting past the size of the header is not allowed, so limmit the shiftcount here */
		constexpr int32 MaxAllowedShiftCount = sizeof(BytePropertyHeader) * 0x8;

		/* The probe above needs plaintext. When entries are encrypted the shift count is already known from NameArray::InitializeNamePool. */
		while (!bUseNameDecryption && BytePropertyHeader != BytePropertyStrLen && FNameEntryLengthShiftCount < MaxAllowedShiftCount)
		{			
			FNameEntryLengthShiftCount++;
			BytePropertyHeader >>= 1;
		}

		if (FNameEntryLengthShiftCount == MaxAllowedShiftCount)
		{
			std::cerr << "\nDumper-7: Error, couldn't get FNameEntryLengthShiftCount!\n" << std::endl;
			GetStr = [](uint8* NameEntry) -> std::wstring { return L"Invalid FNameEntryLengthShiftCount!"; };
			return;
		}

		GetStr = [](uint8* NameEntry) -> std::wstring
		{
			const uint16 HeaderWithoutNumber = *reinterpret_cast<uint16*>(NameEntry + Off::FNameEntry::NamePool::HeaderOffset);
			const int32 NameLen = HeaderWithoutNumber >> FNameEntry::FNameEntryLengthShiftCount;

			if (NameLen == 0)
			{
				const int32 EntryIdOffset = Off::FNameEntry::NamePool::StringOffset + ((Off::FNameEntry::NamePool::StringOffset == 6) * 2);

				const int32 NextEntryIndex = *reinterpret_cast<int32*>(NameEntry + EntryIdOffset);
				const int32 Number = *reinterpret_cast<int32*>(NameEntry + EntryIdOffset + sizeof(int32));

				if (Number > 0)
					return NameArray::GetNameEntry(NextEntryIndex).GetWString() + L'_' + std::to_wstring(Number - 1);

				return NameArray::GetNameEntry(NextEntryIndex).GetWString();
			}

			if (HeaderWithoutNumber & NameWideMask)
				return std::wstring(reinterpret_cast<const wchar_t*>(NameEntry + Off::FNameEntry::NamePool::StringOffset), NameLen);

			const char* const Chars = reinterpret_cast<const char*>(NameEntry + Off::FNameEntry::NamePool::StringOffset);

			if (!bUseNameDecryption)
				return UtfN::StringToWString(std::string(Chars, NameLen));

			/*
			* Widen the bytes directly rather than going through the UTF-8 decoder. FName plain strings are ASCII
			* (anything else is stored as a wide entry), and handing a wrongly-decoded byte run to that decoder makes
			* it append without ever advancing, until the process runs out of memory.
			*/
			std::wstring Decoded(NameLen, wchar_t(0));

			for (int32 i = 0x0; i < NameLen; i++)
				Decoded[i] = static_cast<wchar_t>(NameDecode(static_cast<uint8>(Chars[i]), NameDecryptionKey[i & 0x3FF], bNameKeySubtractive));

			return Decoded;
		};
	}
	else
	{
		const uint8_t* FNameEntryNone =     static_cast<uint8_t*>(NameArray::GetNameEntry(0x0).GetAddress());
		const uint8_t* FNameEntryIdxThree = static_cast<uint8_t*>(NameArray::GetNameEntry(0x3).GetAddress());
		const uint8_t* FNameEntryIdxEight = static_cast<uint8_t*>(NameArray::GetNameEntry(0x8).GetAddress());

		for (int i = 0; i < 0x20; i++)
		{
			if (*reinterpret_cast<const uint32*>(FNameEntryNone + i) == 'enoN') // None
			{
				Off::FNameEntry::NameArray::StringOffset = i;
				break;
			}
		}

		for (int i = 0; i < 0x20; i++)
		{
			// lowest bit is bIsWide mask, shift right by 1 to get the index
			if ((*reinterpret_cast<const uint32*>(FNameEntryIdxThree + i) >> 1) == 0x3 &&
				(*reinterpret_cast<const uint32*>(FNameEntryIdxEight + i) >> 1) == 0x8)
			{
				Off::FNameEntry::NameArray::IndexOffset = i;
				break;
			}
		}

		GetStr = [](uint8* NameEntry) -> std::wstring
		{
			const int32 NameIdx = *reinterpret_cast<int32*>(NameEntry + Off::FNameEntry::NameArray::IndexOffset);
			const void* NameString = reinterpret_cast<void*>(NameEntry + Off::FNameEntry::NameArray::StringOffset);

			if (NameIdx & NameWideMask)
				return std::wstring(reinterpret_cast<const wchar_t*>(NameString));

			return UtfN::StringToWString<std::string>(reinterpret_cast<const char*>(NameString));
		};
	}
}

bool NameArray::InitializeNameArray(uint8_t* NameArray)
{
	int32 ValidPtrCount = 0x0;
	int32 ZeroQWordCount = 0x0;

	int32 PerChunk = 0x0;

	if (!NameArray || Platform::IsBadReadPtr(NameArray))
		return false;

	for (int i = 0; i < 0x800; i += sizeof(void*))
	{
		uint8_t* SomePtr = *reinterpret_cast<uint8_t**>(NameArray + i);

		if (SomePtr == 0)
		{
			ZeroQWordCount++;
		}
		else if (ZeroQWordCount == 0x0 && SomePtr != nullptr)
		{
			ValidPtrCount++;
		}
		else if (ZeroQWordCount > 0 && SomePtr != 0)
		{
			int32 NumElements = *reinterpret_cast<int32_t*>(NameArray + i);
			int32 NumChunks = *reinterpret_cast<int32_t*>(NameArray + i + 4);

			if (NumChunks == ValidPtrCount)
			{
				Off::NameArray::NumElements = i;
				Off::NameArray::MaxChunkIndex = i + 4;

				ByIndex = [](void* NamesArray, int32 ComparisonIndex, int32 NamePoolBlockOffsetBits) -> void*
				{
					const int32 ChunkIdx = ComparisonIndex / 0x4000;
					const int32 InChunk = ComparisonIndex % 0x4000;

					if (ComparisonIndex >= NameArray::GetNumElements())
						return nullptr;

					return reinterpret_cast<void***>(NamesArray)[ChunkIdx][InChunk];
				};

				return true;
			}
		}
	}

	return false;
}

bool NameArray::InitializeNamePool(uint8_t* NamePool)
{
	Off::NameArray::MaxChunkIndex = 0x0;
	Off::NameArray::ByteCursor = 0x4;

	Off::NameArray::ChunksStart = 0x10;

	bool bWasMaxChunkIndexFound = false;

	for (int i = 0x0; i < 0x20; i += 4)
	{
		const int32 PossibleMaxChunkIdx = *reinterpret_cast<int32*>(NamePool + i);

		if (PossibleMaxChunkIdx <= 0 || PossibleMaxChunkIdx > 0x10000)
			continue;

		int32 NotNullptrCount = 0x0;
		bool bFoundFirstPtr = false;

		/* Number of invalid pointers we can encounter before we assume that there are no valid pointers anymore. */
		constexpr int32 MaxAllowedNumInvalidPtrs = 0x500;
		int32 NumPtrsSinceLastValid = 0x0;

		for (int j = 0x0; j < 0x10000; j += 8)
		{
			const int32 ChunkOffset = i + 8 + j + (i % 8);

			if ((*reinterpret_cast<uint8_t**>(NamePool + ChunkOffset)) != nullptr)
			{
				NotNullptrCount++;
				NumPtrsSinceLastValid = 0;

				if (!bFoundFirstPtr)
				{
					bFoundFirstPtr = true;
					Off::NameArray::ChunksStart = i + 8 + j + (i % 8);
				}
			}
			else
			{
				NumPtrsSinceLastValid++;

				/* The last time we've seen a non-nullptr value was 0x500 iterations ago. It's safe to say we wont find any more. */
				if (NumPtrsSinceLastValid == MaxAllowedNumInvalidPtrs)
					break;
			}
		}

		if (PossibleMaxChunkIdx == (NotNullptrCount - 1))
		{
			Off::NameArray::MaxChunkIndex = i;
			Off::NameArray::ByteCursor = i + 4;
			bWasMaxChunkIndexFound = true;
			break;
		}
	}

	if (!bWasMaxChunkIndexFound)
	{
		std::cerr << "NameArray::InitializeNamePool: could not identify FNamePool::CurrentBlock.\n";
		std::cerr << "First 0x40 bytes of the pool:\n";

		for (int i = 0x0; i < 0x40; i++)
			std::cerr << std::format("{:02X} ", static_cast<uint32>(NamePool[i]));

		std::cerr << "\n" << std::endl;

		return false;
	}

	const int32 NumBlocks = *reinterpret_cast<int32*>(NamePool + Off::NameArray::MaxChunkIndex);

	std::cerr << std::format("NameArray: CurrentBlock at 0x{:X} (NumBlocks = 0x{:X}), ByteCursor at 0x{:X}, Blocks at 0x{:X}\n", Off::NameArray::MaxChunkIndex, NumBlocks, Off::NameArray::ByteCursor, Off::NameArray::ChunksStart) << std::endl;

	constexpr uint64 CoreUObjAsUint64 = 0x6A624F5565726F43; // little endian "jbOUeroC" ["/Script/CoreUObject"]
	constexpr uint32 NoneAsUint32 = 0x656E6F4E; // little endian "None"

	uint8_t** ChunkPtr = reinterpret_cast<uint8_t**>(NamePool + Off::NameArray::ChunksStart);

	// "/Script/CoreUObject"
	bool bFoundCoreUObjectString = false;
	int64 FNameEntryHeaderSize = 0x0;

	/*
	* A whole block, not 0x1000 bytes. On a game the size of Fortnite "/Script/CoreUObject" sits well past the first
	* 0x1000 bytes of block 0, so this check failed and the caller reported it as GNames-encryption.
	*/
	constexpr int32 LoopLimit = 0x10000;

	const int32 NumBlocksToProbe = NumBlocks < 0x4 ? NumBlocks + 0x1 : 0x4;

	for (int Block = 0x0; Block < NumBlocksToProbe && !bFoundCoreUObjectString; Block++)
	{
		uint8_t* const BlockPtr = ChunkPtr[Block];

		if (!BlockPtr || Platform::IsBadReadPtr(BlockPtr))
			continue;

		for (int i = 0; i < LoopLimit; i++)
		{
			/* "None" is name index 0, so it only identifies the header size inside the very first block. */
			if (Block == 0x0 && *reinterpret_cast<uint32*>(BlockPtr + i) == NoneAsUint32 && FNameEntryHeaderSize == 0)
			{
				FNameEntryHeaderSize = i;
			}
			else if (*reinterpret_cast<uint64*>(BlockPtr + i) == CoreUObjAsUint64)
			{
				bFoundCoreUObjectString = true;
				break;
			}
		}
	}

	if (!bFoundCoreUObjectString && ChunkPtr[0] && !Platform::IsBadReadPtr(ChunkPtr[0]))
	{
		/*
		* Nothing readable in the block. The entry headers parsed fine above, so the structure is intact and only the
		* characters are scrambled. Test for a positional XOR before declaring the pool unusable.
		*/
		const int32 DerivedShift = DeriveLengthShiftCount(ChunkPtr[0], LoopLimit, 0x2);

		int32 RecoveredKeyLength = 0x0;

		bool bSubtractive = false;
		bool bKeyFound = DerivedShift > 0x0 && DeriveNameDecryptionKey(ChunkPtr, NumBlocks < 0x40 ? NumBlocks + 0x1 : 0x40, 0x20000, 0x2, DerivedShift, FNameEntry::NameDecryptionKey, sizeof(FNameEntry::NameDecryptionKey), RecoveredKeyLength, false);

		if (!bKeyFound && DerivedShift > 0x0)
		{
			bSubtractive = true;
			bKeyFound = DeriveNameDecryptionKey(ChunkPtr, NumBlocks < 0x40 ? NumBlocks + 0x1 : 0x40, 0x20000, 0x2, DerivedShift, FNameEntry::NameDecryptionKey, sizeof(FNameEntry::NameDecryptionKey), RecoveredKeyLength, true);
		}

		if (bKeyFound)
		{
			FNameEntry::bUseNameDecryption = true;
			FNameEntry::bNameKeySubtractive = bSubtractive;
			FNameEntry::FNameEntryLengthShiftCount = DerivedShift;

			FNameEntryHeaderSize = 0x2;
			bFoundCoreUObjectString = true;

			std::cerr << std::format("NameArray: FName entries are encrypted. Recovered the positional {} key (length-shift 0x{:X}, known-plaintext depth 0x{:X}).", bSubtractive ? "subtractive" : "XOR", DerivedShift, RecoveredKeyLength) << std::endl;
			std::cerr << "Key[0x00..0x3F]: ";

			for (int i = 0x0; i < 0x40; i++)
				std::cerr << std::format("{:02X} ", static_cast<uint32>(FNameEntry::NameDecryptionKey[i]));

			std::cerr << std::endl;

			std::cerr << "First decoded names: ";

			int32 SampleOffset = 0x0;

			for (int32 i = 0x0; i < 0xC; i++)
			{
				const uint16 SampleHeader = *reinterpret_cast<const uint16*>(ChunkPtr[0] + SampleOffset);
				const int32 SampleLen = SampleHeader >> DerivedShift;

				if (SampleLen <= 0x0 || SampleLen > 0x80)
					break;

				const uint8* const SampleChars = ChunkPtr[0] + SampleOffset + 0x2;

				std::string Decoded(SampleLen, char(0));

				for (int32 j = 0x0; j < SampleLen; j++)
					Decoded[j] = static_cast<char>(NameDecode(SampleChars[j], FNameEntry::NameDecryptionKey[j & 0x3FF], FNameEntry::bNameKeySubtractive));

				std::cerr << Decoded << "  ";

				SampleOffset = (SampleOffset + 0x2 + SampleLen + 0x1) & ~0x1;
			}

			std::cerr << std::endl;
		}
	}

	if (!bFoundCoreUObjectString)
	{
		/* The CoreUObject match is only a sanity-check. The header size comes from the "None" entry, and that is what is actually needed. */
		if (FNameEntryHeaderSize != 0x2 && FNameEntryHeaderSize != 0x4 && FNameEntryHeaderSize != 0x6)
		{
			std::cerr << std::format("NameArray::InitializeNamePool: no '/Script/CoreUObject' and no usable 'None' entry (header size 0x{:X}).\n", FNameEntryHeaderSize);
			std::cerr << "First 0x80 bytes of block 0:\n";

			if (ChunkPtr[0] && !Platform::IsBadReadPtr(ChunkPtr[0]))
			{
				for (int i = 0x0; i < 0x80; i++)
					std::cerr << std::format("{:02X} ", static_cast<uint32>(ChunkPtr[0][i]));
			}

			std::cerr << "\n" << std::endl;

			return false;
		}

		std::cerr << std::format("NameArray::InitializeNamePool: '/Script/CoreUObject' not found, continuing on the 'None' entry (header size 0x{:X}).\n", FNameEntryHeaderSize) << std::endl;
	}

	NameEntryStride = FNameEntryHeaderSize == 2 ? 2 : 4;
	Off::InSDK::NameArray::FNameEntryStride = NameEntryStride;

	ByIndex = [](void* NamesArray, int32 ComparisonIndex, int32 NamePoolBlockOffsetBits) -> void*
	{
		const int32 ChunkIdx = ComparisonIndex >> NamePoolBlockOffsetBits;
		const int32 InChunkOffset = (ComparisonIndex & ((1 << NamePoolBlockOffsetBits) - 1)) * NameEntryStride;

		const bool bIsBeyondLastChunk = ChunkIdx == NameArray::GetNumChunks() && InChunkOffset > NameArray::GetByteCursor();

		if (ChunkIdx < 0 || ChunkIdx >= GetNumChunks() || bIsBeyondLastChunk)
			return nullptr;

		uint8_t* ChunkPtr = reinterpret_cast<uint8_t*>(NamesArray) + 0x10;

		return reinterpret_cast<uint8_t**>(ChunkPtr)[ChunkIdx] + InChunkOffset;
	};

	Settings::Internal::bUseNamePool = true;
	FNameEntry::Init(reinterpret_cast<uint8*>(ChunkPtr), FNameEntryHeaderSize);

	return true;
}


/* 
 * Finds a call to FName::GetNames, OR a reference to GNames directly, if the call has been inlined
 * 
 * returns { GetNames/GNames, bIsGNamesDirectly };
*/
inline std::pair<uintptr_t, bool> FindFNameGetNamesOrGNames_Windows(const uintptr_t EnterCriticalSectionAddress, const uintptr_t StartAddress)
{
#ifdef PLATFORM_WINDOWS

	/* 2 bytes operation + 4 bytes relative offset */
	constexpr int32 ASMRelativeCallSizeBytes = 0x6;

	/* Range from "ByteProperty" which we want to search upwards for "GetNames" call */
	constexpr int32 GetNamesCallSearchRange = 0x150;

	/* Find a reference to the string "ByteProperty" in 'FName::StaticInit' */
	const uint8* BytePropertyStringAddress = static_cast<uint8*>(Platform::FindByStringInAllSections(L"ByteProperty", StartAddress, 0x0, Settings::General::bSearchOnlyExecutableSectionsForStrings));

	/* Important to prevent infinite-recursion */
	if (!BytePropertyStringAddress)
		return { 0x0, false };

	for (int i = 0; i < GetNamesCallSearchRange; i++)
	{
		/* Check upwards (yes negative indexing) for a relative call opcode */
		if (BytePropertyStringAddress[-i] != 0xFF)
			continue;

#if defined(_WIN64)
		const uintptr_t CallTarget = Architecture_x86_64::Resolve32BitSectionRelativeCall(reinterpret_cast<uintptr_t>(BytePropertyStringAddress - i));
#elif defined(_WIN32)
		uintptr_t CallTarget = Architecture_x86_64::Resolve32bitAbsoluteCall(reinterpret_cast<uintptr_t>(BytePropertyStringAddress - i));
#endif

		if (CallTarget != EnterCriticalSectionAddress)
			continue;

		const uintptr_t InstructionAfterCall = reinterpret_cast<uintptr_t>(BytePropertyStringAddress - (i - ASMRelativeCallSizeBytes));
		
		/* Check if we're dealing with a 'call' opcode */
		if (*reinterpret_cast<const uint8*>(InstructionAfterCall) == 0xE8)
			return { Architecture_x86_64::Resolve32BitRelativeCall(InstructionAfterCall), false };

		// Looks like on 32bit like literally everything is absolute???? fuck you
#if defined(_WIN64)
		return { Architecture_x86_64::Resolve32BitRelativeMove(InstructionAfterCall), true };
#elif defined(_WIN32)
		return { Architecture_x86_64::Resolve32bitAbsoluteMove(InstructionAfterCall), true };
#endif
	}

	/* Continue and search for another reference to "ByteProperty", safe because we're checking if another string-ref was found*/
	return FindFNameGetNamesOrGNames_Windows(EnterCriticalSectionAddress, reinterpret_cast<uintptr_t>(BytePropertyStringAddress) + ASMRelativeCallSizeBytes);

#endif // PLATFORM_WINDOWS
};

bool NameArray::TryFindNameArray_Windows()
{
#ifdef PLATFORM_WINDOWS

	/* Type of 'static TNameEntryArray& FName::GetNames()' */
	using GetNameType = void* (*)();

	/* Range from 'FName::GetNames' which we want to search down for 'mov register, GNames' */
	constexpr int32 GetNamesCallSearchRange = 0x100;

	const void* EnterCriticalSectionAddress = Platform::GetAddressOfImportedFunctionFromAnyModule("kernel32.dll", "EnterCriticalSection");

	auto [Address, bIsGNamesDirectly] = FindFNameGetNamesOrGNames_Windows(reinterpret_cast<uintptr_t>(EnterCriticalSectionAddress), Platform::GetModuleBase());

	if (Address == 0x0)
		return false;

	if (bIsGNamesDirectly)
	{
		if (!Platform::IsAddressInProcessRange(Address) || Platform::IsBadReadPtr(*reinterpret_cast<void**>(Address)))
			return false;

		Off::InSDK::NameArray::GNames = Platform::GetOffset(Address);
		return true;
	}

	// TODO (encryqed): Fix below for 32-bit ue shit 

	/* Call GetNames to retreive the pointer to the allocation of the name-table, used for later comparison */
	void* Names = reinterpret_cast<GetNameType>(Address)();

	for (int i = 0; i < GetNamesCallSearchRange; i++)
	{
		/* Check upwards (yes negative indexing) for a relative call opcode */
		if (*reinterpret_cast<const uint16*>(Address + i) != 0x8B48)
			continue;

		const uintptr_t MoveTarget = Architecture_x86_64::Resolve32BitRelativeMove(Address + i);

		if (!Platform::IsAddressInProcessRange(MoveTarget))
			continue;

		const void* ValueOfMoveTargetAsPtr = *reinterpret_cast<void**>(MoveTarget);

		if (Platform::IsBadReadPtr(ValueOfMoveTargetAsPtr) || ValueOfMoveTargetAsPtr != Names)
			continue;

		Off::InSDK::NameArray::GNames = Platform::GetOffset(MoveTarget);
		return true;
	}
	
	return false;

#endif // PLATFORM_WINDOWS
}

bool NameArray::TryFindNamePool_Windows()
{
#ifdef PLATFORM_WINDOWS

	// TODO (encryqed): Fix this below for 32-bit ue games ig?

	/* Number of bytes we want to search for an indirect call to InitializeSRWLock */
	constexpr int32 InitSRWLockSearchRange = 0x50;

	/* Number of bytes we want to search for lea instruction loading the string "ByteProperty" */
	constexpr int32 BytePropertySearchRange = 0x2A0;

	/* FNamePool::FNamePool contains a call to InitializeSRWLock or RtlInitializeSRWLock, we're going to check for that later */
	const uintptr_t InitSRWLockAddress = reinterpret_cast<uintptr_t>(Platform::GetAddressOfImportedFunctionFromAnyModule("kernel32.dll", "InitializeSRWLock"));
	const uintptr_t RtlInitSRWLockAddress = reinterpret_cast<uintptr_t>(Platform::GetAddressOfImportedFunctionFromAnyModule("ntdll.dll", "RtlInitializeSRWLock"));

	/* Singleton instance of FNamePool, which is passed as a parameter to FNamePool::FNamePool */
	void* NamePoolIntance = nullptr;

	uintptr_t SigOccurrence = 0x0;;

	uintptr_t Counter = 0x0;

	while (!NamePoolIntance)
	{
		/* add 0x1 so we don't find the same occurence again and cause an infinite loop (20min. of debugging for that) */
		if (SigOccurrence > 0x0)
			SigOccurrence += 0x1;

		/* Find the next occurence of this signature to see if that may be a call to the FNamePool constructor */
		SigOccurrence = reinterpret_cast<uintptr_t>(Platform::FindPattern("48 8D 0D ? ? ? ? E8", 0x0, true, SigOccurrence));

		if (SigOccurrence == 0x0)
			break;

		constexpr int32 SizeOfMovInstructionBytes = 0x7;

		const uintptr_t PossibleConstructorAddress = Architecture_x86_64::Resolve32BitRelativeCall(SigOccurrence + SizeOfMovInstructionBytes);

		if (!Platform::IsAddressInProcessRange(PossibleConstructorAddress))
			continue;

		for (int i = 0; i < InitSRWLockSearchRange; i++)
		{
			/* Check for a relative call with the opcodes FF 15 00 00 00 00 */
			if (*reinterpret_cast<uint16*>(PossibleConstructorAddress + i) != 0x15FF)
				continue;

			const uintptr_t RelativeCallTarget = Architecture_x86_64::Resolve32BitSectionRelativeCall(PossibleConstructorAddress + i);

			if (!Platform::IsAddressInProcessRange(RelativeCallTarget))
				continue;

			const uintptr_t ValueOfCallTarget = *reinterpret_cast<uintptr_t*>(RelativeCallTarget);

			if (ValueOfCallTarget != InitSRWLockAddress && ValueOfCallTarget != RtlInitSRWLockAddress)
				continue;

			/* Try to find the "ByteProperty" string, as it's always referenced in FNamePool::FNamePool, so we use it to verify that we got the right function */
			const void* StringRef = Platform::FindByStringInAllSections(L"ByteProperty", PossibleConstructorAddress, BytePropertySearchRange, Settings::General::bSearchOnlyExecutableSectionsForStrings);

			/* We couldn't find a wchar_t string L"ByteProperty", now see if we can find a char string "ByteProperty" */
			if (StringRef == nullptr)
				StringRef = Platform::FindByStringInAllSections("ByteProperty", PossibleConstructorAddress, BytePropertySearchRange, Settings::General::bSearchOnlyExecutableSectionsForStrings);

			if (StringRef)
			{
				NamePoolIntance = reinterpret_cast<void*>(Architecture_x86_64::Resolve32BitRelativeMove(SigOccurrence));
				break;
			}
		}
	}

	if (NamePoolIntance)
	{
		Off::InSDK::NameArray::GNames = Platform::GetOffset(NamePoolIntance);
		return true;
	}

	return false;

#endif // PLATFORM_WINDOWS
}

/*
 * Finds GFNamePool by scanning FName::AppendString's prologue for the lazy-init pattern
 *
 * UE 5.4.4+ inlines the NamePool init at every AppendString site, producing a 'lea r8, GFNamePool' /
 * 'lea rcx, GFNamePool' pair within a few bytes of each other. TryFindNamePool_Windows can't see
 * GFNamePool because modern UE has no standalone FNamePool::FNamePool constructor matching its
 * lea+call signature.
*/
bool NameArray::TryFindNamePoolLazyInit_Windows()
{
#ifdef PLATFORM_WINDOWS

	if (Off::InSDK::Name::AppendNameToString == 0x0)
		return false;

	const uintptr_t AppendStringAddress = Platform::GetModuleBase() + Off::InSDK::Name::AppendNameToString;

	constexpr int32 ScanRange = 0x80;
	constexpr int32 PairSearchWindow = 0x20;

	const uint8* Begin = reinterpret_cast<const uint8*>(AppendStringAddress);
	const uint8* End = Begin + ScanRange - PairSearchWindow;

	for (const uint8* Bytes = Begin; Bytes < End; Bytes++)
	{
		const bool bIsLeaR8 = Bytes[0] == 0x4C && Bytes[1] == 0x8D && Bytes[2] == 0x05;
		const bool bIsLeaRcx = Bytes[0] == 0x48 && Bytes[1] == 0x8D && Bytes[2] == 0x0D;

		if (!bIsLeaR8 && !bIsLeaRcx)
			continue;

		const uintptr_t TargetA = Architecture_x86_64::Resolve32BitRelativeLea(reinterpret_cast<uintptr_t>(Bytes));

		if (!Platform::IsAddressInWritableSection(TargetA))
			continue;

		for (int i = 0x7; i < PairSearchWindow; i++)
		{
			const uint8* PairBytes = Bytes + i;

			const bool bPairIsLeaR8 = bIsLeaRcx && PairBytes[0] == 0x4C && PairBytes[1] == 0x8D && PairBytes[2] == 0x05;
			const bool bPairIsLeaRcx = bIsLeaR8 && PairBytes[0] == 0x48 && PairBytes[1] == 0x8D && PairBytes[2] == 0x0D;

			if (!bPairIsLeaR8 && !bPairIsLeaRcx)
				continue;

			const uintptr_t TargetB = Architecture_x86_64::Resolve32BitRelativeLea(reinterpret_cast<uintptr_t>(PairBytes));

			if (TargetB != TargetA)
				continue;

			Off::InSDK::NameArray::GNames = Platform::GetOffset(TargetA);
			return true;
		}
	}

	return false;

#endif // PLATFORM_WINDOWS
}

bool NameArray::TryInit(bool bIsTestOnly)
{
	const uintptr_t ImageBase = Platform::GetModuleBase();

	uint8* GNamesAddress = nullptr;

	bool bFoundNameArray = false;
	bool bFoundnamePool = false;

	if (CALL_PLATFORM_SPECIFIC_FUNCTION(NameArray::TryFindNameArray))
	{
		std::cerr << std::format("Found 'TNameEntryArray GNames' at offset 0x{:X}\n", Off::InSDK::NameArray::GNames) << std::endl;
		GNamesAddress = *reinterpret_cast<uint8**>(ImageBase + Off::InSDK::NameArray::GNames);// Derefernce
		Settings::Internal::bUseNamePool = false;
		bFoundNameArray = true;
	}
	else if (CALL_PLATFORM_SPECIFIC_FUNCTION(NameArray::TryFindNamePoolLazyInit))
	{
		std::cerr << std::format("Found 'FNamePool GNames' (lazy-init) at offset 0x{:X}\n", Off::InSDK::NameArray::GNames) << std::endl;
		GNamesAddress = reinterpret_cast<uint8*>(ImageBase + Off::InSDK::NameArray::GNames);
		Settings::Internal::bUseNamePool = true;
		bFoundnamePool = true;
	}
	else if (CALL_PLATFORM_SPECIFIC_FUNCTION(NameArray::TryFindNamePool))
	{
		std::cerr << std::format("Found 'FNamePool GNames' at offset 0x{:X}\n", Off::InSDK::NameArray::GNames) << std::endl;
		GNamesAddress = reinterpret_cast<uint8*>(ImageBase + Off::InSDK::NameArray::GNames); // No derefernce
		Settings::Internal::bUseNamePool = true;
		bFoundnamePool = true;
	}

	if (!bFoundNameArray && !bFoundnamePool)
	{
		std::cerr << "\n\nCould not find GNames!\n\n" << std::endl;
		return false;
	}

	if (bIsTestOnly)
		return false;

	if (bFoundNameArray && NameArray::InitializeNameArray(GNamesAddress))
	{
		GNames = GNamesAddress;
		Settings::Internal::bUseNamePool = false;
		FNameEntry::Init();
		return true;
	}
	else if (bFoundnamePool && NameArray::InitializeNamePool(reinterpret_cast<uint8_t*>(GNamesAddress)))
	{
		GNames = GNamesAddress;
		Settings::Internal::bUseNamePool = true;
		/* FNameEntry::Init() was moved into NameArray::InitializeNamePool to avoid duplicated logic */
		return true;
	}

	std::cerr << "The address that was found couldn't be used by the generator, this might be due to GNames-encryption.\n" << std::endl;

	return false;
}


bool NameArray::TryInit(int32 OffsetOverride, bool bIsNamePool, const char* const ModuleName)
{
	const uintptr_t ImageBase = Platform::GetModuleBase(ModuleName);

	uint8* GNamesAddress = nullptr;

	const bool bIsNameArrayOverride = !bIsNamePool;
	const bool bIsNamePoolOverride = bIsNamePool;

	bool bFoundNameArray = false;
	bool bFoundnamePool = false;

	Off::InSDK::NameArray::GNames = OffsetOverride;

	if (bIsNameArrayOverride)
	{
		std::cerr << std::format("Overwrote offset: 'TNameEntryArray GNames' set as offset 0x{:X}\n", Off::InSDK::NameArray::GNames) << std::endl;
		GNamesAddress = *reinterpret_cast<uint8**>(ImageBase + Off::InSDK::NameArray::GNames);// Derefernce
		Settings::Internal::bUseNamePool = false;
		bFoundNameArray = true;
	}
	else if (bIsNamePoolOverride)
	{
		std::cerr << std::format("Overwrote offset: 'FNamePool GNames' set as offset 0x{:X}\n", Off::InSDK::NameArray::GNames) << std::endl;
		GNamesAddress = reinterpret_cast<uint8*>(ImageBase + Off::InSDK::NameArray::GNames); // No derefernce
		Settings::Internal::bUseNamePool = true;
		bFoundnamePool = true;
	}

	if (!bFoundNameArray && !bFoundnamePool)
	{
		std::cerr << "\n\nCould not find GNames!\n\n" << std::endl;
		return false;
	}

	if (bFoundNameArray && NameArray::InitializeNameArray(GNamesAddress))
	{
		GNames = GNamesAddress;
		Settings::Internal::bUseNamePool = false;
		FNameEntry::Init();
		return true;
	}
	else if (bFoundnamePool && NameArray::InitializeNamePool(reinterpret_cast<uint8_t*>(GNamesAddress)))
	{
		GNames = GNamesAddress;
		Settings::Internal::bUseNamePool = true;
		/* FNameEntry::Init() was moved into NameArray::InitializeNamePool to avoid duplicated logic */
		return true;
	}

	std::cerr << "The address was overwritten, but couldn't be used. This might be due to GNames-encryption.\n" << std::endl;

	return false;
}

bool NameArray::SetGNamesWithoutCommitting()
{
	/* GNames is already set */
	if (Off::InSDK::NameArray::GNames != 0x0)
		return false;

	if (CALL_PLATFORM_SPECIFIC_FUNCTION(NameArray::TryFindNameArray))
	{
		std::cerr << std::format("Found 'TNameEntryArray GNames' at offset 0x{:X}\n", Off::InSDK::NameArray::GNames) << std::endl;
		Settings::Internal::bUseNamePool = false;
		return true;
	}
	else if (CALL_PLATFORM_SPECIFIC_FUNCTION(NameArray::TryFindNamePoolLazyInit))
	{
		std::cerr << std::format("Found 'FNamePool GNames' (lazy-init) at offset 0x{:X}\n", Off::InSDK::NameArray::GNames) << std::endl;
		Settings::Internal::bUseNamePool = true;
		return true;
	}
	else if (CALL_PLATFORM_SPECIFIC_FUNCTION(NameArray::TryFindNamePool))
	{
		std::cerr << std::format("Found 'FNamePool GNames' at offset 0x{:X}\n", Off::InSDK::NameArray::GNames) << std::endl;
		Settings::Internal::bUseNamePool = true;
		return true;
	}

	std::cerr << "\n\nCould not find GNames!\n\n" << std::endl;
	return false;
}

void NameArray::PostInit()
{
	if (GNames && Settings::Internal::bUseNamePool)
	{
		// Reverse-order iteration because newer objects are more likely to have a chunk-index equal to NumChunks - 1
		
		NameArray::FNameBlockOffsetBits = 0xE;

		int i = ObjectArray::Num();
		while (i >= 0)
		{
			const int32 CurrentBlock = NameArray::GetNumChunks();

			UEObject Obj = ObjectArray::GetByIndex(i);

			if (!Obj)
			{
				i--;
				continue;
			}

			const int32 ObjNameChunkIdx = Obj.GetFName().GetCompIdx() >> NameArray::FNameBlockOffsetBits;

			if (ObjNameChunkIdx == CurrentBlock)
				break;

			if (ObjNameChunkIdx > CurrentBlock)
			{
				NameArray::FNameBlockOffsetBits++;
				i = ObjectArray::Num();
			}

			i--;
		}
		Off::InSDK::NameArray::FNamePoolBlockOffsetBits = NameArray::FNameBlockOffsetBits;

		std::cerr << "NameArray::FNameBlockOffsetBits: 0x" << std::hex << NameArray::FNameBlockOffsetBits << "\n" << std::endl;
	}
}

int32 NameArray::GetNumChunks()
{
	return *reinterpret_cast<int32*>(GNames + Off::NameArray::MaxChunkIndex);
}

int32 NameArray::GetNumElements()
{
	return !Settings::Internal::bUseNamePool ? *reinterpret_cast<int32*>(GNames + Off::NameArray::NumElements) : 0;
}

int32 NameArray::GetByteCursor()
{
	return Settings::Internal::bUseNamePool ? *reinterpret_cast<int32*>(GNames + Off::NameArray::ByteCursor) : 0;
}

FNameEntry NameArray::GetNameEntry(const void* Name)
{
	return ByIndex(GNames, FName(Name).GetCompIdx(), FNameBlockOffsetBits);
}

FNameEntry NameArray::GetNameEntry(int32 Idx)
{
	return ByIndex(GNames, Idx, FNameBlockOffsetBits);
}

void NameArray::ForEachName(void(*Callback)(const std::wstring& Name, void* Context), void* Context)
{
	if (!Settings::Internal::bUseNamePool || !GNames || !FNameEntry::GetStr)
		return;

	const int32 HeaderOffset = Off::FNameEntry::NamePool::HeaderOffset;
	const int32 StringOffset = Off::FNameEntry::NamePool::StringOffset;
	const int64 Stride = NameEntryStride > 0 ? NameEntryStride : 2;
	const int64 BlockBytes = Stride << FNameBlockOffsetBits;
	const int32 LastBlock = GetNumChunks();
	const int64 Cursor = GetByteCursor();

	uint8** Blocks = reinterpret_cast<uint8**>(GNames + 0x10);

	for (int32 Block = 0; Block <= LastBlock; Block++)
	{
		uint8* Base = Blocks[Block];

		if (!Base || Platform::IsBadReadPtr(Base))
			continue;

		const int64 End = Block == LastBlock ? Cursor : BlockBytes;
		int64 Offset = 0;

		while (Offset + StringOffset + 8 <= End)
		{
			uint8* Entry = Base + Offset;

			const uint16 Header = *reinterpret_cast<uint16*>(Entry + HeaderOffset);
			const int32 Len = Header >> FNameEntry::FNameEntryLengthShiftCount;
			const bool bWide = Header & FNameEntry::NameWideMask;

			int64 Size = 0;

			if (Len == 0)
			{
				const int32 IdOffset = StringOffset + ((StringOffset == 6) * 2);

				if (Header == 0 && *reinterpret_cast<uint64*>(Entry + IdOffset) == 0)
					break;

				Size = IdOffset + 8;
			}
			else
			{
				Size = StringOffset + static_cast<int64>(Len) * (bWide ? 2 : 1);

				if (Offset + Size > End)
					break;

				Callback(FNameEntry(Entry).GetWString(), Context);
			}

			Offset += (Size + Stride - 1) / Stride * Stride;
		}
	}
}
