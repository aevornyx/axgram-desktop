// Часть AxGram для Desktop. Файл изменён.
//
// Основано на исходном коде AyuGram for Desktop.
// Copyright @Radolyn, 2026
//
// Распространяется по GNU GPL v3 — см. LICENSE и NOTICE.md.
#ifdef Q_OS_WIN

#include "ax/utils/windows_utils.h"

#include "ax/ui/ax_logo.h"
#include "base/platform/win/base_windows_winrt.h"
#include "platform/win/windows_app_user_model_id.h"

#include <propvarutil.h>
#include <ShlObj_core.h>

namespace {

void ProcessIcon(const QString &shortcut, const QString &iconPath) {
	if (!QFile::exists(shortcut)) {
		return;
	}

	const auto shellLink = base::WinRT::TryCreateInstance<IShellLink>(
		CLSID_ShellLink);
	if (!shellLink) {
		return;
	}
	const auto persistFile = shellLink.try_as<IPersistFile>();
	if (!persistFile) {
		return;
	}

	const auto shortcutPath = shortcut.toStdWString();
	if (SUCCEEDED(persistFile->Load(shortcutPath.c_str(), STGM_READWRITE))) {
		shellLink->SetIconLocation(iconPath.toStdWString().c_str(), 0);
		persistFile->Save(shortcutPath.c_str(), TRUE);
	}
}

void ProcessLegacy(const QString &iconPath) {
	const auto appdata = QDir::fromNativeSeparators(qgetenv("APPDATA"));
	const auto pinned = appdata
		+ u"/Microsoft/Internet Explorer/Quick Launch/User Pinned/TaskBar/"_q;
	auto shortcut = pinned + u"AxGram Desktop.lnk"_q;
	if (!QFile::exists(shortcut)) {
		shortcut = pinned + u"AxGram.lnk"_q;
	}
	if (!QFile::exists(shortcut)) {
		return;
	}

	ProcessIcon(shortcut, iconPath);
}

void ProcessNewPinned(const QString &iconPath) {
	if (!SUCCEEDED(CoInitialize(nullptr))) {
		return;
	}
	const auto coGuard = gsl::finally([] {
		CoUninitialize();
	});

	const auto path = Platform::AppUserModelId::PinnedIconsPath();
	const auto native = QDir::toNativeSeparators(path).toStdWString();

	const auto srcid = Platform::AppUserModelId::MyExecutablePathId();
	if (!srcid) {
		return;
	}

	auto findData = WIN32_FIND_DATA();
	const auto findHandle = FindFirstFileEx(
		(native + L"*").c_str(),
		FindExInfoStandard,
		&findData,
		FindExSearchNameMatch,
		nullptr,
		0);
	if (findHandle == INVALID_HANDLE_VALUE) {
		return;
	}
	const auto findGuard = gsl::finally([&] {
		FindClose(findHandle);
	});

	do {
		if (findData.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
			continue;
		}
		const auto fname = native + findData.cFileName;
		if (GetFileAttributes(fname.c_str()) == INVALID_FILE_ATTRIBUTES) {
			continue;
		}

		const auto shellLink = base::WinRT::TryCreateInstance<IShellLink>(
			CLSID_ShellLink);
		if (!shellLink) {
			continue;
		}

		const auto persistFile = shellLink.try_as<IPersistFile>();
		if (!persistFile
			|| !SUCCEEDED(persistFile->Load(fname.c_str(), STGM_READWRITE))) {
			continue;
		}

		WCHAR dst[MAX_PATH] = { 0 };
		if (!SUCCEEDED(shellLink->GetPath(dst, MAX_PATH, nullptr, 0))
			|| Platform::AppUserModelId::GetUniqueFileId(dst) != srcid
			|| !shellLink.try_as<IPropertyStore>()) {
			continue;
		}

		ProcessIcon(QString::fromStdWString(fname), iconPath);
	} while (FindNextFile(findHandle, &findData));
}

void ProcessNewShortcuts(const QString &iconPath) {
	const auto path = Platform::AppUserModelId::systemShortcutPath();
	if (path.isEmpty()) {
		return;
	}

	const auto shortcuts = {
		path + u"AxGram Desktop/AxGram.lnk"_q,
		path + u"AxGram/AxGram.lnk"_q,
		path + u"AxGram.lnk"_q,
	};
	for (const auto &shortcut : shortcuts) {
		const auto native = QDir::toNativeSeparators(shortcut).toStdWString();
		if (GetFileAttributes(native.c_str()) == INVALID_FILE_ATTRIBUTES) {
			continue;
		}

		ProcessIcon(QString::fromStdWString(native), iconPath);
	}
}

} // namespace

void reloadAppIconFromTaskBar() {
	const auto iconPath = AxAssets::appIcoPath();

	ProcessNewPinned(iconPath);
	ProcessNewShortcuts(iconPath);
	ProcessLegacy(iconPath);

	SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, nullptr, nullptr);
}

#endif // Q_OS_WIN
