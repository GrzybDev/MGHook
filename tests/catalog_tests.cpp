#include <algorithm>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "text/catalog.hpp"

namespace mghook::test
{
	namespace
	{
		using Message = std::pair<std::string_view, std::string_view>;

		void appendWord(std::string& bytes, const std::size_t value)
		{
			const auto word = static_cast<std::uint32_t>(value);
			bytes.append(reinterpret_cast<const char*>(&word), sizeof(word));
		}

		// Laid out as msgfmt lays a catalog out: the header, the two tables of lengths and offsets, then the strings.
		std::string catalogFile(const std::vector<Message>& messages)
		{
			constexpr std::size_t kHeaderSize = 28;
			const std::size_t tableSize = messages.size() * 8;
			std::string file;
			for (const std::size_t word : {std::size_t{0x950412DE}, std::size_t{0}, messages.size(), kHeaderSize,
			                               kHeaderSize + tableSize, std::size_t{0}, std::size_t{0}})
				appendWord(file, word);

			std::string strings;
			std::size_t offset = kHeaderSize + 2 * tableSize;
			for (const bool original : {true, false})
			{
				for (const auto& [key, value] : messages)
				{
					const std::string_view text = original ? key : value;
					appendWord(file, text.size());
					appendWord(file, offset);
					strings.append(text).push_back('\0');
					offset += text.size() + 1;
				}
			}

			return file + strings;
		}
	}

	TEST(Catalog, ReadsMessagesByContextWithoutTheHeader)
	{
		const Catalog catalog = parseCatalog(catalogFile({
			{"", "Content-Type: text/plain; charset=UTF-8\n"},
			{"OK", "TAK"},
			{"menus\x04OK", "DOBRZE"},
			{"charmap\x04\xC4\x84", "A"},
		}));

		ASSERT_EQ(catalog.size(), 3u);
		EXPECT_EQ(catalog.at(""), (Messages{{"OK", "TAK"}}));
		EXPECT_EQ(catalog.at("menus"), (Messages{{"OK", "DOBRZE"}}));
		EXPECT_EQ(catalog.at("charmap"), (Messages{{"\xC4\x84", "A"}}));
	}

	TEST(Catalog, WritesATemplateWithEachOriginalOnceAndEscaped)
	{
		const std::vector<Original> originals = {
			{"menus", "OK"}, {"messages", "Save \"here\"?\nC:\\Saves"}, {"menus", "OK"}, {"messages", "OK"},
		};

		EXPECT_EQ(formatTemplate(originals),
		          "msgid \"\"\nmsgstr \"\"\n\"Content-Type: text/plain; charset=UTF-8\\n\"\n"
		          "\nmsgctxt \"menus\"\nmsgid \"OK\"\nmsgstr \"\"\n"
		          "\nmsgctxt \"messages\"\nmsgid \"Save \\\"here\\\"?\\nC:\\\\Saves\"\nmsgstr \"\"\n"
		          "\nmsgctxt \"messages\"\nmsgid \"OK\"\nmsgstr \"\"\n");
	}

	TEST(Catalog, RejectsWhatIsNoWholeLittleEndianCatalog)
	{
		const std::string file = catalogFile({{"OK", "TAK"}});
		std::string bigEndian = file;
		std::ranges::reverse(bigEndian.begin(), bigEndian.begin() + 4);
		std::string outside = file;
		outside[36] = '\x7F';

		EXPECT_THROW((void)parseCatalog(bigEndian), std::runtime_error);
		EXPECT_THROW((void)parseCatalog(file.substr(0, 20)), std::runtime_error);
		EXPECT_THROW((void)parseCatalog(outside), std::runtime_error);
	}
}
