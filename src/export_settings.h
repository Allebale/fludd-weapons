// The "Export all settings" button's file, read again by "Import settings": on the desktop (Windows), else in the mod's own data folder.
#pragma once
#include <stdio.h>
#include <string>

#ifndef _WIN32
#include <dirent.h>
#include <sys/stat.h>
#endif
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

inline bool take(FILE* f, std::string* text)
{
	char part[4096];
	size_t n;
	text->clear();
	while ((n = fread(part, 1, sizeof part, f)) > 0 && text->size() < 1000000)
		text->append(part, n);
	fclose(f);
	return !text->empty();
}

// The newest exported file ("FLUDD Weapons settings", whatever comes after it: 2, (1)...) on the desktop (Windows), else
// in the mod's data folder: its name, "" when there is none to read.
inline std::string read(std::string* text, const char* dataDir)
{
#ifdef _WIN32
	wchar_t desk[MAX_PATH];
	for (int where = 0; where < 2; where++) {
		std::wstring dir;
		if (where == 0) {
			if (!SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_DESKTOPDIRECTORY, nullptr, 0, desk)))
				continue;
			dir = desk;
		} else if (!dataDir || !MultiByteToWideChar(CP_ACP, 0, dataDir, -1, desk, MAX_PATH))
			continue;
		else
			dir = desk;
		const std::string named = std::string(kName) + "*.txt";
		WIN32_FIND_DATAW found;
		const HANDLE h = FindFirstFileW((dir + L"\\" + std::wstring(named.begin(), named.end())).c_str(), &found);
		if (h == INVALID_HANDLE_VALUE)
			continue;
		std::wstring best;
		FILETIME when = FILETIME();
		do {
			if (!(found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && (best.empty() || CompareFileTime(&found.ftLastWriteTime, &when) > 0))
				best = found.cFileName, when = found.ftLastWriteTime;
		} while (FindNextFileW(h, &found));
		FindClose(h);
		FILE* f = best.empty() ? nullptr : _wfopen((dir + L"\\" + best).c_str(), L"rb");
		if (!f || !take(f, text))
			continue;
		std::string name;
		for (size_t i = 0; i < best.size(); i++)
			name += best[i] < 128 ? (char)best[i] : '_';
		return name;
	}
#else
	DIR* d = dataDir ? opendir(dataDir) : nullptr;
	std::string best;
	struct stat now, when = {};
	while (dirent* e = d ? readdir(d) : nullptr) {
		const std::string n = e->d_name;
		if (n.compare(0, std::string(kName).size(), kName) != 0 || n.size() < 4 || n.compare(n.size() - 4, 4, ".txt") != 0 || stat((std::string(dataDir) + "/" + n).c_str(), &now) != 0)
			continue;
		if (best.empty() || now.st_mtime > when.st_mtime || (now.st_mtime == when.st_mtime && n.size() > best.size()))
			best = n, when = now;
	}
	if (d)
		closedir(d);
	FILE* f = best.empty() ? nullptr : fopen((std::string(dataDir) + "/" + best).c_str(), "rb");
	if (f && take(f, text))
		return best;
#endif
	return std::string();
}

} // namespace exporting
