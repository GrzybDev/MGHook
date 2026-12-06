#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

namespace mghook
{
	/// How a region stores its strings, which is how translations are written into it.
	enum class Encoding
	{
		/// Shown byte for byte: UTF-8, or the 8-bit text of a font that only has the game's own characters.
		Bytes,
		/// Text in the system's ANSI code page, which the Windows functions ending in A take.
		Ansi,
		/// UTF-16, as resources hold it.
		Utf16,
	};

	/// A block of NUL-terminated strings in the executable that the game shows as they are.
	struct StringRegion
	{
		/// Names the region in the log and is the context of its messages and character map in MGHook.mo.
		std::string_view name;
		std::uint32_t rva;
		std::uint32_t size;
		Encoding encoding = Encoding::Bytes;
	};

	/// A release of the game the hook patches.
	struct Game
	{
		/// The file name of the release's executable, which tells the game from other programs that load the hook.
		std::wstring_view executable;
		/// The header timestamp of the build the regions were taken from.
		std::uint32_t build;
		std::span<const StringRegion> regions;
		/// Whether the executable carries the TNOF font the engine draws its UTF-8 text with.
		bool hasBuiltInFont;
	};

	/// The string regions of METAL GEAR.exe 2.0.2.0 (Steam): the first three come from Metal Gear Solid 3, whose
	/// 8-bit text uses lowercase letters and some symbols for accented capitals; the messages are UTF-8 and drawn with
	/// the TNOF font.
	inline constexpr std::array kSteamRegions{
		StringRegion{.name = "difficulty", .rva = 0x14A6E8, .size = 0x130},
		StringRegion{.name = "save_labels", .rva = 0x14D248, .size = 0x61},
		StringRegion{.name = "menus", .rva = 0x1502A0, .size = 0x50CA},
		StringRegion{.name = "messages", .rva = 0x155E40, .size = 0x124F},
	};

	/// The string regions of the GOG MetalGear.exe: the strings of its save and load dialog and its error messages,
	/// which go to Windows as ANSI text, and the Cancel button of the dialog's template, whose other strings run into
	/// the binary fields before them or are replaced when the dialog opens.
	inline constexpr std::array kGogRegions{
		StringRegion{.name = "save_dialog", .rva = 0x44C84, .size = 0xAC, .encoding = Encoding::Ansi},
		StringRegion{.name = "errors", .rva = 0x44D94, .size = 0x64, .encoding = Encoding::Ansi},
		StringRegion{.name = "dialog", .rva = 0x662B4, .size = 0xE, .encoding = Encoding::Utf16},
	};

	/// The releases the hook knows.
	inline constexpr std::array kGames{
		Game{.executable = L"METAL GEAR.exe", .build = 0x68EC6F77, .regions = kSteamRegions, .hasBuiltInFont = true},
		Game{.executable = L"MetalGear.exe", .build = 0x5F7618FA, .regions = kGogRegions, .hasBuiltInFont = false},
	};
}
