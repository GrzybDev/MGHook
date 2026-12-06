#include "pch.hpp"
#include "hook.hpp"

#include "app/log.hpp"
#include "app/settings.hpp"
#include "font/font_replacement.hpp"
#include "game/games.hpp"
#include "game/image.hpp"
#include "text/catalog.hpp"
#include "text/translation.hpp"
#include "util/files.hpp"
#include "version.hpp"

namespace mghook
{
	namespace
	{
		std::filesystem::path modulePath(const HMODULE module)
		{
			std::wstring path(MAX_PATH, L'\0');
			DWORD length;
			while ((length = GetModuleFileNameW(module, path.data(), static_cast<DWORD>(path.size()))) == path.size())
				path.resize(path.size() * 2);

			path.resize(length);
			return path;
		}

		const Game* findGame(const std::wstring_view executable)
		{
			const auto game = std::ranges::find_if(kGames, [executable](const Game& known)
			{
				return CompareStringOrdinal(executable.data(), static_cast<int>(executable.size()), known.executable.data(),
				                            static_cast<int>(known.executable.size()), TRUE) == CSTR_EQUAL;
			});
			return game != kGames.end() ? &*game : nullptr;
		}

		CharMap loadCharMap(const Catalog& catalog, const std::string_view context)
		{
			const auto messages = catalog.find(context);
			if (messages == catalog.end())
				return {};

			std::vector<std::string> problems;
			CharMap map = CharMap::fromMessages(messages->second, problems);
			for (const std::string& problem : problems)
				log::warning("Character map {}: {}", context, problem);

			log::info("Loaded {} character(s) from the character map {}", map.size(), context);
			return map;
		}

		std::vector<MappedRegion> mapRegions(const ModuleImage& image, const Game& game, const Catalog& catalog)
		{
			const CharMap common = loadCharMap(catalog, kCharMapContext);
			std::vector<MappedRegion> regions;
			for (const StringRegion& region : game.regions)
			{
				const CharMap own = loadCharMap(catalog, std::format("{}/{}", kCharMapContext, region.name));
				regions.push_back({.name = region.name, .bytes = image.at(region.rva, region.size),
				                   .encoding = region.encoding, .charMap = own.over(common)});
			}

			return regions;
		}

		void translateStrings(const ModuleImage& image, const Game& game, const std::filesystem::path& folder)
		{
			if (image.timestamp() != game.build)
			{
				log::error("This build of the game ({:#x}) is not the one the string regions are known for ({:#x}), so the "
				           "strings stay as they are", image.timestamp(), game.build);
				return;
			}

			const std::filesystem::path file = folder / L"MGHook.mo";
			const std::optional<std::string> content = readFile(file);
			if (!content)
			{
				log::info("No {}, so the strings stay as they are", log::pathText(file));
				// A template that is already there may hold translations in progress.
				const std::filesystem::path templateFile = folder / L"MGHook.po";
				if (!std::filesystem::exists(templateFile))
				{
					writeFile(templateFile, formatTemplate(listOriginals(mapRegions(image, game, {}))));
					log::info("Exported the strings to translate to {}", log::pathText(templateFile));
				}
				return;
			}

			const Catalog catalog = parseCatalog(*content);
			for (const std::string& context : catalog | std::views::keys)
			{
				if (!context.empty() && !isCharMapContext(context) &&
				    std::ranges::find(game.regions, context, &StringRegion::name) == game.regions.end())
					log::warning("The context \"{}\" names no string region, so its messages are left out", context);
			}

			const TextPlan plan = planTranslation(mapRegions(image, game, catalog), catalog);
			for (const UnmatchedMessage& message : plan.unmatched)
			{
				log::warning("No string {} reads \"{}\"", message.context.empty() ? "of the regions" :
				             std::format("of the region {}", message.context), message.original);
			}
			for (const TextPatch& patch : plan.patches)
			{
				log::info("{}: \"{}\" becomes \"{}\"{}", patch.region, patch.original, patch.translation,
				          patch.fitsInPlace() ? "" : ", which is longer than the original");
			}

			const TextResult result = applyTranslation(plan.patches, image.relocatedPointers());
			for (const std::string& original : result.stranded)
				log::warning("\"{}\" stays as it is: its translation is longer and nothing points at it", original);

			log::info("Translated {} string(s) in place and moved {}, turning {} pointer(s)", result.inPlace,
			          result.moved, result.redirectedPointers);
		}

		template <typename Part>
		void runPart(const std::string_view name, Part part) noexcept
		{
			try
			{
				part();
			}
			catch (const std::exception& error)
			{
				log::error("{} failed: {}", name, error.what());
			}
		}
	}

	void installHook(const HMODULE library) noexcept
	{
		runPart("The hook", [library]
		{
			// Other programs load this library too, such as the Unity launcher of the Steam release; only the games,
			// known by the name of their executable, get patched.
			const Game* game = findGame(modulePath(nullptr).filename().wstring());
			if (!game)
				return;

			const std::filesystem::path folder = modulePath(library).parent_path();
			const Settings settings = Settings::load(folder / L"MGHook.ini");
			log::open({.console = settings.logToConsole, .file = settings.logToFile ? folder / L"MGHook.log" : std::filesystem::path()});
			log::info("MGHook {} by Marek Grzyb (@GrzybDev), https://github.com/GrzybDev/MGHook", kVersion);

			const ModuleImage image(GetModuleHandleW(nullptr));
			if (game->hasBuiltInFont)
			{
				runPart("Replacing the font", [&]
				{
					replaceFont(image, folder / L"EngineSupport" / L"Fonts" / L"MGS_Font_nht.raw", settings.exportFont);
				});
			}
			runPart("Translating the strings", [&] { translateStrings(image, *game, folder); });
		});
	}
}
