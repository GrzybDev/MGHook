#include "pch.hpp"

#include <mfidl.h>
#include <mfreadwrite.h>

#include "proxy/forward.hpp"

// Every export of the system's MFReadWrite.dll, passed on to it: besides the Steam release's game, the Unity launcher
// in the same folder loads this library by name for its videos and asks for the others.

namespace
{
	HMODULE systemLibrary()
	{
		// Loaded on the first call rather than in DllMain, where loading a library can deadlock.
		static const HMODULE library = mghook::proxy::loadSystemLibrary(L"MFReadWrite.dll");
		return library;
	}
}

HRESULT WINAPI MFCreateSourceReaderFromMediaSource(IMFMediaSource* source, IMFAttributes* attributes,
                                                   IMFSourceReader** reader)
{
	return mghook::proxy::forward<systemLibrary, &MFCreateSourceReaderFromMediaSource>(__func__, source, attributes,
	                                                                                     reader);
}

HRESULT WINAPI MFCreateSourceReaderFromURL(LPCWSTR url, IMFAttributes* attributes, IMFSourceReader** reader)
{
	return mghook::proxy::forward<systemLibrary, &MFCreateSourceReaderFromURL>(__func__, url, attributes, reader);
}

HRESULT WINAPI MFCreateSourceReaderFromByteStream(IMFByteStream* stream, IMFAttributes* attributes,
                                                  IMFSourceReader** reader)
{
	return mghook::proxy::forward<systemLibrary, &MFCreateSourceReaderFromByteStream>(__func__, stream, attributes,
	                                                                                    reader);
}

HRESULT WINAPI MFCreateSinkWriterFromURL(LPCWSTR url, IMFByteStream* stream, IMFAttributes* attributes,
                                         IMFSinkWriter** writer)
{
	return mghook::proxy::forward<systemLibrary, &MFCreateSinkWriterFromURL>(__func__, url, stream, attributes, writer);
}

HRESULT WINAPI MFCreateSinkWriterFromMediaSink(IMFMediaSink* sink, IMFAttributes* attributes, IMFSinkWriter** writer)
{
	return mghook::proxy::forward<systemLibrary, &MFCreateSinkWriterFromMediaSink>(__func__, sink, attributes, writer);
}

HRESULT WINAPI DllGetClassObject(REFCLSID classId, REFIID interfaceId, LPVOID* object)
{
	return mghook::proxy::forward<systemLibrary, &DllGetClassObject>(__func__, classId, interfaceId, object);
}

HRESULT WINAPI DllCanUnloadNow()
{
	return mghook::proxy::forward<systemLibrary, &DllCanUnloadNow>(__func__);
}
