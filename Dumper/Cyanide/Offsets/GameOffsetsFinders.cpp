#include <Windows.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "Cyanide/Offsets/Memcury.h"
#include "Cyanide/Offsets/GameOffsets.h"
#include "Cyanide/Offsets/KnownBuilds.h"
#include "Unreal/ObjectArray.h"
#include "OffsetFinder/Offsets.h"
#include "Cyanide/Logging/Log.h"

#define CYANIDE_LOG(...) Log::Printf(__VA_ARGS__)

namespace GameOffsets
{
    using uint64 = uint64_t;
    using uint32 = uint32_t;

    struct FVersionInfo
    {
        double EngineVersion = 0.0;
        double FortniteVersion = 0.0;
    };

    inline FVersionInfo VersionInfo{};
    inline bool bUE51 = false;

    namespace Offsets
    {
        inline uint64_t FortniteCL = 0;
        inline uint64_t Realloc = 0;
        inline uint64_t AppendString = 0;
        inline uint64_t ToString = 0;
        inline uint64_t ProcessEvent = 0;
        inline uint64_t GObjectsChunked = 0;
        inline uint64_t GObjectsUnchunked = 0;
        inline uint64_t Step = 0;
        inline uint64_t StepExplicitProperty = 0;
        inline uint64_t GetInterfaceAddress = 0;
        inline uint64_t StaticFindObject = 0;
        inline uint64_t StaticLoadObject = 0;
        inline uint64_t FNameConstructor = 0;
        inline uint64_t SpawnActor = 0;
    }

    static void** DefaultVft(const char* ClassName)
    {
        UEClass Class = ObjectArray::FindClassFast(ClassName);
        if (!Class)
            return nullptr;

        UEObject Default = Class.GetDefaultObject();
        return Default ? *reinterpret_cast<void***>(Default.GetAddress()) : nullptr;
    }

    static uint64 OwningFunctionStart(uint64 Address);

    static void FindCore()
    {
        Offsets::Realloc = Memcury::Scanner::FindPattern("48 89 5C 24 08 48 89 74 24 10 57 48 83 EC ? 48 8B F1 41 8B D8 48 8B 0D ? ? ? ?", false).Get();
        if (!Offsets::Realloc && VersionInfo.FortniteVersion >= 32.00)
            Offsets::Realloc = Memcury::Scanner::FindPattern("48 89 5C 24 08 48 89 74 24 10 57 4A 83 C4 E0 48 8B F1 41 8B D8 48", false).Get();

        auto SRef = Memcury::Scanner::FindStringRef("ForwardShadingQuality_");
        constexpr std::array<const char*, 5> sigs = { "48 8D ? ? 48 8D ? ? E8", "48 8D ? ? ? 48 8D ? ? E8", "48 8D ? ? 49 8B ? E8", "48 8D ? ? ? 49 8B ? E8", "48 8D ? ? 48 8B ? E8" };

        for (auto& sig : sigs)
        {
            auto Scanner = SRef;
            Scanner.ScanFor(sig, true, 0, 1, VersionInfo.EngineVersion == 5.0 || VersionInfo.EngineVersion == 5.1 ? 0x100 : 0x50);

            if (Scanner.Get() != SRef.Get())
            {
                auto p2b = Memcury::ASM::pattern2bytes(sig);

                Offsets::AppendString = Scanner.RelativeOffset((uint32_t)p2b.size()).Get();
                break;
            }
        }

        if (!Offsets::AppendString || VersionInfo.EngineVersion > 5.3) // i dk what ver they inlined it on
        {
            Offsets::ToString = Memcury::Scanner::FindPattern("48 8B C4 48 89 58 ? 48 89 70 ? 48 89 78 ? 55 41 54 41 55 41 56 41 57 48 8D A8 ? ? ? ? 48 81 EC ? ? ? ? 48 8B 05 ? ? "
                                                              "? ? 48 33 C4 48 89 85 ? ? ? ? 45 33 ED 48 8B FA 4C 89 2A")
                                    .Get();

            if (!Offsets::ToString)
                Offsets::ToString =
                    Memcury::Scanner::FindPattern("48 89 5C 24 ? 48 89 6C 24 ? 48 89 74 24 ? 57 48 81 EC ? ? ? ? 48 8B 05 ? ? ? ? 48 33 C4 48 89 84 24 ? ? ? ? 33 ED 48 8B FA 48 89 2A 48 89 6A ? 8B 19", false).Get();

            if (!Offsets::ToString && VersionInfo.FortniteVersion >= 32.00)
                Offsets::ToString = Memcury::Scanner::FindPattern("48 89 5C 24 10 48 89 6C 24 20 56 57 41 56 4A 83 C4 E0 48 8B EA 48", false).Get();
        }

        Offsets::ProcessEvent = 0;

        if (VersionInfo.FortniteVersion < 14.00)
            Offsets::ProcessEvent = Memcury::Scanner::FindStringRef(L"AccessNoneNoContext").ScanFor({ 0x40, 0x55 }, true, 0, 1, 2000).Get();
        else if (floor(VersionInfo.FortniteVersion) == 27)
            Offsets::ProcessEvent = Memcury::Scanner::FindPattern("40 55 56 57 41 54 41 55 41 56 41 57 48 81 EC ? ? ? ? 48 8D 6C 24 ? 48 89 9D ? ? ? ? 48 8B 05 ? ? ? ? 48 33 C5 48 89 85 ? ? ? ? 45 33 E4 4C 89 45 ? 4D 8B F8").Get();
        else if (VersionInfo.EngineVersion == 5.2 || (std::floor(VersionInfo.FortniteVersion) == 24 && VersionInfo.FortniteVersion >= 24.30))
            Offsets::ProcessEvent = Memcury::Scanner::FindPattern("40 55 56 57 41 54 41 55 41 56 41 57 48 81 EC ? ? ? ? 48 8D 6C 24 ? 48 89 9D ? ? ? ? 48 8B 05 ? ? ? ? 48 33 C5 48 89 85 ? ? ? ? 45 33 F6").Get();
        else if (VersionInfo.FortniteVersion >= 23.00)
        {
            Offsets::ProcessEvent = Memcury::Scanner::FindPattern("48 85 C9 0F 85 ? ? ? ? F7 87 ? ? ? ? ? ? ? ? ? 8B ?", false).ScanFor({ 0x40, 0x55 }, false).Get();
            if (!Offsets::ProcessEvent)
                Offsets::ProcessEvent = Memcury::Scanner::FindPattern("41 FF 92 ? ? ? ? E9 ? ? ? ? 49 8B C8", false).ScanFor({ 0x40, 0x55 }, false).Get();
            if (!Offsets::ProcessEvent && VersionInfo.FortniteVersion >= 32.00)
                Offsets::ProcessEvent = Memcury::Scanner::FindPattern("42 55 56 57 43 54 41 55 41 56 41 57 48 81 C4 00", false).Get();
        }
        else
            Offsets::ProcessEvent = Memcury::Scanner::FindStringRef(L"UMeshNetworkComponent::ProcessEvent: Invalid mesh network node type: %s", true, 0, VersionInfo.FortniteVersion >= 19.00)
                       .ScanFor({ 0xE8 }, true, VersionInfo.FortniteVersion < 19.00 ? 1 : 3, VersionInfo.FortniteVersion == 15.50 ? 7 : 0, 2000)
                       .RelativeOffset(1)
                       .Get();

        if (VersionInfo.EngineVersion >= 4.21)
        {
            if (VersionInfo.FortniteVersion <= 6.01)
                ;

            Offsets::GObjectsChunked =
                Memcury::Scanner::FindPattern(VersionInfo.FortniteVersion <= 6.02 ? "48 8B 05 ? ? ? ? 48 8B 0C C8 48 8D 04 D1" : "48 8B 05 ? ? ? ? 48 8B 0C C8 48 8B 04 D1", VersionInfo.FortniteVersion < 32.00).RelativeOffset(3).Get();

            if (!Offsets::GObjectsChunked && VersionInfo.FortniteVersion >= 32.00)
            {
                auto EncryptedObjects = Memcury::Scanner::FindPattern("4E 8B 0D ? ? ? ? 46 8B C1 49 C1 C9 13 4B C1 E8 10 0F B7 C9 48 8D 14 49", false);
                if (EncryptedObjects.Get())
                    Offsets::GObjectsChunked = EncryptedObjects.RelativeOffset(3).Get() - 0x18;
            }
        }
        else
        {
            auto Addr = Memcury::Scanner::FindPattern("48 8B 05 ? ? ? ? 48 8D 14 C8 EB 03 49 8B D6 8B 42 08 C1 E8 1D A8 01 0F 85 ? ? ? ? F7 86 ? ? ? ? ? ? ? ?", false);
            if (!Addr.Get())
                Addr = Memcury::Scanner::FindPattern("48 8B 05 ? ? ? ? 48 8D 1C C8 81 4B ? ? ? ? ? 49 63 76 30", false);

            Offsets::GObjectsUnchunked = Addr.RelativeOffset(3).Get();
        }

        Offsets::Step = Memcury::Scanner::FindPattern("48 8B 41 20 4C 8B D2 48 8B D1 44 0F B6 08 48 FF").Get();
        if (!Offsets::Step)
            Offsets::Step = Memcury::Scanner::FindPattern("48 8B 41 ? 4C 8B DA 44 0F B6 08").Get();
        if (!Offsets::Step)
            Offsets::Step = Memcury::Scanner::FindPattern("48 8B 41 20 4C 8B DA 48 8B D1 44 0F B6 08 4C 8D 50 01").Get();

        if (VersionInfo.EngineVersion >= 5.4 || VersionInfo.EngineVersion == 5.2)
        {
            Offsets::StepExplicitProperty = Memcury::Scanner::FindPattern("41 8B 40 ? 4D 8B C8 48 0F BA E0", VersionInfo.FortniteVersion < 32.00).Get();
            if (!Offsets::StepExplicitProperty && VersionInfo.FortniteVersion >= 32.00)
                Offsets::StepExplicitProperty = Memcury::Scanner::FindPattern("49 8B 40 40 4D 8B C8 48 C1 C8 38 48 2D 85", false).Get();
        }
        else if (VersionInfo.EngineVersion == 5.3)
            Offsets::StepExplicitProperty = Memcury::Scanner::FindPattern("48 8B C4 48 89 58 ? 48 89 68 ? 48 89 70 ? 48 89 78 ? 41 54 41 56 41 57 48 83 EC ? 41 8B 40 ? 49 8B D8 48 8B F2").Get();
        else if (VersionInfo.FortniteVersion >= 20.20)
            Offsets::StepExplicitProperty = Memcury::Scanner::FindPattern("48 89 5C 24 ? 48 89 74 24 ? 57 48 83 EC ? 41 8B 40 ? 49 8B D8 48 8B F2").Get();
        else
            Offsets::StepExplicitProperty = Memcury::Scanner::FindPattern("41 8B 40 ? 4D 8B C8").Get();

        if (VersionInfo.EngineVersion <= 4.21)
            Offsets::GetInterfaceAddress = Memcury::Scanner::FindPattern("48 89 5C 24 ? 48 89 74 24 ? 57 48 83 EC 20 33 FF 48 8B DA 48 8B F1 48").Get();
        else
        {
            Offsets::GetInterfaceAddress = Memcury::Scanner::FindPattern("48 89 5C 24 ? 48 89 74 24 ? 57 48 83 EC 20 33 DB 48 8B FA 48 8B F1 48 85 D2 0F 84 ? ? ? ? 8B 82 ? ? ? ? C1 E8").Get();

            if (!Offsets::GetInterfaceAddress)
            {
                Offsets::GetInterfaceAddress = Memcury::Scanner::FindPattern("48 89 5C 24 ? 48 89 74 24 ? 57 48 83 EC ? 33 DB 48 8B FA 48 8B F1 48 85 D2 74 ? F7 82").Get();

                if (!Offsets::GetInterfaceAddress)
                {
                    Offsets::GetInterfaceAddress = Memcury::Scanner::FindPattern("48 89 5C 24 ? 48 89 74 24 ? 57 48 83 EC ? 33 DB 48 8B FA 48 8B F1 48 85 D2 0F 84 ? ? ? ? F7 82").Get();

                    if (!Offsets::GetInterfaceAddress)
                        Offsets::GetInterfaceAddress = Memcury::Scanner::FindPattern("48 8B C4 48 89 58 ? 48 89 68 ? 48 89 70 ? 48 89 78 ? 41 56 48 83 EC ? 33 DB 48 8B FA 48 8B E9").Get();

                    if (!Offsets::GetInterfaceAddress)
                        Offsets::GetInterfaceAddress = Memcury::Scanner::FindPattern("4C 8B DC 49 89 5B ? 49 89 73 ? 57 48 83 EC ? 33 DB 48 8B FA 48 8B F1").Get();

                    if (!Offsets::GetInterfaceAddress)
                        Offsets::GetInterfaceAddress = Memcury::Scanner::FindPattern("48 89 5C 24 ? 48 89 74 24 ? 57 48 81 EC ? ? ? ? 33 DB 48 8B FA", VersionInfo.FortniteVersion < 32.00).Get();

                    if (!Offsets::GetInterfaceAddress && VersionInfo.FortniteVersion >= 32.00)
                        Offsets::GetInterfaceAddress = Memcury::Scanner::FindPattern("48 89 5C 24 08 48 89 74 24 10 48 89 7C 24 18 41 56 4A 83 C4 E0 33 DB 48 85", false).Get();
                }
            }
        }

        if (VersionInfo.EngineVersion >= 5.3)
        {
            Offsets::StaticFindObject = Memcury::Scanner::FindPattern("48 89 74 24 ? 48 89 7C 24 ? 55 41 54 41 55 41 56 41 57 48 8B EC 48 83 EC ? 4C 8B E9 48 8D 4D").Get();

            if (!Offsets::StaticFindObject)
                Offsets::StaticFindObject = Memcury::Scanner::FindPattern("48 89 5C 24 ? 48 89 74 24 ? 55 41 54 41 55 41 56 41 57 48 8B EC 48 83 EC ? 4C 8B E9").Get();

            if (!Offsets::StaticFindObject)
                Offsets::StaticFindObject =
                    Memcury::Scanner::FindPattern("48 89 5C 24 ? 55 56 57 41 54 41 55 41 56 41 57 48 8D AC 24 ? ? ? ? 48 81 EC ? ? ? ? 48 8B 05 ? ? ? ? 48 33 C4 48 89 85 ? ? ? ? 48 83 FA FF", VersionInfo.FortniteVersion < 32.00).Get();

            if (!Offsets::StaticFindObject && VersionInfo.FortniteVersion >= 32.00)
                Offsets::StaticFindObject = Memcury::Scanner::FindPattern("48 89 5C 24 18 55 56 57 43 54 43 55 43 56 41 57 48 8D AC 24 70 FC", false).Get();
        }
        else if (VersionInfo.EngineVersion == 5.2)
            Offsets::StaticFindObject = Memcury::Scanner::FindPattern("48 89 5C 24 ? 48 89 74 24 ? 48 89 7C 24 ? 55 41 56 41 57 48 8B EC 48 83 EC ? 33 DB 4C 8B F9").Get();
        else if (VersionInfo.EngineVersion >= 5.1)
        {
            Offsets::StaticFindObject =
                Memcury::Scanner::FindPattern("40 55 53 56 57 41 54 41 55 41 56 41 57 48 8D AC 24 ? ? ? ? 48 81 EC ? ? ? ? 48 8B 05 ? ? ? ? 48 33 C4 48 89 85 ? ? ? ? 33 F6 4C 8B E1 48 83 CB", false).Get();

            if (!Offsets::StaticFindObject)
                Offsets::StaticFindObject = Memcury::Scanner::FindPattern("48 89 5C 24 ? 48 89 74 24 ? 55 57 41 56 48 8B EC 48 83 EC 60 33 DB 4C 8B F1 48 8D 4D E8 41 8A F1", false).Get();

            if (!Offsets::StaticFindObject)
                Offsets::StaticFindObject = Memcury::Scanner::FindPattern("48 89 5C 24 ? 48 89 74 24 ? 48 89 7C 24 ? 55 41 56 41 57 48 8B EC 48 83 EC 60 33 DB 4C 8B F9 48 8D 4D E8 45").Get();
        }
        else if (VersionInfo.EngineVersion == 5.0)
        {
            Offsets::StaticFindObject = Memcury::Scanner::FindPattern("40 55 53 56 57 41 54 41 55 41 56 41 57 48 8D AC 24 ? ? ? ? 48 81 EC ? ? ? ? 48 8B 05 ? ? ? ? 48 33 C4 48 89 "
                                                                      "85 ? ? ? ? 45 33 F6 4C 8B E1 45 0F B6 E9 49 8B F8 41 8B C6",
                                                                      false)
                                            .Get();

            if (!Offsets::StaticFindObject)
            {
                Offsets::StaticFindObject = Memcury::Scanner::FindPattern("48 89 5C 24 ? 48 89 74 24 ? 4C 89 64 24 ? 55 41 55 41 57 48 8B EC 48 83 EC 60 45 8A E1 4C 8B E9 48 83 FA").Get();

                if (!Offsets::StaticFindObject)
                {
                    Offsets::StaticFindObject = Memcury::Scanner::FindPattern("48 89 5C 24 ? 48 89 74 24 ? 4C 89 64 24 ? 55 41 55 41 57 48 8B EC 48 83 EC 50 4C 8B E9").Get();

                    if (!Offsets::StaticFindObject)
                        Offsets::StaticFindObject = Memcury::Scanner::FindPattern("48 89 5C 24 ? 48 89 7C 24 ? 4C 89 64 24 ? 55 41 56 41 57 48 8B EC 48 83 EC 60 33 FF 4C 8B E1 48 8D 4D E8 45 8A").Get();

                    if (!Offsets::StaticFindObject)
                        Offsets::StaticFindObject =
                            Memcury::Scanner::FindPattern("40 55 53 56 57 41 54 41 55 41 56 41 57 48 8D AC 24 ? ? ? ? 48 81 EC ? ? ? ? 48 8B 05 ? ? ? ? 48 33 C4 48 89 85 ? ? ? ? 33 F6 4C 8B E1 48 83 CB").Get();
                }
            }
        }
        else if (VersionInfo.EngineVersion >= 4.27)
        {
            if (floor(VersionInfo.FortniteVersion) == 18)
                Offsets::StaticFindObject =
                    Memcury::Scanner::FindPattern("48 89 5C 24 ? 48 89 74 24 ? 48 89 7C 24 ? 55 41 54 41 55 41 56 41 57 48 8B EC 48 83 EC 60 45 33 ED 45 8A F9 44 38 2D ? ? ? ? 49 8B F8 48 8B").Get();
            else if (VersionInfo.FortniteVersion == 16.50)
                Offsets::StaticFindObject =
                    Memcury::Scanner::FindPattern("48 89 5C 24 ? 48 89 74 24 ? 48 89 7C 24 ? 55 41 54 41 55 41 56 41 57 48 8B EC 48 83 EC 60 45 33 ED 45 8A F9 44 38 2D ? ? ? ? 49 8B F8 48 8B F2 4C 8B E1").Get();

            if (!Offsets::StaticFindObject)
                Offsets::StaticFindObject = Memcury::Scanner::FindPattern("40 55 53 57 41 54 41 55 41 57 48 8D AC 24 ? ? ? ? 48 81 EC ? ? ? ? 48 8B 05 ? ? ? ? 48 33 C4 48 89 85").Get();
        }
        else if (VersionInfo.EngineVersion == 4.16)
            Offsets::StaticFindObject = Memcury::Scanner::FindPattern("4C 8B DC 57 48 81 EC ? ? ? ? 80 3D ? ? ? ? ? 49 89 6B F0 49 89 73 E8").Get();
        else if (VersionInfo.EngineVersion == 4.19)
        {
            Offsets::StaticFindObject = Memcury::Scanner::FindPattern("48 89 5C 24 ? 48 89 74 24 ? 55 57 41 54 41 56 41 57 48 8B EC 48 83 EC 60 80 3D ? ? ? ? ? 45 0F B6 F1 49 8B F8").Get();

            if (!Offsets::StaticFindObject)
                Offsets::StaticFindObject = Memcury::Scanner::FindPattern("4C 8B DC 49 89 5B 08 49 89 6B 18 49 89 73 20 57 41 56 41 57 48 83 EC 60 80 3D").Get();
        }
        else
        {
            auto sRef = Memcury::Scanner::FindStringRef(L"Illegal call to StaticFindObject() while serializing object data!", false, 1).Get();

            for (int i = 0; sRef && i < 1000; i++)
            {
                auto Ptr = (uint8_t*)(sRef - i);

                if (*Ptr == 0x48 && *(Ptr + 1) == 0x89 && *(Ptr + 2) == 0x5C)
                {
                    Offsets::StaticFindObject = uint64_t(Ptr);
                    break;
                }
            }
        }

        if (VersionInfo.EngineVersion >= 5.4)
        {
            Offsets::StaticLoadObject =
                Memcury::Scanner::FindPattern("40 55 53 56 57 41 54 41 55 41 56 41 57 48 8D AC 24 ? ? ? ? 48 81 EC ? ? ? ? 48 8B 05 ? ? ? ? 48 33 C4 48 89 85 ? ? ? ? 8B 85 ? ? ? ? 33 FF 8B 35").Get();

            if (!Offsets::StaticLoadObject)
                Offsets::StaticLoadObject =
                    Memcury::Scanner::FindPattern("40 55 53 56 57 41 54 41 55 41 56 41 57 48 8D AC 24 ? ? ? ? B8 ? ? ? ? E8 ? ? ? ? 48 2B E0 48 8B 05 ? ? ? ? 48 33 C4 48 89 85 ? ? ? ? 8B 85").Get();

            if (!Offsets::StaticLoadObject)
                Offsets::StaticLoadObject =
                    Memcury::Scanner::FindPattern("40 55 53 56 57 41 54 41 55 41 56 41 57 48 8D AC 24 ? ? ? ? 48 81 EC ? ? ? ? 48 8B 05 ? ? ? ? 48 33 C4 48 89 85 ? ? ? ? 48 8B 85 ? ? ? ? 33 FF 48 8B B5").Get();

            if (!Offsets::StaticLoadObject)
                Offsets::StaticLoadObject = Memcury::Scanner::FindPattern("40 55 53 56 57 41 54 41 55 41 56 41 57 48 8D AC 24 ? ? ? ? 48 81 EC ? ? ? ? 48 8B 05 ? ? ? ? 48 33 C4 "
                                                                          "48 89 85 ? ? ? ? 48 8B 85 ? ? ? ? 45 33 FF 4C 8B B5 ? ? ? ? 49 8B D8")
                                                .Get();

            if (!Offsets::StaticLoadObject)
                Offsets::StaticLoadObject = Memcury::Scanner::FindPattern("40 55 53 56 57 41 54 41 55 41 56 41 57 48 8D AC 24 ? ? ? ? 48 81 EC ? ? ? ? 48 8B 05 ? ? ? ? 48 33 C4 "
                                                                          "48 89 85 ? ? ? ? 48 8B 85 ? ? ? ? 45 33 E4 4C 8B B5 ? ? ? ? 49 8B D8")
                                                .Get();

            if (!Offsets::StaticLoadObject)
                Offsets::StaticLoadObject = Memcury::Scanner::FindPattern("40 55 53 56 57 41 54 41 55 41 56 41 57 48 8D AC 24 ? ? ? ? 48 81 EC ? ? ? ? 48 8B 05 ? ? ? ? 48 33 C4 "
                                                                          "48 89 85 ? ? ? ? 48 8B 85 ? ? ? ? 45 33 FF 48 8B B5 ? ? ? ? 49 8B D8")
                                                .Get();

            if (!Offsets::StaticLoadObject)
                Offsets::StaticLoadObject = Memcury::Scanner::FindPattern("40 55 53 56 57 41 54 41 55 41 56 41 57 48 8D AC 24 ? ? ? ? 48 81 EC ? ? ? ? 48 8B 05 ? ? ? ? 48 33 C4 48 89 "
                                                                          "85 ? ? ? ? 48 8B 85 ? ? ? ? 33 FF 4C 8B B5 ? ? ? ? 49 8B D8")
                                                .Get();

            if (!Offsets::StaticLoadObject)
                Offsets::StaticLoadObject = Memcury::Scanner::FindPattern("40 55 53 56 57 41 54 41 55 41 56 41 57 48 8D AC 24 ? ? ? ? 48 81 EC ? ? ? ? 48 8B 05 ? ? ? ? 48 33 C4 "
                                                                          "48 89 85 ? ? ? ? 48 8B 85 ? ? ? ? 45 33 ED 44 8B BD ? ? ? ? 49 8B D8",
                                                                          VersionInfo.FortniteVersion < 32.00)
                                                .Get();

            if (!Offsets::StaticLoadObject && VersionInfo.FortniteVersion >= 32.00)
                Offsets::StaticLoadObject = Memcury::Scanner::FindPattern("42 55 53 56 57 43 54 41 55 41 56 43 57 48 8D AC 24 58 FB", false).Get();
        }
        else
        {
            auto sRef = Memcury::Scanner::FindStringRef(L"STAT_LoadObject", false).Get();

            if (!sRef)
            {
                auto sRef2 = Memcury::Scanner::FindStringRef(L"Calling StaticLoadObject during PostLoad may result in hitches during streaming.");

                if (!sRef2.Get())
                    sRef2 = Memcury::Scanner::FindStringRef(L"Calling StaticLoadObject(\"%s\", \"%s\", \"%s\") during PostLoad of %s is illegal and will crash in a cooked runtime", 0, false,
                                                            VersionInfo.FortniteVersion >= 19);

                Offsets::StaticLoadObject = sRef2.ScanFor({ 0x40, 0x55 }, false).Get();
            }
            else
            {
                for (int i = 0; sRef && i < 400; i++)
                {
                    if (*(uint8_t*)(sRef - i) == 0x4C && *(uint8_t*)(sRef - i + 1) == 0x89 && *(uint8_t*)(sRef - i + 2) == 0x4C)
                    {
                        Offsets::StaticLoadObject = sRef - i;
                        break;
                    }
                    else if (*(uint8_t*)(sRef - i) == 0x48 && *(uint8_t*)(sRef - i + 1) == 0x8B && *(uint8_t*)(sRef - i + 2) == 0xC4)
                    {
                        Offsets::StaticLoadObject = sRef - i;
                        break;
                    }
                }
            }
        }


        auto StringRef = Memcury::Scanner::FindStringRef(L"ClientIgnoreLookInput", true).Get();

        if (StringRef)
        {
            for (int i = 0; StringRef && i < 1000; i++)
            {
                auto Ptr = (uint8_t*)(StringRef + i);

                if (*Ptr == 0x48 && *(Ptr + 1) == 0x8D && (*(Ptr + 7) == 0xE9 || *(Ptr + 7) == 0xE8))
                {
                    Offsets::FNameConstructor = Memcury::Scanner(Ptr + 7).RelativeOffset(1).Get();
                    break;
                }
            }
        }

        if (VersionInfo.EngineVersion >= 4.27)
        {
            auto stat = Memcury::Scanner::FindStringRef(L"STAT_SpawnActorTime").Get();

            for (int i = 0; stat && i < 0x1000; i++)
            {
                if (*(uint8_t*)(stat - i) == 0x40 && *(uint8_t*)(stat - i + 1) == 0x55)
                {
                    Offsets::SpawnActor = stat - i;
                    break;
                }
                else if (*(uint8_t*)(stat - i) == 0x48 && *(uint8_t*)(stat - i + 1) == 0x8B && *(uint8_t*)(stat - i + 2) == 0xC4)
                {
                    Offsets::SpawnActor = stat - i;
                    break;
                }
            }
        }
        else
        {
            auto sRef = Memcury::Scanner::FindStringRef(L"SpawnActor failed because no class was specified");

            if (VersionInfo.FortniteVersion <= 3.3)
                Offsets::SpawnActor = sRef.ScanFor({ 0x40, 0x55 }, false, 0, 1, 3000).Get();
            else
                Offsets::SpawnActor = sRef.ScanFor({ 0x4C, 0x8B, 0xDC }, false, 0, 1, 3000).Get();
        }

        if (Offsets::FortniteCL == 38324112)
        {
            auto Base = Memcury::PE::GetModuleBase();
            Offsets::Realloc = Base + 0x535C3DC;
            Offsets::AppendString = Base + 0x15D6C4C;
            Offsets::ToString = Base + 0x15D6C4C;
            Offsets::ProcessEvent = Base + 0x1870C8C;
            Offsets::GObjectsChunked = Base + 0x136F9E40;
            Offsets::GObjectsUnchunked = 0;
            Offsets::Step = Base + 0x1A023B8;
            Offsets::StepExplicitProperty = Base + 0x18CB344;
            Offsets::GetInterfaceAddress = Base + 0x1788D50;
            Offsets::StaticFindObject = Base + 0x17FEE00;
            Offsets::StaticLoadObject = Base + 0x1AA1F70;
            Offsets::FNameConstructor = Base + 0x15D7238;
            Offsets::SpawnActor = Base + 0x1F8A940;
        }

        if (Offsets::FortniteCL == 38202817)
        {
            auto Base = Memcury::PE::GetModuleBase();
            Offsets::Realloc = Base + 0x521CFCC;
            Offsets::AppendString = Base + 0x175D6E0;
            Offsets::ToString = Base + 0x175D6E0;
            Offsets::ProcessEvent = Base + 0x1655C14;
            Offsets::GObjectsChunked = Base + 0x12EAF270;
            Offsets::GObjectsUnchunked = 0;
            Offsets::Step = Base + 0x160F4E4;
            Offsets::StepExplicitProperty = Base + 0x1B5C108;
            Offsets::GetInterfaceAddress = Base + 0x16574E4;
            Offsets::StaticFindObject = Base + 0x1A2CAB8;
            Offsets::StaticLoadObject = Base + 0x1CB5254;
            Offsets::FNameConstructor = Base + 0x175DD98;
            Offsets::SpawnActor = Base + 0x1B54FA8;
        }

        if (Offsets::FortniteCL == 39768313)
        {
            auto Base = Memcury::PE::GetModuleBase();
            Offsets::Realloc = Base + 0x60E8798;
            Offsets::AppendString = Base + 0x1E6DB78;
            Offsets::ToString = Base + 0x1E6DB78;
            Offsets::ProcessEvent = Base + 0x1EE6470;
            Offsets::GObjectsChunked = Base + 0x1631EC38;
            Offsets::GObjectsUnchunked = 0;
            Offsets::Step = Base + 0x23D6B68;
            Offsets::StepExplicitProperty = Base + 0x1DC20E0;
            Offsets::GetInterfaceAddress = Base + 0x1EE5A2C;
            Offsets::StaticFindObject = Base + 0x200C490;
            Offsets::StaticLoadObject = Base + 0x305B9FC;
            Offsets::FNameConstructor = Base + 0x1E6E40C;
            Offsets::SpawnActor = Base + 0x2AF7B50;
        }

        if (Offsets::FortniteCL == 41588354)
        {
            auto Base = Memcury::PE::GetModuleBase();
            Offsets::Realloc = Base + 0x65869E8;
            Offsets::AppendString = Base + 0x203FB94;
            Offsets::ToString = Base + 0x203FB94;
            Offsets::ProcessEvent = Base + 0x2080324;
            Offsets::GObjectsChunked = Base + 0x16D7D6D0;
            Offsets::GObjectsUnchunked = 0;
            Offsets::Step = Base + 0x21581B4;
            Offsets::StepExplicitProperty = Base + 0x27B89E4;
            Offsets::GetInterfaceAddress = Base + 0x2155AD4;
            Offsets::StaticFindObject = Base + 0x232218C;
            Offsets::StaticLoadObject = Base + 0x2F307C0;
            Offsets::FNameConstructor = Base + 0x203FF40;
            Offsets::SpawnActor = Base + 0x31A1CB0;
        }

        if (Offsets::FortniteCL == 41753727)
        {
            auto Base = Memcury::PE::GetModuleBase();
            Offsets::Realloc = Base + 0x6C2E6C4;
            Offsets::AppendString = Base + 0x2698AB4;
            Offsets::ToString = Base + 0x2698AB4;
            Offsets::ProcessEvent = Base + 0x2963210;
            Offsets::GObjectsChunked = Base + 0x178025B8;
            Offsets::GObjectsUnchunked = 0;
            Offsets::Step = Base + 0x28A91B4;
            Offsets::StepExplicitProperty = Base + 0x25DC720;
            Offsets::GetInterfaceAddress = Base + 0x28A8158;
            Offsets::StaticFindObject = Base + 0x282B660;
            Offsets::StaticLoadObject = Base + 0x2DA3B98;
            Offsets::FNameConstructor = Base + 0x26990B0;
            Offsets::SpawnActor = Base + 0x366F7C8;
        }

    }

static uint64 ObfuscatedOwner(uint64 Ref)
{
    return VersionInfo.FortniteVersion >= 32 && Ref ? OwningFunctionStart(Ref) : 0;
}

static uint64 ObfuscatedOwner(Memcury::Scanner Ref)
{
    return ObfuscatedOwner((uint64)Ref.Get());
}

static uint64 FindCallTo(uint64 Target)
{
    auto Text = Memcury::PE::Section::GetSection(".text");
    auto Start = (uint8_t*)Text.GetSectionStart().Get();
    auto Size = (uint64)Text.GetSectionSize();

    for (uint64 i = 0; i + 5 <= Size; i++)
    {
        if ((Start[i] == 0xE8 || Start[i] == 0xE9) && uint64(Start + i + 5) + *(int32_t*)(Start + i + 1) == Target)
            return uint64(Start + i);
    }

    return 0;
}

static int CountRDataRefs(uint64 Fn)
{
    auto RData = Memcury::PE::Section::GetSection(".rdata");
    auto Start = (uint64*)RData.GetSectionStart().Get();
    auto Count = (uint64)RData.GetSectionSize() / 8;

    int Refs = 0;
    for (uint64 i = 0; i < Count; i++)
        if (Start[i] == Fn)
            Refs++;

    return Refs;
}

static uint64 FindFinishWorldInitializationObfuscated()
{
    auto sRef = Memcury::Scanner::FindStringRef(L"Can't find a FortAthenaMapInfo placed in map.  Skipping warmup and aircraft phases.", false, 0, true, false);
    if (sRef.IsValid())
        return OwningFunctionStart(sRef.Get());

    auto MeshSRef = Memcury::Scanner::FindStringRef(L"bEnableMeshNetwork", false);
    if (!MeshSRef.IsValid())
        return 0;

    auto ShouldPIESetDefaultPlaylist = OwningFunctionStart(MeshSRef.Get());
    auto Call = ShouldPIESetDefaultPlaylist ? FindCallTo(ShouldPIESetDefaultPlaylist) : 0;
    auto Candidate = Call ? OwningFunctionStart(Call) : 0;
    if (!Candidate || CountRDataRefs(Candidate))
        return Candidate;

    auto Text = Memcury::PE::Section::GetSection(".text");
    auto Start = (uint8_t*)Text.GetSectionStart().Get();
    auto Size = (uint64)Text.GetSectionSize();

    uint64 Best = 0;
    int BestRefs = 0;
    for (uint64 i = 0; i + 5 <= Size; i++)
    {
        if ((Start[i] != 0xE8 && Start[i] != 0xE9) || uint64(Start + i + 5) + *(int32_t*)(Start + i + 1) != Candidate)
            continue;

        auto Owner = OwningFunctionStart(uint64(Start + i));
        auto Refs = Owner ? CountRDataRefs(Owner) : 0;
        if (Refs > BestRefs)
        {
            Best = Owner;
            BestRefs = Refs;
        }
    }

    return Best ? Best : Candidate;
}

static uint64 OwningFunctionStart(uint64 Address)
{
    DWORD64 ImageBase = 0;
    auto Entry = RtlLookupFunctionEntry(Address, &ImageBase, nullptr);
    for (int i = 0; Entry && i < 8; i++)
    {
        auto Info = (uint8_t*)(ImageBase + Entry->UnwindData);
        if (((Info[0] >> 3) & UNW_FLAG_CHAININFO) == 0)
            break;
        Entry = (PRUNTIME_FUNCTION)(Info + 4 + ((Info[2] + 1) & ~1) * 2);
    }
    return Entry ? ImageBase + Entry->BeginAddress : 0;
}

static std::vector<uint64> FindCallers(uint64 Target, size_t MaxResults = 32)
{
    std::vector<uint64> Out;

    auto Text = Memcury::PE::Section::GetSection(".text");
    const uint8_t* TBegin = reinterpret_cast<const uint8_t*>(Text.GetSectionStart().Get());
    const size_t TSize = Text.GetSectionSize();

    for (size_t i = 0; i + 5 <= TSize && Out.size() < MaxResults; i++)
    {
        if (TBegin[i] != 0xE8 && TBegin[i] != 0xE9)
            continue;

        const uint64 Dest = reinterpret_cast<uint64>(TBegin + i + 5) + *reinterpret_cast<const int32_t*>(TBegin + i + 1);
        if (Dest != Target)
            continue;

        const uint64 Func = OwningFunctionStart(reinterpret_cast<uint64>(TBegin + i));
        if (Func && Func != Target && std::find(Out.begin(), Out.end(), Func) == Out.end())
            Out.push_back(Func);
    }

    return Out;
}

static std::vector<uint64> FindLogStringFunctions(const wchar_t* Needle, size_t MaxResults = 8)
{
    std::vector<uint64> Out;

    auto Text = Memcury::PE::Section::GetSection(".text");
    auto RData = Memcury::PE::Section::GetSection(".rdata");

    const uint8_t* RBegin = reinterpret_cast<const uint8_t*>(RData.GetSectionStart().Get());
    const size_t RSize = RData.GetSectionSize();
    const uint8_t* TBegin = reinterpret_cast<const uint8_t*>(Text.GetSectionStart().Get());
    const size_t TSize = Text.GetSectionSize();

    const size_t NeedleBytes = wcslen(Needle) * sizeof(wchar_t);
    if (!NeedleBytes || RSize < NeedleBytes + 2 || TSize < 8)
        return Out;

    std::vector<uint64> Strings;
    for (size_t i = 0; i + NeedleBytes <= RSize; i += 2)
    {
        if (memcmp(RBegin + i, Needle, NeedleBytes) != 0)
            continue;

        size_t Start = i;
        while (Start >= 2 && (RBegin[Start - 2] || RBegin[Start - 1]))
            Start -= 2;

        Strings.push_back(reinterpret_cast<uint64>(RBegin + Start));
    }

    if (Strings.empty())
        return Out;

    std::vector<uint64> Records;
    for (size_t i = 0; i + 8 <= RSize; i += 8)
    {
        const uint64 Value = *reinterpret_cast<const uint64*>(RBegin + i);

        for (uint64 S : Strings)
        {
            if (Value != S)
                continue;

            for (uint64 Back = 0; Back <= 0x48; Back += 8)
                Records.push_back(reinterpret_cast<uint64>(RBegin + i) - Back);
        }
    }

    for (uint64 S : Strings)
        Records.push_back(S);

    std::sort(Records.begin(), Records.end());

    for (size_t i = 0; i + 7 <= TSize && Out.size() < MaxResults; i++)
    {
        if ((TBegin[i] != 0x48 && TBegin[i] != 0x4C) || TBegin[i + 1] != 0x8D || (TBegin[i + 2] & 0xC7) != 0x05)
            continue;

        const uint64 Target = reinterpret_cast<uint64>(TBegin + i + 7) + *reinterpret_cast<const int32_t*>(TBegin + i + 3);

        if (!std::binary_search(Records.begin(), Records.end(), Target))
            continue;

        const uint64 Func = OwningFunctionStart(reinterpret_cast<uint64>(TBegin + i));

        if (Func && std::find(Out.begin(), Out.end(), Func) == Out.end())
            Out.push_back(Func);
    }

    return Out;
}

static uint64 ValidateStringOwner(const char* Name, uint64 Found, uint64 StringRef)
{
    auto Owner = OwningFunctionStart(StringRef);
    if (!Found || !Owner || Owner == Found)
        return Found;
    CYANIDE_LOG("[Cyanide] %s rejected %p (string is in %p)\n", Name, (void*)Found, (void*)Owner);
    return 0;
}

uint64_t FindGIsClient()
{
    static uintptr_t GIsClient = 0;

    if (Offsets::FortniteCL == 38324112)
        return GIsClient = Memcury::PE::GetModuleBase() + 0x135956C9;
    static bool bInitialized = false;

    if (!bInitialized)
    {
        bInitialized = true;

        std::vector<std::vector<uint8_t>> GIsClientLoads = {
            { 0x88, 0x05 },
            { 0xC6, 0x05 },
            { 0x88, 0x1D },
            { 0x44, 0x88 },
            { 0x40, 0x88 }
        };

        auto sRef = Memcury::Scanner::FindStringRef(L"AllowCommandletRendering").Get();
        if (!sRef)
            sRef = Memcury::Scanner::FindStringRef(L"llowCommandletRendering").Get(); // bro why

        int Skip = 2;
        uint8_t correctByte = 0;
        for (int i = 0; sRef && i < 0x100; i++)
        {
            auto Ptr = (uint8_t*)(sRef - i);

            for (auto& Load : GIsClientLoads)
            {
                bool bMatches = true;
                for (int x = 0; x < Load.size(); x++)
                {
                    if (Load[x] != *(Ptr + x))
                    {
                        bMatches = false;
                        break;
                    }
                }
                if (!bMatches)
                    continue;
                if ((Load[0] == 0x44 || Load[0] == 0x40) && (*(Ptr + 2) == 0x74 || *(Ptr + 2) == 0x30))
                    continue;
                if (!correctByte)
                    correctByte = Load[0];
                else if (Load[0] != correctByte)
                    continue;
                if (Skip > 0)
                {
                    Skip--;
                    continue;
                }

                return GIsClient = Memcury::Scanner(Ptr).RelativeOffset((Load[0] == 0x44 || Load[0] == 0x40) ? 3 : 2, Load[0] == 0xc6).Get();
            }
        }
    }

    return GIsClient;
}

uint64_t FindGIsServer()
{
    static uintptr_t GIsServer = 0;

    if (Offsets::FortniteCL == 38324112)
        return GIsServer = Memcury::PE::GetModuleBase() + 0x13595659;
    static bool bInitialized = false;

    if (!bInitialized)
    {
        bInitialized = true;

        std::vector<std::vector<uint8_t>> GIsServerLoads = {
            { 0x88, 0x05 },
            { 0xC6, 0x05 },
            { 0x88, 0x1D },
            { 0x44, 0x88 },
            { 0x40, 0x88 }
        };

        auto sRef = Memcury::Scanner::FindStringRef(L"AllowCommandletRendering").Get();
        if (!sRef)
            sRef = Memcury::Scanner::FindStringRef(L"llowCommandletRendering").Get(); // bro why

        int Skip = 1;
        uint8_t correctByte = 0;
        for (int i = 0; sRef && i < 0x100; i++)
        {
            auto Ptr = (uint8_t*)(sRef - i);

            for (auto& Load : GIsServerLoads)
            {
                bool bMatches = true;
                for (int x = 0; x < Load.size(); x++)
                {
                    if (Load[x] != *(Ptr + x))
                    {
                        bMatches = false;
                        break;
                    }
                }
                if (!bMatches)
                    continue;
                if ((Load[0] == 0x44 || Load[0] == 0x40) && (*(Ptr + 2) == 0x74 || *(Ptr + 2) == 0x30))
                    continue;
                if (!correctByte)
                    correctByte = Load[0];
                else if (Load[0] != correctByte)
                    continue;
                if (Skip > 0)
                {
                    Skip--;
                    continue;
                }

                return GIsServer = Memcury::Scanner(Ptr).RelativeOffset((Load[0] == 0x44 || Load[0] == 0x40) ? 3 : 2, Load[0] == 0xc6).Get();
            }
        }
    }

    return GIsServer;
}

uint64_t FindGetNetMode()
{
    static uint64_t GetNetMode = 0;
    static bool bInitialized = false;

    if (!bInitialized)
    {
        bInitialized = true;

        if (floor(VersionInfo.FortniteVersion) == 18)
            GetNetMode = Memcury::Scanner::FindPattern("48 83 EC 28 48 83 79 ? ? 75 20 48 8B 91 ? ? ? ? 48 85 D2 74 1E 48 8B 02 48 8B CA FF 90").Get();
        else
        {
            auto sRef = Memcury::Scanner::FindStringRef(L"PREPHYSBONES").Get();

            for (int i = 0; sRef && i < 1000; i++)
            {
                auto Ptr = (uint8_t*)(sRef - i);

                if (*Ptr == 0x40 && *(Ptr + 1) == 0x55)
                {
                    GetNetMode = uint64_t(Ptr);
                    break;
                }
            }

            for (int i = 0; GetNetMode && i < 400; i++)
            {
                auto Ptr = (uint8_t*)(GetNetMode + i);

                if (*Ptr == 0xe8 && *(Ptr - 1) != 0x8b && *(Ptr - 1) != 0xe7 && *(Ptr - 1) != 0x24)
                {
                    GetNetMode = uint64_t(Ptr);
                    break;
                }
            }

            GetNetMode = Memcury::Scanner(GetNetMode).RelativeOffset(1).Get();

            auto Base = Memcury::PE::GetModuleBase();
            if (GetNetMode < Base || GetNetMode >= Base + Memcury::PE::GetNTHeaders()->OptionalHeader.SizeOfImage)
                GetNetMode = 0;
        }
    }

    return GetNetMode;
}

uint64_t FindGetWorldContext()
{
    static uint64_t GetWorldContext = 0;
    static bool bInitialized = false;

    if (!bInitialized)
    {
        bInitialized = true;

        GetWorldContext = Memcury::Scanner::FindPattern("48 8B 81 ? ? ? ? 48 63 89 ? ? ? ? 4C 8D 04 C8 49 3B C0 74 ? 48 8B 08 48 39 91 80 02 00 00 75 ? 48 8B C1 C3").Get();

        if (!GetWorldContext)
            GetWorldContext = Memcury::Scanner::FindPattern("48 8B 81 ? ? ? ? 48 63 89 ? ? ? ? 4C 8D 04 C8 49 3B C0 74 ? 48 8B 08 48 39 91 B8 02 00 00 75 ? 48 8B C1 C3").Get();

        if (!GetWorldContext)
            GetWorldContext = Memcury::Scanner::FindPattern("48 8B 81 ? ? ? ? 48 63 89 ? ? ? ? 4C 8D 04 C8 49 3B C0 74 ? 48 8B 08 48 39 91 70 02 00 00 75 ? 48 8B C1 C3").Get();

        if (!GetWorldContext)
            GetWorldContext = Memcury::Scanner::FindPattern("48 8B 81 ? ? ? ? 48 63 89 ? ? ? ? 4C 8D 04 C8 49 3B C0 74 ? 48 8B 08 48 39 91 ? ? ? ? 75 ? 48 8B C1 C3").Get();

        if (!GetWorldContext)
            GetWorldContext = Memcury::Scanner::FindPattern("48 8B 81 ? ? ? ? 48 63 89 ? ? ? ? 4C 8D 04 C8 49 3B C0 74 ? 48 8B 08 48 39 91 B8 02 00 00 74 ? 48 83 C0 08 EB ??").Get();

        if (!GetWorldContext)
            GetWorldContext = Memcury::Scanner::FindPattern("48 8B 81 ? ? ? ? 48 63 89 ? ? ? ? 4C 8D 04 C8 49 3B C0 74 ? 48 8B 08 48 39 91 ? ? ? ? 74 ? 48 83 C0 08 EB ??").Get();

        if (!GetWorldContext)
            GetWorldContext = Memcury::Scanner::FindPattern("40 53 48 83 EC ?? F6 41 08 10 48 8B D9 75 ?? 48 8B 41 20").Get();
    }
    return GetWorldContext;
}

uint64 FindCreateNamedNetDriverLocal()
{
    static uint64_t Addr = 0;
    static bool bInitialized = false;

    if (bInitialized)
        return Addr;
    bInitialized = true;

    if (Offsets::FortniteCL == 39768313)
        return Addr = Memcury::PE::GetModuleBase() + 0x37DA338;

    if (Offsets::FortniteCL == 41753727)
        return Addr = Memcury::PE::GetModuleBase() + 0x5276880;

    if (Offsets::FortniteCL == 38324112)
        return Addr = Memcury::PE::GetModuleBase() + 0x33AA438;

    if (Offsets::FortniteCL == 41588354)
        return Addr = Memcury::PE::GetModuleBase() + 0x4B6ECD8;

    // CH5/UE5.5 (31.41): direct prologue pattern for UEngine::CreateNamedNetDriver_Local
    // (Engine, Context, NetDriverName, NetDriverDefinition) -> bool, from the 31.41 dump (fmgnio).
    // This lands right on the function start, so it sidesteps the string-anchored cold-block walk
    // below. Gated to 5.4+ (this finder is only ever called from the 5.4+ listen path) so pre-5.4
    // builds are untouched.
    if (VersionInfo.EngineVersion >= 5.4)
    {
        Addr = Memcury::Scanner::FindPattern("48 8B C4 48 89 58 ? 48 89 68 ? 48 89 70 ? 44 89 40 ? 57 41 54 41 55 41 56 41 57 48 83 EC ? 48 63 81").Get();
        if (Addr)
        {
            CYANIDE_LOG("[Cyanide] CreateNamedNetDriver_Local (pattern) = 0x%llX (RVA 0x%llX)\n",
                   (unsigned long long)Addr, (unsigned long long)(Addr - ImageBase));
            return Addr;
        }
        CYANIDE_LOG("[Cyanide] CreateNamedNetDriver_Local pattern MISS -> trying string anchor\n");
    }

    // UE5.1+ string refs can go through an .rdata pointer indirection -> bIsInFunc follows it.
    // Try the likely wording variants (5.0->5.5 differs) both ways; log what actually matches.
    const wchar_t* candidates[] = {
        L"CreateNamedNetDriver failed to create driver %s from definition %s",
        L"CreateNamedNetDriver failed to create driver from definition %s",
        L"CreateNamedNetDriver failed to create driver",
    };

    uint64_t refAddr = 0;
    for (auto c : candidates)
    {
        auto r1 = Memcury::Scanner::FindStringRef(c, false, 0, true, false).Get();   // indirection
        auto r2 = r1 ? 0 : Memcury::Scanner::FindStringRef(c, false, 0, false, false).Get(); // direct
        CYANIDE_LOG("[Cyanide] CNND strref inFunc=0x%llX direct=0x%llX | %ls\n",
               (unsigned long long)r1, (unsigned long long)r2, c);
        if (r1 || r2) { refAddr = r1 ? r1 : r2; break; }
    }

    if (!refAddr)
    {
        const auto Owners = FindLogStringFunctions(L"CreateNamedNetDriver failed to create driver %s from definition %s");
        if (Owners.size() == 1)
        {
            CYANIDE_LOG("[Cyanide] CreateNamedNetDriver_Local (log record) = RVA 0x%llX\n", Owners[0] - Memcury::PE::GetModuleBase());
            return Addr = Owners[0];
        }

        CYANIDE_LOG("[Cyanide] CreateNamedNetDriver_Local: NO string ref found by any variant\n");
        return Addr = 0;
    }

    if (auto ObfOwner = ObfuscatedOwner(refAddr))
    {
        CYANIDE_LOG("[Cyanide] CreateNamedNetDriver_Local (owner) = 0x%llX (RVA 0x%llX)\n",
               (unsigned long long)ObfOwner, (unsigned long long)(ObfOwner - ImageBase));
        return Addr = ObfOwner;
    }

    // The log ref lives in an OUTLINED cold block far from the hot function (its RVA is ~40MB
    // away from the body). The cold block ends with a jmp back into the hot function -> follow
    // that E9 jmp, then back up to the hot function's int3-padded start.
    // The cold block ends by jmp-ing BACK into the hot function, which lives ~40MB lower in .text.
    // Small local E9s inside the cold block must be skipped -> take the first FAR-BACKWARD jmp.
    uint64_t jmpBack = 0;
    for (int i = 0; refAddr && i < 0x1400; i++)
    {
        auto Ptr = (uint8_t*)(refAddr + i);
        if (*Ptr == 0xE9)
        {
            int32_t rel = *(int32_t*)(Ptr + 1);
            uint64_t target = uint64_t(Ptr) + 5 + (int64_t)rel;
            if (target < refAddr && (refAddr - target) > 0x100000) // far backward = jmp-back to hot fn
            {
                jmpBack = target;
                break;
            }
        }
    }

    uint64_t scanBase = jmpBack ? jmpBack : refAddr;
    for (int i = 0; scanBase && i < 0x4000; i++)
    {
        auto Ptr = (uint8_t*)(scanBase - i);
        if (*Ptr == 0xCC && *(Ptr - 1) == 0xCC && *(Ptr - 2) == 0xCC) // int3 padding before the function
        {
            Addr = uint64_t(Ptr) + 1;
            break;
        }
    }

    if (Addr)
    {
        uint8_t b0 = *(uint8_t*)Addr, b1 = *(uint8_t*)(Addr + 1);
        bool looksLikePrologue =
            (b0 == 0x48 && (b1 == 0x89 || b1 == 0x83 || b1 == 0x81 || b1 == 0x8B)) ||   // rex.w mov/sub/lea ...
            (b0 == 0x40 && (b1 == 0x53 || b1 == 0x55 || b1 == 0x56 || b1 == 0x57)) ||   // push rbx/rbp/rsi/rdi
            (b0 == 0x4C && b1 == 0x8B) ||                                               // mov r11, rsp
            (b0 == 0x53 || b0 == 0x55 || b0 == 0x56 || b0 == 0x57);                     // push
        if (!looksLikePrologue)
            Addr = 0;
    }

    CYANIDE_LOG("[Cyanide] CreateNamedNetDriver_Local: ref=0x%llX jmpBack=0x%llX start=0x%llX\n",
           (unsigned long long)refAddr, (unsigned long long)jmpBack, (unsigned long long)Addr);
    return Addr;
}

uint64_t FindCreateNetDriver()
{
    static uint64_t CreateNetDriver = 0;
    static bool bInitialized = false;

    if (!bInitialized)
    {
        bInitialized = true;

        CreateNetDriver = Memcury::Scanner::FindPattern("49 8B D8 48 8B F9 E8 ?? ?? ?? ?? 48 8B D0 4C 8B C3 48 8B CF 48 8B 5C 24 ?? 48 83 C4 ?? 5F E9 ?? ?? ?? ??").Get();
        if (!CreateNetDriver)
        {
            CreateNetDriver = Memcury::Scanner::FindPattern("E8 ?? ?? ?? ?? 4C 8B 44 24 ?? 48 8B D0 48 8B CB E8 ?? ?? ?? ?? 48 83 C4 ?? 5B C3").Get();
            if (!CreateNetDriver)
                CreateNetDriver = Memcury::Scanner::FindPattern("33 D2 E8 ?? ?? ?? ?? 48 8B D0 4C 8B C3 48 8B CF E8 ?? ?? ?? ?? 48 8B 5C 24 ?? 48 83 C4 ?? 5F C3").Get();
        }

        if (CreateNetDriver)
        {
            for (int i = 0; CreateNetDriver && i < 0x200; i++)
            {
                auto Ptr = (uint8_t*)(CreateNetDriver - i);

                if (*Ptr == 0x48 && *(Ptr + 1) == 0x89 && *(Ptr + 2) == 0x5c)
                {
                    CreateNetDriver = uint64_t(Ptr);
                    break;
                }
                else if (*Ptr == 0x4C && *(Ptr + 1) == 0x89 && *(Ptr + 2) == 0x44)
                {
                    CreateNetDriver = uint64_t(Ptr);
                    break;
                }
            }
        }
    }

    return CreateNetDriver;
}

uint64_t FindCreateNetDriverWorldContext()
{
    static uint64_t CreateNetDriver = 0;
    static bool bInitialized = false;

    if (!bInitialized)
    {
        bInitialized = true;

        if (std::floor(VersionInfo.FortniteVersion) == 19)
            return CreateNetDriver = Memcury::Scanner::FindPattern("41 56 48 83 EC ? 48 63 81 ? ? ? ? 48 8D ? ? ? ? ? 48 8B B9 ? ? ? ? 4C 8B F2").ScanFor({ 0xC3 }, false).ScanFor({ 0x48 }).Get();
        if (VersionInfo.FortniteVersion >= 20)
        {
            auto CreateNetDriver_ = Memcury::Scanner::FindPattern("41 56 41 57 48 83 EC ? 48 63 81 ? ? ? ? 48 8D ? ? ? ? ? 48 8B B9");

            if (!CreateNetDriver_.Get())
                CreateNetDriver_ = Memcury::Scanner::FindPattern("41 56 41 57 48 8B EC 48 83 EC ? 48 63 81 ? ? ? ? 48 8D ? ? ? ? ? 48 8B B1");

            if (!CreateNetDriver_.Get())
                CreateNetDriver_ = Memcury::Scanner::FindPattern("41 56 41 57 48 8B EC 48 83 EC ? 48 63 81 ? ? ? ? 48 8D ? ? ? ? ? 4C 8B B1");

            if (!CreateNetDriver_.Get())
                CreateNetDriver_ = Memcury::Scanner::FindPattern("41 56 41 57 48 8D AC 24 ? ? ? ? 48 81 EC ? ? ? ? 48 8B 05 ? ? ? ? 48 33 C4 48 89 85 ? ? ? ? 48 63 81 ? ? ? ? 4C 8D 3D");

            if (!CreateNetDriver_.Get())
                CreateNetDriver_ = Memcury::Scanner::FindPattern("41 56 41 57 48 83 EC ? 4C 8B EA 4C 8B E1 48 81 C1");

            if (!CreateNetDriver_.Get())
                CreateNetDriver_ = Memcury::Scanner::FindPattern("41 56 41 57 48 83 EC ? 48 63 81 ? ? ? ? 4C 8D 35");

            auto StartOfFuncBefore = CreateNetDriver_.Get();
            if (CreateNetDriver_.Get())
            {
                for (int i = 0; StartOfFuncBefore && i < 2048; i++)
                {
                    auto Ptr = (uint8_t*)(StartOfFuncBefore - i);

                    if (*Ptr == 0xC3)
                    {
                        StartOfFuncBefore = uint64_t(Ptr);
                        break;
                    }
                    else if (VersionInfo.FortniteVersion >= 25 && *Ptr == 0xE9)
                    {
                        StartOfFuncBefore = uint64_t(Ptr);
                        break;
                    }
                }

                CreateNetDriver = Memcury::Scanner(StartOfFuncBefore).ScanFor({ 0x48 }).Get();
            }

            return CreateNetDriver;
        }

        auto Ptr = Memcury::Scanner::FindPattern("C7 44 24 ? 00 20 00 00 33 D2 48 8B C8 E8 ? ? ? ? 48 ?? 4C");

        if (!Ptr.Get())
            Ptr = Memcury::Scanner::FindPattern("C7 44 24 ? 00 20 00 00 48 8B C8 E8 ? ? ? ? 48 ?? 4C");

        if (!Ptr.Get())
            return 0;

        auto scuffness = Ptr.ScanFor({ 0x48, 0x83, 0xEC }, false).ScanFor({ 0xC3 }, false).ScanFor({ 0x48 }); // should land us right at the start of CreateNetDriver

        return CreateNetDriver = scuffness.Get();
    }

    return CreateNetDriver;
}

uint64_t FindInitListen()
{
    static uint64_t InitListen = 0;
    static bool bInitialized = false;

    if (!bInitialized)
    {
        bInitialized = true;

        if (Offsets::FortniteCL == 39768313)
            return InitListen = Memcury::PE::GetModuleBase() + 0x98E010C;

        if (Offsets::FortniteCL == 41753727)
            return InitListen = Memcury::PE::GetModuleBase() + 0xA7A0790;

        if (Offsets::FortniteCL == 38324112)
            return InitListen = Memcury::PE::GetModuleBase() + 0x74EDD1C;

        if (Offsets::FortniteCL == 41588354)
            return InitListen = Memcury::PE::GetModuleBase() + 0x9E44DB4;

        if (VersionInfo.EngineVersion >= 5.0)
        {
            InitListen = Memcury::Scanner::FindPattern("4D 8B C8 4C 8B C2 33 D2 FF 90 ? ? ? ? 84 C0 75 ? 80 3D").ScanFor({ 0x4C, 0x8B, 0xDC }, false).Get();
            if (!InitListen)
            {
                InitListen = Memcury::Scanner::FindPattern("4C 8B DC 49 89 5B ? 49 89 73 ? 57 48 83 EC ? 48 8B BC 24").Get();

                if (!InitListen)
                    InitListen = Memcury::Scanner::FindPattern("4C 8B DC 49 89 5B 08 49 89 73 10 57 48 83 EC 40 48 8B 7C 24 ? 49 8B F0 48 8B 01 48 8B D9 49 89 7B E0 45").Get();

                if (!InitListen)
                    InitListen = ObfuscatedOwner(Memcury::Scanner::FindStringRef(L"%s IpNetDriver listening on port %i", false, 0, true));
            }
        }
        else if (VersionInfo.EngineVersion >= 4.27)
            InitListen = Memcury::Scanner::FindPattern("4C 8B DC 49 89 5B 08 49 89 73 10 57 48 83 EC 50 48 8B BC 24 ? ? ? ? 49 8B F0 48 8B 01 48 8B").Get();
        else if (VersionInfo.FortniteVersion == 1.91)
            InitListen = ImageBase + 0x3A5D200;
        else
        {
            auto sRef = Memcury::Scanner::FindStringRef(L"%s IpNetDriver listening on port %i").Get();
            int skip = 1;
            for (int i = 0; sRef && i < 2000; i++)
            {
                auto Ptr = (uint8_t*)(sRef - i);

                if (*Ptr == 0x48 && *(Ptr + 1) == 0x89 && *(Ptr + 2) == 0x5c)
                {
                    if (skip > 0)
                    {
                        skip--;
                        continue;
                    }
                    InitListen = uint64_t(Ptr);
                    break;
                }
            }
        }
    }

    return InitListen;
}

uint64_t FindSetWorld()
{
    static uint64_t SetWorld = 0;
    static bool bInitialized = false;

    if (!bInitialized)
    {
        bInitialized = true;

        if (Offsets::FortniteCL == 39768313)
            return SetWorld = Memcury::PE::GetModuleBase() + 0x25406EC;

        if (Offsets::FortniteCL == 41753727)
            return SetWorld = Memcury::PE::GetModuleBase() + 0x3A30DC4;

        if (Offsets::FortniteCL == 38324112)
            return SetWorld = Memcury::PE::GetModuleBase() + 0x19C85F8;

        if (Offsets::FortniteCL == 41588354)
            return SetWorld = Memcury::PE::GetModuleBase() + 0x35680B4;

        SetWorld = VersionInfo.FortniteVersion <= 13.20 ? Memcury::Scanner::FindStringRef(L"AOnlineBeaconHost::InitHost failed").ScanFor({ 0x48, 0x8B, 0xD0, 0xE8 }, false).RelativeOffset(4).Get() : 0;

        if (VersionInfo.FortniteVersion >= 25)
        {
            SetWorld = Memcury::Scanner::FindPattern("48 8B C4 48 89 58 ? 48 89 70 ? 48 89 78 ? 4C 89 70 ? 41 57 48 83 EC ? 48 8B FA 4C 8D B1 ? ? ? ? 48 8B 91").Get();

            if (!SetWorld)
                SetWorld = Memcury::Scanner::FindPattern("48 89 5C 24 ? 48 89 6C 24 ? 48 89 74 24 ? 57 41 56 41 57 48 83 EC ? 4C 8D B9 ? ? ? ? 48 8B FA").Get();

            if (!SetWorld && VersionInfo.FortniteVersion >= 32)
            {
                auto InitListen = FindInitListen();
                auto RData = Memcury::PE::Section::GetSection(".rdata");
                auto Start = (uint64*)RData.GetSectionStart().Get();
                auto Count = (uint64)RData.GetSectionSize() / 8;
                auto Text = Memcury::PE::Section::GetSection(".text");
                auto TextStart = (uint64)Text.GetSectionStart().Get();
                auto TextEnd = TextStart + Text.GetSectionSize();
                for (uint64 i = 0; InitListen && i + 35 < Count; i++)
                {
                    if (Start[i] == InitListen && Start[i + 35] >= TextStart && Start[i + 35] < TextEnd)
                    {
                        SetWorld = Start[i + 35];
                        break;
                    }
                }
            }
        }
        else
        {
            if (VersionInfo.FortniteVersion >= 19)
                SetWorld = Memcury::Scanner::FindPattern("48 89 5C 24 ? 57 48 83 EC ? 48 8B FA 48 8B D9 48 8B 91 ? ? ? ? 48 85 D2 75").Get();

            if (!SetWorld && VersionInfo.FortniteVersion > 13.20)
            {
                auto Season = (int)floor(VersionInfo.FortniteVersion);
                uint32 VftIdx = 0;
                switch (Season)
                {
                case 13:
                    VftIdx = 0x70;
                    break;
                case 18:
                    VftIdx = 0x73;
                    break;
                case 19:
                    VftIdx = 0x7a;
                    break;
                case 22:
                case 23:
                case 20:
                    VftIdx = 0x7b;
                    break;
                case 21:
                    VftIdx = 0x7c;
                    break;
                case 24:
                    VftIdx = 0x7d;
                    break;
                default:
                    if (VersionInfo.FortniteVersion >= 14 && VersionInfo.FortniteVersion <= 15.2)
                        VftIdx = 0x71;
                    else if (VersionInfo.FortniteVersion >= 15.3 && VersionInfo.FortniteVersion < 18)
                        VftIdx = 0x72;

                    break;
                }
                SetWorld = uintptr_t(DefaultVft("NetDriver")[VftIdx]);
            }
        }
    }

    return SetWorld;
}

uint64_t FindTickFlush()
{
    static uint64_t TickFlush = 0;
    static bool bInitialized = false;

    if (!bInitialized)
    {
        bInitialized = true;

        if (Offsets::FortniteCL == 39768313)
            return TickFlush = Memcury::PE::GetModuleBase() + 0x2434F50;

        if (Offsets::FortniteCL == 41753727)
            return TickFlush = Memcury::PE::GetModuleBase() + 0x3478F28;

        if (Offsets::FortniteCL == 41588354)
            return TickFlush = Memcury::PE::GetModuleBase() + 0x337AC68;

        TickFlush = VersionInfo.EngineVersion == 4.16 ? Memcury::Scanner::FindPattern("4C 8B DC 55 53 56 57 49 8D AB ? ? ? ? 48 81 EC ? ? ? ? 41 0F 29 7B").Get() : 0;

        if (VersionInfo.EngineVersion == 4.19)
            TickFlush = Memcury::Scanner::FindPattern("4C 8B DC 55 49 8D AB ? ? ? ? 48 81 EC ? ? ? ? 45 0F 29 43 ? 45 0F 29 4B ? 48 8B 05 ? ? ? ? 48").Get();

        else if (VersionInfo.EngineVersion >= 4.27 && VersionInfo.EngineVersion < 5.0)
        {
            TickFlush =
                Memcury::Scanner::FindPattern("48 8B C4 48 89 58 18 55 56 57 41 54 41 55 41 56 41 57 48 8D A8 ? ? ? ? 48 81 EC ? ? ? ? 0F 29 70 B8 0F 29 78 A8 48 8B 05 ? ? ? ? 48 33 C4 48 89 85 ? ? ? ? 8A").Get();

            if (!TickFlush)
                TickFlush = Memcury::Scanner::FindPattern("48 8B C4 48 89 58 18 55 56 57 41 54 41 55 41 56 41 57 48 8D A8 ? ? ? ? 48 81 EC ? ? ? ? 0F 29 70 B8 0F 29 78 A8 48 8B "
                                                          "05 ? ? ? ? 48 33 C4 48 89 85 ? ? ? ? 44 0F")
                                .Get();

            if (!TickFlush)
                TickFlush = Memcury::Scanner::FindPattern("48 8B C4 48 89 58 18 55 56 57 41 54 41 55 41 56 41 57 48 8D A8 ? ? ? ? 48 81 EC ? ? ? ? 0F 29 70 B8 0F 29 78 A8 48 8B "
                                                          "05 ? ? ? ? 48 33 C4 48 89 85 ? ? ? ? 48 8B F9 48 89 4D 38 48 8D 4D 40")
                                .Get();
        }
        else if (!TickFlush)
        {
            auto sRef = Memcury::Scanner::FindStringRef(L"STAT_NetTickFlush", false).Get();
            if (!sRef && VersionInfo.EngineVersion == 4.20)
                TickFlush = Memcury::Scanner::FindPattern("4C 8B DC 55 49 8D AB ? ? ? ? 48 81 EC ? ? ? ? 45 0F 29 43 ? 45 0F 29 4B ? 48 8B 05 ? ? ? ? 48").Get();
            else
                if (auto ObfOwner = ObfuscatedOwner(sRef))
                    TickFlush = ObfOwner;
                else
                for (int i = 0; sRef && i < 1000; i++)
                {
                    auto Ptr = (uint8_t*)(sRef - i);

                    if (*Ptr == 0x48 && *(Ptr + 1) == 0x8b && *(Ptr + 2) == 0xc4)
                    {
                        TickFlush = uint64_t(Ptr);
                        break;
                    }
                    else if (*Ptr == 0x4c && *(Ptr + 1) == 0x8b && *(Ptr + 2) == 0xdc)
                    {
                        TickFlush = uint64_t(Ptr);
                        break;
                    }
                    else if (*Ptr == 0x48 && *(Ptr + 1) == 0x89 && *(Ptr + 2) == 0x5c)
                    {
                        TickFlush = uint64_t(Ptr);
                        break;
                    }
                    else if (*Ptr == 0x40 && *(Ptr + 1) == 0x55)
                    {
                        TickFlush = uint64_t(Ptr);
                        break;
                    }
                }
        }
    }

    return TickFlush;
}

uint64_t FindServerReplicateActors()
{
    static uint64_t ServerReplicateActors = 0;
    static bool bInitialized = false;

    if (!bInitialized)
    {
        bInitialized = true;

        int ServerReplicateActorsVft = 0;
        switch ((int)floor(VersionInfo.FortniteVersion))
        {
        case 3:
            if (VersionInfo.FortniteVersion >= 3.4)
                ServerReplicateActorsVft = 0x53;
            break;
        case 4:
            ServerReplicateActorsVft = 0x53;
            break;
        case 5:
            ServerReplicateActorsVft = 0x54;
            break;
        case 6:
            ServerReplicateActorsVft = 0x56;
            break;
        case 10:
        case 9:
        case 8:
        case 7:
            if (VersionInfo.FortniteVersion >= 7.40 && VersionInfo.FortniteVersion <= 8.40 && VersionInfo.FortniteVersion != 8.30)
                ServerReplicateActorsVft = 0x57;
            else
                ServerReplicateActorsVft = 0x56;
            break;
        case 11:
            if (VersionInfo.FortniteVersion >= 11 && VersionInfo.FortniteVersion <= 11.10)
                ServerReplicateActorsVft = 0x57;
            else if (VersionInfo.FortniteVersion == 11.30 || VersionInfo.FortniteVersion == 11.31)
                ServerReplicateActorsVft = 0x59;
            else
                ServerReplicateActorsVft = 0x5a;
            break;
        case 12:
        case 13:
            ServerReplicateActorsVft = 0x5d;
            break;
        case 18:
        case 17:
        case 16:
        case 15:
        case 14:
            if (VersionInfo.FortniteVersion <= 15.2)
                ServerReplicateActorsVft = 0x5e;
            else
                ServerReplicateActorsVft = 0x5f;
            break;
        case 19:
            if (VersionInfo.FortniteVersion >= 19.2)
                ServerReplicateActorsVft = 0x65;
            else
                ServerReplicateActorsVft = 0x66;
            break;
        }
        if (ServerReplicateActorsVft)
        {
            ServerReplicateActors = uint64_t(DefaultVft("FortReplicationGraph")[ServerReplicateActorsVft]);
        }
    }
    return ServerReplicateActors;
}

uint64 FindUpdateIrisReplicationViews()
{
    static uint64_t UpdateIrisReplicationViews = 0;
    static bool bInitialized = false;

    if (!bInitialized)
    {
        bInitialized = true;

        if (Offsets::FortniteCL == 39768313)
            return UpdateIrisReplicationViews = Memcury::PE::GetModuleBase() + 0x958BCE4;

        if (Offsets::FortniteCL == 41753727)
            return UpdateIrisReplicationViews = Memcury::PE::GetModuleBase() + 0xA402ADC;

        if (Offsets::FortniteCL == 41588354)
            return UpdateIrisReplicationViews = Memcury::PE::GetModuleBase() + 0x9AB4FF4;

        UpdateIrisReplicationViews = Memcury::Scanner::FindPattern("48 8B C4 48 89 58 ? 48 89 70 ? 48 89 78 ? 55 41 54 41 55 41 56 41 57 48 8D A8 ? ? ? ? 48 81 EC ? ? ? ? 48 8B "
                                                                   "05 ? ? ? ? 48 33 C4 48 89 85 ? ? ? ? 4C 8B F1 E8 ? ? ? ? BB")
                                         .Get();

        if (!UpdateIrisReplicationViews)
            UpdateIrisReplicationViews =
                Memcury::Scanner::FindPattern("48 8B C4 48 89 58 ? 48 89 70 ? 48 89 78 ? 55 41 54 41 55 41 56 41 57 48 8D A8 ? ? ? ? 48 81 EC ? ? ? ? 48 8B 05 ? ? ? ? 48 33 C4 48 89 85 ? ? ? ? 0F 10 0D").Get();

        if (!UpdateIrisReplicationViews)
            UpdateIrisReplicationViews = Memcury::Scanner::FindPattern("48 8B C4 48 89 58 ? 48 89 70 ? 48 89 78 ? 55 41 54 41 55 41 56 41 57 48 8D A8 ? ? ? ? 48 81 EC ? ? ? ? 0F "
                                                                       "29 70 ? 0F 29 78 ? 48 8B 05 ? ? ? ? 48 33 C4 48 89 85 ? ? ? ? 45 33 FF")
                                             .Get();

        if (!UpdateIrisReplicationViews)
            UpdateIrisReplicationViews = ObfuscatedOwner(Memcury::Scanner::FindStringRef(L"STAT_UpdateIrisReplicationViews", false));
    }

    return UpdateIrisReplicationViews;
}

uint64 FindGetMaxTickRate()
{
    static uint64_t GetMaxTickRate = 0;
    static bool bInitialized = false;

    if (!bInitialized)
    {
        bInitialized = true;

        if (VersionInfo.EngineVersion >= 5.0)
        {
            GetMaxTickRate = Memcury::Scanner::FindPattern("48 8B C4 48 89 58 ? 48 89 68 ? 48 89 70 ? 57 41 55 41 56 48 83 EC ? 0F 29 70 ? 48 8B D9 0F 29").Get();

            if (!GetMaxTickRate)
                GetMaxTickRate = Memcury::Scanner::FindPattern("40 53 48 83 EC 50 0F 29 74 24 ? 48 8B D9 0F 29 7C 24 ? 0F 28 F9 44 0F 29").Get();

            if (!GetMaxTickRate)
                GetMaxTickRate = Memcury::Scanner::FindPattern("48 8B C4 48 89 58 ? 48 89 68 ? 48 89 70 ? 57 41 54 41 56 48 83 EC ? 0F 29 70 ? 48 8B D9").Get();

            return GetMaxTickRate;
        }

        if (VersionInfo.EngineVersion >= 4.27)
            return GetMaxTickRate = Memcury::Scanner::FindPattern("40 53 48 83 EC 60 0F 29 74 24 ? 48 8B D9 0F 29 7C 24 ? 0F 28").Get();

        auto sRef = Memcury::Scanner::FindStringRef(L"Hitching by request!").Get();

        if (!sRef)
            return 0;

        for (int i = 0; sRef && i < 400; i++)
        {
            if (*(uint8_t*)(sRef - i) == 0x40 && *(uint8_t*)(sRef - i + 1) == 0x53)
            {
                GetMaxTickRate = sRef - i;
                break;
            }
            else if (*(uint8_t*)(sRef - i) == 0x48 && *(uint8_t*)(sRef - i + 1) == 0x89 && *(uint8_t*)(sRef - i + 2) == 0x5C)
            {
                GetMaxTickRate = sRef - i;
                break;
            }
        }
    }

    return GetMaxTickRate;
}

uint64_t FindGiveAbility()
{
    static uint64_t GiveAbility = 0;
    static bool bInitialized = false;

    if (!bInitialized)
    {
        bInitialized = true;

        if (VersionInfo.EngineVersion <= 4.20)
            return GiveAbility = Memcury::Scanner::FindPattern("48 89 5C 24 ? 56 57 41 56 48 83 EC 20 83 B9").Get();
        else if (VersionInfo.EngineVersion == 4.21)
            return GiveAbility = Memcury::Scanner::FindPattern("48 89 5C 24 ? 48 89 6C 24 ? 48 89 7C 24 ? 41 56 48 83 EC 20 83 B9 ? ? ? ? ? 49 8B E8 4C 8B F2").Get();
        else if (VersionInfo.EngineVersion >= 5.3)
            return GiveAbility = Memcury::Scanner::FindPattern("40 55 53 56 57 41 54 41 56 41 57 48 8D AC 24 ? ? ? ? 48 81 EC ? ? ? ? 48 8B 05 ? ? ? ? 48 33 C4 48 89 85 ? ? ? ? 49 8B 40 ? 45 33 E4").Get();
        else if (VersionInfo.EngineVersion >= 5.0)
        {
            GiveAbility = Memcury::Scanner::FindPattern("48 89 5C 24 ? 48 89 6C 24 ? 56 57 41 56 48 83 EC 20 8B 81 ? ? ? ? 49 8B E8 4C").Get();

            if (!GiveAbility)
                GiveAbility = Memcury::Scanner::FindPattern("48 89 5C 24 ? 55 56 57 41 56 41 57 48 8B EC 48 83 EC ? 49 8B 40").Get();

            if (!GiveAbility)
                GiveAbility = Memcury::Scanner::FindPattern("48 89 5C 24 ? 48 89 6C 24 ? 56 57 41 56 48 83 EC 30 49 8B 40 10 45 33 F6 49 8B E8 48 8B F2 48 8B").Get();

            return GiveAbility;
        }

        Memcury::Scanner addr = Memcury::Scanner::FindStringRef(L"GiveAbilityAndActivateOnce called on ability %s on the client, not allowed!", true, 1, VersionInfo.EngineVersion >= 5.0);

        GiveAbility = addr.ScanFor({ 0xE8 }).RelativeOffset(1).Get();
    }

    return GiveAbility;
}

uint64_t FindConstructAbilitySpec()
{
    static uint64_t ConstructAbilitySpec = 0;
    static bool bInitialized = false;

    if (!bInitialized)
    {
        bInitialized = true;

        if (VersionInfo.EngineVersion >= 4.20 && VersionInfo.EngineVersion <= 4.24)
            return ConstructAbilitySpec = Memcury::Scanner::FindPattern("80 61 29 F8 48 8B 44 24 ?").Get();
        else if (VersionInfo.EngineVersion == 4.25)
        {
            ConstructAbilitySpec = Memcury::Scanner::FindPattern("48 8B 44 24 ? 80 61 29 F8 80 61 31 FE 48 89 41 20 33 C0 89 41", false).Get();

            if (!ConstructAbilitySpec)
                ConstructAbilitySpec = Memcury::Scanner::FindPattern("80 61 29 F8 48 8B 44 24 ?").Get();
        }
        else if (VersionInfo.EngineVersion == 4.26)
        {
            ConstructAbilitySpec = Memcury::Scanner::FindPattern("80 61 31 FE 0F 57 C0 80 61 29 F0 48 8B 44 24 ? 48").Get();

            if (!ConstructAbilitySpec)
                ConstructAbilitySpec = Memcury::Scanner::FindPattern("48 8B 44 24 ? 80 61").Get();
        }
        else if (VersionInfo.EngineVersion == 4.27)
            return ConstructAbilitySpec = Memcury::Scanner::FindPattern("80 61 31 FE 41 83 C9 FF 80 61 29 F0 48 8B 44 24 ? 48 89 41").Get();
        else if (VersionInfo.EngineVersion == 5.0)
            return ConstructAbilitySpec = Memcury::Scanner::FindPattern("4C 8B C9 48 8B 44 24 ? 83 C9 FF 41 80 61 ? ? 41 80 61 ? ? 49 89 41 20 33 C0 41 88 41 30 49 89 41").Get();
        else if (VersionInfo.EngineVersion >= 5.4)
        {
            ConstructAbilitySpec = Memcury::Scanner::FindPattern("48 8B C4 48 89 58 ? 48 89 68 ? 48 89 70 ? 48 89 78 ? 41 56 48 83 EC ? 41 83 CE ? 33 ED 40 38 2D ? ? ? ? 41 8B F8").Get();

            if (!ConstructAbilitySpec)
                ConstructAbilitySpec = Memcury::Scanner::FindPattern("48 8B C4 48 89 58 ? 48 89 68 ? 48 89 70 ? 48 89 78 ? 41 56 48 83 EC ? 41 83 CE").Get();
        }
        else if (VersionInfo.EngineVersion >= 5.1)
        {
            ConstructAbilitySpec = Memcury::Scanner::FindPattern("48 8B C4 48 89 58 ? 48 89 68 ? 48 89 70 ? 48 89 78 ? 41 56 48 83 EC ? 48 8B 44 24 ? 41 83 CE").Get();

            if (!ConstructAbilitySpec)
                ConstructAbilitySpec = Memcury::Scanner::FindPattern("48 8B C4 48 89 58 ? 48 89 68 ? 48 89 70 ? 44 89 48 ? 57 48 83 EC ? 48 8B 44 24").Get();
        }
    }

    return ConstructAbilitySpec;
}

uint64_t FindInternalTryActivateAbility()
{
    static uint64_t InternalTryActivateAbility = 0;
    static bool bInitialized = false;

    if (!bInitialized)
    {
        bInitialized = true;

        if (Offsets::FortniteCL == 39768313)
            return InternalTryActivateAbility = Memcury::PE::GetModuleBase() + 0xA57B560;

        if (Offsets::FortniteCL == 41753727)
            return InternalTryActivateAbility = Memcury::PE::GetModuleBase() + 0xB40D60C;

        if (Offsets::FortniteCL == 38324112)
            return InternalTryActivateAbility = Memcury::PE::GetModuleBase() + 0x805BA30;

        if (Offsets::FortniteCL == 41588354)
            return InternalTryActivateAbility = Memcury::PE::GetModuleBase() + 0xAAB36D8;

        auto sRef = Memcury::Scanner::FindStringRef(L"InternalTryActivateAbility called with invalid Handle! ASC: %s. AvatarActor: %s", true, 0, VersionInfo.FortniteVersion >= 16).Get();

        if (auto ObfOwner = ObfuscatedOwner(sRef))
            return InternalTryActivateAbility = ObfOwner;
        else
        for (int i = 0; sRef && i < 1000; i++)
        {
            if (*(uint8_t*)(sRef - i) == 0x48 && *(uint8_t*)(sRef - i + 1) == 0x8B && *(uint8_t*)(sRef - i + 2) == 0xC4)
                return InternalTryActivateAbility = sRef - i;

            else if (*(uint8_t*)(sRef - i) == 0x4C && *(uint8_t*)(sRef - i + 1) == 0x89 && *(uint8_t*)(sRef - i + 2) == 0x4C)
                return InternalTryActivateAbility = sRef - i;

            else if (VersionInfo.FortniteVersion >= 25 && *(uint8_t*)(sRef - i) == 0x48 && *(uint8_t*)(sRef - i + 1) == 0x89 && *(uint8_t*)(sRef - i + 2) == 0x5C)
                return InternalTryActivateAbility = sRef - i;
        }
    }

    return InternalTryActivateAbility;
}

uint64_t FindKickPlayer()
{
    if (VersionInfo.EngineVersion == 4.16)
    {
        auto pattern = Memcury::Scanner::FindPattern("40 53 56 48 81 EC ? ? ? ? 48 8B DA 48 8B F1 E8 ? ? ? ? 48 8B 06 48 8B CE").Get();

        if (pattern)
            return pattern;
    }
    else if (std::floor(VersionInfo.FortniteVersion) == 18)
        return Memcury::Scanner::FindPattern("48 8B C4 48 89 58 08 48 89 70 10 48 89 78 18 4C 89 60 20 55 41 56 41 57 48 8B EC 48 83 EC 60 48 83 65 ? ? 4C 8B F2 83 65 E8 00 4C 8B E1 83 65 EC").Get();
    else if (std::floor(VersionInfo.FortniteVersion) == 19)
    {
        auto pattern = Memcury::Scanner::FindPattern("48 89 5C 24 ? 55 56 57 41 54 41 55 41 56 41 57 48 8D 6C 24 ? 48 81 EC ? ? ? ? 45 33 E4 48 8B FA 41 8B DC").Get();

        if (!pattern)
            pattern = Memcury::Scanner::FindPattern("48 89 5C 24 ? 55 56 57 48 8B EC 48 83 EC 60 48 8B FA 48 8B F1 E8").Get();

        return pattern;
    }
    else if (VersionInfo.EngineVersion >= 5.4)
    {
        auto pattern = Memcury::Scanner::FindPattern("48 89 5C 24 ? 55 56 57 41 54 41 55 41 56 41 57 48 8D 6C 24 ? 48 81 EC ? ? ? ? 48 8B 05 ? ? ? ? 48 33 C4 48 89 45 ? 45 33 ED 48 8B FA 41 8B DD").Get();

        if (!pattern)
            pattern = Memcury::Scanner::FindPattern("48 89 5C 24 ? 55 56 57 41 54 41 55 41 56 41 57 48 8D 6C 24 ? 48 81 EC ? ? ? ? 48 8B 05 ? ? ? ? 48 33 C4 48 89 45 ? 33 DB 48 8B FA 89 5C 24").Get();

        if (!pattern)
            pattern = Memcury::Scanner::FindPattern("48 89 5C 24 ? 55 56 57 41 54 41 55 41 56 41 57 48 8D AC 24 ? ? ? ? 48 81 EC ? ? ? ? 48 8B 05 ? ? ? ? 48 33 C4 48 89 85 ? ? ? ? 33 FF 48 8B F2 89 7C 24").Get();

        if (!pattern)
            pattern = Memcury::Scanner::FindPattern("48 89 5C 24 ? 55 56 57 41 54 41 55 41 56 41 57 48 8D AC 24 ? ? ? ? 48 81 EC ? ? ? ? 48 8B 05 ? ? ? ? 48 33 C4 48 89 85 ? ? ? ? 45 33 E4 48 8B F2 41 8B FC").Get();

        if (!pattern)
            pattern = Memcury::Scanner::FindPattern("48 89 5C 24 ? 55 56 57 41 54 41 55 41 56 41 57 48 8D 6C 24 ? 48 81 EC ? ? ? ? 48 8B 05 ? ? ? ? 48 33 C4 48 89 45 ? 45 33 E4 48 8B FA 41 8B DC").Get();

        if (!pattern)
            pattern =
                Memcury::Scanner::FindPattern("48 89 5C 24 ? 55 56 57 41 54 41 55 41 56 41 57 48 8D AC 24 ? ? ? ? 48 81 EC ? ? ? ? 48 8B 05 ? ? ? ? 48 33 C4 48 89 85 ? ? ? ? 45 33 F6 48 89 4C 24 ? 45 8B FE").Get();

        if (!pattern)
            pattern = Memcury::Scanner::FindPattern("48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 40 48 8B DA 48 8B F1 48 8D 15 ? ? ? ? 49 8B F8 48 8D 4C 24 20 E8 ? ? ?").Get();

        if (!pattern && VersionInfo.FortniteVersion >= 32)
            pattern = Memcury::Scanner::FindPattern("48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 40 ? 8B DA ? 8D 15 ? ? ? ? ? 8B F1 48 8D 4C 24 20 49 8B F8 E8").Get();

        return pattern;
    }
    else if (VersionInfo.EngineVersion >= 5.0)
    {
        auto fr = Memcury::Scanner::FindPattern("48 89 5C ?? ?? 55 56 57 41 54 41 55 41 56 41 57 48 8D 6C ?? ?? 48 81 EC ?? ?? ?? ?? 48 8B 05 ?? ?? ?? ?? 48 33 C4 48 89 45 ?? 45 33 E4 48 8B FA 41 8B DC").Get();

        if (!fr)
            fr = Memcury::Scanner::FindPattern("48 89 5C ?? ?? 55 56 57 41 54 41 55 41 56 41 57 48 8D 6C ?? ?? 48 81 EC ?? ?? ?? ?? 48 8B 05 ?? ?? ?? ?? 48 33 C4 48 89 45 ?? 45 33 FF 48 8B FA 41 8B DF").Get();

        if (!fr)
            fr = Memcury::Scanner::FindPattern("48 89 5C ?? ?? 55 56 57 41 54 41 55 41 56 41 57 48 8D 6C ?? ?? 48 81 EC ?? ?? ?? ?? 48 8B 05 ?? ?? ?? ?? 48 33 C4 48 89 45 ?? 45 33 ED 48 8B FA 41 8B DD").Get();

        if (!fr)
            fr = Memcury::Scanner::FindPattern("48 89 5C 24 ? 55 56 57 41 54 41 55 41 56 41 57 48 8D 6C 24 ? 48 81 EC ? ? ? ? 45 33 ED 48 8B FA 41 8B DD").Get();

        if (!fr)
            fr = Memcury::Scanner::FindPattern("48 89 5C 24 ? 55 56 57 41 54 41 55 41 56 41 57 48 8D 6C 24 ? 48 81 EC ? ? ? ? 48 8B 05 ? ? ? ? 48 33 C4 48 89 45 ? 33 DB 48 8B FA").Get();

        return fr;
    }
    else if (VersionInfo.FortniteVersion >= 7.00 && VersionInfo.FortniteVersion <= 15.50)
    {
        return Memcury::Scanner::FindPattern("48 89 5C 24 08 48 89 74 24 10 57 48 83 EC ? 49 8B F0 48 8B DA 48 85 D2").Get();
    }

    auto sRef = Memcury::Scanner::FindStringRef(L"Validation Failure: %s. kicking %s", false, VersionInfo.EngineVersion <= 4.21, VersionInfo.FortniteVersion >= 19).Get();

    if (sRef)
        for (int i = 0; sRef && i < 2000; i++)
        {
            if (*(uint8_t*)(sRef - i) == 0x40 && *(uint8_t*)(sRef - i + 1) == 0x53)
                return sRef - i;

            else if (*(uint8_t*)(sRef - i) == 0x40 && *(uint8_t*)(sRef - i + 1) == 0x55)
                return sRef - i;
        }

    auto sRef2 = Memcury::Scanner::FindStringRef(L"Failed to kick player").Get();

    if (sRef2)
        for (int i = 0; sRef2 && i < 3000; i++)
        {
            if (*(uint8_t*)(sRef2 - i) == 0x48 && *(uint8_t*)(sRef2 - i + 1) == 0x89 && *(uint8_t*)(sRef2 - i + 2) == 0x5C)
                return sRef2 - i;

            if (VersionInfo.FortniteVersion >= 17)
                if (*(uint8_t*)(sRef2 - i) == 0x48 && *(uint8_t*)(sRef2 - i + 1) == 0x8B && *(uint8_t*)(sRef2 - i + 2) == 0xC4)
                    return sRef2 - i;
        }

    return Memcury::Scanner::FindPattern("40 53 41 56 48 81 EC ? ? ? ? 48 8B 01 48 8B DA 4C 8B F1 FF 90").Get();
}

uint64_t FindKickPlayerVirtual()
{
    if (VersionInfo.EngineVersion < 5.4)
        return 0;

    if (Offsets::FortniteCL == 39768313)
        return Memcury::PE::GetModuleBase() + 0x298EE58;

    if (Offsets::FortniteCL == 41753727)
        return Memcury::PE::GetModuleBase() + 0x5D2C5CC;

    if (Offsets::FortniteCL == 38324112)
        return Memcury::PE::GetModuleBase() + 0x23CB304;

    if (Offsets::FortniteCL == 41588354)
        return Memcury::PE::GetModuleBase() + 0x57061F4;

    auto KickPlayer = Memcury::Scanner::FindPattern("48 8B C4 48 89 58 08 48 89 68 10 48 89 70 18 57 48 83 EC 40 48 8B DA 48 8B E9 48 8D 15 ? ? ? ? 49 8B F0 48 8D 48 D8").Get();

    if (!KickPlayer && VersionInfo.FortniteVersion >= 32)
        KickPlayer = Memcury::Scanner::FindPattern("48 8B C4 ? 89 58 08 ? 89 68 10 ? 89 70 18 57 ? 83 C4 C0 ? 8B DA ? 8B E9 ? 8D 15 ? ? ? ? 49 8B F0 48 8D 48 D8 E8").Get();

    return KickPlayer;
}

uint64 FindGameSessionPatch()
{
    auto sRef = Memcury::Scanner::FindStringRef(L"Gamephase Step: %s", false).Get();
    uint64 Beginning = 0;

    if (!sRef)
    {
        Beginning = Memcury::Scanner::FindPattern("48 89 5C 24 ? 57 48 83 EC 20 E8 ? ? ? ? 48 8B D8 48 85 C0 0F 84 ? ? ? ? E8").Get();

        if (!Beginning)
            return 0;
    }
    else
    {
        if (auto ObfOwner = ObfuscatedOwner(sRef))
            Beginning = ObfOwner;
        else
        for (int i = 0; sRef && i < 3000; i++)
        {
            if (*(uint8_t*)(sRef - i) == 0x40 && *(uint8_t*)(sRef - i + 1) == 0x55)
            {
                Beginning = sRef - i;
                break;
            }
            else if (*(uint8_t*)(sRef - i) == 0x48 && *(uint8_t*)(sRef - i + 1) == 0x89 && *(uint8_t*)(sRef - i + 2) == 0x5C)
            {
                Beginning = sRef - i;
                break;
            }
            else if (*(uint8_t*)(sRef - i) == 0x48 && *(uint8_t*)(sRef - i + 1) == 0x8B && *(uint8_t*)(sRef - i + 2) == 0xC4)
            {
                Beginning = sRef - i;
                break;
            }
        }
    }

    if (!Beginning)
        return 0;

    for (int i = 0; Beginning && i < 500; i++)
        if (*(uint8_t*)(Beginning + i) == 0x0F && *(uint8_t*)(Beginning + i + 1) == 0x84)
            return Beginning + i + 1;

    return 0;
}

uint64_t FindSendClientAdjustment()
{
    static uint64_t SendClientAdjustment = 0;
    static bool bInitialized = false;

    if (!bInitialized)
    {
        bInitialized = true;

        if (Offsets::FortniteCL == 39768313)
            return SendClientAdjustment = Memcury::PE::GetModuleBase() + 0x96637F4;

        if (Offsets::FortniteCL == 41753727)
            return SendClientAdjustment = Memcury::PE::GetModuleBase() + 0xA517BCC;

        if (Offsets::FortniteCL == 38324112)
            return SendClientAdjustment = Memcury::PE::GetModuleBase() + 0x72BFCCC;

        if (Offsets::FortniteCL == 41588354)
            return SendClientAdjustment = Memcury::PE::GetModuleBase() + 0x9BC5D60;

        if (Offsets::FortniteCL == 38202817)
            return SendClientAdjustment = Memcury::PE::GetModuleBase() + 0x71152EC;

        if (VersionInfo.EngineVersion >= 5.4)
        {
            SendClientAdjustment = Memcury::Scanner::FindPattern("48 89 5C 24 ? 48 89 74 24 ? 57 48 83 EC ? 48 8B F9 E8 ? ? ? ? 48 8B D8 48 85 C0 74 ? 80 78").Get();

            if (!SendClientAdjustment)
                SendClientAdjustment = Memcury::Scanner::FindPattern("48 89 5C 24 ? 48 89 74 24 ? 57 48 83 EC ? 8B 91 ? ? ? ? 48 8B D9 83 FA").Get();

            if (!SendClientAdjustment && VersionInfo.FortniteVersion >= 32)
                SendClientAdjustment = Memcury::Scanner::FindPattern("48 89 5C 24 ? 48 89 74 24 ? 57 41 56 ? 57 48 83 EC ? 8B 91 ? ? ? ? 83 FA FF ? 8B F9 74 ? 3B 91").Get();
        }
        else if (VersionInfo.FortniteVersion >= 25.00)
        {
            SendClientAdjustment = Memcury::Scanner::FindPattern("48 89 5C 24 ? 48 89 74 24 ? 57 48 83 EC ? 48 8B D9 E8 ? ? ? ? 80 B8 ? ? ? ? ? 75 ? 8B 93").Get();

            if (!SendClientAdjustment)
                SendClientAdjustment = Memcury::Scanner::FindPattern("48 89 5C 24 ? 48 89 74 24 ? 57 48 83 EC ? 83 3D ? ? ? ? ? 48 8B D9 75").Get();
        }
        else if (VersionInfo.FortniteVersion >= 23.00)
        {
            SendClientAdjustment = Memcury::Scanner::FindPattern("48 89 5C 24 ? 48 89 74 24 ? 57 48 83 EC ? 83 3D ? ? ? ? ? 48 8B D9 75").Get();

            if (!SendClientAdjustment)
                SendClientAdjustment = Memcury::Scanner::FindPattern("48 8B C4 48 89 58 ? 48 89 68 ? 48 89 70 ? 48 89 78 ? 41 56 48 83 EC ? 83 3D ? ? ? ? ? 48 8B F1").Get();
        }
        else if (VersionInfo.FortniteVersion >= 20.00)
            SendClientAdjustment = Memcury::Scanner::FindPattern("48 89 5C 24 ? 48 89 6C 24 ? 48 89 74 24 ? 57 48 83 EC ? 8B 91 ? ? ? ? 48 8B D9 83 FA").Get();
        else
            SendClientAdjustment = Memcury::Scanner::FindPattern("40 53 48 83 EC 20 48 8B 99 ? ? ? ? 48 39 99 ? ? ? ? 74 0A 48 83 B9", false).Get();
    }

    return SendClientAdjustment;
}

uint64_t FindGetPlayerViewPoint()
{
    if (Offsets::FortniteCL == 39768313)
        return Memcury::PE::GetModuleBase() + 0x2477A08;

    if (Offsets::FortniteCL == 41753727)
        return Memcury::PE::GetModuleBase() + 0x2D2472C;

    if (Offsets::FortniteCL == 38324112)
        return Memcury::PE::GetModuleBase() + 0x1958B18;

    if (Offsets::FortniteCL == 41588354)
        return Memcury::PE::GetModuleBase() + 0x226B7D4;

    uint64 ftspAddr = 0;

    auto ftspRef = Memcury::Scanner::FindStringRef(L"%s failed to spawn a pawn", true, 0, VersionInfo.FortniteVersion >= 19).Get();

    if (auto ObfOwner = ObfuscatedOwner(ftspRef))
        ftspAddr = ObfOwner;
    else
    for (int i = 0; ftspRef && i < 1000; i++)
    {
        if (*(uint8_t*)(ftspRef - i) == 0x40 && *(uint8_t*)(ftspRef - i + 1) == 0x53)
        {
            ftspAddr = ftspRef - i;
            break;
        }
        else if (*(uint8_t*)(ftspRef - i) == 0x48 && *(uint8_t*)(ftspRef - i + 1) == 0x89 && *(uint8_t*)(ftspRef - i + 2) == 0x5C)
        {
            ftspAddr = ftspRef - i;
            break;
        }
    }

    if (!ftspAddr)
        return 0;

    auto PCVft = DefaultVft("FortPlayerControllerAthena");
    int ftspIdx = 0;

    for (int i = 0; i < 0x1000; i++)
    {
        if (PCVft[i] == (void*)ftspAddr)
        {
            ftspIdx = i;
            break;
        }
    }

    if (ftspIdx == 0)
        return 0;

    if (VersionInfo.FortniteVersion >= 20 && *(uint8_t*)(PCVft[ftspIdx - 1]) == 0xE9)
        return Memcury::Scanner(PCVft[ftspIdx - 1]).RelativeOffset(1).Get();

    return __int64(PCVft[ftspIdx - 1]);
}

uint64 FindFinishWorldInitialization()
{
    if (VersionInfo.FortniteVersion >= 32)
        return FindFinishWorldInitializationObfuscated();

    auto sRef = Memcury::Scanner::FindStringRef(L"Can't find a FortAthenaMapInfo placed in map.  Skipping warmup and aircraft phases.", false, 0, VersionInfo.FortniteVersion >= 19, false);

    if (!sRef.IsValid())
    {
        auto MeshSRef = Memcury::Scanner::FindStringRef(L"bEnableMeshNetwork");

        if (!MeshSRef.IsValid())
        {
            return Memcury::Scanner::FindPattern("48 89 5C 24 ? 48 89 74 24 ? 55 57 41 56 48 8D 6C 24 ? 48 81 EC ? ? ? ? 48 8B 05 ? ? ? ? 48 33 C4 48 89 45 ? 48 8B F9 E8 ? ? ? ? 48 8B CF 4C 8B F0").Get();
        }

        uint64_t ShouldPIESetDefaultPlaylistPart = 0;
        for (int i = 0; MeshSRef.Get() && i < 2000; i++)
        {
            auto Ptr = (uint8_t*)(MeshSRef.Get() - i);

            if (*Ptr == 0x48 && *(Ptr + 1) == 0x83 && *(Ptr + 2) == 0xEC)
            {
                ShouldPIESetDefaultPlaylistPart = uint64_t(Ptr);
                break;
            }
            else if (*Ptr == 0x48 && *(Ptr + 1) == 0x81 && *(Ptr + 2) == 0xEC)
            {
                ShouldPIESetDefaultPlaylistPart = uint64_t(Ptr);
                break;
            }
        }

        uint64_t ShouldPIESetDefaultPlaylist = 0;

        for (int i = 0; ShouldPIESetDefaultPlaylistPart && i < 2000; i++)
        {
            auto Ptr = (uint8_t*)(ShouldPIESetDefaultPlaylistPart - i);

            if (*Ptr == 0x48 && *(Ptr + 1) == 0x8B && *(Ptr + 2) == 0xC4)
            {
                ShouldPIESetDefaultPlaylist = uint64_t(Ptr);
                break;
            }
            else if (*Ptr == 0x48 && *(Ptr + 1) == 0x89 && *(Ptr + 2) == 0x5C)
            {
                ShouldPIESetDefaultPlaylist = uint64_t(Ptr);
                break;
            }
            else if (*Ptr == 0x4C && *(Ptr + 1) == 0x8B && *(Ptr + 2) == 0xDC)
            {
                ShouldPIESetDefaultPlaylist = uint64_t(Ptr);
                break;
            }
            else if (*Ptr == 0x40 && *(Ptr + 1) == 0x55)
            {
                ShouldPIESetDefaultPlaylist = uint64_t(Ptr);
                break;
            }
        }

        sRef = Memcury::Scanner::FindPointerRef((void*)ShouldPIESetDefaultPlaylist);
    }

    if (!sRef.Get())
        return 0;

    uint64_t FinishWorldInitializationPart = 0;
    for (int i = 0; sRef.Get() && i < 2000; i++)
    {
        auto Ptr = (uint8_t*)(sRef.Get() - i);

        if (*Ptr == 0x48 && *(Ptr + 1) == 0x83 && *(Ptr + 2) == 0xEC)
        {
            FinishWorldInitializationPart = uint64_t(Ptr);
            break;
        }
        else if (*Ptr == 0x48 && *(Ptr + 1) == 0x81 && *(Ptr + 2) == 0xEC)
        {
            FinishWorldInitializationPart = uint64_t(Ptr);
            break;
        }
    }

    for (int i = 0; FinishWorldInitializationPart && i < 2000; i++)
    {
        auto Ptr = (uint8_t*)(FinishWorldInitializationPart - i);

        if (*Ptr == 0x48 && *(Ptr + 1) == 0x8B && *(Ptr + 2) == 0xC4)
            return uint64_t(Ptr);
        else if (*Ptr == 0x48 && *(Ptr + 1) == 0x89 && *(Ptr + 2) == 0x5C)
            return uint64_t(Ptr);
        else if (*Ptr == 0x4C && *(Ptr + 1) == 0x8B && *(Ptr + 2) == 0xDC)
            return uint64_t(Ptr);
        else if (*Ptr == 0x40 && *(Ptr + 1) == 0x55)
            return uint64_t(Ptr);
    }

    return 0;
}

uint64 FindNetModeCheck()
{
    auto Text = Memcury::PE::Section::GetSection(".text");
    auto Start = (uint8_t*)Text.GetSectionStart().Get();
    auto Size = (uint64)Text.GetSectionSize();
    uint64 Found = 0;

    for (uint64 i = 0; i + 10 < Size; i++)
    {
        auto Ptr = Start + i;

        if (Ptr[0] != 0xE8 || Ptr[5] != 0x83 || Ptr[6] != 0xF8 || Ptr[7] != 0x02 || Ptr[8] != 0x0F || Ptr[9] != 0x84)
            continue;

        auto Owner = OwningFunctionStart(uint64(Ptr));
        if (!Owner || uint64(Ptr) - Owner > 0x30)
            continue;

        DWORD64 ImageBase = 0;
        auto Entry = RtlLookupFunctionEntry(Owner, &ImageBase, nullptr);
        if (!Entry)
            continue;

        auto FuncSize = uint64(Entry->EndAddress - Entry->BeginAddress);
        if (FuncSize > 0x140)
            continue;

        int VirtualCalls = 0;
        for (uint64 j = 0; j + 1 < FuncSize; j++)
            if (((uint8_t*)Owner)[j] == 0xFF && ((uint8_t*)Owner)[j + 1] == 0x90)
                VirtualCalls++;

        if (VirtualCalls < 2)
            continue;

        if (Found)
        {
            CYANIDE_LOG("[Cyanide] NetModeCheck ambiguous (%p, %p)\n", (void*)Found, (void*)(Ptr + 5));
            return 0;
        }

        Found = uint64(Ptr + 5);
    }

    return Found;
}

uint64 FindAttemptDeriveFromURL()
{
    std::vector<uint64> Candidates;
    uint64 LastRef = 0;

    for (int RefNum = 0; RefNum < 32; RefNum++)
    {
        auto sRef = Memcury::Scanner::FindStringRef(L"listen", false, RefNum);
        if (!sRef.IsValid() || sRef.Get() == LastRef)
            break;

        LastRef = sRef.Get();
        auto Owner = OwningFunctionStart(LastRef);
        if (Owner && std::find(Candidates.begin(), Candidates.end(), Owner) == Candidates.end())
            Candidates.push_back(Owner);
    }

    if (Candidates.empty())
        return 0;

    std::vector<int> Calls(Candidates.size(), 0);
    auto Text = Memcury::PE::Section::GetSection(".text");
    auto Start = (uint8_t*)Text.GetSectionStart().Get();
    auto Size = (uint64)Text.GetSectionSize();

    for (uint64 i = 0; i + 5 <= Size; i++)
    {
        if (Start[i] != 0xE8)
            continue;

        auto Target = uint64(Start + i + 5) + *(int32_t*)(Start + i + 1);
        for (size_t c = 0; c < Candidates.size(); c++)
            if (Candidates[c] == Target)
                Calls[c]++;
    }

    size_t Best = 0;
    for (size_t c = 1; c < Candidates.size(); c++)
        if (Calls[c] > Calls[Best])
            Best = c;

    CYANIDE_LOG("[Cyanide] AttemptDeriveFromURL = %p (%d calls, %d candidates)\n", (void*)Candidates[Best], Calls[Best], (int)Candidates.size());
    return Calls[Best] >= 100 ? Candidates[Best] : 0;
}

uint64 FindListenCall()
{
    static uint64_t ListenCall = 0;
    static bool bInitialized = false;

    if (!bInitialized)
    {
        bInitialized = true;

        if (VersionInfo.FortniteVersion <= 6 || VersionInfo.FortniteVersion > 16)
            return ListenCall = 0;

        auto sRef = Memcury::Scanner::FindStringRef(L"LoadMap: failed to Listen(%s)");

        if (!sRef.IsValid())
            return ListenCall = 0;

        for (int i = 0; sRef.Get() && i < 0x100; i++)
        {
            auto Ptr = (uint8_t*)(sRef.Get() - i);

            if (*Ptr == 0xE8 && *(Ptr + 5) == 0x84 && *(Ptr + 6) == 0xC0)
                return ListenCall = uint64_t(Ptr);
        }

        return 0;
    }

    return ListenCall;
}

uint64 FindReset()
{
    static uint64_t Reset = 0;
    static bool bInitialized = false;

    if (!bInitialized)
    {
        bInitialized = true;

        if (Offsets::FortniteCL == 38202817)
            return Reset = Memcury::PE::GetModuleBase() + 0x7113FD8;

        if (Offsets::FortniteCL == 39768313)
            return Reset = Memcury::PE::GetModuleBase() + 0x9662444;

        if (Offsets::FortniteCL == 41753727)
            return Reset = Memcury::PE::GetModuleBase() + 0xA516EE4;

        if (Offsets::FortniteCL == 38324112)
            return Reset = Memcury::PE::GetModuleBase() + 0x72BF388;

        if (Offsets::FortniteCL == 41588354)
            return Reset = Memcury::PE::GetModuleBase() + 0x9BC5078;

        Reset = Memcury::Scanner::FindPattern("48 89 5C 24 ? 57 48 83 EC ? 48 8B 91 ? ? ? ? 48 8B F9 48 85 D2 74 ? 48 8B 01").Get();

        if (!Reset && VersionInfo.FortniteVersion >= 32)
            Reset = Memcury::Scanner::FindPattern("48 89 5C 24 ? 48 89 7C 24 ? 55 ? 8B EC ? 83 C4 ? 48 8B 91 ? ? ? ? 48 8B F9 ? 85 D2 74 ? 48 8B 01 FF 90 ? ? ? ? 48 8B CF E8").Get();
    }

    return Reset;
}

    struct FEntry
    {
        const char* Name;
        uint64(*Fn)();
    };

    static const FEntry GameFinders[] =
    {
        { "GIsClient", &FindGIsClient },
        { "GIsServer", &FindGIsServer },
        { "GetNetMode", &FindGetNetMode },
        { "GetWorldContext", &FindGetWorldContext },
        { "CreateNamedNetDriverLocal", &FindCreateNamedNetDriverLocal },
        { "CreateNetDriver", &FindCreateNetDriver },
        { "CreateNetDriverWorldContext", &FindCreateNetDriverWorldContext },
        { "InitListen", &FindInitListen },
        { "SetWorld", &FindSetWorld },
        { "TickFlush", &FindTickFlush },
        { "ServerReplicateActors", &FindServerReplicateActors },
        { "UpdateIrisReplicationViews", &FindUpdateIrisReplicationViews },
        { "GetMaxTickRate", &FindGetMaxTickRate },
        { "GiveAbility", &FindGiveAbility },
        { "ConstructAbilitySpec", &FindConstructAbilitySpec },
        { "InternalTryActivateAbility", &FindInternalTryActivateAbility },
        { "KickPlayer", &FindKickPlayer },
        { "KickPlayerVirtual", &FindKickPlayerVirtual },
        { "GameSessionPatch", &FindGameSessionPatch },
        { "SendClientAdjustment", &FindSendClientAdjustment },
        { "GetPlayerViewPoint", &FindGetPlayerViewPoint },
        { "FinishWorldInitialization", &FindFinishWorldInitialization },
        { "NetModeCheck", &FindNetModeCheck },
        { "AttemptDeriveFromURL", &FindAttemptDeriveFromURL },
        { "ListenCall", &FindListenCall },
        { "Reset", &FindReset },
    };

    struct FCoreEntry
    {
        const char* Name;
        uint64_t* Value;
    };

    static uint64 Guarded(uint64(*Fn)())
    {
        __try
        {
            return Fn();
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            return 0;
        }
    }

    static bool GuardedCore()
    {
        __try
        {
            FindCore();
            return true;
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            return false;
        }
    }

    std::vector<FResult> Find(double EngineVersion, double FortniteVersion, uint64_t CL)
    {
        VersionInfo.EngineVersion = EngineVersion;
        VersionInfo.FortniteVersion = FortniteVersion;
        Offsets::FortniteCL = CL;
        bUE51 = FortniteVersion >= 24.00;

        const uint64_t Base = Memcury::PE::GetModuleBase();
        std::vector<FResult> Results;

        const bool bCoreOk = GuardedCore();

        if (!Offsets::AppendString && Off::InSDK::Name::bIsUsingAppendStringOverToString && Off::InSDK::Name::AppendNameToString > 0)
            Offsets::AppendString = Base + Off::InSDK::Name::AppendNameToString;

        if (!Offsets::ProcessEvent && Off::InSDK::ProcessEvent::PEOffset > 0)
            Offsets::ProcessEvent = Base + Off::InSDK::ProcessEvent::PEOffset;

        if (!Offsets::GObjectsChunked && !Offsets::GObjectsUnchunked && Off::InSDK::ObjArray::GObjects > 0)
            Offsets::GObjectsChunked = Base + Off::InSDK::ObjArray::GObjects;

        const FCoreEntry Core[] =
        {
            { "Realloc", &Offsets::Realloc }, { "AppendString", &Offsets::AppendString }, { "ToString", &Offsets::ToString },
            { "ProcessEvent", &Offsets::ProcessEvent }, { "GObjectsChunked", &Offsets::GObjectsChunked }, { "GObjectsUnchunked", &Offsets::GObjectsUnchunked },
            { "Step", &Offsets::Step }, { "StepExplicitProperty", &Offsets::StepExplicitProperty }, { "GetInterfaceAddress", &Offsets::GetInterfaceAddress },
            { "StaticFindObject", &Offsets::StaticFindObject }, { "StaticLoadObject", &Offsets::StaticLoadObject },
            { "FNameConstructor", &Offsets::FNameConstructor }, { "SpawnActor", &Offsets::SpawnActor },
        };

        for (const FCoreEntry& Entry : Core)
            Results.push_back({ "Core", Entry.Name, *Entry.Value > Base ? *Entry.Value - Base : 0, bCoreOk });

        for (const FEntry& Entry : GameFinders)
        {
            const uint64 Value = Guarded(Entry.Fn);
            Results.push_back({ "Game", Entry.Name, Value > Base ? Value - Base : 0, true });
        }

        for (const KnownBuilds::FEntry& Known : KnownBuilds::Entries)
        {
            if (Known.CL != CL || !Known.Rva)
                continue;

            auto It = std::find_if(Results.begin(), Results.end(), [&](const FResult& R) { return !strcmp(R.Name, Known.Name); });

            if (It == Results.end())
                Results.push_back({ "Known", Known.Name, Known.Rva, true });
            else if (!It->Rva || (Known.Source == 2 && It->Rva != Known.Rva))
                *It = { "Known", Known.Name, Known.Rva, true };
        }

        return Results;
    }
}
