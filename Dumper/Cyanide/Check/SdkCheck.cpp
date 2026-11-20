#include <Windows.h>

#include <format>
#include <fstream>
#include <iostream>

#include "Cyanide/Check/SdkCheck.h"
#include "Unreal/ObjectArray.h"
#include "Unreal/UnrealObjects.h"
#include "Settings.h"

namespace SdkCheck
{
	static std::vector<FResult> Results;

	struct FTextRange
	{
		uintptr_t Start = 0;
		uintptr_t End = 0;

		bool Contains(const void* Address) const
		{
			const uintptr_t Value = reinterpret_cast<uintptr_t>(Address);
			return Value >= Start && Value < End;
		}
	};

	static FTextRange GetTextRange()
	{
		uint8_t* Base = reinterpret_cast<uint8_t*>(GetModuleHandleW(nullptr));
		IMAGE_NT_HEADERS* Nt = reinterpret_cast<IMAGE_NT_HEADERS*>(Base + reinterpret_cast<IMAGE_DOS_HEADER*>(Base)->e_lfanew);
		IMAGE_SECTION_HEADER* Section = IMAGE_FIRST_SECTION(Nt);

		for (int i = 0; i < Nt->FileHeader.NumberOfSections; i++)
		{
			if (Section[i].Characteristics & IMAGE_SCN_MEM_EXECUTE)
				return { reinterpret_cast<uintptr_t>(Base + Section[i].VirtualAddress), reinterpret_cast<uintptr_t>(Base + Section[i].VirtualAddress + Section[i].Misc.VirtualSize) };
		}

		return {};
	}

	static void Add(const std::string& Name, EStatus Status, const std::string& Detail)
	{
		Results.push_back({ Name, Status, Detail });
	}

	static EStatus ByRate(int64_t Bad, int64_t Total, double WarnRate, double FailRate)
	{
		if (Total == 0)
			return EStatus::Fail;

		const double Rate = static_cast<double>(Bad) / static_cast<double>(Total);

		if (Rate > FailRate)
			return EStatus::Fail;

		return Rate > WarnRate ? EStatus::Warn : EStatus::Pass;
	}

	static bool IsCleanName(const std::string& Name)
	{
		if (Name.empty() || Name.size() > 0x400)
			return false;

		for (const char C : Name)
		{
			if (C < 0x20 || C > 0x7E)
				return false;
		}

		return true;
	}

	static void CheckObjectArray()
	{
		const int32 Num = ObjectArray::Num();

		if (Num < 0x1000 || Num > 0x800000)
		{
			Add("Object array", EStatus::Fail, std::format("Num = {} looks wrong", Num));
			return;
		}

		const int32 Step = Num > 20000 ? Num / 20000 : 1;

		int64_t Total = 0, BadIndex = 0, BadName = 0, BadClass = 0;
		std::string FirstBadIndex, FirstBadName, FirstBadClass;

		for (int32 i = 0; i < Num; i += Step)
		{
			UEObject Obj = ObjectArray::GetByIndex<UEObject>(i);

			if (!Obj)
				continue;

			Total++;

			if (Obj.GetIndex() != i)
			{
				if (BadIndex++ == 0)
					FirstBadIndex = std::format("item {} has Index {}", i, Obj.GetIndex());
			}

			const std::string Name = Obj.GetName();

			if (!IsCleanName(Name) || Name == "None")
			{
				if (BadName++ == 0)
					FirstBadName = std::format("item {} name '{}'", i, Name.substr(0, 40));
			}

			UEClass Class = Obj.GetClass();

			if (!Class || !Class.IsA(EClassCastFlags::Class) || !Class.GetClass() || !Class.GetClass().IsA(EClassCastFlags::Class))
			{
				if (BadClass++ == 0)
					FirstBadClass = std::format("item {} ({})", i, Name.substr(0, 40));
			}
		}

		Add("Object array", ByRate(BadIndex, Total, 0.0, 0.01), std::format("Num {}, {} sampled, {} with wrong Index{}", Num, Total, BadIndex, FirstBadIndex.empty() ? "" : ", e.g. " + FirstBadIndex));
		Add("Object names", ByRate(BadName, Total, 0.001, 0.02), std::format("{} of {} unreadable{}", BadName, Total, FirstBadName.empty() ? "" : ", e.g. " + FirstBadName));
		Add("Object classes", ByRate(BadClass, Total, 0.0, 0.01), std::format("{} of {} with a broken Class{}", BadClass, Total, FirstBadClass.empty() ? "" : ", e.g. " + FirstBadClass));
	}

	static void CheckCastFlags()
	{
		struct FExpect { const char* Class; EClassCastFlags Flag; };

		static const FExpect Expected[] =
		{
			{ "Class", EClassCastFlags::Class },
			{ "Struct", EClassCastFlags::Struct },
			{ "ScriptStruct", EClassCastFlags::ScriptStruct },
			{ "Function", EClassCastFlags::Function },
			{ "Enum", EClassCastFlags::Enum },
			{ "Package", EClassCastFlags::Package },
			{ "Actor", EClassCastFlags::Actor },
			{ "Field", EClassCastFlags::Field },
		};

		int32 Missing = 0, Wrong = 0;
		std::string Notes;

		for (const FExpect& E : Expected)
		{
			UEClass Class = ObjectArray::FindClassFast(E.Class);

			if (!Class)
			{
				Missing++;
				Notes += std::format(" {} not found;", E.Class);
				continue;
			}

			if (!Class.IsType(E.Flag))
			{
				Wrong++;
				Notes += std::format(" {} CastFlags 0x{:X};", E.Class, static_cast<uint64>(Class.GetCastFlags()));
			}
		}

		const EStatus Status = (Missing || Wrong) ? EStatus::Fail : EStatus::Pass;
		Add("Cast flags", Status, Notes.empty() ? std::format("{} core classes OK", std::size(Expected)) : Notes);
	}

	static void CheckKnownStructs()
	{
		const bool bLWC = Settings::Internal::bUseLargeWorldCoordinates;
		const int32 Real = bLWC ? 8 : 4;

		struct FExpect { const char* Name; int32 Size; };

		const FExpect Sizes[] =
		{
			{ "Vector", Real * 3 },
			{ "Vector2D", Real * 2 },
			{ "Rotator", Real * 3 },
			{ "Quat", Real * 4 },
			{ "Transform", Real * 12 },
			{ "Guid", 0x10 },
			{ "LinearColor", 0x10 },
			{ "Color", 0x4 },
			{ "IntPoint", 0x8 },
		};

		int32 Bad = 0, Checked = 0;
		std::string Notes;

		UEClass ObjectClass = ObjectArray::FindClassFast("Object");

		if (ObjectClass)
		{
			Checked++;

			if (ObjectClass.GetStructSize() != 0x28)
			{
				Bad++;
				Notes += std::format(" Object size 0x{:X};", ObjectClass.GetStructSize());
			}
		}

		for (const FExpect& E : Sizes)
		{
			UEStruct Struct = ObjectArray::FindStructFast(E.Name);

			if (!Struct)
				continue;

			Checked++;

			if (Struct.GetStructSize() != E.Size)
			{
				Bad++;
				Notes += std::format(" {} size 0x{:X} (want 0x{:X});", E.Name, Struct.GetStructSize(), E.Size);
			}
		}

		Add("Known struct sizes", Checked < 5 ? EStatus::Fail : (Bad ? EStatus::Fail : EStatus::Pass), Notes.empty() ? std::format("{} structs match", Checked) : Notes);

		struct FMember { const char* Struct; const char* Member; int32 Offset; int32 Size; const char* Type; };

		const FMember Members[] =
		{
			{ "Vector", "X", 0, Real, bLWC ? "DoubleProperty" : "FloatProperty" },
			{ "Vector", "Y", Real, Real, bLWC ? "DoubleProperty" : "FloatProperty" },
			{ "Vector", "Z", Real * 2, Real, bLWC ? "DoubleProperty" : "FloatProperty" },
			{ "Guid", "A", 0x0, 0x4, "IntProperty" },
			{ "Guid", "B", 0x4, 0x4, "IntProperty" },
			{ "Guid", "C", 0x8, 0x4, "IntProperty" },
			{ "Guid", "D", 0xC, 0x4, "IntProperty" },
			{ "LinearColor", "R", 0x0, 0x4, "FloatProperty" },
			{ "LinearColor", "A", 0xC, 0x4, "FloatProperty" },
			{ "Color", "B", 0x0, 0x1, "ByteProperty" },
		};

		Bad = 0;
		Checked = 0;
		Notes.clear();

		for (const FMember& M : Members)
		{
			UEStruct Struct = ObjectArray::FindStructFast(M.Struct);

			if (!Struct)
				continue;

			UEProperty Prop = Struct.FindMember(M.Member);
			Checked++;

			if (!Prop)
			{
				Bad++;
				Notes += std::format(" {}::{} missing;", M.Struct, M.Member);
				continue;
			}

			if (Prop.GetOffset() != M.Offset || Prop.GetSize() != M.Size || Prop.GetPropClassName() != M.Type)
			{
				Bad++;
				Notes += std::format(" {}::{} at 0x{:X} size 0x{:X} {};", M.Struct, M.Member, Prop.GetOffset(), Prop.GetSize(), Prop.GetPropClassName());
			}
		}

		Add("Known members", Checked < 5 ? EStatus::Fail : (Bad ? EStatus::Fail : EStatus::Pass), Notes.empty() ? std::format("{} members match", Checked) : Notes);

		UEStruct Vector = ObjectArray::FindStructFast("Vector");

		if (Vector)
		{
			const int16 Align = Vector.GetMinAlignment();
			Add("Min alignment", Align == Real ? EStatus::Pass : EStatus::Warn, std::format("Vector MinAlignment {} (want {})", Align, Real));
		}
	}

	static void CheckAllStructs(const FTextRange& Text)
	{
		int64_t Structs = 0, BadInheritance = 0;
		int64_t Props = 0, BadBounds = 0, BadClass = 0, BadFlags = 0;
		int64_t Bools = 0, BadBools = 0;
		int64_t Natives = 0, BadNatives = 0, NullNatives = 0;

		std::string FirstInheritance, FirstBounds, FirstClass, FirstFlags, FirstBool, FirstNative;

		for (UEObject Obj : ObjectArray())
		{
			if (!Obj.IsA(EClassCastFlags::Struct))
				continue;

			UEStruct Struct = Obj.Cast<UEStruct>();
			const int32 Size = Struct.GetStructSize();
			Structs++;

			UEStruct Super = Struct.GetSuper();

			if (Super && Super.GetStructSize() > Size && !Obj.IsA(EClassCastFlags::Function))
			{
				if (BadInheritance++ == 0)
					FirstInheritance = std::format("{} 0x{:X} < super {} 0x{:X}", Struct.GetName(), Size, Super.GetName(), Super.GetStructSize());
			}

			if (Obj.IsA(EClassCastFlags::Function))
			{
				UEFunction Func = Obj.Cast<UEFunction>();

				if (Func.HasFlags(EFunctionFlags::Native))
				{
					Natives++;

					if (!Func.GetExecFunction())
						NullNatives++;
					else if (!Text.Contains(Func.GetExecFunction()))
					{
						if (BadNatives++ == 0)
							FirstNative = std::format("{} -> {}", Func.GetName(), Func.GetExecFunction());
					}
				}
			}

			for (UEProperty Prop : Struct.GetProperties())
			{
				Props++;

				const int32 Offset = Prop.GetOffset();
				const int32 ElementSize = Prop.GetSize();
				const int32 ArrayDim = Prop.GetArrayDim();

				if (Offset < 0 || ElementSize <= 0 || ElementSize > 0x100000 || ArrayDim <= 0 || ArrayDim > 0x10000 || static_cast<int64_t>(Offset) + static_cast<int64_t>(ElementSize) * ArrayDim > Size)
				{
					if (BadBounds++ == 0)
						FirstBounds = std::format("{}::{} at 0x{:X} size 0x{:X} x{} in 0x{:X}", Struct.GetName(), Prop.GetName(), Offset, ElementSize, ArrayDim, Size);
				}

				const std::string ClassName = Prop.GetPropClassName();

				if (ClassName.size() < 8 || !ClassName.ends_with("Property"))
				{
					if (BadClass++ == 0)
						FirstClass = std::format("{}::{} is '{}'", Struct.GetName(), Prop.GetName(), ClassName.substr(0, 40));
				}

				if (static_cast<uint64>(Prop.GetPropertyFlags()) & 0xE000000000000000ull)
				{
					if (BadFlags++ == 0)
						FirstFlags = std::format("{}::{} flags 0x{:X}", Struct.GetName(), Prop.GetName(), static_cast<uint64>(Prop.GetPropertyFlags()));
				}

				if (Prop.IsA(EClassCastFlags::BoolProperty))
				{
					UEBoolProperty Bool = Prop.Cast<UEBoolProperty>();

					if (!Bool.IsNativeBool())
					{
						Bools++;

						const uint8 Mask = Bool.GetFieldMask();
						const bool bSingleBit = Mask && !(Mask & (Mask - 1));

						if (!bSingleBit || Bool.GetByteOffset() >= ElementSize)
						{
							if (BadBools++ == 0)
								FirstBool = std::format("{}::{} mask 0x{:X} byte {}", Struct.GetName(), Prop.GetName(), Mask, Bool.GetByteOffset());
						}
					}
				}
			}
		}

		auto Detail = [](int64_t Bad, int64_t Total, const char* What, const std::string& First)
		{
			return std::format("{} of {} {}{}", Bad, Total, What, First.empty() ? "" : ", e.g. " + First);
		};

		Add("Inheritance sizes", ByRate(BadInheritance, Structs, 0.0, 0.005), Detail(BadInheritance, Structs, "structs smaller than their super", FirstInheritance));
		Add("Member bounds", ByRate(BadBounds, Props, 0.0005, 0.01), Detail(BadBounds, Props, "members out of bounds", FirstBounds));
		Add("Property classes", ByRate(BadClass, Props, 0.0, 0.001), Detail(BadClass, Props, "with a bad field class", FirstClass));
		Add("Property flags", ByRate(BadFlags, Props, 0.0, 0.001), Detail(BadFlags, Props, "with impossible flags", FirstFlags));
		Add("Bitfield bools", ByRate(BadBools, Bools, 0.0, 0.01), Detail(BadBools, Bools, "with a bad mask/byte", FirstBool));
		Add("Native functions", ByRate(BadNatives, Natives, 0.0, 0.01), Detail(BadNatives, Natives, "exec pointers outside .text", FirstNative) + std::format(", {} stripped (null)", NullNatives));
	}

	static const char* StatusText(EStatus Status)
	{
		switch (Status)
		{
		case EStatus::Pass: return "PASS";
		case EStatus::Warn: return "WARN";
		default: return "FAIL";
		}
	}

	static void OnCheckCrashed()
	{
		Add("Crashed check", EStatus::Fail, "a check faulted while reading game memory");
	}

	static void RunGuarded(void (*Check)())
	{
		__try
		{
			Check();
		}
		__except (EXCEPTION_EXECUTE_HANDLER)
		{
			OnCheckCrashed();
		}
	}

	static void CheckAllStructsDefault()
	{
		CheckAllStructs(GetTextRange());
	}

	const std::vector<FResult>& Run()
	{
		Results.clear();

		RunGuarded(CheckObjectArray);
		RunGuarded(CheckCastFlags);
		RunGuarded(CheckKnownStructs);
		RunGuarded(CheckAllStructsDefault);

		std::cerr << "\nSDK check\n";

		for (const FResult& Result : Results)
			std::cerr << std::format("  [{}] {:<20} {}\n", StatusText(Result.Status), Result.Name, Result.Detail);

		std::cerr << std::format("  {} passed, {} warnings, {} failed\n\n", NumWithStatus(EStatus::Pass), NumWithStatus(EStatus::Warn), NumWithStatus(EStatus::Fail));

		if (NumWithStatus(EStatus::Fail))
			std::cerr << "  Some checks FAILED: offsets in this SDK are probably wrong. Do not trust it until they pass.\n\n";

		return Results;
	}

	const std::vector<FResult>& GetResults()
	{
		return Results;
	}

	int32_t NumWithStatus(EStatus Status)
	{
		int32_t Count = 0;

		for (const FResult& Result : Results)
			Count += Result.Status == Status;

		return Count;
	}

	void Write(const std::filesystem::path& DumperFolder)
	{
		std::ofstream File(DumperFolder / "SdkCheck.txt");

		for (const FResult& Result : Results)
			File << std::format("[{}] {:<20} {}\n", StatusText(Result.Status), Result.Name, Result.Detail);

		File << std::format("\n{} passed, {} warnings, {} failed\n", NumWithStatus(EStatus::Pass), NumWithStatus(EStatus::Warn), NumWithStatus(EStatus::Fail));

		std::cerr << std::format("Wrote {}\n", (DumperFolder / "SdkCheck.txt").string());
	}
}
