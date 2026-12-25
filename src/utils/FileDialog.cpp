#include "utils/FileDialog.h"

#if defined(_WIN32)

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shobjidl.h>   // IFileOpenDialog
#include <wrl/client.h> // ComPtr

#include <iterator>
#include <thread>

#include <spdlog/spdlog.h>

namespace {

using Microsoft::WRL::ComPtr;

// Shows the dialog and waits for it. path is only set on success. COM must be
// initialized on this thread, as single-threaded.
HRESULT showDialog(HWND owner, std::optional<std::filesystem::path>& path)
{
	ComPtr<IFileOpenDialog> dialog;
	HRESULT hr = CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dialog));
	if (FAILED(hr))
		return hr;

	const COMDLG_FILTERSPEC filters[] = { { L"Zip files (*.zip)", L"*.zip" } };
	if (FAILED(hr = dialog->SetFileTypes(static_cast<UINT>(std::size(filters)), filters)))
		return hr;
	if (FAILED(hr = dialog->SetTitle(L"Import Sound")))
		return hr;

	// Only real files, not e.g. items on a phone, which have no path.
	FILEOPENDIALOGOPTIONS options = 0;
	if (FAILED(hr = dialog->GetOptions(&options)))
		return hr;
	if (FAILED(hr = dialog->SetOptions(options | FOS_FORCEFILESYSTEM | FOS_FILEMUSTEXIST)))
		return hr;

	if (FAILED(hr = dialog->Show(owner)))
		return hr; // includes the user cancelling

	ComPtr<IShellItem> item;
	if (FAILED(hr = dialog->GetResult(&item)))
		return hr;

	PWSTR raw = nullptr;
	if (FAILED(hr = item->GetDisplayName(SIGDN_FILESYSPATH, &raw)))
		return hr;
	path = raw;
	CoTaskMemFree(raw);
	return S_OK;
}

}

std::optional<std::filesystem::path> FileDialog::openZipFile(void* owner)
{
	std::optional<std::filesystem::path> path;
	HRESULT hr = E_FAIL;

	// The dialog needs a single-threaded COM apartment, but miniaudio makes the
	// main thread multithreaded, which can't be changed afterwards. So give the
	// dialog a thread of its own.
	std::thread worker([&] {
		hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
		if (FAILED(hr))
			return;
		hr = showDialog(static_cast<HWND>(owner), path);
		CoUninitialize();
	});

	// Keep handling the owner window's messages meanwhile: the dialog sends it
	// some and would hang waiting for the replies.
	HANDLE thread = worker.native_handle();
	while (MsgWaitForMultipleObjects(1, &thread, FALSE, INFINITE, QS_ALLINPUT) == WAIT_OBJECT_0 + 1) {
		MSG msg;
		while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
			TranslateMessage(&msg);
			DispatchMessageW(&msg);
		}
	}
	worker.join();

	if (FAILED(hr) && hr != HRESULT_FROM_WIN32(ERROR_CANCELLED))
		spdlog::error("could not show the file dialog (error {:#x})", static_cast<unsigned long>(hr));
	return path;
}

#else

std::optional<std::filesystem::path> FileDialog::openZipFile(void*)
{
	return std::nullopt;
}

#endif
