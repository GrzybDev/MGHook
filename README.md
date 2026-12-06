# MGHook

Hook for Metal Gear & Metal Gear 2: Solid Snake (Master Collection) and the GOG release of Metal Gear that translates the strings built into the game's executable and replaces the font the Master Collection draws its UTF-8 text with.

Table of Contents
-----------------
- [Game Info](#game-info)
- [Legal notes](#legal-notes)
- [Features](#features)
- [Build Requirements](#build-requirements)
- [Compiling](#compiling)
- [Installing](#installing)
- [Configuration](#configuration)
- [Usage](#usage)
- [Credits](#credits)

Game Info
---------
![METAL GEAR & METAL GEAR 2: Solid Snake](https://shared.fastly.steamstatic.com/store_item_assets/steam/apps/2131680/library_600x900.jpg "METAL GEAR & METAL GEAR 2: Solid Snake")

|         Type | Value                                                                   |
|-------------:|:------------------------------------------------------------------------|
| Developer(s) | Konami                                                                  |
| Publisher(s) | Konami                                                                  |
|  Director(s) | Hideo Kojima (original games)                                           |
|  Producer(s) | Noriaki Okamura (Master Collection)                                     |
|       Engine | Proprietary                                                             |
|  Platform(s) | Windows, PlayStation 4, PlayStation 5, Xbox Series X/S, Nintendo Switch |
|     Genre(s) | Action-adventure, stealth                                               |
|      Mode(s) | Single-player                                                           |

Legal notes
-----------

- The project contains no original assets from the game.
- To use this project you need to have an original copy of the game (bought from [Steam](https://store.steampowered.com/app/2131680/METAL_GEAR__METAL_GEAR_2_Solid_Snake/) or [GOG](https://www.gog.com/en/game/metal_gear)), the project doesn't make piracy easier and doesn't break any of the DRM included in-game.
- The project is not affiliated with or endorsed by Konami.

Features
--------

- Translation of the strings `METAL GEAR.exe` of the Steam release carries (save and load messages, menu labels, difficulty names) and those of `MetalGear.exe` of the GOG release (its save and load dialog and its error messages), including translations longer than the original
- All translations and character maps in one gettext catalog, `MGHook.mo`, which any gettext tool can write
- A `.po` file of every string to translate, written when there is no catalog yet
- Replacement of the font the Steam release draws UTF-8 text with, of any size, so that letters the game lacks (such as Polish ones) can be added
- Character maps per string region, for the regions drawn with fonts that only have the game's own characters
- Leaves the game's files unchanged: the executable is patched in memory when the game starts
- Optional log to a console and to a file

Build Requirements
------------------

- Visual Studio 2026

### Libraries (installed by vcpkg):
- zlib
- GoogleTest (unit tests)

Compiling
---------

See the [shared build workflows](https://github.com/GrzybDev/actions/tree/v1/.github/workflows) `cpp-checks.yml` and `cpp-dll.yml`, which CI and the release build run, for more detailed steps

1. [Integrate vcpkg with Visual Studio](https://learn.microsoft.com/vcpkg/commands/integrate)
2. Build the solution `MGHook.slnx` in Visual Studio: x64 Release for the Steam release, x86 Release for the GOG release
3. Run `x64\Release\MGHook.Tests.exe` and `Release\MGHook.Tests.exe` to run the unit tests; set `MGHOOK_GAME_EXE` to the path of `METAL GEAR.exe` (for the x64 tests) or `MetalGear.exe` (for the x86 tests) to also check what the hook knows about the game against your copy

The hook is `x64\Release\MFReadWrite.dll` for the Steam release and `Release\dsound.dll` for the GOG release.

Installing
----------

1. Copy the hook of your release, either from the latest build in [GitHub Releases](https://github.com/GrzybDev/MGHook/releases) or from the build folder if you compiled it yourself, to the game folder:
   - Steam: `MFReadWrite.dll`, next to `METAL GEAR.exe`; the game loads it instead of the system's `MFReadWrite.dll`, to which the hook passes the game's calls
   - GOG: `dsound.dll`, next to `MetalGear.exe`; the game loads it instead of the system's `dsound.dll`, to which the hook passes the game's calls
2. Put the files described in [Configuration](#configuration) next to it

To uninstall, delete `MFReadWrite.dll` or `dsound.dll`. Other programs that load the library, such as the launcher of the Steam release, are left alone.

Configuration
-------------

All files are optional and are read from the folder of the hook. `MGHook.ini` is UTF-8, with or without a byte order mark.

### MGHook.ini

| Key           | Description                                                                                                   | Allowed values | Default |
|:-------------:|:--------------------------------------------------------------------------------------------------------------|:--------------:|:-------:|
| `Log.Console` | Show the hook's log in a console window                                                                       | 0 or 1         | 0       |
| `Log.File`    | Save the hook's log to `MGHook.log`                                                                           | 0 or 1         | 0       |
| `Font.Export` | When there is no replacement font, save the game's own font to `EngineSupport\Fonts\MGS_Font_nht.raw` to edit (Steam only) | 0 or 1         | 0       |

```ini
[Log]
File=1
```

### MGHook.mo

A gettext catalog (`.mo`) holds the translations and the character maps. Write it as a `.po` file and compile it with `msgfmt -o MGHook.mo <file>.po` or any other gettext tool.

When there is no `MGHook.mo`, the game starts untranslated and the hook writes `MGHook.po` with every string of the [regions](#string-regions) under its context and an empty translation, ready to translate. An existing `MGHook.po` is never overwritten; delete it to write a fresh one. The regions also hold strings the game does not show, such as the file mode `wb`; leave their translations empty, and gettext leaves them out of the catalog.

Each message's original is a whole string of the game as it reads in UTF-8, and its context (`msgctxt`) names the [region](#string-regions) it applies to; a message without a context applies to every region, and a region's own message wins over it.

```po
msgctxt "messages"
msgid "Save Successful"
msgstr "Zapisano pomyślnie"

msgctxt "save_dialog"
msgid "Save Game [Gametime: %02d:%02d:%02d]"
msgstr "Zapisz grę [Czas gry: %02d:%02d:%02d]"
```

A translation that fits in the original's place is written there; a longer one is kept elsewhere and every pointer to the original is turned to it (when nothing points at the original, it stays as it is and the log says so). The log lists each translated string, each message whose original it did not find in its regions, and each context that names no region.

### String regions

The hook knows these regions of `METAL GEAR.exe` 2.0.2.0 (Steam) and the GOG `MetalGear.exe`; with any other build it leaves the strings alone and says so in the log.

| Release | Region        | Holds                                                          | Encoding                                                                   |
|:--------|:--------------|:---------------------------------------------------------------|:---------------------------------------------------------------------------|
| Steam   | `difficulty`  | Difficulty names (`VERY EASY` … `EXTREMO EUROPEO`)             | 8-bit text: lowercase letters and some symbols stand for accented capitals |
| Steam   | `save_labels` | Save labels (`CLEAR DATA`, `ORIGINAL`, …)                      | The same 8-bit text                                                        |
| Steam   | `menus`       | Menu labels and screen titles (`DATA LOAD`, `OK`, `CANCEL`, …) | The same 8-bit text                                                        |
| Steam   | `messages`    | Save, load and storage messages in six languages               | UTF-8: headers in the layout font, other texts in the [font](#font)        |
| GOG     | `save_dialog` | The save and load dialog (`Load Game`, `[Savegame: %d] …`)     | The system's ANSI code page                                                |
| GOG     | `errors`      | The errors shown when the graphics cannot start                | The system's ANSI code page                                                |
| GOG     | `dialog`      | The Cancel button of the save and load dialog                  | UTF-16                                                                     |

The headers among the Steam `messages`, such as `Checking storage device`, are drawn with the layout font, `Misc\LayoutFont\_win\layoutfont.ctxr`: a grid of ASCII and some Latin-1 letters, which draws any other character as the one with the same lowest byte (`ś`, U+015B, as `[`). To show other letters there, draw them in the cells of Latin-1 letters the game's texts do not use, map them to those letters with `charmap/messages`, and give the [font](#font), which draws the region's other texts, the same letters at those codes.

The GOG game tells an empty save slot by its `---` and fills in the numbers where the `%d` and `%02d` are, so translations keep both. Letters the system's code page lacks are written as their closest ones, such as `e` for `ę`.

### Character maps

Character maps replace characters a font lacks with codes it has, after the translation is read. They are messages of `MGHook.mo` too: the original is a single character and the translation what replaces it. The context `charmap` applies to every region and `charmap/<region>` (such as `charmap/menus`) to one region, overriding `charmap` for the characters it maps. Each character is replaced once, so a replacement is never mapped again.

```po
# The 8-bit font of the menus draws Ó for a lowercase p
msgctxt "charmap/menus"
msgid "Ó"
msgstr "p"
```

### Font

In the Steam release, `EngineSupport\Fonts\MGS_Font_nht.raw` replaces the TNOF font built into `METAL GEAR.exe`, which the engine draws UTF-8 text with (the `messages` region, among others). It may be larger than the original. Set `Font.Export=1` and start the game once to get the original, then edit it with [MGTools](https://github.com/GrzybDev/MGTools) (`mgtools tnof export` and `mgtools tnof import`).

Usage
-----

1. Install the hook as described in [Installing](#installing)
2. Add the translations, character maps and font you need (see [Configuration](#configuration))
3. Start the game from Steam or GOG Galaxy as usual

When the game starts, before any of its code runs, the hook:
1. In the Steam release, points the game's call that unpacks its built-in font at the replacement and tells the game how large it is
2. Writes each translation over its original, or elsewhere with every pointer to the original turned to it
3. Leaves everything else to the game; its Media Foundation calls (Steam) or DirectSound calls (GOG) go on to the system's library

Credits
-------

- [GrzybDev](https://grzyb.dev)

Special thanks to:
- Konami (for making the game)
- Hideo Kojima (for creating the Metal Gear series)
