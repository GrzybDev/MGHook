#include <gtest/gtest.h>

#include "text/char_map.hpp"

namespace mghook::test
{
	namespace
	{
		CharMap charMap(const Messages& messages, std::vector<std::string>* problems = nullptr)
		{
			std::vector<std::string> ignored;
			return CharMap::fromMessages(messages, problems ? *problems : ignored);
		}
	}

	TEST(CharMap, NeverMapsAReplacementAgain)
	{
		EXPECT_EQ(charMap({{"é", "e"}, {"e", "X"}}).apply("ée"), "eX");
	}

	TEST(CharMap, LetsARegionMapOverrideTheCommonOne)
	{
		const CharMap common = charMap({{"é", "e"}, {"ü", "u"}});
		const CharMap region = charMap({{"é", "\x5B"}});

		EXPECT_EQ(region.over(common).apply("éü"), "[u");
	}

	TEST(CharMap, PassesBytesThatAreNoCharacterThrough)
	{
		EXPECT_EQ(charMap({{"é", "e"}}).apply("\xFF\xC3" "é"), "\xFF\xC3" "e");
	}

	TEST(CharMap, SkipsOriginalsThatAreNotOneCharacter)
	{
		std::vector<std::string> problems;
		const CharMap map = charMap({{"ab", "x"}, {"\xFF", "y"}, {"ñ", "n"}}, &problems);

		EXPECT_EQ(problems.size(), 2u);
		EXPECT_EQ(map.size(), 1u);
		EXPECT_EQ(map.apply("abñ\xFF"), "abn\xFF");
	}

	TEST(CharMap, TellsCharacterMapContextsFromRegions)
	{
		EXPECT_TRUE(isCharMapContext("charmap"));
		EXPECT_TRUE(isCharMapContext("charmap/menus"));
		EXPECT_FALSE(isCharMapContext("charmaps"));
		EXPECT_FALSE(isCharMapContext("menus"));
	}
}
