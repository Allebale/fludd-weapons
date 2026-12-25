// The First Person mod's view turned from here (out of a portal, looking away from it): its
// library is looked up among those loaded and its first_person_turn_view called. No game API for
// it; nothing happens without First Person (or with one too old to have it).
#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <dlfcn.h>
#include <stdint.h>
#include <string.h>
#if defined(__APPLE__)
#include <mach-o/dyld.h>
#else
#include <link.h>
#endif
#endif

typedef void (*TurnFn)(int player, int face, float degrees);

#if !defined(_WIN32) && !defined(__APPLE__)
static int findOne(struct dl_phdr_info* info, size_t, void* data)
{
	const char* name = info->dlpi_name;
	const size_t n = name ? strlen(name) : 0, k = strlen("/first_person.so");
	if (n >= k && strcmp(name + n - k, "/first_person.so") == 0) {
		*(const char**)data = name;
		return 1;
	}
	return 0;
}
#endif

extern "C" int fw_first_person_turn(int player, int face, float degrees)
{
	TurnFn fn = nullptr;
#if defined(_WIN32)
	HMODULE lib = GetModuleHandleA("first_person.dll");
	if (lib)
		fn = (TurnFn)(void*)GetProcAddress(lib, "first_person_turn_view");
	if (fn)
		fn(player, face, degrees);
#else
	const char* path = nullptr;
#if defined(__APPLE__)
	const char* tail = "/first_person.dylib";
	for (uint32_t i = 0, c = _dyld_image_count(); i < c && !path; i++) {
		const char* name = _dyld_get_image_name(i);
		const size_t n = name ? strlen(name) : 0, k = strlen(tail);
		if (n >= k && strcmp(name + n - k, tail) == 0)
			path = name;
	}
#else
	dl_iterate_phdr(findOne, &path);
#endif
	if (!path)
		return 0;
	void* lib = dlopen(path, RTLD_LAZY | RTLD_NOLOAD); // only one already loaded, never a new one
	if (!lib)
		return 0;
	fn = (TurnFn)dlsym(lib, "first_person_turn_view");
	if (fn)
		fn(player, face, degrees);
	dlclose(lib);
#endif
	return fn != nullptr;
}
