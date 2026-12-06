#include <filesystem>
#include <format>

#include <gtest/gtest.h>
#include <windows.h>

#include "font/font_replacement.hpp"
#include "font/gzip.hpp"
#include "game/games.hpp"
#include "game/image.hpp"
#include "text/translation.hpp"
#include "util/files.hpp"

namespace mghook::test
{
	namespace
	{
		struct Sample
		{
			std::string_view region;
			std::string_view text;
			bool reachedThroughPointers = true;
		};

		constexpr Sample kSteamSamples[] = {
			{"difficulty", "VERY EASY"}, {"difficulty", "EXTREMO EUROPEO"}, {"save_labels", "CLEAR DATA"},
			{"save_labels", "PARTIDA SUPERADA"}, {"menus", "DATA LOAD"}, {"menus", "PUNTO PARA CARGAR"},
			{"messages", "No data present on storage device."},
		};

		constexpr Sample kGogSamples[] = {
			{"save_dialog", "Load Game"}, {"save_dialog", "[Savegame: %d] -------------------------------"},
			{"errors", "Creating device failed"}, {"dialog", "Cancel", false},
		};
	}

	// Checks what the hook knows about a game against the real executable that MGHOOK_GAME_EXE names: METAL GEAR.exe of
	// the Steam release for the 64-bit tests, MetalGear.exe of the GOG release for the 32-bit ones.
	class GameTest : public testing::Test
	{
	protected:
		static void SetUpTestSuite()
		{
			path_.resize(GetEnvironmentVariableW(L"MGHOOK_GAME_EXE", nullptr, 0));
			if (path_.empty())
				return;

			path_.resize(GetEnvironmentVariableW(L"MGHOOK_GAME_EXE", path_.data(), static_cast<DWORD>(path_.size())));
			// The loader maps and relocates the image without running any of it or loading what it imports.
			module_ = LoadLibraryExW(path_.c_str(), nullptr, DONT_RESOLVE_DLL_REFERENCES);
			const std::wstring executable = std::filesystem::path(path_).filename().wstring();
			const auto known = std::ranges::find_if(kGames, [&](const Game& game)
			{
				return _wcsicmp(game.executable.data(), executable.c_str()) == 0;
			});
			game_ = known != kGames.end() ? &*known : nullptr;
		}

		static void TearDownTestSuite()
		{
			if (module_)
				FreeLibrary(module_);
		}

		void SetUp() override
		{
			if (path_.empty())
				GTEST_SKIP() << "Set MGHOOK_GAME_EXE to the game's executable to check the hook against the game";
			ASSERT_NE(module_, nullptr) << "MGHOOK_GAME_EXE names no executable of this bitness that can be loaded";
			ASSERT_NE(game_, nullptr) << "MGHOOK_GAME_EXE names no executable the hook knows";
		}

		inline static std::wstring path_;
		inline static HMODULE module_ = nullptr;
		inline static const Game* game_ = nullptr;
	};

	TEST_F(GameTest, IsTheBuildTheRegionsWereTakenFrom)
	{
		EXPECT_EQ(ModuleImage(module_).timestamp(), game_->build);
	}

	TEST_F(GameTest, RegionsHoldWholeStringsTheGameReaches)
	{
		const ModuleImage image(module_);
		const std::span<const Sample> samples = game_ == &kGames.front() ? std::span<const Sample>(kSteamSamples) : kGogSamples;

		std::vector<std::uintptr_t> targets;
		for (std::uintptr_t* slot : image.relocatedPointers())
			targets.push_back(*slot);

		for (const Sample& sample : samples)
		{
			const StringRegion& known = *std::ranges::find(game_->regions, sample.region, &StringRegion::name);
			const std::span<std::byte> bytes = image.at(known.rva, known.size);
			EXPECT_EQ(image.at(known.rva - 1, 1)[0], std::byte{0}) << sample.region;
			EXPECT_EQ(bytes.back(), std::byte{0}) << sample.region;

			const MappedRegion region{.name = known.name, .bytes = bytes, .encoding = known.encoding, .charMap = {}};
			const TextPlan plan = planTranslation(std::span(&region, 1), Catalog{{"", {{std::string(sample.text), "X"}}}});
			ASSERT_EQ(plan.patches.size(), 1u) << sample.text;
			const bool reached = std::ranges::find(targets, reinterpret_cast<std::uintptr_t>(plan.patches[0].room.data())) !=
			                     targets.end();
			EXPECT_EQ(reached, sample.reachedThroughPointers) << sample.text;
		}
	}

	TEST_F(GameTest, CarriesItsFontAsAGzippedTnofFont)
	{
		if (!game_->hasBuiltInFont)
			GTEST_SKIP() << "This release has no built-in font";
		const ModuleImage image(module_);
		const std::optional<BuiltInFont> font = findBuiltInFont(image.section(".data"));

		ASSERT_TRUE(font);
		EXPECT_TRUE(font->content.starts_with("TNOF"));
		EXPECT_EQ(gzipSizeField(font->member), font->content.size());
	}

	TEST_F(GameTest, ExportsItsFontOnlyWhereThereIsNoFile)
	{
		if (!game_->hasBuiltInFont)
			GTEST_SKIP() << "This release has no built-in font";
		const ModuleImage image(module_);
		const std::optional<BuiltInFont> builtIn = findBuiltInFont(image.section(".data"));
		ASSERT_TRUE(builtIn);
		const std::filesystem::path folder =
			std::filesystem::temp_directory_path() / std::format("MGHook.Tests.{}", GetCurrentProcessId());
		const std::filesystem::path file = folder / "MGS_Font_nht.raw";
		std::filesystem::remove_all(folder);

		replaceFont(image, file, true);
		const std::optional<std::string> exported = readFile(file);
		// Compared as a whole, since a failed comparison of two 3 MB fonts would print them both.
		EXPECT_TRUE(exported && *exported == builtIn->content);

		// No TNOF font, so that the hook leaves the shared game image unpatched.
		writeFile(file, "an edited font");
		replaceFont(image, file, true);
		EXPECT_EQ(readFile(file), "an edited font");
		EXPECT_EQ(gzipSizeField(builtIn->member), builtIn->content.size());

		std::filesystem::remove_all(folder);
	}

	TEST_F(GameTest, ImportsUncompressGzipFromEngine)
	{
		if (!game_->hasBuiltInFont)
			GTEST_SKIP() << "This release has no built-in font";
		EXPECT_NE(ModuleImage(module_).importSlot("Engine.dll", kUncompressGzipImport), nullptr);
	}
}
