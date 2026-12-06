#include "pch.hpp"
#include "translation.hpp"

#include "game/image.hpp"

namespace mghook
{
	namespace
	{
		// The room passed on is the string with its terminator and padding; a string the region cuts off is left out.
		template <typename Visit>
		void forEachString(const std::span<std::byte> bytes, Visit visit)
		{
			const auto isZero = [](const std::byte value) { return value == std::byte{0}; };
			auto start = std::find_if_not(bytes.begin(), bytes.end(), isZero);
			while (start != bytes.end())
			{
				const auto terminator = std::find_if(start, bytes.end(), isZero);
				if (terminator == bytes.end())
					return;

				const auto next = std::find_if_not(terminator, bytes.end(), isZero);
				visit(std::span(start, next), std::string(reinterpret_cast<const char*>(&*start),
				                                          static_cast<std::size_t>(terminator - start)));
				start = next;
			}
		}

		const Messages* messagesOf(const Catalog& catalog, const std::string_view context)
		{
			const auto messages = catalog.find(context);
			return messages != catalog.end() ? &messages->second : nullptr;
		}
	}

	TextPlan planTranslation(const std::span<const MappedRegion> regions, const Catalog& catalog)
	{
		TextPlan plan;
		std::unordered_set<const std::string*> matched;
		const Messages* common = messagesOf(catalog, "");
		for (const MappedRegion& region : regions)
		{
			const Messages* own = messagesOf(catalog, region.name);
			forEachString(region.bytes, [&](const std::span<std::byte> room, std::string original)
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
				                        .encoded = region.charMap.apply(*translation)});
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
			movedSize += patch.encoded.size() + 1;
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

			storage += patch->encoded.size() + 1;
			result.redirectedPointers += references.size();
			++result.moved;
		}

		return result;
	}
}
