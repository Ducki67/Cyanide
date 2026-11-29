#include <algorithm>
#include <format>
#include <fstream>
#include <iostream>
#include <cstring>

#include <Windows.h>

#include "Cyanide/Offsets/GameOffsets.h"
#include "Cyanide/Native/NativeFunctions.h"
#include "Unreal/ObjectArray.h"
#include "OffsetFinder/Offsets.h"

uint64_t ImageBase = reinterpret_cast<uint64_t>(GetModuleHandleW(nullptr));

namespace GameOffsets
{
	struct FParsedVersion
	{
		double Engine = 0.0;
		double Fortnite = 0.0;
		uint64_t CL = 0;
	};

	static FParsedVersion ParseVersion(const std::string& GameVersion)
	{
		FParsedVersion Out;

		const size_t Dash = GameVersion.find('-');
		const size_t Plus = GameVersion.find('+');

		if (Dash == std::string::npos || Plus == std::string::npos || Plus <= Dash)
			return Out;

		std::string Engine = GameVersion.substr(0, Dash);

		if (Engine == "4.26.1")
			Engine = "4.27.0";

		if (Engine.find('.') != Engine.rfind('.'))
			Engine.erase(Engine.rfind('.'));

		try
		{
			Out.Engine = std::stod(Engine);
			Out.CL = std::stoull(GameVersion.substr(Dash + 1, Plus - Dash - 1));
			Out.Fortnite = std::stod(GameVersion.substr(GameVersion.rfind('-') + 1));
		}
		catch (...)
		{
		}

		return Out;
	}

	struct FClassInfo
	{
		const char* Class;
		std::vector<const char*> Members;
	};

	static const FClassInfo KeyClasses[] =
	{
		{ "Engine", { "GameViewport" } },
		{ "GameEngine", { "GameInstance" } },
		{ "World", { "PersistentLevel", "NetDriver", "OwningGameInstance", "GameState", "AuthorityGameMode", "Levels", "StreamingLevels" } },
		{ "GameInstance", { "LocalPlayers" } },
		{ "NetDriver", { "NetDriverName", "World", "ClientConnections", "ReplicationDriver" } },
		{ "IpNetDriver", {} },
		{ "NetConnection", { "Driver", "PlayerController", "OwningActor", "ViewTarget" } },
		{ "Actor", { "RemoteRole", "Role", "NetDormancy", "NetUpdateFrequency", "Owner" } },
		{ "Controller", { "Pawn", "PlayerState" } },
		{ "PlayerController", { "AcknowledgedPawn", "NetConnection" } },
		{ "GameModeBase", { "GameSession", "GameState" } },
		{ "GameSession", {} },
		{ "FortGameSessionDedicatedAthena", {} },
		{ "FortReplicationGraph", {} },
		{ "FortGameModeAthena", { "AlivePlayers" } },
		{ "FortGameStateAthena", { "GamePhase", "CurrentPlaylistInfo", "SafeZoneIndicator", "Aircrafts" } },
		{ "FortPlayerControllerAthena", { "WorldInventory", "MyFortPawn" } },
		{ "FortPlayerPawnAthena", {} },
		{ "FortAbilitySystemComponentAthena", { "ActivatableAbilities" } },
		{ "FortInventory", { "Inventory" } },
	};

	static void** DefaultVtable(const char* ClassName)
	{
		UEClass Class = ObjectArray::FindClassFast(ClassName);
		if (!Class)
			return nullptr;

		UEObject Default = Class.GetDefaultObject();
		return Default ? *reinterpret_cast<void***>(Default.GetAddress()) : nullptr;
	}

	static int32_t FindInVtable(void** Vtable, uint64_t Address, int32_t MaxEntries)
	{
		__try
		{
			for (int32_t i = 0; i < MaxEntries; i++)
			{
				if (reinterpret_cast<uint64_t>(Vtable[i]) == Address)
					return i;
			}
		}
		__except (EXCEPTION_EXECUTE_HANDLER)
		{
		}

		return -1;
	}

	static int32_t MemberOffset(UEClass Class, const std::string& Name)
	{
		for (UEStruct Struct = Class; Struct; Struct = Struct.GetSuper())
		{
			if (UEProperty Prop = Struct.FindMember(Name))
				return Prop.GetOffset();
		}

		return -1;
	}

	static std::string Hex(uint64_t Value)
	{
		return std::format("0x{:X}", Value);
	}

	static std::string Struct(const char* Name, std::initializer_list<std::pair<const char*, int32_t>> Fields)
	{
		std::string Out = std::format("\t\tnamespace {}\n\t\t{{\n", Name);

		for (const auto& [Field, Value] : Fields)
			Out += std::format("\t\t\tconstexpr int32_t {} = 0x{:X};\n", Field, Value);

		return Out + "\t\t}\n";
	}

	struct FNativeTarget
	{
		const char* Owner;
		const char* Function;
	};

	static const FNativeTarget NativeTargets[] =
	{
		{ "FortGameModeAthena", "ReadyToStartMatch" },
		{ "FortGameModeAthena", "SpawnDefaultPawnFor" },
		{ "FortGameModeAthena", "SpawnDefaultPawnAtTransform" },
		{ "FortGameModeAthena", "HandleStartingNewPlayer" },
		{ "FortGameModeAthena", "ChoosePlayerStart" },
		{ "FortGameModeAthena", "PlayerCanRestart" },
		{ "FortGameModeAthena", "OnAircraftEnteredDropZone" },
		{ "FortGameModeAthena", "OnAircraftExitedDropZone" },

		{ "FortPlayerControllerAthena", "ServerAcknowledgePossession" },
		{ "FortPlayerControllerAthena", "ServerAttemptAircraftJump" },
		{ "FortPlayerControllerAthena", "ServerExecuteInventoryItem" },
		{ "FortPlayerControllerAthena", "ServerCreateBuildingActor" },
		{ "FortPlayerControllerAthena", "ServerBeginEditingBuildingActor" },
		{ "FortPlayerControllerAthena", "ServerEditBuildingActor" },
		{ "FortPlayerControllerAthena", "ServerEndEditingBuildingActor" },
		{ "FortPlayerControllerAthena", "ServerRepairBuildingActor" },
		{ "FortPlayerControllerAthena", "ServerAttemptInventoryDrop" },
		{ "FortPlayerControllerAthena", "ServerPlayEmoteItem" },
		{ "FortPlayerControllerAthena", "ServerReturnToMainMenu" },
		{ "FortPlayerControllerAthena", "ServerCheat" },
		{ "FortPlayerControllerAthena", "ServerLoadingScreenDropped" },
		{ "FortPlayerControllerAthena", "ServerReadyToStartMatch" },
		{ "FortPlayerControllerAthena", "ServerClientIsReadyToRespawn" },
		{ "FortPlayerControllerAthena", "ServerGiveCreativeItem" },
		{ "FortPlayerControllerAthena", "ServerTeleportToPlaygroundLobbyIsland" },
		{ "FortPlayerControllerAthena", "ServerSetMultiProductCosmeticLoadout" },
		{ "FortControllerComponent_Aircraft", "ServerAttemptAircraftJump" },

		{ "FortPlayerPawnAthena", "ServerHandlePickup" },
		{ "FortPlayerPawnAthena", "ServerHandlePickupInfo" },
		{ "FortPlayerPawnAthena", "ServerHandlePickupWithSwap" },
		{ "FortPlayerPawnAthena", "ServerReviveFromDBNO" },
		{ "FortPlayerPawnAthena", "ServerOnExitVehicle" },
		{ "FortPlayerPawnAthena", "ServerSendZiplineState" },
		{ "FortPlayerPawnAthena", "ServerPlayEmoteItem" },
		{ "FortInventoryServiceComponent", "ServerHandlePickup" },
		{ "FortPlayerStateAthena", "ServerSetInAircraft" },

		{ "FortAbilitySystemComponentAthena", "ServerTryActivateAbility" },
		{ "FortAbilitySystemComponentAthena", "ServerTryActivateAbilityWithEventData" },
		{ "FortAbilitySystemComponentAthena", "ServerEndAbility" },
		{ "FortAbilitySystemComponentAthena", "ServerCancelAbility" },
		{ "FortAbilitySystemComponentAthena", "ServerAbilityRPCBatch" },
		{ "FortAbilitySystemComponentAthena", "ClientActivateAbilitySucceed" },
		{ "FortAbilitySystemComponentAthena", "K2_GiveAbility" },
		{ "FortAbilitySystemComponentAthena", "K2_GiveAbilityAndActivateOnce" },
		{ "FortAbilitySystemComponentAthena", "BP_ApplyGameplayEffectToSelf" },

		{ "FortKismetLibrary", "K2_GiveItemToPlayer" },
		{ "FortKismetLibrary", "K2_RemoveItemFromPlayer" },
		{ "FortKismetLibrary", "K2_SpawnPickupInWorld" },
		{ "FortKismetLibrary", "K2_SpawnPickupInWorldWithLootTier" },
		{ "FortKismetLibrary", "SpawnItemVariantPickupInWorld" },
		{ "FortKismetLibrary", "PickLootDrops" },
		{ "FortKismetLibrary", "GiveItemToInventoryOwner" },
		{ "FortKismetLibrary", "K2_GetResourceItemDefinition" },
		{ "FortKismetLibrary", "OpenActor" },

		{ "BuildingContainer", "SpawnLoot" },
		{ "BuildingContainer", "BounceContainer" },
		{ "FortAthenaSupplyDrop", "SpawnPickup" },
		{ "FortAthenaSupplyDrop", "SpawnGameModePickup" },
		{ "FortSafeZoneIndicator", "OnSafeZoneStateChange" },
		{ "FortGameStateAthena", "OnRep_GamePhase" },
		{ "FortGameStateAthena", "OnRep_CurrentPlaylistInfo" },
		{ "FortPlayerStateAthena", "OnRep_SquadId" },

		{ "GameplayStatics", "BeginDeferredActorSpawnFromClass" },
		{ "GameplayStatics", "FinishSpawningActor" },
		{ "GameplayStatics", "SpawnObject" },
		{ "KismetSystemLibrary", "ExecuteConsoleCommand" },
	};

	struct FNativeResult
	{
		std::string Owner;
		std::string Function;
		uint64_t Exec = 0;
		uint64_t Impl = 0;
		int32_t VtableIndex = -1;
	};

	static const NativeFunctions::FInfo* FindOnHierarchy(const char* Owner, const char* Function)
	{
		for (UEClass Class = ObjectArray::FindClassFast(Owner); Class; Class = Class.GetSuper().Cast<UEClass>())
		{
			if (const NativeFunctions::FInfo* Info = NativeFunctions::Find(Class.GetCppName(), Function))
				return Info;
		}

		return nullptr;
	}

	static std::vector<FNativeResult> FindNatives(uint64_t Base)
	{
		std::vector<FNativeResult> Out;

		for (const FNativeTarget& Target : NativeTargets)
		{
			const NativeFunctions::FInfo* Info = FindOnHierarchy(Target.Owner, Target.Function);

			if (!Info)
				continue;

			FNativeResult R;
			R.Owner = Target.Owner;
			R.Function = Target.Function;
			R.Exec = Info->Exec > Base ? Info->Exec - Base : 0;

			const uintptr_t Impl = NativeFunctions::ImplOn(*Info, Target.Owner);
			R.Impl = Impl > Base ? Impl - Base : 0;

			if (Info->Kind == NativeFunctions::EKind::Virtual)
				R.VtableIndex = Info->VtableOffset / 8;

			Out.push_back(std::move(R));
		}

		std::stable_sort(Out.begin(), Out.end(), [](const FNativeResult& A, const FNativeResult& B) { return A.Owner < B.Owner; });

		return Out;
	}

	void Dump(const std::filesystem::path& Folder, const std::string& GameVersion)
	{
		const FParsedVersion Version = ParseVersion(GameVersion);

		std::cerr << std::format("\n[Cyanide] Game offsets for Fortnite {:.2f} (CL {}, UE {:.1f})\n", Version.Fortnite, Version.CL, Version.Engine);

		if (Version.CL == 0)
		{
			std::cerr << "[Cyanide] Could not parse the game version, skipping game offsets.\n";
			return;
		}

		const std::vector<FResult> Results = Find(Version.Engine, Version.Fortnite, Version.CL);
		const uint64_t Base = reinterpret_cast<uint64_t>(GetModuleHandleW(nullptr));

		const std::filesystem::path SDKFolder = Folder / "CppSDK";
		std::filesystem::create_directories(SDKFolder);

		std::ofstream Header(SDKFolder / "Offsets.h");
		std::ofstream Json(Folder / "GameOffsets.json");
		std::ofstream Text(Folder / "GameOffsets.txt");

		auto IsGlobal = [](const char* Name)
		{
			return !strcmp(Name, "GIsClient") || !strcmp(Name, "GIsServer") || !strcmp(Name, "GObjectsChunked") || !strcmp(Name, "GObjectsUnchunked");
		};

		Header << "#pragma once\n\n";
		Header << std::format("// Generated by Cyanide for {}\n", GameVersion);
		Header << "// Globals, Functions and Vtables are RVAs: add the module base at runtime. 0 = not found, verify by hand.\n\n";
		Header << "#include <cstdint>\n\nnamespace OffsetsH\n{\n";

		Header << "\tnamespace Globals\n\t{\n";
		Header << std::format("\t\tconstexpr uint64_t GObjects = {};\n", Hex(Off::InSDK::ObjArray::GObjects));
		Header << std::format("\t\tconstexpr uint64_t GWorld = {};\n", Hex(Off::InSDK::World::GWorld));
		for (const FResult& Result : Results)
			if (IsGlobal(Result.Name))
				Header << std::format("\t\tconstexpr uint64_t {} = {};{}\n", Result.Name, Hex(Result.Rva), Result.Rva ? "" : " // not found");
		Header << "\t}\n\n";

		Header << "\tnamespace Functions\n\t{\n";
		for (const FResult& Result : Results)
			if (!IsGlobal(Result.Name))
				Header << std::format("\t\tconstexpr uint64_t {} = {};{}\n", Result.Name, Hex(Result.Rva), Result.Rva ? "" : " // not found");
		Header << "\t}\n\n";

		Header << "\tnamespace Vtables\n\t{\n";
		for (const FClassInfo& Info : KeyClasses)
		{
			void** Vtable = DefaultVtable(Info.Class);
			const uint64_t Rva = Vtable && reinterpret_cast<uint64_t>(Vtable) > Base ? reinterpret_cast<uint64_t>(Vtable) - Base : 0;
			Header << std::format("\t\tconstexpr uint64_t {} = {};{}\n", Info.Class, Hex(Rva), Rva ? "" : " // not found");
		}
		Header << "\t}\n\n";

		Header << "\tnamespace Vfts\n\t{\n";
		Header << Struct("Object", { { "ProcessEvent", Off::InSDK::ProcessEvent::PEIndex } });
		for (const FClassInfo& Info : KeyClasses)
		{
			void** Vtable = DefaultVtable(Info.Class);
			if (!Vtable)
				continue;

			std::string Body;
			for (const FResult& Result : Results)
			{
				if (!Result.Rva || IsGlobal(Result.Name))
					continue;

				const int32_t Index = FindInVtable(Vtable, Base + Result.Rva, 0x800);
				if (Index >= 0)
					Body += std::format("\t\t\tconstexpr int32_t {} = 0x{:X};\n", Result.Name, Index);
			}

			if (!Body.empty())
				Header << std::format("\t\tnamespace {}\n\t\t{{\n{}\t\t}}\n", Info.Class, Body);
		}
		Header << "\t}\n\n";

		const std::vector<FNativeResult> Natives = FindNatives(Base);

		Header << "\tnamespace Natives\n\t{\n";
		for (size_t i = 0; i < Natives.size();)
		{
			const std::string Owner = Natives[i].Owner;
			Header << std::format("\t\tnamespace {}\n\t\t{{\n", Owner);

			for (; i < Natives.size() && Natives[i].Owner == Owner; i++)
			{
				const FNativeResult& N = Natives[i];
				Header << std::format("\t\t\tconstexpr uint64_t {} = {};{}\n", N.Function, Hex(N.Impl), N.Impl ? "" : " // impl not resolved");
				Header << std::format("\t\t\tconstexpr uint64_t {}_Exec = {};\n", N.Function, Hex(N.Exec));
				if (N.VtableIndex >= 0)
					Header << std::format("\t\t\tconstexpr int32_t {}_VtIndex = 0x{:X};\n", N.Function, N.VtableIndex);
			}

			Header << "\t\t}\n";
		}
		Header << "\t}\n\n";

		Header << "\tnamespace Members\n\t{\n";
		Header << Struct("UObject", { { "Vft", Off::UObject::Vft }, { "Flags", Off::UObject::Flags }, { "Index", Off::UObject::Index }, { "Class", Off::UObject::Class }, { "Name", Off::UObject::Name }, { "Outer", Off::UObject::Outer } });
		Header << Struct("UField", { { "Next", Off::UField::Next } });
		Header << Struct("UStruct", { { "SuperStruct", Off::UStruct::SuperStruct }, { "Children", Off::UStruct::Children }, { "ChildProperties", Off::UStruct::ChildProperties }, { "Size", Off::UStruct::Size }, { "MinAlignment", Off::UStruct::MinAlignment } });
		Header << Struct("UClass", { { "CastFlags", Off::UClass::CastFlags }, { "ClassDefaultObject", Off::UClass::ClassDefaultObject } });
		Header << Struct("UFunction", { { "FunctionFlags", Off::UFunction::FunctionFlags }, { "ExecFunction", Off::UFunction::ExecFunction } });
		Header << Struct("Property", { { "ArrayDim", Off::Property::ArrayDim }, { "ElementSize", Off::Property::ElementSize }, { "PropertyFlags", Off::Property::PropertyFlags }, { "Offset_Internal", Off::Property::Offset_Internal } });
		Header << Struct("FField", { { "Class", Off::FField::Class }, { "Owner", Off::FField::Owner }, { "Next", Off::FField::Next }, { "Name", Off::FField::Name }, { "Flags", Off::FField::Flags } });

		for (const FClassInfo& Info : KeyClasses)
		{
			if (Info.Members.empty())
				continue;

			UEClass Class = ObjectArray::FindClassFast(Info.Class);
			if (!Class)
				continue;

			std::string Body;
			for (const char* Member : Info.Members)
			{
				const int32_t Offset = MemberOffset(Class, Member);
				if (Offset >= 0)
					Body += std::format("\t\t\tconstexpr int32_t {} = 0x{:X};\n", Member, Offset);
			}

			if (!Body.empty())
				Header << std::format("\t\tnamespace {}\n\t\t{{\n{}\t\t}}\n", Info.Class, Body);
		}
		Header << "\t}\n}\n";

		Json << "{\n";
		Json << std::format("  \"GameVersion\": \"{}\",\n  \"FortniteVersion\": {:.2f},\n  \"CL\": {},\n  \"EngineVersion\": {:.1f},\n  \"Offsets\": {{\n", GameVersion, Version.Fortnite, Version.CL, Version.Engine);
		Text << std::format("Cyanide game offsets\n{}\n\n", GameVersion);

		int NumFound = 0;

		for (size_t i = 0; i < Results.size(); i++)
		{
			const FResult& Result = Results[i];

			if (Result.Rva)
				NumFound++;

			const char* Status = Result.Rva ? "OK" : (Result.bScanned ? "NOT FOUND" : "SCAN FAULTED");

			Json << std::format("    \"{}\": \"0x{:X}\"{}\n", Result.Name, Result.Rva, i + 1 < Results.size() ? "," : "");
			Text << std::format("[{}] {:<30} 0x{:X}  {}\n", Result.Group, Result.Name, Result.Rva, Status);

			std::cerr << std::format("  [{}] {:<30} 0x{:X}  {}\n", Result.Group, Result.Name, Result.Rva, Status);
		}

		Json << "  },\n  \"Natives\": {\n";
		Text << "\nNatives (impl / exec / vtable index)\n";

		for (size_t i = 0; i < Natives.size(); i++)
		{
			const FNativeResult& N = Natives[i];
			Json << std::format("    \"{}::{}\": {{ \"impl\": \"0x{:X}\", \"exec\": \"0x{:X}\", \"vtIndex\": {} }}{}\n", N.Owner, N.Function, N.Impl, N.Exec, N.VtableIndex, i + 1 < Natives.size() ? "," : "");
			Text << std::format("{:<60} impl 0x{:X}  exec 0x{:X}{}\n", N.Owner + "::" + N.Function, N.Impl, N.Exec, N.VtableIndex >= 0 ? std::format("  vt 0x{:X}", N.VtableIndex) : "");
		}

		Json << "  }\n}\n";
		std::cerr << std::format("[Cyanide] {} gameserver natives resolved\n", Natives.size());

		std::cerr << std::format("[Cyanide] {}/{} game offsets found\n", NumFound, Results.size());
		std::cerr << std::format("[Cyanide] Generated {}\n", (SDKFolder / "Offsets.h").string());
		std::cerr << std::format("[Cyanide] Generated {} and GameOffsets.txt\n\n", (Folder / "GameOffsets.json").string());
	}
}
