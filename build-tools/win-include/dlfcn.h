/* Minimal dlopen shim so the optional hardware backends compile against Winsock/Windows. */
#pragma once
#ifndef _WIN32
#include_next <dlfcn.h>
#else
#include <windows.h>
#include <cstdio>
#define RTLD_LAZY   0
#define RTLD_NOW    0
#define RTLD_LOCAL  0
#define RTLD_GLOBAL 0
static inline void* dlopen(const char* f, int) { return (void*)LoadLibraryA(f); }
static inline void* dlsym(void* h, const char* s) { return (void*)GetProcAddress((HMODULE)h, s); }
static inline int   dlclose(void* h) { return FreeLibrary((HMODULE)h) ? 0 : -1; }
static inline char* dlerror(void) { static char b[128]; snprintf(b, sizeof b, "err %lu", GetLastError()); return b; }
#endif
