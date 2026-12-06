#pragma once

#include <functional>
#include <map>
#include <string>
#include <string_view>
#include <unordered_map>

namespace mghook
{
	/// The messages of one context: each original mapped to its translation.
	using Messages = std::unordered_map<std::string, std::string>;

	/// The messages of a gettext catalog by context; those without a context are under the empty one.
	using Catalog = std::map<std::string, Messages, std::less<>>;

	/// Parses a gettext catalog (.mo) as msgfmt writes it, leaving out its header.
	/// @param content The file's bytes.
	/// @throws std::runtime_error when the bytes are no little-endian catalog or a message lies outside them.
	[[nodiscard]] Catalog parseCatalog(std::string_view content);
}
