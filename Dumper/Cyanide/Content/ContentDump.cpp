#include <Windows.h>

#include <algorithm>
#include <format>
#include <fstream>
#include <iostream>
#include <map>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

#include "Cyanide/Content/ContentDump.h"
#include "Cyanide/Fortnite/FortCrypto.h"
#include "OffsetFinder/Offsets.h"
#include "Unreal/NameArray.h"
#include "Unreal/ObjectArray.h"
#include "Unreal/UnrealObjects.h"
#include "Json/json.hpp"

namespace ContentDump
{
	namespace fs = std::filesystem;

	struct FNamePoolHits
	{
		std::set<std::string> ItemPaths;
		std::set<std::string> PlaylistPaths;
		std::set<std::string> PlaylistNames;
		size_t NumNames = 0;
	};

	struct FItem
	{
		std::string Name;
		std::string Package;
		std::string Class;
		std::string DisplayName;
		std::string Rarity;
		std::string Category;
		bool bLoaded = false;
	};

	struct FPlaylist
	{
		std::string Asset;
		std::string Package;
		std::string PlaylistName;
		std::string DisplayName;
		std::string Description;
		int32 PlaylistId = -1;
		int32 MaxPlayers = -1;
		int32 MaxTeamSize = -1;
		int32 MaxTeamCount = -1;
		int32 MaxSocialPartySize = -1;
		bool bDefault = false;
		bool bLoaded = false;
	};

	struct FColumn
	{
		const char* Title;
		size_t Cap;
	};

	static const char* const SkipPrefixes[] = {
		"t_", "t-", "tx_", "m_", "mi_", "mf_", "mm_", "mat_", "sk_", "skm_", "skel_", "sm_", "s_", "sw_", "sfx_", "snd_",
		"a_", "as_", "am_", "abp_", "anim_", "bs_", "ns_", "ne_", "nf_", "p_", "fx_", "ps_", "pa_", "pm_", "phys_",
		"tex_", "mesh_", "curve_", "cv_", "icon_", "ui_", "w_", "wbp_", "mpc_", "rt_", "lut_", "cine_", "seq_",
		"ge_", "ga_", "gc_", "gcn_", "b_", "bp_", "cp_", "athena_playercameramode",
	};

	static const char* const SkipFolders[] = {
		"/ui/", "/textures/", "/icons/", "/characterparts/", "/meshes/", "/materials/", "/animation", "/audio/", "/sounds/",
		"/fx/", "/effects/", "/blueprints/",
	};

	static const char* const CategoryOrder[] = {
		"Gameplay/Weapons", "Gameplay/Melee", "Gameplay/Consumables", "Gameplay/Ammo", "Gameplay/Resources", "Gameplay/Traps",
		"Gameplay/Gadgets", "Gameplay/Building", "Gameplay/Vehicles", "Gameplay/Augments",
		"Cosmetics/Outfits", "Cosmetics/Backblings", "Cosmetics/Pickaxes", "Cosmetics/Gliders", "Cosmetics/Contrails",
		"Cosmetics/Emotes", "Cosmetics/Emoticons", "Cosmetics/Sprays", "Cosmetics/Toys", "Cosmetics/Wraps",
		"Cosmetics/LoadingScreens", "Cosmetics/Music", "Cosmetics/Kicks", "Cosmetics/Pets", "Cosmetics/Banners",
		"Cosmetics/CarCosmetics", "Cosmetics/Festival", "Cosmetics/Lego", "Cosmetics/VariantTokens", "Cosmetics/Other",
		"Account/Quests", "Account/Accolades", "Account/Tokens", "Account/Heroes",
		"SaveTheWorld", "Other",
	};

	static std::string ToUtf8(const wchar_t* Wide, size_t Len)
	{
		if (!Wide || Len == 0)
			return {};

		const int Size = WideCharToMultiByte(CP_UTF8, 0, Wide, static_cast<int>(Len), nullptr, 0, nullptr, nullptr);
		std::string Out(Size > 0 ? Size : 0, '\0');

		if (Size > 0)
			WideCharToMultiByte(CP_UTF8, 0, Wide, static_cast<int>(Len), Out.data(), Size, nullptr, nullptr);

		return Out;
	}

	static std::string ToUtf8(const std::wstring& Wide)
	{
		return ToUtf8(Wide.data(), Wide.size());
	}

	static std::string Lower(std::string S)
	{
		for (char& C : S)
			C = static_cast<char>(tolower(static_cast<unsigned char>(C)));
		return S;
	}

	static bool Has(const std::string& S, const char* Needle)
	{
		return S.find(Needle) != std::string::npos;
	}

	static bool StartsWithAny(const std::string& S, std::initializer_list<const char*> Prefixes)
	{
		for (const char* P : Prefixes)
		{
			if (S.starts_with(P))
				return true;
		}

		return false;
	}

	static bool HasAny(const std::string& S, std::initializer_list<const char*> Needles)
	{
		for (const char* N : Needles)
		{
			if (Has(S, N))
				return true;
		}

		return false;
	}

	static std::string Leaf(const std::string& Path)
	{
		const size_t Slash = Path.find_last_of('/');
		return Slash == std::string::npos ? Path : Path.substr(Slash + 1);
	}

	static std::string Folder(const std::string& Path)
	{
		const size_t Slash = Path.find_last_of('/');
		return Slash == std::string::npos ? std::string() : Path.substr(0, Slash);
	}

	static std::string Plugin(const std::string& Path)
	{
		const size_t End = Path.find('/', 1);
		return End == std::string::npos ? Path : Path.substr(1, End - 1);
	}

	static std::string PackageOf(const std::string& ObjectPath)
	{
		const size_t Start = ObjectPath.find('/');
		const std::string Path = Start == std::string::npos ? ObjectPath : ObjectPath.substr(Start);
		const size_t Dot = Path.find('.');
		return Dot == std::string::npos ? Path : Path.substr(0, Dot);
	}

	static bool IsSkippedAsset(const std::string& LowerPath, const std::string& LowerLeaf)
	{
		for (const char* Prefix : SkipPrefixes)
		{
			if (LowerLeaf.starts_with(Prefix))
				return true;
		}

		for (const char* Dir : SkipFolders)
		{
			if (Has(LowerPath, Dir))
				return true;
		}

		return false;
	}

	static void OnName(const std::wstring& Wide, void* Context)
	{
		FNamePoolHits& Hits = *static_cast<FNamePoolHits*>(Context);
		Hits.NumNames++;

		if (Wide.size() < 9)
			return;

		if (Wide[0] == L'/')
		{
			const std::string Path = ToUtf8(Wide);
			const std::string LowerPath = Lower(Path);
			const std::string LowerLeaf = Leaf(LowerPath);

			if (LowerLeaf.empty() || LowerLeaf.find('.') != std::string::npos)
				return;

			if (LowerLeaf.starts_with("playlist_"))
			{
				Hits.PlaylistPaths.insert(Path);
				return;
			}

			if (Has(LowerPath, "/items/") && !IsSkippedAsset(LowerPath, LowerLeaf))
				Hits.ItemPaths.insert(Path);

			return;
		}

		if ((Wide[0] == L'P' || Wide[0] == L'p') && Lower(ToUtf8(Wide.substr(0, 9))) == "playlist_")
			Hits.PlaylistNames.insert(ToUtf8(Wide));
	}

	static bool WalkFortNamePool(void(*Callback)(const std::wstring& Name, void* Context), void* Context)
	{
		const FortCrypto::FBuildProfile* Profile = FortCrypto::Active;
		if (!Profile || !Profile->NamePool || !Profile->NameEntryAppend)
			return false;

		uint8* Base = reinterpret_cast<uint8*>(GetModuleHandleW(nullptr));
		uint8** Blocks = reinterpret_cast<uint8**>(Base + Profile->NamePool + Profile->NamePoolBlocks);

		using FAppendEntry = void(*)(const void* Entry, FString& Out);
		const FAppendEntry AppendEntry = reinterpret_cast<FAppendEntry>(Base + Profile->NameEntryAppend);

		constexpr int64 Stride = 2;
		constexpr int64 BlockBytes = Stride << 16;
		constexpr int32 MaxBlocks = 8192;

		FFreableString Temp(1024);

		for (int32 Block = 0; Block < MaxBlocks; Block++)
		{
			uint8* Chunk = Blocks[Block];
			if (!Chunk)
				break;

			int64 Offset = 0;

			while (Offset + 10 <= BlockBytes)
			{
				uint8* Entry = Chunk + Offset;
				const uint16 Raw = *reinterpret_cast<uint16*>(Entry);

				if (Raw == 0 && *reinterpret_cast<uint64*>(Entry + 2) == 0)
					break;

				const uint16 Header = Raw ^ Profile->NameHeaderXor;
				const int32 Len = Header >> 6;
				const bool bWide = Header & 1;

				int64 Size = 10;

				if (Len > 0)
				{
					Size = 2 + static_cast<int64>(Len) * (bWide ? 2 : 1);

					if (Offset + Size > BlockBytes)
						break;

					Temp.ResetNum();
					AppendEntry(Entry, Temp);
					Callback(Temp.ToWString(), Context);
				}

				Offset += (Size + Stride - 1) / Stride * Stride;
			}
		}

		return true;
	}

	static bool ReadTextRaw(const uint8* TextAddress, wchar_t* Out, int32 Capacity)
	{
		__try
		{
			const uint8* Data = *reinterpret_cast<const uint8* const*>(TextAddress + Off::InSDK::Text::TextDatOffset);
			if (!Data)
				return false;

			const uint8* String = Data + Off::InSDK::Text::InTextDataStringOffset;
			const wchar_t* Chars = *reinterpret_cast<const wchar_t* const*>(String);
			const int32 Num = *reinterpret_cast<const int32*>(String + 8);

			if (!Chars || Num <= 1 || Num > Capacity)
				return false;

			memcpy(Out, Chars, (Num - 1) * sizeof(wchar_t));
			Out[Num - 1] = L'\0';

			return true;
		}
		__except (EXCEPTION_EXECUTE_HANDLER)
		{
			return false;
		}
	}

	static UEProperty FindDeep(UEStruct Struct, const std::string& Name)
	{
		for (; Struct; Struct = Struct.GetSuper())
		{
			if (UEProperty Prop = Struct.FindMember(Name))
				return Prop;
		}

		return nullptr;
	}

	static const uint8* FieldAddress(UEObject Obj, UEProperty Prop)
	{
		return static_cast<const uint8*>(Obj.GetAddress()) + Prop.GetOffset();
	}

	static std::string ReadText(UEObject Obj, UEProperty Prop)
	{
		if (!Prop || Off::InSDK::Text::TextSize == 0)
			return {};

		wchar_t Buffer[1024];
		if (!ReadTextRaw(FieldAddress(Obj, Prop), Buffer, 1024))
			return {};

		std::string Out = ToUtf8(Buffer, wcslen(Buffer));
		std::replace(Out.begin(), Out.end(), '\n', ' ');
		std::replace(Out.begin(), Out.end(), '\r', ' ');

		return Out;
	}

	static int32 ReadInt(UEObject Obj, UEProperty Prop)
	{
		if (!Prop || Prop.GetSize() != 4)
			return -1;

		return *reinterpret_cast<const int32*>(FieldAddress(Obj, Prop));
	}

	static bool ReadBool(UEObject Obj, UEProperty Prop)
	{
		if (!Prop || !Prop.IsA(EClassCastFlags::BoolProperty))
			return false;

		return (*FieldAddress(Obj, Prop) & Prop.Cast<UEBoolProperty>().GetFieldMask()) != 0;
	}

	static std::string ReadName(UEObject Obj, UEProperty Prop)
	{
		if (!Prop || !Prop.IsA(EClassCastFlags::NameProperty))
			return {};

		return FName(FieldAddress(Obj, Prop)).ToString();
	}

	static bool IsRealInstance(UEObject Obj)
	{
		return !Obj.HasAnyFlags(EObjectFlags::ClassDefaultObject) && !Obj.HasAnyFlags(EObjectFlags::ArchetypeObject);
	}

	static std::string ClassCategory(const std::string& Class, const std::string& LowerPath)
	{
		const std::string C = Lower(Class);

		if (Has(C, "athenacharacteritem")) return "Cosmetics/Outfits";
		if (Has(C, "athenabackpackitem")) return "Cosmetics/Backblings";
		if (Has(C, "athenapet")) return "Cosmetics/Pets";
		if (Has(C, "athenapickaxeitem")) return "Cosmetics/Pickaxes";
		if (Has(C, "athenaglideritem")) return "Cosmetics/Gliders";
		if (Has(C, "skydivecontrail")) return "Cosmetics/Contrails";
		if (Has(C, "dance")) return "Cosmetics/Emotes";
		if (Has(C, "emoji")) return "Cosmetics/Emoticons";
		if (Has(C, "spray")) return "Cosmetics/Sprays";
		if (Has(C, "athenatoy")) return "Cosmetics/Toys";
		if (Has(C, "itemwrap")) return "Cosmetics/Wraps";
		if (Has(C, "loadingscreen")) return "Cosmetics/LoadingScreens";
		if (Has(C, "musicpack")) return "Cosmetics/Music";
		if (Has(C, "shoes")) return "Cosmetics/Kicks";
		if (Has(C, "vehiclecosmeticsvarianttoken")) return "Cosmetics/VariantTokens";
		if (Has(C, "vehiclecosmetics")) return "Cosmetics/CarCosmetics";
		if (Has(C, "sparks")) return "Cosmetics/Festival";
		if (Has(C, "juno")) return "Cosmetics/Lego";
		if (Has(C, "varianttoken")) return "Cosmetics/VariantTokens";
		if (Has(C, "banner")) return "Cosmetics/Banners";
		if (HasAny(C, { "battlebus", "cosmeticlocker", "meshcosmetics", "lobbybackground", "radiocontent", "aura" })) return "Cosmetics/Other";

		if (Has(C, "weaponranged")) return Has(LowerPath, "/consumables/") ? "Gameplay/Consumables" : "Gameplay/Weapons";
		if (Has(C, "weaponmelee")) return "Gameplay/Melee";
		if (Has(C, "consumable")) return "Gameplay/Consumables";
		if (Has(C, "ammo")) return "Gameplay/Ammo";
		if (Has(C, "fortresourceitem")) return "Gameplay/Resources";
		if (Has(C, "trap")) return "Gameplay/Traps";
		if (HasAny(C, { "gadget", "playsetgrenade" })) return "Gameplay/Gadgets";
		if (HasAny(C, { "buildingitem", "edittool", "decoitem" })) return "Gameplay/Building";
		if (Has(C, "fortvehicleitem")) return "Gameplay/Vehicles";
		if (HasAny(C, { "alteration", "augment", "perks", "spytech", "hardcoremodifier" })) return "Gameplay/Augments";

		if (HasAny(C, { "quest", "challengebundle", "dailies", "punchcard" })) return "Account/Quests";
		if (Has(C, "accolade")) return "Account/Accolades";
		if (Has(C, "herotype")) return "Account/Heroes";
		if (HasAny(C, { "token", "currency", "giftbox", "seasonpass", "seasonitem", "victorycrown", "rewardgraph", "rewardevent", "persistentresource", "seasonaldecor", "neverpersist" })) return "Account/Tokens";
		if (HasAny(C, { "schematic", "ingredient" })) return "SaveTheWorld";

		return {};
	}

	static std::string PathCategory(const std::string& Path)
	{
		const std::string P = Lower(Path);
		const std::string L = Leaf(P);

		if (StartsWithAny(P, { "/savetheworld/", "/stw_" }))
			return "SaveTheWorld";

		if (L.starts_with("wid_") || L.starts_with("weapon_"))
		{
			if (Has(P, "/consumables/"))
				return "Gameplay/Consumables";
			if (HasAny(L, { "harvest", "pickaxe" }) || Has(P, "/melee/"))
				return "Gameplay/Melee";
			return "Gameplay/Weapons";
		}

		if (StartsWithAny(L, { "jido_", "jbpid_", "jbsid_" })) return "Cosmetics/Lego";
		if (StartsWithAny(L, { "agid_", "gid_" })) return "Gameplay/Gadgets";
		if (StartsWithAny(L, { "tid_", "sid_" })) return "Gameplay/Traps";
		if (Has(L, "ammo")) return "Gameplay/Ammo";
		if (HasAny(L, { "wooditemdata", "stoneitemdata", "metalitemdata" })) return "Gameplay/Resources";
		if (StartsWithAny(L, { "cid_", "character_" })) return "Cosmetics/Outfits";
		if (StartsWithAny(L, { "bid_", "backpack_" })) return "Cosmetics/Backblings";
		if (StartsWithAny(L, { "petcarrier_", "pet_" })) return "Cosmetics/Pets";
		if (L.starts_with("pickaxe_")) return "Cosmetics/Pickaxes";
		if (L.starts_with("glider_")) return "Cosmetics/Gliders";
		if (StartsWithAny(L, { "trails_", "contrail_" })) return "Cosmetics/Contrails";
		if (L.starts_with("eid_")) return "Cosmetics/Emotes";
		if (L.starts_with("emoji_")) return "Cosmetics/Emoticons";
		if (StartsWithAny(L, { "spid_", "spray_" })) return "Cosmetics/Sprays";
		if (L.starts_with("toy_")) return "Cosmetics/Toys";
		if (L.starts_with("wrap_")) return "Cosmetics/Wraps";
		if (StartsWithAny(L, { "lsid_", "loadingscreen_" })) return "Cosmetics/LoadingScreens";
		if (L.starts_with("musicpack_")) return "Cosmetics/Music";
		if (L.starts_with("shoes_")) return "Cosmetics/Kicks";
		if (L.starts_with("vtid_")) return "Cosmetics/VariantTokens";
		if (Has(L, "sparks")) return "Cosmetics/Festival";
		if (HasAny(L, { "quest", "challengebundle" })) return "Account/Quests";
		if (Has(L, "accolade")) return "Account/Accolades";
		if (L.starts_with("hid_")) return "Account/Heroes";
		if (HasAny(L, { "token", "cardpack_" })) return "Account/Tokens";

		if (Has(P, "/consumables/")) return "Gameplay/Consumables";
		if (Has(P, "/weapons/")) return "Gameplay/Weapons";
		if (Has(P, "/traps/")) return "Gameplay/Traps";
		if (Has(P, "/ammo/")) return "Gameplay/Ammo";
		if (Has(P, "/gadgets/")) return "Gameplay/Gadgets";
		if (Has(P, "/vehicle")) return "Gameplay/Vehicles";
		if (Has(P, "/banner")) return "Cosmetics/Banners";
		if (Has(P, "/cosmetics/")) return "Cosmetics/Other";
		if (Has(P, "/quests/")) return "Account/Quests";
		if (Has(P, "/accolades/")) return "Account/Accolades";

		return "Other";
	}

	static std::vector<std::string> DropFolders(const std::set<std::string>& Paths)
	{
		std::vector<std::string> Out;
		Out.reserve(Paths.size());

		for (auto It = Paths.begin(); It != Paths.end(); ++It)
		{
			auto Next = std::next(It);

			if (Next != Paths.end() && Next->size() > It->size() && Next->starts_with(*It) && (*Next)[It->size()] == '/')
				continue;

			Out.push_back(*It);
		}

		return Out;
	}

	static std::unordered_map<int64, std::string> RarityNames(UEProperty RarityProp)
	{
		std::unordered_map<int64, std::string> Out;

		if (!RarityProp)
			return Out;

		UEEnum Enum = nullptr;
		if (RarityProp.IsA(EClassCastFlags::ByteProperty))
			Enum = RarityProp.Cast<UEByteProperty>().GetEnum();
		else if (RarityProp.IsA(EClassCastFlags::EnumProperty))
			Enum = RarityProp.Cast<UEEnumProperty>().GetEnum();

		if (!Enum)
			return Out;

		for (const auto& [Name, Value] : Enum.GetNameValuePairs())
		{
			std::string Str = Name.ToString();
			if (const size_t Colon = Str.rfind("::"); Colon != std::string::npos)
				Str = Str.substr(Colon + 2);

			Out[Value] = Str;
		}

		return Out;
	}

	static std::vector<FItem> CollectItems(const std::vector<std::string>& Paths, size_t& OutNumLoaded)
	{
		std::map<std::string, FItem> ByPackage;

		for (const std::string& Path : Paths)
		{
			FItem& Item = ByPackage[Path];
			Item.Name = Leaf(Path);
			Item.Package = Path;
		}

		UEClass Root = ObjectArray::FindClassFast("ItemDefinitionBase");
		if (!Root)
			Root = ObjectArray::FindClassFast("FortItemDefinition");

		UEClass FortItem = ObjectArray::FindClassFast("FortItemDefinition");
		UEProperty NameProp = Root ? FindDeep(Root, "ItemName") : UEProperty(nullptr);
		UEProperty RarityProp = FortItem ? FindDeep(FortItem, "Rarity") : UEProperty(nullptr);
		const std::unordered_map<int64, std::string> Rarities = RarityNames(RarityProp);

		OutNumLoaded = 0;

		if (!Root)
			std::cerr << "[WARN] No ItemDefinitionBase / FortItemDefinition class, only the path list is written.\n";

		for (UEObject Obj : ObjectArray())
		{
			if (!Root || !Obj || !IsRealInstance(Obj) || !Obj.IsA(Root))
				continue;

			const std::string Package = PackageOf(Obj.GetPathName());

			FItem& Item = ByPackage[Package];
			Item.Name = Obj.GetName();
			Item.Package = Package;
			Item.Class = Obj.GetClass().GetName();
			Item.DisplayName = ReadText(Obj, NameProp);
			Item.bLoaded = true;

			if (RarityProp && FortItem && Obj.IsA(FortItem))
			{
				const uint8 Value = *FieldAddress(Obj, RarityProp);
				const auto It = Rarities.find(Value);
				Item.Rarity = It != Rarities.end() ? It->second : std::to_string(Value);
			}

			OutNumLoaded++;
		}

		std::vector<FItem> Out;
		Out.reserve(ByPackage.size());

		for (auto& [Package, Item] : ByPackage)
		{
			const std::string ByClass = Item.bLoaded ? ClassCategory(Item.Class, Lower(Package)) : std::string();
			Item.Category = !ByClass.empty() ? ByClass : PathCategory(Package);
			Out.push_back(std::move(Item));
		}

		return Out;
	}

	static std::vector<FPlaylist> CollectPlaylists(const std::vector<std::string>& Paths, size_t& OutNumLoaded)
	{
		std::map<std::string, FPlaylist> ByPackage;

		for (const std::string& Path : Paths)
		{
			FPlaylist& P = ByPackage[Path];
			P.Asset = Leaf(Path);
			P.Package = Path;
		}

		OutNumLoaded = 0;

		UEClass Root = ObjectArray::FindClassFast("FortPlaylist");
		if (!Root)
		{
			std::cerr << "[WARN] No FortPlaylist class, only the playlist paths are written.\n";
		}
		else
		{
			const UEProperty PlaylistName = FindDeep(Root, "PlaylistName");
			const UEProperty PlaylistId = FindDeep(Root, "PlaylistId");
			const UEProperty MaxPlayers = FindDeep(Root, "MaxPlayers");
			const UEProperty MaxTeamSize = FindDeep(Root, "MaxTeamSize");
			const UEProperty MaxTeamCount = FindDeep(Root, "MaxTeamCount");
			const UEProperty MaxSocialPartySize = FindDeep(Root, "MaxSocialPartySize");
			const UEProperty IsDefault = FindDeep(Root, "bIsDefaultPlaylist");
			const UEProperty DisplayName = FindDeep(Root, "UIDisplayName");
			const UEProperty Description = FindDeep(Root, "UIDescription");

			for (UEObject Obj : ObjectArray())
			{
				if (!Obj || !IsRealInstance(Obj) || !Obj.IsA(Root))
					continue;

				const std::string Package = PackageOf(Obj.GetPathName());

				FPlaylist& P = ByPackage[Package];
				P.Asset = Obj.GetName();
				P.Package = Package;
				P.PlaylistName = ReadName(Obj, PlaylistName);
				P.DisplayName = ReadText(Obj, DisplayName);
				P.Description = ReadText(Obj, Description);
				P.PlaylistId = ReadInt(Obj, PlaylistId);
				P.MaxPlayers = ReadInt(Obj, MaxPlayers);
				P.MaxTeamSize = ReadInt(Obj, MaxTeamSize);
				P.MaxTeamCount = ReadInt(Obj, MaxTeamCount);
				P.MaxSocialPartySize = ReadInt(Obj, MaxSocialPartySize);
				P.bDefault = ReadBool(Obj, IsDefault);
				P.bLoaded = true;

				OutNumLoaded++;
			}
		}

		std::vector<FPlaylist> Out;
		Out.reserve(ByPackage.size());

		for (auto& [Package, P] : ByPackage)
			Out.push_back(std::move(P));

		return Out;
	}

	static void WriteTable(std::ofstream& Out, const std::vector<FColumn>& Columns, const std::vector<std::vector<std::string>>& Rows)
	{
		std::vector<size_t> Widths(Columns.size());

		for (size_t i = 0; i < Columns.size(); i++)
		{
			Widths[i] = strlen(Columns[i].Title);

			for (const auto& Row : Rows)
				Widths[i] = (std::max)(Widths[i], Columns[i].Cap ? (std::min)(Row[i].size(), Columns[i].Cap) : Row[i].size());
		}

		auto WriteRow = [&](const std::vector<std::string>& Cells)
		{
			std::string Line;

			for (size_t i = 0; i < Cells.size(); i++)
			{
				const bool bLast = i + 1 == Cells.size();
				Line += Cells[i];

				if (!bLast)
					Line += std::string(Cells[i].size() < Widths[i] ? Widths[i] - Cells[i].size() + 2 : 2, ' ');
			}

			while (!Line.empty() && Line.back() == ' ')
				Line.pop_back();

			Out << Line << "\n";
		};

		std::vector<std::string> Header, Rule;
		for (size_t i = 0; i < Columns.size(); i++)
		{
			Header.push_back(Columns[i].Title);
			Rule.push_back(std::string(Widths[i], '-'));
		}

		WriteRow(Header);
		WriteRow(Rule);

		for (const auto& Row : Rows)
			WriteRow(Row);
	}

	static std::string CategoryTitle(const std::string& Category)
	{
		const size_t Slash = Category.find('/');
		return Slash == std::string::npos ? Category : Category.substr(Slash + 1) + " (" + Category.substr(0, Slash) + ")";
	}

	static void WriteItemFiles(const fs::path& Folder, const std::vector<FItem>& Items, const std::string& Version, std::map<std::string, std::pair<size_t, size_t>>& OutCounts)
	{
		std::map<std::string, std::vector<const FItem*>> ByCategory;
		for (const FItem& Item : Items)
			ByCategory[Item.Category].push_back(&Item);

		for (auto& [Category, List] : ByCategory)
		{
			const bool bSortByPath = Category == "Other" || Category == "SaveTheWorld" || Category == "Cosmetics/Other";

			std::sort(List.begin(), List.end(), [bSortByPath](const FItem* A, const FItem* B) {
				return bSortByPath ? A->Package < B->Package : Lower(A->Name) < Lower(B->Name);
			});

			size_t NumLoaded = 0;
			for (const FItem* Item : List)
				NumLoaded += Item->bLoaded;

			OutCounts[Category] = { List.size(), NumLoaded };

			const fs::path FilePath = Folder / (Category + ".txt");
			std::error_code Ec;
			fs::create_directories(FilePath.parent_path(), Ec);

			std::ofstream Out(FilePath);
			Out << CategoryTitle(Category) << "  |  " << List.size() << " items, " << NumLoaded << " loaded in memory  |  " << Version << "\n";
			Out << "Display name, rarity and class are only known for items that were loaded when the dump ran.\n\n";

			std::vector<std::vector<std::string>> Rows;
			Rows.reserve(List.size());

			for (const FItem* Item : List)
				Rows.push_back({ Item->Name, Item->DisplayName, Item->Rarity, Item->Class, Item->Package });

			WriteTable(Out, { { "Name", 64 }, { "Display name", 36 }, { "Rarity", 12 }, { "Class", 40 }, { "Path", 0 } }, Rows);
		}

		nlohmann::json Json = nlohmann::json::array();
		for (const FItem& Item : Items)
		{
			nlohmann::json Entry = { { "name", Item.Name }, { "category", Item.Category }, { "path", Item.Package }, { "loaded", Item.bLoaded } };

			if (Item.bLoaded)
			{
				Entry["class"] = Item.Class;
				Entry["displayName"] = Item.DisplayName;
				if (!Item.Rarity.empty())
					Entry["rarity"] = Item.Rarity;
			}

			Json.push_back(std::move(Entry));
		}

		std::ofstream(Folder / "Items.json") << Json.dump(1, '\t');
	}

	static std::string Num(int32 Value)
	{
		return Value < 0 ? std::string() : std::to_string(Value);
	}

	static void WritePlaylistFiles(const fs::path& Folder, std::vector<FPlaylist>& Playlists, const std::set<std::string>& Names, const std::string& Version, size_t NumLoaded)
	{
		std::error_code Ec;
		fs::create_directories(Folder, Ec);

		std::sort(Playlists.begin(), Playlists.end(), [](const FPlaylist& A, const FPlaylist& B) {
			const std::string PA = Plugin(A.Package), PB = Plugin(B.Package);
			return PA != PB ? Lower(PA) < Lower(PB) : Lower(A.Asset) < Lower(B.Asset);
		});

		{
			std::ofstream Out(Folder / "Playlists.txt");
			Out << "Playlists  |  " << Playlists.size() << " playlists, " << NumLoaded << " loaded in memory  |  " << Version << "\n";
			Out << "Grouped by plugin. Stats and display names are only known for playlists that were loaded when the dump ran.\n";

			std::string CurrentPlugin;
			std::vector<std::vector<std::string>> Rows;

			auto Flush = [&]()
			{
				if (Rows.empty())
					return;

				Out << "\n== " << CurrentPlugin << " (" << Rows.size() << ") ==\n";
				WriteTable(Out, { { "Playlist", 56 }, { "Display name", 32 }, { "Id", 10 }, { "Players", 7 }, { "Team size", 9 }, { "Teams", 5 }, { "Party", 5 }, { "Default", 7 }, { "Path", 0 } }, Rows);
				Rows.clear();
			};

			for (const FPlaylist& P : Playlists)
			{
				const std::string ThisPlugin = Plugin(P.Package);
				if (ThisPlugin != CurrentPlugin)
				{
					Flush();
					CurrentPlugin = ThisPlugin;
				}

				Rows.push_back({
					P.PlaylistName.empty() || P.PlaylistName == "None" ? P.Asset : P.PlaylistName,
					P.DisplayName, Num(P.PlaylistId), Num(P.MaxPlayers), Num(P.MaxTeamSize), Num(P.MaxTeamCount), Num(P.MaxSocialPartySize),
					P.bDefault ? "yes" : "", P.Package,
				});
			}

			Flush();

			std::set<std::string> Known;
			for (const FPlaylist& P : Playlists)
			{
				Known.insert(Lower(P.Asset));
				Known.insert(Lower(P.PlaylistName));
			}

			std::vector<std::string> Orphans;
			for (const std::string& N : Names)
			{
				if (!Known.contains(Lower(N)))
					Orphans.push_back(N);
			}

			if (!Orphans.empty())
			{
				Out << "\n== Names without an asset (" << Orphans.size() << ") ==\n";
				Out << "Playlist_ names the game knows about that no playlist asset or loaded PlaylistName matched.\n\n";
				for (const std::string& N : Orphans)
					Out << N << "\n";
			}
		}

		{
			std::ofstream Out(Folder / "Descriptions.txt");
			Out << "Playlist descriptions (loaded playlists only)  |  " << Version << "\n\n";

			for (const FPlaylist& P : Playlists)
			{
				if (!P.bLoaded || (P.DisplayName.empty() && P.Description.empty()))
					continue;

				Out << (P.PlaylistName.empty() ? P.Asset : P.PlaylistName);
				if (!P.DisplayName.empty())
					Out << "  -  " << P.DisplayName;
				Out << "\n";

				if (!P.Description.empty())
					Out << "    " << P.Description << "\n";

				Out << "\n";
			}
		}

		nlohmann::json Json = nlohmann::json::array();
		for (const FPlaylist& P : Playlists)
		{
			nlohmann::json Entry = { { "asset", P.Asset }, { "path", P.Package }, { "loaded", P.bLoaded } };

			if (P.bLoaded)
			{
				Entry["playlistName"] = P.PlaylistName;
				Entry["displayName"] = P.DisplayName;
				Entry["description"] = P.Description;
				Entry["playlistId"] = P.PlaylistId;
				Entry["maxPlayers"] = P.MaxPlayers;
				Entry["maxTeamSize"] = P.MaxTeamSize;
				Entry["maxTeamCount"] = P.MaxTeamCount;
				Entry["maxSocialPartySize"] = P.MaxSocialPartySize;
				Entry["isDefault"] = P.bDefault;
			}

			Json.push_back(std::move(Entry));
		}

		std::ofstream(Folder / "Playlists.json") << Json.dump(1, '\t');
	}

	static void WriteSummary(const fs::path& Folder, const std::string& Version, size_t NumNames, const std::map<std::string, std::pair<size_t, size_t>>& Counts, size_t NumItems, size_t NumItemsLoaded, size_t NumPlaylists, size_t NumPlaylistsLoaded)
	{
		std::ofstream Out(Folder / "Summary.txt");

		Out << "Game content  |  " << Version << "\n";
		Out << "Read from " << NumNames << " names in the name table plus the objects loaded in memory.\n";
		Out << "Dump in a match instead of the lobby to get more of them loaded (display names, rarity, playlist stats).\n\n";

		std::vector<std::vector<std::string>> Rows;

		for (const char* Category : CategoryOrder)
		{
			const auto It = Counts.find(Category);
			if (It == Counts.end())
				continue;

			Rows.push_back({ CategoryTitle(Category), std::to_string(It->second.first), std::to_string(It->second.second), std::string("Items/") + Category + ".txt" });
		}

		Rows.push_back({ "", "", "", "" });
		Rows.push_back({ "All items", std::to_string(NumItems), std::to_string(NumItemsLoaded), "Items/Items.json" });
		Rows.push_back({ "Playlists", std::to_string(NumPlaylists), std::to_string(NumPlaylistsLoaded), "Playlists/Playlists.txt" });

		WriteTable(Out, { { "Category", 40 }, { "Total", 8 }, { "Loaded", 8 }, { "File", 0 } }, Rows);
	}

	void Run(const fs::path& DumperFolder)
	{
		const std::string Version = Settings::Generator::GameVersion;

		FNamePoolHits Hits;
		if (!WalkFortNamePool(OnName, &Hits))
			NameArray::ForEachName(OnName, &Hits);

		std::cerr << std::dec << "Walked " << Hits.NumNames << " names in the name table.\n";

		if (Hits.NumNames == 0)
			std::cerr << "[WARN] The name table walk found nothing, only loaded items and playlists are written.\n";

		size_t NumItemsLoaded = 0;
		size_t NumPlaylistsLoaded = 0;

		std::vector<FItem> Items = CollectItems(DropFolders(Hits.ItemPaths), NumItemsLoaded);
		std::vector<FPlaylist> Playlists = CollectPlaylists(DropFolders(Hits.PlaylistPaths), NumPlaylistsLoaded);

		const fs::path Content = DumperFolder / "Content";
		std::error_code Ec;
		fs::create_directories(Content, Ec);

		std::map<std::string, std::pair<size_t, size_t>> Counts;
		WriteItemFiles(Content / "Items", Items, Version, Counts);
		WritePlaylistFiles(Content / "Playlists", Playlists, Hits.PlaylistNames, Version, NumPlaylistsLoaded);
		WriteSummary(Content, Version, Hits.NumNames, Counts, Items.size(), NumItemsLoaded, Playlists.size(), NumPlaylistsLoaded);

		std::cerr << "Items: " << Items.size() << " (" << NumItemsLoaded << " loaded) in " << Counts.size() << " categories\n";
		std::cerr << "Playlists: " << Playlists.size() << " (" << NumPlaylistsLoaded << " loaded)\n";
		std::cerr << "Saved to " << Content.generic_string() << "\n";
		std::cerr << std::hex;
	}
}
