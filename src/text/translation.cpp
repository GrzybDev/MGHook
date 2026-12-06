#include "pch.hpp"
#include "translation.hpp"

#include "game/image.hpp"

namespace mghook
{
	namespace
	{
		std::wstring toWide(const std::string_view text, const UINT codePage)
		{
			if (text.empty())
				return {};

			const int size = static_cast<int>(text.size());
			std::wstring wide(MultiByteToWideChar(codePage, 0, text.data(), size, nullptr, 0), L'\0');
			MultiByteToWideChar(codePage, 0, text.data(), size, wide.data(), static_cast<int>(wide.size()));
			return wide;
		}

		// Characters the code page lacks become its closest ones, such as letters without their accents.
		std::string toNarrow(const std::wstring_view text, const UINT codePage)
		{
			if (text.empty())
				return {};

			const int size = static_cast<int>(text.size());
			std::string narrow(WideCharToMultiByte(codePage, 0, text.data(), size, nullptr, 0, nullptr, nullptr), '\0');
			WideCharToMultiByte(codePage, 0, text.data(), size, narrow.data(), static_cast<int>(narrow.size()), nullptr,
			                    nullptr);
			return narrow;
		}

		std::size_t unitSize(const Encoding encoding)
		{
			return encoding == Encoding::Utf16 ? sizeof(wchar_t) : 1;
		}

		std::string decode(const std::span<const std::byte> bytes, const Encoding encoding)
		{
			const std::string_view text(reinterpret_cast<const char*>(bytes.data()), bytes.size());
			switch (encoding)
			{
			case Encoding::Ansi:
				return toNarrow(toWide(text, CP_ACP), CP_UTF8);
			case Encoding::Utf16:
				return toNarrow({reinterpret_cast<const wchar_t*>(bytes.data()), bytes.size() / sizeof(wchar_t)}, CP_UTF8);
			default:
				return std::string(text);
			}
		}

		std::string encode(const std::string_view text, const Encoding encoding)
		{
			switch (encoding)
			{
			case Encoding::Ansi:
				return toNarrow(toWide(text, CP_UTF8), CP_ACP);
			case Encoding::Utf16:
			{
				const std::wstring wide = toWide(text, CP_UTF8);
				return {reinterpret_cast<const char*>(wide.data()), wide.size() * sizeof(wchar_t)};
			}
			default:
				return std::string(text);
			}
		}

		// Passes on each string's room and its text in UTF-8; a string the region cuts off is left out. Resources follow
		// a UTF-16 string with fields that may be zero, so there a string has no padding to grow into.
		template <typename Visit>
		void forEachString(const MappedRegion& region, Visit visit)
		{
			const std::size_t unit = unitSize(region.encoding);
			const std::span<std::byte> bytes = region.bytes.first(region.bytes.size() / unit * unit);
			const auto isZero = [&](const std::size_t offset)
			{
				return std::ranges::all_of(bytes.subspan(offset, unit), [](const std::byte value) { return value == std::byte{0}; });
			};
			const auto skipZeros = [&](std::size_t offset)
			{
				while (offset < bytes.size() && isZero(offset))
					offset += unit;
				return offset;
			};

			for (std::size_t start = skipZeros(0); start < bytes.size();)
			{
				std::size_t end = start;
				while (end < bytes.size() && !isZero(end))
					end += unit;
				if (end == bytes.size())
					return;

				const std::size_t next = skipZeros(end);
				const std::size_t roomEnd = region.encoding == Encoding::Utf16 ? end + unit : next;
				visit(bytes.subspan(start, roomEnd - start), decode(bytes.subspan(start, end - start), region.encoding));
				start = next;
			}
		}

		const Messages* messagesOf(const Catalog& catalog, const std::string_view context)
		{
			const auto messages = catalog.find(context);
			return messages != catalog.end() ? &messages->second : nullptr;
		}
	}

	std::vector<Original> listOriginals(const std::span<const MappedRegion> regions)
	{
		std::vector<Original> originals;
		for (const MappedRegion& region : regions)
		{
			forEachString(region, [&](std::span<std::byte>, std::string text)
			{
				originals.push_back({.context = region.name, .text = std::move(text)});
			});
		}

		return originals;
	}

	TextPlan planTranslation(const std::span<const MappedRegion> regions, const Catalog& catalog)
	{
		TextPlan plan;
		std::unordered_set<const std::string*> matched;
		const Messages* common = messagesOf(catalog, "");
		for (const MappedRegion& region : regions)
		{
			const Messages* own = messagesOf(catalog, region.name);
			forEachString(region, [&](const std::span<std::byte> room, std::string original)
			{
				const auto find = [&original](const Messages* messages) -> const std::string*
				{
					if (!messages)
						return nullptr;

					const auto message = messages->find(original);
					return message != messages->end() ? &message->second : nullptr;
				};

				// A message without a context is matched wherever its original is, even where the region's own wins.
				const std::string* ownTranslation = find(own);
				const std::string* commonTranslation = find(common);
				const std::string* translation = ownTranslation ? ownTranslation : commonTranslation;
				if (!translation)
					return;

				matched.insert({ownTranslation, commonTranslation});
				plan.patches.push_back({.region = region.name, .room = room, .original = std::move(original),
				                        .translation = *translation,
				                        .encoded = encode(region.charMap.apply(*translation), region.encoding),
				                        .terminatorSize = unitSize(region.encoding)});
			});
		}

		for (const auto& [context, messages] : catalog)
		{
			const bool applies = context.empty() || std::ranges::find(regions, context, &MappedRegion::name) != regions.end();
			for (const auto& [original, translation] : messages)
			{
				if (applies && !matched.contains(&translation))
					plan.unmatched.push_back({.context = context, .original = original});
			}
		}

		return plan;
	}

	TextResult applyTranslation(const std::span<const TextPatch> patches, const std::span<std::uintptr_t* const> pointers)
	{
		TextResult result;
		std::vector<const TextPatch*> moving;
		std::size_t movedSize = 0;
		for (const TextPatch& patch : patches)
		{
			if (patch.fitsInPlace())
			{
				std::vector<std::byte> room(patch.room.size());
				std::memcpy(room.data(), patch.encoded.data(), patch.encoded.size());
				writeMemory(patch.room.data(), room);
				++result.inPlace;
				continue;
			}

			moving.push_back(&patch);
			movedSize += patch.encoded.size() + patch.terminatorSize;
		}

		if (moving.empty())
			return result;

		std::unordered_map<std::uintptr_t, std::vector<std::uintptr_t*>> pointersTo;
		for (const TextPatch* patch : moving)
			pointersTo.try_emplace(reinterpret_cast<std::uintptr_t>(patch->room.data()));
		for (std::uintptr_t* pointer : pointers)
		{
			if (const auto target = pointersTo.find(*pointer); target != pointersTo.end())
				target->second.push_back(pointer);
		}

		// The game reads these strings for as long as it runs, so they are never freed; zeroed, so each one ends in its
		// terminator.
		char* storage = new char[movedSize]();
		for (const TextPatch* patch : moving)
		{
			const std::vector<std::uintptr_t*>& references = pointersTo[reinterpret_cast<std::uintptr_t>(patch->room.data())];
			if (references.empty())
			{
				result.stranded.push_back(patch->original);
				continue;
			}

			std::memcpy(storage, patch->encoded.data(), patch->encoded.size());
			for (std::uintptr_t* reference : references)
				writeValue(reference, reinterpret_cast<std::uintptr_t>(storage));

			storage += patch->encoded.size() + patch->terminatorSize;
			result.redirectedPointers += references.size();
			++result.moved;
		}

		return result;
	}
}
