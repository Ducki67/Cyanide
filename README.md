# Cyanide

[![Stars](https://img.shields.io/github/stars/Ducki67/Cyanide?style=flat)](https://github.com/Ducki67/Cyanide/stargazers)
[![Forks](https://img.shields.io/github/forks/Ducki67/Cyanide?style=flat)](https://github.com/Ducki67/Cyanide/network/members)
[![Release](https://img.shields.io/github/v/release/Ducki67/Cyanide?style=flat&display_name=tag)](https://github.com/Ducki67/Cyanide/releases)
[![Downloads](https://img.shields.io/github/downloads/Ducki67/Cyanide/total?style=flat)](https://github.com/Ducki67/Cyanide/releases)
[![C++](https://img.shields.io/github/languages/top/Ducki67/Cyanide?style=flat)](https://github.com/Ducki67/Cyanide)
[![Languages](https://img.shields.io/github/languages/count/Ducki67/Cyanide?style=flat)](https://github.com/Ducki67/Cyanide)
[![Last commit](https://img.shields.io/github/last-commit/Ducki67/Cyanide?style=flat)](https://github.com/Ducki67/Cyanide/commits/main)

SDK Dumper/Generator for FortniteGame (UE4, UE5). This is a fork of the original [Dumper-7](https://github.com/Encryqed/Dumper-7).
It is injected into the game as a DLL. It reads the game's reflection data and writes a C++ SDK, mappings, offsets and a dump of the game's content.

It also works on the newer encrypted builds, where the object array, names and property fields are obfuscated. Each of those builds has a profile in `Dumper/Cyanide/Fortnite/Profiles.h`. Right now that's 34.30 and 34.40. Other builds go through the normal Dumper-7 finders.

## Usage

1. Start the game and get to the lobby. Dumping inside a match loads more items, so `Content/` gets more detail.
2. Inject `Cyanide.dll` with any DLL injector.
3. A console opens and runs through the steps. Wait for the `Summary` table.
4. Press **F6** to unload. The game keeps running.

Don't close the console window to stop it. Use F6.

The output goes to `C:/Dumper-7/<game version>/`. The previous dump gets moved to `<game version>_OLD`. Settings (output path, start delay, dump key, auto unload, log path) live in `C:/Dumper-7/Dumper-7.ini`; see [docs/Dumper-7.md](docs/Dumper-7.md#config-file).

## What it dumps

| Output | What it is |
|---|---|
| `CppSDK/` | C++ SDK. On encrypted builds it includes the decrypt helpers. `Offsets.h` has the game offsets |
| `Mappings/*.usmap` | Mappings for FModel / CUE4Parse |
| `IDAMappings/*.idmap` | Type mappings for IDA |
| `Dumpspace/` | JSON for Dumpspace |
| `GObjects-Dump.txt` | Every object that was alive when the dump ran |
| `GameOffsets.txt / .json` | Engine and game server offsets (ProcessEvent, StaticFindObject, InitListen, ...) |
| `NativeFunctions.txt / .json`, `IDA_NameNatives.py` | The native function behind each UFunction, plus an IDA script that names them |
| `SdkCheck.txt` | Self-check of the dumped layout (sizes, offsets, flags) |
| `Content/` | Items by category (weapons, cosmetics, quests, ...) and playlists with their stats |
| `Cyanide.log` | The console log of the run |

Every run is also logged to `C:/Dumper-7/Cyanide-Logs/`. If a step crashes, it's logged and skipped, and the rest of the dump keeps going.

## Building

Needs Visual Studio 2022 with **Desktop development with C++**.

- Open `Cyanide.sln`, pick `Release | x64`, then build.
- Or from a Developer Command Prompt:
  ```
  msbuild Dumper\Dumper.vcxproj /p:Configuration=Release /p:Platform=x64
  ```

The DLL ends up at `Dumper/x64/Release/Cyanide.dll`. For CMake, see [docs/UsingCMake.md](docs/UsingCMake.md).

## Layout

- `Dumper/Engine`, `Dumper/Generator`, `Dumper/Platform`, `Dumper/Utils`: the Dumper-7 core, kept close to upstream so its fixes merge cleanly
- `Dumper/Cyanide`: everything Cyanide adds (Fortnite profiles and crypto, self-check, natives, game offsets, content dump, logging)
- `docs/`: the upstream Dumper-7 docs ([using the SDK](docs/UsingTheSDK.md), [CMake](docs/UsingCMake.md), [xmake](docs/Xmake.md))

## Credits

- [Encryqed/Dumper-7](https://github.com/Encryqed/Dumper-7), the dumper this is built on
