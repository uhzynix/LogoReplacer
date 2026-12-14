#pragma once

#include <Windows.h>
#include <cstdio>
#include <cwchar>

namespace Diagnostics
{
    inline void Record(const char* Event) noexcept
    {
        const auto LastError = GetLastError();
        wchar_t Path[MAX_PATH]{};
        const auto Length = GetTempPathW(MAX_PATH, Path);
        if (Length && Length + 18 < MAX_PATH && wcscat_s(Path, L"LogoReplacer.log") == 0)
        {
            const auto File = CreateFileW(Path, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE,
                nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
            if (File != INVALID_HANDLE_VALUE)
            {
                SYSTEMTIME Time{};
                GetSystemTime(&Time);
                char Line[180]{};
                const int Size = std::snprintf(Line, sizeof(Line), "%02u:%02u:%02u.%03u UTC [%lu] %s\r\n",
                    Time.wHour, Time.wMinute, Time.wSecond, Time.wMilliseconds, GetCurrentProcessId(), Event);
                DWORD Written{};
                if (Size > 0 && Size < static_cast<int>(sizeof(Line)))
                    WriteFile(File, Line, static_cast<DWORD>(Size), &Written, nullptr);
                CloseHandle(File);
            }
        }
        SetLastError(LastError);
    }
}
