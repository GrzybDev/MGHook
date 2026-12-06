#pragma once

#include <cstddef>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "text/catalog.hpp"

namespace mghook
{
	/// The catalog context of the character map for every region; charmap/<region> holds one region's.
	inline constexpr std::string_view kCharMapContext = "charmap";

	/// Tells whether a catalog context holds a character map rather than translations.
	/// @param context The context.
	[[nodiscard]] constexpr bool isCharMapContext(const std::string_view context)
	{
		return context.starts_with(kCharMapContext) &&
		       (context.size() == kCharMapContext.size() || context[kCharMapContext.size()] == '/');
	}

	/// Replaces characters a font lacks with codes it has.
	class CharMap
	{
	public:
		/// Builds a map from the messages of a character map context.
		/// @param messages Messages whose original is one UTF-8 character and whose translation replaces it.
		/// @param problems Gets a note on each message whose original is not one character.
		static CharMap fromMessages(const Messages& messages, std::vector<std::string>& problems);

		/// Returns a map holding this map's entries and those of the fallback this map does not override.
		/// @param fallback The map to fall back on.
		[[nodiscard]] CharMap over(const CharMap& fallback) const;

		/// Replaces every mapped character of a text in one pass, so a replacement is never mapped again.
		/// @param text UTF-8 text, which may hold bytes that are no character.
		[[nodiscard]] std::string apply(std::string_view text) const;

		/// Counts the characters the map replaces.
		[[nodiscard]] std::size_t size() const noexcept;

	private:
		std::unordered_map<std::string, std::string> replacements_;
	};
}
