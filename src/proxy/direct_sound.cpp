#include "pch.hpp"

#include <mmsystem.h>
#include <dsound.h>

#include "proxy/forward.hpp"

// The GOG release's MetalGear.exe imports nothing from dsound.dll but DirectSoundCreate8, which this library passes on
// to the system's dsound.dll.

namespace
{
	HMODULE systemLibrary()
	{
		// Loaded on the first call rather than in DllMain, where loading a library can deadlock.
		static const HMODULE library = mghook::proxy::loadSystemLibrary(L"dsound.dll");
		return library;
	}
}

HRESULT WINAPI DirectSoundCreate8(LPCGUID device, LPDIRECTSOUND8* directSound, LPUNKNOWN outer)
{
	return mghook::proxy::forward<systemLibrary, &DirectSoundCreate8>(__func__, device, directSound, outer);
}
