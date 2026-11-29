#include <Windows.h>

#include <algorithm>
#include <format>
#include <fstream>
#include <iostream>
#include <unordered_map>
#include <vector>

#include "Cyanide/Native/NativeFunctions.h"
#include "Cyanide/Native/X64.h"
#include "Unreal/ObjectArray.h"
#include "Unreal/UnrealObjects.h"
#include "Json/json.hpp"

namespace NativeFunctions
{
	struct FThunk
	{
		uint32_t NumTargets;
		uintptr_t Targets[24];
		uint32_t NumVtable;
		int32_t Vtable[8];
	};

	struct FEntry
	{
		const void* Function;
		FInfo Info;
	};

	struct FVtable
	{
		std::string Class;
		uintptr_t Address;
	};

	static std::vector<FEntry> Entries;
	static std::unordered_map<const void*, size_t> ByFunction;
	static std::vector<FVtable> Vtables;

	static uintptr_t ImageBase = 0;
	static uintptr_t TextStart = 0;
	static uintptr_t TextEnd = 0;
	static uintptr_t ImageEnd = 0;

	static void InitImage()
	{
		uint8_t* Base = reinterpret_cast<uint8_t*>(GetModuleHandleW(nullptr));
		IMAGE_NT_HEADERS* Nt = reinterpret_cast<IMAGE_NT_HEADERS*>(Base + reinterpret_cast<IMAGE_DOS_HEADER*>(Base)->e_lfanew);
		IMAGE_SECTION_HEADER* Section = IMAGE_FIRST_SECTION(Nt);

		ImageBase = reinterpret_cast<uintptr_t>(Base);
		ImageEnd = ImageBase + Nt->OptionalHeader.SizeOfImage;

		for (int i = 0; i < Nt->FileHeader.NumberOfSections; i++)
		{
			if (Section[i].Characteristics & IMAGE_SCN_MEM_EXECUTE)
			{
				TextStart = ImageBase + Section[i].VirtualAddress;
				TextEnd = TextStart + Section[i].Misc.VirtualSize;
				return;
			}
		}
	}

	static bool InText(uintptr_t Address)
	{
		return Address >= TextStart && Address < TextEnd;
	}

	static bool IsVtableDisp(int32_t Disp)
	{
		return Disp >= 0 && Disp < 0x4000 && (Disp % 8) == 0;
	}

	static void AddTarget(FThunk& Out, uintptr_t Target)
	{
		if (!InText(Target) || Out.NumTargets >= std::size(Out.Targets))
			return;

		for (uint32_t i = 0; i < Out.NumTargets; i++)
		{
			if (Out.Targets[i] == Target)
				return;
		}

		Out.Targets[Out.NumTargets++] = Target;
	}

	static void AddVtable(FThunk& Out, int32_t Disp)
	{
		if (Out.NumVtable < std::size(Out.Vtable))
			Out.Vtable[Out.NumVtable++] = Disp;
	}

	static uintptr_t FollowJmpStub(uintptr_t Address)
	{
		const uint8_t* Code = reinterpret_cast<const uint8_t*>(Address);

		if (Code[0] == 0xE9)
		{
			const uintptr_t Target = Address + 5 + *reinterpret_cast<const int32_t*>(Code + 1);
			return InText(Target) ? Target : Address;
		}

		return Address;
	}

	static void WalkThunk(uintptr_t Exec, FThunk& Out)
	{
		DWORD64 Base = 0;
		PRUNTIME_FUNCTION Entry = RtlLookupFunctionEntry(Exec, &Base, nullptr);

		const uintptr_t Begin = Entry ? Base + Entry->BeginAddress : Exec;
		uintptr_t End = Entry ? Base + Entry->EndAddress : Exec + 0x400;

		if (End <= Exec || End - Exec > 0x4000)
			End = Exec + 0x400;

		int32_t LastLoad = -1;
		int32_t LoadAge = 100;

		for (uintptr_t P = Exec; P < End;)
		{
			X64::FInsn Insn;

			if (!X64::Decode(reinterpret_cast<const uint8_t*>(P), Insn))
				break;

			P += Insn.Length;
			LoadAge++;

			if (Insn.Map == 0 && Insn.Opcode == 0x8B && (Insn.Rex & 0x8) && (Insn.Mod == 1 || Insn.Mod == 2) && Insn.Rm != 4 && IsVtableDisp(Insn.Disp))
			{
				LastLoad = Insn.Disp;
				LoadAge = 0;
			}

			switch (Insn.Flow)
			{
			case X64::EFlow::Call:
				AddTarget(Out, FollowJmpStub(Insn.Target));
				break;

			case X64::EFlow::Jmp:
				if (Insn.Target < Begin || Insn.Target >= End)
					AddTarget(Out, FollowJmpStub(Insn.Target));
				break;

			case X64::EFlow::CallIndirect:
			case X64::EFlow::JmpIndirect:
				if (Insn.Mod != 3 && !Insn.bRipRelative && Insn.Rm != 4 && IsVtableDisp(Insn.Disp))
					AddVtable(Out, Insn.Disp);
				else if (LoadAge <= 4 && LastLoad >= 0)
					AddVtable(Out, LastLoad);
				break;

			case X64::EFlow::Ret:
			case X64::EFlow::Int3:
				if (!Entry)
					P = End;
				break;

			default:
				break;
			}
		}
	}

	static bool WalkThunkGuarded(uintptr_t Exec, FThunk& Out)
	{
		__try
		{
			WalkThunk(Exec, Out);
			return true;
		}
		__except (EXCEPTION_EXECUTE_HANDLER)
		{
			return false;
		}
	}

	static uintptr_t Rva(uintptr_t Address)
	{
		return Address ? Address - ImageBase : 0;
	}

	static void CollectVtables()
	{
		Vtables.clear();

		for (UEObject Obj : ObjectArray())
		{
			if (!Obj.IsA(EClassCastFlags::Class))
				continue;

			UEClass Class = Obj.Cast<UEClass>();
			UEObject Default = Class.GetDefaultObject();

			if (!Default)
				continue;

			const uintptr_t Vft = reinterpret_cast<uintptr_t>(Default.GetVft());

			if (Vft < ImageBase || Vft >= ImageEnd)
				continue;

			UEStruct Super = Class.GetSuper();

			if (Super)
			{
				UEObject SuperDefault = Super.Cast<UEClass>().GetDefaultObject();

				if (SuperDefault && reinterpret_cast<uintptr_t>(SuperDefault.GetVft()) == Vft)
					continue;
			}

			Vtables.push_back({ Class.GetCppName(), Vft });
		}
	}

	void Resolve()
	{
		InitImage();

		Entries.clear();
		ByFunction.clear();

		std::vector<FThunk> Thunks;

		for (UEObject Obj : ObjectArray())
		{
			if (!Obj.IsA(EClassCastFlags::Function))
				continue;

			UEFunction Func = Obj.Cast<UEFunction>();

			if (!Func.HasFlags(EFunctionFlags::Native))
				continue;

			const uintptr_t Exec = reinterpret_cast<uintptr_t>(Func.GetExecFunction());

			if (!InText(Exec))
				continue;

			FEntry Entry{ Func.GetAddress(), {} };
			Entry.Info.Function = Func.GetName();
			Entry.Info.Exec = Exec;

			UEObject Outer = Func.GetOuter();
			Entry.Info.Class = Outer ? Outer.GetCppName() : "None";

			FThunk Thunk{};

			if (!WalkThunkGuarded(Exec, Thunk))
				Thunk = {};

			Entries.push_back(std::move(Entry));
			Thunks.push_back(Thunk);
		}

		std::unordered_map<uintptr_t, int32_t> Uses;

		for (const FThunk& Thunk : Thunks)
		{
			for (uint32_t i = 0; i < Thunk.NumTargets; i++)
				Uses[Thunk.Targets[i]]++;
		}

		const int32_t HelperThreshold = std::max<int32_t>(16, static_cast<int32_t>(Thunks.size() / 200));

		int32_t Direct = 0, Virtual = 0, Inlined = 0;

		for (size_t i = 0; i < Entries.size(); i++)
		{
			FInfo& Info = Entries[i].Info;
			const FThunk& Thunk = Thunks[i];

			uintptr_t Only = 0, Last = 0;
			int32_t NumOnly = 0;

			for (uint32_t j = 0; j < Thunk.NumTargets; j++)
			{
				const uintptr_t Target = Thunk.Targets[j];
				const int32_t Count = Uses[Target];

				if (Count >= HelperThreshold)
					continue;

				Last = Target;

				if (Count == 1)
				{
					Only = Target;
					NumOnly++;
				}
			}

			if (Only || Last)
			{
				Info.Kind = EKind::Direct;
				Info.Impl = Only ? Only : Last;
				Direct++;
			}
			else if (Thunk.NumVtable)
			{
				Info.Kind = EKind::Virtual;
				Info.VtableOffset = Thunk.Vtable[Thunk.NumVtable - 1];
				Virtual++;
			}
			else
			{
				Info.Kind = EKind::Inlined;
				Inlined++;
			}

			ByFunction[Entries[i].Function] = i;
		}

		CollectVtables();

		std::cerr << std::format("Native functions: {} resolved ({} direct, {} virtual, {} inlined into exec), {} class vtables\n\n", Entries.size(), Direct, Virtual, Inlined, Vtables.size());
	}

	static uintptr_t ReadSlot(uintptr_t Vft, int32_t Offset)
	{
		__try
		{
			const uintptr_t Target = *reinterpret_cast<const uintptr_t*>(Vft + Offset);
			return InText(Target) ? Target : 0;
		}
		__except (EXCEPTION_EXECUTE_HANDLER)
		{
			return 0;
		}
	}

	static std::string StripPrefix(const std::string& Class)
	{
		if (Class.size() > 2 && (Class[0] == 'A' || Class[0] == 'U') && isupper(static_cast<unsigned char>(Class[1])))
			return Class.substr(1);

		return Class;
	}

	const FInfo* Find(const std::string& Class, const std::string& Function)
	{
		const std::string Plain = StripPrefix(Class);

		for (const FEntry& Entry : Entries)
		{
			if (Entry.Info.Function == Function && StripPrefix(Entry.Info.Class) == Plain)
				return &Entry.Info;
		}

		return nullptr;
	}

	uintptr_t ClassVtable(const std::string& Class)
	{
		UEClass Found = ObjectArray::FindClassFast(StripPrefix(Class));

		if (!Found)
			return 0;

		UEObject Default = Found.GetDefaultObject();

		if (!Default)
			return 0;

		const uintptr_t Vft = reinterpret_cast<uintptr_t>(Default.GetVft());

		return Vft >= ImageBase && Vft < ImageEnd ? Vft : 0;
	}

	uintptr_t ImplOn(const FInfo& Info, const std::string& Class)
	{
		if (Info.Kind == EKind::Direct)
			return Info.Impl;

		if (Info.Kind != EKind::Virtual || Info.VtableOffset < 0)
			return 0;

		const uintptr_t Vft = ClassVtable(Class.empty() ? Info.Class : Class);

		return Vft ? ReadSlot(Vft, Info.VtableOffset) : 0;
	}

	std::string Comment(const void* UFunction)
	{
		auto It = ByFunction.find(UFunction);

		if (It == ByFunction.end())
			return "";

		const FInfo& Info = Entries[It->second].Info;

		switch (Info.Kind)
		{
		case EKind::Direct: return std::format("// Native: exec 0x{:X}, impl 0x{:X}\n", Rva(Info.Exec), Rva(Info.Impl));
		case EKind::Virtual: return std::format("// Native: exec 0x{:X}, virtual (vtable 0x{:X}, index {})\n", Rva(Info.Exec), Info.VtableOffset, Info.VtableOffset / 8);
		case EKind::Inlined: return std::format("// Native: exec 0x{:X} (impl inlined)\n", Rva(Info.Exec));
		default: return std::format("// Native: exec 0x{:X}\n", Rva(Info.Exec));
		}
	}

	static const char* KindText(EKind Kind)
	{
		switch (Kind)
		{
		case EKind::Direct: return "direct";
		case EKind::Virtual: return "virtual";
		case EKind::Inlined: return "inlined";
		default: return "unknown";
		}
	}

	static std::string PyString(const std::string& Value)
	{
		std::string Out = "\"";

		for (const char C : Value)
		{
			if (C == '"' || C == '\\')
				Out += '\\';

			Out += C;
		}

		return Out + "\"";
	}

	void Write(const std::filesystem::path& DumperFolder)
	{
		std::vector<const FInfo*> Sorted;

		for (const FEntry& Entry : Entries)
			Sorted.push_back(&Entry.Info);

		std::sort(Sorted.begin(), Sorted.end(), [](const FInfo* A, const FInfo* B) { return A->Class != B->Class ? A->Class < B->Class : A->Function < B->Function; });

		std::ofstream Text(DumperFolder / "NativeFunctions.txt");
		nlohmann::json Json = nlohmann::json::array();

		Text << "RVAs are relative to the image base. direct = exec calls the native C++ function, virtual = exec calls it through the vtable, inlined = the C++ body was inlined into exec.\n\n";

		for (const FInfo* Info : Sorted)
		{
			std::string Where;

			if (Info->Kind == EKind::Direct)
				Where = std::format("impl 0x{:X}", Rva(Info->Impl));
			else if (Info->Kind == EKind::Virtual)
				Where = std::format("vtable 0x{:X} (index {})", Info->VtableOffset, Info->VtableOffset / 8);
			else
				Where = KindText(Info->Kind);

			Text << std::format("{}::{}  exec 0x{:X}  {}\n", Info->Class, Info->Function, Rva(Info->Exec), Where);

			Json.push_back({
				{ "class", Info->Class },
				{ "function", Info->Function },
				{ "exec", Rva(Info->Exec) },
				{ "kind", KindText(Info->Kind) },
				{ "impl", Rva(Info->Impl) },
				{ "vtableOffset", Info->VtableOffset },
			});
		}

		std::ofstream(DumperFolder / "NativeFunctions.json") << Json.dump(1, '\t');

		std::ofstream Ida(DumperFolder / "IDA_NameNatives.py");

		Ida << "# Run in IDA (File > Script file) on the same build. Names exec thunks, native implementations and class vtables.\n";
		Ida << "import idaapi\nimport idc\n\nbase = idaapi.get_imagebase()\nflags = idc.SN_NOWARN | idc.SN_NOCHECK | idc.SN_FORCE\n\n";
		Ida << "names = [\n";

		for (const FInfo* Info : Sorted)
		{
			Ida << std::format("\t(0x{:X}, {}),\n", Rva(Info->Exec), PyString(Info->Class + "::exec" + Info->Function));

			if (Info->Kind == EKind::Direct)
				Ida << std::format("\t(0x{:X}, {}),\n", Rva(Info->Impl), PyString(Info->Class + "::" + Info->Function));
		}

		for (const FVtable& Vtable : Vtables)
			Ida << std::format("\t(0x{:X}, {}),\n", Rva(Vtable.Address), PyString(Vtable.Class + "::vftable"));

		Ida << "]\n\ncomments = [\n";

		for (const FInfo* Info : Sorted)
		{
			if (Info->Kind == EKind::Virtual)
				Ida << std::format("\t(0x{:X}, {}),\n", Rva(Info->Exec), PyString(std::format("{}::{} is virtual: vtable +0x{:X} (index {})", Info->Class, Info->Function, Info->VtableOffset, Info->VtableOffset / 8)));
		}

		Ida << "]\n\nfor rva, name in names:\n\tidc.set_name(base + rva, name, flags)\n\n";
		Ida << "for rva, text in comments:\n\tidc.set_func_cmt(base + rva, text, 0)\n\n";
		Ida << "print('Cyanide: named %d addresses' % len(names))\n";

		std::cerr << std::format("Wrote NativeFunctions.txt, NativeFunctions.json and IDA_NameNatives.py ({} functions, {} vtables)\n", Sorted.size(), Vtables.size());
	}
}
