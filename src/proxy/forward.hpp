#pragma once

#include <filesystem>
#include <string>

#include <windows.h>

namespace mghook::proxy
{
	/// Loads the system's copy of the library this one stands in for.
	/// @param name The library's file name.
	/// @return The library, or null when it cannot be loaded.
	inline HMODULE loadSystemLibrary(const wchar_t* name)
	{
		std::wstring folder(MAX_PATH, L'\0');
		const UINT length = GetSystemDirectoryW(folder.data(), static_cast<UINT>(folder.size()));
		// Without the system folder the name alone would find this library again.
		if (length == 0 || length >= folder.size())
			return nullptr;

		folder.resize(length);
		return LoadLibraryW((std::filesystem::path(folder) / name).c_str());
	}

	/// Passes a call on to the function of the same name in the system's library, looked up on the first call.
	/// Export only keys the template: each forwarded function gets its own instantiation, so its own cached address.
	/// @param name The function's name.
	/// @param args The call's arguments.
	template <HMODULE (*SystemLibrary)(), auto Export, typename... Args>
	HRESULT forward(const char* name, Args... args)
	{
		static const auto function = [name]() -> decltype(Export)
		{
			const HMODULE library = SystemLibrary();
			return library ? reinterpret_cast<decltype(Export)>(GetProcAddress(library, name)) : nullptr;
		}();
		return function ? function(args...) : HRESULT_FROM_WIN32(ERROR_PROC_NOT_FOUND);
	}
}
