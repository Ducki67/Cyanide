
#include <array>
#include <format>
#include <set>
#include <vector>

#include "Unreal/UnrealTypes.h"
#include "Unreal/NameArray.h"

#include "Encoding/UnicodeNames.h"

#include "Architecture.h"


std::string MakeNameValid(std::wstring&& Name)
{
	static constexpr const wchar_t* Numbers[10] =
	{
		L"Zero",
		L"One",
		L"Two",
		L"Three",
		L"Four",
		L"Five",
		L"Six",
		L"Seven",
		L"Eight",
		L"Nine"
	};

	if (Name == L"bool")
		return "Bool";

	if (Name == L"NULL")
		return "NULLL";

	/* Replace 0 with Zero or 9 with Nine, if it is the first letter of the name. */
	if (Name[0] <= '9' && Name[0] >= '0')
	{
		Name.replace(0, 1, Numbers[Name[0] - '0']);
	}
	
	std::u32string Strrr;
	Strrr += UtfN::utf_cp32_t{ 200 };

	std::u32string Utf32Name = UtfN::Utf16StringToUtf32String<std::u32string>(Name);

	bool bIsFirstIteration = true;
	for (auto It = UtfN::utf32_iterator<std::u32string::iterator>(Utf32Name); It; ++It)
	{
		if (bIsFirstIteration && !IsUnicodeCharXIDStart(Name[0]))
		{
			/* Replace invalid starting character with 'm' character. 'm' for "member" */
			Name[0] = 'm';

			bIsFirstIteration = false;
		}

		if (!IsUnicodeCharXIDContinue((*It).Get()))
			It.Replace('_');
	}

	return  UtfN::Utf32StringToUtf8String<std::string>(Utf32Name);;
}


FName::FName(const void* Ptr)
	: Address(static_cast<const uint8*>(Ptr))
{
}

/*
* A pattern-match alone is not enough to trust a candidate. Within a 0x100-0x200 byte window there are several
* 'lea ... call' sequences, and picking the wrong one resolves to a function that is not FName::AppendString.
* That only surfaces as an access-violation on the first real name lookup, deep inside the offset-finder, which
* makes it look like a GNames problem. Verify a candidate really does turn FName indices into names first.
*/
static bool CallAppendStringGuarded(void* const Candidate, const void* const NameData, void* const OutString)
{
	__try
	{
		reinterpret_cast<void(*)(const void*, void*)>(Candidate)(NameData, OutString);
		return true;
	}
	__except (EXCEPTION_EXECUTE_HANDLER)
	{
		return false;
	}
}

static bool IsPlausibleAppendString(void* const Candidate)
{
	if (!Candidate || !Platform::IsAddressInProcessRange(Candidate))
		return false;

	constexpr std::array<int32, 6> ProbeIndices = { 0x1, 0x2, 0x3, 0x5, 0x8, 0xD };
	constexpr int32 BufferNumChars = 0x1000;

	wchar_t* Buffer = static_cast<wchar_t*>(malloc(sizeof(wchar_t) * BufferNumChars));

	if (!Buffer)
		return false;

	std::vector<std::wstring> ResolvedNames;
	bool bFaulted = false;
	bool bBufferWasReplaced = false;

	for (const int32 ProbeIdx : ProbeIndices)
	{
		/* Set both ints so case-preserving builds (ComparisonIndex + DisplayIndex) resolve a different name per probe. */
		alignas(0x8) uint8 NameData[0x18] = {};
		*reinterpret_cast<int32*>(NameData + 0x0) = ProbeIdx;
		*reinterpret_cast<int32*>(NameData + 0x4) = ProbeIdx;

		memset(Buffer, 0x0, sizeof(wchar_t) * BufferNumChars);

		FString Out(Buffer, 0x0, BufferNumChars);

		if (!CallAppendStringGuarded(Candidate, NameData, &Out))
		{
			bFaulted = true;
			break;
		}

		/* The callee grew the array, so our buffer may already have been handed to the engine's allocator. Do not free it. */
		if (Out.CStr() != Buffer)
		{
			bBufferWasReplaced = true;
			break;
		}

		const int32 NumChars = Out.Num();

		if (NumChars <= 0x0 || NumChars > BufferNumChars)
			continue;

		std::wstring Resolved;
		bool bIsPlausible = true;
		bool bHasAlphaNumeric = false;

		for (int32 i = 0x0; i < NumChars; i++)
		{
			const wchar_t Char = Buffer[i];

			if (Char == L'\0')
				break;

			/* Every FName in a shipping build is a printable-ASCII identifier. */
			if (Char < 0x20 || Char > 0x7E)
			{
				bIsPlausible = false;
				break;
			}

			if ((Char >= L'0' && Char <= L'9') || (Char >= L'A' && Char <= L'Z') || (Char >= L'a' && Char <= L'z'))
				bHasAlphaNumeric = true;

			Resolved += Char;
		}

		if (bIsPlausible && bHasAlphaNumeric && !Resolved.empty())
			ResolvedNames.push_back(std::move(Resolved));
	}

	if (!bBufferWasReplaced)
		free(Buffer);

	if (bFaulted || bBufferWasReplaced || ResolvedNames.size() < 0x3)
		return false;

	/* A function handing back the same string for every index is not FName::AppendString either. */
	return std::set<std::wstring>(ResolvedNames.begin(), ResolvedNames.end()).size() >= 0x2;
}

void FName::Init_Windows(bool bForceGNames)
{
#ifdef PLATFORM_WINDOWS

#if defined(_WIN64)
	constexpr std::array<const char*, 6> PossibleSigs = 
	{ 
		"48 8D ? ? 48 8D ? ? E8",
		"48 8D ? ? ? 48 8D ? ? E8",
		"48 8D ? ? 49 8B ? E8",
		"48 8D ? ? ? 49 8B ? E8",
		"48 8D ? ? 48 8B ? E8",
		"48 8D ? ? ? 48 8B ? E8",
	};
#elif defined(_WIN32)
	constexpr std::array<const char*, 1> PossibleSigs = 
	{
		"8D 44 24 ? 8D 4C 24 ? 50 E8",
	};
#endif

	const void* StringRef = Platform::FindByStringInAllSections("ForwardShadingQuality_", 0x0, 0x0, Settings::General::bSearchOnlyExecutableSectionsForStrings);
	
	bool bFoundPotentiallyOverlappingSig = false;

	/*
	* The call to FName::AppendString sits a variable distance behind the "ForwardShadingQuality_" string-reference.
	* On UE4 it is within 0x50 bytes, but UE5 moved it further out (Fortnite 21.40 has it at +0x6A), so widen the
	* search progressively instead of using a single fixed range. The narrow range is tried first so that games
	* which already resolved correctly keep matching the exact same instruction.
	*/
	constexpr std::array<int32, 3> AppendStringSearchRanges = { 0x50, 0x100, 0x200 };

	if (StringRef)
	{
		const char* MatchingSig = nullptr;

		for (const int32 SearchRange : AppendStringSearchRanges)
		{
			for (int i = 0; !AppendString && i < PossibleSigs.size(); i++)
			{
				void* const Candidate = Platform::FindPatternInRange(PossibleSigs[i], StringRef, SearchRange, true, -1/* auto */);

				if (!Candidate)
					continue;

				if (!IsPlausibleAppendString(Candidate))
				{
					std::cerr << std::format("Rejected FName::AppendString candidate at 0x{:X} (range 0x{:X}) - it does not resolve FName indices to names\n", Platform::GetOffset(Candidate), SearchRange);
					continue;
				}

				AppendString = static_cast<decltype(AppendString)>(Candidate);
				MatchingSig = PossibleSigs[i];
			}

			if (AppendString)
				break;
		}

		// This signature partially overlaps with the signature for an inlined FName::AppendString call (see comment below)
		bFoundPotentiallyOverlappingSig = MatchingSig && strcmp(MatchingSig, "48 8D ? ? ? 48 8B ? E8") == 0;
	}

	// Test if AppendString was inlined
	if ((!AppendString || bFoundPotentiallyOverlappingSig) && !bForceGNames && StringRef)
	{
		/*
		* 0x00: 8B ? ?          mov     ecx, [...]
		* 0x03: E8 ? ? ? ?      call    FName::GetComparisonNameEntry
		* 0x08: 48 8D ? ?       lea     rdx, [...]
		* 0x0B: 48 8B C8        mov     rcx, rax
		* 0x10: E8 ? ? ? ?      call    FNameEntry::GetName
		*/
		if (void* SigScanResult = Platform::FindPatternInRange("8B ? ? E8 ? ? ? ? 48 8D ? ? ? 48 8B C8 E8 ? ? ? ?", StringRef, 0x180))
		{
			const uintptr_t ResultAsInt = reinterpret_cast<const uintptr_t>(SigScanResult);

			GetNameEntryFromName = reinterpret_cast<decltype(GetNameEntryFromName)>(Architecture_x86_64::Resolve32BitRelativeCall(ResultAsInt + 0x3));
			AppendString = reinterpret_cast<decltype(AppendString)>(Architecture_x86_64::Resolve32BitRelativeCall(ResultAsInt + 0x10));

			Off::InSDK::Name::GetNameEntryFromName = Platform::GetOffset(GetNameEntryFromName);
			Off::InSDK::Name::bIsAppendStringInlinedAndUsed = true;

			ToStr = [](const void* Name) -> std::wstring
			{
				thread_local FFreableString TempString(1024);

				AppendString(GetNameEntryFromName(FName(Name).GetCompIdx()), TempString);

				std::wstring OutputString = TempString.ToWString();
				TempString.ResetNum();

				const uint32 Number = FName(Name).GetNumber();

				if (Number > 0)
					return OutputString + L'_' + std::to_wstring(Number - 1);

				return OutputString;
			};
		}
	}

	/*
	* UE 5.5 Fortnite (31.30, 31.41): the 'ForwardShadingQuality_' site calls FNameEntry::GetName on an already resolved
	* entry, so neither the direct nor the inlined signature yields FName::AppendString there. The real function is
	* recognised by its body instead: it zeroes the output FString, then reads the ComparisonIndex from the FName.
	*/
	/*
	* UE 5.6+ Fortnite (34.40): same function, different codegen - the FString is zeroed with and-instructions and the
	* REX prefixes are randomized, so it gets its own body signature.
	*/
	static constexpr const char* AppendStringBodySigs[] = {
		"33 ED 48 8B FA 48 89 2A 48 89 6A 08 8B 19 E8",
		"? 83 22 00 83 62 08 00 ? 8B FA 83 62 0C 00 ? 8D 54 24 ? E8",
	};

	for (int SigIdx = 0; AppendString == nullptr && !bForceGNames && SigIdx < static_cast<int>(sizeof(AppendStringBodySigs) / sizeof(AppendStringBodySigs[0])); SigIdx++)
	{
		if (uint8_t* const BodyMatch = static_cast<uint8_t*>(Platform::FindPattern(AppendStringBodySigs[SigIdx])))
		{
			void* Candidate = nullptr;

			for (int32 Back = 0x1; Back < 0x60; Back++)
			{
				uint8_t* const Start = BodyMatch - Back;

				if (Start[-0x1] == 0xCC && Start[0x0] == 0x48 && Start[0x1] == 0x89)
				{
					Candidate = Start;
					break;
				}
			}

			if (Candidate && IsPlausibleAppendString(Candidate))
			{
				AppendString = static_cast<decltype(AppendString)>(Candidate);
				std::cerr << std::format("Found FName::AppendString by its body at 0x{:X}\n", Platform::GetOffset(Candidate));
			}
			else if (Candidate)
			{
				std::cerr << std::format("Rejected body-matched FName::AppendString candidate at 0x{:X}\n", Platform::GetOffset(Candidate));
			}
		}
	}

	if (AppendString == nullptr)
	{
		void* const BackupCandidate = TryFindApendStringBackupStringRef_Windows();

		if (BackupCandidate && IsPlausibleAppendString(BackupCandidate))
			AppendString = static_cast<decltype(AppendString)>(BackupCandidate);
		else if (BackupCandidate)
			std::cerr << std::format("Rejected backup FName::AppendString candidate at 0x{:X} - it does not resolve FName indices to names\n", Platform::GetOffset(BackupCandidate));
	}

	Off::InSDK::Name::AppendNameToString = AppendString && !bForceGNames ? Platform::GetOffset(AppendString) : 0x0;

	if (!AppendString || bForceGNames)
	{
		const bool bInitializedSuccessfully = NameArray::TryInit();

		if (bInitializedSuccessfully)
		{
			ToStr = [](const void* Name) -> std::wstring
			{
				if (!Settings::Internal::bUseOutlineNumberName)
				{
					const uint32 Number = FName(Name).GetNumber();

					if (Number > 0)
						return NameArray::GetNameEntry(Name).GetWString() + L'_' + std::to_wstring(Number - 1);
				}

				return NameArray::GetNameEntry(Name).GetWString();
			};

			return;
		}
		else /* Attempt to find FName::ToString as a final fallback */
		{
			/* Initialize GNames offset without committing to use GNames during the dumping process or in the SDK */
			NameArray::SetGNamesWithoutCommitting();
			FName::InitFallback();
		}
	}

	std::cerr << std::format("Found FName::{} at Offset 0x{:X}\n\n", (Off::InSDK::Name::bIsUsingAppendStringOverToString ? "AppendString" : "ToString"), Off::InSDK::Name::AppendNameToString);

	/* Initialize GNames offset without committing to use GNames during the dumping process or in the SDK */
	NameArray::SetGNamesWithoutCommitting();

	if (ToStr)
		return;

	/*
	* Neither FName::AppendString, FName::ToString nor GNames could be resolved. Installing the AppendString
	* lambda anyway would call a nullptr on the first name lookup and take the whole game down with it, which
	* makes the real failure impossible to see. Fail loudly here instead.
	*/
	if (!AppendString)
	{
		std::cerr << "\n\nFATAL: Could not resolve FName::AppendString, FName::ToString or a usable GNames.\n";
		std::cerr << "Dumping cannot continue. Set a manual override in Generator::InitEngineCore, for example:\n";
		std::cerr << "    FName::Init(0xCED064, FName::EOffsetOverrideType::AppendString);\n" << std::endl;

		Off::InSDK::Name::bFailedToResolveNames = true;

		ToStr = [](const void* Name) -> std::wstring
		{
			return L"UnresolvedName";
		};

		return;
	}

	ToStr = [](const void* Name) -> std::wstring
	{
		thread_local FFreableString TempString(1024);

		AppendString(Name, TempString);

		std::wstring OutputString = TempString.ToWString();
		TempString.ResetNum();

		return OutputString;
	};

#endif // PLATFORM_WINDOWS
}

void FName::Init(int32 OverrideOffset, EOffsetOverrideType OverrideType, bool bIsNamePool, const char* const ModuleName)
{
	if (OverrideType == EOffsetOverrideType::GNames)
	{
		const bool bInitializedSuccessfully = NameArray::TryInit(OverrideOffset, bIsNamePool, ModuleName);

		if (bInitializedSuccessfully)
		{
			ToStr = [](const void* Name) -> std::wstring
			{
				if (!Settings::Internal::bUseOutlineNumberName)
				{
					const uint32 Number = FName(Name).GetNumber();

					if (Number > 0)
						return NameArray::GetNameEntry(Name).GetWString() + L'_' + std::to_wstring(Number - 1);
				}

				return NameArray::GetNameEntry(Name).GetWString();
			};
		}

		return;
	}

	AppendString = reinterpret_cast<decltype(AppendString)>(Platform::GetModuleBase(ModuleName) + OverrideOffset);

	Off::InSDK::Name::AppendNameToString = OverrideOffset;
	Off::InSDK::Name::bIsUsingAppendStringOverToString = OverrideType == EOffsetOverrideType::AppendString;

	ToStr = [](const void* Name) -> std::wstring
	{
		thread_local FFreableString TempString(1024);

		AppendString(Name, TempString);

		std::wstring OutputString = TempString.ToWString();
		TempString.ResetNum();

		return OutputString;
	};

	std::cerr << std::format("Manual-Override: FName::{} --> Offset 0x{:X}\n\n", (Off::InSDK::Name::bIsUsingAppendStringOverToString ? "AppendString" : "ToString"), Off::InSDK::Name::AppendNameToString);
}


void* FName::TryFindApendStringBackupStringRef_Windows()
{

#ifdef PLATFORM_WINDOWS

#if defined(_WIN64)
	constexpr std::array<const char*, 3> PossibleSigs =
	{
		"48 8B ? 48 8B ? ? E8",
		"48 8B ? ? 48 89 ? ? E8",
		"48 8B ? 48 89 ? ? ? E8"
	};
#elif defined(_WIN32)
	constexpr std::array<const char*, 0> PossibleSigs =
	{
		// Todo I guess.
	};
#endif

	const void* StringRef = Platform::FindByStringInAllSections(L" Bone: ", 0x0, 0x0, Settings::General::bSearchOnlyExecutableSectionsForStrings);

	if (StringRef)
	{
		const char* MatchingSig = nullptr;

		// AppendString comes before the string ref, so search upwards (in IDA terms)
		const uintptr_t SigSearchStartAddress = reinterpret_cast<uintptr_t>(StringRef) - 0xB0;

		for (int i = 0; !AppendString && i < PossibleSigs.size(); i++)
		{
			AppendString = static_cast<decltype(AppendString)>(Platform::FindPatternInRange(PossibleSigs[i], SigSearchStartAddress, 0x100, true, -1/* auto */));

			if (AppendString)
				return AppendString;
		}
	}
#endif // PLATFORM_WINDOWS

	return nullptr;
}

void FName::InitFallback()
{
	Off::InSDK::Name::bIsUsingAppendStringOverToString = false;

	void* Conv_NameToStringAddress = FindUnrealExecFunctionByString("Conv_NameToString");

	constexpr std::array<const char*, 3> PossibleSigs =
	{
		"89 44 ? ? 48 01 ? ? E8",
		"48 89 ? ? 48 8D ? ? ? E8",
		"48 89 ? ? ? 48 89 ? ? E8",
	};

	int i = 0;
	while (!AppendString && i < PossibleSigs.size())
	{
		AppendString = static_cast<decltype(AppendString)>(Platform::FindPatternInRange(PossibleSigs[i], Conv_NameToStringAddress, 0x90, -1 /* auto */));

		i++;
	}

	Off::InSDK::Name::AppendNameToString = AppendString ? Platform::GetOffset(AppendString) : 0x0;
}


std::wstring FName::ToRawWString() const
{
	if (!Address)
		return L"None";

	return ToStr(Address);
}

std::wstring FName::ToWString() const
{
	std::wstring OutputString = ToRawWString();

	size_t pos = OutputString.rfind('/');

	if (pos == std::wstring::npos)
		return OutputString;

	return OutputString.substr(pos + 1);
}

std::string FName::ToRawString() const
{
	if (!Address)
		return "None";

	return UtfN::WStringToString(ToRawWString());
}

std::string FName::ToString() const
{
	if (!Address)
		return "None";

	return UtfN::WStringToString(ToWString());
}

std::string FName::ToValidString() const
{
	return MakeNameValid(ToWString());
}

int32 FName::GetCompIdx() const 
{
	return *reinterpret_cast<const int32*>(Address + Off::FName::CompIdx);
}

uint32 FName::GetNumber() const
{
	if (Settings::Internal::bUseOutlineNumberName)
		return 0x0;

	if (Settings::Internal::bUseNamePool)
		return *reinterpret_cast<const uint32*>(Address + Off::FName::Number); // The number is uint32 on versions <= UE4.23 

	return static_cast<uint32_t>(*reinterpret_cast<const int32*>(Address + Off::FName::Number));
}

bool FName::operator==(FName Other) const
{
	return GetCompIdx() == Other.GetCompIdx();
}

bool FName::operator!=(FName Other) const
{
	return GetCompIdx() != Other.GetCompIdx();
}

std::string FName::CompIdxToString(int CmpIdx)
{
	if (!Settings::Internal::bUseCasePreservingName)
	{
		struct FakeFName
		{
			int CompIdx;
			uint8 Pad[0x4];
		} Name(CmpIdx);

		return FName(&Name).ToString();
	}
	else
	{
		struct FakeFName
		{
			int CompIdx;
			uint8 Pad[0xC];
		} Name(CmpIdx);

		return FName(&Name).ToString();
	}
}

void* FName::DEBUGGetAppendString()
{
	return (void*)(AppendString);
}
