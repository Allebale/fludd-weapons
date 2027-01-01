// The "Export all settings" button's file: on the desktop (Windows), else in the mod's own data folder.
#pragma once
#include <stdio.h>
#include <string>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shlobj.h>
#undef near
#undef far
#endif

namespace exporting {

const char* const kName = "FLUDD Weapons settings";

// a name not taken yet: an export never goes over an earlier one
inline std::string nameOf(int n) { return std::string(kName) + (n > 1 ? " " + std::to_string(n) : std::string()) + ".txt"; }

inline bool put(FILE* f, const std::string& text)
{
	const bool all = fwrite(text.data(), 1, text.size(), f) == text.size();
	return fclose(f) == 0 && all;
}

// The file's name, "" when it could not be written. `desktop`: whether it went there.
inline std::string write(const std::string& text, const char* dataDir, bool* desktop)
{
	*desktop = false;
#ifdef _WIN32
	wchar_t dir[MAX_PATH];
	if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_DESKTOPDIRECTORY, nullptr, 0, dir)))
		for (int n = 1; n < 1000; n++) {
			const std::string name  = nameOf(n);
			const std::wstring path = std::wstring(dir) + L"\\" + std::wstring(name.begin(), name.end());
			if (GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES)
				continue;
			FILE* f = _wfopen(path.c_str(), L"wb");
			if (!f)
				break;
			*desktop = put(f, text);
			if (*desktop)
				return name;
			break;
		}
#endif
	for (int n = 1; dataDir && n < 1000; n++) {
		const std::string name = nameOf(n), path = std::string(dataDir) + "/" + name;
		FILE* f = fopen(path.c_str(), "rb");
		if (f) {
			fclose(f);
			continue;
		}
		f = fopen(path.c_str(), "wb");
		return f && put(f, text) ? name : std::string();
	}
	return std::string();
}

} // namespace exporting
