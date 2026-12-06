#include "pch.hpp"
#include "catalog.hpp"

namespace mghook
{
	namespace
	{
		constexpr std::uint32_t kMagic = 0x950412DE;
		// gettext joins a message's context and original with this byte.
		constexpr char kContextEnd = '\x04';
	}

	Catalog parseCatalog(const std::string_view content)
	{
		const auto word = [content](const std::size_t offset)
		{
			if (offset > content.size() || content.size() - offset < sizeof(std::uint32_t))
				throw std::runtime_error("the catalog ends early");

			std::uint32_t value;
			std::memcpy(&value, content.data() + offset, sizeof(value));
			return value;
		};
		const auto message = [&](const std::uint32_t table, const std::uint32_t index)
		{
			const std::size_t entry = table + std::size_t{index} * 2 * sizeof(std::uint32_t);
			const std::uint32_t length = word(entry);
			const std::uint32_t offset = word(entry + sizeof(std::uint32_t));
			if (offset > content.size() || length > content.size() - offset)
				throw std::runtime_error("a message lies outside the catalog");

			return content.substr(offset, length);
		};

		if (word(0) != kMagic)
			throw std::runtime_error("the file is no gettext catalog (.mo) in little-endian byte order");

		const std::uint32_t count = word(8);
		const std::uint32_t originals = word(12);
		const std::uint32_t translations = word(16);
		Catalog catalog;
		for (std::uint32_t index = 0; index < count; ++index)
		{
			std::string_view original = message(originals, index);
			if (original.empty())
				continue;

			std::string_view context;
			if (const std::size_t end = original.find(kContextEnd); end != std::string_view::npos)
			{
				context = original.substr(0, end);
				original.remove_prefix(end + 1);
			}

			auto& messages = catalog.try_emplace(std::string(context)).first->second;
			messages.insert_or_assign(std::string(original), std::string(message(translations, index)));
		}

		return catalog;
	}
}
