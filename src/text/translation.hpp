#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "text/catalog.hpp"
#include "text/char_map.hpp"

namespace mghook
{
	/// A string region as the game has it in memory, with the character map of the font it is drawn with.
	struct MappedRegion
	{
		std::string_view name;
		std::span<std::byte> bytes;
		CharMap charMap;
	};

	/// A string of a region and the translation that replaces it.
	struct TextPatch
	{
		std::string_view region;
		/// The string with its terminator and the zero padding up to the next string, all of which a translation may fill.
		std::span<std::byte> room;
		/// The original and the translation, for the log.
		std::string original;
		std::string translation;
		/// The translation with the region's character map applied.
		std::string encoded;

		/// Tells whether the translation and its terminator fit where the original is.
		[[nodiscard]] bool fitsInPlace() const
		{
			return encoded.size() < room.size();
		}
	};

	/// A message of the catalog whose original no region it applies to holds.
	struct UnmatchedMessage
	{
		/// The message's context: a region's name, or empty for a message of every region.
		std::string_view context;
		std::string_view original;
	};

	/// The strings translations replace, and the messages whose original is nowhere.
	struct TextPlan
	{
		std::vector<TextPatch> patches;
		std::vector<UnmatchedMessage> unmatched;
	};

	/// What writing the patches did.
	struct TextResult
	{
		std::size_t inPlace = 0;
		std::size_t moved = 0;
		std::size_t redirectedPointers = 0;
		/// Originals too short for their translation that nothing points at, so they stay as they are.
		std::vector<std::string> stranded;
	};

	/// Matches every string of the regions against the catalog: a message of the region's context first, then one
	/// without a context. Messages of other contexts are left out.
	/// @param regions The regions to search.
	/// @param catalog The translations, each original byte for byte as the game has it.
	[[nodiscard]] TextPlan planTranslation(std::span<const MappedRegion> regions, const Catalog& catalog);

	/// Writes each translation over its original when it fits, otherwise into new memory that every pointer to the
	/// original is turned to; the original then stays for anything the pointers do not cover.
	/// @param patches The patches of a plan.
	/// @param pointers Every slot holding an absolute address in the image, which the strings are reached through.
	TextResult applyTranslation(std::span<const TextPatch> patches, std::span<std::uintptr_t* const> pointers);
}
