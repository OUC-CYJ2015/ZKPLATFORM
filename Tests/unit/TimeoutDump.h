#pragma once

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <dbghelp.h>
#include <cstdio>
#include <string>

// Explicit opt-in. Keep minidumps (including thread stacks) outside shared logs.
inline void writeLocalDump(const char* name)
{
    wchar_t dir[32768]{};
    const DWORD length = GetEnvironmentVariableW(L"ZK_DUMP_DIR", dir, 32768);
    if (length >= 32768) {
        std::fprintf(stderr, "Dump path too long\n");
        return;
    }
    std::wstring path = length ? std::wstring(dir) + L"\\" : L"";
    while (*name) path += static_cast<wchar_t>(*name++);
    path += L"-" + std::to_wstring(GetCurrentProcessId()) + L".dmp";
    HANDLE file = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        std::fprintf(stderr, "Cannot create dump: %lu\n", GetLastError());
        return;
    }
    const BOOL ok = MiniDumpWriteDump(GetCurrentProcess(), GetCurrentProcessId(), file,
                                      MiniDumpNormal, nullptr, nullptr, nullptr);
    const DWORD error = ok ? 0 : GetLastError();
    CloseHandle(file);
    std::fprintf(stderr, "Local dump pid=%lu error=%lu\n", GetCurrentProcessId(), error);
}
#endif
