#include <cstring>
#include <string>

#include <gtest/gtest.h>
#include <windows.h>

#include "text/translation.hpp"

namespace mghook::test
{
	namespace
	{
		// Laid out like the game's regions: each string padded with zeros to the next multiple of four bytes.
		constexpr char kLayout[] = "OK\0\0SAVE\0\0\0\0DATA LOAD\0\0\0ORPHAN\0\0OK\0\0";

		std::string_view at(const std::span<const std::byte> bytes, const std::size_t offset)
		{
			return reinterpret_cast<const char*>(bytes.data() + offset);
		}

		TextResult translateAlone(std::span<std::byte> bytes, const Encoding encoding, const Messages& messages)
		{
			const MappedRegion region{.name = "dialog", .bytes = bytes, .encoding = encoding, .charMap = {}};
			const TextPlan plan = planTranslation(std::span(&region, 1), Catalog{{"", messages}});
			return applyTranslation(plan.patches, {});
		}
	}

	// A region in plain memory with a pointer table, the way the game reaches its strings.
	class TranslationTest : public testing::Test
	{
	protected:
		TranslationTest() : memory_(sizeof(kLayout) - 1)
		{
			std::memcpy(memory_.data(), kLayout, memory_.size());
			table_ = {address(0), address(4), address(4)};
			for (std::uintptr_t& entry : table_)
				pointers_.push_back(&entry);
		}

		std::uintptr_t address(const std::size_t offset)
		{
			return reinterpret_cast<std::uintptr_t>(memory_.data() + offset);
		}

		TextResult translate(Catalog catalog, const Messages& charMap = {})
		{
			std::vector<std::string> problems;
			const MappedRegion region{.name = "menus", .bytes = memory_, .charMap = CharMap::fromMessages(charMap, problems)};
			// Kept, since the plan names the catalog's messages it found nowhere.
			catalog_ = std::move(catalog);
			plan_ = planTranslation(std::span(&region, 1), catalog_);
			return applyTranslation(plan_.patches, pointers_);
		}

		std::vector<std::byte> memory_;
		std::vector<std::uintptr_t> table_;
		std::vector<std::uintptr_t*> pointers_;
		Catalog catalog_;
		TextPlan plan_;
	};

	TEST_F(TranslationTest, WritesATranslationThatFitsOverEveryCopyOfItsOriginal)
	{
		const TextResult result = translate({{"", {{"OK", "YES"}, {"DATA LOAD", "READ DATA"}}}});

		EXPECT_EQ(result.inPlace, 3u);
		EXPECT_EQ(at(memory_, 0), "YES");
		EXPECT_EQ(at(memory_, 12), "READ DATA");
		EXPECT_EQ(at(memory_, 32), "YES");
		EXPECT_EQ(table_[0], address(0));
	}

	TEST_F(TranslationTest, MovesALongerTranslationAndTurnsEveryPointerToIt)
	{
		const TextResult result = translate({{"", {{"SAVE", "SAVE THE GAME"}}}});

		EXPECT_EQ(result.moved, 1u);
		EXPECT_EQ(result.redirectedPointers, 2u);
		EXPECT_EQ(reinterpret_cast<const char*>(table_[1]), std::string_view("SAVE THE GAME"));
		EXPECT_EQ(table_[2], table_[1]);
		EXPECT_EQ(at(memory_, 4), "SAVE");
	}

	TEST_F(TranslationTest, EncodesTranslationsWithTheRegionsCharacterMap)
	{
		translate({{"", {{"SAVE", "SAVE THE GAMÉ"}}}}, {{"É", "E"}});

		EXPECT_EQ(reinterpret_cast<const char*>(table_[1]), std::string_view("SAVE THE GAME"));
	}

	TEST_F(TranslationTest, PrefersTheRegionsOwnMessagesAndLeavesOtherContextsOut)
	{
		translate({{"", {{"OK", "YES"}}}, {"menus", {{"OK", "FIN"}, {"MISSING", "X"}}}, {"other", {{"SAVE", "X"}}}});

		EXPECT_EQ(at(memory_, 0), "FIN");
		EXPECT_EQ(at(memory_, 4), "SAVE");
		ASSERT_EQ(plan_.unmatched.size(), 1u);
		EXPECT_EQ(plan_.unmatched[0].context, "menus");
		EXPECT_EQ(plan_.unmatched[0].original, "MISSING");
	}

	TEST_F(TranslationTest, MatchesWholeStringsOnly)
	{
		const TextResult result = translate({{"", {{"AVE", "X"}, {"OK ", "X"}, {"MISSING", "X"}, {"OK", "YES"}}}});

		EXPECT_EQ(plan_.unmatched.size(), 3u);
		EXPECT_EQ(result.inPlace, 2u);
	}

	TEST_F(TranslationTest, LeavesALongerTranslationNothingPointsAtUntranslated)
	{
		const TextResult result = translate({{"", {{"ORPHAN", "A LONGER ORPHAN"}}}});

		EXPECT_EQ(result.moved, 0u);
		ASSERT_EQ(result.stranded.size(), 1u);
		EXPECT_EQ(result.stranded[0], "ORPHAN");
		EXPECT_EQ(at(memory_, 24), "ORPHAN");
	}

	TEST(AnsiTranslation, WritesTheSystemCodePageWhereUtf8WouldNotFit)
	{
		// The translation takes 12 bytes in UTF-8 and so fits the 12-byte room only as one byte a character.
		char text[] = "Load Game\0\0";
		const TextResult result = translateAlone(std::as_writable_bytes(std::span(text)), Encoding::Ansi,
		                                         {{"Load Game", "Wczytaj grę"}});

		wchar_t written[16]{};
		MultiByteToWideChar(CP_ACP, 0, text, -1, written, 16);
		EXPECT_EQ(result.inPlace, 1u);
		// Without ę in the code page, Windows writes its closest letter.
		EXPECT_TRUE(std::wstring_view(written) == L"Wczytaj grę" || std::wstring_view(written) == L"Wczytaj gre");
	}

	TEST(Utf16Translation, KeepsTheFieldsAfterAString)
	{
		// As in a dialog template: a string, then a zero field and another, which no translation may take.
		wchar_t text[] = L"Yes\0Cancel\0\0\x0007";
		const TextResult result = translateAlone(std::as_writable_bytes(std::span(text)), Encoding::Utf16,
		                                         {{"Yes", "Tak"}, {"Cancel", "Zamknij"}});

		EXPECT_EQ(result.inPlace, 1u);
		EXPECT_EQ(result.stranded, std::vector<std::string>{"Cancel"});
		EXPECT_EQ(std::wstring_view(text, std::size(text)), std::wstring_view(L"Tak\0Cancel\0\0\x0007", std::size(text)));
	}
}
